/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera: the note generators of tracks 1-4 (Turing, Euclid, Markov, Morph, Grids, Bounce, Awake,
 * Poly, Quad, Constellation, Series), EVOLVE, FORM and TWEAK, clocked by the
 * sequencer (seq.c) in place of a track's steps; their state is saved with the project (the TESSERA part of its record, project_tsp.c). */
#include "tessera.h"

tessera_state_t tessera;
tessera_sv_t tess_sv __attribute__((section(".pool")));
tessera_an_t tess_an __attribute__((section(".pool")));
static void answer_tick(const track_t *t, uint32_t tr, const gen_clock_t *clk, gen_out_t *out);   /* (answer.c) */
static void answer_restart(uint32_t tr);
/* CHORD's BREATH, while a chord is held: each voice's steps to its next breath, the voices sitting out (bit i) */
#define TESS_BR_VOICES 4u
static struct {
    uint16_t left[TESSERA_TRACKS][TESS_BR_VOICES];
    uint8_t out[TESSERA_TRACKS];
} tess_br __attribute__((section(".pool")));

#include "organic.c"                                 /* SLOTH and OCHD: each track's drifting sources (cords) */
#include "energy.c"                                  /* ENERGY: the project's slow tide (ARC) and its RESTS */

/* The knob handlers (main loop) change several fields the sequencer reads in the audio interrupt (an engine change
 * releases the old note then clears the gate; SEED rewrites a register, pitches, a state): each runs whole, with the interrupt
 * held off, like project.c's loads. The sequencer runs in CPU0's audio interrupt, so this is enough. The host
 * build has no interrupt (hostsim.c defines these empty). */
#ifndef TESS_IRQ_OFF
#define TESS_IRQ_OFF() fm1_irq_off()
#define TESS_IRQ_ON() fm1_irq_on()
#endif
/* Entropy for a fresh seed: the hardware timer (sub-microsecond) at the moment a person first selects or plays a
 * generator, so every power-on differs. The host defines a fixed value: the tests stay repeatable. */
#ifndef TESS_ENTROPY
#define TESS_ENTROPY() (fm1_ticks() ^ fm1_ms * 2654435761u)
#endif

#include "note_len.c"                                /* NOTE LENGTH: the LENGTH page's held notes */

static void tess_param_set_body(uint32_t tr, uint32_t x, int32_t v);
static uint8_t et_swapped;                              /* ENTRIES ORDER: the track (1..4) whose rank a swap just took
                                                         * (ui_input.c ui_notices says it) */

/* SEED (EVOLVE page, ROLL): 1..TESS_SEED_MAX per track, 0 = not picked yet (the defaults). A seed decides the track's
 * random stream and its generators' starting material: Turing's register, Euclid's pitch pattern, Markov's first state.
 * A knob's range, a quick turn across it (ui_input.c accel). Builds 1.1.3 to 1.1.5 picked up to TESS_SEED_LOAD_MAX: a
 * project saved by them keeps its seed and its line, and ROLL from it lands in 1..TESS_SEED_MAX */
#define TESS_SEED_MAX 128u
#define TESS_SEED_LOAD_MAX 9999u
static void tess_seed_apply(uint32_t tr)
{
    uint32_t sd = tessera.seed[tr];
    tessera.rnd[tr] = gen_stream(sd);
    tessera.turing[tr].reg = gen_turing_pick(sd);
    tessera.euclid[tr].pitch_seed = (uint8_t)(1u + gen_stream(sd * 31u + 7u) % 255u);
    tessera.markov[tr].cur_state = 0;
    gen_awake_fill(&tessera.awake[tr], sd);
    gen_poly_fill(&tessera.poly[tr], sd);
    gen_quad_fill(&tessera.quad[tr], sd);
    gen_constel_fill(&tessera.constel[tr], sd);
    gen_series_fill(&tessera.series[tr], sd);
#if TESS_CELLS
    gen_cells_fill(&tessera.cells[tr], sd);
#endif
#if TESS_GROW
    gen_grow_fill(&tessera.grow[tr], sd);
#endif
    gen_chord_fill(&tessera.chord[tr], sd);
    gen_bounce_serve(&tessera.bounce[tr], sd);
}
/* A track still without a seed (never played, nor loaded from a project) gets a random one now. Saved projects
 * bring their own seed and material, so their music stays as it was saved */
static void tess_seed_fresh(uint32_t tr)
{
    if (tessera.seed[tr]) return;
    tessera.seed[tr] = (uint16_t)(1u + gen_stream(TESS_ENTROPY() + tr * 0x9E3779B9u) % TESS_SEED_MAX);
    tess_seed_apply(tr);
}
/* ATLAS's start (Theo: for inspiration): the first time a track turns to ATLAS since power-on or NEW, a random point on
 * the map and DENSITY 30..50. A loaded project's tracks keep their own (tessera_unpack clears the bits). Not saved */
static uint8_t tess_atlas_new;                          /* bit tr: track tr's ATLAS still at tessera_init's start */
static void tess_atlas_fresh(uint32_t tr)
{
    uint32_t r;
    if (!(tess_atlas_new >> tr & 1u)) return;
    tess_atlas_new &= (uint8_t)~(1u << tr);
    r = gen_stream(TESS_ENTROPY() + tr * 0x85EBCA6Bu);
    tessera.grids[tr].x = (uint8_t)r;
    tessera.grids[tr].y = (uint8_t)(r >> 8);
    tessera.grids[tr].dens = (uint8_t)(30u + (r >> 16) % 21u);
}
static void tess_realign(uint32_t tr);
static void sd_realign(uint32_t tr);                    /* (step_seed.c) */
static void sd_evolve(uint32_t tr, uint32_t amt);
static uint32_t sd_source(uint32_t tr);
static void tess_form_restart(uint32_t tr);
static int tess_has_form(uint32_t tr);                  /* (its own FORM, or the CHAIN's: form_chain.c) */
/* The seed ROLL left waiting (tessera_seed_turn): its line from its start. The playheads back on step 1; a FORM
 * begins again at A (its sections were the old line's) */
static void tess_roll_apply(uint32_t tr)
{
    if (!tessera.roll[tr]) return;
    tessera.seed[tr] = tessera.roll[tr];
    tessera.roll[tr] = 0;
    tess_seed_apply(tr);
    if (tess_has_form(tr)) tess_form_restart(tr);
    tess_realign(tr);
    tessera.evolve[tr].flash = 4;
}
/* ROLL turned by s (seeds 1..TESS_SEED_MAX, stopping at both ends: no jump from one end to the other). Playing, the seed waits for the track's next bar line
 * (tessera_evolve_tick; the knob shows it dotted beside the seed playing): the new line starts in time, and a quick turn plays only the
 * seed it stops on; turned back to the seed playing, nothing waits. Stopped: at once */
void tessera_seed_turn(uint32_t tr, int32_t s)
{
    int32_t n;
    if (tr >= TESSERA_TRACKS || !s) return;
    tess_seed_fresh(tr);
    n = (int32_t)(tessera.roll[tr] ? tessera.roll[tr] : tessera.seed[tr]) + s;
    if (n < 1) n = 1;
    if (n > (int32_t)TESS_SEED_MAX) n = (int32_t)TESS_SEED_MAX;   /* (a seed over it, saved by 1.1.3-1.1.5: here) */
    tessera.roll[tr] = (uint32_t)n == tessera.seed[tr] ? 0u : (uint16_t)n;
    if (!song.playing) tess_roll_apply(tr);
}

/* ROLL ALL (EVOLVE, OCT- held, KNOB 4): right, every generator track a new seed at once, as its own ROLL would
 * (playing: on each track's next bar line); left, the seeds from before the last ROLL ALL, then from before the one
 * before it: two levels back. STEP tracks keep theirs */
static uint16_t tess_rall_prev[2][TESSERA_TRACKS];       /* the seeds before the last ROLL ALL [0] and the one before
                                                         * it [1], 0 none to go back to */
static uint32_t tess_rall_n;                             /* (each ROLL ALL draws anew: on the host too) */
uint32_t tessera_roll_all(int32_t dir)
{
    uint32_t tr, n = 0;
    if (!dir) return 0;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        if (tessera.mode[tr] == TESS_ENG_OFF) continue;
        uint32_t now = tessera.roll[tr] ? tessera.roll[tr] : tessera.seed[tr], to;
        if (dir > 0) {
            to = 1u + gen_stream(TESS_ENTROPY() + (tess_rall_n + 1u) * 0x9E3779B9u + tr * 0x85EBCA6Bu) % TESS_SEED_MAX;
            if (to == now) to = to % TESS_SEED_MAX + 1u;
            tess_rall_prev[1][tr] = tess_rall_prev[0][tr];
            tess_rall_prev[0][tr] = (uint16_t)now;
        } else {
            if (!tess_rall_prev[0][tr]) continue;
            to = tess_rall_prev[0][tr];
            tess_rall_prev[0][tr] = tess_rall_prev[1][tr];
            tess_rall_prev[1][tr] = 0;
        }
        tessera.roll[tr] = to == tessera.seed[tr] ? 0u : (uint16_t)to;
        if (!song.playing) tess_roll_apply(tr);
        n++;
    }
    if (dir > 0 && n) tess_rall_n++;
    return n;
}
/* 1 a ROLL ALL can be turned back */
int tessera_roll_all_back(void)
{
    for (uint32_t tr = 0; tr < TESSERA_TRACKS; tr++) if (tess_rall_prev[0][tr]) return 1;
    return 0;
}

void tessera_markov_recalc(uint32_t tr) { (void)tr; }   /* matrix is derived per step now */

/* CHORD's USER before any key: POP's four chords (I V vi IV), so it plays from the start */
static void tess_chord_user_pop(tessera_chord_t *c)
{
    static const uint8_t POP[4] = {0, 4, 5, 3};
    memcpy(c->user, POP, sizeof POP);
    c->ulen = sizeof POP;
}

#if TESS_GENRE2
/* genre tools 6 and 8 as a new project has them (and one without TSP_GENRE2): GROOVE AMOUNT 100 %, no HAT ROLLS, ECHO CC
 * OFF (its value 100, -16 a repeat), every note echoes */
static void tess_g2_default(void)
{
    tessera.grv_amt = 100;
    memset(tessera.hat_roll, 0, sizeof tessera.hat_roll);
    memset(tessera.ecc, 0, sizeof tessera.ecc);
    memset(tessera.ecc_open, TESS_ECC_OPEN0, sizeof tessera.ecc_open);
    memset(tessera.ecc_step, TESS_ECC_STEP0, sizeof tessera.ecc_step);
    memset(tessera.e_loud, 0, sizeof tessera.e_loud);
}
#endif
void tessera_init(void)
{
    uint8_t *p = (uint8_t *)&tessera;
    for (uint32_t b = 0; b < sizeof(tessera); b++) p[b] = 0;
    memset(&tess_sv, 0, sizeof tess_sv);
    memset(&tess_an, 0, sizeof tess_an);
    tessera.key_link = 1;                               /* (a new project: one key for every track) */
    memset(tessera.acc_limit, TESS_ACC_LIMIT_DEF, sizeof tessera.acc_limit);
    memset(tessera.en_depth, 100, sizeof tessera.en_depth);
    memset(tessera.ch_by, TESS_CB_UP2, sizeof tessera.ch_by);   /* (CHORD MOVE: WHEN OFF, BY +2 ST) */
    tessera.fc_phrase = 1;                              /* (form chaining: OFF, 8-bar phrases, each place once) */
#if TESS_GENRE
    tessera.bd_bars = TESS_BD_BARS0;                    /* (BUILD: OFF, over 4 bars) */
    tessera.kick_at = 0xFFFFFFFFu;
#if TESS_BREATH
    memset(tessera.hit_at, 0xFF, sizeof tessera.hit_at);
#endif
#endif
#if TESS_GENRE2
    tess_g2_default();
#endif
#if TESS_STAGES
    tessera.stg_every = 2;                              /* (STAGES: OFF, a stage a beat, rising 0..127) */
    for (uint32_t i = 0; i < TESS_STG_N; i++) tessera.stg_val[i] = (uint8_t)(i * 127u / (TESS_STG_N - 1u));
#endif
#if TESS_BREATH
    tessera.bre_in = 35;                                 /* (BREATH: OFF; in over 35 %, a held top 20 % of the time) */
    tessera.bre_hold = 20;
#endif
    memset(tessera.fc_rep, 1, sizeof tessera.fc_rep);
    tessera.et_dwell = 2;                               /* (Entries: off, 2 phrases, FADE over 2 bars, roles AUTO) */
    tessera.et_style = 1;
    tessera.et_fade = 2;
#if TESSERA_TRACKS > 4
    tessera.mv_amount = 50;                             /* (MOVES' generator: half the style's cuts, DUB) */
#endif
    tessera.pl_peak = 62;                               /* (the planner: FREE, ARCH at the golden section, 3, STOP) */
    tessera.pl_count = 3;
    {
        static const uint8_t U[8] = {10, 30, 55, 80, 100, 75, 40, 10};   /* (USER: an arch to start from) */
        memcpy(tessera.pl_user, U, sizeof U);
    }
    tess_atlas_new = (1u << TESSERA_TRACKS) - 1u;       /* (ATLAS: a random start, tess_atlas_fresh) */

    for (uint32_t i = 0; i < TESSERA_TRACKS; i++) {
        tessera.mode[i] = TESS_ENG_OFF;

        /* 1. Turing machine */
        tessera.turing[i].reg = 0;                       /* (the seed picks it: tess_seed_fresh, when first used) */
        tessera.turing[i].len = 16;
        tessera.turing[i].prob = 0;
        tessera.turing[i].oct_span = 2;

        /* 2. Euclidean */
        tessera.euclid[i].steps = 16;
        tessera.euclid[i].pulses = (i == 1) ? 5 : 4;
        tessera.euclid[i].rot = 0;

        /* 3. Markov */
        tessera.markov[i].cur_state = 0;
        tessera.markov[i].tension = 25;
        tessera.markov[i].density = 70;                 /* (a step in three rests: room to breathe) */
        tessera.markov[i].oct_span = 2;
        tessera_markov_recalc(i);

        /* 4. Morph */
        tessera.morph[i].morph_pos = 64;                     /* (halfway between A and B) */
        tessera.morph[i].snap_a = 0x8888u;
        tessera.morph[i].snap_b = 0xA5A5u;
        tessera.morph[i].step_idx = 0;
        tessera.morph[i].oct_span = 2;

        /* 5. Grids: the map's middle, half full, no chaos; KICK, SNR, HAT all of DENS, no TOMS */
        tessera.grids[i].x = 128;
        tessera.grids[i].y = 128;
        tessera.grids[i].dens = 50;

        /* 6. Bounce: one slow ball at 37 degrees; 7. Awake: lengths 8 and 7 (its own); 8. Poly: rhythms of 4 and
         * 3 steps, one octave (their values: the seed's, tess_seed_apply) */
        tessera.bounce[i].speed = 24;
        tessera.bounce[i].angle = 37;
        tessera.bounce[i].balls = 1;
        tessera.awake[i].len_a = 8;
        tessera.awake[i].len_b = 7;
        tessera.awake[i].prob = 100;
        tessera.poly[i].div[0] = 4;
        tessera.poly[i].div[1] = 3;
        tessera.poly[i].span = 1;
        tessera.poly[i].pos = 3;
        tessera.quad[i].prob = 100;                     /* 9. Quad: forward, every cell, no LINK, three octaves; */
        tessera.quad[i].pos = 4;                        /* the columns still, each set to move every 4 steps */
#if CORE_TRACKS > 4
        if (i < 4u)                                     /* (the grid's 4 columns, not a track's) */
#endif
        tessera.qcol[i] = 3u << 2;
        tessera.constel[i].y = 7;                       /* 10. Constellation: the middle of the sky, a star in two */
        tessera.constel[i].dens = 50;                   /* columns caught within 2 rows, the ship steered by hand */
        tessera.constel[i].size = 2;
        tessera.constel[i].len = 16;                    /* (the whole loop; FILL OFF) */
        gen_constel_start(&tessera.constel[i]);
        tessera.series[i].intv = 1;                     /* 11. Series: from its start, a degree a unit, on and on */
#if TESS_CELLS
        tessera.cells[i].rule = TESS_CL_RULE0;          /* 14. Cells: RULE 110, 30 % sown, two octaves (Anemoia's) */
        tessera.cells[i].dens = GEN_CL_DENS;
        tessera.cells[i].span = TESS_CL_SPAN0;
        gen_cells_fill(&tessera.cells[i], 0u);
        gen_cells_start(&tessera.cells[i]);
#endif
#if TESS_GROW
        tessera.grow[i].gens = 2;                       /* 15. Grow: WEED, two rewrites, a degree a turn */
        tessera.grow[i].ang = 1;
        gen_grow_fill(&tessera.grow[i], 0u);
        gen_grow_start(&tessera.grow[i]);
#endif
        tessera.chord[i].bars = 1;                      /* 12. Chord: POP, a chord a bar, held; USER POP's chords */
        tess_chord_user_pop(&tessera.chord[i]);
        gen_bounce_serve(&tessera.bounce[i], 0u);

        /* 9. Evolve */
        tessera.evolve[i].amount = 30;
        tessera.evolve[i].rec = 2;
        tessera.evolve[i].contrast = 60;
        tessera.evolve[i].cond_first = 1;
        tessera.org_speed[i] = 50;                       /* SLOTH and OCHD at their own speeds */
        tessera.org_rate[i] = 50;

        /* 10. NOTE LENGTH: STEP (the GATE); FIXED's 1/8, four keys */
        tessera.nl_len[i] = 2;
        tessera.nl_keys[i] = NL_KEYS;

        /* 11. STEP EVOLVE: AMOUNT 0, the steps as written */
        tessera.sv_lock[i] = TESS_SV_LOCK0;
        tessera.sv_every[i] = TESS_SV_EVERY0;

        /* 12. SUB: RATCH x1 (as before), every step once it is up */
        tessera.sub_chance[i] = 100;

        /* 13. ANSWER: some change, a few echoes, 6 answers a bar apart; nothing heard yet */
        tessera.answer[i].vary = 30;
        tessera.answer[i].echo = 20;
        tessera.answer[i].fade = 33;
        tessera.answer[i].space = 25;
        tessera.answer[i].shift = 2;
        tessera.answer[i].len = TESS_AN_MID;
        tessera.answer[i].time = 3;                       /* (BEND: a dotted eighth at 16 steps a bar; REPLY, no BREAK) */
    }
#if CORE_TRACKS > 4
    for (uint32_t i = 4; i < TESSERA_TRACKS; i++)       /* (5..8: no project brings their seed, so each has one now, */
        tess_seed_fresh(i);                             /*  as a track gets at its first use: EVOLVE ROLL in range) */
#endif
}

void tessera_kill(track_t *t)
{
    uint32_t tr = trk_index(t);
    if (tr >= TESSERA_TRACKS) return;
    nl_stop(t);
    if (tessera.active_gate[tr]) {
        trk_note_off(t, tessera.last_note[tr]);
        tessera.active_gate[tr] = 0;
    }
    seq_release(t);                                   /* (it empties seq_n: the step sequencer's notes go too) */
}

/* Joining (tess_join): a generator picked or unmuted while the transport runs plays on the others' grid. The steps are
 * the track's since PLAY (seq.c seq_run_step: the one playing) */
static uint8_t tess_join_due;                           /* bit tr: its next step joins */
static uint8_t tess_in_step;                            /* 1 while a track's step plays (tessera_clock_step) */
static uint32_t tess_ph0[TESSERA_TRACKS];               /* the step its phrase began on (a realign's) */
static uint32_t tess_run_k[TESSERA_TRACKS];             /* the step it last played + 1 (0: none since PLAY) */
static uint8_t tess_live_lead;                          /* bit tr: a key on tr is FOLLOW's newer note (follow_mem) */

static void tess_realign(uint32_t tr);
static void tess_form_reset(uint32_t tr);

void tessera_stop_all(void)
{
    for (uint32_t i = 0; i < TESSERA_TRACKS; i++) {
        tessera_kill(&trk[i]);
        tess_roll_apply(i);                                   /* (a seed still waiting: the next PLAY's) */
        tessera.evolve[i].bar_cnt = 0;
        tessera.evolve[i].step_cnt = 0;
        tessera.evolve[i].flash = 0;
        tessera.evolve[i].cond_bar = 0;                       /* COND counts from PLAY; BRANCH's side back home */
        tessera.evolve[i].cond_first = 1;
        tessera.evolve[i].br_side = 0;
        tessera.hit[i] = 0;
        tessera.hold_mem[i] = 0;                              /* (HOLD samples afresh) */
        tess_live_lead &= (uint8_t)~(1u << i);
        tessera.f_anchor[i] = tessera.f_seen[i] = tessera.f_cnt[i] = 0;   /* (FOLLOW's HOW, RHYTHM from the top) */
#if TESS_FR_KICKS
        tessera.k_cnt[i] = tessera.k_seen[i] = 0;
#endif
#if TESS_GENRE
        tessera.k_aft &= (uint8_t)~(1u << i);
        tessera.kick_at = 0xFFFFFFFFu;                        /* (KICK: none since PLAY) */
#if TESS_BREATH
        tessera.hit_at[i] = 0xFFFFFFFFu;                      /* (HITS: none since PLAY) */
        tessera.rel_now[i] = tessera.rel_last[i] = 0, tessera.rel_bar[i] = (uint16_t)bar_n, tessera.busy[i] = 0;
#endif
#endif
        memset(tessera.f_hist[i], 0, sizeof tessera.f_hist[i]);
        tessera.br_in[i] = 0;
        tess_realign(i);
        tess_ph0[i] = tess_run_k[i] = 0;                      /* (the next PLAY's steps from 0) */
        tess_join_due &= (uint8_t)~(1u << i);
        gen_chord_start(&tessera.chord[i]);                   /* (not on EVOLVE's boundaries: the progression goes on) */
#if TESS_GROW
        gen_grow_start(&tessera.grow[i]);                   /* (the plant from its axiom; EVOLVE's: read on) */
#endif
        tess_form_reset(i);
        answer_restart(i);                                    /* (a phrase kept: its answers from the first) */
        if (tessera.seed[i]) {                                /* the next PLAY: the seed's random choices from the top */
            tessera.rnd[i] = gen_stream(tessera.seed[i]);
            tessera.markov[i].cur_state = 0;
        }
    }
}

static const uint8_t TESS_EVERY_BARS[6] = {0, 1, 2, 4, 8, 16};

uint32_t tessera_every_bars(uint32_t every)
{
    return TESS_EVERY_BARS[every > 5u ? 5u : every];
}

/* Steps in one 4/4 bar at the track's division, derived from seq_div_samples()
 * with division 0 = 1/4 (a quarter note), so it follows the sequencer's own DIV table. */
static uint32_t tess_steps_per_bar(const track_t *t)
{
    uint32_t q = seq_div_samples(0u), d = seq_div_samples((uint32_t)t->p[P_SDIV]);
    uint32_t n = d ? (4u * q + d / 2u) / d : 16u;
    return n ? n : 1u;
}

/* Phrase loop length in steps (<= 32, the buffer size) */
static uint32_t tess_loop_len(uint32_t tr)
{
    uint32_t n = 16u;
    if (tessera.mode[tr] == TESS_ENG_TURING) n = tessera.turing[tr].len ? tessera.turing[tr].len : 16u;
    else if (tessera.mode[tr] == TESS_ENG_EUCLID) n = tessera.euclid[tr].steps ? tessera.euclid[tr].steps : 16u;
    else if (tessera.mode[tr] == TESS_ENG_GRIDS) n = gen_grids_steps(tess_steps_per_bar(&trk[tr]));
    else if (tessera.mode[tr] == TESS_ENG_MARKOV || tessera.mode[tr] == TESS_ENG_MORPH)   /* no length of their own: */
        n = trk[tr].p[P_SLEN] > 0 ? (uint32_t)trk[tr].p[P_SLEN] : 16u;                     /* PATTERN's LEN (issue #3) */
    return n > 32u ? 32u : n;
}

/* Settings changed: record / capture the phrase again from its start */
static void tess_rearm(uint32_t tr)
{
    tessera.evolve[tr].lp_pos = 0;
    tessera.evolve[tr].rec = 2;
    tessera.evolve[tr].valid &= (uint8_t)~(1u << (tessera.evolve[tr].sec % 3u));   /* this section's phrase is being rewritten */
}

/* LOCK turned up from 0: Markov / Morph playing wrote every pass over the phrase (tessera_phrase_apply), so they loop
 * the pass just heard, from where they are; otherwise (stopped, Constellation) the phrase is recorded again */
static void tess_lock_up(uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    if (song.playing && (tessera.mode[tr] == TESS_ENG_MARKOV || tessera.mode[tr] == TESS_ENG_MORPH)) {
        ev->rec = 0;
        ev->valid |= (uint8_t)(1u << (ev->sec % 3u));
    } else {
        tess_rearm(tr);
    }
}

/* A phrase boundary (mutation, SEED, stop): rearm AND put the engines' own playheads back on step 1 */
static void tess_realign(uint32_t tr)
{
    tess_ph0[tr] = !song.playing ? 0u : seq_run_step[tr] + !tess_in_step;   /* (from the UI: the next step) */
    tess_rearm(tr);
    sd_realign(tr);
    tessera.euclid[tr].step_idx = 0;
    tessera.grids[tr].step_idx = 0;
    gen_bounce_serve(&tessera.bounce[tr], tessera.seed[tr]);
    tessera.awake[tr].pos_a = tessera.awake[tr].pos_b = 0;
    tessera.poly[tr].pos = 3;                                /* (the first rhythm's hit plays step 1) */
    tessera.poly[tr].tick = 0;
    tessera.quad[tr].pos = 4;
    tessera.quad[tr].back = 0;
#if CORE_TRACKS > 4
    if (tr < 4u)                                             /* (4 columns, not a track's) */
#endif
    tessera.qcol_cnt[tr] = 0;                                /* (column tr's: PLAY on all tracks restarts them all) */
    gen_constel_start(&tessera.constel[tr]);
    gen_series_start(&tessera.series[tr]);
#if TESS_CELLS
    if (!song.playing) gen_cells_start(&tessera.cells[tr]);   /* (stopped: from the first row; playing, the row lives
                                                         * on, from its first cell: EVOLVE's flips heard) */
    else tessera.cells[tr].pos = 0, tessera.cells[tr].run = 0;
#endif
#if TESS_GROW
    if (!song.playing) gen_grow_start(&tessera.grow[tr]);   /* (playing: the plant read on; EVOLVE's flips heard
                                                         * as it goes, not from the start each time) */
#endif
    tessera.morph[tr].step_idx = (uint8_t)((tessera.morph[tr].step_idx & 0xF0u) | 0x0Fu);  /* engine pre-increments */
}

/* The step a generator picked while the transport runs plays (Theo 2026-11-01: ATLAS picked under an OFF BEAT CHORD
 * came in out of time, its step 1 where it was picked): it joins as if it had played since PLAY. A track that did not
 * step since PLAY (it was STEP) takes the bar's counters from PLAY's and its phrase from EVERY's last boundary; one
 * that did (another generator) keeps them. A muted one plays on, unheard: unmuted, it needs no join. Then the phrase
 * loop and the engine's own playhead at the steps since the phrase began, CHORD's progression at those since PLAY (a
 * FORM's section). The free ones (BOUNCE's ball, QUAD, CONSTELLATION's sky, SERIES) go on as they are */
static void tess_join(const track_t *t, uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    uint32_t k = seq_run_step[tr], spb = tess_steps_per_bar(t), e = tessera_every_bars(ev->every), j, n;
    tess_join_due &= (uint8_t)~(1u << tr);
    if (!song.playing || k == 0xFFFFFFFFu || !k) return;   /* (PLAY's first step: all on step 1 already) */
    if (tess_run_k[tr] != k) {
        uint32_t done = k / spb - !(k % spb);            /* the bar lines before this step's (evolve_tick counts it) */
        ev->step_cnt = (uint16_t)(k - done * spb);
        ev->bar_cnt = (uint8_t)(e ? done % e : 0u);
        ev->cond_bar = (uint8_t)(done & 7u);
        ev->cond_first = !done;
        tess_ph0[tr] = e ? k / spb / e * e * spb : 0u;
    }
    j = k - tess_ph0[tr];
    ev->lp_pos = (uint8_t)(j % tess_loop_len(tr));
    n = tessera.euclid[tr].steps ? tessera.euclid[tr].steps : 16u;
    tessera.euclid[tr].step_idx = (uint8_t)(j % n);
    tessera.grids[tr].step_idx = (uint8_t)(j % gen_grids_steps(spb));
    tessera.morph[tr].step_idx = (uint8_t)((tessera.morph[tr].step_idx & 0xF0u) | ((j + 15u) & 0x0Fu));
    n = tessera.awake[tr].len_a >= 1u && tessera.awake[tr].len_a <= 16u ? tessera.awake[tr].len_a : 16u;
    tessera.awake[tr].pos_a = (uint8_t)(j % n);
    n = tessera.awake[tr].len_b >= 1u && tessera.awake[tr].len_b <= 16u ? tessera.awake[tr].len_b : 16u;
    tessera.awake[tr].pos_b = (uint8_t)(j % n);
    tessera.poly[tr].tick = j % GEN_POLY_WRAP;
    tessera.chord[tr].n = (uint16_t)(tess_has_form(tr) ? j : k);
}

/* Song Position (seq.c seq_seek): every generator track joins at its next step, as if it had played from the top */
void tessera_seek_join(void)
{
    tess_join_due = (uint8_t)((1u << TESSERA_TRACKS) - 1u);
}

/* QUAD's mutation: with other QUAD rows, each column at AMOUNT % turns down a row among them (the last one's cell to
 * the first), so the cells pass from track to track; alone, or while any column moves of its own (tess_quad_cols:
 * the columns already pass the cells round), its own cells change (gen_quad_mutate) */
static int tess_quad_moving(void)
{
    for (uint32_t c = 0; c < 4u; c++)
        if (tessera.qcol[c] & 3u) return 1;
    return 0;
}
static void tess_quad_mutate(uint32_t tr, uint32_t amt)
{
    uint32_t q[TESSERA_TRACKS], n = 0, i, c;
    for (i = 0; i < TESSERA_TRACKS; i++)
        if (tessera.mode[i] == TESS_ENG_QUAD) q[n++] = i;
    if (n < 2u || tess_quad_moving()) {
        gen_quad_mutate(&tessera.quad[tr], amt, &tessera.rnd[tr]);
        return;
    }
    for (c = 0; c < 4u; c++) {
        uint8_t last;
        if (gen_rnd(&tessera.rnd[tr], 100u) >= amt) continue;
        last = tessera.quad[q[n - 1u]].cell[c];
        for (i = n - 1u; i > 0u; i--) tessera.quad[q[i]].cell[c] = tessera.quad[q[i - 1u]].cell[c];
        tessera.quad[q[0]].cell[c] = last;
    }
}

/* One mutation, scaled by the track's AMOUNT (EVOLVE's EVERY; FORM's new sections by CONTRAST) */
void tessera_mutate(uint32_t tr)
{
    if (tr >= TESSERA_TRACKS) return;
    uint32_t amt = tessera.evolve[tr].amount;
    if (amt > 100u) amt = 100u;
    amt = energy_amount(tr, amt);                            /* (ENERGY: calmer sparse, more full) */

    switch (tessera.mode[tr]) {
    case TESS_ENG_TURING: gen_turing_mutate(&tessera.turing[tr], amt, &tessera.rnd[tr]); break;
    case TESS_ENG_EUCLID: gen_euclid_mutate(&tessera.euclid[tr], amt, &tessera.rnd[tr]); break;
    case TESS_ENG_MARKOV: gen_markov_mutate(&tessera.markov[tr], amt, &tessera.rnd[tr]); break;
    case TESS_ENG_MORPH:
        gen_morph_mutate(&tessera.morph[tr], amt, &tessera.rnd[tr]);
        sd_evolve(tr, amt);                                  /* (a SOURCE: B a little further from it) */
        break;
    case TESS_ENG_GRIDS:  gen_grids_mutate(&tessera.grids[tr], amt, &tessera.rnd[tr]); break;
    case TESS_ENG_BOUNCE: gen_bounce_mutate(&tessera.bounce[tr], amt, &tessera.rnd[tr]); break;
    case TESS_ENG_AWAKE:  gen_awake_mutate(&tessera.awake[tr], amt, &tessera.rnd[tr]); break;
    case TESS_ENG_POLY:   gen_poly_mutate(&tessera.poly[tr], amt, &tessera.rnd[tr]); break;
    case TESS_ENG_QUAD:   tess_quad_mutate(tr, amt); break;
    case TESS_ENG_CONSTEL: gen_constel_mutate(&tessera.constel[tr], amt, &tessera.rnd[tr]); break;
    case TESS_ENG_SERIES: gen_series_mutate(&tessera.series[tr], amt, &tessera.rnd[tr]); break;
#if TESS_CELLS
    case TESS_ENG_CELLS:  gen_cells_mutate(&tessera.cells[tr], amt, &tessera.rnd[tr]); break;
#endif
#if TESS_GROW
    case TESS_ENG_GROW:  gen_grow_mutate(&tessera.grow[tr], amt, &tessera.rnd[tr]); break;
#endif
    case TESS_ENG_CHORD:  gen_chord_mutate(&tessera.chord[tr], amt, &tessera.rnd[tr]); break;
    }
    tessera.evolve[tr].flash = 4;
    tess_realign(tr);
}

/* ------------------------------------------------------------------ form (A/B/A/C ...) --- */
static const uint8_t TESS_FORMS[7][4] = {
    {0, 0, 0, 0},
    {0, 1, 0, 0},   /* AB   */
    {0, 1, 0, 2},   /* ABAC */
    {0, 1, 2, 1},   /* ABCB */
    {0, 0, 1, 0},   /* AABA */
    {0, 1, 2, 0},   /* ABCA */
    {0, 0, 1, 2}    /* AABC */
};
static const uint8_t TESS_FORM_LEN[7] = {0, 2, 4, 4, 4, 4, 4};
static const char *const TESS_FORM_NAME[7] = {"OFF", "AB", "ABAC", "ABCB", "AABA", "ABCA", "AABC"};

const char *tessera_form_name(uint32_t form) { return TESS_FORM_NAME[form > 6u ? 6u : form]; }

#include "form_chain.c"                              /* form chaining: the project's FORM, FOLLOW / OWN, SKIP, WANDER */
/* the track has sections: its own FORM, or it follows the project's */
static int tess_has_form(uint32_t tr) { return tessera.evolve[tr].form || fc_follows(tr); }
#include "planner.c"                                 /* the piece planner: LENGTH, SHAPE, END */
#include "entries.c"                                 /* Entries: tracks out and back in on the phrase lines */
/* a generator's note's move after its snap: TRN, and the CHAIN section's KEY (form_chain.c fc_key) */
static int32_t tess_trn(const track_t *t, uint32_t tr)   /* (P_TRANS, the CHAIN's KEY, FLOURISH's OCTAVE: seq_sub.c) */
{
#if TESS_FLOURISH
#if TESS_OXI && !TESSERA_MIDI_ONLY
    if (tr < NTRK && fl_semi[tr]) return (int32_t)t->p[P_TRANS] + fc_key(tr) + fl_semi[tr] + oxi_ktrn(t, tr);
#else
    if (tr < NTRK && fl_semi[tr]) return (int32_t)t->p[P_TRANS] + fc_key(tr) + fl_semi[tr];
#endif
#endif
#if TESS_OXI && !TESSERA_MIDI_ONLY
    return (int32_t)t->p[P_TRANS] + fc_key(tr) + oxi_ktrn(t, tr);   /* (KEY TRNS: seq.c oxi_ktrn) */
#else
    return (int32_t)t->p[P_TRANS] + fc_key(tr);
#endif
}
#if TESS_GEN_FIT
/* RANGE: a generator's note (as it gives it, before the key and the snap) folded by octaves into RANGE octaves from the
 * generator's home note (TURING's and MARKOV's C2, the others' C3), so it keeps its degree. Not QUAD's: it has its
 * own (TX_QD_RANGE), so a RANGE set under another MODE is left alone */
static uint32_t tess_fit_range(uint32_t tr, uint32_t note)
{
    uint32_t r = tessera.gn_range[tr], lo, hi;
    if (!r || r > TESS_GN_RANGE || tessera.mode[tr] == TESS_ENG_QUAD) return note;
    lo = tessera.mode[tr] == TESS_ENG_TURING || tessera.mode[tr] == TESS_ENG_MARKOV ? 36u : 48u;
    hi = lo + 12u * r;
    while (note >= hi) note -= 12u;
    while (note < lo) note += 12u;
    return note;
}
/* LANE: on a DRUM track every note played on one lane (its GM note: eng_drum.c DRUM_LANE_NOTE), whatever the pitch */
static int32_t tess_fit_lane(const track_t *t, uint32_t tr, int32_t note)
{
    uint32_t l = tessera.gn_lane[tr];
    return l && l <= TESS_GN_LANES && drum_track(t) ? (int32_t)DRUM_LANE_NOTE[l - 1u] : note;
}
#else
#define tess_fit_range(tr, note) (note)
#define tess_fit_lane(t, tr, note) (note)
#endif
#include "land_feed.c"                               /* LANDSCAPE's notes (ui_land.c) */

uint32_t tessera_form_get(uint32_t tr, uint8_t seq[4], uint32_t *pos)
{
    const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
    uint32_t f = ev->form > 6u ? 0u : ev->form, i, left;
    if (tr < TESSERA_TRACKS && fc_follows(tr)) return tessera_chain_get(seq, pos, &left);   /* (the CHAIN's) */
    for (i = 0; i < 4u; i++) seq[i] = TESS_FORMS[f][i];
    *pos = ev->form_pos;
    return TESS_FORM_LEN[f];
}


/* Remember the live phrase as the section being left (the Markov / Morph notes are written straight into it). A
 * developed return left as it was developed is not remembered: the section stays as it was, so DEVELOP never drifts;
 * changed since (a knob), it is */
static void tess_gen_save(uint32_t tr, gen_sec_t *g, uint8_t *aw);
static void tess_gv_now(uint32_t tr, gen_sec_t *g, uint8_t *aw);
static void tess_save_sec(uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    tessera_sec_t *s = &tessera.sec[tr][ev->sec % 3u];
    gen_sec_t g = {s->reg, s->p0, s->p1};
    if (tess_sv.dv_on >> tr & 1u) {
        gen_sec_t now;
        uint8_t aw[16];
        tess_sv.dv_on &= (uint8_t)~(1u << tr);
        tess_gv_now(tr, &now, aw);
        if (!memcmp(&now, &tess_sv.dv_last[tr], sizeof now) && !memcmp(aw, tess_sv.dv_law[tr], sizeof aw)) return;
    }
    tess_gen_save(tr, &g, s->note);
    s->reg = g.reg;
    s->p0 = g.p0;
    s->p1 = g.p1;
}
/* The generator's settings as a section keeps them (Awake's 16 bytes of values into aw) */
static void tess_gen_save(uint32_t tr, gen_sec_t *gs, uint8_t *aw)
{
    const tessera_evolve_t *ev = &tessera.evolve[tr];
    gen_sec_t g = *gs;
    switch (tessera.mode[tr]) {
    case TESS_ENG_TURING:
        gen_turing_save(&tessera.turing[tr], &g);
        if (!ev->rec) g.reg = ev->base_reg;                  /* the phrase's start, not where it has shifted to */
        break;
    case TESS_ENG_EUCLID: gen_euclid_save(&tessera.euclid[tr], &g); break;
    case TESS_ENG_MARKOV: gen_markov_save(&tessera.markov[tr], &g); break;
    case TESS_ENG_MORPH:  gen_morph_save(&tessera.morph[tr], &g); break;
    case TESS_ENG_GRIDS:  gen_grids_save(&tessera.grids[tr], &g); break;
    case TESS_ENG_BOUNCE: gen_bounce_save(&tessera.bounce[tr], &g); break;
    case TESS_ENG_AWAKE:                                     /* (its values: the phrase buffer, Awake has no LOCK) */
        gen_awake_save(&tessera.awake[tr], &g);
        memcpy(aw, tessera.awake[tr].a, 8);
        memcpy(aw + 8, tessera.awake[tr].b, 8);
        break;
    case TESS_ENG_POLY:   gen_poly_save(&tessera.poly[tr], &g); break;
    case TESS_ENG_QUAD:   gen_quad_save(&tessera.quad[tr], &g); break;
    case TESS_ENG_CONSTEL: gen_constel_save(&tessera.constel[tr], &g); break;
    case TESS_ENG_SERIES: gen_series_save(&tessera.series[tr], &g); break;
#if TESS_CELLS
    case TESS_ENG_CELLS:  gen_cells_save(&tessera.cells[tr], &g); break;
#endif
#if TESS_GROW
    case TESS_ENG_GROW:  gen_grow_save(&tessera.grow[tr], &g); break;
#endif
    case TESS_ENG_CHORD:  gen_chord_save(&tessera.chord[tr], &g); break;
    }
    *gs = g;
}

/* GRAVITY on EVOLVE (a generator without a SOURCE, FORM off): home is the generator as it was last set by hand (a knob,
 * ROLL, MODE, a load: whatever left it other than the last round did). At GRAVITY % a round pulls it toward home
 * (gen.c gen_*_pull) instead of changing it; GRAVITY 0 draws nothing, so the rounds play as before. CONSTELLATION's pull
 * lets no star go; QUAD's only alone and with its columns still */
static void tess_gv_now(uint32_t tr, gen_sec_t *g, uint8_t *aw)
{
    memset(g, 0, sizeof *g);
    memset(aw, 0, 16);
    tess_gen_save(tr, g, aw);
}
#define TESS_GV_PULL(E, f) \
    case E: { gen_##f##_t h = tessera.f[tr]; gen_##f##_load(&h, hs); gen_##f##_pull(&tessera.f[tr], &h, amt, rnd); } break;
static void tess_gv_pull(uint32_t tr, uint32_t amt)
{
    const gen_sec_t *hs = &tess_sv.gv_home[tr];
    uint32_t *rnd = &tessera.rnd[tr], i, n = 0;
    switch (tessera.mode[tr]) {
    case TESS_ENG_TURING:                                    /* (from the phrase's start, as home was taken) */
        if (!tessera.evolve[tr].rec) tessera.turing[tr].reg = tessera.evolve[tr].base_reg;
        { gen_turing_t h = tessera.turing[tr]; gen_turing_load(&h, hs); gen_turing_pull(&tessera.turing[tr], &h, amt, rnd); }
        break;
    TESS_GV_PULL(TESS_ENG_EUCLID, euclid)
    TESS_GV_PULL(TESS_ENG_MARKOV, markov)
    TESS_GV_PULL(TESS_ENG_MORPH, morph)
    TESS_GV_PULL(TESS_ENG_GRIDS, grids)
    TESS_GV_PULL(TESS_ENG_BOUNCE, bounce)
    TESS_GV_PULL(TESS_ENG_POLY, poly)
    TESS_GV_PULL(TESS_ENG_SERIES, series)
#if TESS_CELLS
    TESS_GV_PULL(TESS_ENG_CELLS, cells)
#endif
#if TESS_GROW
    TESS_GV_PULL(TESS_ENG_GROW, grow)
#endif
    TESS_GV_PULL(TESS_ENG_CHORD, chord)
    case TESS_ENG_AWAKE: {
        gen_awake_t h = tessera.awake[tr];
        memcpy(h.a, tess_sv.gv_haw[tr], 8);
        memcpy(h.b, tess_sv.gv_haw[tr] + 8, 8);
        gen_awake_load(&h, hs);
        gen_awake_pull(&tessera.awake[tr], &h, amt, rnd);
        break;
    }
    case TESS_ENG_QUAD:
        for (i = 0; i < TESSERA_TRACKS; i++) n += tessera.mode[i] == TESS_ENG_QUAD;
        if (n < 2u && !tess_quad_moving()) {
            gen_quad_t h = tessera.quad[tr];
            gen_quad_load(&h, hs);
            gen_quad_pull(&tessera.quad[tr], &h, amt, rnd);
        }
        break;
    }
    tessera.evolve[tr].flash = 4;
    tess_realign(tr);
}
#undef TESS_GV_PULL
/* EVOLVE's round (EVERY, FORM off): home taken again if the generator was changed since the last round, then a pull
 * home at GRAVITY % (none with a SOURCE: GRAVITY plays the source there, step_seed.c), else a mutation */
static void tess_gv_round(uint32_t tr)
{
    gen_sec_t g;
    uint8_t aw[16];
    uint32_t grav = tessera.sd_grav[tr], amt = energy_amount(tr, tessera.evolve[tr].amount > 100u ? 100u :
                                                                 tessera.evolve[tr].amount);
    tess_gv_now(tr, &g, aw);
    if (tess_sv.gv_mode[tr] != tessera.mode[tr] + 1u || memcmp(&g, &tess_sv.gv_last[tr], sizeof g) ||
        memcmp(aw, tess_sv.gv_law[tr], sizeof aw)) {
        tess_sv.gv_mode[tr] = (uint8_t)(tessera.mode[tr] + 1u);
        tess_sv.gv_home[tr] = g;
        memcpy(tess_sv.gv_haw[tr], aw, sizeof aw);
    }
    if (grav && !sd_source(tr) && gen_rnd(&tessera.rnd[tr], 100u) < grav) tess_gv_pull(tr, amt);
    else tessera_mutate(tr);
    tess_gv_now(tr, &tess_sv.gv_last[tr], tess_sv.gv_law[tr]);
}

/* Bring a remembered section back: its settings, and (Markov / Morph) its recorded phrase */
static void tess_load_sec(uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    const tessera_sec_t *s = &tessera.sec[tr][ev->sec % 3u];
    const gen_sec_t g = {s->reg, s->p0, s->p1};
    uint8_t v = ev->valid;
    switch (tessera.mode[tr]) {
    case TESS_ENG_TURING: gen_turing_load(&tessera.turing[tr], &g); break;
    case TESS_ENG_EUCLID: gen_euclid_load(&tessera.euclid[tr], &g); break;
    case TESS_ENG_MARKOV: gen_markov_load(&tessera.markov[tr], &g); break;
    case TESS_ENG_MORPH:  gen_morph_load(&tessera.morph[tr], &g); break;
    case TESS_ENG_GRIDS:  gen_grids_load(&tessera.grids[tr], &g); break;
    case TESS_ENG_BOUNCE: gen_bounce_load(&tessera.bounce[tr], &g); break;
    case TESS_ENG_AWAKE: {                                   /* (a section saved before a project load: no values, kept) */
        uint32_t i, any = 0;
        gen_awake_load(&tessera.awake[tr], &g);
        for (i = 0; i < 8u; i++) any |= s->note[i];
        if (any) {
            memcpy(tessera.awake[tr].a, s->note, 8);
            memcpy(tessera.awake[tr].b, s->note + 8, 8);
        }
        break;
    }
    case TESS_ENG_POLY:   gen_poly_load(&tessera.poly[tr], &g); break;
    case TESS_ENG_QUAD:   gen_quad_load(&tessera.quad[tr], &g); break;
    case TESS_ENG_CONSTEL: gen_constel_load(&tessera.constel[tr], &g); break;
    case TESS_ENG_SERIES: gen_series_load(&tessera.series[tr], &g); break;
#if TESS_CELLS
    case TESS_ENG_CELLS:                                     /* (a section begins from its first row) */
        gen_cells_load(&tessera.cells[tr], &g);
        gen_cells_start(&tessera.cells[tr]);
        break;
#endif
#if TESS_GROW
    case TESS_ENG_GROW:                                     /* (a section grows its plant from the axiom) */
        gen_grow_load(&tessera.grow[tr], &g);
        gen_grow_start(&tessera.grow[tr]);
        break;
#endif
    case TESS_ENG_CHORD:                                     /* (a section begins its progression from the top) */
        gen_chord_load(&tessera.chord[tr], &g);
        gen_chord_start(&tessera.chord[tr]);
        break;
    }
    tess_realign(tr);
    ev->valid = v;
    if ((tessera.mode[tr] == TESS_ENG_MARKOV || tessera.mode[tr] == TESS_ENG_MORPH) && ((v >> (ev->sec % 3u)) & 1u))
        ev->rec = 0;                                         /* replay what was recorded, do not record again */
}

/* The live phrase becomes section A; B and C are made fresh when first reached */
static void tess_form_restart(uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    ev->sec = 0;
    ev->form_pos = 0;
    ev->visited = 1;
    ev->valid = 0;
    ev->bar_cnt = 0;
    ev->cond_bar = 0;                                        /* (COND: a section counts its own bars) */
    ev->cond_first = 1;
    tess_sv.dv_on &= (uint8_t)~(1u << tr);                   /* (a developed return's note: gone with B and C) */
    tess_rearm(tr);
}

/* On stop the form goes back to its first section */
static void tess_form_reset(uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    if (!tess_has_form(tr)) return;
    if (ev->sec != 0u) {
        tess_save_sec(tr);
        ev->sec = 0;
        if (ev->visited & 1u) tess_load_sec(tr);
    }
    ev->form_pos = 0;
}

/* DEVELOP: a section just recalled varies by one mutation of DEVELOP's strength (scaled by ENERGY, as a round is),
 * unless GRAVITY keeps it exact this time; the state it leaves is noted so that leaving it unchanged keeps the section
 * as it was (tess_save_sec). 0: the exact recall, as before */
static void tess_form_develop(uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    uint32_t dev = tessera.fm_dev[tr], grav = tessera.sd_grav[tr];
    uint8_t keep = ev->amount, valid = ev->valid;
    if (!dev || (grav && gen_rnd(&tessera.rnd[tr], 100u) < grav)) return;
    ev->amount = (uint8_t)(dev > 100u ? 100u : dev);
    tessera_mutate(tr);
    ev->amount = keep;
    if ((tessera.mode[tr] == TESS_ENG_MARKOV || tessera.mode[tr] == TESS_ENG_MORPH) && ((valid >> (ev->sec % 3u)) & 1u)) {
        ev->valid = valid;                                   /* (Markov / Morph: LOCK still replays the section's phrase, */
        ev->rec = 0;                                         /* never recorded over: the change is in the other steps) */
    }
    tess_gv_now(tr, &tess_sv.dv_last[tr], tess_sv.dv_law[tr]);
    tess_sv.dv_on |= (uint8_t)(1u << tr);
}

/* To section sec: remember this section, move on. A section seen before is recalled (exactly, or developed by
 * DEVELOP); a new one starts from the old one and is pushed away from it by CONTRAST (plus extra: form chaining's) */
static void tess_sec_go(uint32_t tr, uint32_t sec, uint32_t extra)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    tess_save_sec(tr);
    ev->sec = (uint8_t)sec;
    ev->cond_bar = 0;                                        /* (COND: a section counts its own bars) */
    ev->cond_first = 1;
    if (ev->visited & (1u << ev->sec)) {
        tess_load_sec(tr);
        tess_form_develop(tr);
    } else {
        uint8_t keep = ev->amount;
        uint32_t c = ev->contrast + extra, n;
        c = c > 100u ? 100u : c;
        n = 1u + c / 50u;
        ev->amount = (uint8_t)c;
        while (n--) tessera_mutate(tr);
        ev->amount = keep;
        ev->visited |= (uint8_t)(1u << ev->sec);
    }
    ev->flash = 4;
}
/* A section boundary of the track's own FORM: the next place */
static void tess_form_advance(uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    uint32_t len = TESS_FORM_LEN[ev->form > 6u ? 0u : ev->form];
    if (!len) return;
    ev->form_pos = (uint8_t)((ev->form_pos + 1u) % len);
    tess_sec_go(tr, TESS_FORMS[ev->form][ev->form_pos], 0u);
}

/* FORM page encoders: 0 FORM, 1 CONTRAST, 2 CLEAR */
static void tess_form_knob_body(uint32_t k, int32_t s)
{
    tessera_ensure_init();
    uint32_t tr = song.sel;
    if (tr >= TESSERA_TRACKS || !s) return;
    tessera_evolve_t *ev = &tessera.evolve[tr];

    if (k == 0u) {
        int32_t f = (int32_t)ev->form + (s > 0 ? 1 : -1);
        f = f < 0 ? 0 : f > 6 ? 6 : f;
        if ((uint8_t)f != ev->form) {
            ev->form = (uint8_t)f;
            if (f && !ev->every) ev->every = 3;              /* sections need a length: 4 bars */
            tess_form_restart(tr);
        }
    } else if (k == 1u) {
        int32_t v = (int32_t)ev->contrast + s * 2;
        ev->contrast = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    } else if (k == 3u) {                                    /* FLOURISH: a semitone a click, -12..+12 */
        int32_t v = (int32_t)ev->flourish + s;
        ev->flourish = (int8_t)(v < -12 ? -12 : v > 12 ? 12 : v);
    } else if (k == 2u) {
        if (tess_has_form(tr)) tess_form_restart(tr);        /* forget B and C: this phrase is A again */
    }
}
void tessera_form_knob(uint32_t k, int32_t s)
{
    TESS_IRQ_OFF();
    tess_form_knob_body(k, s);
    TESS_IRQ_ON();
}

/* Once per sequencer step, before the engine runs: counts bars, mutates on the boundary, and
 * walks the phrase loop. Turing: at the start of every pass the register goes back to the base
 * captured at the phrase start (when EVERY is on), so LOCK's variations never accumulate.
 * Markov / Morph: the first pass after a boundary is recorded, later passes replay it. */
static void tessera_evolve_tick(const track_t *t, uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    uint32_t L = tess_loop_len(tr), pos;
    int fol = fc_follows(tr);                /* (sections on the project's phrases: no EVERY of its own) */
    if (ev->flash) ev->flash--;
    if (ev->step_cnt >= tess_steps_per_bar(t)) {
        ev->step_cnt = 0;
        ev->cond_bar = (uint8_t)((ev->cond_bar + 1u) & 7u);   /* (before FORM's section change sets it back) */
        ev->cond_first = 0;
        if (tessera.roll[tr]) {
            tess_roll_apply(tr);             /* ROLL's seed on the bar line; EVERY counts from its line */
            ev->bar_cnt = 0;
        } else if (fol) {
        } else if (ev->every && ++ev->bar_cnt >= tessera_every_bars(ev->every)) {
            ev->bar_cnt = 0;
            if (tessera.hold) ;              /* HOLD: no round (mutation, pull, section of its own); bars count on */
            else if (ev->form) tess_form_advance(tr);
            else tess_gv_round(tr);          /* (a mutation or GRAVITY's pull: the loop back on step 1, rearmed) */
        }
    } else if (!ev->step_cnt && tessera.roll[tr]) {
        tess_roll_apply(tr);                 /* (PLAY's first step: a bar line too) */
    }
    if (fol) fc_track_step(t, tr);           /* (the project's phrase line: its section changes) */
    if (!ev->step_cnt && ev->br_to && ev->br_mode == TESS_BR_LATCH)   /* LATCH: one toss a bar, its side held */
        ev->br_side = (uint8_t)(ev->branch && gen_rnd(&tessera.rnd[tr], 100u) < ev->branch);
    ev->step_cnt++;
    pos = ev->lp_pos;
    if (pos >= L) pos = 0;
    if (pos == 0) {
        if (tessera.mode[tr] == TESS_ENG_TURING) {
            tessera_turing_t *tu = &tessera.turing[tr];
            if (ev->rec) { ev->base_reg = tu->reg; ev->rec = 0; }
            else if (ev->every || fol) tu->reg = ev->base_reg;
        } else if (ev->rec) {
            if (--ev->rec == 0)              /* 2 -> 1: record this pass; 1 -> 0: replay from now on */
                ev->valid |= (uint8_t)(1u << (ev->sec % 3u));
        }
    }
    ev->pos_now = (uint8_t)pos;
    ev->lp_pos = (uint8_t)(pos + 1u >= L ? 0u : pos + 1u);
}

/* FLOURISH: the last beat of the last bar of every phrase (EVERY bars; a FORM's sections end on the same
 * boundary) plays shifted by `flourish` semitones. step_cnt counts 1..steps-per-bar, already stepped for this step. */
static int32_t tess_flourish(const track_t *t, uint32_t tr)
{
    const tessera_evolve_t *ev = &tessera.evolve[tr];
    uint32_t spb, win, bars;
    if (!ev->flourish) return 0;
    bars = fc_follows(tr) ? fc_bars() : tessera_every_bars(ev->every);   /* (following: the project's phrase) */
    if (!bars) return 0;
    spb = tess_steps_per_bar(t);
    win = spb / 4u ? spb / 4u : 1u;
    if ((uint32_t)ev->bar_cnt + 1u < bars) return 0;          /* not the phrase's last bar */
    return ev->step_cnt > spb - win ? (int32_t)ev->flourish : 0;
}

#if TESS_MIDI_FX
/* ROUTE's VEL AT GEN (midi_out.c mo_vlayer): which of this step's notes are the generator's second part, a bit each
 * (TESS_RL_ALL: all of them): bit 0 the note, bits 1 and 2 the step's other notes (gen_out_t more[0], more[1]).
 * TURING: a note with a bit flipped since its last time round (the flipped bit is in the note's eight bits for LENGTH
 * steps, at most 8); SERIES: an even step, the melody inside it at half speed; MARKOV: a leap (TESS_RL_LEAP semitones
 * or more from its last note); MARKOV and MORPH under LOCK (EVOLVE): the steps that play fresh, not the loop; AWAKE:
 * the steps B lifts; POLY: the steps rhythm 1 isn't in; BOUNCE: the steps ball 1 doesn't hit; FALL: the bass leaves;
 * ANSWER: its ECHOes; EUCLID: the hits off the beat; QUAD: a cell other than the one its place played last time
 * (tess_rl_qd: each place's, 0 none yet); CONSTEL: FILL ARP's notes and a planet's figure; CHORD (tess_chord_play): the
 * notes the chord before did not have, the ones it keeps the first part (the first chord: all the first).
 * tess_rl_age: TURING's steps left; tess_rl_prev: MARKOV's last note (0: none yet) */
#define TESS_RL_ALL 7u
#define TESS_RL_LEAP 5u                                 /* (a fourth or wider) */
#define TESS_RL_DO(x) x
static uint8_t tess_rl_now[TESSERA_TRACKS] TM_POOL, tess_rl_age[TESSERA_TRACKS] TM_POOL, tess_rl_prev[TESSERA_TRACKS] TM_POOL,
               tess_rl_qd[TESSERA_TRACKS][4] TM_POOL;
#else
#define TESS_RL_DO(x)
#endif

/* Markov / Morph: LOCK% of steps replay the section's base phrase, the rest play fresh (not remembered). LOCK 0
 * plays fresh every pass and writes each pass over the phrase, so HOLD (and LOCK turned up) repeats the last one */
static void tessera_phrase_apply(uint32_t tr, uint8_t *note, uint8_t *vel, int *trig)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    tessera_sec_t *sc = &tessera.sec[tr][ev->sec % 3u];
    uint32_t pos = ev->pos_now & 31u, sh = (pos & 1u) * 4u;
    if (ev->lock ? ev->rec : !tessera.hold) {               /* (LOCK 0 held: replays below) */
        uint32_t q = *vel < 64u ? 0u : (uint32_t)(*vel - 64u) / 4u;
        if (q > 15u) q = 15u;
        sc->note[pos] = (uint8_t)((*trig ? 0x80u : 0u) | (*note & 0x7Fu));
        sc->vel[pos >> 1] = (uint8_t)((sc->vel[pos >> 1] & ~(0xFu << sh)) | (q << sh));
    } else if (tessera.hold || gen_rnd(&tessera.rnd[tr], 100u) < ev->lock) {   /* (HOLD: as LOCK 100) */
        uint8_t b = sc->note[pos];
        *trig = (b >> 7) & 1;
        *note = b & 0x7Fu;
        *vel = (uint8_t)(64u + ((sc->vel[pos >> 1] >> sh) & 0xFu) * 4u + 2u);
#if TESS_MIDI_FX
        tess_rl_now[tr] = 0;                                /* (the loop: VEL AT GEN's first part) */
    } else {
        tess_rl_now[tr] = TESS_RL_ALL;                      /* (a fresh step under LOCK: the second) */
#endif
    }
}

/* LOCK = deja vu: 100 frozen loop, 0 fresh every pass. Turing: exactly 100 - prob; Grids: 100 - chaos. */
int tessera_lock_get(uint32_t tr)
{
    if (tr >= TESSERA_TRACKS) return -1;
    if (tessera_step_on(tr)) return tessera.sv_lock[tr];    /* (STEP EVOLVE's) */
    if (tessera.mode[tr] == TESS_ENG_TURING) return 100 - (int)tessera.turing[tr].prob;
    if (tessera.mode[tr] == TESS_ENG_GRIDS) return 100 - (int)tessera.grids[tr].chaos;
    if (tessera.mode[tr] == TESS_ENG_MARKOV || tessera.mode[tr] == TESS_ENG_MORPH || tessera.mode[tr] == TESS_ENG_CONSTEL)
        return tessera.evolve[tr].lock;                      /* (Constellation: the chance a step plays the loop) */
    return -1;                                               /* Euclid, Bounce, Awake, Poly: fixed loops, no LOCK */
}

void tessera_phrase(uint32_t tr, uint32_t *bar, uint32_t *of, int *flash)
{
    const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
    if (tr < TESSERA_TRACKS && tessera_step_on(tr)) {   /* (STEP EVOLVE: bars since its last round) */
        *of = tessera_every_bars(tessera.sv_every[tr]);
        *bar = tess_sv.steps[tr] / tess_steps_per_bar(&trk[tr]);
        if (*of && *bar >= *of) *bar = *of - 1u;
        *flash = tess_sv.flash[tr] != 0;
        return;
    }
    *of = tr < TESSERA_TRACKS && fc_follows(tr) ? fc_bars() : tessera_every_bars(ev->every);   /* (following: the CHAIN's) */
    *bar = ev->bar_cnt;
    *flash = ev->flash != 0;
}

/* EVOLVE page encoders: 0 LOCK, 1 EVERY, 2 AMOUNT, 3 ROLL; a STEP track's (STEP EVOLVE): 3 CLEAR */
static void tess_evolve_knob_body(uint32_t k, int32_t s)
{
    tessera_ensure_init();
    uint32_t tr = song.sel;
    if (tr >= TESSERA_TRACKS || !s) return;
    tessera_evolve_t *ev = &tessera.evolve[tr];

    if (tessera_step_on(tr)) {
        if (k == 0u) tess_param_set_body(tr, TX_SV_LOCK, (int32_t)tessera.sv_lock[tr] + s * 2);
        else if (k == 1u) tess_param_set_body(tr, TX_SV_EVERY, (int32_t)tessera.sv_every[tr] + (s > 0 ? 1 : -1));
        else if (k == 2u) tess_param_set_body(tr, TX_SV_AMOUNT, (int32_t)tessera.sv_amount[tr] + s * 2);
        else tessera_step_clear(tr);
        return;
    }
    if (k == 0u) {
        if (tessera_lock_get(tr) < 0) return;
        if (tessera.mode[tr] == TESS_ENG_TURING) {
            int32_t p = (int32_t)tessera.turing[tr].prob - s * 2;   /* clockwise = more locked */
            tessera.turing[tr].prob = (uint8_t)(p < 0 ? 0 : p > 100 ? 100 : p);
        } else if (tessera.mode[tr] == TESS_ENG_GRIDS) {
            int32_t c = (int32_t)tessera.grids[tr].chaos - s * 2;  /* clockwise = less chaos */
            tessera.grids[tr].chaos = (uint8_t)(c < 0 ? 0 : c > 100 ? 100 : c);
        } else {
            int32_t l = (int32_t)ev->lock + s * 2;
            uint8_t was = ev->lock;
            ev->lock = (uint8_t)(l < 0 ? 0 : l > 100 ? 100 : l);
            if (!was && ev->lock) tess_lock_up(tr);                /* (from 0: the pass just heard, or recorded again) */
        }
    } else if (k == 1u) {
        int32_t e = (int32_t)ev->every + (s > 0 ? 1 : -1);
        ev->every = (uint8_t)(e < 0 ? 0 : e > 5 ? 5 : e);
        ev->bar_cnt = 0;
    } else if (k == 2u) {
        int32_t a = (int32_t)ev->amount + s * 2;
        ev->amount = (uint8_t)(a < 0 ? 0 : a > 100 ? 100 : a);
    } else if (k == 3u) {
        if (tessera.mode[tr] != TESS_ENG_OFF) tessera_seed_turn(tr, s);   /* ROLL: each step a new line, back = the last */
    }
}
void tessera_evolve_knob(uint32_t k, int32_t s)
{
    TESS_IRQ_OFF();
    tess_evolve_knob_body(k, s);
    TESS_IRQ_ON();
}

/* OCT- held on a generator track's EVOLVE page (behind ROLL ALL, ui_input.c): KNOB 3 PAT GEN (k 3), KNOB 4 GRAVITY
 * (k 0; the SOURCE layer's too) */
void tessera_ev_layer_knob(uint32_t k, int32_t s)
{
    uint32_t tr = song.sel;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || !s || (k && k != 3u)) return;
    TESS_IRQ_OFF();
    if (k) tess_param_set_body(tr, TX_PAT_GEN, s > 0);   /* (KNOB 4 PAT GEN: right ON, left OFF) */
    else tess_param_set_body(tr, TX_SD_GRAVITY, (int32_t)tessera.sd_grav[tr] + s);
    TESS_IRQ_ON();
}

/* OCT- held on a generator track's TWEAK page: KNOB 2 FOLLOW's HOW, KNOB 3 its RHYTHM, a step a turn; KNOB 4 its HOLD,
 * OFF or a track, never this one (ui_input.c) */
void tessera_tw_layer_knob(uint32_t k, int32_t s)
{
    uint32_t tr = song.sel;
    int32_t dir = s > 0 ? 1 : -1, f;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || !s || !k) return;
    if (k < 3u) {
        TESS_IRQ_OFF();
        tess_param_set_body(tr, k == 1u ? TX_TW_FHOW : TX_TW_FRHY,
                            (int32_t)(k == 1u ? tessera.follow_how[tr] : tessera.follow_rhy[tr]) + dir);
        TESS_IRQ_ON();
        return;
    }
    f = (int32_t)tessera.follow_hold[tr] + dir;
    if (f == (int32_t)tr + 1) f += dir;
    if (f < 0 || f > (int32_t)TESSERA_TRACKS) return;       /* (the ends: it stays) */
    TESS_IRQ_OFF();
    tess_param_set_body(tr, TX_TW_HOLD, f);
    TESS_IRQ_ON();
}

/* OCT- held on a generator track's FORM page: KNOB 1 DEVELOP, a step of 2 % a click as CONTRAST; 2 FOLLOW, 3 SKIP, 4
 * Entries' ROLE (ui_input.c) */
void tessera_fm_layer_knob(uint32_t k, int32_t s)
{
    uint32_t tr = song.sel;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || !s || k > 3u) return;
    TESS_IRQ_OFF();
    if (k == 0u) tess_param_set_body(tr, TX_FM_DEVELOP, (int32_t)tessera.fm_dev[tr] + s * 2);
    else if (k == 1u) tess_param_set_body(tr, TX_FC_FOLLOW, s > 0 ? 1 : 0);   /* (right OWN, left FOLLOW) */
    else if (k == 2u) tess_param_set_body(tr, TX_FC_SKIP, (int32_t)tessera.fc_skip[tr] + s * 2);
    else tess_param_set_body(tr, TX_ET_ROLE, (int32_t)tessera.et_role[tr] + (s > 0 ? 1 : -1));   /* (Entries' ROLE) */
    TESS_IRQ_ON();
}

static void pg_fill(uint32_t tr);                      /* (pat_gen.c) */
/* the PIECE page (GLO), the project's: KNOB 1 LENGTH, 2 SHAPE, 3 PEAK (ARCH, PLATEAU, VALLEY, STEPS) or COUNT (WAVES,
 * BUILDS, STEPS: COUNT), 4 END; layer 1 (OCT+ held) USER's levels 1-4, layer 2 (OCT- held) 5-8 */
void tessera_piece_knob(uint32_t k, int32_t s, int layer)
{
    uint32_t sh = tessera.pl_shape;
    tessera_ensure_init();
    if (!s || k > 3u) return;
    TESS_IRQ_OFF();
    if (layer) tess_param_set_body(0, TX_PL_USER1 + (layer == 2 ? 4u : 0u) + k, (int32_t)tessera.pl_user[(layer == 2 ? 4u : 0u) + k] + s * 2);
    else if (k == 0u) tess_param_set_body(0, TX_PL_LENGTH, (int32_t)tessera.pl_length + s);
    else if (k == 1u) tess_param_set_body(0, TX_PL_SHAPE, (int32_t)tessera.pl_shape + s);
    else if (k == 2u && (sh == PL_WAVES || sh == PL_BUILDS || sh == PL_STEPS))
        tess_param_set_body(0, TX_PL_COUNT, (int32_t)tessera.pl_count + s);
    else if (k == 2u) tess_param_set_body(0, TX_PL_PEAK, (int32_t)tessera.pl_peak + s);
    else tess_param_set_body(0, TX_PL_END, (int32_t)tessera.pl_end + s);
    TESS_IRQ_ON();
}

/* ORDER by the knob: one turn of a track's knob (detents less than ET_TURN_MS apart) swaps only where it stops. A rank
 * another track holds, passed on the way, is lent: that track gets it back at the next detent (Theo 2026-11-17: T1 1ST,
 * T2 turned AUTO -> 2ND went through 1ST and left T1 AUTO). The editor, MIDI and the project's values swap as before */
#define ET_TURN_MS 1500u
static struct { uint8_t tr, k, krank, orig, last; uint32_t t; } et_turn;   /* tr, k: track + 1 (0 none); orig: tr's
                                                                            * rank before the turn; k's lent krank */
static void et_order_turn(uint32_t tr, int32_t dir)
{
    uint8_t note = 0;
    int32_t o = (int32_t)tessera.et_order[tr] + (dir > 0 ? 1 : -1);   /* (the step from where the knob is) */
    if (et_turn.tr == tr + 1u && fm1_ms - et_turn.t < ET_TURN_MS && tessera.et_order[tr] == et_turn.last) {
        uint32_t k = et_turn.k ? et_turn.k - 1u : 0u;
        if (et_turn.k && tessera.et_order[k] == et_turn.orig) {   /* (the rank lent: back to its track) */
            tessera.et_order[k] = et_turn.krank;
            note = et_turn.k;
        }
        tessera.et_order[tr] = et_turn.orig;
    } else {
        et_turn.orig = tessera.et_order[tr];
    }
    et_turn.k = 0;
    et_swapped = 0;
    tess_param_set_body(tr, TX_ET_ORDER, o);
    if (et_swapped) {                                   /* (a rank taken: lent until the next detent) */
        et_turn.k = et_swapped;
        et_turn.krank = tessera.et_order[tr];
    } else if (note && note != tr + 1u) {
        et_swapped = note;                              /* ("T1 NOW 1ST": it has its rank back) */
    }
    et_turn.tr = (uint8_t)(tr + 1u);
    et_turn.last = tessera.et_order[tr];
    et_turn.t = fm1_ms;
}

/* the ENTRIES page (GLO), the project's: KNOB 1 ENTRIES, 2 DWELL, 3 STYLE, 4 FADE; OCT+ held (layer 1): KNOB k track
 * k's ROLE; OCT- held (layer 2): its ORDER (et_order_turn); Tessera MIDI's OCT- held (layer 3): the selected track's
 * KNOB 1 ROLE, KNOB 2-4 its grid cells for A, B, C */
void tessera_entries_knob(uint32_t k, int32_t s, int layer)
{
    tessera_ensure_init();
    if (!s || k >= (layer ? (uint32_t)TESSERA_TRACKS : 4u)) return;   /* (a layer: k the track, 8 tracks: up to T8) */
#if TESSERA_MIDI_ONLY
    if (layer == 3 && (k > 3u || song.sel >= TESSERA_TRACKS)) return;
#endif
    TESS_IRQ_OFF();
    if (layer == 2) et_order_turn(k, s);
#if TESSERA_MIDI_ONLY
    else if (layer == 3 && k)                         /* (the selected track's cells: KNOB 2-4 A, B, C; k the knob) */
        tess_param_set_body(song.sel, TX_ET_CELLA + k - 1u,
                            (int32_t)(tessera.et_grid[k - 1u] >> (2u * song.sel) & 3u) + (s > 0 ? 1 : -1));
    else if (layer == 3) tess_param_set_body(song.sel, TX_ET_ROLE, (int32_t)tessera.et_role[song.sel] + (s > 0 ? 1 : -1));
#endif
    else if (layer) tess_param_set_body(k, TX_ET_ROLE, (int32_t)tessera.et_role[k] + (s > 0 ? 1 : -1));
    else if (k == 0u) tess_param_set_body(0, TX_ET_AMOUNT, (int32_t)tessera.et_amount + s * 2);
    else if (k == 1u) tess_param_set_body(0, TX_ET_DWELL, (int32_t)tessera.et_dwell + s);
    else if (k == 2u) tess_param_set_body(0, TX_ET_STYLE, s > 0 ? 1 : 0);   /* (right FADE, left CUT) */
    else tess_param_set_body(0, TX_ET_FADE, (int32_t)tessera.et_fade + s);
    TESS_IRQ_ON();
}

/* the CHAIN page (GLO), the project's: KNOB 1 FORM, 2 PHRASE, 3 WANDER; OCT+ held (layer): KNOB k place k's REPEAT */
void tessera_chain_knob(uint32_t k, int32_t s, int layer)
{
    tessera_ensure_init();
    if (!s || k > 3u) return;
    TESS_IRQ_OFF();
    if (layer) tess_param_set_body(0, TX_FC_REP1 + k, (int32_t)tessera.fc_rep[k] + s);
    else if (k == 0u) tess_param_set_body(0, TX_FC_FORM, (int32_t)tessera.fc_form + s);
    else if (k == 1u) tess_param_set_body(0, TX_FC_PHRASE, (int32_t)tessera.fc_phrase + s);
    else if (k == 2u) tess_param_set_body(0, TX_FC_WANDER, (int32_t)tessera.fc_wander + s * 2);
    TESS_IRQ_ON();
}

/* OCT- held on the ENERGY page: KNOB 1 the selected track's DEPTH (ui_input.c) */
void tessera_en_layer_knob(uint32_t k, int32_t s)
{
    uint32_t tr = song.sel;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || !s || k) return;
    TESS_IRQ_OFF();
    tess_param_set_body(tr, TX_EN_DEPTH, (int32_t)tessera.en_depth[tr] + s);
    TESS_IRQ_ON();
}

/* TWEAK page encoders: 0 SHIFT, 1 DROP, 2 HUMAN, 3 FOLLOW */
static void tess_tweak_knob_body(uint32_t k, int32_t s)
{
    tessera_ensure_init();
    uint32_t tr = song.sel;
    if (tr >= TESSERA_TRACKS || !s) return;
    tessera_evolve_t *ev = &tessera.evolve[tr];

    if (k == 0u) {
        int32_t v = (int32_t)ev->shift + s;
        ev->shift = (int8_t)(v < -24 ? -24 : v > 24 ? 24 : v);
    } else if (k == 1u) {
        int32_t v = (int32_t)ev->drop + s * 2;
        ev->drop = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    } else if (k == 2u) {
        int32_t v = (int32_t)ev->human + s * 2;
        ev->human = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    } else if (k == 3u) {
        int32_t dir = s > 0 ? 1 : -1, f = (int32_t)ev->follow + dir;
        if (f == (int32_t)tr + 1) f += dir;                  /* not itself */
        if (f < 0 || f == (int32_t)tr + 1) f = 0;
        if (f > (int32_t)TESSERA_TRACKS) f = (int32_t)TESSERA_TRACKS;
        if (f == (int32_t)tr + 1) f = 0;
        ev->follow = (uint8_t)f;
        tessera.hold_mem[tr] = 0;
        tessera.f_anchor[tr] = 0;
    }
}
void tessera_tweak_knob(uint32_t k, int32_t s)
{
    TESS_IRQ_OFF();
    tess_tweak_knob_body(k, s);
    TESS_IRQ_ON();
}

/* TWEAK 2 page encoders: 0 BRANCH, 1 TO (OFF, then each other track with COIN, TOGGLE, LATCH), 2 LOGIC (OFF, then
 * AND, OR, XOR, NOT, each with the other tracks), 3 COND. Another track as a slot 0..2 (this one left out) */
static uint32_t tess_other(uint32_t tr, uint32_t slot) { return slot + (slot >= tr) + 1u; }   /* -> 1..4 */
static uint32_t tess_slot_of(uint32_t tr, uint32_t t) { return t - 1u - (t - 1u > tr); }
static int32_t tess_step_idx(int32_t i, int32_t s, int32_t n)
{
    i += s > 0 ? 1 : -1;
    return i < 0 ? 0 : i >= n ? n - 1 : i;
}
static void tess_tweak2_knob_body(uint32_t k, int32_t s)
{
    tessera_ensure_init();
    uint32_t tr = song.sel;
    if (tr >= TESSERA_TRACKS || !s) return;
    tessera_evolve_t *ev = &tessera.evolve[tr];
    int32_t i;

    if (k == 0u) {
        int32_t v = (int32_t)ev->branch + s * 2;
        ev->branch = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    } else if (k == 1u) {
        i = ev->br_to && ev->br_to != tr + 1u ? 1 + (int32_t)(tess_slot_of(tr, ev->br_to) * TESS_BR_COUNT + ev->br_mode) : 0;
        i = tess_step_idx(i, s, 1 + (TESSERA_TRACKS - 1) * TESS_BR_COUNT);
        if (!i) ev->br_to = 0;
        else {
            ev->br_to = (uint8_t)tess_other(tr, (uint32_t)(i - 1) / TESS_BR_COUNT);
            ev->br_mode = (uint8_t)((uint32_t)(i - 1) % TESS_BR_COUNT);
        }
        ev->br_side = 0;
    } else if (k == 2u) {
        i = ev->logic && ev->lg_with && ev->lg_with != tr + 1u ?
            1 + (int32_t)((ev->logic - 1u) * (TESSERA_TRACKS - 1) + tess_slot_of(tr, ev->lg_with)) : 0;
        i = tess_step_idx(i, s, 1 + (TESS_LG_COUNT - 1) * (TESSERA_TRACKS - 1));
        if (!i) ev->logic = TESS_LG_OFF, ev->lg_with = 0;
        else {
            ev->logic = (uint8_t)(1u + (uint32_t)(i - 1) / (TESSERA_TRACKS - 1));
            ev->lg_with = (uint8_t)tess_other(tr, (uint32_t)(i - 1) % (TESSERA_TRACKS - 1));
        }
    } else if (k == 3u) {
        ev->cond = (uint8_t)tess_step_idx(ev->cond, s, TESS_COND_COUNT);
    }
}
void tessera_tweak2_knob(uint32_t k, int32_t s)
{
    TESS_IRQ_OFF();
    tess_tweak2_knob_body(k, s);
    TESS_IRQ_ON();
}

static int32_t tess_scale_steps(const track_t *t, int32_t n, int32_t k);
static int32_t tess_follow_source(uint32_t src, uint32_t tr);
static void tessera_answer_heard(uint32_t src, uint32_t note);   /* (answer.c) */

/* track tr played note n (its own, or a key on it): CANON's memory, RHYTHM's count, and each track that FOLLOWs with
 * HOLD on tr samples its followed note now */
static void tess_lead_note(uint32_t tr, int32_t n)
{
    tessera.f_hist[tr][tessera.f_cnt[tr] & 15u] = (uint8_t)(n + 1);
    tessera.f_cnt[tr]++;
    for (uint32_t f = 0; f < TESSERA_TRACKS; f++) {
        int32_t m;
        if (tessera.follow_hold[f] != tr + 1u || !tessera.evolve[f].follow || f == tr) continue;
        m = tess_follow_source((uint32_t)tessera.evolve[f].follow - 1u, f);
        if (m >= 0) tessera.hold_mem[f] = (uint8_t)(m + 1);
    }
}
/* FOLLOW HOLD: track tr has just played a note. Each track that FOLLOWs with HOLD on tr samples its followed note now
 * (the tracks step in index order: a lower source's note is this step's, a higher one's the step before) */
#if TESS_BREATH
static uint32_t tess_beat_units(void);
/* each track's played sixteenths (BUSY; Make room, Fill gaps): tessera.rel_now this bar's, rel_last the bar before's,
 * a bit a sixteenth (a bar's first at bit 0); busy: rel_last's count (16: 32767) eased, half the way a bar, halved a
 * bar it was silent. Brought up to date (tess_rel_roll) as a hit or a reader comes; PLAY clears them */
static uint32_t tess_rel_pos(void)
{
    return (beat_n * 4u + beat_pos % MIDI_BEAT_UNITS * 4u / MIDI_BEAT_UNITS) & 31u;
}
static void tess_rel_roll(uint32_t tr)
{
    uint32_t gap = (uint16_t)(bar_n - tessera.rel_bar[tr]), m, n = 0;
    if (!gap) return;
    m = tessera.rel_last[tr] = gap == 1u ? tessera.rel_now[tr] : 0u;
    tessera.rel_now[tr] = 0;
    tessera.rel_bar[tr] = (uint16_t)bar_n;
    for (; m; m &= m - 1u) n++;                       /* (its sixteenths: no popcount in the libgcc) */
    tessera.busy[tr] = (uint16_t)((tessera.busy[tr] + (n >= 16u ? 32767u : n * 2048u)) / 2u);
    if (gap > 1u) tessera.busy[tr] = (uint16_t)(tessera.busy[tr] >> (gap > 15u ? 15u : gap - 1u));
}
uint32_t tessera_busy(uint32_t tr)
{
    tess_rel_roll(tr);
    return tessera.busy[tr];
}
/* Make room and Fill gaps (tessera.rl_room, rl_gaps: OFF or the track + 1): whether track tr's hit plays. Fill gaps:
 * not on a sixteenth that track plays (this bar's for a track before tr, already stepped; else the bar before's).
 * Make room: dropped three quarters of that track's BUSY of the time, drawn from the SEED and the place (the
 * generator's stream untouched: a piece replays the same) */
static int tess_rel_keep(uint32_t tr)
{
    uint32_t x, pos = tess_rel_pos(), h;
    if ((x = tessera.rl_gaps[tr]) && --x != tr && x < TESSERA_TRACKS) {
        tess_rel_roll(x);
        if ((x < tr ? tessera.rel_now[x] : tessera.rel_last[x]) >> pos & 1u) return 0;
    }
    if ((x = tessera.rl_room[tr]) && --x != tr && x < TESSERA_TRACKS) {
        h = ((uint32_t)tessera.seed[tr] + 1u) * 0x9E3779B1u ^ (bar_n * 32u + pos) * 0x85EBCA6Bu;
        h ^= h >> 15;
        if ((h & 32767u) < tessera_busy(x) * 3u / 4u) return 0;
    }
    return 1;
}
/* Keep out (tessera.rl_avoid): a note a unison or a second (in any octave) from one that track holds (its step's
 * notes, or one struck within the beat) moves to the first clear of a third or so up, down, a fourth up, down, a fifth
 * (snapped to the scale); none clear: as it was */
static int32_t tess_keep_out(const track_t *t, uint32_t tr, int32_t n)
{
    static const int8_t TRY[] = {0, 3, -3, 4, -4, 5, -5};
    uint32_t x = tessera.rl_avoid[tr], i, k, hn = 0;
    uint8_t h[5];
    if (!x || --x == tr || x >= TESSERA_TRACKS || trk[x].p[P_MUTE]) return n;
    for (i = 0; i < trk[x].seq_n && hn < 4u; i++) h[hn++] = trk[x].seq_notes[i];
    if (tess_beat_units() - tessera.hit_at[x] < MIDI_BEAT_UNITS) h[hn++] = tessera.last_note[x];
    for (k = 0; k < NELEM(TRY); k++) {
        int32_t m = k ? tessera_snap_plain(t, n + TRY[k]) : n;
        if (m < 0 || m > 127) continue;
        for (i = 0; i < hn; i++) {
            uint32_t d = (uint32_t)(m - (int32_t)h[i] + 120) % 12u;
            if (d <= 2u || d >= 10u) break;
        }
        if (i == hn) return m;
    }
    return n;
}
#endif
void tessera_hold_hit(uint32_t tr)
{
#if TESS_BREATH
    if (!trk[tr % NTRK].p[P_MUTE]) {                  /* (HITS: cord.c; BUSY, and the sixteenths) */
        tessera.hit_at[tr % TESSERA_TRACKS] = tess_beat_units();
        tess_rel_roll(tr % TESSERA_TRACKS);
        tessera.rel_now[tr % TESSERA_TRACKS] |= 1u << tess_rel_pos();
    }
#endif
    cord_clock_hit(tr);                                     /* (a CLOCK cord from its GATE: a hit is a step) */
    cord_hold_note(tr);                                     /* (HOLD mods clocked by its notes) */
    tess_live_lead &= (uint8_t)~(1u << tr);                 /* (its own note is the newer one) */
    int32_t n = tessera.last_note[tr];                      /* (its note, as FOLLOW takes it: a STEP track's highest) */
    if (tessera.mode[tr] == TESS_ENG_OFF) {
        for (uint32_t i = n = 0; i < trk[tr].seq_n; i++) if ((int32_t)trk[tr].seq_notes[i] > n) n = trk[tr].seq_notes[i];
        tessera.last_note[tr] = (uint8_t)n;                 /* (the NOTE mod of a STEP track: cord.c; read nowhere else) */
    }
    if (tessera.mode[tr] != TESS_ENG_OFF) tessera_answer_heard(tr, (uint32_t)n);   /* (an ANSWER with it as SOURCE) */
    tess_lead_note(tr, n);
}
/* a key (or MIDI IN) on track tr: the tracks that FOLLOW it hear it as one of its notes, as an ANSWER with it as
 * SOURCE does (tessera_answer_key); CANON, RHYTHM SOURCE and HOLD count it. A STEP pattern playing on tr still wins;
 * on a generator the newer note wins. Not the cords (the GATE / NOTE sources stay what the track plays) */
void tessera_follow_key(uint32_t tr, uint32_t note)
{
    if (tr >= TESSERA_TRACKS || note > 127u) return;
    tessera.follow_mem[tr] = (uint8_t)(note + 1u);
    tess_live_lead |= (uint8_t)(1u << tr);
    tess_lead_note(tr, (int32_t)note);
}
/* the note FOLLOW gives track tr, -1 none: with HOLD, the one last sampled (the first hit samples one at once) */
static int32_t tess_follow_note(uint32_t tr)
{
    uint32_t src = (uint32_t)tessera.evolve[tr].follow - 1u, h = tessera.follow_how[tr];
    if (TESS_FH_IS_CANON(h))                               /* CANON n: its note n back, none until it has played them */
        return src < TESSERA_TRACKS ? (int32_t)tessera.f_hist[src][(tessera.f_cnt[src] - 2u - (h - TESS_FH_CANON)) & 15u] - 1 : -1;
    if (!tessera.follow_hold[tr]) return tess_follow_source(src, tr);
    if (!tessera.hold_mem[tr]) {
        int32_t n = tess_follow_source(src, tr);
        if (n >= 0) tessera.hold_mem[tr] = (uint8_t)(n + 1);
    }
    return (int32_t)tessera.hold_mem[tr] - 1;
}
#if TESS_GENRE
/* track tr follows an ATLAS track's kicks only (RHYTHM NOKICK, AFTER): the notes are its own, the drums' say nothing */
static int tess_follow_kicks(uint32_t tr)
{
    uint32_t src = (uint32_t)tessera.evolve[tr].follow - 1u;
    return tessera.follow_rhy[tr] >= TESS_FR_NOKICK && src < TESSERA_TRACKS && tessera.mode[src] == TESS_ENG_GRIDS;
}
/* seq.c seq_advance: the tracks to step after their source, a bit each: such a track before its ATLAS track would see
 * each kick a step late */
uint32_t tessera_kick_after(void)
{
    uint32_t tr, m = 0;
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if (tessera.evolve[tr].follow > tr + 1u && tess_follow_kicks(tr)) m |= 1u << tr;
    return m;
}
#else
#define tess_follow_kicks(tr) 0
#endif
/* FOLLOW's RHYTHM and BASS: whether this step plays. SOURCE: only when the followed track has played since this track
 * last looked (a lower track's note is this step's, a higher one's the step before, as LOGIC); BOTH: its own hits too;
 * KICK (8-track builds): as SOURCE, only the source's kicks counted (an ATLAS track's part 0; any other: never).
 * BASS: on the bar's strong beats only (1 and 3); CANON: a rest until the source has played that far. No random draw */
static int tess_follow_gate(const track_t *t, uint32_t tr, int g, uint8_t *vel)
{
    uint32_t src = (uint32_t)tessera.evolve[tr].follow - 1u, rhy = tessera.follow_rhy[tr], h = tessera.follow_how[tr];
    uint32_t spb = tess_steps_per_bar(t), half = spb > 1u && !(spb & 1u) ? spb / 2u : spb;
    if (src >= TESSERA_TRACKS) return g;
    if (h == TESS_FH_BASS && (tessera.evolve[tr].step_cnt + spb - 1u) % half)
        return 0;                                           /* (off the beat: the source's notes kept for it) */
    if (rhy) {
        int fresh = tessera.f_cnt[src] != tessera.f_seen[tr];
        tessera.f_seen[tr] = tessera.f_cnt[src];
#if TESS_FR_KICKS
        if (rhy == TESS_FR_KICK) {                          /* (KICK: the source's kicks only, as SOURCE) */
            fresh = tessera.k_cnt[src] != tessera.k_seen[tr];
            tessera.k_seen[tr] = tessera.k_cnt[src];
            rhy = TESS_FR_SOURCE;
        }
#endif
#if TESS_GENRE
        if (rhy >= TESS_FR_NOKICK) {                        /* (NOKICK: its own hits off the kicks; AFTER: the step
                                                             * after each kick) */
            uint32_t kick = tessera.k_cnt[src] != tessera.k_seen[tr], b = 1u << tr;
            tessera.k_seen[tr] = tessera.k_cnt[src];
            if (rhy == TESS_FR_NOKICK) g = g && !kick;
            else g = !kick && (tessera.k_aft & b);
            tessera.k_aft = (uint8_t)(kick ? tessera.k_aft | b : tessera.k_aft & ~b);
            if (g && !*vel) *vel = 100;
            return g && (!TESS_FH_IS_CANON(h) || tess_follow_kicks(tr) || tess_follow_note(tr) >= 0);
        }
#endif
        g = rhy == TESS_FR_SOURCE ? fresh : g || fresh;
        if (g && !*vel) *vel = 100;
    }
    return g && (!TESS_FH_IS_CANON(h) || tess_follow_note(tr) >= 0);
}
/* FOLLOW's HOW on the source's note s (snapped to this track's scale), then SHIFT's scale degrees. CHORD: the third,
 * fifth or seventh of the chord on s nearest this track's last note; CONTRA: s mirrored around the first note followed,
 * as many scale degrees the other way;
 * BASS: one octave down, two from 60 up; HARM: s's degree counted into the CHORD track's chord, SHIFT chord notes
 * further (tessera_harm_degree; no CHORD track: as SAME); SAME and CANON: s */
static int32_t tess_scale_index(const track_t *t, int32_t n, int32_t c);
/* a generator's note n on track tr: tessera_snap_note (QNT HARM counts it); ANSWER's are the notes played, counted
 * already on the keys (seq.c kb_map), so only snapped */
static int32_t tess_snap_gen(const track_t *t, uint32_t tr, int32_t n)
{
    return tessera.mode[tr] == TESS_ENG_ANSWER ? tessera_snap_plain(t, n) : tessera_snap_note(t, n);
}
static int32_t tess_follow_how(const track_t *t, uint32_t tr, int32_t s, int32_t shift)
{
    uint32_t h = tessera.follow_how[tr];
    if (h == TESS_FH_HARM)
        return tessera_harm_degree(t, tess_scale_index(t, s, 60 + (int32_t)(t->p[P_ROOT] % 12)) + shift);
    if (h == TESS_FH_CHORD) {
        int32_t to = tessera.f_cnt[tr] ? (int32_t)tessera.last_note[tr] - tess_trn(t, tr) : s + 3, best = s, d;
        for (d = 2; d <= 6; d += 2) {
            int32_t c = tess_scale_steps(t, s, d + shift), o = to - c;
            c += (o >= 0 ? (o + 6) / 12 : -((6 - o) / 12)) * 12;   /* (the octave nearest the last note) */
            if (d == 2 || (c > to ? c - to : to - c) < (best > to ? best - to : to - best)) best = c;
        }
        return best;
    }
    if (h == TESS_FH_CONTRA) {
        int32_t a, n, k = 0, dir;
        if (!tessera.f_anchor[tr]) tessera.f_anchor[tr] = (uint8_t)(s + 1);
        n = a = (int32_t)tessera.f_anchor[tr] - 1;
        dir = s > a ? 1 : -1;
        while (k > -64 && k < 64 && (dir > 0 ? n < s : n > s)) { n = tess_scale_steps(t, n, dir); k += dir; }
        s = tess_scale_steps(t, a, -k);
        s = s < 0 ? 0 : s > 127 ? 127 : s;
    } else if (h == TESS_FH_BASS) {
        s -= s >= 60 ? 24 : 12;
        if (s < 0) s += 12;
    }
    return tess_scale_steps(t, s, shift);
}

static uint32_t planner_pull(void);                    /* (planner.c: the piece's last 5 %) */
/* a planned piece's end: note n moved to the root or the fifth (in the scale) when one is two semitones away or less,
 * at the chance planner_pull gives, tossed on a hash of the SEED and the step (PLAY replays it, the stream untouched) */
static int32_t tess_resolve(const track_t *t, uint32_t tr, int32_t n)
{
    static const int8_t D[5] = {0, -1, 1, -2, 2};
    uint32_t pull = planner_pull(), h, i;
    int32_t trn = tess_trn(t, tr), r = ((int32_t)(t->p[P_ROOT] % 12) + trn % 12 + 24) % 12;
    if (!pull) return n;
    h = ((uint32_t)tessera.seed[tr] + 1u) * 2654435761u ^ (bar_n * 64u + tessera.evolve[tr].step_cnt) * 2246822519u ^ tr;
    h ^= h >> 15;
    if (h % 100u >= pull) return n;
    for (i = 0; i < 5u; i++) {
        int32_t m = n + D[i], pc = m % 12;
        if (m < 0 || m > 127 || (pc != r && pc != (r + 7) % 12)) continue;
        if (tessera_snap_plain(t, m - trn) == m - trn) return m;   /* (the fifth only where the scale has it) */
    }
    return n;
}
static void tess_clock_step_body(track_t *t, uint32_t tr);
/* The key a generator's note moves up by before the snap: the generators write C minor (MARKOV adds ROOT itself), so
 * ROOT on another note plays its whole scale, not C minor's notes snapped into it (ANSWER plays the keys' notes) */
static int32_t tess_key(const track_t *t, uint32_t tr)
{
    return tessera.mode[tr] == TESS_ENG_MARKOV || tessera.mode[tr] == TESS_ENG_ANSWER ? 0 : (int32_t)(t->p[P_ROOT] % 12);
}
#include "step_seed.c"                                  /* STEP as seed: TURING, EUCLID, MARKOV, MORPH from a STEP pattern */
static uint32_t cord_smask[NTRK];                       /* (cord.c: the cords on Tessera settings, per track) */
static void cord_step_begin(uint32_t tr);
static void cord_step_end(uint32_t tr);
static int32_t cord_tess_get(uint32_t tr, uint32_t x);
static void tess_branch_on(track_t *v, uint32_t note, uint32_t vel, uint32_t off);
/* QUAD's LINK (the four-track hook): this track's step also moves each QUAD track it links (a bit each, in track
 * order) on a cell and plays it on that track's voice for this step's gate (tess_branch_on: its gate count or its next
 * own step lets it go). One hop: a linked step moves no further LINK. The tracks step in index order, so it replays the
 * same */
static void tess_quad_link(const track_t *t, uint32_t tr)
{
    const tessera_quad_t *q = &tessera.quad[tr];
    if (tessera.mode[tr] != TESS_ENG_QUAD || !q->link) return;   /* (muted: it still moves them) */
    for (uint32_t to = 0; to < TESSERA_TRACKS; to++) {
        gen_out_t out = {0, 60, 100, 0, 0, 0};
        track_t *v = &trk[to];
        int32_t n;
        if (to == tr || !((q->link >> to) & 1u) || tessera.mode[to] != TESS_ENG_QUAD) continue;
        gen_quad_step(&tessera.quad[to], &tessera.rnd[to], &out);
        tessera.cv[to] = out.cv;
        if (!out.gate) continue;
        n = tessera_snap_note(v, out.note + tess_key(v, to)) + tess_trn(v, to) + tessera.evolve[to].shift;
        n = n < 0 ? 0 : n > 127 ? 127 : n;
        tess_branch_on(v, (uint32_t)n, out.vel,
                       seq_div_samples((uint32_t)t->p[P_SDIV]) * (uint32_t)(t->p[P_SGATE] ? t->p[P_SGATE] : 64) / 128u);
    }
}
/* QUAD's columns, on the first QUAD track's steps (before its row plays): a column whose MOVE is not STOP moves every
 * EVERY steps: DOWN its cells a row down the four tracks (track 4's to track 1; 8-track builds: tess_quad_rows), UP a
 * row up, RAND by 1..3 rows (a draw of that track's). All four rows turn, a track not in QUAD too: its row keeps the
 * notes till it comes back */
uint32_t tessera_quad_every(uint32_t c) { return GEN_QC_EVERY[(tessera.qcol[c & 3u] >> 2) % GEN_QC_EVERY_N]; }
#if CORE_TRACKS > 4
/* the grid's rows: tracks 1..4 as on the FM-1, all 8 once a track 5..8 is in QUAD (one 8-row grid: a column moves
 * down tracks 1..8, track 8's cell to track 1). A project with no QUAD past track 4 plays as on the FM-1 */
static uint32_t tess_quad_rows(void)
{
    for (uint32_t i = 4u; i < TESSERA_TRACKS; i++)
        if (tessera.mode[i] == TESS_ENG_QUAD) return TESSERA_TRACKS;
    return 4u;
}
#define TESS_QUAD_ROWS rows
#else
#define TESS_QUAD_ROWS TESSERA_TRACKS
#endif
static void tess_quad_cols(uint32_t tr)
{
    uint32_t i, c;
#if CORE_TRACKS > 4
    uint32_t rows = tess_quad_rows();
#endif
    for (i = 0; i < tr; i++)
        if (tessera.mode[i] == TESS_ENG_QUAD) return;
    for (c = 0; c < 4u; c++) {
        uint32_t m = tessera.qcol[c] & 3u, by;
        uint8_t col[TESSERA_TRACKS];
        if (m == GEN_QC_STOP || ++tessera.qcol_cnt[c] < tessera_quad_every(c)) continue;
        tessera.qcol_cnt[c] = 0;
        by = m == GEN_QC_DOWN ? 1u : m == GEN_QC_UP ? TESS_QUAD_ROWS - 1u : 1u + gen_rnd(&tessera.rnd[tr], TESS_QUAD_ROWS - 1u);
        for (i = 0; i < TESS_QUAD_ROWS; i++) col[i] = tessera.quad[i].cell[c];
        for (i = 0; i < TESS_QUAD_ROWS; i++) tessera.quad[(i + by) % TESS_QUAD_ROWS].cell[c] = col[i];
    }
}
void tessera_clock_step(track_t *t)
{
    uint32_t tr = trk_index(t);
    if (tr >= TESSERA_TRACKS) return;
    tess_in_step = 1;
    if (!cord_smask[tr]) {
        tess_clock_step_body(t, tr);
        tess_quad_link(t, tr);
    } else {
        cord_step_begin(tr);                            /* the cords on its settings, for this step only */
        tess_clock_step_body(t, tr);
        tess_quad_link(t, tr);
        cord_step_end(tr);
    }
    tess_in_step = 0;
    tess_run_k[tr] = seq_run_step[tr] + 1u;
}
/* TWEAK 2 (Logic and Branches). LOGIC: this step's hit g against track lg_with's last step (tessera.hit, what it
 * played on its own voice). The tracks step in index order, so a lower track's hit is this step's, a higher one's the
 * step before. OR and XOR can make a rest play: the generator's note of the step. No random draw */
static int tess_logic(uint32_t tr, int g)
{
    const tessera_evolve_t *ev = &tessera.evolve[tr];
    int o;
    if (!ev->logic || !ev->lg_with || ev->lg_with > TESSERA_TRACKS || ev->lg_with == tr + 1u) return g;
    o = tessera.hit[ev->lg_with - 1u] != 0;
    switch (ev->logic) {
    case TESS_LG_AND: return g && o;
    case TESS_LG_OR: return g || o;
    case TESS_LG_XOR: return g != o;
    case TESS_LG_NOT: return g && !o;
    }
    return g;
}
/* COND (Elektron's trig conditions, a bar at a time): a:b plays in bar a of every b, counted from PLAY (with FORM on,
 * from the section's start); FIRST only in the first bar, !FIRST in every other. No random draw */
static const uint8_t TESS_COND_AB[TESS_COND_COUNT][2] = {{0, 1}, {1, 2}, {2, 2}, {1, 4}, {2, 4}, {3, 4}, {4, 4}, {1, 8},
                                                         {8, 8}, {0, 1}, {0, 1}};
static const char *const TESS_COND_NAME[TESS_COND_COUNT] = {"OFF", "1:2", "2:2", "1:4", "2:4", "3:4", "4:4", "1:8",
                                                            "8:8", "FIRST", "!FIRST"};
const char *tessera_cond_name(uint32_t cond) { return TESS_COND_NAME[cond < TESS_COND_COUNT ? cond : 0u]; }
static int tess_cond(uint32_t tr)
{
    const tessera_evolve_t *ev = &tessera.evolve[tr];
    uint32_t c = ev->cond;
    if (c == TESS_COND_OFF || c >= TESS_COND_COUNT) return 1;
    if (c == TESS_COND_FIRST) return ev->cond_first;
    if (c == TESS_COND_NFIRST) return !ev->cond_first;
    return ev->cond_bar % TESS_COND_AB[c][1] == TESS_COND_AB[c][0] - 1u;
}
/* BRANCH (Mutable Instruments Branches' coin): the track a hit plays on, this one or br_to. COIN tosses each hit
 * (BRANCH the chance it goes over); TOGGLE: a toss won moves the hits to the other side, where they stay until the
 * next one won (100: they alternate); LATCH: one toss a bar (tessera_evolve_tick), the bar's hits all on its side.
 * The tosses use the track's stream, so they replay with its SEED. Off (no draw): BRANCH 0 or no TO */
static uint32_t tess_branch(uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    if (!ev->branch || !ev->br_to || ev->br_to > TESSERA_TRACKS || ev->br_to == tr + 1u) return tr;
    if (ev->br_mode == TESS_BR_COIN) return gen_rnd(&tessera.rnd[tr], 100u) < ev->branch ? ev->br_to - 1u : tr;
    if (ev->br_mode == TESS_BR_TOGGLE && gen_rnd(&tessera.rnd[tr], 100u) < ev->branch) ev->br_side ^= 1u;
    return ev->br_side ? ev->br_to - 1u : tr;
}
/* A BRANCHed note on track v's voice: kept in its seq_notes with this step's length, so its own gate countdown
 * (seq.c) or its next step lets it go (br_in: a generator's next step) */
static void tess_branch_on(track_t *v, uint32_t note, uint32_t vel, uint32_t off)
{
    uint32_t i;
    for (i = 0; i < v->seq_n && v->seq_notes[i] != note; i++)
        ;
    if (i == v->seq_n && v->seq_n >= sizeof v->seq_notes) return;   /* (full: not played, nothing to hang) */
    trk_note_on(v, note, vel);
    if (i == v->seq_n) v->seq_notes[v->seq_n++] = (uint8_t)note;
    if (v->seq_off < off) v->seq_off = off;
    tessera.br_in[trk_index(v)] = 1;
}

/* Capture (seq.c cap_gen): a note this track's step played on its own voice, off samples long, so REC held can
 * print the generator's last bars into its STEP pattern (ui_input.c capture_take) */
static void tess_cap(const track_t *t, uint32_t note, uint32_t vel, uint32_t off)
{
    uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]);
    cap_gen(t, note, vel, period ? (uint32_t)((uint64_t)off * 256u / period) : 256u);
}

/* Grids: every part that hits plays its GM drum note (kick 36, snare 38, closed hat 42, the fourth its PART4: tom 45,
 * clap 39, open hat 46, rim 37, bell 56; a DRUM track's lanes),
 * each thinned by DROP and its velocity varied by HUMAN; the fourth, a near miss, a little softer; no scale, SHIFT, FOLLOW
 * or FLOURISH: they are drums. LOCK's replay is CHAOS turned round (gen_grids_tick). The first part sounding is the
 * track's note (FOLLOW, GATE, NOTE) */
#if TESS_GENRE
/* the song's place in beat units (MIDI_BEAT_UNITS a beat) since PLAY: KICK's clock (cord.c), BUILD's (entries.c) */
static uint32_t tess_beat_units(void)
{
    return (bar_n * 4u + beat_n) * MIDI_BEAT_UNITS + beat_pos % MIDI_BEAT_UNITS;
}
#endif
#if TESS_GENRE2 && TESS_FLOURISH
/* HAT ROLLS (an ATLAS track's GEN sheet: SOME, MORE, LOTS): now and then a hat rolls within its step, 2 hits (MORE: 2 or
 * 3; LOTS on a bar's last beat up to 4), as trap and DnB hats do; twice as often on the bar's last beat. Drawn from the
 * SEED and the steps since PLAY, its own hash (the generator's stream untouched), so a piece replays the same. The other
 * parts on that step play once (seq_sub.c: only the hat recorded, fl_hits its roll; a FLOURISH or BUILD roll first) */
static uint32_t tess_hat_roll(const track_t *t, uint32_t tr)
{
    static const uint8_t CHANCE[TESS_HR_LEVELS] = {0, 8, 18, 32};
    uint32_t lv = tessera.hat_roll[tr], spb = tess_steps_per_bar(t), k = seq_run_step[tr % NTRK], h, c, last;
    if (!lv || lv >= TESS_HR_LEVELS || k == 0xFFFFFFFFu || fl_hits[tr % NTRK]) return 0;
    h = (uint32_t)tessera.seed[tr] * 0x9E3779B1u ^ k * 0x85EBCA6Bu;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12;
    last = spb >= 4u && k % spb >= spb - spb / 4u;
    c = CHANCE[lv] << last;
    if (h % 100u >= c) return 0;
    h >>= 8;
    return 2u + (lv >= 2u ? (h & 1u) : 0u) + (lv == 3u && last ? (h >> 1) & 1u : 0u);
}
#endif
static void tess_grids_play(track_t *t, uint32_t tr, const gen_out_t *out)
{
    const tessera_evolve_t *tw = &tessera.evolve[tr];
    uint32_t p, n = 0, off = seq_div_samples((uint32_t)t->p[P_SDIV]) * (uint32_t)(t->p[P_SGATE] ? t->p[P_SGATE] : 64) / 128u;
#if TESS_GENRE2 && TESS_FLOURISH
    uint32_t roll = (out->parts >> 2) & 1u ? tess_hat_roll(t, tr) : 0u, hat = 0;   /* (part 2: the hat) */
#else
    const uint32_t roll = 0;
#endif
    for (p = 0; p < GEN_GRIDS_PARTS; p++) {
        uint32_t vel = (out->accent >> p) & 1u ? 127u : p == GEN_GRIDS_TOM ? 80u : 96u;
        if (!((out->parts >> p) & 1u)) continue;
        if (tw->drop && gen_rnd(&tessera.rnd[tr], 100u) < energy_drop(tr, tw->drop)) continue;
        if (tw->human) {
            int32_t j = (int32_t)(tw->human / 5u), v = (int32_t)vel + (int32_t)gen_rnd(&tessera.rnd[tr], (uint32_t)(2 * j + 1)) - j;
            vel = (uint32_t)(v < 1 ? 1 : v > 127 ? 127 : v);
        }
        {   /* ENERGY: a rest, the sparse tide (energy.c) */
            uint8_t v8 = (uint8_t)vel;
            if (!energy_hit(tr, &v8)) continue;
            vel = v8;
        }
        trk_note_on(t, gen_grids_note(&tessera.grids[tr], p), vel);
        if (!roll || p == 2u)
            seq_sub_note(t, gen_grids_note(&tessera.grids[tr], p), vel);   /* (SUB: RATCH repeats it; HAT ROLLS the hat) */
#if TESS_GENRE2 && TESS_FLOURISH
        hat |= p == 2u;
#endif
#if TESS_FR_KICKS
        if (p == 0u) tessera.k_cnt[tr]++;               /* (the kick, part 0: a FOLLOW RHYTHM KICK hears it) */
#endif
#if TESS_GENRE
        if (p == 0u && !t->p[P_MUTE]) tessera.kick_at = tess_beat_units();   /* (and the KICK mod source: cord.c) */
#endif
        tess_cap(t, gen_grids_note(&tessera.grids[tr], p), vel, off);
        t->seq_notes[n++] = (uint8_t)gen_grids_note(&tessera.grids[tr], p);
    }
    if (!n) return;
#if TESS_GENRE2 && TESS_FLOURISH
    if (roll && hat) fl_hits[tr % NTRK] = (uint8_t)roll;
#endif
    tessera.hit[tr] = 1;
    tessera.last_note[tr] = t->seq_notes[0];
    tessera.active_gate[tr] = 1;
    tessera_hold_hit(tr);
    t->seq_n = (uint8_t)n;
    t->seq_off = off;
}

/* a note's length in samples: the step's GATE, or len quarters of it (gen_out_t len; Constellation's star sizes), never
 * past the step */
static uint32_t tess_gate_len(const track_t *t, uint32_t period, uint32_t len)
{
    uint32_t g = (uint32_t)(t->p[P_SGATE] ? t->p[P_SGATE] : 64);
    if (len) g = g * len / 4u > 127u ? 127u : g * len / 4u;
    return period * g / 128u;
}

/* Chord: the chord on degree deg of the track's scale, from an octave below middle C (CHR: ROOT's major scale, as SCL
 * CHORD's DIA chords), as its SCL CHORD makes it (CHRD, DIA3 when OFF; VOIC; q, a USER chord's quality, in CHRD's
 * place when not 0) -> its notes (before TRN and SHIFT); *rp its root, *maskp its tones above the root */
static uint32_t tess_chord_build(const track_t *t, uint32_t deg, uint32_t q, uint8_t *out, int32_t *rp, uint16_t *maskp)
{
    uint32_t m = scale_mask(t) & 0xFFFu, mode = q ? q : (uint32_t)t->p[P_CHRD], guard = 84;
    int32_t x = 48 + t->p[P_ROOT] % 12;
    if (m == 0xFFFu || !m) m = SCALE_MASK[1];
    while (deg && guard--)
        if ((m >> (uint32_t)((++x - t->p[P_ROOT] + 1200) % 12)) & 1u) deg--;
    return chord_make_as(t, mode && mode <= CH_QMAX ? mode : CH_DIA3, (uint32_t)x, out, rp, maskp);   /* (CHRD USER: DIA3) */
}
/* chord i of the track's progression: its name ("Am", 12 bytes) -> its pitch classes (bit 0 C), its root's << 12 */
uint32_t tessera_chord_at(uint32_t tr, uint32_t i, char *name)
{
    const track_t *t = &trk[tr % TESSERA_TRACKS];
    uint8_t out[CHORD_MAX];
    int32_t r;
    uint16_t mask;
    uint32_t pc;
    tr %= TESSERA_TRACKS;
    tess_chord_build(t, gen_chord_degree(&tessera.chord[tr], i), gen_chord_quality(&tessera.chord[tr], i), out, &r, &mask);
    pc = (uint32_t)((r + tess_trn(t, tr) + tessera.evolve[tr].shift) % 12 + 12) % 12;
    mask = mask ? mask : 1u;
    chord_name(name, pc, mask);
    return (((uint32_t)mask << pc | (uint32_t)mask >> (12u - pc)) & 0xFFFu) | pc << 12;
}

/* Chord: the chord on the degree the generator gives (tess_chord_build), transposed (TRN, SHIFT's semitones). A new chord lets the last go; HOLD
 * holds it to its end, BEAT to the next beat, STEP for the step's GATE. DROP and HUMAN as on any hit; FOLLOW, FLOURISH,
 * BRANCH and NOTE LENGTH pass it by. Its pitch classes are QNT CHRD's (tessera_chord_pcs) */
/* the chord's notes (tess_chord_build's out, n) as tess_chord_play strikes them are the ones the track holds */
static int tess_chord_same(const track_t *t, const tessera_chord_t *g, const uint8_t *out, uint32_t n)
{
    const tessera_evolve_t *tw = &tessera.evolve[(uint32_t)(t - trk) % TESSERA_TRACKS];
    uint32_t i, k = 0;
    for (i = 0; i < n; i++) {
        int32_t x = (int32_t)out[i] + 12 * g->oct + tess_trn(t, (uint32_t)(t - trk) % TESSERA_TRACKS) + tw->shift;
        x = x < 0 ? 0 : x > 127 ? 127 : x;
        if (k && t->seq_notes[k - 1u] == (uint8_t)x) continue;
        if (k >= t->seq_n || t->seq_notes[k] != (uint8_t)x) return 0;
        k++;
    }
    return k == t->seq_n;
}
/* BREATH: a voice's next breath, 11..19 s away in steps of the track's DIV (first: a part of it, so the voices start
 * out of step) */
static uint32_t tess_br_cycle(const track_t *t, uint32_t tr, int first)
{
    uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]), s = seq_units_of((11u + gen_rnd(&tessera.rnd[tr], 9u)) * FS);
    uint32_t n = period ? s / period : 1u;
    if (first) n = n / 4u + gen_rnd(&tessera.rnd[tr], n * 3u / 4u + 1u);
    return n < 1u ? 1u : n > 65535u ? 65535u : n;
}
/* BREATH, each step of a held chord: a voice whose cycle is up breathes in again (struck anew, softer), or at
 * BREATH's chance sits its next cycle out (released); never more than one out, and never the lowest */
static void tess_chord_breathe(track_t *t, uint32_t tr)
{
    uint32_t i, n = t->seq_n < TESS_BR_VOICES ? t->seq_n : TESS_BR_VOICES, b = tessera.ch_breath[tr];
    if (!b || tessera.chord[tr].hit != GEN_CH_HOLD || !t->seq_n) return;
    for (i = 0; i < n; i++) {
        uint32_t note = t->seq_notes[i], bit = 1u << i;
        if (tess_br.left[tr][i] > 1u) { tess_br.left[tr][i]--; continue; }
        tess_br.left[tr][i] = (uint16_t)tess_br_cycle(t, tr, 0);
        if (tess_br.out[tr] & bit) {                     /* back in */
            tess_br.out[tr] &= (uint8_t)~bit;
            trk_note_on(t, note, 64u + gen_rnd(&tessera.rnd[tr], 25u));
        } else if (i && !tess_br.out[tr] && gen_rnd(&tessera.rnd[tr], 200u) < b) {
            tess_br.out[tr] |= (uint8_t)bit;             /* sits this one out */
            trk_note_off(t, note);
        } else {                                         /* breathes: released and struck again */
            trk_note_off(t, note);
            trk_note_on(t, note, 64u + gen_rnd(&tessera.rnd[tr], 25u));
        }
    }
}

/* MOVE: this strike moves (WHEN; never with HIT HOLD). RAND: one strike a bar, drawn from the SEED and the bar */
static int tess_chord_when(uint32_t tr, const tessera_chord_t *g)
{
    uint32_t w = tessera.ch_when[tr], k = g->sk, n = g->sn;
#if TESS_CH_NOTES
    if (tessera.ch_by[tr] == TESS_CB_STEPS) return g->hit != GEN_CH_HOLD;   /* (each strike its step: WHEN not read) */
#endif
    if (!w || g->hit == GEN_CH_HOLD) return 0;
    return w == TESS_CW_LAST ? k + 1u == n : w == TESS_CW_LAST2 ? k + 2u >= n : w == TESS_CW_ODD ? k & 1u :
           w == TESS_CW_CHANGE ? g->slast : k == gen_stream(tessera.seed[tr] * 31u + g->bar) % (n ? n : 1u);
}
/* MOVE BY: the strike's notes (out, n, ascending) moved; their count. The chord's root and tones stay (QNT CHRD) */
static uint32_t tess_chord_move(const track_t *t, uint32_t tr, const tessera_chord_t *g, uint8_t *out, uint32_t n)
{
    static const int8_t ST[TESS_CB_N] = {-2, -1, 1, 2, 3, 0, 0, 0, 0, 12, 0, -1};
    uint32_t by = tessera.ch_by[tr], i;
    int32_t r;
    uint16_t m;
    if (by == TESS_CB_LEAD || by == TESS_CB_DEG1 || by == TESS_CB_DEG2)   /* (in key; LEAD the next chord) */
        n = tess_chord_build(t, by == TESS_CB_LEAD ? gen_chord_degree(g, g->idx + 1u) : g->deg + by - TESS_CB_DEG1 + 1u,
                             by == TESS_CB_LEAD ? gen_chord_quality(g, g->idx + 1u) : 0u, out, &r, &m);
    for (i = 0; i < n; i++) out[i] = (uint8_t)(out[i] + ST[by]);   /* (tess_chord_play keeps them to 0..127) */
    if (n > 1u && by == TESS_CB_INVU) {                 /* (the lowest note an octave up, on top) */
        r = out[0] + 12;
        for (i = 1; i < n; i++) out[i - 1u] = out[i];
        out[n - 1u] = (uint8_t)r;
    } else if (n > 1u && by == TESS_CB_INVD) {          /* (the highest an octave down, below) */
        r = out[n - 1u] - 12;
        for (i = n - 1u; i; i--) out[i] = out[i - 1u];
        out[0] = (uint8_t)r;
    } else if (by == TESS_CB_TOP) {
        out[n - 1u] = (uint8_t)tess_scale_steps(t, out[n - 1u], 1);
    }
#if TESS_CH_NOTES
    else if (by == TESS_CB_NOTES)                       /* (each note its own: the fourth's for a fifth and above; DEG
                                                         * in the scale, so in key; tess_chord_play keeps 0..127) */
        for (i = 0; i < n; i++) {
            int32_t o = tessera.ch_ofs[tr][i < 4u ? i : 3u];
            o = tessera.ch_odeg[tr] ? tess_scale_steps(t, out[i], o) : (int32_t)out[i] + o;
            out[i] = (uint8_t)(o < 0 ? 0 : o > 127 ? 127 : o);
        }
    else if (by == TESS_CB_STEPS) {                     /* (the whole chord by this strike's step; 0: as it is) */
        int32_t d = tessera.ch_stp[tr][tessera.ch_at[tr] % TESS_CH_SLEN];
        for (i = 0; d && i < n; i++) {
            int32_t o = tessera.ch_odeg[tr] ? tess_scale_steps(t, out[i], d) : (int32_t)out[i] + d;
            out[i] = (uint8_t)(o < 0 ? 0 : o > 127 ? 127 : o);
        }
    }
#endif
    return n;
}

static void tess_chord_play(track_t *t, uint32_t tr, uint32_t gate)
{
    const tessera_chord_t *g = &tessera.chord[tr];
    const tessera_evolve_t *tw = &tessera.evolve[tr];
    uint8_t out[CHORD_MAX];
    int32_t r, x;
    uint16_t mask;
    uint32_t vel = gate, n, i, period, br;
    if (!gate) {
        tess_chord_breathe(t, tr);
        return;
    }
    if (tw->drop && gen_rnd(&tessera.rnd[tr], 100u) < tw->drop) return;
    if (tw->human) {
        int32_t j = (int32_t)(tw->human / 5u), v = (int32_t)vel + (int32_t)gen_rnd(&tessera.rnd[tr], (uint32_t)(2 * j + 1)) - j;
        vel = (uint32_t)(v < 1 ? 1 : v > 127 ? 127 : v);
    }
#if TESS_CH_SQ
    {   /* STEPS: the strike's step may have a chord type and an inversion of its own (0: as the chord is), whatever
         * MOVE BY says (its transpose: MOVE BY STEPS only, tess_chord_move) */
        uint32_t sq = g->hit != GEN_CH_HOLD ?
                      tessera.ch_sq[tr][tessera.ch_at[tr] % TESS_CH_SLEN] : 0u, q = sq & TESS_SQ_TYPE;
        n = tess_chord_build(t, g->deg, q && q <= CH_QMAX ? q : gen_chord_quality(g, g->idx), out, &r, &mask);
        if (tess_chord_when(tr, g)) n = tess_chord_move(t, tr, g, out, n);
        for (sq >>= TESS_SQ_INV; sq && n > 1u; sq--) {   /* (the lowest note an octave up, on top) */
            x = out[0] + 12;
            for (i = 1; i < n; i++) out[i - 1u] = out[i];
            out[n - 1u] = (uint8_t)(x > 127 ? 127 : x);
        }
    }
#else
    n = tess_chord_build(t, g->deg, gen_chord_quality(g, g->idx), out, &r, &mask);
    if (tess_chord_when(tr, g)) n = tess_chord_move(t, tr, g, out, n);
#endif
    period = seq_div_samples((uint32_t)t->p[P_SDIV]);
    br = tessera.ch_breath[tr] && g->hit == GEN_CH_HOLD;
    if (br && t->seq_n && tess_chord_same(t, g, out, n)) {
        t->seq_off = period * g->hold + period;          /* BREATH: the same chord again is tied over, breathing on */
        tess_chord_breathe(t, tr);
        return;
    }
#if TESS_MIDI_FX
    uint8_t was[CHORD_MAX];                              /* (VEL AT GEN: the chord before's notes) */
    uint32_t was_n = t->seq_n < CHORD_MAX ? t->seq_n : CHORD_MAX;
    memcpy(was, t->seq_notes, was_n);
#endif
    seq_release(t);
    t->seq_n = 0;
    tess_br.out[tr] = 0;
    for (i = 0; i < TESS_BR_VOICES; i++)
        tess_br.left[tr][i] = (uint16_t)(br ? tess_br_cycle(t, tr, 1) : 0u);
#if TESSERA_MIDI_ONLY
    chord_out_set(tr, out, n, chord_bass && n > 1u, 12 * g->oct + tess_trn(t, tr) + tw->shift);   /* (BASS
                                                         * CH, CH SPREAD: midi_out.c, before the notes) */
#endif
    for (i = 0; i < n; i++) {
        x = (int32_t)out[i] + 12 * g->oct + tess_trn(t, tr) + tw->shift;
        x = x < 0 ? 0 : x > 127 ? 127 : x;
        if (t->seq_n && t->seq_notes[t->seq_n - 1u] == (uint8_t)x) continue;
#if TESS_MIDI_FX
        {   uint32_t k = 0;                              /* (VEL AT GEN: a note the chord before had, the first part) */
            while (k < was_n && was[k] != (uint8_t)x) k++;
            midi_out_role(tr, (uint32_t)x, was_n && k == was_n);
        }
#endif
        if (!tessera.ch_strum[tr]) trk_note_on(t, (uint32_t)x, vel);   /* (STRUM: seq_strum_strike, below) */
        seq_sub_note(t, (uint32_t)x, vel);
        t->seq_notes[t->seq_n++] = (uint8_t)x;
    }
    r += tess_trn(t, tr) + tw->shift;
    mask = mask ? mask : 1u;                             /* (a kit: the root alone) */
    tessera.chord_pc[tr] = (uint16_t)(((uint32_t)mask << ((r % 12 + 12) % 12) | (uint32_t)mask >> (12 - (r % 12 + 12) % 12)) & 0xFFFu);
    tessera.chord_root[tr] = (uint8_t)((r % 12 + 12) % 12);
    tessera.hit[tr] = 1;
    tessera.last_note[tr] = t->seq_notes[0];             /* (FOLLOW of it: the chord's lowest note) */
    tessera_hold_hit(tr);
    /* (BREATH: held a step past the next chord, which ties it over or lets it go) */
    t->seq_off = br ? period * g->hold + period : g->hold ? period * g->hold - period / 16u : tess_gate_len(t, period, 0);
    if (tessera.ch_strum[tr]) seq_strum_strike(t, tr, vel);   /* (STRUM: its notes a few ms apart, seq_strum.c) */
    for (i = 0; i < t->seq_n; i++)
        tess_cap(t, t->seq_notes[i], vel, t->seq_off);
}

static void tess_clock_step_body(track_t *t, uint32_t tr)
{
    tess_seed_fresh(tr);                                    /* before EVOLVE captures the phrase's start */
    if (tess_join_due >> tr & 1u) tess_join(t, tr);
    tessera_evolve_tick(t, tr);

    tessera.hit[tr] = 0;
    /* MUTE: the step plays on, unheard (voice.c, midi_out.c and mix.c leave a muted track out), so its notes still lead
     * FOLLOW, ANSWER, LOGIC, QNT CHRD, LINK and the cords, as a muted STEP track's do; unmuted, it is in time already */

    if (tessera.active_gate[tr]) {
        trk_note_off(t, tessera.last_note[tr]);
        tessera.active_gate[tr] = 0;
        seq_release(t);
    } else if (tessera.br_in[tr] && !(tessera.mode[tr] == TESS_ENG_QUAD && tessera.quad[tr].dir == GEN_QD_HOLD)) {
        seq_release(t);                                    /* (another track's BRANCHed notes, still sounding; a held
                                                            * QUAD's LINKed ones keep their gate) */
    }
    tessera.br_in[tr] = 0;

    gen_out_t out = {0, 60, 100, 0, 0, 0};               /* a rest keeps note 60, vel 100 (LOCK records it) */
    gen_clock_t clk;
    clk.pos = tessera.evolve[tr].pos_now;
    clk.steps_per_bar = (uint8_t)tess_steps_per_bar(t);
    clk.root = (uint8_t)(t->p[P_ROOT] % 12);

#if TESS_MIDI_FX
    tess_rl_now[tr] = 0;
#endif
    switch (sd_keys_wait(tr, clk.steps_per_bar) ? TESS_ENG_OFF : tessera.mode[tr]) {   /* (a KEYS take heard: a rest) */
    case TESS_ENG_TURING:
        if (!sd_turing(t, tr, &out)) {                  /* (a SOURCE: its loop instead) */
            gen_turing_t g = tessera.turing[tr];        /* HOLD: as PROB 0, the register repeats (PROB itself kept) */
#if TESS_MIDI_FX
            uint32_t len = g.len ? g.len : 16u, back = (uint32_t)(g.reg >> (len - 1u)) & 1u;   /* (the bit coming round) */
#endif
            if (tessera.hold) g.prob = 0;
            gen_turing_tick(&g, &clk, &tessera.rnd[tr], &out);
            tessera.turing[tr].reg = g.reg;
#if TESS_MIDI_FX
            if ((g.reg & 1u) != back) tess_rl_age[tr] = (uint8_t)(len < 8u ? len : 8u);   /* (flipped) */
            tess_rl_now[tr] = tess_rl_age[tr] ? TESS_RL_ALL : 0u;
            if (tess_rl_age[tr]) tess_rl_age[tr]--;
        } else {
            tess_rl_age[tr] = 0;
#endif
        }
        break;
    case TESS_ENG_EUCLID:
        gen_euclid_tick(&tessera.euclid[tr], &clk, &tessera.rnd[tr], &out);
        sd_euclid(t, tr, &out);                         /* (a SOURCE: its notes) */
#if TESS_MIDI_FX
        {   uint32_t beat = clk.steps_per_bar >= 4u ? clk.steps_per_bar / 4u : 1u;   /* (off the beat: the second) */
            if (out.gate && clk.pos % beat) tess_rl_now[tr] = TESS_RL_ALL;
        }
#endif
        break;
    case TESS_ENG_MARKOV:
        if (!sd_markov(t, tr, &out))                    /* (a SOURCE: its chain instead) */
            gen_markov_tick(&tessera.markov[tr], &clk, &tessera.rnd[tr], &out);
#if TESS_MIDI_FX
        if (out.gate) {                                 /* (a leap from the last note it played) */
            uint32_t p = tess_rl_prev[tr];
            if (p && (out.note > p ? out.note - p : p - out.note) >= TESS_RL_LEAP) tess_rl_now[tr] = TESS_RL_ALL;
            tess_rl_prev[tr] = out.note;
        }
#endif
        break;
    case TESS_ENG_MORPH:
        if (!sd_morph(t, tr, &out))                     /* (a SOURCE: A it, B a variation) */
            gen_morph_tick(&tessera.morph[tr], &clk, &tessera.rnd[tr], &out);
        break;
    case TESS_ENG_GRIDS: {
        uint8_t pt[3];
        memcpy(pt, tessera.grids[tr].perturb, 3);
        gen_grids_tick(&tessera.grids[tr], &clk, &tessera.rnd[tr], &out);
        if (tessera.hold) memcpy(tessera.grids[tr].perturb, pt, 3);   /* HOLD: CHAOS's bar kept, not drawn anew */
        tessera.cv[tr] = out.cv;
        if (!tess_logic(tr, out.gate) || !tess_cond(tr)) out.parts = 0;   /* (OR, XOR: no part to add) */
        tess_grids_play(t, tr, &out);
        return;
    }
    case TESS_ENG_BOUNCE: {
#if TESS_MIDI_FX
        gen_bounce_t *g = &tessera.bounce[tr];
        uint32_t d0 = g->dir & 3u;                      /* (ball 1's way: a wall turns it, a hit) */
#endif
        gen_bounce_tick(&tessera.bounce[tr], &clk, &tessera.rnd[tr], &out);
#if TESS_MIDI_FX
        if (g->balls == GEN_BOUNCE_FALL) tess_rl_now[tr] = (uint8_t)gen_fall_bass;   /* (FALL: the bass leaves) */
        else if (out.gate && (g->dir & 3u) == d0) tess_rl_now[tr] = TESS_RL_ALL;    /* (ball 1 not among them) */
#endif
        break;
    }
    case TESS_ENG_AWAKE:
#if TESS_MIDI_FX
    {   const gen_awake_t *g = &tessera.awake[tr];     /* (B's step, as gen_awake_tick reads it: a lift) */
        uint32_t lb = g->len_b >= 1u && g->len_b <= 16u ? g->len_b : 16u;
        if (gen_awake_b(g, g->pos_b % lb)) tess_rl_now[tr] = TESS_RL_ALL;
    }
#endif
        gen_awake_tick(&tessera.awake[tr], &clk, &tessera.rnd[tr], &out);
        break;
    case TESS_ENG_POLY:
#if TESS_MIDI_FX
    {   const gen_poly_t *g = &tessera.poly[tr];       /* (the first rhythm on: on this step, as gen_poly_tick counts) */
        uint32_t i = 0;
        while (i < 3u && !(g->div[i] && g->div[i] <= 16u)) i++;
        if (!(g->div[i] && g->div[i] <= 16u && g->tick % g->div[i] == 0u)) tess_rl_now[tr] = TESS_RL_ALL;
    }
#endif
        gen_poly_tick(&tessera.poly[tr], &clk, &tessera.rnd[tr], &out);
        break;
    case TESS_ENG_QUAD:
        tess_quad_cols(tr);
        gen_quad_tick(&tessera.quad[tr], &clk, &tessera.rnd[tr], &out);
#if TESS_MIDI_FX
        if (out.gate && tessera.quad[tr].pos < 4u) {    /* (a cell its place did not play last time: the second) */
            uint8_t *w = &tess_rl_qd[tr][tessera.quad[tr].pos], c = tessera.quad[tr].cell[tessera.quad[tr].pos];
            if (*w && *w != c) tess_rl_now[tr] = TESS_RL_ALL;
            *w = c;
        }
#endif
        break;
    case TESS_ENG_CONSTEL:
        tessera.constel[tr].keep = tessera.hold ? 100u : tessera.evolve[tr].lock;   /* (HOLD: its loop, as LOCK 100) */
        gen_constel_tick(&tessera.constel[tr], &clk, &tessera.rnd[tr], &out);
#if TESS_MIDI_FX
        if (tessera.constel[tr].filled) tess_rl_now[tr] = TESS_RL_ALL;   /* (FILL ARP's, and a planet's figure: the second) */
#if GEN_CS_PLANET
        if (tessera.constel[tr].fly & 8u) tess_rl_now[tr] = TESS_RL_ALL;
#endif
#endif
        break;
    case TESS_ENG_SERIES: {
#if TESS_MIDI_FX
        const gen_series_t *g = &tessera.series[tr];   /* (the step as gen_series_tick reads it: an even one) */
        tess_rl_now[tr] = (g->start + (g->loop ? g->n % g->loop : g->n)) & 1u ? 0u : TESS_RL_ALL;
#endif
        gen_series_tick(&tessera.series[tr], &out);
        break;
    }
#if TESS_CELLS
    case TESS_ENG_CELLS: {
        const gen_cells_t *g = &tessera.cells[tr];
        gen_cells_tick(&tessera.cells[tr], &out, &tessera.rnd[tr]);
#if TESS_MIDI_FX
        if (g->lit && g->gen && !(g->hist[0] >> ((g->pos + GEN_CL_W - 1u) % GEN_CL_W) & 1u))
            tess_rl_now[tr] = TESS_RL_ALL;               /* (VEL AT GEN: a newborn cell, dead the generation before;
                                                         * none on a row just sown) */
#else
        (void)g;
#endif
        break;
    }
#endif
#if TESS_GROW
    case TESS_ENG_GROW:
        gen_grow_tick(&tessera.grow[tr], &out);
#if TESS_MIDI_FX
        tess_rl_now[tr] = tessera.grow[tr].lit > 1u;   /* (VEL AT GEN: the branches' notes; one note, bit 0) */
#endif
        break;
#endif
    case TESS_ENG_ANSWER:
        answer_tick(t, tr, &clk, &out);
        break;
    case TESS_ENG_CHORD:
        gen_chord_tick(&tessera.chord[tr], &clk, &out);
#if TESS_CH_NOTES
        if (tessera.chord[tr].n == 1u) tessera.ch_nx[tr] = 0;   /* (PLAY, a section's start: from step 1) */
        if (out.gate) {                                  /* (MOVE BY STEPS: this strike's step, silenced or not) */
            uint32_t len = tessera.ch_slen[tr] ? tessera.ch_slen[tr] : TESS_CH_SDEF;
            tessera.ch_at[tr] = (uint8_t)(tessera.ch_nx[tr] % len);
            tessera.ch_nx[tr] = (uint8_t)((tessera.ch_at[tr] + 1u) % len);
        }
#endif
        tessera.cv[tr] = out.cv;
#if TESS_BREATH
        tess_chord_play(t, tr, tess_logic(tr, out.gate) && tess_cond(tr) && tess_rel_keep(tr) ? out.vel : 0u);
#else
        tess_chord_play(t, tr, tess_logic(tr, out.gate) && tess_cond(tr) ? out.vel : 0u);
#endif
        return;
    }
    uint8_t note = (uint8_t)tess_fit_range(tr, out.note), vel = out.vel;   /* (RANGE: before the key and the snap) */
    int should_trigger = out.gate;
    tessera.cv[tr] = out.cv;

    if (tessera.mode[tr] == TESS_ENG_MARKOV || tessera.mode[tr] == TESS_ENG_MORPH)
        tessera_phrase_apply(tr, &note, &vel, &should_trigger);
    if (tessera.evolve[tr].follow && (tessera.follow_how[tr] | tessera.follow_rhy[tr]))
        should_trigger = tess_follow_gate(t, tr, should_trigger, &vel);   /* (FOLLOW's RHYTHM, BASS's beats) */

    should_trigger = tess_logic(tr, should_trigger);       /* TWEAK 2: LOGIC, then COND, beside DROP */
    if (should_trigger && !tess_cond(tr)) should_trigger = 0;
    {   /* TWEAK: DROP thins any engine's hits; HUMAN varies the velocity (the gate below) */
        const tessera_evolve_t *tw = &tessera.evolve[tr];
        if (should_trigger && tw->drop && gen_rnd(&tessera.rnd[tr], 100u) < energy_drop(tr, tw->drop)) should_trigger = 0;
        if (should_trigger && tw->human) {
            int32_t j = (int32_t)(tw->human / 5u);                    /* up to +-20 */
            int32_t v = (int32_t)vel + (int32_t)gen_rnd(&tessera.rnd[tr], (uint32_t)(2 * j + 1)) - j;
            vel = (uint8_t)(v < 1 ? 1 : v > 127 ? 127 : v);
        }
        if (should_trigger && !energy_hit(tr, &vel)) should_trigger = 0;   /* ENERGY: a rest, the sparse tide */
#if TESS_BREATH
        if (should_trigger && !tess_rel_keep(tr)) should_trigger = 0;      /* (Make room, Fill gaps) */
#endif
    }
    if (tessera.mode[tr] == TESS_ENG_MARKOV)
        tessera.markov[tr].last_hit = (uint8_t)(should_trigger != 0);   /* after LOCK's replay: what really sounds */

    if (should_trigger) {
        const tessera_evolve_t *tw2 = &tessera.evolve[tr];
        int32_t base_note = (int32_t)note + tess_key(t, tr);
        int following = 0;
        if (tw2->follow && !tess_follow_kicks(tr)) {   /* harmony: the other track's pitch in this scale, SHIFT scale degrees away */
            int32_t src_note = tess_follow_note(tr);
            if (src_note >= 0) {
                base_note = tess_follow_how(t, tr, tessera_snap_plain(t, src_note - fc_key(tr)), tw2->shift);   /* (KEY: in A's) */
                following = 1 + (tessera.follow_how[tr] == TESS_FH_HARM);
            }
        }
        if (following < 2) base_note += tess_flourish(t, tr);   /* before the snap: the flourish stays in the scale */
        base_note = base_note < 0 ? 0 : base_note > 127 ? 127 : base_note;
        /* HOW HARM: a chord tone already; following under QNT HARM: the followed note is not counted a second time */
        int32_t final_note = following == 2 ? base_note : following ? tessera_snap_plain(t, base_note)
                                                                    : tess_snap_gen(t, tr, base_note);

        /* Apply track transpose and clamp to MIDI range */
        final_note += tess_trn(t, tr);
        if (!following) final_note += (int32_t)tw2->shift;
        if (final_note < 0) final_note = 0;
        if (final_note > 127) final_note = 127;
        if (tessera.pl_length) final_note = tess_resolve(t, tr, final_note);   /* (PIECE: the end resolves home) */
#if TESS_BREATH
        final_note = tess_keep_out(t, tr, final_note);     /* (Keep out: off the other track's notes) */
#endif
        final_note = tess_fit_lane(t, tr, final_note);     /* (LANE: last, the drum whatever the pitch) */

        uint8_t more[2];                                   /* (the step's other notes, as played: Bounce's balls, */
        uint32_t more_n = 0;                               /*  CHORD TRUE's; none the same as the first) */
        TESS_RL_DO(uint32_t more_r = 0);                   /* (VEL AT GEN: more[]'s marks, a bit each) */
        for (uint32_t i = 0; i < out.more_n && i < 2u; i++) {
            int32_t m = tess_snap_gen(t, tr, (int32_t)tess_fit_range(tr, out.more[i]) + tess_key(t, tr) + tess_flourish(t, tr)) +
                        tess_trn(t, tr) + tw2->shift;
            m = m < 0 ? 0 : m > 127 ? 127 : m;
            m = tess_fit_lane(t, tr, m);
            if (m == final_note) continue;
            TESS_RL_DO(more_r |= (uint32_t)(tess_rl_now[tr] >> (1u + i) & 1u) << more_n);
            more[more_n++] = (uint8_t)m;
        }
        uint32_t to = tess_branch(tr);
        if (to != tr) {                                    /* BRANCH: the hit plays on track to's voice instead */
            track_t *v = &trk[to];
            uint32_t off = tess_gate_len(t, seq_div_samples((uint32_t)t->p[P_SDIV]), out.len);
            tessera.last_note[tr] = (uint8_t)final_note;   /* (FOLLOW of this track: still its melody) */
            if (v->p[P_MUTE] || t->p[P_MUTE]) return;   /* (its hits sound on v: muting either silences them) */
            tess_branch_on(v, (uint32_t)final_note, vel, off);
            for (uint32_t i = 0; i < more_n; i++) tess_branch_on(v, more[i], vel, off);
            return;
        }
#if TESS_MIDI_FX
        midi_out_role(tr, (uint32_t)final_note, tess_rl_now[tr] & 1u);   /* (ROUTE's VEL AT GEN) */
        for (uint32_t i = 0; i < more_n; i++) midi_out_role(tr, more[i], more_r >> i & 1u);
#endif
        tessera.hit[tr] = 1;
        if (tessera.nl_mode[tr] != NL_STEP) {             /* NOTE LENGTH: held by note_len.c, not the step's GATE */
            uint32_t step = seq_div_samples((uint32_t)t->p[P_SDIV]);   /* (Capture: a step each, as it goes) */
            nl_on(t, tr, (uint32_t)final_note, vel, 0);
            tess_cap(t, (uint32_t)final_note, vel, step);
            tessera.last_note[tr] = (uint8_t)final_note;
            tessera_hold_hit(tr);
            for (uint32_t i = 0; i < more_n; i++) { nl_on(t, tr, more[i], vel, 1); tess_cap(t, more[i], vel, step); }
            return;
        }
        if (tessera.mode[tr] == TESS_ENG_ANSWER && out.hold) {   /* ANSWER heard it held: hold it back the same
                                                                   * steps (NL_MODE STEP only: FIXED/HIT already
                                                                   * override, docs/design/answer-note-length.md) */
            uint32_t step = seq_div_samples((uint32_t)t->p[P_SDIV]), off = step * out.hold;
            nl_on_for(t, tr, (uint32_t)final_note, vel, off);
            tess_cap(t, (uint32_t)final_note, vel, off);
            tessera.last_note[tr] = (uint8_t)final_note;
            tessera_hold_hit(tr);
            for (uint32_t i = 0; i < more_n; i++) {   /* (CHORD TRUE: the chord's other notes, as long) */
                nl_on_for(t, tr, more[i], vel, off);
                tess_cap(t, more[i], vel, off);
            }
            return;
        }
        trk_note_on(t, (uint32_t)final_note, vel);
        seq_sub_note(t, (uint32_t)final_note, vel);   /* (SUB: RATCH repeats it, seq_sub.c) */
        tessera.last_note[tr] = (uint8_t)final_note;
        tessera.active_gate[tr] = 1;
        t->seq_notes[0] = (uint8_t)final_note;
        tessera_hold_hit(tr);
        t->seq_n = 1;
        for (uint32_t i = 0; i < more_n; i++) {            /* (Bounce: balls hitting on the same step) */
            trk_note_on(t, more[i], vel);
            seq_sub_note(t, more[i], vel);
            t->seq_notes[t->seq_n++] = more[i];
        }

        uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]);
        t->seq_off = tess_gate_len(t, period, out.len);
        if (tw2->human)                                    /* shorten by up to HUMAN/2 percent */
            t->seq_off = t->seq_off * (100u - gen_rnd(&tessera.rnd[tr], tw2->human / 2u + 1u)) / 100u;
        for (uint32_t i = 0; i < t->seq_n; i++)
            tess_cap(t, t->seq_notes[i], vel, t->seq_off);
    }
}

/* SUB (seq.c seq_sub.c): the hits the step just played plays, RATCH's 1..4; CHANCE below 100 tosses for them on the
 * track's stream (so they replay with its SEED). RATCH x1, or a STEP track: 1, no draw */
uint32_t tessera_ratchet(uint32_t tr)
{
    uint32_t r, ch;
    if (tr >= TESSERA_TRACKS || tessera.mode[tr] == TESS_ENG_OFF) return 1u;
    r = (uint32_t)cord_tess_get(tr, TX_SUB_RATCH);      /* (after the step: as its mods make them, cord.c) */
    if (!r) return 1u;
    ch = (uint32_t)cord_tess_get(tr, TX_SUB_CHANCE);
    if (ch < 100u && gen_rnd(&tessera.rnd[tr], 100u) >= ch) return 1u;
    return r + 1u;
}

/* Constellation's SPEED: the track's straight DIVs (params.c N_DIV) from the slowest to the fastest; a triplet DIV (set
 * on PATTERN) counts as the straight one below it, so a turn leaves it for a straight one */
static const uint8_t TESS_CS_DIV[TESS_CS_SPEEDS] = {9, 8, 7, 6, 0, 1, 2, 3};
uint32_t tessera_cs_speed(uint32_t tr)
{
    uint32_t d = (uint32_t)trk[tr % TESSERA_TRACKS].p[P_SDIV], i;
    if (d == 4u) d = 0u;                                /* (8T: as 1/4; 16T: as 1/8) */
    else if (d == 5u) d = 1u;
    for (i = 0; i < sizeof TESS_CS_DIV; i++)
        if (TESS_CS_DIV[i] == d) return i;
    return 4u;                                          /* (1/4) */
}

/* QUAD's LINK as its knob steps through it: OFF, one of the other tracks (in order), two, all three; a mask of tracks */
static const uint8_t TESS_LINK_SLOTS[8] = {0, 1, 2, 4, 3, 5, 6, 7};   /* (bits: the other tracks, tess_other's order) */
static uint32_t tess_link_mask(uint32_t tr, uint32_t i)
{
    uint32_t m = 0;
    for (uint32_t b = 0; b < 3u; b++)
        if ((TESS_LINK_SLOTS[i & 7u] >> b) & 1u) m |= 1u << (tess_other(tr, b) - 1u);
    return m;
}
static uint32_t tess_link_idx(uint32_t tr, uint32_t mask)
{
    for (uint32_t i = 0; i < 8u; i++)
        if (tess_link_mask(tr, i) == (mask & ~(1u << tr) & 15u)) return i;
    return 0;
}

/* track tr's SEQ MODE: m a generator, or TESS_ENG_OFF its STEP pattern (GEN's KNOB 1; a print: ui_input.c capture_take,
 * its undo: ui.c undo_step); with the IRQs off */
void tessera_mode_set(uint32_t tr, uint32_t m)
{
    if (tr >= TESSERA_TRACKS || m >= TESS_ENG_COUNT) return;
    if ((uint8_t)m != tessera.mode[tr]) {
        nl_stop(&trk[tr]);
        seq_release(&trk[tr]);
        tessera.active_gate[tr] = 0;
    }
    tessera.mode[tr] = (uint8_t)m;
    tessera.awake[tr].edit = 0;                             /* (no step picked under another generator) */
    if (m != TESS_ENG_OFF) tess_seed_fresh(tr);             /* (its picture shows the material at once) */
    if (m == TESS_ENG_GRIDS) tess_atlas_fresh(tr);
    if (tess_has_form(tr)) tess_form_restart(tr);     /* the sections were another engine's */
    tess_rearm(tr);
    answer_restart(tr);
    tess_join_due |= (uint8_t)(1u << tr);                   /* (playing: in time with the others) */
}

static void tess_param_set_body(uint32_t tr, uint32_t x, int32_t v);
static void tess_knob_body(uint32_t k, int32_t s)
{
    tessera_ensure_init();
    uint32_t tr = song.sel;
    if (tr >= TESSERA_TRACKS || !s) return;

    uint32_t mode = tessera.mode[tr];

    if (k <= 1u && mode == TESS_ENG_AWAKE && tessera.awake[tr].edit) {   /* a step picked: KNOB 1 its A, KNOB 2 its B */
        tessera_awake_t *a = &tessera.awake[tr];
        uint32_t i = a->edit & 15u, b = k;
        int32_t v = (int32_t)(b ? gen_awake_b(a, i) : gen_awake_a(a, i)) + (s > 0 ? 1 : -1);
        v = v < 0 ? 0 : v > (b ? 7 : 8) ? (b ? 7 : 8) : v;
        gen_awake_put(b ? a->b : a->a, i, (uint32_t)v);
        tess_rearm(tr);
        return;
    }
    if (k == 0u) {
        int32_t m = (int32_t)mode + s;
        if (m < 0) m = 0;
        if (m >= TESS_ENG_COUNT) m = TESS_ENG_COUNT - 1;
        tessera_mode_set(tr, (uint32_t)m);
        return;
    }

    if (mode == TESS_ENG_TURING) {
        tessera_turing_t *tur = &tessera.turing[tr];
        if (k == 1u) {
            int32_t len = (int32_t)tur->len + s;
            if (len < 2) len = 2;
            if (len > 16) len = 16;
            tur->len = (uint8_t)len;
            if (tur->step_idx >= tur->len) tur->step_idx = 0;
        } else if (k == 2u) {
            int32_t p = (int32_t)tur->prob + (s * 2);
            if (p < 0) p = 0;
            if (p > 100) p = 100;
            tur->prob = (uint8_t)p;
        } else if (k == 3u) {
            int32_t oct = (int32_t)tur->oct_span + s;
            if (oct < 1) oct = 1;
            if (oct > 3) oct = 3;
            tur->oct_span = (uint8_t)oct;
        }
    } else if (mode == TESS_ENG_EUCLID) {
        tessera_euclid_t *euc = &tessera.euclid[tr];
        if (k == 1u) {
            int32_t st = (int32_t)euc->steps + s;
            if (st < 1) st = 1;
            if (st > 32) st = 32;
            euc->steps = (uint8_t)st;
            if (euc->pulses > euc->steps) euc->pulses = euc->steps;
            if (euc->rot >= euc->steps) euc->rot = euc->steps > 1 ? (euc->steps - 1) : 0;
        } else if (k == 2u) {
            int32_t p = (int32_t)euc->pulses + s;
            if (p < 0) p = 0;
            if (p > (int32_t)euc->steps) p = (int32_t)euc->steps;
            euc->pulses = (uint8_t)p;
        } else if (k == 3u) {
            int32_t max_r = euc->steps > 1 ? (int32_t)euc->steps - 1 : 0;
            int32_t r = (int32_t)euc->rot + s;
            if (r < 0) r = 0;
            if (r > max_r) r = max_r;
            euc->rot = (uint8_t)r;
        }
    } else if (mode == TESS_ENG_MARKOV) {
        tessera_markov_t *mk = &tessera.markov[tr];
        if (k == 1u) {
            int32_t tens = (int32_t)mk->tension + (s * 4);
            if (tens < 0) tens = 0;
            if (tens > 100) tens = 100;
            mk->tension = (uint8_t)tens;
            tessera_markov_recalc(tr);
        } else if (k == 2u) {
            int32_t dens = (int32_t)mk->density;
            if (dens < 5 || dens > 100) dens = 100;
            dens += (s * 5);
            if (dens < 5) dens = 5;
            if (dens > 100) dens = 100;
            mk->density = (uint8_t)dens;
        } else if (k == 3u) {
            int32_t oct = (int32_t)mk->oct_span + s;
            if (oct < 1) oct = 1;
            if (oct > 3) oct = 3;
            mk->oct_span = (uint8_t)oct;
        }
    } else if (mode == TESS_ENG_MORPH) {
        tessera_morph_t *m = &tessera.morph[tr];
        if (k == 1u) {
            int32_t pos = (int32_t)m->morph_pos + (s * 4);
            if (pos < 0) pos = 0;
            if (pos > 127) pos = 127;
            m->morph_pos = (uint8_t)pos;
        } else if (k == 2u) {
            int32_t pa = ((int32_t)(m->step_idx >> 4) & 7) + s;
            if (pa < 0) pa = 0;
            if (pa > 7) pa = 7;
            m->step_idx = (m->step_idx & 0x0Fu) | ((uint8_t)pa << 4);
            m->snap_a = GEN_MORPH_PRESETS[pa];
        } else if (k == 3u) {
            int32_t pb = ((int32_t)m->oct_span & 7) + s;
            if (pb < 0) pb = 0;
            if (pb > 7) pb = 7;
            m->oct_span = (uint8_t)pb;
            m->snap_b = GEN_MORPH_PRESETS[pb];
        }
    } else if (mode == TESS_ENG_BOUNCE) {
        tessera_bounce_t *b = &tessera.bounce[tr];
        if (k == 1u) {
            int32_t v = (int32_t)b->speed + s;
            b->speed = (uint8_t)(v < 1 ? 1 : v > 64 ? 64 : v);
        } else if (k == 2u) {
            int32_t v = (int32_t)b->angle + s;
            b->angle = (uint8_t)(v < 0 ? 0 : v > 90 ? 90 : v);
        } else if (k == 3u) {
            int32_t v = (int32_t)b->balls + (s > 0 ? 1 : -1);   /* (past 4: FALL) */
            b->balls = (uint8_t)(v < 1 ? 1 : v > (int32_t)GEN_BOUNCE_FALL ? (int32_t)GEN_BOUNCE_FALL : v);
        }
    } else if (mode == TESS_ENG_AWAKE) {
        tessera_awake_t *a = &tessera.awake[tr];
        if (k == 1u || k == 2u) {
            uint8_t *l = k == 1u ? &a->len_a : &a->len_b;
            int32_t v = (int32_t)*l + s;
            *l = (uint8_t)(v < 1 ? 1 : v > 16 ? 16 : v);
        } else if (k == 3u) {
            int32_t v = (int32_t)a->prob + s * 2;
            a->prob = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
        }
    } else if (mode == TESS_ENG_POLY) {
        tessera_poly_t *p = &tessera.poly[tr];
        if (k == 1u) {                                      /* RHY: which rhythm DIV edits (the page's) */
            int32_t v = (int32_t)p->sel + (s > 0 ? 1 : -1);
            p->sel = (uint8_t)(v < 0 ? 0 : v > 3 ? 3 : v);
            return;
        } else if (k == 2u) {
            int32_t v = (int32_t)p->div[p->sel & 3u] + s;
            p->div[p->sel & 3u] = (uint8_t)(v < 0 ? 0 : v > 16 ? 16 : v);
        } else if (k == 3u) {                               /* SPAN: the seed's pitches over 1 to 3 octaves */
            int32_t v = (int32_t)p->span + (s > 0 ? 1 : -1);
            v = v < 1 ? 1 : v > 3 ? 3 : v;
            if ((uint8_t)v != p->span) {
                p->span = (uint8_t)v;
                gen_poly_fill(p, tessera.seed[tr]);
            }
        }
    } else if (mode == TESS_ENG_QUAD) {
        tessera_quad_t *q = &tessera.quad[tr];
        if (k == 1u) {                                      /* DIR: FWD BACK PEND RAND HOLD */
            int32_t v = (int32_t)q->dir + (s > 0 ? 1 : -1);
            q->dir = (uint8_t)(v < 0 ? 0 : v >= GEN_QD_COUNT ? GEN_QD_COUNT - 1 : v);
        } else if (k == 2u) {
            int32_t v = (int32_t)q->prob + s * 2;
            q->prob = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
        } else if (k == 3u) {                               /* LINK: OFF, each other track, two of them, all three */
            int32_t v = (int32_t)tess_link_idx(tr, q->link) + (s > 0 ? 1 : -1);
            v = v < 0 ? 0 : v > 7 ? 7 : v;
            q->link = (uint8_t)tess_link_mask(tr, (uint32_t)v);
        }
    } else if (mode == TESS_ENG_SERIES) {
        tessera_series_t *g = &tessera.series[tr];
        int32_t d = s > 0 ? 1 : -1, v;
        if (k == 1u) {
            v = (int32_t)g->start + s;
            g->start = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
        } else if (k == 2u) {
            v = (int32_t)g->intv + d;
            g->intv = (uint8_t)(v < 1 ? 1 : v > 7 ? 7 : v);
        } else if (k == 3u) {
            v = (int32_t)g->loop + d;
            g->loop = (uint8_t)(v < 0 ? 0 : v > (int32_t)GEN_SR_LOOP ? (int32_t)GEN_SR_LOOP : v);
        }
#if TESS_CELLS
    } else if (mode == TESS_ENG_CELLS) {                     /* RULE, DENS, SPAN; RULE or DENS: sown anew from the seed */
        tessera_cells_t *g = &tessera.cells[tr];
        int32_t d = s > 0 ? 1 : -1, v;
        if (k == 1u) {
            v = (int32_t)g->rule + d;
            g->rule = (uint8_t)(v < 0 ? 0 : v > (int32_t)GEN_CL_RULES - 1 ? (int32_t)GEN_CL_RULES - 1 : v);
        } else if (k == 2u) {
            v = (int32_t)g->dens + s;
            g->dens = (uint8_t)(v < 1 ? 1 : v > 100 ? 100 : v);
        } else if (k == 3u) {
            v = (int32_t)g->span + d;
            g->span = (uint8_t)(v < 1 ? 1 : v > 3 ? 3 : v);
        }
        if (k == 1u || k == 2u) {
            gen_cells_fill(g, tessera.seed[tr]);
            gen_cells_start(g);
        }
#endif
#if TESS_GROW
    } else if (mode == TESS_ENG_GROW) {                     /* PLANT, GEN, ANGLE, a click each; PLANT or GEN: from the start */
        tessera_grow_t *g = &tessera.grow[tr];
        int32_t d = s > 0 ? 1 : -1, v;
        if (k == 1u) {
            v = (int32_t)g->plant + d;
            g->plant = (uint8_t)(v < 0 ? 0 : v > (int32_t)GEN_GW_PLANTS - 1 ? (int32_t)GEN_GW_PLANTS - 1 : v);
        } else if (k == 2u) {
            v = (int32_t)g->gens + d;
            g->gens = (uint8_t)(v < 1 ? 1 : v > (int32_t)GEN_GW_GMAX ? (int32_t)GEN_GW_GMAX : v);
        } else if (k == 3u) {
            v = (int32_t)g->ang + d;
            g->ang = (uint8_t)(v < 1 ? 1 : v > (int32_t)GEN_GW_AMAX ? (int32_t)GEN_GW_AMAX : v);
        }
        if (k == 1u || k == 2u) gen_grow_start(g);
#endif
    } else if (mode == TESS_ENG_CHORD) {                     /* PROG, BARS, HIT: a setting a click */
        const tessera_chord_t *c = &tessera.chord[tr];
        int32_t d = s > 0 ? 1 : -1;
        if (k == 1u) tess_param_set_body(tr, TX_CH_PROG, (int32_t)c->prog + d);
        else if (k == 2u) tess_param_set_body(tr, TX_CH_BARS, (int32_t)c->bars + d);
        else if (k == 3u) tess_param_set_body(tr, TX_CH_HIT, (int32_t)c->hit + d);
    } else if (mode == TESS_ENG_ANSWER) {                    /* VARY, ECHO, FADE */
        const tessera_answer_t *a = &tessera.answer[tr];
        if (k == 1u) tess_param_set_body(tr, TX_AN_VARY, (int32_t)a->vary + s * 2);
        else if (k == 2u) tess_param_set_body(tr, TX_AN_ECHO, (int32_t)a->echo + s * 2);
        else if (k == 3u) {                                 /* FADE: a count a click, 1 .. 16 (each count's first */
            int32_t c = a->fade >= 100u ? 16 + (int32_t)(a->len % TESS_AN_LENS) : (int32_t)a->fade * 15 / 99;   /* value,
                                                         * answer.c), then LOOPS (100) SHORT MID LONG: LEN */
            c += s > 0 ? 1 : -1;
            c = c < 0 ? 0 : c > 15 + (int32_t)TESS_AN_LENS ? 15 + (int32_t)TESS_AN_LENS : c;
            tess_param_set_body(tr, TX_AN_FADE, c >= 16 ? 100 : (c * 99 + 14) / 15);
            if (c >= 16) tess_param_set_body(tr, TX_AN_LEN, c - 16);
        }
    } else if (mode == TESS_ENG_CONSTEL) {
        tessera_constel_t *c = &tessera.constel[tr];
        if (k == 1u) {                                      /* Y: a row a click */
            int32_t v = (int32_t)c->y + (s > 0 ? 1 : -1);
            c->y = (uint8_t)(v < 0 ? 0 : v >= (int32_t)GEN_CS_ROWS ? (int32_t)GEN_CS_ROWS - 1 : v);
        } else if (k == 2u) {
            int32_t v = (int32_t)c->dens + s * 2;
            c->dens = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
        } else if (k == 3u) {                               /* SPEED: the track's DIV, slow to fast (a column a step) */
            uint32_t d = (uint32_t)trk[tr].p[P_SDIV];
            int32_t v = (int32_t)tessera_cs_speed(tr) + (s > 0 ? 1 : -1);
            if (s < 0 && (d == 4u || d == 5u)) v++;         /* (a triplet down: the straight one below it) */
            v = v < 0 ? 0 : v >= (int32_t)sizeof TESS_CS_DIV ? (int32_t)sizeof TESS_CS_DIV - 1 : v;
            trk[tr].p[P_SDIV] = TESS_CS_DIV[v];
        }
    } else if (mode == TESS_ENG_GRIDS) {
        tessera_grids_t *g = &tessera.grids[tr];
        if (k == 1u || k == 2u) {                           /* X, Y: 4 a click, a turn across the map */
            uint8_t *v = k == 1u ? &g->x : &g->y;
            int32_t n = (int32_t)*v + s * 4;
            *v = (uint8_t)(n < 0 ? 0 : n > 255 ? 255 : n);
        } else if (k == 3u) {
            int32_t d = (int32_t)g->dens + s * 2;
            g->dens = (uint8_t)(d < 0 ? 0 : d > 100 ? 100 : d);
        }
    }
    tess_rearm(tr);
}
static void tess_param_set_body(uint32_t tr, uint32_t x, int32_t v);
/* QUAD with OCT- held on GEN (behind RANDOM, ui_input.c gen_dn_knob): KNOB 2 the column (1..4), 3 its MOVE (STOP DOWN
 * UP RAND), 4 its EVERY (RANGE: the GEN sheet) */
void tessera_quad_cols_knob(uint32_t k, int32_t s)
{
    uint32_t tr = song.sel, c;
    int32_t d = s > 0 ? 1 : -1, v;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || !s) return;
    TESS_IRQ_OFF();
    c = tessera.qcol_sel & 3u;
    if (k == 0u) {
        v = (int32_t)c + d;
        tessera.qcol_sel = (uint8_t)(v < 0 ? 0 : v > 3 ? 3 : v);
    } else if (k == 1u) {
        tess_param_set_body(tr, TX_QD_MOVE1 + c, (int32_t)(tessera.qcol[c] & 3u) + d);
    } else if (k == 2u) {
        tess_param_set_body(tr, TX_QD_EVERY1 + c, (int32_t)(tessera.qcol[c] >> 2) + d);
    }
    TESS_IRQ_ON();
}
/* CONSTELLATION with OCT- held on GEN (behind RANDOM, ui_input.c gen_dn_knob): KNOB 2 LOCK (EVOLVE's: how much of the
 * loop stays), 3 LEN (the loop's slots), 4 FILL (a step with no star: OFF, ARP); SIZE: the GEN sheet */
void tessera_constel_layer_knob(uint32_t k, int32_t s)
{
    uint32_t tr = song.sel;
    const tessera_constel_t *c;
    int32_t d = s > 0 ? 1 : -1;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || !s) return;
    c = &tessera.constel[tr];
    TESS_IRQ_OFF();
    if (k == 0u) tess_param_set_body(tr, TX_EV_LOCK, (int32_t)tessera.evolve[tr].lock + s * 2);
    else if (k == 1u) tess_param_set_body(tr, TX_CS_LEN, (int32_t)c->len + d);
    else if (k == 2u) tess_param_set_body(tr, TX_CS_FILL, (int32_t)c->fill + d);
    TESS_IRQ_ON();
}

/* GRIDS' fourth part: its sound's name; OCT- held on GEN, a key: the sound of its note picked when it is one of them
 * (the DRUM lanes' black keys: CP OH TM RS CB), 0 else (BD, SD, CH: the other parts') */
const char *tessera_grids_part4_name(uint32_t tr)
{
    static const char *const N[GEN_GRIDS_P4_N] = {"TOM", "CLAP", "HATOP", "RIM", "BELL"};
    return N[tessera.grids[tr % TESSERA_TRACKS].part4 % GEN_GRIDS_P4_N];
}
#if TESS_DLANES
/* SEQ > LANE on an ATLAS track (Theo 2026-12-04): the parts that play drum lane l (a bit each: 1 KICK, 2 SNARE (the
 * bank's: SD, RIM or CLAP), 4 HAT, 8 the fourth); 0 none, or not an ATLAS track */
uint32_t tessera_grids_lane_parts(uint32_t tr, uint32_t l)
{
    uint32_t p, m = 0;
    if (tr >= TESSERA_TRACKS || tessera.mode[tr] != TESS_ENG_GRIDS || l >= NLANE) return 0;
    for (p = 0; p < GEN_GRIDS_PARTS; p++)
        if (gen_grids_note(&tessera.grids[tr], p) == DRUM_LANE_NOTE[l]) m |= 1u << p;
    return m;
}
#endif
int tessera_grids_part4_note(uint32_t tr, uint32_t note)
{
    for (uint32_t i = 0; i < GEN_GRIDS_P4_N; i++)
        if (GEN_GRIDS_P4_NOTE[i] == note && tr < TESSERA_TRACKS) {
            tessera_param_set(tr, TX_GRD_PART4, (int32_t)i);
            return 1;
        }
    return 0;
}
/* GRIDS with OCT- held on GEN (behind RANDOM, ui_input.c gen_dn_knob): KNOB 2 KICK, 3 SNR, 4 HAT (each part's share of
 * DENS), 2 % a click, as DENS (TOMS: the GEN sheet) */
void tessera_grids_layer_knob(uint32_t k, int32_t s)
{
    uint32_t tr = song.sel;
    const tessera_grids_t *g;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || !s || k > 2u) return;
    g = &tessera.grids[tr];
    TESS_IRQ_OFF();
    tess_param_set_body(tr, TX_GRD_KICK + k, 100 - (int32_t)g->thin[k] + s * 2);
    TESS_IRQ_ON();
}

/* CHORD USER, a key at a time (OCT- held on GEN, PROG USER: ui_input.c): the key's note, rounded down to the track's
 * scale (CHR: ROOT's major, as tess_chord_build), is the next chord's root; first: a new progression. 0 = full (eight
 * already), else how many it has now */
uint32_t tessera_chord_user_key(uint32_t tr, uint32_t note, int first)
{
    const track_t *t;
    uint32_t m, rel, d = 0, ok;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS) return 0;
    t = &trk[tr];
    m = scale_mask(t) & 0xFFFu;
    if (m == 0xFFFu || !m) m = SCALE_MASK[1];
    rel = (note + 1200u - (uint32_t)(t->p[P_ROOT] % 12)) % 12u;
    while (rel && !((m >> rel) & 1u)) rel--;            /* (the root itself is always in the scale) */
    for (uint32_t k = 0; k < rel; k++) d += (m >> k) & 1u;
    TESS_IRQ_OFF();
    ok = (uint32_t)gen_chord_user_add(&tessera.chord[tr], d, first);
    TESS_IRQ_ON();
    return ok ? tessera.chord[tr].ulen : 0u;
}

#if TESS_CH_NOTES
/* USER a chord at a time (the CHORDS page: ui_input.c ch_cards_knob). USER from its first chord, as it sounds: ROT
 * (EVOLVE's turn) taken into the order, so a card's place is its slot */
static void tess_chord_norm(gen_chord_t *g)
{
    uint8_t d[GEN_CH_USER_N], q[GEN_CH_USER_N];
    uint32_t i, n = gen_chord_ulen(g);
    for (i = 0; i < n; i++) d[i] = g->user[(i + g->rot) % n], q[i] = g->uq[(i + g->rot) % n];
    memcpy(g->user, d, n), memcpy(g->uq, q, n);
    g->ulen = (uint8_t)n, g->rot = 0;
}
/* a chord put in at place `at` (0..its length): degree deg, quality q; 0: eight already */
static int tess_chord_insert(gen_chord_t *g, uint32_t at, uint32_t deg, uint32_t q)
{
    uint32_t i;
    tess_chord_norm(g);
    if (g->ulen >= GEN_CH_USER_N || at > g->ulen) return 0;
    for (i = g->ulen; i > at; i--) g->user[i] = g->user[i - 1u], g->uq[i] = g->uq[i - 1u];
    g->user[at] = (uint8_t)(deg % 7u), g->uq[at] = (uint8_t)q;
    g->ulen++;
    return 1;
}
/* op on track tr's chord `at` -> 1 done. ADD: after the last, a fourth above it, AUTO (as Cosmati's "+"); COPY: the
 * chord again, after itself; DEL: gone (one always stays); ROOT: d scale degrees, round the seven; TYPE: d along AUTO
 * and the CHRD types, stopping at the ends */
int tessera_chord_card(uint32_t tr, uint32_t at, uint32_t op, int32_t d)
{
    gen_chord_t *g;
    uint32_t i;
    int ok = 0;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS) return 0;
    g = &tessera.chord[tr];
    TESS_IRQ_OFF();
    tess_chord_norm(g);
    if (op == TESS_CC_ADD)
        ok = tess_chord_insert(g, g->ulen, g->user[g->ulen - 1u] + 3u, 0);
    else if (at < g->ulen) {
        if (op == TESS_CC_COPY) ok = tess_chord_insert(g, at + 1u, g->user[at], g->uq[at]);
        else if (op == TESS_CC_DEL && g->ulen > 1u) {
            for (i = at; i + 1u < g->ulen; i++) g->user[i] = g->user[i + 1u], g->uq[i] = g->uq[i + 1u];
            g->ulen--, ok = 1;
        } else if (op == TESS_CC_ROOT)
            g->user[at] = (uint8_t)(((int32_t)g->user[at] + d % 7 + 7) % 7), ok = 1;
        else if (op == TESS_CC_TYPE)
            g->uq[at] = (uint8_t)clamp((int32_t)g->uq[at] + d, 0, CH_QMAX), ok = 1;
    }
    TESS_IRQ_ON();
    return ok;
}
#if TESS_CH_SQ
/* MOVE BY STEPS: step k's chord type (inv 0: AUTO, then every CHRD but OFF) or its inversion (0..3) turned by d */
void tessera_chord_sq(uint32_t tr, uint32_t k, uint32_t inv, int32_t d)
{
    uint32_t q, i;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || k >= TESS_CH_SLEN) return;
    q = tessera.ch_sq[tr][k] & TESS_SQ_TYPE, i = (uint32_t)tessera.ch_sq[tr][k] >> TESS_SQ_INV;
    if (inv) i = (uint32_t)clamp((int32_t)i + d, 0, 3);
    else q = (uint32_t)clamp((int32_t)q + d, 0, CH_QMAX);
    tessera.ch_sq[tr][k] = (uint8_t)(q | i << TESS_SQ_INV);
}
#endif
/* MOVE BY STEPS: step k's transpose turned by d */
void tessera_chord_step(uint32_t tr, uint32_t k, int32_t d)
{
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || k >= TESS_CH_SLEN) return;
    tessera.ch_stp[tr][k] = (int8_t)clamp((int32_t)tessera.ch_stp[tr][k] + d, -12, 12);
}
#endif

/* CHORD with OCT- held on GEN (ui_input.c gen_dn_knob): KNOB 2 STRUM, 3 its DIR, 4 OCT (CHRD, VOIC and USER's LEN or
 * BREATH: the GEN sheet) */
/* STRUM's knob: fine where a strum is a flam, coarser where it is a slow roll (the value stays ms, as saved) */
uint32_t tess_strum_at(uint32_t i)
{
    return i <= 10u ? i : i <= 20u ? 5u * i - 40u : 10u * i - 140u;
}
uint32_t tess_strum_detent(uint32_t ms)
{
    uint32_t i = TESS_STRUM_DETENTS;
    while (i && tess_strum_at(i) > ms) i--;
    return i;
}
void tessera_strum_knob(int32_t s)
{
    uint32_t tr = song.sel, v, i;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || !s) return;
    v = tessera.ch_strum[tr];
    i = tess_strum_detent(v);                          /* (a value between detents, from a mod or an older knob: */
    if (s > 0) i = i < TESS_STRUM_DETENTS ? i + 1u : i;   /*  up to the next one, down to the one below it) */
    else if (tess_strum_at(i) == v && i) i--;
    TESS_IRQ_OFF();
    tess_param_set_body(tr, TX_CH_STRUM, (int32_t)tess_strum_at(i));
    TESS_IRQ_ON();
}
void tessera_chord_oct_knob(int32_t s)
{
    uint32_t tr = song.sel;
    tessera_ensure_init();
    if (tr >= TESSERA_TRACKS || !s) return;
    TESS_IRQ_OFF();
    tess_param_set_body(tr, TX_CH_OCT, (int32_t)tessera.chord[tr].oct + (s > 0 ? 1 : -1));
    TESS_IRQ_ON();
}

void tessera_knob(uint32_t k, int32_t s)
{
    TESS_IRQ_OFF();
    tess_knob_body(k, s);
    TESS_IRQ_ON();
}

void tessera_ensure_init(void)
{
    static uint8_t done;
    if (!done) { done = 1; tessera_init(); }
}

uint32_t tessera_sig(uint32_t tr)
{
    if (tr < TESSERA_TRACKS && tessera_step_on(tr))    /* (STEP EVOLVE: its EVOLVE page and the changes) */
        return tessera.sv_lock[tr] * 13u + tessera.sv_every[tr] * 61u + tessera.sv_amount[tr] * 29u +
               tess_sv.flash[tr] * 4093u + tess_sv.steps[tr] * 977u + tessera_step_varied(tr) * 131u +
               tessera.sv_how[tr] * 7u + tess_sv.ser[tr] * 104729u + tess_sv.ser_arg[tr] * 17u;
    if (tr >= TESSERA_TRACKS || tessera.mode[tr] == TESS_ENG_OFF) return 0;
    uint32_t h = sd_source(tr) ? tess_sd.pos[tr] * 7907u + tess_sd.load[tr] + 1u : 0u;   /* (STEP as seed: its loop) */
    for (uint32_t i = 0; h && i < SD_LOOP; i++) h = (h ^ tess_sd.loop[tr][i]) * 16777619u;
    h ^= tessera.mode[tr] * 1009u + tessera.last_note[tr] * 53u + tessera.active_gate[tr];
    h ^= tessera.evolve[tr].bar_cnt * 977u + tessera.evolve[tr].flash * 4093u + tessera.evolve[tr].every * 61u + tessera.evolve[tr].amount * 29u + tessera.evolve[tr].lock * 13u + tessera.evolve[tr].form * 7u + tessera.evolve[tr].form_pos * 131u + tessera.evolve[tr].sec * 17u;
    switch (tessera.mode[tr]) {
    case TESS_ENG_TURING: { const tessera_turing_t *a = &tessera.turing[tr];
        h ^= a->reg * 31u + a->len * 7u + a->oct_span * 131u; break; }
    case TESS_ENG_EUCLID: { const tessera_euclid_t *a = &tessera.euclid[tr];
        h ^= a->steps * 31u + a->pulses * 7u + a->rot * 131u + a->step_idx * 17u + a->pitch_seed * 53u; break; }
    case TESS_ENG_MARKOV: { const tessera_markov_t *a = &tessera.markov[tr];
        h ^= a->cur_state * 31u + a->tension * 7u + a->density * 131u + a->last_hit * 977u; break; }
    case TESS_ENG_MORPH:  { const tessera_morph_t *a = &tessera.morph[tr];
        h ^= a->snap_a * 31u + a->snap_b * 7u + a->morph_pos * 131u + a->step_idx * 17u; break; }
    case TESS_ENG_GRIDS:  { const tessera_grids_t *a = &tessera.grids[tr];
        h ^= a->x * 31u + a->y * 7919u + a->dens * 131u + a->chaos * 977u + a->step_idx * 17u;
        h ^= (a->thin[0] | (uint32_t)a->thin[1] << 8 | (uint32_t)a->thin[2] << 16 | (uint32_t)a->toms << 24) * 2654435761u;
        break; }
    case TESS_ENG_BOUNCE: { const tessera_bounce_t *a = &tessera.bounce[tr];
        h ^= a->speed * 131u + a->angle * 977u + a->balls * 17u + a->dir * 3u + a->hit * 104729u;
        for (uint32_t i = 0; i < GEN_BOUNCE_MAX; i++) h = (h ^ a->x[i] ^ (uint32_t)a->y[i] << 8) * 16777619u;
        if (a->balls == GEN_BOUNCE_FALL)                /* (FALL: the leaves) */
            for (uint32_t i = 0; i < GEN_FALL_LEAVES; i++)
                h = (h ^ a->lx[i] ^ (uint32_t)a->ly[i] << 8 ^ (uint32_t)a->lt[i] << 16) * 16777619u;
        break; }
    case TESS_ENG_AWAKE:  { const tessera_awake_t *a = &tessera.awake[tr];
        h ^= a->pos_a * 31u + a->pos_b * 7919u + a->len_a * 131u + a->len_b * 977u + a->prob * 17u;
        for (uint32_t i = 0; i < 8u; i++) h = (h ^ a->a[i] ^ (uint32_t)a->b[i] << 8) * 16777619u;
        break; }
    case TESS_ENG_POLY:   { const tessera_poly_t *a = &tessera.poly[tr];
        h ^= a->pos * 31u + a->sel * 7919u + a->span * 131u + (a->tick % 16u) * 977u;
        for (uint32_t i = 0; i < 4u; i++) h = (h ^ a->div[i] ^ (uint32_t)a->pitch[i] << 8) * 16777619u;
        break; }
    case TESS_ENG_QUAD:   {   /* (the whole grid: another track's EVOLVE or LINK changes this one's picture) */
        for (uint32_t r = 0; r < TESSERA_TRACKS; r++) {
            const tessera_quad_t *a = &tessera.quad[r];
            h ^= a->pos * 31u + a->dir * 7919u + a->prob * 131u + a->link * 977u + tessera.mode[r] * 17u + a->range * 3u +
#if CORE_TRACKS > 4
                 (r < 4u ? tessera.qcol[r] : 0u) * 104729u + tessera.qcol_sel * 61u;
#else
                 tessera.qcol[r] * 104729u + tessera.qcol_sel * 61u;
#endif
            for (uint32_t i = 0; i < 4u; i++) h = (h ^ a->cell[i]) * 16777619u;
        }
        break; }
    case TESS_ENG_CONSTEL: { const tessera_constel_t *a = &tessera.constel[tr];
        h ^= a->y * 31u + a->dens * 7919u + a->size * 131u + a->autop * 977u + a->caught * 17u + a->sky * 104729u +
             a->held * 61u + a->trail * 4093u + (uint32_t)trk[tr].p[P_SDIV] * 3u + a->len * 7u + a->fill * 65537u +
             a->filled * 1031u;
        h = (h ^ a->col ^ (uint32_t)a->ship << 16) * 16777619u;
        for (uint32_t i = 0; i < 16u; i++) h = (h ^ a->loop[i]) * 16777619u;
        break; }
    case TESS_ENG_SERIES: { const tessera_series_t *a = &tessera.series[tr];
        h = (h ^ (a->start | a->intv << 8 | a->loop << 16) ^ (uint32_t)a->n << 7) * 16777619u;
        break; }
#if TESS_CELLS
    case TESS_ENG_CELLS: { const tessera_cells_t *a = &tessera.cells[tr];
        h = (h ^ (a->rule | a->dens << 4 | a->span << 12 | (uint32_t)a->pos << 16 | (uint32_t)a->lit << 24)) * 16777619u;
        h = (h ^ (a->row | (uint32_t)a->row0 << 16) ^ (uint32_t)a->gen << 3) * 16777619u;
        break; }
#endif
#if TESS_GROW
    case TESS_ENG_GROW: { const tessera_grow_t *a = &tessera.grow[tr];
        h = (h ^ (a->plant | a->gens << 4 | a->ang << 8 | (uint32_t)a->flip << 12 | (uint32_t)a->deg << 20 |
                  (uint32_t)a->lit << 26)) * 16777619u;
        h = (h ^ a->n ^ (uint32_t)a->age << 16 ^ (uint32_t)a->grown << 20) * 16777619u;
        break; }
#endif
    case TESS_ENG_CHORD: { const tessera_chord_t *a = &tessera.chord[tr];
        h = (h ^ (a->prog | a->bars << 4 | a->hit << 8 | a->rot << 12 | (uint32_t)a->deg << 16 | (uint32_t)a->idx << 20 |
                  (uint32_t)(a->oct + 2) << 24)) *
            16777619u;
        h = (h ^ (a->walk[0] | a->walk[1] << 4 | a->walk[2] << 8 | a->walk[3] << 12) ^ (uint32_t)a->n << 16) * 16777619u;
        break; }
    case TESS_ENG_ANSWER: { const tessera_answer_t *a = &tessera.answer[tr];
        h = (h ^ (a->vary | a->echo << 8 | a->fade << 16 | (uint32_t)a->n << 24)) * 16777619u;
        h = (h ^ (a->order | a->shift << 4 | a->space << 8 | a->len << 16)) * 16777619u;
        if (a->mode == TESS_AN_BEND)                     /* (REPLY's hash as before: the baseline stays) */
            for (uint32_t k = 0; k < TESS_AN_TAPS; k++)
                h = (h ^ (tess_an.t_note[tr][k] | tess_an.t_left[tr][k] << 8 | tess_an.t_gen[tr][k] << 16 |
                          (uint32_t)a->time << 24)) * 16777619u;
        h = (h ^ (tess_an.phase[tr] | tess_an.ans[tr] << 4 | tess_an.slot[tr] << 12 | (uint32_t)tess_an.hclk[tr] << 16)) *
            16777619u;
        for (uint32_t i = 0; i < a->n && i < TESS_AN_NOTES; i++)
            h = (h ^ (a->note[i] | a->at[i] << 8 | tess_an.mut[tr][i] << 16 | (uint32_t)tess_an.ord[tr][i] << 24)) * 16777619u;
        break; }
    }
    return h;
}

/* QNT CHRD's chord: the one the first CHORD track plays (the merged picker may choose later), 0 none */
uint32_t tessera_chord_pcs(void)
{
    for (uint32_t i = 0; i < TESSERA_TRACKS; i++)
        if (tessera.mode[i] == TESS_ENG_CHORD && tessera.chord_pc[i]) return tessera.chord_pc[i];
    return 0;
}
uint32_t tessera_chord_root(void)
{
    for (uint32_t i = 0; i < TESSERA_TRACKS; i++)
        if (tessera.mode[i] == TESS_ENG_CHORD && tessera.chord_pc[i]) return tessera.chord_root[i];
    return 0;
}
/* QNT HARM and FOLLOW HOW HARM (after Dreamsequence's harmonizer): degree i counted into the chord pcs on root: 0 the
 * root nearest c, 1 the chord's next note up, and so on, an octave further every as many degrees as the chord has
 * notes (i below 0: down the same way); folded by octaves into c - 24 .. c + 23, inside 0..127 */
int32_t tessera_harm_tone(uint32_t pcs, uint32_t root, int32_t c, int32_t i)
{
    int32_t tone[12], k = 0, j, o, n;
    root %= 12u;
    for (j = 0; j < 12; j++)
        if ((pcs >> ((root + (uint32_t)j) % 12u)) & 1u) tone[k++] = j;
    if (!k) return c;
    o = i >= 0 ? i / k : -((k - 1 - i) / k);
    n = c + ((int32_t)root - c % 12 + 18) % 12 - 6 + tone[i - o * k] + 12 * o;
    while (n < c - 24) n += 12;
    while (n > c + 23) n -= 12;
    return n < 0 ? 0 : n > 127 ? 127 : n;
}
uint32_t tessera_chord_snap(uint32_t pcs, int32_t n)
{
    n = n < 0 ? 0 : n > 127 ? 127 : n;
    if (pcs & 0xFFFu)
        for (int32_t d = 0; d < 12; d++) {
            if (n - d >= 0 && ((pcs >> ((n - d) % 12)) & 1u)) return (uint32_t)(n - d);
            if (d && n + d <= 127 && ((pcs >> ((n + d) % 12)) & 1u)) return (uint32_t)(n + d);
        }
    return (uint32_t)n;
}

/* Force a note down into the nearest active scale degree of the track; QNT CHRD (and HARM) with a CHORD track playing:
 * to the nearest note of its chord */
int32_t tessera_snap_plain(const track_t *t, int32_t n)
{
    uint32_t mask = scale_mask(t), guard = 12, pcs;
    if (Q_CHORDS(t->p[P_QUANT]) && (pcs = tessera_chord_pcs()) != 0u) return (int32_t)tessera_chord_snap(pcs, n);
    while (guard-- && !((mask >> (uint32_t)((n - t->p[P_ROOT] + 120) % 12)) & 1u))
        n--;
    return n;
}
/* a generator's note into t's scale: tessera_snap_plain; QNT HARM: counted into the chord (tessera_harm_note) */
int32_t tessera_snap_note(const track_t *t, int32_t n)
{
    return t->p[P_QUANT] == Q_HARM ? tessera_harm_note(t, n) : tessera_snap_plain(t, n);
}

/* n (a note of t's scale) moved k notes of the scale up (k > 0) or down; a scale with no notes: k semitones */
static int32_t tess_scale_steps(const track_t *t, int32_t n, int32_t k)
{
    uint32_t mask = scale_mask(t) & 0xFFFu;
    int32_t dir = k < 0 ? -1 : 1;
    if (!mask)
        return n + k;
    for (; k; k -= dir) {
        uint32_t guard = 12;
        do n += dir;
        while (guard-- && !((mask >> (uint32_t)((n - t->p[P_ROOT] + 1200) % 12)) & 1u));
    }
    return n;
}

/* note n as a degree of t's scale counted from c (a note of it): 0 c, 1 the scale's next note up, -1 the one below c; a
 * note off the scale counts as the one below it. A scale with no notes: semitones */
static int32_t tess_scale_index(const track_t *t, int32_t n, int32_t c)
{
    int32_t i = 0, m = c;
    if (!(scale_mask(t) & 0xFFFu))
        return n - c;
    if (n >= c) {
        while (m < n && i < 128)
            if ((m = tess_scale_steps(t, m, 1)) <= n) i++;
        return i;
    }
    while (m > n && i > -128) {
        m = tess_scale_steps(t, m, -1);
        i--;
    }
    return i;
}
/* QNT HARM: degree i of t's scale from C4's ROOT (60 + ROOT) played as a tone of the CHORD track's chord; no CHORD track
 * (or a microtonal scale): the degree itself */
int32_t tessera_harm_degree(const track_t *t, int32_t i)
{
    int32_t c = 60 + (int32_t)(t->p[P_ROOT] % 12), n;
    uint32_t pcs = tessera_chord_pcs() & 0xFFFu;
    if (pcs && !micro_active(t))
        return tessera_harm_tone(pcs, tessera_chord_root(), c, i);
    n = tess_scale_steps(t, c, i);
    return n < 0 ? 0 : n > 127 ? 127 : n;
}
/* QNT HARM: note n (into t's scale first, as SNAP) played as that degree's chord tone; no CHORD track: n as SNAP */
int32_t tessera_harm_note(const track_t *t, int32_t n)
{
    int32_t c = 60 + (int32_t)(t->p[P_ROOT] % 12);
    if (!(tessera_chord_pcs() & 0xFFFu) || micro_active(t))
        return tessera_snap_plain(t, n);
    return tessera_harm_degree(t, tess_scale_index(t, n, c));
}

/* NOTES KNOB 2: n moved k notes of t's scale (QNT CHRD with a CHORD track playing: of its chord), one off them counting
 * its next one that way as the first; QNT OFF, a microtonal scale (its notes are its degrees) or fine: k semitones */
int32_t tessera_pitch_turn(const track_t *t, int32_t n, int32_t k, int fine)
{
    uint32_t pcs;
    int32_t dir = k < 0 ? -1 : 1;
    if (fine || t->p[P_QUANT] == Q_OFF || micro_active(t))
        return n + k;
    if (!Q_CHORDS(t->p[P_QUANT]) || !(pcs = tessera_chord_pcs() & 0xFFFu))
        return tess_scale_steps(t, n, k);
    for (; k; k -= dir) {
        uint32_t guard = 12;
        do n += dir;
        while (guard-- && !((pcs >> (uint32_t)((n + 1200) % 12)) & 1u));
    }
    return n;
}

/* FOLLOW: the note track src gives track tr, -1 none. A generator: the last note it played, or a key played on it
 * since. A STEP track: the highest note it sounds now (a chord's top: the melody), else the last one it sounded or
 * was played on its keys (a rest keeps it) */
static int32_t tess_follow_source(uint32_t src, uint32_t tr)
{
    const track_t *s;
    int32_t n = -1;
    uint32_t i;
    if (src >= TESSERA_TRACKS || src == tr)
        return -1;
    if (tessera.mode[src] != TESS_ENG_OFF)
        return (tess_live_lead >> src) & 1u ? (int32_t)tessera.follow_mem[src] - 1 : (int32_t)tessera.last_note[src];
    s = &trk[src];
    for (i = 0; i < s->seq_n; i++)
        if ((int32_t)s->seq_notes[i] > n)
            n = (int32_t)s->seq_notes[i];
    if (n >= 0)
        tessera.follow_mem[src] = (uint8_t)(n + 1);
    else if (tessera.follow_mem[src])
        n = (int32_t)tessera.follow_mem[src] - 1;
    return n;
}

/* The pitch Euclid plays on a step, as 0..14 (mirrors tessera_clock_step: 48 + (step*3)%12, snapped) */
uint32_t tessera_euclid_pitch(const track_t *t, uint32_t step)
{
    int32_t n = tessera_snap_plain(t, 48 + (int32_t)(t->p[P_ROOT] % 12) + (int32_t)gen_euclid_degree(tessera.euclid[trk_index(t) % TESSERA_TRACKS].pitch_seed, step));
    n -= 45 + (int32_t)(t->p[P_ROOT] % 12);   /* (the picture: the same height in every key) */
    if (n < 0) n = 0;
    if (n > 14) n = 14;
    return (uint32_t)n;
}

/* ------------------------------------------------------------ persistence --- */
/* The project's Tessera block (project_tsp.c, the record's TESSERA part): per track the engine, each engine's settings, the
 * EVOLVE / FORM / TWEAK settings and the settings of the remembered sections (A, B, C). Not stored: the recorded
 * Markov / Morph phrases (a loaded project records them again on its first pass: RAM is the limit, see
 * project.c), the playheads and the counters. A block that fails any range check is refused whole. */
#define TESS_PK_TRACK 226u                           /* version 22: version 21's 223 bytes, then ANSWER's MODE, TIME
                                                     * and BREAK (3) */
#define TESS_PK_TRACK_V21 223u                       /* version 21: version 20's 190 bytes, then ANSWER's extra 8
                                                     * notes (24), their HOLD (8) and its CHORD switch (1) */
#define TESS_PK_TRACK_V20 190u                       /* version 20: version 19's 182 bytes, then ANSWER's HOLD (8) */
#define TESS_PK_TRACK_V19 182u                       /* version 19: version 17's 150 bytes, then ANSWER (32) */
#define TESS_PK_TRACK_V17 150u                       /* version 17: version 16's 149 bytes, then CHORD's BREATH (1) */
#define TESS_PK_TRACK_V16 149u                       /* version 16: version 15's 147 bytes, then SUB's RATCH, CHANCE (2) */
#define TESS_PK_TRACK_V15 147u                       /* version 15: version 14's 146 bytes, then Grids' PART4 (1) */
#define TESS_PK_TRACK_V14 146u                      /* version 14: version 13's 143 bytes, then STEP EVOLVE (3) */
#define TESS_PK_TRACK_V13 143u                       /* version 13: version 12's 135 bytes, then Grids' parts (4), Chord's USER (4) */
#define TESS_PK_TRACK_V12 135u                       /* version 12: version 11's 130 bytes, then Chord (5) */
#define TESS_PK_TRACK_V11 130u                       /* version 11: version 10's 129 bytes, then Constellation's LEN, FILL (1) */
#define TESS_PK_TRACK_V10 129u                       /* version 10: version 9's 127 bytes, then Quad's RANGE, a column (2) */
#define TESS_PK_TRACK_V9 127u                        /* version 9: version 8's 120 bytes, then Series (3), Cells (4) */
#define TESS_PK_TRACK_V8 120u                        /* version 8: version 7's 98 bytes, then Constellation (22) */
#define TESS_PK_TRACK_V7 98u                         /* version 7: version 6's 95 bytes, then NOTE LENGTH (3) */
#define TESS_PK_TRACK_V6 95u                         /* version 6: version 5's 88 bytes, then Quad (7) */
#define TESS_PK_TRACK_V5 88u                         /* version 5: version 4's 80 bytes, then TWEAK 2 (6), SLOTH OCHD (2) */
#define TESS_PK_TRACK_V4 80u                         /* version 4: version 3's 51 bytes, then Bounce (3), Awake (19), Poly (7) */
#define TESS_PK_TRACK_V3 51u                         /* version 3: version 2's 47 bytes, then Grids (4) */
#define TESS_PK_TRACK_V2 47u                         /* version 2: version 1's 45 bytes, then SEED (2) */
#define TESS_PK_TRACK_V1 45u
#define TESS_PK_TAIL 2u                              /* version 18 on: after the tracks, the project's: ENERGY's ARC, RESTS */
_Static_assert(TESSERA_PK_BYTES == TESS_PK_TRACKS * TESS_PK_TRACK + TESS_PK_TAIL, "TESSERA_PK_BYTES (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V21 == TESS_PK_TRACKS * TESS_PK_TRACK_V21 + TESS_PK_TAIL, "TESSERA_PK_BYTES_V21 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V20 == TESS_PK_TRACKS * TESS_PK_TRACK_V20 + TESS_PK_TAIL, "TESSERA_PK_BYTES_V20 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V19 == TESS_PK_TRACKS * TESS_PK_TRACK_V19 + TESS_PK_TAIL, "TESSERA_PK_BYTES_V19 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V18 == TESS_PK_TRACKS * TESS_PK_TRACK_V17 + TESS_PK_TAIL, "TESSERA_PK_BYTES_V18 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V17 == TESS_PK_TRACKS * TESS_PK_TRACK_V17, "TESSERA_PK_BYTES_V17 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V16 == TESS_PK_TRACKS * TESS_PK_TRACK_V16, "TESSERA_PK_BYTES_V16 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V15 == TESS_PK_TRACKS * TESS_PK_TRACK_V15, "TESSERA_PK_BYTES_V15 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V14== TESS_PK_TRACKS * TESS_PK_TRACK_V14, "TESSERA_PK_BYTES_V14 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V13 == TESS_PK_TRACKS * TESS_PK_TRACK_V13, "TESSERA_PK_BYTES_V13 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V12 == TESS_PK_TRACKS * TESS_PK_TRACK_V12, "TESSERA_PK_BYTES_V12 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V11 == TESS_PK_TRACKS * TESS_PK_TRACK_V11, "TESSERA_PK_BYTES_V11 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V10 == TESS_PK_TRACKS * TESS_PK_TRACK_V10, "TESSERA_PK_BYTES_V10 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V9 == TESS_PK_TRACKS * TESS_PK_TRACK_V9, "TESSERA_PK_BYTES_V9 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V8 == TESS_PK_TRACKS * TESS_PK_TRACK_V8, "TESSERA_PK_BYTES_V8 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V7 == TESS_PK_TRACKS * TESS_PK_TRACK_V7, "TESSERA_PK_BYTES_V7 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V6 == TESS_PK_TRACKS * TESS_PK_TRACK_V6, "TESSERA_PK_BYTES_V6 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V5 == TESS_PK_TRACKS * TESS_PK_TRACK_V5, "TESSERA_PK_BYTES_V5 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V4 == TESS_PK_TRACKS * TESS_PK_TRACK_V4, "TESSERA_PK_BYTES_V4 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V3 == TESS_PK_TRACKS * TESS_PK_TRACK_V3, "TESSERA_PK_BYTES_V3 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V2 == TESS_PK_TRACKS * TESS_PK_TRACK_V2, "TESSERA_PK_BYTES_V2 (tessera.h)");
_Static_assert(TESSERA_PK_BYTES_V1 == TESS_PK_TRACKS * TESS_PK_TRACK_V1, "TESSERA_PK_BYTES_V1 (tessera.h)");

static uint8_t *tess_put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); return p + 2; }
static uint32_t tess_get16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }

/* version 4's part (after version 3's 51 bytes): Bounce, Awake (its 32 values as they are held, 4 bits each), Poly
 * (its pitches 4 bits each) */
static uint8_t *tess_put_v4(uint8_t *o, const tessera_bounce_t *b, const tessera_awake_t *a, const tessera_poly_t *p)
{
    uint32_t i;
    *o++ = b->speed; *o++ = b->angle; *o++ = b->balls;
    *o++ = a->len_a; *o++ = a->len_b; *o++ = a->prob;
    for (i = 0; i < 8u; i++) *o++ = a->a[i];
    for (i = 0; i < 8u; i++) *o++ = a->b[i];
    for (i = 0; i < 4u; i++) *o++ = p->div[i];
    *o++ = (uint8_t)((p->pitch[0] & 15u) | (p->pitch[1] & 15u) << 4);
    *o++ = (uint8_t)((p->pitch[2] & 15u) | (p->pitch[3] & 15u) << 4);
    *o++ = (uint8_t)(p->span | (p->pitch[0] >> 4) << 4 | (p->pitch[1] >> 4) << 5 | (p->pitch[2] >> 4) << 6 |
                     (p->pitch[3] >> 4) << 7);   /* (SPAN, and the pitches' fifth bits: 3 octaves are 21 degrees) */
    return o;
}
/* version 6's part (after version 5's 88 bytes): Quad's row, DIR, PROB, LINK */
#if CORE_TRACKS > 4
/* a .tsp's Tessera block (tracks 1..4, read by the FM-1): a reference past track 4 (FOLLOW, TO, WITH, a QUAD LINK) written OFF
 * while tessera_pk_clip is set; the record's XTRK part keeps the true value (project_tsp.c) */
uint8_t tessera_pk_clip;
#define TESS_PK_REF(v) ((uint8_t)(tessera_pk_clip && (v) > TESS_PK_TRACKS ? 0u : (v)))
#else
#define TESS_PK_REF(v) (v)
#endif
static uint8_t *tess_put_v6(uint8_t *o, const tessera_quad_t *q)
{
    for (uint32_t i = 0; i < 4u; i++) *o++ = q->cell[i];
#if CORE_TRACKS > 4
    *o++ = q->dir; *o++ = q->prob; *o++ = (uint8_t)(tessera_pk_clip ? q->link & 15u : q->link);   /* (a .tsp's block: 1..4) */
#else
    *o++ = q->dir; *o++ = q->prob; *o++ = q->link;
#endif
    return o;
}
/* version 8's part (after version 7's 98 bytes): Constellation's Y, DENS, SIZE, AUTO, sky and loop */
static uint8_t *tess_put_v8(uint8_t *o, const tessera_constel_t *c)
{
    *o++ = c->y; *o++ = c->dens; *o++ = c->size; *o++ = c->autop;
    o = tess_put16(o, c->sky);
    memcpy(o, c->loop, 16);
    return o + 16;
}
/* version 9's part (after version 8's 120 bytes): Series' START, INTV, LOOP; then 4 bytes CELLS had (cut: written 0,
 * never read) */
static uint8_t *tess_put_v9(uint8_t *o, const tessera_series_t *s)
{
    *o++ = s->start; *o++ = s->intv; *o++ = s->loop;
    *o++ = 0; *o++ = 0; *o++ = 0; *o++ = 0;
    return o;
}
#if TESS_CELLS
/* CELLS (Tessera MIDI's) in the 4 bytes the old CELLS had (version 9's part, written 0 by other builds): bit 7 the
 * mark (the track plays CELLS: its MODE byte says TURING, so older firmware plays TURING), RULE + 1 (0: the default)
 * | SPAN << 4 (0: the default); DENS (0: the default); the first row, 16 bits (0: the seed's).
 * GROW: both marks (bits 7 and 6), PLANT | GEN << 3 (0: the default); ANGLE (0: the default); FLIP; AGE (0 OFF). A GROW
 * track keeps no CELLS settings (they come back as the defaults) */
#define TESS_CL_MARK 0x80u
#define TESS_GW_MARK 0x40u
static void tess_put_cells(uint8_t *o, uint32_t tr)
{
    const tessera_cells_t *c = &tessera.cells[tr];
#if TESS_GROW
    if (tessera.mode[tr] == TESS_ENG_GROW) {
        const tessera_grow_t *f = &tessera.grow[tr];
        o[0] = (uint8_t)(TESS_CL_MARK | TESS_GW_MARK | (f->plant & 7u) | (f->gens & 7u) << 3);
        o[1] = f->ang;
        o[2] = f->flip;
        o[3] = f->age;                                   /* (AGE: 0 OFF; tm23 refuses a track with one) */
        return;
    }
#endif
    o[0] = (uint8_t)((tessera.mode[tr] == TESS_ENG_CELLS ? TESS_CL_MARK : 0u) | (c->rule + 1u) | (c->span & 3u) << 4);
    o[1] = c->dens;
    tess_put16(o + 2, c->row0);
}
static int tess_cells_ok(const uint8_t *b)
{
#if TESS_GROW
    if ((b[0] & (TESS_CL_MARK | TESS_GW_MARK)) == (TESS_CL_MARK | TESS_GW_MARK))
        return (b[0] >> 3 & 7u) <= GEN_GW_GMAX && b[1] <= GEN_GW_AMAX && b[3] < GEN_GW_AGES;
#endif
    return (b[0] & 15u) <= GEN_CL_RULES && !(b[0] & 0x40u) && b[1] <= 100u;
}
static void tess_get_cells(const uint8_t *b, uint32_t tr)
{
    tessera_cells_t *c = &tessera.cells[tr];
#if TESS_GROW
    tessera_grow_t *f = &tessera.grow[tr];
    if ((b[0] & (TESS_CL_MARK | TESS_GW_MARK)) == (TESS_CL_MARK | TESS_GW_MARK)) {
        f->plant = (uint8_t)(b[0] & 7u);
        f->gens = (uint8_t)((b[0] >> 3 & 7u) ? b[0] >> 3 & 7u : 2u);
        f->ang = (uint8_t)(b[1] ? b[1] : 1u);
        f->flip = b[2];
        f->age = b[3];
        c->rule = TESS_CL_RULE0, c->span = TESS_CL_SPAN0, c->dens = GEN_CL_DENS;
        gen_cells_fill(c, tessera.seed[tr]);
        gen_cells_start(c);
        if (tessera.mode[tr] == TESS_ENG_TURING) tessera.mode[tr] = TESS_ENG_GROW;
        gen_grow_start(f);
        return;
    }
    f->plant = 0, f->gens = 2, f->ang = 1, f->age = 0;               /* (not a GROW track: its defaults, FLIP from the seed) */
    gen_grow_fill(f, tessera.seed[tr]);
    gen_grow_start(f);
#endif
    c->rule = (uint8_t)((b[0] & 15u) ? (b[0] & 15u) - 1u : TESS_CL_RULE0);
    c->span = (uint8_t)((b[0] >> 4 & 3u) ? b[0] >> 4 & 3u : TESS_CL_SPAN0);
    c->dens = (uint8_t)(b[1] ? b[1] : GEN_CL_DENS);
    c->row0 = (uint16_t)tess_get16(b + 2);
    if (!c->row0) gen_cells_fill(c, tessera.seed[tr]);
    if (b[0] & TESS_CL_MARK && tessera.mode[tr] == TESS_ENG_TURING) tessera.mode[tr] = TESS_ENG_CELLS;
    gen_cells_start(c);
}
#if TESS_GROW
#define TESS_PK_MODE(m) ((m) == TESS_ENG_CELLS || (m) == TESS_ENG_GROW ? TESS_ENG_TURING : (m))
#else
#define TESS_PK_MODE(m) ((m) == TESS_ENG_CELLS ? TESS_ENG_TURING : (m))
#endif
#else
#define TESS_PK_MODE(m) (m)
#endif
/* version 10's part (after version 9's 127 bytes): Quad's RANGE, and the grid's column of the track's number (MOVE,
 * EVERY << 2). From version 10 Quad's LINK (version 6's part) is a mask of tracks, not one track */
static uint8_t *tess_put_v10(uint8_t *o, const tessera_quad_t *q, uint8_t col)
{
    *o++ = q->range; *o++ = col;
    return o;
}
/* version 11's part (after version 10's 129 bytes): Constellation's LEN - 1 | FILL << 4 */
static uint8_t *tess_put_v11(uint8_t *o, const tessera_constel_t *c)
{
    *o++ = (uint8_t)(((c->len >= 1u && c->len <= 16u ? c->len : 16u) - 1u) | c->fill << 4);
    return o;
}
/* version 12's part (after version 11's 130 bytes): Chord's PROG, BARS | HIT << 2 | OCT << 4 (3 bits, -2..2 as 6 7 0 1
 * 2), ROT, its walk (3 bits a chord) */
static uint8_t *tess_put_v12(uint8_t *o, const tessera_chord_t *c)
{
    *o++ = c->prog; *o++ = (uint8_t)(c->bars | GEN_CH_SAVED(c->hit) << 2 | ((uint32_t)c->oct & 7u) << 4); *o++ = c->rot;   /* (a chop: TSP_CHOP) */
    return tess_put16(o, (uint16_t)(c->walk[0] | c->walk[1] << 3 | c->walk[2] << 6 | c->walk[3] << 9));
}
/* version 13's part (after version 12's 135 bytes): Grids' KICK, SNR, HAT turned round (as held: 0 all of DENS), TOMS;
 * Chord's USER: its eight degrees, 3 bits each (24 bits, low byte first), its length */
static uint8_t *tess_put_v13(uint8_t *o, const tessera_grids_t *g, const tessera_chord_t *c)
{
    uint32_t u = 0;
    *o++ = g->thin[0]; *o++ = g->thin[1]; *o++ = g->thin[2]; *o++ = g->toms;
    for (uint32_t i = 0; i < GEN_CH_USER_N; i++) u |= (uint32_t)(c->user[i] % 7u) << (3u * i);
    *o++ = (uint8_t)u; *o++ = (uint8_t)(u >> 8); *o++ = (uint8_t)(u >> 16);
    *o++ = c->ulen >= 1u && c->ulen <= GEN_CH_USER_N ? c->ulen : 1u;
    return o;
}
/* version 14's part (after version 13's 143 bytes): STEP EVOLVE's LOCK, EVERY, AMOUNT */
static uint8_t *tess_put_v14(uint8_t *o, uint32_t tr)
{
    *o++ = tessera.sv_lock[tr]; *o++ = tessera.sv_every[tr]; *o++ = tessera.sv_amount[tr];
    return o;
}
/* version 15's part (after version 14's 146 bytes): Grids' PART4 */
static uint8_t *tess_put_v15(uint8_t *o, const tessera_grids_t *g)
{
    *o++ = g->part4;
    return o;
}
/* version 16's part (after version 15's 147 bytes): SUB's RATCH and CHANCE */
static uint8_t *tess_put_v16(uint8_t *o, uint32_t tr)
{
    *o++ = tessera.sub_ratch[tr]; *o++ = tessera.sub_chance[tr];
    return o;
}
/* version 17's part (after version 16's 149 bytes): CHORD's BREATH */
static uint8_t *tess_put_v17(uint8_t *o, uint32_t tr)
{
    *o++ = tessera.ch_breath[tr];
    return o;
}
/* version 19's part (after version 17's 150 bytes; 18 added only the project's tail): ANSWER's VARY, ECHO, FADE,
 * ORDER, SHIFT, SPACE, LEN, its phrase's length, then its notes, velocities and steps. Pinned to version 19's 8-note
 * layout (TESS_AN_NOTES was 8 when this was written, is 16 now): the literal 8 here, not TESS_AN_NOTES, keeps this
 * function's output exactly as old projects saved it; the extra notes are version 20's tess_put_v20, below */
static uint8_t *tess_put_v19(uint8_t *o, const tessera_answer_t *a)
{
    *o++ = a->vary; *o++ = a->echo; *o++ = a->fade; *o++ = a->order; *o++ = a->shift; *o++ = a->space; *o++ = a->len;
    *o++ = a->n;
    memcpy(o, a->note, 8u); o += 8u;
    memcpy(o, a->vel, 8u); o += 8u;
    memcpy(o, a->at, 8u);
    return o + 8u;
}
/* version 20's part (after version 19's 182 bytes): ANSWER's HOLD, each note's held steps when heard (0: unheld,
 * as before). Pinned to version 20's 8-note layout (TESS_AN_NOTES was 8 when this was written, is 16 now): the
 * literal 8 here, not TESS_AN_NOTES, keeps this function's output exactly as version 20 projects saved it; the
 * extra notes (and their HOLD) are version 21's tess_put_v21, below */
static uint8_t *tess_put_v20(uint8_t *o, const tessera_answer_t *a)
{
    memcpy(o, a->hold, 8u);
    return o + 8u;
}
/* version 21's part (after version 20's 190 bytes): ANSWER's CHORD switch, then notes 8..15, their velocities,
 * steps and held length (TESS_AN_NOTES raised from 8 to 16; the first 8, and their HOLD, are version 19 and 20's
 * tess_put_v19 / tess_put_v20, untouched above) */
static uint8_t *tess_put_v21(uint8_t *o, const tessera_answer_t *a)
{
    *o++ = a->chord;
    memcpy(o, a->note + 8u, 8u); o += 8u;
    memcpy(o, a->vel + 8u, 8u); o += 8u;
    memcpy(o, a->at + 8u, 8u); o += 8u;
    memcpy(o, a->hold + 8u, 8u);
    return o + 8u;
}
/* version 22's part (after version 21's 223 bytes): ANSWER's MODE (REPLY / BEND), BEND's TIME and BREAK */
static uint8_t *tess_put_v22(uint8_t *o, const tessera_answer_t *a)
{
    *o++ = a->mode; *o++ = a->time; *o++ = a->brk;
    return o;
}
/* one track's record (TESS_PK_TRACK bytes; PAT GEN packs one track: pat_gen.c) */
static uint8_t *tess_pack_track(uint8_t *o, uint32_t tr)
{
    const tessera_turing_t *tu = &tessera.turing[tr];
    const tessera_euclid_t *eu = &tessera.euclid[tr];
    const tessera_markov_t *mk = &tessera.markov[tr];
    const tessera_morph_t *mo = &tessera.morph[tr];
    const tessera_evolve_t *ev = &tessera.evolve[tr];
    *o++ = (uint8_t)TESS_PK_MODE(tessera.mode[tr]);
    o = tess_put16(o, tu->reg); *o++ = tu->len; *o++ = tu->prob; *o++ = tu->oct_span;
    *o++ = eu->steps; *o++ = eu->pulses; *o++ = eu->rot; *o++ = eu->pitch_seed;
    *o++ = mk->tension; *o++ = mk->density; *o++ = mk->oct_span;
    *o++ = mo->morph_pos; o = tess_put16(o, mo->snap_a); o = tess_put16(o, mo->snap_b);
    *o++ = mo->oct_span; *o++ = (uint8_t)(mo->step_idx >> 4);     /* (the high nibble: the A preset) */
    *o++ = ev->every; *o++ = ev->amount; *o++ = ev->lock; *o++ = ev->form; *o++ = ev->contrast;
    *o++ = (uint8_t)ev->shift; *o++ = ev->drop; *o++ = ev->human; *o++ = TESS_PK_REF(ev->follow); *o++ = (uint8_t)ev->flourish;
    o = tess_put16(o, ev->base_reg); *o++ = ev->visited;
    for (uint32_t s = 0; s < 3u; s++) {
        const tessera_sec_t *sc = &tessera.sec[tr][s];
        o = tess_put16(o, sc->reg); *o++ = sc->p0; *o++ = sc->p1;
    }
    o = tess_put16(o, tessera.seed[tr]);
    *o++ = tessera.grids[tr].x; *o++ = tessera.grids[tr].y; *o++ = tessera.grids[tr].dens;
    *o++ = tessera.grids[tr].chaos;
    o = tess_put_v4(o, &tessera.bounce[tr], &tessera.awake[tr], &tessera.poly[tr]);
    *o++ = ev->branch; *o++ = TESS_PK_REF(ev->br_to); *o++ = ev->br_mode; *o++ = ev->logic; *o++ = TESS_PK_REF(ev->lg_with); *o++ = ev->cond;
    *o++ = tessera.org_speed[tr]; *o++ = tessera.org_rate[tr];
    o = tess_put_v6(o, &tessera.quad[tr]);
    *o++ = tessera.nl_mode[tr]; *o++ = tessera.nl_len[tr]; *o++ = tessera.nl_keys[tr];
    o = tess_put_v8(o, &tessera.constel[tr]);
    o = tess_put_v9(o, &tessera.series[tr]);
#if TESS_CELLS
    tess_put_cells(o - 4, tr);
#endif
#if CORE_TRACKS > 4
    o = tess_put_v10(o, &tessera.quad[tr], tr < 4u ? tessera.qcol[tr] : 3u << 2);   /* (column tr: 4 of them) */
#else
    o = tess_put_v10(o, &tessera.quad[tr], tessera.qcol[tr]);
#endif
    o = tess_put_v11(o, &tessera.constel[tr]);
    o = tess_put_v12(o, &tessera.chord[tr]);
    o = tess_put_v13(o, &tessera.grids[tr], &tessera.chord[tr]);
    o = tess_put_v14(o, tr);
    o = tess_put_v15(o, &tessera.grids[tr]);
    o = tess_put_v16(o, tr);
    o = tess_put_v17(o, tr);
    o = tess_put_v19(o, &tessera.answer[tr]);
    o = tess_put_v20(o, &tessera.answer[tr]);
    o = tess_put_v21(o, &tessera.answer[tr]);
    o = tess_put_v22(o, &tessera.answer[tr]);
    return o;
}
uint32_t tessera_pack(uint8_t *o)
{
    tessera_ensure_init();
    for (uint32_t tr = 0; tr < TESS_PK_TRACKS; tr++) o = tess_pack_track(o, tr);
    *o++ = tessera.en_arc; *o++ = tessera.en_rests;      /* (version 18's tail: the project's ENERGY) */
    return TESSERA_PK_BYTES;
}

/* one track's record: range-checked, and (apply) written into `tessera` */
/* A block without a seed (version 1, before SEED): one from the track's own bytes, so the same project always gets
 * the same; 1..TESS_SEED_MAX */
static uint16_t tess_seed_of(const uint8_t *rec, uint32_t n)
{
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *rec++) * 16777619u;
    return (uint16_t)(1u + h % TESS_SEED_MAX);
}

static int tess_pk_track(const uint8_t *in, uint32_t tr, int apply)
{
    const uint8_t *rec = in;
    uint32_t mode = *in++;
    uint32_t t_reg = tess_get16(in); in += 2;
    uint32_t t_len = *in++, t_prob = *in++, t_oct = *in++;
    uint32_t e_steps = *in++, e_pulses = *in++, e_rot = *in++, e_seed = *in++;
    uint32_t k_tens = *in++, k_dens = *in++, k_oct = *in++;
    uint32_t m_pos = *in++, m_a = tess_get16(in), m_b = tess_get16(in + 2); in += 4;
    uint32_t m_oct = *in++, m_pa = *in++;
    uint32_t v_every = *in++, v_amount = *in++, v_lock = *in++, v_form = *in++, v_contrast = *in++;
    int32_t  v_shift = (int8_t)*in++;
    uint32_t v_drop = *in++, v_human = *in++, v_follow = *in++;
    int32_t  v_flour = (int8_t)*in++;
    uint32_t v_base = tess_get16(in); in += 2;
    uint32_t v_visited = *in++;
    uint32_t v_seed = tess_get16(rec + TESS_PK_TRACK_V1);
    const uint8_t *grd = rec + TESS_PK_TRACK_V2, *bnc = rec + TESS_PK_TRACK_V3, *awk = bnc + 3, *pol = awk + 19;
    const uint8_t *tw2 = rec + TESS_PK_TRACK_V4, *qd = rec + TESS_PK_TRACK_V5, *nl = rec + TESS_PK_TRACK_V6;
    const uint8_t *cs = rec + TESS_PK_TRACK_V7, *sc = rec + TESS_PK_TRACK_V8, *qc = rec + TESS_PK_TRACK_V9;
    const uint8_t *cl = rec + TESS_PK_TRACK_V10, *ch = rec + TESS_PK_TRACK_V11, *gp = rec + TESS_PK_TRACK_V12;
    const uint8_t *sv = rec + TESS_PK_TRACK_V13, *p4 = rec + TESS_PK_TRACK_V14, *sb = rec + TESS_PK_TRACK_V15;
    const uint8_t *chb = rec + TESS_PK_TRACK_V16, *an = rec + TESS_PK_TRACK_V17, *anh = rec + TESS_PK_TRACK_V19,
                  *an2 = rec + TESS_PK_TRACK_V20, *an3 = rec + TESS_PK_TRACK_V21;
    uint32_t i, walk = tess_get16(ch + 3), user = gp[4] | (uint32_t)gp[5] << 8 | (uint32_t)gp[6] << 16;

    if (mode >= TESS_ENG_COUNT || v_seed > TESS_SEED_LOAD_MAX) return 0;
    if (t_len < 2u || t_len > 16u || t_prob > 100u || t_oct > 3u) return 0;
    if (e_steps < 1u || e_steps > 32u || e_pulses > e_steps || e_rot >= e_steps) return 0;
    if (k_tens > 100u || k_dens > 100u || k_oct > 3u) return 0;
    if (m_pos > 127u || m_oct > 7u || m_pa > 7u) return 0;
    if (v_every > 5u || v_amount > 100u || v_lock > 100u || v_form > 6u || v_contrast > 100u) return 0;
    if (v_shift < -24 || v_shift > 24 || v_drop > 100u || v_human > 100u || v_follow > TESSERA_TRACKS) return 0;
    if (v_flour < -12 || v_flour > 12 || v_visited > 7u) return 0;
    if (grd[2] > 100u || grd[3] > 100u || gp[0] > 100u || gp[1] > 100u || gp[2] > 100u || gp[3] > 100u) return 0;
    if (bnc[0] < 1u || bnc[0] > 64u || bnc[1] > 90u || bnc[2] < 1u || bnc[2] > GEN_BOUNCE_FALL) return 0;
    if (awk[0] < 1u || awk[0] > 16u || awk[1] < 1u || awk[1] > 16u || awk[2] > 100u) return 0;
    for (i = 0; i < 8u; i++)
        if ((awk[3 + i] & 0xFu) > 8u || awk[3 + i] >> 4 > 8u || (awk[11 + i] & 0xFu) > 7u || awk[11 + i] >> 4 > 7u) return 0;
    for (i = 0; i < 4u; i++)
        if (pol[i] > 16u) return 0;
    for (i = 0; i < 4u; i++)                         /* (a pitch: its nibble and its fifth bit in SPAN's byte) */
        if ((((pol[4 + i / 2u] >> ((i & 1u) * 4u)) & 0xFu) | ((pol[6] >> (4u + i)) & 1u) << 4) > 20u) return 0;
    if ((pol[6] & 15u) < 1u || (pol[6] & 15u) > 3u) return 0;
    if (tw2[0] > 100u || tw2[1] > TESSERA_TRACKS || tw2[2] >= TESS_BR_COUNT || tw2[3] >= TESS_LG_COUNT ||
        tw2[4] > TESSERA_TRACKS || tw2[5] >= TESS_COND_COUNT || tw2[6] > 100u || tw2[7] > 100u) return 0;
    for (i = 0; i < 4u; i++)
        if (qd[i] > 21u) return 0;
#if CORE_TRACKS > 4
    if (qd[4] >= GEN_QD_COUNT || qd[5] > 100u) return 0;   /* (LINK: any of the 8 tracks, a byte) */
#else
    if (qd[4] >= GEN_QD_COUNT || qd[5] > 100u || qd[6] > 15u) return 0;
#endif
    if (nl[0] >= NL_COUNT || nl[1] > 5u || nl[2] < 1u || nl[2] > NL_KEYS) return 0;
    if (cs[0] >= GEN_CS_ROWS || cs[1] > 100u || cs[2] > 7u || cs[3] > GEN_CS_SEEK) return 0;
    for (i = 0; i < 16u; i++)
        if (cs[6 + i] && !(cs[6 + i] & 15u)) return 0;      /* (a star has a height) */
    if (sc[0] > 127u || sc[1] < 1u || sc[1] > 7u || sc[2] > GEN_SR_LOOP) return 0;
    if (qc[0] >= GEN_QR_COUNT || (qc[1] >> 2) >= GEN_QC_EVERY_N) return 0;   /* (MOVE: any 2 bits) */
    if ((cl[0] >> 4) >= GEN_CS_FILL_COUNT) return 0;   /* (LEN - 1: any 4 bits) */
    if (ch[0] >= GEN_CH_PROGS || ((ch[1] >> 2) & 3u) >= GEN_CH_HITS || ch[2] > 7u || walk >> 12) return 0;
    if (ch[1] >> 7 || ((ch[1] >> 4) - 3u) < 3u) return 0;   /* (OCT: -2..2) */
    for (i = 0; i < GEN_CH_WALK_N; i++)
        if (((walk >> (3u * i)) & 7u) > 6u) return 0;
    for (i = 0; i < GEN_CH_USER_N; i++)
        if (((user >> (3u * i)) & 7u) > 6u) return 0;
    if (gp[7] < 1u || gp[7] > GEN_CH_USER_N) return 0;
    if (sv[0] > 100u || sv[1] > 5u || sv[2] > 100u || p4[0] >= GEN_GRIDS_P4_N) return 0;
    if (sb[0] >= SUB_HITS_MAX || sb[1] > 100u || chb[0] > 100u) return 0;
    if (an[0] > 100u || an[1] > 100u || an[2] > 100u || an[3] >= TESS_AN_ORDERS || an[4] > 7u || an[5] > 100u ||
        an[6] >= TESS_AN_LENS || an[7] > TESS_AN_NOTES) return 0;
    for (i = 0; i < 8u; i++)
        if (an[8 + i] > 127u || an[16 + i] > 127u || an[24 + i] > TESS_AN_AT_MAX) return 0;
    for (i = 0; i < 8u; i++)
        if (anh[i] > 15u) return 0;
    if (an2[0] >= TESS_AN_CHORDS) return 0;
    for (i = 0; i < 8u; i++)
        if (an2[1 + i] > 127u || an2[9 + i] > 127u || an2[17 + i] > TESS_AN_AT_MAX || an2[25 + i] > 15u) return 0;
    if (an3[0] >= TESS_AN_MODES || an3[1] < 1u || an3[1] > TESS_AN_TIME_MAX || an3[2] > 100u) return 0;
#if TESS_CELLS
    if (!tess_cells_ok(sc + 3)) return 0;
#endif
    if (!apply) return 1;

    tessera.mode[tr] = (uint8_t)mode;
    tessera.turing[tr].reg = (uint16_t)t_reg; tessera.turing[tr].len = (uint8_t)t_len;
    tessera.turing[tr].prob = (uint8_t)t_prob; tessera.turing[tr].oct_span = (uint8_t)t_oct;
    tessera.euclid[tr].steps = (uint8_t)e_steps; tessera.euclid[tr].pulses = (uint8_t)e_pulses;
    tessera.euclid[tr].rot = (uint8_t)e_rot; tessera.euclid[tr].pitch_seed = (uint8_t)e_seed;
    tessera.markov[tr].tension = (uint8_t)k_tens; tessera.markov[tr].density = (uint8_t)k_dens;
    tessera.markov[tr].oct_span = (uint8_t)k_oct;
    tessera.morph[tr].morph_pos = (uint8_t)m_pos; tessera.morph[tr].snap_a = (uint16_t)m_a;
    tessera.morph[tr].snap_b = (uint16_t)m_b; tessera.morph[tr].oct_span = (uint8_t)m_oct;
    tessera.morph[tr].step_idx = (uint8_t)((m_pa << 4) | 0x0Fu);          /* (the engine pre-increments) */
    {
        tessera_evolve_t *ev = &tessera.evolve[tr];
        ev->every = (uint8_t)v_every; ev->amount = (uint8_t)v_amount; ev->lock = (uint8_t)v_lock;
        ev->form = (uint8_t)v_form; ev->contrast = (uint8_t)v_contrast; ev->shift = (int8_t)v_shift;
        ev->drop = (uint8_t)v_drop; ev->human = (uint8_t)v_human; ev->follow = (uint8_t)v_follow;
        ev->flourish = (int8_t)v_flour; ev->base_reg = (uint16_t)v_base; ev->visited = (uint8_t)v_visited;
        ev->branch = tw2[0]; ev->br_to = tw2[1]; ev->br_mode = tw2[2];
        ev->logic = tw2[3]; ev->lg_with = tw2[4]; ev->cond = tw2[5];
        ev->valid = 0;                                   /* no phrase is stored: every section records its own again */
        ev->rec = 2;
    }
    for (uint32_t s = 0; s < 3u; s++) {
        tessera_sec_t *sc = &tessera.sec[tr][s];
        sc->reg = (uint16_t)tess_get16(in); in += 2; sc->p0 = *in++; sc->p1 = *in++;
    }
    tessera.seed[tr] = (uint16_t)tess_get16(in);
    tessera.rnd[tr] = gen_stream(tessera.seed[tr]);       /* the stream from the top; the material is the block's */
    tessera.grids[tr].x = grd[0]; tessera.grids[tr].y = grd[1];
    tessera.grids[tr].dens = grd[2]; tessera.grids[tr].chaos = grd[3];
    memcpy(tessera.grids[tr].thin, gp, 3); tessera.grids[tr].toms = gp[3];
    tessera.bounce[tr].speed = bnc[0]; tessera.bounce[tr].angle = bnc[1]; tessera.bounce[tr].balls = bnc[2];
    tessera.awake[tr].len_a = awk[0]; tessera.awake[tr].len_b = awk[1]; tessera.awake[tr].prob = awk[2];
    for (i = 0; i < 8u; i++) tessera.awake[tr].a[i] = awk[3 + i], tessera.awake[tr].b[i] = awk[11 + i];
    for (i = 0; i < 4u; i++) tessera.poly[tr].div[i] = pol[i];
    for (i = 0; i < 4u; i++)
        tessera.poly[tr].pitch[i] = (uint8_t)(((pol[4 + i / 2u] >> ((i & 1u) * 4u)) & 0xFu) | ((pol[6] >> (4u + i)) & 1u) << 4);
    tessera.poly[tr].span = pol[6] & 15u;
    tessera.org_speed[tr] = tw2[6]; tessera.org_rate[tr] = tw2[7];
    for (i = 0; i < 4u; i++) tessera.quad[tr].cell[i] = qd[i];
    tessera.quad[tr].dir = qd[4]; tessera.quad[tr].prob = qd[5];
    tessera.quad[tr].link = (uint8_t)(qd[6] & ~(1u << tr));             /* (not itself) */
    tessera.quad[tr].range = qc[0];
#if CORE_TRACKS > 4
    if (tr < 4u)
#endif
    tessera.qcol[tr] = qc[1];
    tessera.nl_mode[tr] = nl[0]; tessera.nl_len[tr] = nl[1]; tessera.nl_keys[tr] = nl[2];
    tessera.constel[tr].y = cs[0]; tessera.constel[tr].dens = cs[1]; tessera.constel[tr].size = cs[2];
    tessera.constel[tr].autop = cs[3]; tessera.constel[tr].sky = (uint16_t)tess_get16(cs + 4);
    memcpy(tessera.constel[tr].loop, cs + 6, 16);
    tessera.constel[tr].len = (uint8_t)((cl[0] & 15u) + 1u); tessera.constel[tr].fill = (uint8_t)(cl[0] >> 4);
    gen_constel_start(&tessera.constel[tr]);
    tessera.series[tr].start = sc[0]; tessera.series[tr].intv = sc[1]; tessera.series[tr].loop = sc[2];
    gen_series_start(&tessera.series[tr]);
#if TESS_CELLS
    tess_get_cells(sc + 3, tr);                          /* (after the seed: a row of 0 is the seed's) */
#endif
    tessera.chord[tr].prog = ch[0]; tessera.chord[tr].bars = ch[1] & 3u; tessera.chord[tr].hit = (uint8_t)((ch[1] >> 2) & 3u);
    tessera.chord[tr].oct = (int8_t)((ch[1] >> 4) >= 6u ? (int32_t)(ch[1] >> 4) - 8 : (int32_t)(ch[1] >> 4));
    tessera.chord[tr].rot = ch[2];
    for (i = 0; i < GEN_CH_WALK_N; i++) tessera.chord[tr].walk[i] = (uint8_t)((walk >> (3u * i)) & 7u);
    for (i = 0; i < GEN_CH_USER_N; i++) tessera.chord[tr].user[i] = (uint8_t)((user >> (3u * i)) & 7u);
    tessera.chord[tr].ulen = gp[7];
    gen_chord_start(&tessera.chord[tr]);
    tessera.sv_lock[tr] = sv[0]; tessera.sv_every[tr] = sv[1]; tessera.sv_amount[tr] = sv[2];
    tessera.grids[tr].part4 = p4[0];
    tessera.sub_ratch[tr] = sb[0]; tessera.sub_chance[tr] = sb[1];
    tessera.ch_breath[tr] = chb[0];
    tessera.chord_pc[tr] = 0;
    {
        tessera_answer_t *a = &tessera.answer[tr];
        a->vary = an[0]; a->echo = an[1]; a->fade = an[2]; a->order = an[3]; a->shift = an[4]; a->space = an[5];
        a->len = an[6]; a->n = an[7];
        memcpy(a->note, an + 8, 8u); memcpy(a->vel, an + 16, 8u); memcpy(a->at, an + 24, 8u);
        memcpy(a->hold, anh, 8u);
        a->chord = an2[0];
        memcpy(a->note + 8, an2 + 1, 8u); memcpy(a->vel + 8, an2 + 9, 8u); memcpy(a->at + 8, an2 + 17, 8u);
        memcpy(a->hold + 8, an2 + 25, 8u);
        a->mode = an3[0]; a->time = an3[1]; a->brk = an3[2];
        answer_restart(tr);
    }
    return 1;
}

/* A version 19 track record (182 bytes, before HOLD) -> version 20 (190): HOLD 0, unheld (today's length, as it
 * played). out may not overlap in */
/* A version 17 track record (150 bytes, before ANSWER; version 18 the same) -> version 19 (182): ANSWER's defaults,
 * nothing heard. out may not overlap in */
static void tess_v17_track(const uint8_t *in, uint8_t *out)
{
    tessera_answer_t a;
    memset(&a, 0, sizeof a);
    a.vary = 30; a.echo = 20; a.fade = 33; a.space = 25; a.shift = 2; a.len = TESS_AN_MID;   /* (tessera_init's) */
    memcpy(out, in, TESS_PK_TRACK_V17);
    tess_put_v19(out + TESS_PK_TRACK_V17, &a);
}

/* A version 19 track record (182 bytes, before ANSWER's HOLD) -> version 20 (190): HOLD all 0 (nothing heard yet
 * was held, as before). Pinned to the literal 8-note width of version 20's own chunk (TESS_AN_NOTES is 16 now).
 * out may not overlap in */
static void tess_v19_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V19);
    memset(out + TESS_PK_TRACK_V19, 0, 8u);
}

/* A version 20 track record (190 bytes, before ANSWER's extra 8 notes and its CHORD switch) -> version 21 (223):
 * the extra notes (and their HOLD) empty (nothing there to answer), CHORD ARP (as it played: notes always forced
 * apart). out may not overlap in */
static void tess_v20_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V20);
    out[TESS_PK_TRACK_V20] = TESS_AN_ARP;
    memset(out + TESS_PK_TRACK_V20 + 1u, 0, 32u);
}

/* A version 21 track record (223 bytes, before ANSWER's MODE, TIME and BREAK) -> version 22 (226): REPLY (as it
 * played), TIME 3 (tessera_init's), BREAK 0. out may not overlap in */
static void tess_v21_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V21);
    out[TESS_PK_TRACK_V21] = TESS_AN_REPLY;
    out[TESS_PK_TRACK_V21 + 1u] = 3u;
    out[TESS_PK_TRACK_V21 + 2u] = 0u;
}

/* A version 16 track record (149 bytes, before CHORD's BREATH) -> version 17 (150): BREATH 0, as it played.
 * out may not overlap in */
static void tess_v16_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V16);
    out[TESS_PK_TRACK_V16] = 0;
}
/* A version 15 track record (147 bytes, before SUB) -> version 16 (149): RATCH x1 (as it played), CHANCE 100.
 * out may not overlap in */
static void tess_v15_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V15);
    out[TESS_PK_TRACK_V15] = 0;
    out[TESS_PK_TRACK_V15 + 1u] = 100;
}
/* A version 14 track record (146 bytes, before Grids' PART4) -> version 15 (147): the fourth part a tom, as it played.
 * out may not overlap in */
static void tess_v14_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V14);
    out[TESS_PK_TRACK_V14] = 0;
}
/* A version 13 track record (143 bytes, before STEP EVOLVE) -> version 14 (146): STEP EVOLVE's defaults, AMOUNT 0
 * (the steps as written). out may not overlap in */
static void tess_v13_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V13);
    out[TESS_PK_TRACK_V13] = TESS_SV_LOCK0; out[TESS_PK_TRACK_V13 + 1u] = TESS_SV_EVERY0; out[TESS_PK_TRACK_V13 + 2u] = 0;
}
/* A version 12 track record (135 bytes, before Grids' KICK, SNR, HAT, TOMS and Chord's USER) -> version 13 (143):
 * each part all of DENS, no TOMS, as it played; USER POP's chords. out may not overlap in */
static void tess_v12_track(const uint8_t *in, uint8_t *out)
{
    tessera_grids_t g;
    tessera_chord_t c;
    memset(&g, 0, sizeof g);
    memset(&c, 0, sizeof c);
    tess_chord_user_pop(&c);
    memcpy(out, in, TESS_PK_TRACK_V12);
    tess_put_v13(out + TESS_PK_TRACK_V12, &g, &c);
}

/* A version 11 track record (130 bytes, before CHORD) -> version 12 (135): Chord's defaults, its walk from the track's
 * seed (as ROLL would give it). A track of CELLS (cut; its number is CHORD's now) loads as TURING. out may not overlap
 * in */
static void tess_v11_track(const uint8_t *in, uint8_t *out)
{
    tessera_chord_t c;
    memset(&c, 0, sizeof c);
    c.bars = 1;
    gen_chord_fill(&c, tess_get16(in + TESS_PK_TRACK_V1));
    memcpy(out, in, TESS_PK_TRACK_V11);
    if (out[0] == TESS_ENG_RETIRED_CELLS) out[0] = TESS_ENG_TURING;
#if TESS_CELLS
    memset(out + TESS_PK_TRACK_V8 + 3u, 0, 4);           /* (the old CELLS' bytes: 0 for the new; other builds never read them) */
#endif
    tess_put_v12(out + TESS_PK_TRACK_V11, &c);
}

/* A version 10 track record (129 bytes, before CONSTELLATION's LEN and FILL) -> version 11 (130): the whole loop, FILL
 * OFF, as it played. out may not overlap in */
static void tess_v10_track(const uint8_t *in, uint8_t *out)
{
    tessera_constel_t c;
    memset(&c, 0, sizeof c);
    c.len = 16;
    memcpy(out, in, TESS_PK_TRACK_V10);
    tess_put_v11(out + TESS_PK_TRACK_V10, &c);
}

/* A version 9 track record (127 bytes, before QUAD's columns) -> version 10 (129): LINK's track become its bit, RANGE
 * three octaves, the column still (to move every 4 steps). out may not overlap in */
static void tess_v9_track(const uint8_t *in, uint8_t *out)
{
    uint8_t *link = out + TESS_PK_TRACK_V5 + 6u;
    tessera_quad_t q;
    memset(&q, 0, sizeof q);
    memcpy(out, in, TESS_PK_TRACK_V9);
    *link = (uint8_t)(*link >= 1u && *link <= TESSERA_TRACKS ? 1u << (*link - 1u) : 0u);
    tess_put_v10(out + TESS_PK_TRACK_V9, &q, 3u << 2);
}

/* A version 8 track record (120 bytes, before SERIES and CELLS) -> version 9 (127): SERIES' defaults, START from the
 * track's seed (as ROLL would give it); CELLS' 4 bytes 0. out may not overlap in */
static void tess_v8_track(const uint8_t *in, uint8_t *out)
{
    tessera_series_t s;
    memset(&s, 0, sizeof s);
    s.intv = 1;
    gen_series_fill(&s, tess_get16(in + TESS_PK_TRACK_V1));
    memcpy(out, in, TESS_PK_TRACK_V8);
    tess_put_v9(out + TESS_PK_TRACK_V8, &s);
}

/* A version 7 track record (98 bytes, before CONSTELLATION) -> version 8 (120): Constellation's defaults, its sky from
 * the track's seed (as ROLL would give it), the loop empty. out may not overlap in */
static void tess_v7_track(const uint8_t *in, uint8_t *out)
{
    tessera_constel_t c;
    memset(&c, 0, sizeof c);
    c.y = 7; c.dens = 50; c.size = 2;
    gen_constel_fill(&c, tess_get16(in + TESS_PK_TRACK_V1));
    memcpy(out, in, TESS_PK_TRACK_V7);
    tess_put_v8(out + TESS_PK_TRACK_V7, &c);
}

/* A version 6 track record (95 bytes, before NOTE LENGTH) -> version 7 (98): STEP (the GATE, so it plays as it did),
 * FIXED's 1/8, four keys. out may not overlap in */
static void tess_v6_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V6);
    out[TESS_PK_TRACK_V6] = NL_STEP; out[TESS_PK_TRACK_V6 + 1u] = 2; out[TESS_PK_TRACK_V6 + 2u] = NL_KEYS;
}

/* A version 5 track record (88 bytes, before QUAD) -> version 6 (95): Quad's row from the track's seed (as ROLL would
 * give it), forward, every cell, no LINK. out may not overlap in */
static void tess_v5_track(const uint8_t *in, uint8_t *out)
{
    tessera_quad_t q;
    memset(&q, 0, sizeof q);
    q.prob = 100;
    gen_quad_fill(&q, tess_get16(in + TESS_PK_TRACK_V1));
    memcpy(out, in, TESS_PK_TRACK_V5);
    tess_put_v6(out + TESS_PK_TRACK_V5, &q);
}
/* A version 4 track record (80 bytes, before BRANCH, LOGIC, COND, SLOTH, OCHD) -> version 5 (88): TWEAK 2 off, so it
 * plays as it did, SLOTH and OCHD at their own speeds. out may not overlap in */
static void tess_v4_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V4);
    memset(out + TESS_PK_TRACK_V4, 0, TESS_PK_TRACK_V5 - TESS_PK_TRACK_V4);
    out[TESS_PK_TRACK_V4 + 6u] = 50; out[TESS_PK_TRACK_V4 + 7u] = 50;
}
/* A version 3 track record (51 bytes, before BOUNCE, AWAKE, POLY) -> version 4 (80): their settings a fresh track's,
 * Awake's values and Poly's pitches from the track's seed (as ROLL would give them). out may not overlap in */
static void tess_v3_track(const uint8_t *in, uint8_t *out)
{
    tessera_bounce_t b;
    tessera_awake_t a;
    tessera_poly_t p;
    uint32_t sd = tess_get16(in + TESS_PK_TRACK_V1);
    memset(&b, 0, sizeof b);
    memset(&a, 0, sizeof a);
    memset(&p, 0, sizeof p);
    b.speed = 24, b.angle = 37, b.balls = 1;
    a.len_a = 8, a.len_b = 7, a.prob = 100;
    p.div[0] = 4, p.div[1] = 3, p.span = 1;
    gen_awake_fill(&a, sd);
    gen_poly_fill(&p, sd);
    memcpy(out, in, TESS_PK_TRACK_V3);
    tess_put_v4(out + TESS_PK_TRACK_V3, &b, &a, &p);
}
/* A version 2 track record (47 bytes, before GRIDS) -> version 3: Grids' settings a fresh track's (the map's middle,
 * DENSITY 50, no CHAOS) */
static void tess_v2_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V2);
    out[TESS_PK_TRACK_V2] = 128; out[TESS_PK_TRACK_V2 + 1u] = 128;
    out[TESS_PK_TRACK_V2 + 2u] = 50; out[TESS_PK_TRACK_V2 + 3u] = 0;
}
/* A version 1 track record (45 bytes, before SEED) -> version 2: its seed from its own bytes, so the same project
 * always gets the same one; an OFF track 0 (a fresh one when a generator is first used) */
static void tess_v1_track(const uint8_t *in, uint8_t *out)
{
    memcpy(out, in, TESS_PK_TRACK_V1);
    tess_put16(out + TESS_PK_TRACK_V1, in[0] ? tess_seed_of(in, TESS_PK_TRACK_V1) : 0u);
}
uint32_t tessera_pk_bytes(uint32_t ver)
{
    return ver == 22u ? TESSERA_PK_BYTES : ver == 21u ? TESSERA_PK_BYTES_V21 : ver == 20u ? TESSERA_PK_BYTES_V20 : ver == 19u ? TESSERA_PK_BYTES_V19 : ver == 18u ? TESSERA_PK_BYTES_V18 : ver == 17u ? TESSERA_PK_BYTES_V17 : ver == 16u ? TESSERA_PK_BYTES_V16 : ver == 15u ? TESSERA_PK_BYTES_V15 : ver == 14u ? TESSERA_PK_BYTES_V14 : ver == 13u ? TESSERA_PK_BYTES_V13 : ver == 12u ? TESSERA_PK_BYTES_V12 : ver == 11u ? TESSERA_PK_BYTES_V11 : ver == 10u ? TESSERA_PK_BYTES_V10 : ver == 9u ? TESSERA_PK_BYTES_V9 : ver == 8u ? TESSERA_PK_BYTES_V8 : ver == 7u ? TESSERA_PK_BYTES_V7 : ver == 6u ? TESSERA_PK_BYTES_V6 : ver == 5u ? TESSERA_PK_BYTES_V5 : ver == 4u ? TESSERA_PK_BYTES_V4 : ver == 3u ? TESSERA_PK_BYTES_V3 :
           ver == 2u ? TESSERA_PK_BYTES_V2 : ver == 1u ? TESSERA_PK_BYTES_V1 : 0u;
}
/* A track record of version ver (1..22) -> version 22, a version at a time. out may not overlap in */
void tessera_track_up(uint32_t ver, const uint8_t *in, uint8_t *out)
{
    uint8_t v2[TESS_PK_TRACK_V2], v3[TESS_PK_TRACK_V3], v4[TESS_PK_TRACK_V4], v5[TESS_PK_TRACK_V5], v6[TESS_PK_TRACK_V6];
    uint8_t v7[TESS_PK_TRACK_V7], v8[TESS_PK_TRACK_V8], v9[TESS_PK_TRACK_V9], v10[TESS_PK_TRACK_V10];
    uint8_t v11[TESS_PK_TRACK_V11], v12[TESS_PK_TRACK_V12], v13[TESS_PK_TRACK_V13], v14[TESS_PK_TRACK_V14];
    uint8_t v15[TESS_PK_TRACK_V15], v16[TESS_PK_TRACK_V16], v17[TESS_PK_TRACK_V17];
    uint8_t v19[TESS_PK_TRACK_V19], v20[TESS_PK_TRACK_V20], v21[TESS_PK_TRACK_V21];
    if (ver >= 22u) {
        memcpy(out, in, TESS_PK_TRACK);
        return;
    }
    if (ver == 21u) {
        tess_v21_track(in, out);
        return;
    }
    if (ver == 20u) {
        tess_v20_track(in, v21);
        tess_v21_track(v21, out);
        return;
    }
    if (ver == 19u) {
        tess_v19_track(in, v20);
        tess_v20_track(v20, v21);
        tess_v21_track(v21, out);
        return;
    }
    if (ver >= 17u) {
        tess_v17_track(in, v19);
        tess_v19_track(v19, v20);
        tess_v20_track(v20, v21);
        tess_v21_track(v21, out);
        return;
    }
    if (ver <= 1u) { tess_v1_track(in, v2); in = v2; }
    if (ver <= 2u) { tess_v2_track(in, v3); in = v3; }
    if (ver <= 3u) { tess_v3_track(in, v4); in = v4; }
    if (ver <= 4u) { tess_v4_track(in, v5); in = v5; }
    if (ver <= 5u) { tess_v5_track(in, v6); in = v6; }
    if (ver <= 6u) { tess_v6_track(in, v7); in = v7; }
    if (ver <= 7u) { tess_v7_track(in, v8); in = v8; }
    if (ver <= 8u) { tess_v8_track(in, v9); in = v9; }
    if (ver <= 9u) { tess_v9_track(in, v10); in = v10; }
    if (ver <= 10u) { tess_v10_track(in, v11); in = v11; }
    if (ver <= 11u) { tess_v11_track(in, v12); in = v12; }
    if (ver <= 12u) { tess_v12_track(in, v13); in = v13; }
    if (ver <= 13u) { tess_v13_track(in, v14); in = v14; }
    if (ver <= 14u) { tess_v14_track(in, v15); in = v15; }
    if (ver <= 15u) { tess_v15_track(in, v16); in = v16; }
    tess_v16_track(in, v17);
    tess_v17_track(v17, v19);
    tess_v19_track(v19, v20);
    tess_v20_track(v20, v21);
    tess_v21_track(v21, out);
}

/* 1 = loaded; 0 = refused, `tessera` untouched */
#if CORE_TRACKS > 4
/* one track's part of the block (TESS_PK_TRACK bytes), for a .tsp's XTRK (tracks 5..8, project_tsp.c): pack, check
 * (apply 0) or load (apply 1, after tessera_unpack of tracks 1..4) */
void tessera_pack_track(uint8_t *o, uint32_t tr) { tess_pack_track(o, tr); }
int tessera_unpack_track(const uint8_t *in, uint32_t tr, int apply)
{
    return tr < TESSERA_TRACKS && tess_pk_track(in, tr, apply);
}
#endif
int tessera_unpack(const uint8_t *in)
{
    const uint8_t *tail = in + TESS_PK_TRACKS * TESS_PK_TRACK;
    tessera_ensure_init();
    for (uint32_t tr = 0; tr < TESS_PK_TRACKS; tr++)
        if (!tess_pk_track(in + tr * TESS_PK_TRACK, tr, 0)) return 0;
    if (tail[0] > 100u || tail[1] > 100u) return 0;
    tessera_init();                                      /* the playheads and counters: as at power-on */
    for (uint32_t tr = 0; tr < TESS_PK_TRACKS; tr++)
        tess_pk_track(in + tr * TESS_PK_TRACK, tr, 1);
    tessera.en_arc = tail[0];
    tessera.en_rests = tail[1];
    tess_atlas_new = 0;                                  /* (its tracks' ATLAS values are the project's) */
    return 1;
}
/* a block of version ver (an older project's or backup's): as tessera_unpack, each track converted by
 * tessera_track_up; 0 refused (no such version, a range check) */
int tessera_unpack_ver(uint32_t ver, const uint8_t *in)
{
    uint8_t b[TESSERA_PK_BYTES];                        /* (main loop: on the stack) */
    uint32_t n = tessera_pk_bytes(ver) / TESS_PK_TRACKS;   /* (18 .. 22: their 2-byte tail rounds away) */
    if (!n) return 0;
    if (ver == 22u) return tessera_unpack(in);
    for (uint32_t tr = 0; tr < TESS_PK_TRACKS; tr++)
        tessera_track_up(ver, in + tr * n, b + tr * TESS_PK_TRACK);
    b[TESS_PK_TRACKS * TESS_PK_TRACK] = ver >= 18u ? in[TESS_PK_TRACKS * n] : 0u;   /* (before 18: no ENERGY) */
    b[TESS_PK_TRACKS * TESS_PK_TRACK + 1u] = ver >= 18u ? in[TESS_PK_TRACKS * n + 1u] : 0u;
    return tessera_unpack(b);
}
/* the same checks as tessera_unpack_ver, nothing loaded (project.c reads a record before it replaces anything): 1 a
 * block it would load */
int tessera_check(uint32_t ver, const uint8_t *in)
{
    uint8_t b[TESSERA_PK_BYTES];                        /* (main loop: on the stack) */
    uint32_t n = tessera_pk_bytes(ver) / TESS_PK_TRACKS, tr;   /* (18 .. 22: their 2-byte tail rounds away) */
    if (!n) return 0;
    if (ver >= 18u && (in[TESS_PK_TRACKS * n] > 100u || in[TESS_PK_TRACKS * n + 1u] > 100u)) return 0;
    for (tr = 0; tr < TESS_PK_TRACKS; tr++)
        tessera_track_up(ver, in + tr * n, b + tr * TESS_PK_TRACK);
    tessera_ensure_init();
    for (tr = 0; tr < TESS_PK_TRACKS; tr++)
        if (!tess_pk_track(b + tr * TESS_PK_TRACK, tr, 0)) return 0;
    return 1;
}

/* every track back to OFF and its settings to their defaults (a project load starts from this) */
static void cord_reset(void);                           /* (cord.c) */
void tessera_reset(void)
{
    tessera_ensure_init();
    tessera_init();
    cord_reset();                                       /* the cords are the project's too: none */
#if TESS_ARP_X
    for (uint32_t t = 0; t < TESSERA_TRACKS; t++)
        tessera.ar[t].src = TESS_AR_AUTO;               /* (a new project's arp plays by itself; a load sets what was
                                                         * saved, KEYS for a project from before AUTO) */
#endif
#if TESS_DUB
    drop_out = drop_pend = 0;                           /* (DROP and THROW are the performance's, not the project's) */
    dub_throw = dub_throw_fb = 0;
#endif
}

#if TESS_TNAMES
/* the tracks' names (tessera.tname): upper case, the NAME screen's characters (ui_name.c NM_SET: space A..Z 0..9 - . _
 * / # +; others dropped), the spaces at either end dropped, at most TESS_TNAME_LEN; "" unnamed */
static int tess_tname_ch(uint32_t c)
{
    return c == ' ' || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' ||
           c == '/' || c == '#' || c == '+';
}
uint32_t tess_tname(uint32_t tr, char *b)
{
    uint32_t n = 0;
    if (tr < TESSERA_TRACKS)
        while (n < TESS_TNAME_LEN && tessera.tname[tr][n]) b[n] = tessera.tname[tr][n], n++;
    b[n] = 0;
    return n;
}
uint32_t tess_tname_set(uint32_t tr, const char *s)
{
    char b[TESS_TNAME_LEN];
    uint32_t n = 0, c;
    if (tr >= TESSERA_TRACKS) return 1;
    for (; s && (c = (uint8_t)*s) != 0u && n < TESS_TNAME_LEN; s++) {
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        if (tess_tname_ch(c) && (c != ' ' || n)) b[n++] = (char)c;
    }
    while (n && b[n - 1u] == ' ') n--;
    memset(tessera.tname[tr], 0, TESS_TNAME_LEN);
    memcpy(tessera.tname[tr], b, n);
    return 0;
}
#endif

/* voice.c trk_note_on: track t's SOUND OFF (its notes to MIDI OUT and the mods only, no voice) */
static int tess_sound_off(const track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk);
    return tr < TESSERA_TRACKS && tessera.sound_off[tr];
}
#if TESS_KIT_FROM
/* voice.c kit_track: track tr's KIT FROM (0 its own kit, 1..8 that track's) */
static uint32_t tess_kit_from(uint32_t tr) { return tr < TESSERA_TRACKS ? tessera.kit_from[tr] : 0u; }
#endif

/* ------------------------------------------------------------ the UI's view --- */
/* ------------------------------------------------------------ parameters by number (pid.c) --- */
static int32_t tess_clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* the plain settings: a byte a track in tessera (int8 when lo < 0), read as stored; set clamped to lo..hi (hi 0: set
 * by tess_param_set_body's own case) */
#define TPX(o, f) (uint16_t)__builtin_offsetof(tessera_state_t, f)
static const struct { uint8_t x; uint16_t off; int8_t lo; uint8_t hi; } TESS_PX[] = {
    {TX_MODE, TPX(o, mode), 0, 0},
    {TX_TW_HOLD, TPX(o, follow_hold), 0, 0},
    {TX_TW_FHOW, TPX(o, follow_how), 0, 0},
    {TX_TW_FRHY, TPX(o, follow_rhy), 0, TESS_FR_COUNT - 1},
    {TX_PAT_GEN, TPX(o, pat_gen), 0, 0},
    {TX_MIDI_DMAP, TPX(o, midi_dmap), 0, TESS_DM_COUNT - 1},
    {TX_SV_LOCK, TPX(o, sv_lock), 0, 100},
    {TX_SV_EVERY, TPX(o, sv_every), 0, 0},
    {TX_SV_AMOUNT, TPX(o, sv_amount), 0, 100},
    {TX_SV_HOW, TPX(o, sv_how), 0, 0},
    {TX_SUB_RATCH, TPX(o, sub_ratch), 0, SUB_HITS_MAX - 1},
    {TX_SUB_CHANCE, TPX(o, sub_chance), 0, 100},
    {TX_SUB_SHAPE, TPX(o, sub_shape), 0, SUB_SHAPES - 1},
    {TX_SUB_HUMAN, TPX(o, sub_human), 0, 0},
    {TX_SUB_SPLIT, TPX(o, sub_split), 0, 100},
    {TX_SUB_SPLIT_HOW, TPX(o, sub_split_how), 0, TESS_SPLIT_HOWS - 1},
    {TX_ACC_MODE, TPX(o, acc_mode), 0, TESS_ACC_MODES - 1},
    {TX_MIDI_CH, TPX(o, midi_ch), 0, 0},
    {TX_MIDI_TR, TPX(o, midi_tr), -TESS_MIDI_TR, TESS_MIDI_TR},
    {TX_SOUND, TPX(o, sound_off), 0, 1},
    {TX_FC_SKIP, TPX(o, fc_skip), 0, 100},
    {TX_ET_ROLE, TPX(o, et_role), 0, ET_ROLES - 1},
    {TX_ET_ORDER, TPX(o, et_order), 0, 0},
    {TX_SD_SOURCE, TPX(o, sd_src), 0, 0},
    {TX_SD_KEEP, TPX(o, sd_keep), 0, 0},
    {TX_SD_GRAVITY, TPX(o, sd_grav), 0, 100},
    {TX_FM_DEVELOP, TPX(o, fm_dev), 0, 100},
    {TX_CH_BREATH, TPX(o, ch_breath), 0, 100},
    {TX_CH_STRUM, TPX(o, ch_strum), 0, TESS_STRUM_MS},
    {TX_CH_SDIR, TPX(o, ch_sdir), 0, TESS_STR_DIRS - 1},
    {TX_CH_WHEN, TPX(o, ch_when), 0, TESS_CW_N - 1},
    {TX_CH_BY, TPX(o, ch_by), 0, TESS_CB_N - 1},
    {TX_EN_DEPTH, TPX(o, en_depth), 0, 100},
    {TX_ORG_SPEED, TPX(o, org_speed), 0, 100},
    {TX_ORG_RATE, TPX(o, org_rate), 0, 100},
    {TX_NL_MODE, TPX(o, nl_mode), 0, 0},
    {TX_NL_LEN, TPX(o, nl_len), 0, 0},
    {TX_NL_KEYS, TPX(o, nl_keys), 0, 0},
};
#undef TPX
static int tess_px(uint32_t x)                         /* x's row in TESS_PX, -1 none */
{
    for (uint32_t i = 0; i < sizeof TESS_PX / sizeof TESS_PX[0]; i++)
        if (TESS_PX[i].x == x) return (int)i;
    return -1;
}

#if TESS_DLANES
/* a drum lane's fields at most, NOTE .. COND (tess_dlane_t; NUDGE signed: TESS_DL_MS); project_tsp.c reads by it too */
static const uint8_t TESS_DL_HI[TX_DL_NUDGE - TX_DL_NOTE] = {127, 16, 64, 10, 64, 63, 100, 8, SC_COUNT - 1u};
#endif
int32_t tessera_param_get(uint32_t tr, uint32_t x)
{
    const tessera_evolve_t *ev;
    int i;
    if (tr >= TESSERA_TRACKS) return 0;
    if ((i = tess_px(x)) >= 0) {
        const uint8_t *b = (const uint8_t *)&tessera + TESS_PX[i].off + tr;
        return TESS_PX[i].lo < 0 ? (int32_t)(int8_t)*b : (int32_t)*b;
    }
    ev = &tessera.evolve[tr];
    switch (x) {
    case TX_TUR_LEN: return tessera.turing[tr].len;
    case TX_TUR_PROB: return tessera.turing[tr].prob;
    case TX_TUR_SPAN: return tessera.turing[tr].oct_span;
    case TX_EUC_STEPS: return tessera.euclid[tr].steps;
    case TX_EUC_PULSES: return tessera.euclid[tr].pulses;
    case TX_EUC_ROT: return tessera.euclid[tr].rot;
    case TX_MKV_LEAP: return tessera.markov[tr].tension;
    case TX_MKV_DENS: return tessera.markov[tr].density < 5u ? 100 : tessera.markov[tr].density;   /* (0 = 100) */
    case TX_MKV_SPAN: return tessera.markov[tr].oct_span;
    case TX_MRP_POS: return tessera.morph[tr].morph_pos;
    case TX_MRP_SNPA: return (tessera.morph[tr].step_idx >> 4) & 7u;
    case TX_MRP_SNPB: return tessera.morph[tr].oct_span & 7u;
    case TX_EV_LOCK:
        if (tessera.mode[tr] == TESS_ENG_GRIDS) return 100 - tessera.grids[tr].chaos;
        return tessera.mode[tr] == TESS_ENG_TURING ? 100 - tessera.turing[tr].prob : ev->lock;
    case TX_EV_EVERY: return ev->every;
    case TX_EV_AMOUNT: return ev->amount;
    case TX_EV_SEED: return tessera.roll[tr] ? tessera.roll[tr] : tessera.seed[tr];   /* (ROLL's, while it waits) */
    case TX_FM_FORM: return ev->form;
    case TX_FM_CONTRAST: return ev->contrast;
    case TX_FM_FLOURISH: return ev->flourish;
    case TX_TW_SHIFT: return ev->shift;
    case TX_TW_DROP: return ev->drop;
    case TX_TW_HUMAN: return ev->human;
    case TX_TW_FOLLOW: return ev->follow;
    case TX_GRD_X: return tessera.grids[tr].x;
    case TX_GRD_Y: return tessera.grids[tr].y;
    case TX_GRD_DENS: return tessera.grids[tr].dens;
    case TX_GRD_KICK: case TX_GRD_SNR: case TX_GRD_HAT: return 100 - tessera.grids[tr].thin[x - TX_GRD_KICK];
    case TX_GRD_TOMS: return tessera.grids[tr].toms;
    case TX_CH_ULEN: return gen_chord_ulen(&tessera.chord[tr]);
    case TX_GRD_PART4: return tessera.grids[tr].part4;
#if TESS_ATLAS_BANKS
    case TX_GRD_BANK: return tessera.grids[tr].bank;
#endif
#if TESS_FLOURISH
    case TX_FL_WHERE: return tessera.fl_where[tr];
    case TX_FL_WHAT: return tessera.fl_what[tr];
    case TX_FL_HEAT: return tessera.fl_heat[tr];
#endif
#if TESS_KIT_FROM
    case TX_KIT_FROM: return tessera.kit_from[tr];
#endif
#if TESS_GEN_FIT
    case TX_GN_LANE: return tessera.gn_lane[tr];
    case TX_GN_RANGE: return tessera.gn_range[tr];
#endif
#if TESS_CH_NOTES
    case TX_CH_OFS1: case TX_CH_OFS2: case TX_CH_OFS3: case TX_CH_OFS4: return tessera.ch_ofs[tr][x - TX_CH_OFS1];
    case TX_CH_ODEG: return tessera.ch_odeg[tr];
    case TX_CH_SLEN: return tessera.ch_slen[tr] ? tessera.ch_slen[tr] : (int32_t)TESS_CH_SDEF;
#endif
#if TESS_MIDI_FX                                        /* (Cosmati, the Daisy: an EXT track's routing) */
    case TX_CH_SPREAD: return tessera.ch_spread[tr];
    case TX_CH_BASS: return tessera.ch_bass[tr];
    case TX_CH_BASSCH: return tessera.ch_bassch[tr];
    case TX_CH_RR: return tessera.ch_rr[tr];
    case TX_CH_RRN: return tessera.ch_rrn[tr] ? tessera.ch_rrn[tr] : (int32_t)TESS_RR_DEF;
    case TX_RT_SPHI: return 127 - (int32_t)tessera.rt[tr].sp_hi;
    case TX_RT_PORT: case TX_RT_SPLO: case TX_RT_SPCH: case TX_RT_VLAT: case TX_RT_VLCH: case TX_RT_PROG:
    case TX_RT_BANKM: case TX_RT_BANKL: case TX_RT_PROGA: case TX_RT_PROGB: case TX_RT_PROGC:
        return (&tessera.rt[tr].port)[x - TX_RT_PORT];
    case TX_MD_ACC: case TX_MD_SLIDE: return tessera.md_cc[tr][x - TX_MD_ACC];
    case TX_MD_FINE: return tessera.md_fine[tr];
    case TX_MD_GATE: return tessera.md_gate[tr];
#endif
#if TESS_DLANES
    case TX_DL_NOTE: case TX_DL_CH: case TX_DL_LEN: case TX_DL_DIV: case TX_DL_EUCL: case TX_DL_ROT: case TX_DL_CHANCE:
    case TX_DL_RATCH: case TX_DL_COND: case TX_DL_NUDGE: {   /* (the lane picked: drum_lanes.c) */
        const tess_dlane_t *d = &tessera.dl[tr][tessera.dl_sel[tr] % TESS_DL_N];
#if TESSERA_MIDI_ONLY
        if (tessera.dl_sel[tr] >= TESS_DL_N) {          /* (X1..X4: NOTE, CH; the rest none) */
            const tess_dxpad_t *p = &tessera.dx[tr][(tessera.dl_sel[tr] - TESS_DL_N) % TESS_DX_N];
            return x == TX_DL_NOTE ? p->note : x == TX_DL_CH ? p->ch : x == TX_DL_CHANCE ? 100 : 0;
        }
#endif
        return x == TX_DL_CHANCE ? 100 - (int32_t)d->skip : x == TX_DL_NUDGE ? d->nudge : (int32_t)(&d->note)[x - TX_DL_NOTE];
    }
#endif
#if TESSERA_MIDI_ONLY
    case TX_ET_CELLA: case TX_ET_CELLB: case TX_ET_CELLC: return tessera.et_grid[x - TX_ET_CELLA] >> (2u * tr) & 3u;
    case TX_TPL: return tpl_track(tr);
#endif
#if TESS_ARP_X
    case TX_AR_FAST: case TX_AR_OCTM: case TX_AR_RESTART: case TX_AR_SRC: case TX_AR_LEN:
        return (&tessera.ar[tr].fast)[x - TX_AR_FAST];
    case TX_AR_STEP: return tessera.ar_sel[tr] % TESS_AS_N + 1;
#endif
#if TESSERA_MIDI_ONLY
    case TX_CR_OUT: return tessera.cr_sel % TESS_CR_OUTS + 1;   /* (crow's: the project's, whichever track) */
    case TX_CR_MODE: case TX_CR_SRC: case TX_CR_SLEW: case TX_CR_RANGE:
        return (&tessera.crow.o[tessera.cr_sel % TESS_CR_OUTS].mode)[x - TX_CR_MODE];
    case TX_CR_TR: return tessera.crow.o[tessera.cr_sel % TESS_CR_OUTS].tr;
    case TX_CR_REF: return 60 + tessera.crow.ref;
    case TX_CR_IN1: case TX_CR_IN2: return tessera.crow.in[x - TX_CR_IN1];
    case TX_II: return tessera.ii.to[tr];               /* (crow ii: the track's; NOTES the project's) */
    case TX_II_NOTES: return tessera.ii.pluck;
#endif
#if TESS_MIDI_FX
    case TX_SC_A: return tessera.sc_a % TESS_SC_N + 1;
    case TX_SC_B: return (tessera.sc_b ^ 1u) % TESS_SC_N + 1;
    case TX_SC_X: return tessera.sc_x;
#endif
#if TESSERA_TRACKS > 4
    case TX_ET_THROW: return tessera.et_throw;
    case TX_MV_AMOUNT: return tessera.mv_amount;
    case TX_MV_STYLE: return tessera.mv_style;
#endif
#if TESS_MIDI_FX && TESS_LFORM
    case TX_SC_FOLLOW: return tessera.lf[LF_SCF];
#endif
#if TESSERA_MIDI_ONLY
    case TX_ET_FCC: return tessera.lf[LF_FCC];
#endif
#if TESSERA_MIDI_ONLY
    case TX_DX_IN: return tessera.dl_sel[tr] >= TESS_DL_N ? tessera.dx[tr][(tessera.dl_sel[tr] - TESS_DL_N) % TESS_DX_N].in : 0;
#endif
#if TESS_ARP_X
    case TX_AR_NOTE: return tessera.ar[tr].note[tessera.ar_sel[tr] % TESS_AS_N];
    case TX_AR_RATCH: case TX_AR_ACC: case TX_AR_GATE: {   /* (the step picked: its fl, tessera.h TESS_AS_*) */
        uint32_t f = tessera.ar[tr].fl[tessera.ar_sel[tr] % TESS_AS_N];
        return x == TX_AR_RATCH ? (int32_t)(f & TESS_AS_RAT) : x == TX_AR_ACC ? (int32_t)(f >> 2 & 1u) : (int32_t)(f >> TESS_AS_GSH & 7u);
    }
#endif
    case TX_ACC_LIMIT: return tessera.acc_limit[tr] ? tessera.acc_limit[tr] : (int32_t)TESS_ACC_LIMIT_DEF;
    case TX_FC_FORM: return tessera.fc_form;            /* (form chaining's: the project's, whichever track) */
    case TX_FC_PHRASE: return tessera.fc_phrase;
    case TX_FC_WANDER: return tessera.fc_wander;
    case TX_FC_REP1: case TX_FC_REP2: case TX_FC_REP3: case TX_FC_REP4: return tessera.fc_rep[x - TX_FC_REP1];
    case TX_FC_FOLLOW:                                  /* (0 FOLLOW, 1 OWN; not set: OWN where its own FORM is on) */
        return tessera.fc_follow[tr] ? tessera.fc_follow[tr] - 1 : ev->form ? 1 : 0;
    case TX_ET_AMOUNT: return tessera.et_amount;        /* (Entries': the project's, whichever track) */
    case TX_ET_DWELL: return tessera.et_dwell;
    case TX_ET_STYLE: return tessera.et_style;
    case TX_ET_FADE: return tessera.et_fade;
    case TX_SEQ_DIR: return pattern_dir[tr][trk[tr].pattern % NPAT];
    case TX_PL_LENGTH: return tessera.pl_length;        /* (the planner's: the project's, whichever track) */
    case TX_PL_SHAPE: return tessera.pl_shape;
    case TX_PL_PEAK: return tessera.pl_peak;
    case TX_PL_COUNT: return tessera.pl_count;
    case TX_PL_END: return tessera.pl_end;
    case TX_PL_USER1: case TX_PL_USER2: case TX_PL_USER3: case TX_PL_USER4:
    case TX_PL_USER5: case TX_PL_USER6: case TX_PL_USER7: case TX_PL_USER8: return tessera.pl_user[x - TX_PL_USER1];
    case TX_MACRO1: case TX_MACRO2: case TX_MACRO3: case TX_MACRO4: return tessera.macro[x - TX_MACRO1];   /* (the project's) */
    case TX_BUSA_MODE: case TX_BUSA_LAG: case TX_BUSB_MODE: case TX_BUSB_LAG: return (int32_t)cord_bus_get(x - TX_BUSA_MODE);
#if TESS_BUS_CD
    case TX_BUSC_MODE: case TX_BUSC_LAG: case TX_BUSD_MODE: case TX_BUSD_LAG: return (int32_t)cord_bus_get(4u + x - TX_BUSC_MODE);
#endif
    case TX_MOD_DEPTH: return (int32_t)cord_mdepth_get();   /* (the project's) */
    case TX_FC_KEYB: case TX_FC_KEYC: return tessera.fc_key[x - TX_FC_KEYB];   /* (the project's) */
    case TX_KEY_LINK: return tessera.key_link;          /* (the project's, whichever track) */
    case TX_QNT_LINK: return !tessera.qnt_own;
    case TX_SECTION_PC: return tessera.sec_pc >> tr & 1u;
    case TX_TUNE: return tune_sel;                      /* (the project's, whichever track) */
    case TX_EN_ARC: return tessera.en_arc;              /* (the project's, whichever track) */
    case TX_EN_RESTS: return tessera.en_rests;
    case TX_EN_LEVEL: return tessera.en_level;
    case TX_AN_VARY: return tessera.answer[tr].vary;
    case TX_AN_ECHO: return tessera.answer[tr].echo;
    case TX_AN_FADE: return tessera.answer[tr].fade;
    case TX_AN_ORDER: return tessera.answer[tr].order;
    case TX_AN_SHIFT: return tessera.answer[tr].shift;
    case TX_AN_SPACE: return tessera.answer[tr].space;
    case TX_AN_LEN: return tessera.answer[tr].len;
    case TX_AN_CHORD: return tessera.answer[tr].chord;
    case TX_AN_MODE: return tessera.answer[tr].mode;
    case TX_AN_TIME: return tessera.answer[tr].time;
    case TX_AN_BREAK: return tessera.answer[tr].brk;
    case TX_BNC_SPEED: return tessera.bounce[tr].speed;
    case TX_BNC_ANGLE: return tessera.bounce[tr].angle;
    case TX_BNC_BALLS: return tessera.bounce[tr].balls;
    case TX_AWK_LENA: return tessera.awake[tr].len_a;
    case TX_AWK_LENB: return tessera.awake[tr].len_b;
    case TX_AWK_PROB: return tessera.awake[tr].prob;
    case TX_POL_DIV1: case TX_POL_DIV2: case TX_POL_DIV3: case TX_POL_DIV4: return tessera.poly[tr].div[x - TX_POL_DIV1];
    case TX_POL_SPAN: return tessera.poly[tr].span;
    case TX_TW_BRANCH: return ev->branch;
    case TX_TW_BR_TO: return ev->br_to;
    case TX_TW_BR_MODE: return ev->br_mode;
    case TX_TW_LOGIC: return ev->logic;
    case TX_TW_LG_WITH: return ev->lg_with;
    case TX_TW_COND: return ev->cond;
    case TX_QD_DIR: return tessera.quad[tr].dir;
    case TX_QD_PROB: return tessera.quad[tr].prob;
    case TX_QD_LINK: return tessera.quad[tr].link;
    case TX_QD_RANGE: return tessera.quad[tr].range;
    case TX_QD_MOVE1: case TX_QD_MOVE2: case TX_QD_MOVE3: case TX_QD_MOVE4: return tessera.qcol[x - TX_QD_MOVE1] & 3u;
    case TX_QD_EVERY1: case TX_QD_EVERY2: case TX_QD_EVERY3: case TX_QD_EVERY4: return tessera.qcol[x - TX_QD_EVERY1] >> 2;
    case TX_CS_Y: return tessera.constel[tr].y;
    case TX_CS_DENS: return tessera.constel[tr].dens;
    case TX_CS_SIZE: return tessera.constel[tr].size;
    case TX_CS_AUTO: return tessera.constel[tr].autop;
    case TX_CS_LEN: return tessera.constel[tr].len;
    case TX_CS_FILL: return tessera.constel[tr].fill;
#if GEN_CS_PLANET
    case TX_CS_PLANET: return tessera.constel[tr].planet;
#endif
#if TESSERA_MIDI_ONLY
    case TX_PC_STEPS: return tessera.pcs[tr].steps ? tessera.pcs[tr].steps - 1 : 0;   /* (OFF, 2..8 as 0, 1..7) */
    case TX_PC_EVERY: return tessera.pcs[tr].every + 1;
#endif
    case TX_SR_START: return tessera.series[tr].start;
    case TX_SR_INTV: return tessera.series[tr].intv;
    case TX_SR_LOOP: return tessera.series[tr].loop;
    case TX_CH_PROG: return tessera.chord[tr].prog;
    case TX_CH_BARS: return tessera.chord[tr].bars;
    case TX_CH_HIT: return tessera.chord[tr].hit;
    case TX_CH_OCT: return tessera.chord[tr].oct;
#if TESS_CH_RHY
    case TX_CH_START: return tessera.chord[tr].rot;
    case TX_CH_RHY: return tessera.chord[tr].rhy;
#endif
    }
    return 0;
}

/* the knobs' edits (tess_knob_body and the page bodies), by value instead of by a turn, on any track; a generator's
 * settings apply whatever its MODE, as a project load sets them */
static void tess_param_set_body(uint32_t tr, uint32_t x, int32_t v)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    tessera_euclid_t *euc = &tessera.euclid[tr];
    tessera_morph_t *m = &tessera.morph[tr];
    uint32_t eng = 0;
    int i = tess_px(x);
#if TESSERA_TRACKS > 4
    if (x == TX_ET_ROLE && tr < 4u && v > ET_ANCHOR)   /* (TURNS is a track 5..8's: tracks 1..4 stop at ANCHOR, as */
        v = ET_ANCHOR;                                  /* their roles' part, TSP_ENTRY, reads them; it refused 6) */
#endif
    if (i >= 0 && TESS_PX[i].hi) {
        ((uint8_t *)&tessera)[TESS_PX[i].off + tr] = (uint8_t)tess_clampi(v, TESS_PX[i].lo, TESS_PX[i].hi);
        return;
    }
    switch (x) {
    case TX_MODE:
        v = tess_clampi(v, 0, TESS_ENG_COUNT - 1);
        if ((uint8_t)v == tessera.mode[tr]) return;
        nl_stop(&trk[tr]);
        seq_release(&trk[tr]);
        tessera.active_gate[tr] = 0;
        tessera.mode[tr] = (uint8_t)v;
        if (v != TESS_ENG_OFF) tess_seed_fresh(tr);
        if (v == TESS_ENG_GRIDS) tess_atlas_fresh(tr);
        if (tess_has_form(tr)) tess_form_restart(tr);
        tess_rearm(tr);
        answer_restart(tr);
        tess_join_due |= (uint8_t)(1u << tr);
        return;
    case TX_TUR_LEN:
        tessera.turing[tr].len = (uint8_t)tess_clampi(v, 2, 16);
        if (tessera.turing[tr].step_idx >= tessera.turing[tr].len) tessera.turing[tr].step_idx = 0;
        eng = TESS_ENG_TURING; break;
    case TX_TUR_PROB: tessera.turing[tr].prob = (uint8_t)tess_clampi(v, 0, 100); eng = TESS_ENG_TURING; break;
    case TX_TUR_SPAN: tessera.turing[tr].oct_span = (uint8_t)tess_clampi(v, 1, 3); eng = TESS_ENG_TURING; break;
    case TX_EUC_STEPS:
        euc->steps = (uint8_t)tess_clampi(v, 1, 32);
        if (euc->pulses > euc->steps) euc->pulses = euc->steps;
        if (euc->rot >= euc->steps) euc->rot = euc->steps > 1 ? (euc->steps - 1) : 0;
        eng = TESS_ENG_EUCLID; break;
    case TX_EUC_PULSES: euc->pulses = (uint8_t)tess_clampi(v, 0, euc->steps); eng = TESS_ENG_EUCLID; break;
    case TX_EUC_ROT: euc->rot = (uint8_t)tess_clampi(v, 0, euc->steps > 1 ? euc->steps - 1 : 0); eng = TESS_ENG_EUCLID; break;
    case TX_MKV_LEAP: tessera.markov[tr].tension = (uint8_t)tess_clampi(v, 0, 100); eng = TESS_ENG_MARKOV; break;
    case TX_MKV_DENS: tessera.markov[tr].density = (uint8_t)tess_clampi(v, 5, 100); eng = TESS_ENG_MARKOV; break;
    case TX_MKV_SPAN: tessera.markov[tr].oct_span = (uint8_t)tess_clampi(v, 1, 3); eng = TESS_ENG_MARKOV; break;
    case TX_MRP_POS: m->morph_pos = (uint8_t)tess_clampi(v, 0, 127); eng = TESS_ENG_MORPH; break;
    case TX_MRP_SNPA:
        v = tess_clampi(v, 0, 7);
        m->step_idx = (uint8_t)((m->step_idx & 0x0Fu) | ((uint32_t)v << 4));
        m->snap_a = GEN_MORPH_PRESETS[v];
        eng = TESS_ENG_MORPH; break;
    case TX_MRP_SNPB:
        v = tess_clampi(v, 0, 7);
        m->oct_span = (uint8_t)v;
        m->snap_b = GEN_MORPH_PRESETS[v];
        eng = TESS_ENG_MORPH; break;
    case TX_EV_LOCK:
        v = tess_clampi(v, 0, 100);
        if (tessera.mode[tr] == TESS_ENG_TURING) {
            tessera.turing[tr].prob = (uint8_t)(100 - v);   /* (Turing's LOCK is its PROB turned round) */
        } else if (tessera.mode[tr] == TESS_ENG_GRIDS) {
            tessera.grids[tr].chaos = (uint8_t)(100 - v);   /* (Grids': its CHAOS turned round) */
        } else if (tessera_lock_get(tr) >= 0 || tessera.mode[tr] == TESS_ENG_OFF) {   /* (the others have no LOCK) */
            uint8_t was = ev->lock;
            ev->lock = (uint8_t)v;
            if (!was && ev->lock) tess_lock_up(tr);
        }
        return;
    case TX_EV_EVERY: ev->every = (uint8_t)tess_clampi(v, 0, 5); ev->bar_cnt = 0; return;
    case TX_EV_AMOUNT: ev->amount = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_EV_SEED:
        tess_seed_fresh(tr);
        v = tess_clampi(v, 1, (int32_t)TESS_SEED_MAX);
        tessera.roll[tr] = (uint32_t)v == tessera.seed[tr] ? 0u : (uint16_t)v;   /* (as ROLL: on the bar line) */
        if (!song.playing) tess_roll_apply(tr);
        return;
    case TX_FM_FORM:
        v = tess_clampi(v, 0, 6);
        if ((uint8_t)v == ev->form) return;
        ev->form = (uint8_t)v;
        if (v && !ev->every) ev->every = 3;
        tess_form_restart(tr);
        return;
    case TX_FM_CONTRAST: ev->contrast = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_FM_FLOURISH: ev->flourish = (int8_t)tess_clampi(v, -12, 12); return;
    case TX_TW_SHIFT: ev->shift = (int8_t)tess_clampi(v, -24, 24); return;
    case TX_TW_DROP: ev->drop = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_TW_HUMAN: ev->human = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_TW_FOLLOW:
        v = tess_clampi(v, 0, TESSERA_TRACKS);
        ev->follow = (uint8_t)(v == (int32_t)tr + 1 ? 0 : v);   /* (not itself) */
        tessera.hold_mem[tr] = 0;
        tessera.f_anchor[tr] = 0;
        return;
    case TX_TW_HOLD:
        v = tess_clampi(v, 0, TESSERA_TRACKS);
        tessera.follow_hold[tr] = (uint8_t)(v == (int32_t)tr + 1 ? 0 : v);   /* (not itself) */
        tessera.hold_mem[tr] = 0;
        return;
    case TX_TW_FHOW:
        tessera.follow_how[tr] = (uint8_t)tess_clampi(v, 0, TESS_FH_COUNT - 1);
        tessera.f_anchor[tr] = 0;                               /* (CONTRA: mirrored around the next note) */
        return;
    case TX_PAT_GEN:                                   /* (turned on: every pattern gets the settings as they are) */
        v = tess_clampi(v, 0, 1);
        if (v && !tessera.pat_gen[tr]) pg_fill(tr);
        tessera.pat_gen[tr] = (uint8_t)v;
        return;
    case TX_GRD_X: tessera.grids[tr].x = (uint8_t)tess_clampi(v, 0, 255); eng = TESS_ENG_GRIDS; break;
    case TX_GRD_Y: tessera.grids[tr].y = (uint8_t)tess_clampi(v, 0, 255); eng = TESS_ENG_GRIDS; break;
    case TX_GRD_DENS: tessera.grids[tr].dens = (uint8_t)tess_clampi(v, 0, 100); eng = TESS_ENG_GRIDS; break;
    case TX_GRD_KICK: case TX_GRD_SNR: case TX_GRD_HAT:
        tessera.grids[tr].thin[x - TX_GRD_KICK] = (uint8_t)(100 - tess_clampi(v, 0, 100)); eng = TESS_ENG_GRIDS; break;
    case TX_GRD_TOMS: tessera.grids[tr].toms = (uint8_t)tess_clampi(v, 0, 100); eng = TESS_ENG_GRIDS; break;
    case TX_CH_ULEN: tessera.chord[tr].ulen = (uint8_t)tess_clampi(v, 1, GEN_CH_USER_N); return;
    case TX_SV_EVERY: tessera.sv_every[tr] = (uint8_t)tess_clampi(v, 0, 5); tess_sv.steps[tr] = 0; return;
    case TX_SV_HOW:                                     /* (another HOW: the changes back to as written) */
        v = tess_clampi(v, 0, TESS_SV_HOWS - 1);
        if (v != tessera.sv_how[tr]) tessera_step_clear(tr);
        tessera.sv_how[tr] = (uint8_t)v;
        return;
    case TX_GRD_PART4: tessera.grids[tr].part4 = (uint8_t)tess_clampi(v, 0, GEN_GRIDS_P4_N - 1); return;
#if TESS_ATLAS_BANKS
    case TX_GRD_BANK: tessera.grids[tr].bank = (uint8_t)tess_clampi(v, 0, GEN_AB_N - 1); return;
#endif
#if TESS_FLOURISH
    case TX_FL_WHERE: tessera.fl_where[tr] = (uint8_t)tess_clampi(v, 0, 3); return;
    case TX_FL_WHAT: tessera.fl_what[tr] = (uint8_t)tess_clampi(v, 0, FL_WHATS - 1); return;
    case TX_FL_HEAT: tessera.fl_heat[tr] = (uint8_t)tess_clampi(v, 0, 2); return;
#endif
#if TESS_KIT_FROM
    case TX_KIT_FROM: v = tess_clampi(v, 0, (int32_t)TESSERA_TRACKS); tessera.kit_from[tr] = (uint8_t)(v == (int32_t)tr + 1 ? 0 : v); return;
#endif
#if TESS_GEN_FIT
    case TX_GN_LANE: tessera.gn_lane[tr] = (uint8_t)tess_clampi(v, 0, (int32_t)TESS_GN_LANES); return;
    case TX_GN_RANGE: tessera.gn_range[tr] = (uint8_t)tess_clampi(v, 0, (int32_t)TESS_GN_RANGE); return;
#endif
#if TESS_CH_NOTES
    case TX_CH_OFS1: case TX_CH_OFS2: case TX_CH_OFS3: case TX_CH_OFS4:
        tessera.ch_ofs[tr][x - TX_CH_OFS1] = (int8_t)tess_clampi(v, -12, 12); return;
    case TX_CH_ODEG: tessera.ch_odeg[tr] = (uint8_t)tess_clampi(v, 0, 1); return;
    case TX_CH_SLEN: tessera.ch_slen[tr] = (uint8_t)tess_clampi(v, 1, TESS_CH_SLEN); return;
#endif
#if TESS_MIDI_FX                                        /* (Cosmati, the Daisy: an EXT track's routing) */
    case TX_CH_SPREAD: tessera.ch_spread[tr] = (uint8_t)tess_clampi(v, 0, 3); return;
    case TX_CH_BASS: tessera.ch_bass[tr] = (uint8_t)tess_clampi(v, 0, 2); return;
    case TX_CH_BASSCH: tessera.ch_bassch[tr] = (uint8_t)tess_clampi(v, 0, 16); return;
    case TX_CH_RR: tessera.ch_rr[tr] = (uint8_t)tess_clampi(v, 0, TESS_RR_ROUND); return;
    case TX_CH_RRN: tessera.ch_rrn[tr] = (uint8_t)tess_clampi(v, 2, 8); return;
    case TX_RT_SPHI: tessera.rt[tr].sp_hi = (uint8_t)(127 - tess_clampi(v, 0, 127)); return;
    case TX_RT_PORT: case TX_RT_SPLO: case TX_RT_SPCH: case TX_RT_VLAT: case TX_RT_VLCH: case TX_RT_PROG:
    case TX_RT_BANKM: case TX_RT_BANKL: case TX_RT_PROGA: case TX_RT_PROGB: case TX_RT_PROGC: {
        static const uint8_t HI[12] = {TESS_RT_PORTS, 127, 127, 16, TESS_RT_GEN, 16, 128, 128, 128, 128, 128, 128};
        (&tessera.rt[tr].port)[x - TX_RT_PORT] = (uint8_t)tess_clampi(v, 0, HI[x - TX_RT_PORT]);
        return;
    }
    case TX_MD_ACC: case TX_MD_SLIDE: tessera.md_cc[tr][x - TX_MD_ACC] = (uint8_t)tess_clampi(v, 0, 119); return;
    case TX_MD_FINE: tessera.md_fine[tr] = (int8_t)tess_clampi(v, -50, 50); return;
    case TX_MD_GATE: tessera.md_gate[tr] = (uint8_t)tess_clampi(v, 0, 2); return;
#endif
#if TESS_DLANES
    case TX_DL_NOTE: case TX_DL_CH: case TX_DL_LEN: case TX_DL_DIV: case TX_DL_EUCL: case TX_DL_ROT: case TX_DL_CHANCE:
    case TX_DL_RATCH: case TX_DL_COND: case TX_DL_NUDGE: {
        tess_dlane_t *d = &tessera.dl[tr][tessera.dl_sel[tr] % TESS_DL_N];
#if TESSERA_MIDI_ONLY
        if (tessera.dl_sel[tr] >= TESS_DL_N) {
            tess_dxpad_t *p = &tessera.dx[tr][(tessera.dl_sel[tr] - TESS_DL_N) % TESS_DX_N];
            if (x == TX_DL_NOTE) p->note = (uint8_t)tess_clampi(v, 0, 127);
            else if (x == TX_DL_CH) p->ch = (uint8_t)tess_clampi(v, 0, 16);
            return;
        }
#endif
        if (x == TX_DL_NUDGE) d->nudge = (int8_t)tess_clampi(v, -TESS_DL_MS, TESS_DL_MS);
        else if (x == TX_DL_CHANCE) d->skip = (uint8_t)(100 - tess_clampi(v, 0, 100));
        else (&d->note)[x - TX_DL_NOTE] = (uint8_t)tess_clampi(v, 0, TESS_DL_HI[x - TX_DL_NOTE]);
        return;
    }
#endif
#if TESSERA_MIDI_ONLY
    case TX_TPL: tpl_track_set(tr, (uint32_t)tess_clampi(v, 0, 8)); return;   /* (tpl.c) */
    case TX_ET_CELLA: case TX_ET_CELLB: case TX_ET_CELLC: {   /* (ENTRIES' grid: two bits a track, AUTO..FADE) */
        uint32_t s = x - TX_ET_CELLA, sh = 2u * tr;
        tessera.et_grid[s] = (uint16_t)((tessera.et_grid[s] & ~(3u << sh)) | (uint32_t)tess_clampi(v, 0, 3) << sh);
        return;
    }
#endif
#if TESS_ARP_X
    case TX_AR_FAST: case TX_AR_OCTM: case TX_AR_RESTART: case TX_AR_SRC: case TX_AR_LEN: {
        static const uint8_t HI[5] = {TESS_AF_N, TESS_AO_EACH, TESS_AR_BAR, TESS_AR_AUTO, TESS_AS_N};
        (&tessera.ar[tr].fast)[x - TX_AR_FAST] = (uint8_t)tess_clampi(v, 0, HI[x - TX_AR_FAST]);
        return;
    }
    case TX_AR_STEP: tessera.ar_sel[tr] = (uint8_t)(tess_clampi(v, 1, TESS_AS_N) - 1); return;
#endif
#if TESSERA_MIDI_ONLY
    case TX_CR_OUT: tessera.cr_sel = (uint8_t)(tess_clampi(v, 1, TESS_CR_OUTS) - 1); return;
    case TX_CR_MODE: case TX_CR_SRC: case TX_CR_SLEW: case TX_CR_RANGE: case TX_CR_TR: {
        tess_crout_t *c = &tessera.crow.o[tessera.cr_sel % TESS_CR_OUTS];
        if (x == TX_CR_MODE) c->mode = (uint8_t)tess_clampi(v, 0, CR_MODES - 1);
        else if (x == TX_CR_SRC) c->src = (uint8_t)tess_clampi(v, 0, (int32_t)CR_SRC_N(c->mode) - 1);
        else if (x == TX_CR_SLEW) c->slew = (uint8_t)tess_clampi(v, 0, 100);
        else if (x == TX_CR_RANGE) c->range = (uint8_t)tess_clampi(v, 0, CR_RANGES - 1);
        else c->tr = (int8_t)tess_clampi(v, -24, 24);
        if (x == TX_CR_MODE) c->src = (uint8_t)tess_clampi(c->src, 0, (int32_t)CR_SRC_N(c->mode) - 1);
        return;
    }
    case TX_CR_REF: tessera.crow.ref = (int8_t)(tess_clampi(v, 0, 127) - 60); return;
    case TX_CR_IN1: case TX_CR_IN2: tessera.crow.in[x - TX_CR_IN1] = (uint8_t)tess_clampi(v, 0, CR_INS - 1); return;
    case TX_II: tessera.ii.to[tr] = (uint8_t)tess_clampi(v, 0, II_N - 1); return;
    case TX_II_NOTES: tessera.ii.pluck = (uint8_t)tess_clampi(v, 0, 1); return;
#endif
#if TESS_MIDI_FX
    case TX_SC_A: tessera.sc_a = (uint8_t)(tess_clampi(v, 1, TESS_SC_N) - 1); return;   /* (scene.c plays them) */
    case TX_SC_B: tessera.sc_b = (uint8_t)((tess_clampi(v, 1, TESS_SC_N) - 1) ^ 1); return;
    case TX_SC_X: tessera.sc_x = (uint8_t)tess_clampi(v, 0, 127); return;
#endif
#if TESSERA_TRACKS > 4
    case TX_ET_THROW: tessera.et_throw = (uint8_t)tess_clampi(v, 0, 1); return;   /* (entries.c entries_throw) */
    case TX_MV_AMOUNT: tessera.mv_amount = (uint8_t)tess_clampi(v, 0, 100); return;   /* (entries.c entries_moves_draw) */
    case TX_MV_STYLE: tessera.mv_style = (uint8_t)tess_clampi(v, 0, TESS_MV_STYLES - 1); return;
#endif
#if TESS_MIDI_FX && TESS_LFORM
    case TX_SC_FOLLOW: tessera.lf[LF_SCF] = (uint8_t)tess_clampi(v, 0, SCF_N - 1); return;   /* (scene.c follows) */
#endif
#if TESSERA_MIDI_ONLY
    case TX_ET_FCC: tessera.lf[LF_FCC] = (uint8_t)tess_clampi(v, 0, FCC_N - 1); return;     /* (cord.c sends) */
#endif
#if TESSERA_MIDI_ONLY
    case TX_DX_IN:
        if (tessera.dl_sel[tr] >= TESS_DL_N)
            tessera.dx[tr][(tessera.dl_sel[tr] - TESS_DL_N) % TESS_DX_N].in = (uint8_t)tess_clampi(v, 0, 127);
        return;
#endif
#if TESS_ARP_X
    case TX_AR_NOTE: tessera.ar[tr].note[tessera.ar_sel[tr] % TESS_AS_N] = (int8_t)tess_clampi(v, TESS_AS_REST, 24); return;
    case TX_AR_RATCH: case TX_AR_ACC: case TX_AR_GATE: {
        uint8_t *f = &tessera.ar[tr].fl[tessera.ar_sel[tr] % TESS_AS_N];
        if (x == TX_AR_RATCH) *f = (uint8_t)((*f & ~TESS_AS_RAT) | (uint32_t)tess_clampi(v, 0, 3));
        else if (x == TX_AR_ACC) *f = (uint8_t)((*f & ~TESS_AS_ACC) | (v > 0 ? TESS_AS_ACC : 0u));
        else *f = (uint8_t)((*f & (TESS_AS_RAT | TESS_AS_ACC)) | (uint32_t)tess_clampi(v, 0, TESS_AG_TIE) << TESS_AS_GSH);
        return;
    }
#endif
    case TX_SUB_HUMAN: tessera.sub_human[tr] = (uint8_t)tess_clampi(v, 0, (int32_t)TESS_HUMAN_MS); return;
    case TX_ACC_LIMIT: tessera.acc_limit[tr] = (uint8_t)tess_clampi(v, 1, (int32_t)TESS_ACC_LIMIT); return;
    case TX_MIDI_CH: tessera.midi_ch[tr] = (uint8_t)tess_clampi(v, 0, (int32_t)TESS_MIDI_OFF); return;
    case TX_FC_FORM: case TX_FC_PHRASE: {               /* (form chaining's, the project's) */
        uint8_t *f = x == TX_FC_FORM ? &tessera.fc_form : &tessera.fc_phrase, was = *f;
        *f = (uint8_t)tess_clampi(v, 0, x == TX_FC_FORM ? 6 : (int32_t)FC_PHRASES - 1);
        if (*f != was) fc_changed(x, was);
        return;
    }
    case TX_FC_WANDER: tessera.fc_wander = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_FC_REP1: case TX_FC_REP2: case TX_FC_REP3: case TX_FC_REP4:
        tessera.fc_rep[x - TX_FC_REP1] = (uint8_t)tess_clampi(v, 1, 8);
        return;
    case TX_FC_FOLLOW: {                                /* (FOLLOW to OWN or back: this phrase is A again) */
        int was = fc_follows(tr);
        tessera.fc_follow[tr] = (uint8_t)(tess_clampi(v, 0, 1) + 1);
        if (fc_follows(tr) != was) tess_form_restart(tr);
        return;
    }
    case TX_ET_AMOUNT: tessera.et_amount = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_ET_DWELL: tessera.et_dwell = (uint8_t)tess_clampi(v, 1, 8); return;
    case TX_ET_STYLE: tessera.et_style = (uint8_t)tess_clampi(v, 0, 1); return;
    case TX_ET_FADE: tessera.et_fade = (uint8_t)tess_clampi(v, 1, 4); return;
    case TX_ET_ORDER: {                                 /* (a rank held by another track: swapped, so 1ST..4TH stay one
                                                         * each; AUTO any number. A project load keeps its ties) */
        uint32_t o = (uint32_t)tess_clampi(v, 0, ET_ORDERS - 1), k;
        for (k = 0; o && k < TESSERA_TRACKS; k++)
            if (k != tr && tessera.et_order[k] == o) {
                tessera.et_order[k] = tessera.et_order[tr];
                et_swapped = (uint8_t)(k + 1u);
            }
        tessera.et_order[tr] = (uint8_t)o;
        return;
    }
    case TX_SEQ_DIR: pattern_dir[tr][trk[tr].pattern % NPAT] = (uint8_t)tess_clampi(v, 0, SEQ_DIRS - 1); return;
    case TX_PL_LENGTH: tessera.pl_length = (uint8_t)tess_clampi(v, 0, (int32_t)PL_LENGTHS - 1); return;
    case TX_PL_SHAPE: tessera.pl_shape = (uint8_t)tess_clampi(v, 0, PL_SHAPES - 1); return;
    case TX_PL_PEAK: tessera.pl_peak = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_PL_COUNT: tessera.pl_count = (uint8_t)tess_clampi(v, 2, 8); return;
    case TX_PL_END: tessera.pl_end = (uint8_t)tess_clampi(v, 0, PL_ENDS - 1); return;
    case TX_PL_USER1: case TX_PL_USER2: case TX_PL_USER3: case TX_PL_USER4:
    case TX_PL_USER5: case TX_PL_USER6: case TX_PL_USER7: case TX_PL_USER8:
        tessera.pl_user[x - TX_PL_USER1] = (uint8_t)tess_clampi(v, 0, 100);
        return;
    case TX_MACRO1: case TX_MACRO2: case TX_MACRO3: case TX_MACRO4:
        tessera.macro[x - TX_MACRO1] = (uint8_t)tess_clampi(v, 0, 100);
        return;
    case TX_BUSA_MODE: case TX_BUSA_LAG: case TX_BUSB_MODE: case TX_BUSB_LAG: cord_bus_set(x - TX_BUSA_MODE, v); return;
#if TESS_BUS_CD
    case TX_BUSC_MODE: case TX_BUSC_LAG: case TX_BUSD_MODE: case TX_BUSD_LAG: cord_bus_set(4u + x - TX_BUSC_MODE, v); return;
#endif
    case TX_MOD_DEPTH: cord_mdepth_set(v); return;
    case TX_FC_KEYB: case TX_FC_KEYC: tessera.fc_key[x - TX_FC_KEYB] = (int8_t)tess_clampi(v, -12, 12); return;
    case TX_KEY_LINK: tessera.key_link = (uint8_t)tess_clampi(v, 0, 1); return;
    case TX_QNT_LINK: tessera.qnt_own = (uint8_t)!tess_clampi(v, 0, 1); return;
    case TX_SECTION_PC: tessera.sec_pc = (uint8_t)(v > 0 ? tessera.sec_pc | 1u << tr : tessera.sec_pc & ~(1u << tr)); return;
    case TX_SD_SOURCE:                                  /* (the loop filled again from the new source; ANSWER: its */
        tessera.sd_src[tr] = (uint8_t)tess_clampi(v, 0, (int32_t)TESS_SD_KEYS);   /* call, answered from the first) */
        tess_sd.load[tr] = 1;
        if (tessera.mode[tr] == TESS_ENG_ANSWER) answer_restart(tr);
        return;
    case TX_SD_KEEP:                                    /* (MORPH's B made again, KEEP's way) */
        tessera.sd_keep[tr] = (uint8_t)tess_clampi(v, 0, TESS_SD_KEEPS - 1);
        if (tessera.mode[tr] == TESS_ENG_MORPH) tess_sd.load[tr] = 1;
        return;
    case TX_TUNE: tune_sel = (uint8_t)tess_clampi(v, 0, (int32_t)TUNE_SLOTS); if (tune_sel) uscale_sel = 0; return;
    case TX_AN_VARY: tessera.answer[tr].vary = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_AN_ECHO: tessera.answer[tr].echo = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_AN_FADE: tessera.answer[tr].fade = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_AN_ORDER: tessera.answer[tr].order = (uint8_t)tess_clampi(v, 0, TESS_AN_ORDERS - 1); return;
    case TX_AN_SHIFT: tessera.answer[tr].shift = (uint8_t)tess_clampi(v, 0, 7); return;
    case TX_AN_SPACE: tessera.answer[tr].space = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_AN_LEN: tessera.answer[tr].len = (uint8_t)tess_clampi(v, 0, TESS_AN_LENS - 1); return;
    case TX_AN_CHORD: tessera.answer[tr].chord = (uint8_t)tess_clampi(v, 0, TESS_AN_CHORDS - 1); return;
    case TX_AN_MODE:                                    /* (REPLY <-> BEND: from the first, no repeats left over) */
        v = tess_clampi(v, 0, TESS_AN_MODES - 1);
        if (v == tessera.answer[tr].mode) return;
        tessera.answer[tr].mode = (uint8_t)v;
        if (tessera.mode[tr] == TESS_ENG_ANSWER) answer_restart(tr);
        return;
    case TX_AN_TIME: tessera.answer[tr].time = (uint8_t)tess_clampi(v, 1, (int32_t)TESS_AN_TIME_MAX); return;
    case TX_AN_BREAK: tessera.answer[tr].brk = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_EN_ARC: tessera.en_arc = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_EN_RESTS:
        v = tess_clampi(v, 0, 100);
        if (v && !tessera.en_rests) {
            tessera.en_rests = (uint8_t)v;
            energy_rests_on();                          /* (the next rest counted from now) */
        }
        tessera.en_rests = (uint8_t)v;
        return;
    case TX_EN_LEVEL: tessera.en_level = (int8_t)tess_clampi(v, -100, 100); return;
    case TX_BNC_SPEED: tessera.bounce[tr].speed = (uint8_t)tess_clampi(v, 1, 64); eng = TESS_ENG_BOUNCE; break;
    case TX_BNC_ANGLE: tessera.bounce[tr].angle = (uint8_t)tess_clampi(v, 0, 90); eng = TESS_ENG_BOUNCE; break;
    case TX_BNC_BALLS: tessera.bounce[tr].balls = (uint8_t)tess_clampi(v, 1, GEN_BOUNCE_FALL); eng = TESS_ENG_BOUNCE; break;
    case TX_AWK_LENA: tessera.awake[tr].len_a = (uint8_t)tess_clampi(v, 1, 16); eng = TESS_ENG_AWAKE; break;
    case TX_AWK_LENB: tessera.awake[tr].len_b = (uint8_t)tess_clampi(v, 1, 16); eng = TESS_ENG_AWAKE; break;
    case TX_AWK_PROB: tessera.awake[tr].prob = (uint8_t)tess_clampi(v, 0, 100); eng = TESS_ENG_AWAKE; break;
    case TX_POL_DIV1: case TX_POL_DIV2: case TX_POL_DIV3: case TX_POL_DIV4:
        tessera.poly[tr].div[x - TX_POL_DIV1] = (uint8_t)tess_clampi(v, 0, 16); eng = TESS_ENG_POLY; break;
    case TX_POL_SPAN:
        v = tess_clampi(v, 1, 3);
        if ((uint8_t)v != tessera.poly[tr].span) {
            tessera.poly[tr].span = (uint8_t)v;
            gen_poly_fill(&tessera.poly[tr], tessera.seed[tr]);
        }
        eng = TESS_ENG_POLY; break;
    case TX_TW_BRANCH: ev->branch = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_TW_BR_TO:
        v = tess_clampi(v, 0, TESSERA_TRACKS);
        ev->br_to = (uint8_t)(v == (int32_t)tr + 1 ? 0 : v);   /* (not itself) */
        ev->br_side = 0;
        return;
    case TX_TW_BR_MODE: ev->br_mode = (uint8_t)tess_clampi(v, 0, TESS_BR_COUNT - 1); ev->br_side = 0; return;
    case TX_TW_LOGIC: ev->logic = (uint8_t)tess_clampi(v, 0, TESS_LG_COUNT - 1); return;
    case TX_TW_LG_WITH:
        v = tess_clampi(v, 0, TESSERA_TRACKS);
        ev->lg_with = (uint8_t)(v == (int32_t)tr + 1 ? 0 : v);   /* (not itself) */
        return;
    case TX_TW_COND: ev->cond = (uint8_t)tess_clampi(v, 0, TESS_COND_COUNT - 1); return;
    case TX_QD_DIR: tessera.quad[tr].dir = (uint8_t)tess_clampi(v, 0, GEN_QD_COUNT - 1); eng = TESS_ENG_QUAD; break;
    case TX_QD_PROB: tessera.quad[tr].prob = (uint8_t)tess_clampi(v, 0, 100); eng = TESS_ENG_QUAD; break;
    case TX_QD_LINK:                                /* (a mask of tracks; its own bit kept, never followed) */
        tessera.quad[tr].link = (uint8_t)tess_clampi(v, 0, 15);
        eng = TESS_ENG_QUAD; break;
    case TX_QD_RANGE: tessera.quad[tr].range = (uint8_t)tess_clampi(v, 0, GEN_QR_COUNT - 1); eng = TESS_ENG_QUAD; break;
    case TX_QD_MOVE1: case TX_QD_MOVE2: case TX_QD_MOVE3: case TX_QD_MOVE4: {   /* (the grid's: whatever track) */
        uint8_t *c = &tessera.qcol[x - TX_QD_MOVE1];
        *c = (uint8_t)((*c & ~3u) | (uint32_t)tess_clampi(v, 0, GEN_QC_COUNT - 1));
        eng = TESS_ENG_QUAD; break; }
    case TX_QD_EVERY1: case TX_QD_EVERY2: case TX_QD_EVERY3: case TX_QD_EVERY4: {
        uint8_t *c = &tessera.qcol[x - TX_QD_EVERY1];
        *c = (uint8_t)((*c & 3u) | (uint32_t)tess_clampi(v, 0, GEN_QC_EVERY_N - 1) << 2);
        eng = TESS_ENG_QUAD; break; }
    case TX_NL_MODE: case TX_NL_LEN: case TX_NL_KEYS: nl_set_body(tr, x, v); return;
    case TX_CS_Y: tessera.constel[tr].y = (uint8_t)tess_clampi(v, 0, GEN_CS_ROWS - 1); return;
    case TX_CS_DENS: tessera.constel[tr].dens = (uint8_t)tess_clampi(v, 0, 100); return;
    case TX_CS_SIZE: tessera.constel[tr].size = (uint8_t)tess_clampi(v, 0, 7); return;
    case TX_CS_AUTO: tessera.constel[tr].autop = (uint8_t)tess_clampi(v, 0, GEN_CS_SEEK); return;
    case TX_CS_LEN: tessera.constel[tr].len = (uint8_t)tess_clampi(v, 1, 16); return;
    case TX_CS_FILL: tessera.constel[tr].fill = (uint8_t)tess_clampi(v, 0, GEN_CS_FILL_COUNT - 1); return;
#if GEN_CS_PLANET
    case TX_CS_PLANET: tessera.constel[tr].planet = (uint8_t)(v > 0); tessera.constel[tr].fly = 0; return;
#endif
#if TESSERA_MIDI_ONLY
    case TX_PC_STEPS: v = tess_clampi(v, 0, TESS_PCS_N - 1); tessera.pcs[tr].steps = (uint8_t)(v ? v + 1 : 0); return;
    case TX_PC_EVERY: tessera.pcs[tr].every = (uint8_t)(tess_clampi(v, 1, 64) - 1); return;
#endif
    case TX_SR_START: tessera.series[tr].start = (uint8_t)tess_clampi(v, 0, 127); return;
    case TX_SR_INTV: tessera.series[tr].intv = (uint8_t)tess_clampi(v, 1, 7); return;
    case TX_SR_LOOP: tessera.series[tr].loop = (uint8_t)tess_clampi(v, 0, GEN_SR_LOOP); return;
    case TX_CH_PROG: tessera.chord[tr].prog = (uint8_t)tess_clampi(v, 0, GEN_CH_PROGS - 1); return;
    case TX_CH_BARS: tessera.chord[tr].bars = (uint8_t)tess_clampi(v, 0, GEN_CH_BARS - 1); return;
    case TX_CH_HIT: tessera.chord[tr].hit = (uint8_t)tess_clampi(v, 0, (int32_t)GEN_CH_HITS - 1); return;
    case TX_CH_OCT: tessera.chord[tr].oct = (int8_t)tess_clampi(v, -2, 2); return;
#if TESS_CH_RHY
    case TX_CH_START: tessera.chord[tr].rot = (uint8_t)tess_clampi(v, 0, 7); return;
    case TX_CH_RHY: tessera.chord[tr].rhy = (uint8_t)tess_clampi(v, 0, GEN_CH_RHYS - 1); return;
#endif
    default:
        return;
    }
    if (tessera.mode[tr] == eng) tess_rearm(tr);
}
/* a setting written as it is, no side effect (cord.c, around the step): clamped to its range now (PULSES to STEPS,
 * ROT below it), DENSITY's 0 kept as 100 */
void tessera_param_poke(uint32_t tr, uint32_t x, int32_t v)
{
    tessera_evolve_t *ev;
    if (tr >= TESSERA_TRACKS) return;
    ev = &tessera.evolve[tr];
    switch (x) {
    case TX_SEQ_DIR: pattern_dir[tr][trk[tr].pattern % NPAT] = (uint8_t)tess_clampi(v, 0, SEQ_DIRS - 1); break;
    case TX_TUR_PROB: tessera.turing[tr].prob = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_TUR_LEN: tessera.turing[tr].len = (uint8_t)tess_clampi(v, 2, 16); break;
    case TX_EUC_PULSES: tessera.euclid[tr].pulses = (uint8_t)tess_clampi(v, 0, tessera.euclid[tr].steps); break;
    case TX_EUC_ROT:
        tessera.euclid[tr].rot = (uint8_t)tess_clampi(v, 0, tessera.euclid[tr].steps > 1 ? tessera.euclid[tr].steps - 1 : 0);
        break;
    case TX_MKV_LEAP: tessera.markov[tr].tension = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_MKV_DENS: tessera.markov[tr].density = (uint8_t)tess_clampi(v, 5, 100); break;
    case TX_MRP_POS: tessera.morph[tr].morph_pos = (uint8_t)tess_clampi(v, 0, 127); break;
    case TX_TW_SHIFT: ev->shift = (int8_t)tess_clampi(v, -24, 24); break;
    case TX_TW_DROP: ev->drop = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_TW_HUMAN: ev->human = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_TW_BRANCH: ev->branch = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_EV_AMOUNT: ev->amount = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_FM_CONTRAST: ev->contrast = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_GRD_X: tessera.grids[tr].x = (uint8_t)tess_clampi(v, 0, 255); break;
    case TX_GRD_Y: tessera.grids[tr].y = (uint8_t)tess_clampi(v, 0, 255); break;
    case TX_GRD_DENS: tessera.grids[tr].dens = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_GRD_KICK: case TX_GRD_SNR: case TX_GRD_HAT:
        tessera.grids[tr].thin[x - TX_GRD_KICK] = (uint8_t)(100 - tess_clampi(v, 0, 100)); break;
    case TX_GRD_TOMS: tessera.grids[tr].toms = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_CH_ULEN: tessera.chord[tr].ulen = (uint8_t)tess_clampi(v, 1, GEN_CH_USER_N); break;
    case TX_SV_LOCK: tessera.sv_lock[tr] = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_SV_AMOUNT: tessera.sv_amount[tr] = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_GRD_PART4: tessera.grids[tr].part4 = (uint8_t)tess_clampi(v, 0, GEN_GRIDS_P4_N - 1); break;
    case TX_SUB_HUMAN: tessera.sub_human[tr] = (uint8_t)tess_clampi(v, 0, (int32_t)TESS_HUMAN_MS); break;
    case TX_SUB_SPLIT: tessera.sub_split[tr] = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_ACC_LIMIT: tessera.acc_limit[tr] = (uint8_t)tess_clampi(v, 1, (int32_t)TESS_ACC_LIMIT); break;
    case TX_ACC_MODE: tessera.acc_mode[tr] = (uint8_t)tess_clampi(v, 0, TESS_ACC_MODES - 1); break;
    case TX_BNC_SPEED: tessera.bounce[tr].speed = (uint8_t)tess_clampi(v, 1, 64); break;
    case TX_BNC_ANGLE: tessera.bounce[tr].angle = (uint8_t)tess_clampi(v, 0, 90); break;
    case TX_AWK_PROB: tessera.awake[tr].prob = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_POL_DIV1: case TX_POL_DIV2: case TX_POL_DIV3: case TX_POL_DIV4:
        tessera.poly[tr].div[x - TX_POL_DIV1] = (uint8_t)tess_clampi(v, 0, 16); break;
    case TX_QD_PROB: tessera.quad[tr].prob = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_CS_Y: tessera.constel[tr].y = (uint8_t)tess_clampi(v, 0, GEN_CS_ROWS - 1); break;
    case TX_CS_DENS: tessera.constel[tr].dens = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_CS_SIZE: tessera.constel[tr].size = (uint8_t)tess_clampi(v, 0, 7); break;
    case TX_CS_AUTO: tessera.constel[tr].autop = (uint8_t)tess_clampi(v, 0, GEN_CS_SEEK); break;
    case TX_SR_START: tessera.series[tr].start = (uint8_t)tess_clampi(v, 0, 127); break;
    case TX_CH_PROG: tessera.chord[tr].prog = (uint8_t)tess_clampi(v, 0, GEN_CH_PROGS - 1); break;
    case TX_AN_VARY: tessera.answer[tr].vary = (uint8_t)tess_clampi(v, 0, 100); break;
    case TX_AN_ECHO: case TX_AN_SHIFT: case TX_AN_SPACE: case TX_CH_STRUM: case TX_CH_SDIR: case TX_CH_BREATH:
    case TX_CH_WHEN: case TX_CH_BY:
    case TX_SUB_RATCH: case TX_SUB_CHANCE: case TX_NL_LEN: case TX_SD_GRAVITY: case TX_FM_DEVELOP: case TX_ORG_SPEED:
    case TX_ORG_RATE:                               /* (their setter only clamps and stores: no side effect) */
        tess_param_set_body(tr, x, v); break;
    case TX_EV_LOCK:                                /* (as tess_param_set_body, no rearm: Turing's PROB and Atlas' */
        v = tess_clampi(v, 0, 100);                 /* CHAOS turned round, the others' LOCK) */
        if (tessera.mode[tr] == TESS_ENG_TURING) tessera.turing[tr].prob = (uint8_t)(100 - v);
        else if (tessera.mode[tr] == TESS_ENG_GRIDS) tessera.grids[tr].chaos = (uint8_t)(100 - v);
        else ev->lock = (uint8_t)v;
        break;
    default: break;                                 /* (the others are no cord's: cord.c's destinations) */
    }
}

void tessera_param_set(uint32_t tr, uint32_t x, int32_t v)
{
    if (tr >= TESSERA_TRACKS || x >= TX_COUNT) return;
    tessera_ensure_init();
    TESS_IRQ_OFF();
    tess_param_set_body(tr, x, v);
    TESS_IRQ_ON();
}

const gen_turing_t *tessera_turing(uint32_t tr) { return &tessera.turing[tr % TESSERA_TRACKS]; }
const gen_euclid_t *tessera_euclid(uint32_t tr) { return &tessera.euclid[tr % TESSERA_TRACKS]; }
const gen_markov_t *tessera_markov(uint32_t tr) { return &tessera.markov[tr % TESSERA_TRACKS]; }
const gen_morph_t *tessera_morph(uint32_t tr) { return &tessera.morph[tr % TESSERA_TRACKS]; }
const gen_grids_t *tessera_grids(uint32_t tr) { return &tessera.grids[tr % TESSERA_TRACKS]; }
const gen_bounce_t *tessera_bounce(uint32_t tr) { return &tessera.bounce[tr % TESSERA_TRACKS]; }
const gen_awake_t *tessera_awake(uint32_t tr) { return &tessera.awake[tr % TESSERA_TRACKS]; }
const gen_poly_t *tessera_poly(uint32_t tr) { return &tessera.poly[tr % TESSERA_TRACKS]; }
const gen_quad_t *tessera_quad(uint32_t tr) { return &tessera.quad[tr % TESSERA_TRACKS]; }
const gen_constel_t *tessera_constel(uint32_t tr) { return &tessera.constel[tr % TESSERA_TRACKS]; }
const gen_series_t *tessera_series(uint32_t tr) { return &tessera.series[tr % TESSERA_TRACKS]; }
#if TESS_CELLS
const gen_cells_t *tessera_cells(uint32_t tr) { return &tessera.cells[tr % TESSERA_TRACKS]; }
#endif
#if TESS_GROW
const gen_grow_t *tessera_grow(uint32_t tr) { return &tessera.grow[tr % TESSERA_TRACKS]; }
const char *tessera_grow_name(uint32_t plant) { return GEN_GW_NAME[plant % GEN_GW_PLANTS]; }
#endif
const gen_chord_t *tessera_chord(uint32_t tr) { return &tessera.chord[tr % TESSERA_TRACKS]; }
const tessera_answer_t *tessera_answer(uint32_t tr) { return &tessera.answer[tr % TESSERA_TRACKS]; }
void tessera_awake_select(uint32_t tr, uint32_t step)
{
    uint8_t e;
    if (tr >= TESSERA_TRACKS) return;
    e = step < 16u ? (uint8_t)(0x20u | step) : 0u;
    tessera.awake[tr].edit = tessera.awake[tr].edit == e ? 0u : e;   /* (the same again: none) */
}

#include "vary.c"                                     /* a phrase played with changes (STEP EVOLVE, ANSWER) */
#include "step_evolve.c"                              /* STEP EVOLVE: a STEP track's EVOLVE page */
#include "answer.c"                                   /* ANSWER: the keys' phrase answered */
