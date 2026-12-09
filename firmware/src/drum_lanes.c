/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* The drum lanes (Tessera MIDI's B4, Cosmati's and the Daisy's too: core.h TESS_DLANES; included by seq.c). A drum track (the DRUM engine's grid, a STEP track) has 8 lanes,
 * each with its own settings (tessera.h tess_dlane_t; SEQ > LANE, LANE+): all 0, the lane is the grid as ever.
 *   NOTE, CH, NUDGE: MIDI OUT's (midi_out.c: the note, channel and lateness the lane's notes go out with; any drum
 *   note of the track, a generator's on a lane too). An ATLAS track that is not a drum track has these three only.
 *   CHANCE, COND: on top of the step's, for every hit of the lane.
 *   LEN, DIV, EUCL, RATCH: the lane is FREE, played here instead of by the step (seq_step leaves its hits out): its own
 *   playhead over LEN steps of the grid (from the first; TRACK: the track's LEN, the track's step then, DIR too), each
 *   step DIV long (TRACK: in step with the track, its swing; else its own clock from the track's first step), the
 *   grid's hit at the lane's step or EUCL's hits over LEN, rotated ROT, each RATCH times (STEP: the step's) in equal
 *   parts of the step, from the step's NUDGE on (a NUDGE early: that much before its line, dl_early). The step's CHANCE,
 *   condition and accent apply to a grid hit; EUCL's hits have only the lane's.
 * Notes go out through trk_note_on / trk_note_off as the grid's do (mutes, MIDI FX, the DRUM MAP), half a hit long.
 * Outside Tessera MIDI: no MIDI OUT's NOTE, CH, NUDGE (kept in the record, unused) and no X1..X4; an ATLAS track has
 * no lanes. */
#if TESS_DLANES
static int seq_cond_met(const track_t *t, const step_t *s);
_Static_assert(TESS_DL_N == NLANE && __builtin_offsetof(tess_dlane_t, nudge) == TX_DL_NUDGE - TX_DL_NOTE,
               "a drum lane's fields in its ids' order (tessera.c tessera_param_get)");

/* a track with lanes: a drum track, or any track whose MODE is ATLAS (its kick, snare, hat and fourth part are lane
 * notes): there only MIDI OUT's NOTE, CH and NUDGE apply (no grid to play FREE, CHANCE or COND); SEQ > LANE and LANE+
 * show for both (ui.c). The user, 2026-12-01: ATLAS on tracks 5..8 into an EP-40, each drum on its own channel */
static int dl_track(const track_t *t, uint32_t k)
{
#if TESSERA_MIDI_ONLY
    return k < TESSERA_TRACKS && (drum_track(t) || tessera.mode[k] == TESS_ENG_GRIDS);
#else
    return k < TESSERA_TRACKS && drum_track(t);
#endif
}
#if TESSERA_MIDI_ONLY
/* the lane track k's note is (a lane note, eng_drum.c DRUM_LANE_NOTE), TESS_DL_N: none */
static uint32_t dl_lane(const track_t *t, uint32_t k, uint32_t note)
{
    uint32_t l;
    if (!dl_track(t, k)) return TESS_DL_N;
    for (l = 0; l < TESS_DL_N; l++)
        if (DRUM_LANE_NOTE[l] == note) return l;
    return TESS_DL_N;
}
/* the extra pad (X1..X4) track k's note is, TESS_DX_N: none (a lane's note: its lane's, dl_lane) */
static uint32_t dx_pad(const track_t *t, uint32_t k, uint32_t note)
{
    uint32_t x;
    if (!dl_track(t, k) || dl_lane(t, k, note) < TESS_DL_N) return TESS_DX_N;
    for (x = 0; x < TESS_DX_N; x++)
        if (tessera.dx[k][x].in && tessera.dx[k][x].in == note) return x;
    return TESS_DX_N;
}
#endif
static int dl_free(const tess_dlane_t *d) { return d->len || d->div || d->eucl || d->ratch; }
/* an ATLAS track (Tessera MIDI): its lanes with EUCL play on top of the groove, stepped with ATLAS's steps (seq.c, after
 * seq_gen_step), layered on its parts (a lane ATLAS plays too: both). Only EUCL: LEN, DIV and RATCH alone need a grid's
 * hits to play, and ATLAS has no grid. Their velocity ATLAS's, varied by its HUMAN; their own CHANCE and COND; not
 * ATLAS's CHAOS, DROP or ENERGY: a Euclidean rhythm stays steady against the groove (Theo, 2026-12-09) */
static int dl_gen(uint32_t k)
{
#if TESSERA_MIDI_ONLY || MELODEE_EXT   /* (Cosmati's, the Daisy's too) */
    return k < TESSERA_TRACKS && tessera.mode[k] == TESS_ENG_GRIDS;
#else
    (void)k;
    return 0;
#endif
}
static uint32_t dl_len(const track_t *t, const tess_dlane_t *d)
{
    return d->len ? d->len : t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
}
/* condition c (core.h SC_*) on pass `pass` of the lane: seq_cond_met's, with the lane's own pass */
static int dl_cond(track_t *t, uint32_t c, uint32_t pass)
{
    step_t x;
    uint32_t was = t->seq_pass;
    int ok;
    if (!c) return 1;
    memset(&x, 0, sizeof x);
    step_set_cond(&x, c);
    t->seq_pass = pass;
    ok = seq_cond_met(t, &x);
    t->seq_pass = was;
    return ok;
}
static int dl_chance(const tess_dlane_t *d) { return !d->skip || rng() % 100u >= d->skip; }

/* seq_step: whether the grid plays lane l's hit now (not a FREE lane's; the lane's COND and CHANCE met) */
static int dl_grid_hit(track_t *t, uint32_t l)
{
    uint32_t k = trk_index(t);
    const tess_dlane_t *d;
    if (k >= TESSERA_TRACKS || !drum_track(t)) return 1;
    d = &tessera.dl[k][l % TESS_DL_N];
    return !dl_free(d) && dl_cond(t, d->cond, t->seq_pass) && dl_chance(d);
}

/* a FREE lane as it plays (the pool: dl_clear at PLAY and STOP) */
typedef struct {
    uint32_t pos;                   /* DIV: samples into the lane's step */
    uint32_t next, gap, gate, off;  /* to the next hit, between hits, each hit's length, to the sounding hit's off */
    uint32_t pass;                  /* the lane's passes over its LEN */
    uint8_t idx, left, vel, run;    /* its step; hits still to come; their velocity; 1: started since PLAY */
} dl_run_t;
static dl_run_t dl_run[TESSERA_TRACKS][TESS_DL_N] TM_POOL;
static uint8_t dl_on[TESSERA_TRACKS];   /* bit l: lane l's note sounds (its off owed) */
static uint8_t dl_ahead[TESSERA_TRACKS];   /* bit l: lane l's next step played already, its NUDGE early (dl_early) */

/* PLAY, STOP (seq_sub_clear): the notes sounding end, every lane from its top */
static void dl_clear(void)
{
    uint32_t k, l;
    for (k = 0; k < TESSERA_TRACKS; k++)
        for (l = 0; l < TESS_DL_N; l++)
            if (dl_on[k] >> l & 1u) trk_note_off(&trk[k], DRUM_LANE_NOTE[l]);
    memset(dl_on, 0, sizeof dl_on);
    memset(dl_ahead, 0, sizeof dl_ahead);
    memset(dl_run, 0, sizeof dl_run);
}

/* lane l's step idx starts, span samples long: its hits armed (none: nothing) */
static void dl_fire(track_t *t, uint32_t k, uint32_t l, uint32_t idx, uint32_t pass, uint32_t span)
{
    const tess_dlane_t *d = &tessera.dl[k][l];
    const step_t *s = &seq_steps(t)[idx % NSTEP];
    dl_run_t *r = &dl_run[k][l];
    uint32_t hits, hit;
    r->left = 0;
    if (d->eucl)
        hit = (uint32_t)gen_euclid_hit((uint8_t)idx, (uint8_t)dl_len(t, d), d->eucl, d->rot);
    else
        hit = s->time == ST_NOTE && (s->hit >> l & 1u) && dl_cond(t, step_cond(s), pass) &&
              (step_chance(s) >= 100u || rng() % 100u < step_chance(s));
    if (!hit || !dl_cond(t, d->cond, pass) || !dl_chance(d)) return;
    hits = d->ratch ? d->ratch : d->eucl ? 1u : step_ratch(s);
    if (d->eucl && dl_gen(k)) {                     /* (ATLAS's EUCL lane: no step to read, its parts' 96 and HUMAN) */
        int32_t v = 96, j = (int32_t)(tessera.evolve[k].human / 5u);
        if (j) v += (int32_t)(rng() % (uint32_t)(2 * j + 1)) - j;
        r->vel = (uint8_t)(v < 1 ? 1 : v > 127 ? 127 : v);
    } else
        r->vel = (uint8_t)(step_accents(s) >> l & 1u ? 127u : s->vel ? s->vel : 96u);
    r->left = (uint8_t)hits;
    r->next = !d->eucl && step_nudge(s) > 0 ? (uint32_t)step_nudge(s) * span / 16u : 0u;
    r->gap = span / hits;
    r->gate = r->gap / 2u < SUB_GATE_MIN ? SUB_GATE_MIN : r->gap / 2u;
}
/* the lane's next step (its LEN; from 0 at its first) */
static void dl_advance(const track_t *t, const tess_dlane_t *d, dl_run_t *r)
{
    if (!r->run) {
        r->run = 1, r->idx = 0, r->pass = 0, r->pos = 0;
        return;
    }
    if (++r->idx >= dl_len(t, d)) r->idx = 0, r->pass++;
}

/* the track steps (seq_grid_tick, a STEP track; span: the step's length): its FREE lanes of the track's DIV step with
 * it, the others' first step starts with the track's */
static void dl_track_step(track_t *t, uint32_t span)
{
    uint32_t k = trk_index(t), l, gen;
    if (k >= TESSERA_TRACKS) return;
    gen = (uint32_t)dl_gen(k);
    if (tessera.mode[k] != TESS_ENG_OFF ? !gen : !drum_track(t)) return;   /* (a STEP drum track's, or ATLAS's: seq.c) */
    for (l = 0; l < TESS_DL_N; l++) {
        const tess_dlane_t *d = &tessera.dl[k][l];
        dl_run_t *r = &dl_run[k][l];
        uint32_t ahead = dl_ahead[k] >> l & 1u;
        if (gen && !d->eucl) continue;              /* (ATLAS: its EUCL lanes only) */
        if (!dl_free(d) || (d->div && r->run)) continue;
        dl_ahead[k] &= (uint8_t)~(1u << l);
        if (d->div) {                               /* (its own clock from here: dl_tick) */
            dl_advance(t, d, r);
            dl_fire(t, k, l, 0, 0, step_samples(t, seq_div_samples(d->div - 1u), 0));
        } else if (!d->len) {                       /* (the track's step, DIR and pass; played early already: not again) */
            r->run = 1;
            if (!ahead) dl_fire(t, k, l, t->seq_idx, t->seq_pass, span);
        } else {
            dl_advance(t, d, r);
            if (!ahead) dl_fire(t, k, l, r->idx, r->pass, span);
        }
    }
}

/* a FREE lane's next step with an early NUDGE (< 0; EUCL's hits have none): played rem samples before its line once
 * its NUDGE reaches back that far, as the grid's (seq_sub.c seq_nudge_tick); its line then plays nothing again */
static void dl_early(track_t *t, uint32_t k, uint32_t l, uint32_t rem)
{
    const tess_dlane_t *d = &tessera.dl[k][l];
    const dl_run_t *r = &dl_run[k][l];
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, ns = (SEQ_D(t).slot + 1u) % len, idx, pass, span;
    int32_t ng;
    if ((dl_ahead[k] >> l & 1u) || !r->run || d->eucl) return;
    if (d->div || d->len) {                         /* (its own playhead) */
        idx = r->idx + 1u >= dl_len(t, d) ? 0u : r->idx + 1u;
        pass = r->pass + !idx;
    } else {                                        /* (the track's next step, by its DIR) */
        if (!ns && t->pattern_next < NPAT) return;  /* (the next pattern's first step: on its line) */
        idx = seq_dir_next(t, len);
        pass = t->seq_pass + !ns;
    }
    span = d->div ? step_samples(t, seq_div_samples(d->div - 1u), idx) :
                    step_samples(t, seq_div_samples((uint32_t)t->p[P_SDIV]), ns);
    ng = step_nudge(&seq_steps(t)[idx % NSTEP]);
    if (ng >= 0 || rem > span * (uint32_t)-ng / 16u) return;
    dl_fire(t, k, l, idx, pass, span);
    dl_ahead[k] |= (uint8_t)(1u << l);
}

/* every block a track plays (seq_grid_tick, after its steps; n samples): DIV lanes' steps, then the hits due */
static void dl_tick(track_t *t, uint32_t n)
{
    uint32_t k = trk_index(t), l, ahead, cur;
    if (k >= TESSERA_TRACKS) return;
    ahead = drum_track(t) && tessera.mode[k] == TESS_ENG_OFF;   /* (NUDGE early: as the grid, seq_nudge_tick) */
    cur = step_samples(t, seq_div_samples((uint32_t)t->p[P_SDIV]), SEQ_D(t).slot) + seq_slip[k];
    if (t->seq_pos >= cur || seq_clocked(t) || chain.running || song.rec || seq_erase_active(t)) ahead = 0;
    for (l = 0; l < TESS_DL_N; l++) {
        const tess_dlane_t *d = &tessera.dl[k][l];
        dl_run_t *r = &dl_run[k][l];
        if (d->div && r->run && ((drum_track(t) && tessera.mode[k] == TESS_ENG_OFF) || (d->eucl && dl_gen(k)))) {
            uint32_t span = step_samples(t, seq_div_samples(d->div - 1u), r->idx);
            r->pos += n;
            if (r->pos >= span) {
                r->pos -= span;
                dl_advance(t, d, r);
                if (!(dl_ahead[k] >> l & 1u))       /* (played early already: not again) */
                    dl_fire(t, k, l, r->idx, r->pass, step_samples(t, seq_div_samples(d->div - 1u), r->idx));
                dl_ahead[k] &= (uint8_t)~(1u << l);
                span = step_samples(t, seq_div_samples(d->div - 1u), r->idx);
            }
            if (ahead && r->pos < span) dl_early(t, k, l, span - r->pos);
        } else if (ahead && dl_free(d)) dl_early(t, k, l, cur - t->seq_pos);
        if (dl_on[k] >> l & 1u) {
            if (r->off <= n) {
                trk_note_off(t, DRUM_LANE_NOTE[l]);
                dl_on[k] &= (uint8_t)~(1u << l);
            } else r->off -= n;
        }
        while (r->left) {                           /* (r->next: samples into this block; past it, the next) */
            uint32_t p = r->next;
            if (p >= n) {
                r->next -= n;
                break;
            }
            if (dl_on[k] >> l & 1u) trk_note_off(t, DRUM_LANE_NOTE[l]);   /* (the hit before ends first) */
            trk_note_on(t, DRUM_LANE_NOTE[l], r->vel);
            dl_on[k] |= (uint8_t)(1u << l);
            r->off = r->gate > n - p ? r->gate - (n - p) : 1u;
            r->left--;
            r->next = p + r->gap;
        }
    }
}
#else
#define dl_grid_hit(t, l) 1
#define dl_track_step(t, span) ((void)0)
#define dl_tick(t, n) ((void)0)
#define dl_clear() ((void)0)
#endif
