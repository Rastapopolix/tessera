/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Voice allocation, envelopes, LFO and per-track rendering.
 * Runs in the audio ISR.
 *
 * Each synth part has its own NVOICE voices (so MONO / LEGATO / UNISON keep using
 * v[0..]; POLY uses the engine's cap, NPOLY or FM6's 16), but the parts' sounding voices
 * share a weighted budget (voice_budget: normally 16, resident audio with CPU1
 * online 18 at 360 MHz, scaled with the clock running; FM6 takes one unit,
 * ordinary engines two, serial Prophet three).
 * A part that starts
 * a voice while the budget is full takes one from any part (voice_victim): the oldest
 * released voice, else the oldest extra UNISON voice, else the oldest held voice of a
 * POLY part that is not its lowest note. A voice taken from another part fades out
 * (stage 4: the envelope goes to 0, the block's amplitude ramp declicks it): over
 * KILL_FADE blocks (~3 ms) when BUDGET takes it, over one block when overload sheds it
 * (the CPU is short then); one of the part's own is restarted in place, as before. Extra UNISON
 * voices only start when there is room. */
static uint32_t vage;                                   /* voice ages: one clock for every part */
#if MELODEE_VSTAGE
#include "vstage.c"                                     /* Andamento's shared filter, drive and amp per voice */
#endif
#if TESS_LFO_SLOPE
/* a SLOPE wave (core.h LW_SLOPE ..) at phase ph: up to the top at SKEW (PHS 0..127 -> 0..65532 of the cycle), down
 * after it, 0..1 bent by its curve (EXP: y^2, a slow start and a quick fall from the top; LOG: 1 - (1 - y)^2), out
 * -1..1 as the other waves (POL UNI folds it to 0..1) */
static int32_t lfo_slope(const track_t *t, uint32_t ph)
{
    uint32_t x = ph >> 16, top = (uint32_t)(t->p[P_LPHASE] & 127) * 516u, y;   /* (Q16) */
    y = x < top ? (x << 16) / top : 65535u - ((x - top) << 16) / (65536u - top);
    if (y > 65535u) y = 65535u;
    if ((uint32_t)t->p[P_LWAVE] == LW_SLOPE + 1u) y = y * y >> 16;
    else if ((uint32_t)t->p[P_LWAVE] == LW_SLOPE + 2u) y = 65535u - ((65535u - y) * (65535u - y) >> 16);
    return (int32_t)y - 32768;
}
#endif
static int32_t lfo_wave(const track_t *t, uint32_t ph)
{
#if TESS_LFO_SLOPE
    if (LFO_SLOPE(t)) return lfo_slope(t, ph);
#endif
    switch (t->p[P_LWAVE]) {
    case 1:
        return osc_tri(ph);
    case 2:
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:
        return (int32_t)(t->lfo_rnd >> 16) - 32768;
    default:
        return osc_sine(ph);
    }
}

/* the S&H value of a new LFO cycle. Parts 1..3 draw it from the shared generator (rng); part 4 has its
 * own xorshift, so the shared sequence, which also seeds the engines' noise (PHYS, VOICE, ..), does not
 * depend on part 4's LFO (the golden renders rely on it) */
#define LFO_SHARED_RNG 3u
static uint32_t lfo_rand(track_t *t)
{
    uint32_t s = t->lfo_rnd ? t->lfo_rnd : 0x9E3779B9u;
    if ((uint32_t)(t - trk) < LFO_SHARED_RNG)
        return rng();
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

/* LFO 2 (1.2, #154; params.c N_LSYNC): with SYNC on, one cycle lasts the note value in the sequencer's units (mix.c),
 * whatever RATE says (the matrix's RATE too), so it cannot slide against the song (Melodee 1.6.1, bc886e4): the phase
 * advances units x 2^32 / cycle a block, the remainder carried. Cycles are x times 1024 units, so units x 2^22 / x; a
 * burst goes in 512 units at a time to stay in 32 bits. OFF: RATE's table, as before */
static uint32_t seq_div_samples(uint32_t div);     /* (mix.c) */
static uint32_t lfo_block_units;                   /* events_block, before the tracks render */
static uint32_t lfo_units_run;                     /* .. all of them since power-on (MODS' scope: mscope.c) */
static uint16_t lfo_sync_rem[NTRK];
/* SYNC value v's cycle in units: LSYNC_DIV's note value; 8BAR..64BAR (11..14) 4BAR's doubled each step (64 bars:
 * 6.3 M units, its x 6144: the remainder stays in 16 bits) */
static uint32_t lsync_cycle(uint32_t v)
{
    return v >= NELEM(LSYNC_DIV) ? seq_div_samples(9u) << (v - (NELEM(LSYNC_DIV) - 1u) > 4u ? 4u : v - (NELEM(LSYNC_DIV) - 1u))
                                 : seq_div_samples(LSYNC_DIV[v]);
}
static __attribute__((noinline)) uint32_t lfo_sync_inc(const track_t *t)   /* (not inlined: its divides stay out of
                                                                           * the audio ISR's loop over the tracks) */
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK, rem = lfo_sync_rem[ti], inc = 0;
    uint32_t x = lsync_cycle((uint32_t)t->p[P_LSYNC]) / 1024u;
    for (uint32_t n = lfo_block_units; n;) {
        uint32_t chunk = n < 512u ? n : 512u, v = (chunk << 22) + rem;
        inc += v / x;
        rem = v % x;
        n -= chunk;
    }
    lfo_sync_rem[ti] = (uint16_t)rem;
    return inc;
}
/* Song Position (seq.c seq_seek, right after seq_start): a SYNC + FREE LFO where it would be UNITS from the top, so it
 * stays on the bar when a DAW starts mid-song, loops or locates (a MIDI master's Song Position too). The phase is
 * LPHASE plus (units mod cycle) x 2^32 / cycle, as lfo_sync_inc would have summed it, in 32 bits: with r < cycle =
 * 1024 x, r x 2^22 / x = (r / x) 2^22 + q 2^22 / x, q = r mod x < x (<= 6144), the second in two steps of 2^9 and 2^13 */
static void lfo_seek(track_t *t, uint32_t units)
{
    if (!t->p[P_LSYNC] || !LFO_FREE(t)) return;        /* (NOTE: each phrase starts it again; OFF: RATE's, free) */
    uint32_t x = lsync_cycle((uint32_t)t->p[P_LSYNC]) / 1024u;
    if (!x) return;
    uint32_t r = units % (x * 1024u), q = r % x, a = q << 9;
    t->lfo_ph = LFO_PH0(t) + ((r / x) << 22) + ((a / x) << 13) + (((a % x) << 13) / x);
    lfo_sync_rem[(uint32_t)(t - trk) % NTRK] = 0;
}

static uint8_t lfo_eoc;                              /* bit tr: its LFO wrapped and the first eighth of the cycle is not over */
static int lfo_eoc_now(const track_t *t) { return (lfo_eoc >> ((uint32_t)(t - trk) % NTRK)) & 1u; }   /* (cord.c CS_EOC) */
#if TESS_LFO_SLOPE
/* TRIG ONCE (core.h LT_ONCE): one cycle from a phrase's start (or LFO RST, cord.c), then held at its end (phase
 * 0xFFFFFFFF) until the next; EOC fires once, at the end (a slope's end of cycle, to start another track's) */
static void lfo_once(track_t *t, uint32_t inc)
{
    uint32_t old = t->lfo_ph, bit = 1u << ((uint32_t)(t - trk) % NTRK);
    t->lfo_ph = old == 0xFFFFFFFFu || old + inc < old ? 0xFFFFFFFFu : old + inc;
    if (t->lfo_ph == 0xFFFFFFFFu && old != 0xFFFFFFFFu) lfo_eoc |= (uint8_t)bit;
    else if (t->lfo_ph >= 0x20000000u) lfo_eoc &= (uint8_t)~bit;
}
#endif
static void track_lfo_tick(track_t *t)
{
#if TESS_LFO_SLOPE
    if (t->p[P_LTRIG] == LT_ONCE)
        lfo_once(t, t->p[P_LSYNC] ? lfo_sync_inc(t) : LFO_INC[t->p[P_LRATE] & 127]);
    else
#endif
    {
        uint32_t old = t->lfo_ph;
        t->lfo_ph += t->p[P_LSYNC] ? lfo_sync_inc(t) : LFO_INC[t->p[P_LRATE] & 127];
        if (t->lfo_ph < old) {
            t->lfo_prev = (int16_t)mod_sh(t);               /* mod.c SLEW: it glides on from there */
            t->lfo_rnd = lfo_rand(t);
            lfo_eoc |= (uint8_t)(1u << ((uint32_t)(t - trk) % NTRK));   /* (EOC: a wrap, not a TRIG or PLAY phase set) */
        } else if (t->lfo_ph >= 0x20000000u)
            lfo_eoc &= (uint8_t)~(1u << ((uint32_t)(t - trk) % NTRK));
    }
    t->lfo_val = lfo_wave(t, t->lfo_ph);
    if (t->p[P_LPOL])                                   /* UNI: 0..+1 (the depths reach as far, one way only) */
        t->lfo_val = (t->lfo_val + 32768) >> 1;
    if (t->lfo_fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[t->p[P_LFADE] & 127] >> 9);
        t->lfo_fade = t->p[P_LFADE] ? clamp(t->lfo_fade + (step ? step : 1), 0, 32767) : 32767;
    }
}

static uint32_t capacity_steals,admission_rejections;
#if MELODEE_AUDIO_BENCH
static uint32_t audio_bench_until;
static int audio_bench_active(void)
{
#ifdef FM1_IRQ_TARGET
    return audio_bench_until && (int32_t)(audio_bench_until-fm1_ticks())>0;
#else
    return audio_bench_until!=0;
#endif
}
#endif
/* Engine capacity is independent of admission. Sounding voices, including
 * releases, compete in one weighted pool; idle tracks reserve no voices. */
static uint32_t voice_contract_cap(const track_t *t)
{
    const engine_t *e=ENGINES[t->engine];uint32_t n=e->cap?e->cap(t):e->poly;
    return !n?NPOLY:n<NVOICE?n:NVOICE;
}

/* voices the engine may use (POLY and UNISON): its cap, else NPOLY */
static uint32_t trk_nvoice(const track_t *t)
{
    const engine_t *e = ENGINES[t->engine];
    uint32_t c = e->cap ? e->cap(t) : e->poly;
    uint32_t cap=!c?NPOLY:c<NVOICE?c:NVOICE;
#if MELODEE_AUDIO_BENCH
    if(audio_bench_active())return cap;
#endif
    uint32_t contract=voice_contract_cap(t);return cap<contract?cap:contract;
}

/* the part's voice mode: P_VOICE, POLY for an engine of hits (engine_t.oneshot: DRUM) */
static uint32_t trk_vmode(const track_t *t)
{
    return ENGINES[t->engine]->oneshot ? V_POLY : (uint32_t)t->p[P_VOICE];
}

/* ------------------------------------------------- the shared voice budget --- */
#if MELODEE_SID
#define ENG_IS_SID(e) ((e) == &ENG_SID)
#else
#define ENG_IS_SID(e) 0              /* (SID: plugin and Daisy builds only) */
#endif
static uint32_t voice_units(const track_t *t)
{
    const engine_t *e = ENGINES[t->engine];
#if MELODEE_ADMISSION
    if(e==&ENG_FM6 || ENG_IS_SID(e) || e==&ENG_DRUM)return 2u;
#endif
    return e->units ? e->units(t) : trk_nvoice(t) > NPOLY ? 1u : 2u;
}

/* the budget with CPU1: VBUDGET at 360 MHz, scaled with the clock running by main.c clock_boot (16 at a 320 MHz a
 * soft reset kept from a 1.3.x session); VBUDGET on the host */
static uint32_t vbudget_cpu1 = VBUDGET;
/* The load ceiling (#586): the measured time's own limit under BUDGET. The weights don't see FX, USB, the mixer or
 * what a patch really costs, so a busy project kept admitting voices that the overload check (audio.c) then faded
 * one a half: clicks, and late halves anyway. An emergency shed drops the ceiling to the units sounding then (half
 * of BUDGET at least); past it a new voice replaces one (voice_victim's order: a released tail first) instead of
 * adding load. 0xFF = none */
static uint8_t vceil = 0xFFu;
static uint16_t vceil_wait;
static uint32_t voice_budget_max(void)
{
#if !MELODEE_VOICE_BUDGET
    return NPART * NVOICE * 16u;                        /* no shared pool: more than every slot at any engine's units */
#endif
#if MELODEE_AUDIO_BENCH
    if(audio_bench_active())return NPART*NVOICE*3u;
#endif
#if MELODEE_RAM_AUDIO
#if MELODEE_DUAL_CORE
    /* CPU1 retirement removes the extra headroom. New notes then use the
     * original budget; overload shedding still handles already-active work. */
    uint32_t selected=(uint32_t)settings_budget;
    return audio_worker_online?selected*vbudget_cpu1/VBUDGET:selected<16u?selected:16u;
#else
    return (uint32_t)settings_budget<16u?(uint32_t)settings_budget:16u;
#endif
#else
    return (uint32_t)settings_budget;
#endif
}
static uint8_t vtight;                                  /* voice_ceiling_early: admission held at what sounds */
static uint32_t voices_busy(void);
static uint32_t voice_ceiling_floor(void);
static uint32_t voice_budget(void)
{
    uint32_t b = voice_budget_max();
    b = vceil < b ? vceil : b;
    if (vtight) {                                       /* a new voice replaces one instead of adding load */
        uint32_t u = voices_busy(), f = voice_ceiling_floor();
        u = u > f ? u : f;
        b = u < b ? u : b;
    }
    return b;
}

/* Quiet tails hurry while the pool is nearly full (after JIANT FM's, 2026-11-28): a released voice under -20 dB
 * decays twice as fast and ends at -60 dB (not -72), so BUDGET finds a quiet voice to free before it has to take a
 * loud one. ADSR engines (FM6 and ORACLE end their voices by their own envelopes). mix_block sets it a block */
#define VHURRY_FROM ((1 << 24) / 10)                    /* -20 dB */
#define VHURRY_END ((1 << 24) / 1000)                   /* -60 dB */
static uint8_t voice_hurry;
static uint32_t voices_busy(void)                       /* budget units of all parts' sounding voices (not fading) */
{
    uint32_t p, i, n, u = 0;
    for (p = 0; p < NPART; p++) {
        for (i = n = 0; i < NVOICE; i++)
            n += trk[p].v[i].active && trk[p].v[i].stage != 4u;
        u += n * voice_units(&trk[p]);
    }
    return u;
}

/* audio.c: an emergency shed has just faded a voice: the ceiling is what still sounds, but never under half of BUDGET
 * (a shed caught between hits, with few voices ringing, held every part to one or two voices: #716's dropped snares).
 * Each part's protected voice is admitted past it anyway (voice_room) */
#define VCEIL_MIN 2u
#define VCEIL_LOW 154u                                  /* average load under 60 % (song.cpu_q8: 256 = a full half) */
#define VCEIL_HALVES 86u                                /* ... for 86 halves (~250 ms): one unit back */
#define VCEIL_HALVES_BUSY 344u                          /* at 60 % or more: one unit back per ~1 s without a new shed */
static uint32_t voice_ceiling_floor(void)
{
    uint32_t f = voice_budget_max() / 2u;
    return f > VCEIL_MIN ? f : VCEIL_MIN;
}
static void voice_ceiling_drop(void)
{
    uint32_t u = voices_busy(), f = voice_ceiling_floor();
    vceil = (uint8_t)(u > f ? u : f);
    vceil_wait = 0;
}

/* each half (audio.c): recover a unit per ~250 ms while the load stays under 60 %, per ~1 s above it (a load too
 * high for the voices back sheds again, which drops it again: a held ceiling stayed down for the rest of a busy
 * piece); let go at BUDGET */
static void voice_ceiling_tick(uint32_t load_q8)
{
    if (vceil == 0xFFu)
        return;
    if (++vceil_wait < (load_q8 >= VCEIL_LOW ? VCEIL_HALVES_BUSY : VCEIL_HALVES))
        return;
    vceil_wait = 0;
    if (++vceil >= voice_budget_max())
        vceil = 0xFFu;
}

/* The early ceiling (after JIANT's load governor): act before a shed, whose fade (or the late half before it) is the
 * click. Each half (audio.c shed_check, its load in %): over 70 % holds admission at the units sounding (never under
 * half of BUDGET) until a half under 65 %; three halves in a row over 75 % take a unit off the ceiling and restart its
 * recovery (voice_ceiling_tick). Test benches with fixed voices are left alone */
#define VTIGHT_ON 70u
#define VTIGHT_OFF 65u
#define VHOT 75u
#define VHOT_HALVES 3u
static uint8_t vhot_n;
static void voice_ceiling_early(uint32_t pct)
{
#if MELODEE_AUDIO_BENCH
    if (audio_bench_active())
        return;
#endif
    vtight = pct > VTIGHT_ON ? 1u : pct < VTIGHT_OFF ? 0u : vtight;
    if (pct <= VHOT) {
        vhot_n = 0;
        return;
    }
    if (++vhot_n < VHOT_HALVES)
        return;
    vhot_n = 0;
    uint32_t c = voice_budget(), u = voices_busy(), f = voice_ceiling_floor();
    c = u < c ? u : c;
    vceil = (uint8_t)(c > f + 1u ? c - 1u : f);
    vceil_wait = 0;
}

static uint32_t lowest_held(const track_t *t)           /* index of the lowest held note (the bass), NVOICE = none */
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && (low == NVOICE || t->v[i].note < t->v[low].note))
            low = i;
    return low;
}

/* the voice to give up for a new one (see the top); soft: only released voices and
 * extra voices of other non-POLY parts (also ones left after a mode change).
 * Returns its index, *pp its part; NVOICE = none */
/* a released voice's loudness, Q24, for the shedder (audio.c shed_voice): its envelope; a drum's is held at full
 * (eng_drum.c drum_amp), so its last block's peak instead (v->s[7], Q15): the quietest ringing tail goes first */
static int32_t voice_level(const track_t *t, const voice_t *v)
{
    if (t->engine == ENGI_DRUM) {
        int32_t pk = v->s[7] > 32767 ? 32767 : v->s[7];
        return pk << 9;
    }
    return v->env;
}
/* a drum hit not heard yet (eng_drum.c drum_note_on: DRUM_FRESH until its first block): never given up to make room
 * for a later hit (voice_victim); that hit gives way instead (voice_alloc), so at the ceiling a step's kick, snare
 * and hat don't leave only the last. (An emergency shed, audio.c, may still take it: it must free time.) */
static int voice_fresh(const track_t *t, const voice_t *v)
{
    return t->engine == ENGI_DRUM && v->s[7] > 32767;
}
static uint32_t voice_victim(const track_t *self, int soft, track_t **pp)
{
    uint32_t p, i, best = NVOICE, cat = 4;
    for (p = 0; p < NPART; p++) {
        track_t *t = &trk[p];
        uint32_t mode = trk_vmode(t);
        uint32_t low = mode == V_POLY ? lowest_held(t) : NVOICE;
        if (soft && t == self)
            continue;
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &t->v[i];
            uint32_t c;
            if (!v->active || v->stage == 4u || voice_fresh(t, v))
                continue;
            if (!v->gate)
                c = 1;                                  /* released: the quietest (then the oldest) */
            else if (mode != V_POLY && i > 0)
                c = 2;                                  /* extra UNISON, or a voice left by a mode / cap change */
            else if (!soft && mode == V_POLY && i != low)
                c = 3;                                  /* held, not the bass */
            else
                continue;
            if (c < cat || (c == cat && (c == 1u && v->env != (*pp)->v[best].env ? v->env < (*pp)->v[best].env
                                                                                : v->age < (*pp)->v[best].age))) {
                cat = c;
                best = i;
                *pp = t;
            }
        }
    }
    return best;
}

static uint32_t voice_kills;                            /* voices given up (budget, overload): console, hostsim */
static uint32_t voice_kills_part[NPART];                /* identify the audible victim, not only total load */
static void voice_kill(voice_t *v)                      /* fade out over the next block (env_tick stage 4) */
{
    uint32_t part = ((uintptr_t)v - (uintptr_t)trk) / sizeof(track_t);
    v->gate = 0;
    v->stage = 4;
    voice_kills++;
    if (part < NPART) voice_kills_part[part]++;
}

/* BUDGET's fade: a one-block (0.7 ms) ramp of a loud voice clicked (Reddit, 2026-11-27: clicks on the beat at a
 * low BUDGET); four blocks, ~2.9 ms, are a declick and cost three blocks of the voice's render */
#define KILL_FADE 4u
static void voice_capacity_kill(voice_t *v)
{
    capacity_steals++;
    voice_kill(v); /* preserve the legacy explicit-fade counter */
    v->kfade = KILL_FADE;
}

/* the budget is full: free room for a voice of part t. 0 = nothing to take (soft) */
static int voice_room(track_t *t, int soft)
{
    while (voices_busy() + voice_units(t) > voice_budget()) {
        track_t *vp = 0;
        uint32_t k = voice_victim(t, soft, &vp);
        if (k == NVOICE)
            return !soft;                               /* hard: over the budget (cannot happen: each of the
                                                         * NPART parts protects one voice at most) */
        voice_capacity_kill(&vp->v[k]);
    }
    return 1;
}

static voice_t *voice_reuse(track_t *t, voice_t *v)
{
    if (v->stage == 4u)
        voice_room(t, 0);                               /* its budget was taken before this block */
    return v;
}

/* POLY allocation (within the engine's voice cap). DRUM: reuse its lane; other engines: the same note.
 * Else a free voice: ROTATE takes
 * the next one round-robin (release tails ring out), REUSE (or any GLIDE) takes
 * the free voice whose last pitch is closest, so poly portamento moves each
 * voice the shortest way. Steal: the oldest released voice, else the oldest
 * held one, never the lowest held note (the bass). A free voice needs room in the
 * shared budget: when the voice to give up is one of this part's, it is restarted
 * in place instead. */
static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    const engine_t *e = ENGINES[t->engine];
    uint32_t i, np = trk_nvoice(t), best = np, low = np, nfree = 0;
    int32_t bd = 0x7FFFFFFF;
    if (e->alloc) {                                     /* the engine's own choice (FM6: Dexed's) */
        voice_t *v = &t->v[e->alloc(t, note) % np];
        if (!v->active || v->stage == 4u)
            voice_room(t, 0);
        return v;
    }
    if (!TESSERA_MIDI_ONLY && t->engine == ENGI_DRUM) {   /* (Tessera MIDI: drum_note_on never runs, so no lane
                                                         * has an owner and drum_reuse finds none; nor the 909) */
        voice_t *v = drum_reuse(t, note);
        if (v)
            return voice_reuse(t, v);
    }
    for (i = 0; i < np; i++) {
        if (t->v[i].active && t->v[i].note == note)
            return voice_reuse(t, &t->v[i]);
        nfree += !t->v[i].active;
    }
    while (nfree && voices_busy() + voice_units(t) > voice_budget()) {
        track_t *vp = 0;
        uint32_t k = voice_victim(t, 0, &vp);
        if (k < np && vp == t)
            return &t->v[k];                            /* our own: restart it in place (no click) */
        if (k >= NVOICE) {
            if (t->engine == ENGI_DRUM)
                return 0;                               /* a drum hit with nothing to give up: it gives way */
            break;
        }
        voice_capacity_kill(&vp->v[k]);
    }
    if (t->p[P_ALLOC] || t->p[P_GLIDE]) {
        int32_t target=micro_active(t)?clamp(micro_pitch(t,(int32_t)note),0,1270000)*16/10000:micro_chrom(t)?clamp(micro_chrom_pitch(t,note),0,1270000)*16/10000:(int32_t)note*16;
        for (i = 0; i < np; i++) {
            int32_t d = t->v[i].pitch_cur - target;
            if (t->v[i].active)
                continue;
            d = d < 0 ? -d : d;
            if (!t->v[i].pitch_cur)
                d = 0x7FFFFFF0;                          /* never played: last choice */
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    } else {
        for (i = 0; i < np && best == np; i++) {
            uint32_t k = (t->rr + i) % np;
            if (!t->v[k].active)
                best = k;
        }
        t->rr = (uint8_t)((best == np ? t->rr : best) + 1u) % np;
    }
    if (best < np)
        return &t->v[best];
    for (i = 0; i < np; i++)                             /* the lowest held note is protected */
        if (t->v[i].gate && (low == np || t->v[i].note < t->v[low].note))
            low = i;
    for (i = 0; i < np; i++)                             /* oldest released (not one fading out for another part) */
        if (!t->v[i].gate && t->v[i].stage != 4u && (best == np || t->v[i].age < t->v[best].age))
            best = i;
    if (best == np)
        for (i = 0; i < np; i++)                         /* oldest held, not the bass */
            if (i != low && (best == np || t->v[i].age < t->v[best].age))
                best = i;
    return voice_reuse(t, &t->v[best == np ? 0 : best]);
}

/* glide: RATE = a fixed speed, TIME = the same time for any interval */
static void glide_set(track_t *t, voice_t *v, int glide)
{
    if (!glide || !v->pitch_cur) {
        v->pitch_cur = v->pitch16;
        v->gstep = 0;
        return;
    }
    if (t->p[P_GLMODE]) {
        int32_t d = v->pitch16 - v->pitch_cur, ticks = 1 + t->p[P_GLIDE] * t->p[P_GLIDE] / 8;
        d = d < 0 ? -d : d;
        v->gstep = d / ticks > 0 ? d / ticks : 1;
    } else {
        v->gstep = 0;
    }
}

/* Keep each sounding voice's pitch after SCL/ROOT/QNT changes, including release tails. */
static void voice_scale_pitch(const track_t *t, voice_t *v, uint32_t note)
{
    if (micro_active(t) || micro_chrom(t)) {            /* (micro_chrom: QNT OFF, the keys a piano's, tuned) */
        int32_t pitch = clamp(micro_active(t) ? micro_pitch(t, (int32_t)note) : micro_chrom_pitch(t, note), 0, 1270000);
        v->pitch16 = pitch * 16 / 10000;
        v->scale_fine = (pitch * 16 - v->pitch16 * 10000) * 2367 / 1600000;
    } else {
        v->pitch16 = (int32_t)note * 16;
        v->scale_fine = 0;
    }
}

#if TESS_MPE
/* the MIDI note-on being played (midi_control.c midi_event, around midi_note_event): its channel + 1 (0: none, the
 * sequencer's or a generator's), key, and its channel's pressure and CC74 so far; a voice started meanwhile keeps them */
static uint8_t mpe_on_ch, mpe_on_key, mpe_on_at, mpe_on_sl;
static int16_t mpe_on_bend;                         /* .. its channel's bend so far, Q8 semitones */
static void voice_mpe_take(voice_t *v)
{
    v->mch = mpe_on_ch;
    v->mkey = mpe_on_key;
    v->mat = mpe_on_at;
    v->msl = mpe_on_sl;
    v->mbt = mpe_on_bend;
    v->mtune = 0;
    v->mbq8 = mpe_on_bend;                          /* (from where its channel is: no glide in) */
}
#endif
static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int glide)
{
    AP_START(attack_start);
    const engine_t *e = ENGINES[t->engine];
    int sounding = v->active && v->stage != 0;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    int32_t s0 = v->s[0], s1 = v->s[1], s4 = v->s[4], s5 = v->s[5], s6 = v->s[6], s7 = v->s[7];
    uint32_t keep = e->keep;
    capacity_steals+=(uint32_t)(sounding && (v->note!=note || !v->gate));
    voice_was = (uint8_t)(!v->active ? 0u : v->gate ? 2u : 1u);
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->gate = 1;
    v->active = 1;
    v->stage = 1;
    v->kfade = 0;
    v->age = ++vage;
    voice_scale_pitch(t, v, note);
    v->mvel = t->m_vel;                                 /* mod.c: the note's VEL and RAND */
    v->mrnd = t->m_rnd;
#if TESS_MPE
    voice_mpe_take(v);
#endif
    t->m_vi = (uint8_t)(v - t->v);
    glide_set(t, v, glide);
    if (!sounding) {
        v->env = 0;
        v->env_out = 0;
        v->side = t->sp_alt; t->sp_alt ^= 1u;
#if MELODEE_VSTAGE
        vs_voice_reset((uint32_t)(t - trk), (uint32_t)(v - t->v));
#endif
    }                                                   /* sounding: the attack starts from the current level */
    if (!eng_state_prepare(t)) { v->active = v->gate = 0; return; }
    e->note_on(t, v);
    AP_END(AP_ATTACK,attack_start);
    if (sounding && !e->sampled) {                     /* retrigger / steal: keep phases and filter */
        v->ph[0] = ph0;                                 /* states (resetting them clicks) */
        v->ph[1] = ph1;
        v->ph[2] = ph2;
        if (keep & 0x01u)                               /* engine_t.keep: the slots the engines use */
            v->s[0] = s0;
        if (keep & 0x02u)
            v->s[1] = s1;
        if (keep & 0x10u)
            v->s[4] = s4;
        if (keep & 0x20u)
            v->s[5] = s5;
        if (keep & 0x40u)
            v->s[6] = s6;
        if (keep & 0x80u)
            v->s[7] = s7;
    }
}

/* MONO / LEGATO / UNISON: one note on one voice (NPOLY for UNISON, or the
 * engine's voice cap, spread by DETUNE over the same width) */
static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t mode = (uint32_t)t->p[P_VOICE], nv = mode == V_UNISON ? trk_nvoice(t) : 1u, i;
    for (i = 0; i < nv; i++) {
        voice_t *v = &t->v[i];
        int32_t k = 2 * (int32_t)i - (int32_t)(nv - 1u);   /* -7 .. 7 */
        if (nv > 1u && nv != NPOLY)
            k = k * (NPOLY - 1) / (int32_t)(nv - 1u);       /* other counts: the outer ones as wide */
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;   /* up to ~±40 cents */
        if (retrig || !v->active || !v->gate) {
            if ((!v->active || v->stage == 4u) && !voice_room(t, i > 0))
                continue;                                   /* no room for this extra UNISON voice */
            /* level: about the same sum for 8 or 4 voices at random phases */
            voice_start(t, v, note, nv >= NPOLY ? vel * 36u / 100u : nv > 1u ? vel / 2u : vel, glide);
            v->side = (uint8_t)(i & 1u);
            if (nv > 1u && i && !ENGINES[t->engine]->sampled) {   /* random start phases: */
                static uint32_t seed = 0x1234567u;          /* in phase they stack, evenly spread they cancel */
                seed = seed * 1664525u + 1013904223u;
                v->ph[0] += seed;
            }
        } else {                                            /* legato: new pitch, same envelope */
            v->note = (uint8_t)note;
            voice_scale_pitch(t, v, note);
            v->mvel = t->m_vel;
            v->mrnd = t->m_rnd;
#if TESS_MPE
            voice_mpe_take(v);                          /* (MPE legato: the new note's channel from here) */
#endif
            if (vel > v->vel && nv == 1u)
                v->vel = (uint8_t)vel;
            glide_set(t, v, glide);
            if (ENGINES[t->engine]->legato)
                ENGINES[t->engine]->legato(t, v);
        }
    }
    t->mono_note = (uint8_t)note;
}

/* the note the mono stack asks for (PRIO: LAST / LOW / HIGH), 0 = none */
static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = t->mono_stack[t->nmono - 1u];
    for (i = 0; i < t->nmono; i++) {
        if (t->p[P_PRIO] == 1 && t->mono_stack[i] < n)
            n = t->mono_stack[i];
        if (t->p[P_PRIO] == 2 && t->mono_stack[i] > n)
            n = t->mono_stack[i];
    }
    return n;
}

static void mono_remove(track_t *t, uint32_t note)
{
    uint32_t j, k = 0;
    for (j = 0; j < t->nmono; j++)
        if (t->mono_stack[j] != note)
            t->mono_stack[k++] = t->mono_stack[j];
    t->nmono = (uint8_t)k;
}

static void mono_push(track_t *t, uint32_t note)       /* the latest key on top (full: the oldest goes) */
{
    mono_remove(t, note);
    if (t->nmono >= NVOICE)
        mono_remove(t, t->mono_stack[0]);
    t->mono_stack[t->nmono++] = (uint8_t)note;
}

/* SID's MODEL C64 in POLY: the keys held (the mono stack) are the chord its one voice arpeggiates (eng_sid.c) */
#if MELODEE_SID
static int trk_chord(const track_t *t) { return ENGINES[t->engine] == &ENG_SID && sid_chord(t); }
#else
#define trk_chord(t) 0
#endif

#if TESS_KIT_FROM
static uint32_t tess_kit_from(uint32_t tr);            /* tessera.c: KIT FROM, 0 its own, 1..8 that track's */
/* the track whose voices play t's notes: KIT FROM's DRUM track when t is DRUM too and points at another (one step: a
 * kit track's own KIT FROM moves only its own hits), else t. Its sound, pads, chokes, level and FX then play them */
static track_t *kit_track(track_t *t)
{
    uint32_t k = tess_kit_from((uint32_t)(t - trk));
    if (!k || k > NTRK || &trk[k - 1u] == t || ENGINES[eng_idx(t->eng_req)] != &ENG_DRUM ||
        ENGINES[eng_idx(trk[k - 1u].eng_req)] != &ENG_DRUM)
        return t;
    return &trk[k - 1u];
}
/* the tracks whose hits track ti's kit plays (a bit each): its mixer channel then carries theirs too, so MUTE, SOLO
 * and ENTRIES act on its own hits as they start (trk_note_on_work) and the channel stays open for theirs (mix.c) */
static uint32_t kit_lend(uint32_t ti)
{
    uint32_t m = 0, k;
    for (k = 0; k < NTRK; k++)
        if (k != ti && kit_track(&trk[k]) == &trk[ti])
            m |= 1u << k;
    return m;
}
#else
#define kit_track(t) (t)
#endif
static void trk_note_on_voices(track_t *t, uint32_t note, uint32_t vel)   /* (KIT FROM: the mute already asked) */
{
    uint32_t any = 0, i, mode = trk_vmode(t);
#if !TESS_KIT_FROM
    if (t->p[P_MUTE])
        return;
#endif
    if (t->xf_on || t->eng_req != t->engine) {          /* engine switch under way: after the fade */
        for (i = 0; i < t->xp_n && t->xp_note[i] != note; i++)
            ;
        if (i == t->xp_n && t->xp_n < 4u)
            t->xp_n++;
        i = i < t->xp_n ? i : t->xp_n - 1u;             /* (full: the last one is replaced) */
        t->xp_note[i] = (uint8_t)note;
        t->xp_vel[i] = (uint8_t)vel;
        return;
    }
    mod_note(t, note, vel);                             /* the matrix's VEL / KEY / RAND */
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].gate;
    if (!any) {                                        /* fresh phrase: LFO retrigger (TRIG NOTE) and fade */
        if (!LFO_FREE(t))
            t->lfo_ph = LFO_PH0(t);
        t->lfo_fade = t->p[P_LFADE] ? 0 : 32767;       /* (FADE 0: no fade-in to restart. 0 left the LFO out for a
                                                     * block, a step and back: a click on a note still releasing) */
    }
    if (mode == V_POLY) {
        AP_START(alloc_start);voice_t *v = voice_alloc(t, note);AP_END(AP_ALLOC,alloc_start);
        if (!v) {                                       /* a drum hit with no room: dropped (voice_alloc) */
            admission_rejections++;
            return;
        }
        if (!trk_chord(t) || !any)
            t->nmono = 0;                               /* no stale mono stack after a mode change */
        if (trk_chord(t))
            mono_push(t, note);                         /* C64: the chord grows (the new note sounds first) */
        t->mono_note = 0;
        v->fine = 0;
        voice_start(t, v, note, vel, t->p[P_GLIDE] != 0 && !ENGINES[t->engine]->oneshot);
        return;
    }
    {
        uint32_t sounding = t->mono_note && t->v[0].active && t->v[0].gate, want;
        mono_push(t, note);
        if (ENGINES[t->engine]->mono_key)
            ENGINES[t->engine]->mono_key(t, note);
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;                                     /* LOW / HIGH priority: this key does not win */
        if (mode == V_MONO)                             /* MONO: always retrigger, glide when GLIDE is set */
            mono_play(t, want, vel, 1, t->p[P_GLIDE] != 0 || t->slide_glide);
        else                                            /* LEGATO / UNISON: glide only between held notes */
            mono_play(t, want, vel, !sounding, sounding && (t->p[P_GLIDE] != 0 || t->slide_glide));
    }
}

#if TESS_KIT_FROM
static void trk_note_on_work(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    if (t->p[P_MUTE] || (track_solo && !(track_solo >> ti & 1u) && kit_lend(ti)))   /* (a kit lent: SOLO here, its */
        return;                                                                     /* channel open for the others) */
    trk_note_on_voices(t, note, vel);
}
#else
#define trk_note_on_work trk_note_on_voices
#endif

static void midi_out_on(const track_t *t, uint32_t note, uint32_t vel);   /* seq.c midi_out.c: MIDI OUT */
static void midi_out_off(const track_t *t, uint32_t note);
#if TESSERA_MIDI_ONLY
static void tm_gate(const track_t *t, uint32_t note, uint32_t on);   /* midi_out.c: the envelope's gate */
#endif
static void midi_out_flush(uint32_t k);

static int tess_sound_off(const track_t *t);           /* tessera.c: SOUND OFF, MIDI OUT and the mods only */
static int entries_note(const track_t *t, uint32_t note);   /* tessera.c entries.c: 0 while Entries has it out */
static uint32_t entries_vel(const track_t *t, uint32_t vel);   /* entries.c: MIDI OUT's velocity, faded with a FADE */
static void land_note(const track_t *t, uint32_t note, uint32_t vel);   /* land_feed.c: LANDSCAPE's drops */
#if TESS_OXI && !TESSERA_MIDI_ONLY
static int oxi_note_on(track_t *t, uint32_t note, uint32_t *vel);   /* midi_out.c: SWELL, GROOVE, ROLL (0: held back) */
#endif
#if TESS_SCR_COUNT > 1
static volatile uint8_t t2_note[NTRK];                 /* a note started on track k since TRACKS last looked (ui_tracks.c) */
#endif
#if TESS_OXI
static int krun_shut(const track_t *t, uint32_t note);   /* midi_control.c: KEY TRNS RUN HELD, no key held */
#endif
static void trk_note_on(track_t *t,uint32_t note,uint32_t vel)
{
#if TESS_OXI
    if (vel && krun_shut(t, note))
        return;
#endif
#if TESS_SCR_COUNT > 1
    if (vel && !t->p[P_MUTE])
        t2_note[(uint32_t)(t - trk) % NTRK] = 1;
#endif
    if (!entries_note(t, note) || cord_play_shut((uint32_t)(t - trk)))   /* (PLAY shut by its mods: cord.c) */
        return;
#if TESS_FLOURISH
    if (vel && (fl_shut >> ((uint32_t)(t - trk) % NTRK) & 1u))   /* (FLOURISH's DROP: no sound, the generator moves on) */
        return;
#endif
    vel = cord_vel((uint32_t)(t - trk), vel);          /* (VELO as its mods move it: cord.c) */
#if TESS_OXI && !TESSERA_MIDI_ONLY
    if (!oxi_note_on(t, note, &vel)) return;
#endif
    land_note(t, note, vel);
    midi_out_on(t, note, entries_vel(t, vel));         /* (only MIDI OUT's: the voice's level fades in the mix) */
#if TESSERA_MIDI_ONLY
    if (vel && !t->p[P_MUTE]) tm_gate(t, note, vel);   /* (on: its velocity, crow ii's level) */
#endif
#if CORE_OUT_HOOKS
    if (out_note_hook && !t->p[P_MUTE])               /* (a platform's own outs: Andamento's CV / gate) */
        out_note_hook(t, note, vel ? vel : 1u);
#endif
    if (!tess_sound_off(t)) {
#if TESS_KIT_FROM
        track_t *k = kit_track(t);
        if (k != t) {                                   /* (KIT FROM: its MUTE and SOLO here, the rest on the kit's
                                                         * track) */
            if (!t->p[P_MUTE] && !(track_solo && !(track_solo >> (uint32_t)(t - trk) % NTRK & 1u)))
                trk_note_on_voices(k, note, vel);
            return;
        }
#endif
        trk_note_on_work(t,note,vel);
    }
}

static void trk_note_off(track_t *t, uint32_t note)
{
    uint32_t i, k = 0, mode = trk_vmode(t);
#if MELODEE_SID
    uint32_t chord = trk_chord(t), held = 0;
#endif
    midi_out_off(t, note);
#if TESSERA_MIDI_ONLY
    tm_gate(t, note, 0);
#endif
#if CORE_OUT_HOOKS
    if (out_note_hook)
        out_note_hook(t, note, 0);
#endif
#if TESS_KIT_FROM
    if (kit_track(t) != t) {                            /* (KIT FROM: its hit's voice is on the kit's track) */
        track_t *k = kit_track(t);
        for (i = 0; i < NVOICE; i++)
            if (k->v[i].gate && k->v[i].note == note) {
                k->v[i].gate = 0;
                k->v[i].stage = 3;
            }
        return;
    }
#endif
    for (i = 0; i < t->xp_n; i++)                       /* not sounding yet (engine switch): forget it */
        if (t->xp_note[i] != note) {
            t->xp_note[k] = t->xp_note[i];
            t->xp_vel[k++] = t->xp_vel[i];
        }
    t->xp_n = (uint8_t)k;
#if MELODEE_SID
    for (i = 0; i < t->nmono; i++)
        held |= t->mono_stack[i] == note;
#endif
    mono_remove(t, note);                              /* a mode change must not retain a released key */
    if (mode != V_POLY) {
        uint32_t nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (next) {                                 /* fall back to a held note, legato */
                mono_play(t, next, t->v[0].vel, 0, t->p[P_GLIDE] != 0);
            } else {
                for (i = 0; i < nv; i++)
                    if (t->v[i].gate) {
                        t->v[i].gate = 0;
                        t->v[i].stage = 3;
                    }
                t->mono_note = 0;
            }
        }
    }
    /* a fallback above already has its new pitch; a C64 chord (v[0]) ends with its last key, whichever note sounds */
    for (i = 0; i < NVOICE; i++)
#if MELODEE_SID
        if (t->v[i].gate && (chord && !i ? !t->nmono && (held || t->v[0].note == note) : t->v[i].note == note)) {
#else
        if (t->v[i].gate && t->v[i].note == note) {
#endif
            t->v[i].gate = 0;
            t->v[i].stage = 3;
        }
}

static void trk_all_off(track_t *t)
{
    uint32_t i;
    midi_out_flush((uint32_t)(t - trk));
#if TESSERA_MIDI_ONLY
    tm_gate(t, 255u, 0);                                /* (the envelope lets go too) */
#endif
    for (i = 0; i < NVOICE; i++) {
        t->v[i].gate = 0;
        t->v[i].stage = t->v[i].active ? 3 : 0;
    }
    t->nmono = 0;
    t->mono_note = 0;
    t->xp_n = 0;
}

/* engine switch, at each block start (events_block), before any note of the block. The UI writes
 * eng_req and the new engine's P_E0..P_E7 together (IRQ off). The part's sounding voices (released by
 * the preset change) then fade out over XF_BLOCKS blocks on the old engine, rendered with its own
 * parameters (pe_old: an engine never reads another engine's values, which index its tables); only
 * then the engine switches and the notes that came during the fade start on it. A part with nothing
 * sounding switches at once. */
#define XF_BLOCKS 4u                                    /* 4 x 32 samples: 2.9 ms */
static void engine_block(track_t *t)
{
    uint32_t i, any = 0;
    if (t->xf_on || t->eng_req != t->engine) {
        if (!t->xf_on) {
            for (i = 0; i < NVOICE; i++)
                any |= t->v[i].active;
            if (any) {
                t->xf_on = 1;
                t->xf = XF_BLOCKS;
                return;
            }
        } else if (t->xf) {
            return;                                     /* still fading (track_render counts down) */
        }
        for (i = 0; i < NVOICE; i++) {                  /* faded to 0: gone */
            voice_t *v = &t->v[i];
            v->active = v->gate = 0;
            v->stage = 0;
            v->env = v->env_out = 0;
        }
        if (t->engine != eng_idx(t->eng_req))           /* another engine: its state as at power-on */
            eng_state_clear((uint32_t)(t - trk));
        t->engine = eng_idx(t->eng_req);
        t->xf_on = 0;
        t->nmono = 0;
        t->mono_note = 0;
        {
            uint32_t n = t->xp_n;
            t->xp_n = 0;
            for (i = 0; i < n; i++)
                trk_note_on(t, t->xp_note[i], t->xp_vel[i]);
        }
    }
    for (i = 0; i < 8u; i++)                            /* the engine's own values, for a later fade */
        t->pe_old[i] = t->p[P_E0 + i];
}

/* one control tick (CTL samples) of the amplitude envelope; returns Q15 */
static int32_t env_tick(track_t *t, voice_t *v)
{
    const int16_t *p = t->p;
    int32_t sus = (int32_t)p[P_SUS] << 17;              /* Q24 */
    switch (v->stage) {
    case 1:
        v->env += (int32_t)ENV_LIN[p[P_ATK] & 127];
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        v->env += mulq16(sus - v->env, ENV_EXP[p[P_DEC] & 127]);
        break;
    case 3:
        v->env -= mulq16(v->env, ENV_EXP[p[P_REL] & 127]);
        if (voice_hurry && v->env < VHURRY_FROM)        /* the pool nearly full: a quiet tail goes twice as fast */
            v->env -= mulq16(v->env, ENV_EXP[p[P_REL] & 127]);
        if (v->env < (voice_hurry ? VHURRY_END : 1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:                                             /* given up for another part: this block fades it */
        if (v->kfade > 1u) {                            /* (BUDGET's: held, scaled down in track_render_audio) */
            v->kfade--;
            break;
        }
        v->kfade = 0;
        v->env = 0;
        v->stage = 0;
        v->active = 0;
        break;
    default:
        v->env = 0;
        break;
    }
    return v->env >> 9;
}

/* SPREAD (#148, mix.c mix_spread): while spread_on (mix_part sets it for the part it renders), track_render renders the
 * voices of side 0 into spread_buf and the others into out, then adds spread_buf to out: out is every voice, as always
 * (the engines add into either the same way), spread_buf the left ones. A cost per block, none per voice */
static uint8_t spread_on;
static int32_t spread_storage[CTL];
static int32_t *spread_buf=spread_storage;
static __attribute__((noinline)) void spread_clear(void)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        spread_buf[i] = 0;
}
static __attribute__((noinline)) void spread_sum(int32_t *out)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        out[i] += spread_buf[i];
}

/* render one block of a part into out (cleared here); returns the voices rendered */
/* Channel bend is live performance state, outside projects/presets. Q8 semitones. */
static int32_t midi_bend_q8[NTRK], midi_bend_target[NTRK];
static struct { int16_t cents; uint8_t valid; int32_t pitch, fine; } tune_cache;
static __attribute__((noinline)) void tune_cache_update(void)
{
    tune_cache.cents=song.g[G_TUNE];tune_cache.valid=1;
    /* TUNE in cents: whole 1/16 semitones plus the exact residual. */
    tune_cache.pitch=song.g[G_TUNE]>=0?song.g[G_TUNE]*16/100:-((-song.g[G_TUNE]*16+99)/100);
    tune_cache.fine=(song.g[G_TUNE]*16-tune_cache.pitch*100)*2367/16000;
}
typedef struct {
    track_t *track;voice_t *voice;const engine_t *engine;vmod_t modulation;uint32_t n;
    int16_t engine_params[8],lane_params[DV_NLANE];
} engine_batch_t;
_Static_assert(sizeof(engine_batch_t)<=AUDIO_BATCH_BYTES,"Engine batch descriptor");
static void engine_batch_kernel(const void *data,int32_t *pcm)
{
    const engine_batch_t *j=data;int16_t params[P_COUNT];
    for(uint32_t k=0;k<8u;k++)params[P_E0+k]=j->engine_params[k];
    for(uint32_t k=0;k<DV_NLANE;k++)params[P_LN0+k]=j->lane_params[k];
    if(j->engine==&ENG_DRUM){dr_scratch_t scratch;drum_render_into(j->track,j->voice,pcm,j->n,&j->modulation,&scratch,params);}
#if TRIO_ON
    else if(j->engine==&ENG_TRIO)trio_render_p(params,j->voice,pcm,j->n,&j->modulation);
#endif
#if MELODEE_SID
    else if(j->engine==&ENG_SID)sid_render_into(j->track,j->voice,pcm,j->n,&j->modulation,params);
#endif
    else j->engine->render(j->track,j->voice,pcm,j->n,&j->modulation);
}

static inline void engine_join(void) {}
static void engine_render(track_t *t,voice_t *v,const engine_t *e,int32_t *out,uint32_t n,const vmod_t *m)
{
    /* DRUM, TRIO and SID voices go to the batch (CPU1 when it is online): their state is the voice's own, the settings a
     * copy taken here */
    if(audio_batch_active && (e==&ENG_DRUM || (TRIO_ON && e==&ENG_TRIO) || ENG_IS_SID(e))){
        engine_batch_t j;j.track=t;j.voice=v;j.engine=e;j.modulation=*m;j.n=n;
        for(uint32_t k=0;k<8u;k++)j.engine_params[k]=t->p[P_E0+k];
        for(uint32_t k=0;k<DV_NLANE;k++)j.lane_params[k]=t->p[P_LN0+k];
        audio_batch_push(engine_batch_kernel,&j,sizeof j,out,n,ENG_IS_SID(e)||drum_issid(t)||e!=&ENG_DRUM?AP_TRIO:drum_is909(t)?AP_909:AP_808);return;
    }
    e->render(t,v,out,n,m);
}

/* Keep the per-voice renderer separate from the bus/ISR loops. This bounds
 * the ISR's code footprint and permits an independent target cost check. */
static __attribute__((noinline)) uint32_t track_render_audio(track_t *t, int32_t *out, uint32_t n, int clear_idle)
{
    const engine_t *e = ENGINES[t->engine];
    const int16_t *p = t->p;
    uint32_t i;
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    int32_t tune, tune_fine;
    int32_t bend, bend16, bend_fine;
    uint32_t ti = (uint32_t)(t - trk);
    if (ENGINES[eng_idx(t->eng_req)] == &ENG_DRUM) {
        midi_bend_q8[ti] = midi_bend_target[ti] = 0;
    } else {
        int32_t d = midi_bend_target[ti] - midi_bend_q8[ti];
        /* ~6 ms smoothing, with an exact landing (no permanent small offset). */
        midi_bend_q8[ti] += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);
    }
    uint32_t nr = 0, fade = t->xf_on && t->xf;
    uint32_t live=0;
    for (i=0;i<NVOICE;i++) if(t->v[i].active){live=1;break;}
    int16_t pe_new[8];
    if(live || clear_idle)for (i = 0; i < n; i++)out[i] = 0;
    if (mod.on && mod.ldep < 32767) lfo = mulq15(lfo, mod.ldep);
    if (spread_on) spread_clear();
    if ((live || e->block || e->post) && !eng_state_prepare(t)) return 0;
    if (fade)                                           /* engine switch: the old engine, its own values */
        for (i = 0; i < 8u; i++) {
            pe_new[i] = t->p[P_E0 + i];
            t->p[P_E0 + i] = t->pe_old[i];
        }
    AP_START(control_start);
    track_lfo_tick(t);
    if (e->block)                                       /* the engine's per-part work (WHEEL: bars, rotor) */
        e->block(t);
    AP_END(AP_TRACK_CONTROL,control_start);
    if(!live){
        /* FM6's block keeps ghost envelopes running; its post resets the DC
         * filter. LFO, bend and switch fades also continue on silent tracks. */
        if(e->post)e->post(t,out,n,0);
        goto track_render_done;
    }
    if(!tune_cache.valid || tune_cache.cents!=song.g[G_TUNE])tune_cache_update();
    tune=tune_cache.pitch;tune_fine=tune_cache.fine;
    bend = midi_bend_q8[ti];
    bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
    bend_fine = (bend - bend16 * 16) * 2367 / 2560;
#if TESS_MPE
    int32_t tbend16 = bend16, tbend_fine = bend_fine, bend_on = ENGINES[eng_idx(t->eng_req)] != &ENG_DRUM;
#endif
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        vmod_t m;
        int32_t env, pitch;
        if (!v->active)
            continue;
        {
            AP_START(env_start);
            env = env_tick(t, v);
            if (e->ownenv && v->active) {               /* the engine's envelopes (FM6): they end the voice */
                if (e->done(t, v)) {                    /* its last block, faded out (the engine's state goes on */
                    v->active = v->gate = 0;            /* one more block, as Dexed's) */
                    v->stage = 0;
                    v->env = 0;
                    env = 0;
                } else {
                    v->env = 1 << 24;                   /* (the ADSR's release never ends it) */
                    env = 32767;
                }
            }
            if (e->amp)                                 /* the engine's own amplitude curve */
                env = e->amp(t, v, env);
            if (v->kfade && v->stage == 4u)             /* BUDGET's fade: 3/4, 2/4, 1/4, then env_tick's 0 */
                env = env * (int32_t)v->kfade / (int32_t)KILL_FADE;
            m.envq15 = e->ownenv ? 0 : env;
#if MELODEE_SID
            if (e == &ENG_SID)                          /* the chip's envelope counter (ENV3): ENV DEST, the matrix */
                m.envq15 = sid_env_q15(t, v);
#endif
#if MELODEE_PHASE
            if (e == &ENG_PHASE)                        /* DCA 1 (eng_phase.c): ENV DEST, the matrix */
                m.envq15 = phase_env_source(t, v);
#endif
#if MELODEE_VSTAGE
            m.amp1 = e->ownenv ? env : mulq15(env, vs_vel_gain(ti, v->vel));
#else
            m.amp1 = e->ownenv ? env : mulq15(env, v->vel * 258);
#endif
            if (p[P_LD_AMP])
                m.amp1 = mulq15(m.amp1, 32767 - mulq15(p[P_LPOL] ? lfo : (lfo + 32768) >> 1, p[P_LD_AMP] * 258));
            if (fade)                                   /* linear to 0 over the fade */
                m.amp1 = m.amp1 * (int32_t)(t->xf - 1u) / (int32_t)XF_BLOCKS;
            m.amp0 = v->env_out;
            v->env_out = m.amp1;
            AP_END(AP_ENVELOPE,env_start);
        }
        if (v->pitch_cur != v->pitch16) {               /* glide */
            int32_t d = v->pitch16 - v->pitch_cur;
            int32_t st = v->gstep ? v->gstep : (int32_t)(ENV_LIN[(p[P_GLIDE] ? p[P_GLIDE] : 40) & 127] >> 14);   /* slide: ~45 ms */
            if (st < 1)
                st = 1;
            v->pitch_cur += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
        }
        if (!env && !m.amp0 && v->stage == 2 && !e->sampled)
            continue;                                   /* held at a silent sustain (SUS 0): nothing to render */
#if TESS_MPE
        if (v->mch && bend_on) {                        /* a note from MIDI: its own channel's bend and TUNING */
            int32_t d = (int32_t)v->mbt + v->mtune - v->mbq8;
            v->mbq8 += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);   /* (as the track's) */
            bend16 = v->mbq8 >= 0 ? v->mbq8 / 16 : -((-v->mbq8 + 15) / 16);
            bend_fine = (v->mbq8 - bend16 * 16) * 2367 / 2560;
        } else {
            bend16 = tbend16;
            bend_fine = tbend_fine;
        }
#endif
        pitch = v->pitch_cur + tune + bend16 + ((lfo * p[P_LD_PIT] * 3) >> 15) + ((m.envq15 * p[P_ED_PIT] * 3) >> 15);
        m.pitch16 = clamp(pitch, 0, 2047);
        m.inc = tuned_pitch_inc(m.pitch16);
        m.fine = v->fine + v->scale_fine + tune_fine + bend_fine;
        if (m.fine)             /* residual below 1/16 semitone */
            m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
        m.cutoff = ((lfo * p[P_LD_FLT]) >> 7) + ((m.envq15 * p[P_ED_FLT]) >> 7);
        if (v->vel > 110)                               /* accent opens the filter with the env */
            m.cutoff += (m.envq15 * 24) >> 7;
        m.shape = (64 << 8) + ((lfo * p[P_LD_SHP]) >> 7) + ((m.envq15 * p[P_ED_SHP]) >> 7);
        if (mod.on){
            AP_START(mod_start);mod_voice(t,v,&m,m.fine);AP_END(AP_MODULATION,mod_start);
        }
        /* 1/16 st and 1/4096 -> Q24 octaves: the voice's own offset (the matrix's pitch too), without TUNE and bend */
        m.plog = (m.pitch16 - tune - bend16 - (int32_t)v->note * 16) * 87381 + (m.fine - tune_fine - bend_fine) * 5909;
#if MELODEE_VSTAGE
        if (vs_on(ti) && !(audio_batch_active && e == &ENG_DRUM)) {   /* the shared stage (vstage.c) */
            int32_t vb[CTL], *dst = spread_on > v->side ? spread_buf : out, cut = vs_cutoff(ti, m.cutoff, m.pitch16);
            vmod_t mu = m;
            uint32_t k;
            if (vs_filter_on(ti))
                mu.cutoff = 0;                          /* (the cutoff modulation is the filter's now) */
            if (!e->ownenv)
                mu.amp0 = mu.amp1 = 32767;              /* full amplitude; the ramp after the filter and drive */
            for (k = 0; k < n; k++)
                vb[k] = 0;
            engine_render(t, v, e, vb, n, &mu);
            vs_voice(ti, i, vb, n, cut, &m, !e->ownenv);
            for (k = 0; k < n; k++)
                dst[k] += vb[k];
        } else
#endif
        engine_render(t,v,e,spread_on>v->side?spread_buf:out,n,&m);
        nr++;
    }
    engine_join();
    if (spread_on) fm6_join();
    if (spread_on && !audio_batch_active) spread_sum(out);
    if (e->post && !audio_batch_active)
        e->post(t, out, n, nr);
track_render_done:
    if (fade) {
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = pe_new[i];
        t->xf--;
    }
    return nr;
}
/* a part no one hears (mix.c mix_unheard): its voices make no sound. A released one ends now; a held one keeps its
 * place, still, and goes on when the part is heard again (a note off ends it in the meantime). The part's LFO, its
 * engine's block and an engine switch's fade go on, as on a silent part (#586) */
static uint32_t track_render_unheard(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t i, held = 0;
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        if (!v->active)
            continue;
        if (v->gate)
            held |= 1u << i;
        else
            v->stage = 0, v->env = v->env_out = 0;
        v->active = 0;
    }
    track_render_audio(t, out, n, 0);
    for (i = 0; i < NVOICE; i++)
        if ((held >> i) & 1u)
            t->v[i].active = 1;
    return 0;
}
/* Direct callers receive a cleared buffer even for silence. The mixer can
 * omit that write when neither a DIST tail nor a stutter needs the zeros. */
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    return track_render_audio(t,out,n,1);
}
