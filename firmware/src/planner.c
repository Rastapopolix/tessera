/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* The piece planner (long form, slice 3): a LENGTH for the whole piece and the SHAPE it takes. The PIECE page (GLO):
 * LENGTH FREE (the default: nothing planned) or 1 minute to 4 hours; SHAPE ARCH, RISE, FALL, PLATEAU, VALLEY, WAVES,
 * BUILDS, STEPS, FLAT or USER; PEAK (where ARCH, PLATEAU and VALLEY have their centre, a share of the length) or COUNT
 * (WAVES' swells, BUILDS' builds, STEPS' terraces, 2-8); END STOP, LOOP, NEW or FREE. OCT+ held: USER's points 1-4,
 * OCT- held: 5-8 (eight levels evenly along the piece).
 *   The shape, 0 sparse .. 1 full along the piece, is read where the music is: in the time played since PLAY (each
 *   beat as long as it really took), the beats ahead at the tempo now, so a tempo change, a TEMPO mod or an external
 *   clock's drift never jumps the arc: the piece lasts its LENGTH. It steers what slices 1 and 2 do, adding no system
 *   of its own: ENERGY's tide is the shape while a length is set (ARC how far it swings, LEVEL and RESTS as before);
 *   Entries keeps out as many tracks as the shape is low (of what ENTRIES allows: at 0 no track moves), so a piece
 *   layers in, thins and fills with it, and layers out at its end, one track a phrase between sections; the CHAIN's new
 *   sections depart further near the top (up to +20 CONTRAST) and the last 15 % of the piece (12 phrases at most) is
 *   A, its home. Every shape
 *   but RISE and FALL begins and ends sparse (the intro, the outro). Its last 5 % draws the generators' notes toward
 *   the root and the fifth, and ENERGY's RESTS shorten in the shape's upper half (none at its top).
 *   At the end, on a phrase line: STOP lets the tracks fade out and the tails ring, then stops; LOOP plays the same piece
 *   again from the top; NEW draws new SEEDs and plays a new one; FREE carries on unplanned (the tide back) until STOP.
 *   Included by tessera.c after form_chain.c, before entries.c. */

enum { PL_ARCH, PL_RISE, PL_FALL, PL_PLATEAU, PL_VALLEY, PL_WAVES, PL_BUILDS, PL_STEPS, PL_FLAT, PL_USER, PL_SHAPES };
#if TESSERA_MIDI_ONLY
/* NEXT (Tessera MIDI): as STOP, then the next saved project loaded and played (scene.c lf_next_tick, the main loop's);
 * saved as LOOP in TSP_PLAN (older firmware refuses a project with an END past FREE) and NEXT in TSP_LFORM */
enum { PL_END_STOP, PL_END_LOOP, PL_END_NEW, PL_END_FREE, PL_END_NEXT, PL_ENDS };
static volatile uint8_t pl_next_req;                  /* the piece ended on NEXT: the main loop loads the next project */
#else
enum { PL_END_STOP, PL_END_LOOP, PL_END_NEW, PL_END_FREE, PL_ENDS };
#endif
#define PL_LENGTHS 22u
static const uint16_t PL_MIN[PL_LENGTHS] = {0, 1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 45, 60, 75, 90, 120, 180, 240};
#define PL_POINTS 8u                                  /* USER: levels at 0, 1/7 .. 1 of the piece */
#define PL_HOME_MAX 12u                               /* the last 15 % is A, at most 12 phrases */

static void entries_all_out(void);                   /* (entries.c) */
static struct {
    uint8_t done;                                     /* this PLAY's piece is over, END FREE: unplanned from here */
    uint8_t ending;                                   /* END STOP: the tails ringing */
    uint32_t stop_in;                                 /* blocks to the stop */
    uint32_t run, frac;                               /* samples played since PLAY (and 1/MIDI_BEAT_UNITS ones) */
    uint32_t at_b, last_b;                            /* beat last_b (since PLAY) began at sample at_b */
} plan;

static uint32_t pl_secs(void) { return tessera.pl_length < PL_LENGTHS ? PL_MIN[tessera.pl_length] * 60u : 0u; }
/* a piece is planned now: a LENGTH set, and this PLAY's not over */
static int pl_on(void) { return pl_secs() && !plan.done; }
static uint32_t pl_bs(void) { uint32_t b = beat_samples(); return b ? b : 1u; }   /* (a beat now: a TEMPO mod's too) */
/* the beats the piece has: those played, and the time left at the tempo now */
static uint32_t pl_beats(void)
{
    uint32_t n = pl_secs() * (uint32_t)FS;            /* (4 hours: 635 M samples, 32 bits) */
    return n ? plan.last_b + (n > plan.at_b ? (n - plan.at_b) / pl_bs() : 0u) : 0u;
}
/* beat b's time since PLAY in samples: a beat played when it began, one ahead at the tempo now */
static uint32_t pl_t(uint32_t b)
{
    uint32_t bs = pl_bs(), d;
    if (b < plan.last_b) {
        d = plan.last_b - b;
        return d < plan.at_b / bs ? plan.at_b - d * bs : 0u;
    }
    d = b - plan.last_b;
    return d < (0xFFFFFFFFu - plan.at_b) / bs ? plan.at_b + d * bs : 0xFFFFFFFFu;
}
/* where beat b (since PLAY) is in the piece, Q16: 0 .. 65536 its end (and past it, 65536) */
static uint32_t pl_at(uint32_t b)
{
    uint32_t n = pl_secs() * (uint32_t)FS, t;
    if (!n) return 0;
    t = pl_t(b);
    return t >= n ? 65536u : en_frac(t, n, 65536u);
}
static uint32_t pl_phrase_at(uint32_t p) { return pl_at((p * 2u + 1u) * fc_bars() * 2u); }   /* (a phrase's middle) */

/* ----------------------------------------------------------------- the shapes --- */
static int32_t pl_smooth(int32_t t)                   /* Q15 0..32767: eased (3t^2 - 2t^3) */
{
    t = t < 0 ? 0 : t > 32767 ? 32767 : t;
    return (int32_t)((uint32_t)(t * t >> 15) * (uint32_t)(98301 - 2 * t) >> 15);   /* (32 bits: no 64-bit divide here) */
}
static int32_t pl_ramp(uint32_t x, uint32_t a, uint32_t b)   /* Q16 x from a to b as Q15 0..32767, eased */
{
    if (x <= a) return 0;
    if (x >= b || b <= a) return 32767;
    return pl_smooth((int32_t)((x - a) * 32767u / (b - a)));
}
static int32_t pl_env(uint32_t x)                     /* the intro and the outro: up over 12 %, down over the last 12 % */
{
    int32_t u = pl_ramp(x, 0, 7864u), d = pl_ramp(65536u - x, 0, 7864u);
    return u < d ? u : d;
}
static int32_t pl_mix(int32_t a, int32_t b, int32_t t) { return a + (b - a) * t / 32767; }
static uint32_t pl_peak_x(void)                       /* PEAK as Q16, kept inside 10..90 % */
{
    uint32_t p = tessera.pl_peak < 10u ? 10u : tessera.pl_peak > 90u ? 90u : tessera.pl_peak;
    return p * 65536u / 100u;
}
static uint32_t pl_count(void) { return tessera.pl_count < 2u ? 2u : tessera.pl_count > 8u ? 8u : tessera.pl_count; }

/* the SHAPE at x (Q16 0..65536): Q15, 0 sparse .. 32767 full */
static int32_t pl_shape(uint32_t x)
{
    uint32_t pk = pl_peak_x(), n = pl_count(), u, a, b;
    int32_t y;
    if (x > 65536u) x = 65536u;
    switch (tessera.pl_shape) {
    case PL_RISE: return pl_mix(3277, 32767, pl_ramp(x, 0, 65536u));
    case PL_FALL: return pl_mix(32767, 3277, pl_ramp(x, 0, 65536u));
    case PL_PLATEAU:
        a = pk > 16384u + 6554u ? pk - 16384u : 6554u;            /* (the hold: PEAK +- 25 %, inside 10..90 %) */
        b = pk + 16384u < 58982u ? pk + 16384u : 58982u;
        return x < a ? pl_ramp(x, 0, a) : x > b ? 32767 - pl_ramp(x, b, 65536u) : 32767;
    case PL_VALLEY:                                   /* full, down to a quarter round PEAK (+- 20 %), full again */
        a = x > pk ? x - pk : pk - x;
        y = a < 13107u ? 32767 - 24575 * (32767 - pl_ramp(a, 0, 13107u)) / 32767 : 32767;
        return y * pl_env(x) / 32767;
    case PL_WAVES:                                    /* COUNT swells over the intro and outro */
        u = (x * n) & 0xFFFFu;
        y = (int32_t)(u * (65536u - u) >> 15);           /* 4u(1-u), Q15 */
        y = y > 32767 ? 32767 : y;
        return pl_mix(9830, 32767, y) * pl_env(x) / 32767;
    case PL_BUILDS:                                   /* COUNT rises, each dropped at once */
        u = (x * n) & 0xFFFFu;
        return pl_mix(8192, 32767, (int32_t)(u >> 1)) * pl_env(x) / 32767;
    case PL_STEPS: {                                  /* the ARCH in COUNT terraces */
        int32_t arch = x < pk ? pl_ramp(x, 0, pk) : 32767 - pl_ramp(x, pk, 65536u);
        int32_t q = (arch * (int32_t)n + 16383) / 32767;
        return (q < 1 ? 1 : q) * 32767 / (int32_t)n;
    }
    case PL_FLAT: return pl_env(x) * 4 / 5;
    case PL_USER: {
        uint32_t seg = x * (PL_POINTS - 1u), i = seg >> 16;
        int32_t v0, v1;
        if (i >= PL_POINTS - 1u) return (int32_t)tessera.pl_user[PL_POINTS - 1u] * 32767 / 100;
        v0 = (int32_t)tessera.pl_user[i] * 32767 / 100;
        v1 = (int32_t)tessera.pl_user[i + 1u] * 32767 / 100;
        return pl_mix(v0, v1, (int32_t)((seg & 0xFFFFu) >> 1));
    }
    default:                                          /* ARCH: up to PEAK, down to the end */
        return x < pk ? pl_ramp(x, 0, pk) : 32767 - pl_ramp(x, pk, 65536u);
    }
}

/* ------------------------------------------------------ what it steers --- */
/* energy.c energy_tick: the shape where the music is now, as ENERGY's tide (-32767 .. 32767), 1 while planned */
static int planner_energy(int32_t *e)
{
    if (!pl_on() || !song.playing) return 0;
    *e = 2 * pl_shape(pl_at(bar_n * 4u + beat_n)) - 32767;
    return 1;
}
/* form_chain.c fc_step: the CHAIN at phrase p is home for good (the piece's last 15 %, 12 phrases at most) */
static int planner_home(uint32_t p)
{
    uint32_t ph = fc_bars() * 4u, all = ph ? pl_beats() / ph : 0u, home = all * 15u / 100u;
    if (!pl_on()) return 0;
    if (home > PL_HOME_MAX) home = PL_HOME_MAX;       /* (a long piece: not a coda of a quarter hour on one section) */
    return p + home >= all;
}
/* form_chain.c (LANDSCAPE's boat): the phrase line the planned piece ends on, its first at or past LENGTH, where STOP
 * (NEXT), LOOP and NEW end it; ~0: ending now (STOP's tails, to the stop); 0: none (no LENGTH, its END FREE plays
 * on, or over) */
static uint32_t planner_end_phrase(void)
{
    uint32_t bars = fc_bars(), all, p;
    if (plan.ending && pl_secs()) return 0xFFFFFFFFu;
    if (!pl_on() || tessera.pl_end == PL_END_FREE) return 0;
    all = pl_beats() / (bars * 4u);
    for (p = all ? all - 1u : 0u; p < all + 4u; p++)
        if (pl_at(p * bars * 4u) >= 65536u) return p;
    return 0;
}
#if TESS_MAP
/* the piece map (entries.c tessera_map): the phrases a planned piece plays, the last the one its LENGTH ends in (the
 * line after it is planner_end_phrase's); 0: none planned */
static uint32_t planner_phrases(void)
{
    uint32_t ph = fc_bars() * 4u, p;
    if (!pl_on()) return 0;
    for (p = pl_beats() / ph; p && pl_at((p - 1u) * ph) >= 65536u; p--) ;
    while (pl_at(p * ph) < 65536u) p++;
    return p;
}
#endif
/* form_chain.c: a new section at phrase p departs further near the top: up to +20 CONTRAST */
static uint32_t planner_contrast(uint32_t p) { return pl_on() ? (uint32_t)pl_shape(pl_phrase_at(p)) * 20u / 32767u : 0u; }
/* energy.c: a RESTS rest of len blocks, shorter in the shape's upper half, none at its top (the climax plays on) */
static uint32_t planner_rest(uint32_t len)
{
    int32_t s;
    if (!pl_on() || !song.playing) return len;
    s = 2 * pl_shape(pl_at(bar_n * 4u + beat_n)) - 32767;
    return s > 0 ? len * (uint32_t)(32767 - s) / 32767u : len;
}
/* tessera.c: the chance, 0..50 %, a generator's note is drawn to the root or the fifth: from 95 % of the piece, more
 * toward its end, so it resolves home */
static uint32_t planner_pull(void)
{
    uint32_t x;
    if (!pl_on() || !song.playing) return 0;
    x = pl_at(bar_n * 4u + beat_n);
    return x > 62259u ? (x - 62259u) * 50u / 3277u : 0u;
}
/* entries.c: of `most` tracks Entries may take out, how many the shape wants out at phrase p */
static uint32_t planner_out(uint32_t p, uint32_t most) { return (uint32_t)((32767 - pl_shape(pl_phrase_at(p))) * (int32_t)most + 16383) / 32767u; }

/* seq.c seq_start */
void planner_play(void) { memset(&plan, 0, sizeof plan); }

/* each block (entries_tick, n the sequencer's units): the end, on the phrase line at or past the LENGTH */
static void planner_tick(uint32_t n)
{
    uint32_t b = bar_n, bars = fc_bars(), tr, nb = bar_n * 4u + beat_n;
    if (song.playing) {                               /* (the time played: counted with or without a LENGTH) */
        plan.frac += n * beat_samples();              /* (units to samples at the tempo playing, the rest carried) */
        plan.run += plan.frac / MIDI_BEAT_UNITS;
        plan.frac %= MIDI_BEAT_UNITS;
        if (nb != plan.last_b) { plan.last_b = nb; plan.at_b = plan.run; }
    }
    if (!song.playing || !pl_secs() || plan.done) return;
    if (plan.ending) {                                /* (END STOP: the fades and tails, then the stop) */
        if (plan.stop_in > n) plan.stop_in -= n;
        else {
            plan.done = 1;
            transport_req = 2;
#if TESSERA_MIDI_ONLY
            if (tessera.pl_end == PL_END_NEXT) pl_next_req = 1;
#endif
        }
        return;
    }
    if (b % bars || beat_n || pl_at(b * 4u) < 65536u) return;
    switch (tessera.pl_end) {
    case PL_END_LOOP: transport_req = 3; plan.done = 1; break;    /* (the same SEEDs: the same piece) */
    case PL_END_NEW:
        for (tr = 0; tr < TESSERA_TRACKS; tr++) {
            uint32_t h = (tessera.seed[tr] + 0x9E37u * (tr + 1u)) * 2654435761u;
            tessera.seed[tr] = (uint16_t)(h >> 16 ? h >> 16 : 1u);
        }
        transport_req = 3;
        plan.done = 1;
        break;
    case PL_END_FREE: plan.done = 1; break;
    default:                                          /* STOP (NEXT: then the next project): everything out (its FADE), 2
                                                       * bars more of tails */
        plan.ending = 1;
        plan.stop_in = ((tessera.et_style ? tessera.et_fade : 0u) + 2u) * 4u * seq_beat_samples();
        entries_all_out();
        break;
    }
}

#if TESS_LFORM
/* Roll the form (Tessera MIDI, Cosmati, the Daisy; PIECE, OCT+ held, its sheet): the long-form layers' settings drawn from a seed, the
 * tracks left alone. The CHAIN (FORM on, PHRASE, WANDER, REPEATs), ENTRIES (AMOUNT, DWELL, STYLE, FADE), the PIECE
 * (SHAPE but USER, PEAK, COUNT; a LENGTH of 8-20 minutes where it was FREE, else as set; END as set) and ENERGY (ARC,
 * RESTS), each in a range that plays well, through tessera_param_set as by hand. One level of undo: the values before */
static const struct { uint8_t x, lo, hi; } PF_ROLL[] = {
    {TX_FC_FORM, 1, 6}, {TX_FC_PHRASE, 0, 2}, {TX_FC_WANDER, 0, 50}, {TX_FC_REP1, 1, 3}, {TX_FC_REP2, 1, 2},
    {TX_FC_REP3, 1, 2}, {TX_FC_REP4, 1, 2}, {TX_ET_AMOUNT, 25, 75}, {TX_ET_DWELL, 1, 4}, {TX_ET_STYLE, 0, 1},
    {TX_ET_FADE, 1, 4}, {TX_PL_SHAPE, PL_ARCH, PL_FLAT}, {TX_PL_PEAK, 35, 75}, {TX_PL_COUNT, 2, 5},
    {TX_EN_ARC, 15, 70}, {TX_EN_RESTS, 0, 40}, {TX_PL_LENGTH, 7, 11}};   /* (LENGTH last: only where FREE) */
#define PF_N (sizeof PF_ROLL / sizeof PF_ROLL[0])
static int16_t pf_was[PF_N];
static uint8_t pf_kept;                               /* 1: pf_was holds the values before the last roll */
static uint32_t pf_rnd;
void tessera_form_roll(uint32_t seed)
{
    uint32_t i;
    pf_rnd ^= seed * 2654435761u;
    if (!pf_rnd) pf_rnd = 0x6D2B79F5u;
    for (i = 0; i < PF_N; i++) {
        uint32_t x = PF_ROLL[i].x, n = (uint32_t)(PF_ROLL[i].hi - PF_ROLL[i].lo) + 1u;
        pf_was[i] = (int16_t)tessera_param_get(0, x);
        if (x == TX_PL_LENGTH && tessera.pl_length) continue;
        pf_rnd ^= pf_rnd << 13; pf_rnd ^= pf_rnd >> 17; pf_rnd ^= pf_rnd << 5;
        tessera_param_set(0, x, (int32_t)(PF_ROLL[i].lo + (pf_rnd >> 8) % n));
    }
    pf_kept = 1;
}
int tessera_form_unroll(void)                         /* the values before the last roll back; 0: none kept */
{
    uint32_t i;
    if (!pf_kept) return 0;
    for (i = PF_N; i-- > 0u;) tessera_param_set(0, PF_ROLL[i].x, pf_was[i]);
    pf_kept = 0;
    return 1;
}
#endif
/* the PIECE page: where the piece is (Q16, 0 when FREE or stopped), the seconds left, 1 while planned */
int tessera_piece_get(uint32_t *x, uint32_t *left)
{
    uint32_t s = pl_secs(), beats = bar_n * 4u + beat_n, el = plan.run / (uint32_t)FS;   /* (seconds played) */
    *x = 0;
    *left = s;
    if (!s) return 0;
    if (!song.playing) return 1;
    if (plan.done) { *x = 65536u; *left = 0; return 0; }
    *x = pl_at(beats);
    *left = el < s ? s - el : 0u;
    return 1;
}
int32_t tessera_piece_shape(uint32_t x) { return pl_shape(x); }   /* the PIECE picture: the curve */
