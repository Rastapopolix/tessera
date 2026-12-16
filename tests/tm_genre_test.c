/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The genre tools (TESS_GENRE, an 8-track build's; Tessera MIDI here): CHAIN PHRASE 32 and 64 bars (MOVES' 16 bars
 * again every 16), the genre FORMs and their feel (entries.c dub_form_apply, dub_feel_apply), BUILD into a letter (its
 * roll, its cut, the BUILD mod source, only before the letter asked for), FOLLOW RHYTHM NOKICK and AFTER, the KICK mod
 * source, CHAIN's sheet and the MODS list, and TSP_GENRE saved and read back. Genre tools 6 and 8: GROOVE SHUF16 / 2STEP /
 * JUNGLE and its AMOUNT, HAT ROLLS, CHORD HIT STAB, the MIDI ECHO's CC a repeat and LOUD, their sheets, TSP_GENRE2: Cosmati
 * and the Daisy only since 2026-12-12 (TESS_GENRE2: out of Tessera MIDI for its flash). Built as Tessera MIDI (tools
 * 1-4, and 6 and 8 gone) and as Cosmati (tools 6 and 8) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESS_GENRE || (!TESSERA_MIDI_ONLY && !TESS_GENRE2)
#error "tm_genre_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1, CORE_TRACKS=8) or as Cosmati"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static uint32_t pack(void)
{
    project_capture(&proj_scratch);
    proj_wire_gen++;
    return tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
}
static int load(const uint8_t *raw, uint32_t len)
{
    if (!tsp_valid(raw, len)) return 1;
    if (project_restore_runtime(&proj_scratch)) return 1;
    tsp_restore(raw);
    return 0;
}
static int plays(uint32_t tr, uint32_t note)
{
    int r;
    midi_out_seq = 1;
    r = entries_note(&trk[tr], note);
    midi_out_seq = 0;
    return r;
}
static void at(uint32_t bar, uint32_t beat, uint32_t pos)   /* the song's place: bar, beat, units into the beat */
{
    bar_n = bar, beat_n = beat, beat_pos = pos;
}

#if TESSERA_MIDI_ONLY
static void phrase_test(void)
{
    tessera_reset();
    tessera_param_set(0, TX_FC_PHRASE, 3);
    CHECK(fc_bars() == 32u, "PHRASE 32 bars");
    tessera_param_set(0, TX_FC_PHRASE, 4);
    CHECK(fc_bars() == 64u, "PHRASE 64 bars");
    tessera_param_set(0, TX_FC_PHRASE, 9);
    CHECK(tessera.fc_phrase == 4u, "  past 64: 64");
    CHECK(!strcmp(TX_N_PHRASE[4], "64") && TX_DESC[TX_FC_PHRASE].max == 4, "  named 64, the range's top");
    tessera_param_set(0, TX_FC_PHRASE, 3);
    CHECK(entries_moves_bars() == 16u, "MOVES: 16 bars of a 32-bar phrase");
    tessera.et_bars[1][2] = 1u << 3;                    /* (B: T3's bar 4 out) */
    song.playing = 1;
    entries_play();
    et_live.let = 1;
    at(32u + 3u, 0, 0);
    CHECK(!plays(2, 60), "  B, bar 4: T3 out");
    at(32u + 19u, 0, 0);
    CHECK(!plays(2, 60) && entries_bar_now() == 3u, "  B, bar 20: out again (the 16 bars once more)");
    at(32u + 20u, 0, 0);
    CHECK(plays(2, 60), "  B, bar 21: in");
    song.playing = 0;
    tessera.et_bars[1][2] = 0;
    {
        uint32_t n = pack();
        tessera_reset();
        CHECK(!load(proj_wire_u.raw, n) && tessera.fc_phrase == 3u, "saved and read back: 32 bars");
    }
}

static void forms_test(void)
{
    uint32_t i;
    tessera_reset();
    CHECK(dub_form_count() == 13u && dub_form_genres() == 8u && !strcmp(dub_form_name(5), "TECHNO") &&
          !strcmp(dub_form_name(7), "DUB TECHNO") && !strcmp(dub_form_name(12), "HIP-HOP"),
          "13 FORMs: the five dub ones, then TECHNO .. HIP-HOP");
    for (i = 5; i < dub_form_count(); i++) {
        tessera.fc_form = 0, tessera.et_amount = 0;
        CHECK(dub_form_apply(i) && tessera.fc_form >= 1u && tessera.fc_form <= 6u && tessera.et_amount &&
              tessera.fc_phrase < TESS_FC_PHRASES, "%s: FORM %s, %u bars, ENTRIES %u", dub_form_name(i),
              tessera_form_name(tessera.fc_form), fc_bars(), tessera.et_amount);
    }
    dub_form_apply(5);
    CHECK(tessera.fc_form == 3u && fc_bars() == 32u, "TECHNO: ABCB in 32-bar phrases");
    CHECK(song.g[G_BPM] == 120 && tessera.grids[2].bank == 0u, "  the FORM alone: tempo and banks left alone");
    CHECK(dub_feel_apply(5) && song.g[G_BPM] == 130 && tessera.grids[2].bank == GEN_AB_TECHNO && tessera.mv_style == 1u &&
          tessera.bd_into == 2u && tessera.bd_bars == 3u && tessera.bd_cut == TESS_BD_CUT_KICK,
          "  its feel: 130 BPM, ATLAS TECHNO, MOVES TECHNO, BUILD into B over 8 bars cutting the kick");
    CHECK(dub_feel_apply(12) && song.g[G_BPM] == 90 && song.g[G_GROOVE] == 4 && tessera.bd_into == 0u,
          "HIP-HOP's feel: 90 BPM, GROOVE DILLA, no BUILD");
    CHECK(dub_feel_apply(0) && song.g[G_BPM] == 75 && song.g[G_GROOVE] == 6, "VERSION's feel: 75 BPM, GROOVE SKANK");
}

static void sheet_test(void)
{
    char b[16];
    tessera_reset();
    go_title("CHAIN");
    frame();
    hold(B_OCTUP);
    CHECK(pop.on == POP_SHEET && pop.n == 6u && !strcmp(pop.rows[0].label, "Form") && !strcmp(pop.rows[1].label, "Its feel") &&
          !strcmp(pop.rows[2].label, "Build into") && !strcmp(pop.rows[5].label, "Build cut"),
          "CHAIN, OCT+ held: Form, Its feel, Build into, bars, roll, cut");
    pop.rows[2].value(b);
    CHECK(!strcmp(b, "OFF"), "  Build into OFF (%s)", b);
    pop.rows[2].turn(1), pop.rows[2].turn(1);
    pop.rows[2].value(b);
    CHECK(!strcmp(b, "B") && tessera.bd_into == 2u, "  turned twice: B");
    pop.rows[3].value(b);
    CHECK(!strcmp(b, "4 BAR"), "  Build bars 4 (%s)", b);
    pop.rows[4].turn(-1);
    pop.rows[4].value(b);
    CHECK(!strcmp(b, "T8"), "  Build roll back from OFF: T8 (%s)", b);
    pop.rows[5].turn(1);
    pop.rows[5].value(b);
    CHECK(!strcmp(b, "KICK"), "  Build cut: KICK (%s)", b);
    press(B_OCTDN);
    frame();
}

static void build_test(void)
{
    tessera_reset();
    tessera.fc_form = 2;                                /* (ABAC, 8-bar phrases) */
    tessera.fc_phrase = 1;
    tessera.bd_into = 2, tessera.bd_bars = 2, tessera.bd_roll = 3, tessera.bd_cut = TESS_BD_CUT_BOTH;
    tessera.mode[0] = TESS_ENG_GRIDS, tessera.et_role[0] = ET_RHYTHM;
    tessera.mode[1] = TESS_ENG_TURING, tessera.et_role[1] = ET_BASS;
    tessera.mode[2] = TESS_ENG_TURING, tessera.et_role[2] = ET_MELODY;
    song.playing = 1;
    fchain_play();
    entries_play();
    at(3, 3, 0);
    bd_tick();
    CHECK(!bd.prog && !entries_build_hits(2), "A, bar 4: no build yet");
    at(4, 0, 100);
    bd_tick();
    CHECK(bd.prog >= 1u && bd.prog < 20u && entries_build_hits(2) == 2u && !entries_build_hits(1),
          "A, bar 5 (B next): the build starts, T3 rolls x2, T2 not (%u)", bd.prog);
    CHECK(cord_src(CS_BUILD, 0) == (int32_t)bd.prog * 32, "  BUILD the mod source: rising");
    at(6, 0, 0);
    bd_tick();
    CHECK(entries_build_hits(2) == 4u && plays(0, 36) && plays(1, 48), "  bar 7: x4, nothing cut yet");
    at(7, 3, MIDI_BEAT_UNITS - 1u);
    bd_tick();
    CHECK(bd.prog > 1000u && entries_build_hits(2) == 8u, "  bar 8's end: x8 (%u)", bd.prog);
    CHECK(!plays(0, 36) && plays(0, 38) && !plays(1, 48) && plays(2, 60), "  the last bar: the kick and the bass cut, the rest plays");
    at(8, 0, 0);
    bd_tick();
    CHECK(!bd.prog && plays(0, 36) && plays(1, 48) && !cord_src(CS_BUILD, 0), "B, bar 1: everything back on the one");
    at(12, 0, 0);
    bd_tick();
    CHECK(!bd.prog, "B, bar 5 (A next): no build into A");
    tessera.bd_into = 4;
    at(12, 0, 1);
    bd.p = 0;
    bd_tick();
    CHECK(bd.prog > 0u, "  INTO NEW: a build before any new letter");
    tessera.fc_form = 0;
    bd_tick();
    CHECK(!bd.prog, "FORM OFF: none");
    song.playing = 0;
}

static void follow_test(void)
{
    uint8_t vel = 100;
    tessera_reset();
    tessera.evolve[1].follow = 1;                       /* (T2 follows T1) */
    tessera_param_set(1, TX_TW_FRHY, TESS_FR_NOKICK);
    CHECK(tessera.follow_rhy[1] == TESS_FR_NOKICK, "FOLLOW RHYTHM NOKICK set");
    tessera.k_cnt[0]++;
    CHECK(!tess_follow_gate(&trk[1], 1, 1, &vel), "NOKICK: its hit on a kick, left out");
    CHECK(tess_follow_gate(&trk[1], 1, 1, &vel) && !tess_follow_gate(&trk[1], 1, 0, &vel), "  off the kick: its own hits");
    tessera.follow_rhy[1] = TESS_FR_AFTER;
    tessera.k_cnt[0]++;
    CHECK(!tess_follow_gate(&trk[1], 1, 1, &vel), "AFTER: not on the kick");
    CHECK(tess_follow_gate(&trk[1], 1, 0, &vel), "  the step after it: plays");
    CHECK(!tess_follow_gate(&trk[1], 1, 1, &vel), "  the one after that: not");
}

static void kick_test(void)
{
    cord_t c = {0};
    uint8_t tr;
    tessera_reset();
    song.playing = 1;
    at(2, 1, 0);
    CHECK(!cord_src(CS_KICK, 0), "KICK: 0 before any kick");
    tessera.kick_at = tess_beat_units();
    CHECK(cord_src(CS_KICK, 0) == 32767, "  1 on the kick");
    at(2, 1, MIDI_BEAT_UNITS / 4u);
    CHECK(cord_src(CS_KICK, 0) > 8000 && cord_src(CS_KICK, 0) < 8400, "  a quarter of the way down a 16th later (%d)",
          (int)cord_src(CS_KICK, 0));
    at(2, 1, MIDI_BEAT_UNITS / 2u);
    CHECK(!cord_src(CS_KICK, 0), "  0 an eighth later");
    song.playing = 0;
    CHECK(!strcmp(cord_src_name(CS_KICK), "KICK") && !strcmp(cord_src_name(CS_BUILD), "BUILD") && CS_PROJECT(CS_KICK) &&
          CS_PROJECT(CS_BUILD), "KICK and BUILD: named, the project's");
    c.src = CS_KICK;
    CHECK(cu_src_of(&c) == CU_NSRC - 2u - TESS_STAGES - TESS_BREATH && cu_src_at(CU_NSRC - 2u - TESS_STAGES - TESS_BREATH, &tr) == CS_KICK, "  MODS' list: KICK before BUILD");
    c.src = CS_BUILD;
    CHECK(cu_src_of(&c) == CU_NSRC - 1u - TESS_STAGES - TESS_BREATH && cu_src_at(CU_NSRC - 1u - TESS_STAGES - TESS_BREATH, &tr) == CS_BUILD, "  BUILD after it (then STAGES)");
    c.src = CS_PIECE;
    CHECK(cu_src_at(cu_src_of(&c), &tr) == CS_PIECE && cu_src_of(&c) == CU_NSRC - 3u - TESS_STAGES - TESS_BREATH, "  PIECE before them");
    {
        uint8_t raw[6] = {CS_KICK, 0, CD_CUTOFF, 0, 50, 0};
        CHECK(xt_cord_out(raw), "  a cord from KICK kept from the FM-1 (XTRK)");
    }
#if TESS_HITS
    /* HITS: KICK's pump from any track's notes, the cord's track's (not muted) */
    song.playing = 1;
    at(2, 1, 0);
    memset(tessera.hit_at, 0xFF, sizeof tessera.hit_at);
    CHECK(!cord_src(CS_HITS, 2), "HITS: 0 before any note");
    tessera_hold_hit(2);
    CHECK(cord_src(CS_HITS, 2) == 32767 && !cord_src(CS_HITS, 1), "  1 on T3's note, from T3 only");
    at(2, 1, MIDI_BEAT_UNITS / 4u);
    CHECK(cord_src(CS_HITS, 2) > 8000 && cord_src(CS_HITS, 2) < 8400, "  a quarter of the way down a 16th later (%d)",
          (int)cord_src(CS_HITS, 2));
    at(2, 1, MIDI_BEAT_UNITS / 2u);
    CHECK(!cord_src(CS_HITS, 2), "  0 an eighth later");
    trk[2].p[P_MUTE] = 1;
    tessera_hold_hit(2);
    CHECK(!cord_src(CS_HITS, 2), "  T3 muted: no pump");
    trk[2].p[P_MUTE] = 0;
    song.playing = 0;
    CHECK(!strcmp(cord_src_name(CS_HITS), "HITS") && !CS_PROJECT(CS_HITS) && CS_PROJECT(CS_BREATH), "  named, a track's");
    c.src = CS_HITS; c.src_trk = 5;
    {   uint32_t v = cu_src_of(&c);
        CHECK(cu_src_at(v, &tr) == CS_HITS && tr == 5u, "  MODS' list: T6's HITS, the last of T6's (%u)", v);
        c.src = CS_IN;
        CHECK(cu_src_of(&c) + 1u + TESS_LFO_SLOPE * 2u == v, "  after T6's IN, LFO 90 and X2");
    }
    c.src_trk = 0;
    {
        uint8_t raw[6] = {CS_HITS, 2, CD_CC, 1, -50, 0};
        CHECK(xt_cord_out(raw), "  a cord from HITS kept from the FM-1 (XTRK)");
    }
    /* BUSY: the last bar's sixteenths a track played, eased bar to bar */
    {   uint32_t b, k, v1, v2, v3;
        song.playing = 1;
        at(10, 0, 0);
        tessera_stop_all();
        song.playing = 1;
        CHECK(!cord_src(CS_BUSY, 4), "BUSY: 0 from PLAY");
        for (b = 10; b < 13u; b++)                       /* (T5: every sixteenth, three bars) */
            for (k = 0; k < 16u; k++) { at(b, k / 4u, k % 4u * (MIDI_BEAT_UNITS / 4u)); tessera_hold_hit(4); }
        at(13, 0, 0);
        v1 = (uint32_t)cord_src(CS_BUSY, 4);
        CHECK(v1 > 24000u && v1 < 32768u && !cord_src(CS_BUSY, 3), "  every sixteenth for 3 bars: near 1 (%u), from T5 only", v1);
        for (k = 0; k < 16u; k += 4u) { at(13, k / 4u, 0); tessera_hold_hit(4); }
        at(14, 0, 0);
        v2 = (uint32_t)cord_src(CS_BUSY, 4);
        CHECK(v2 < v1 && v2 > 12000u, "  then 4 a bar: on its way down (%u)", v2);
        at(17, 0, 0);
        v3 = (uint32_t)cord_src(CS_BUSY, 4);
        CHECK(v3 < v2 / 6u, "  then three bars silent: an eighth of it and less (%u)", v3);
        song.playing = 0;
        CHECK(!cord_src(CS_BUSY, 4), "  stopped: 0");
        CHECK(!strcmp(cord_src_name(CS_BUSY), "BUSY") && !CS_PROJECT(CS_BUSY), "  named, a track's");
        c.src = CS_BUSY; c.src_trk = 5;
        b = cu_src_of(&c);
        c.src = CS_HITS;
        CHECK(cu_src_at(b, &tr) == CS_BUSY && tr == 5u && cu_src_of(&c) + 1u == b, "  MODS' list: T6's BUSY, after its HITS");
        c.src_trk = 0;
        {   uint8_t raw[6] = {CS_BUSY, 2, CD_CC, 1, -50, 0};
            CHECK(xt_cord_out(raw), "  a cord from BUSY kept from the FM-1 (XTRK)");
        }
    }
#endif
}

/* NOKICK and AFTER as played (mix_block), the bass before and after its ATLAS track: never on a kick / only the step after
 * each, and its own generator's notes, not the drums' */
static int32_t fk_out[2 * CTL];
static void kicks_run(uint32_t d, uint32_t b, uint32_t mode, uint32_t rhy, uint8_t *kick, uint8_t *hit)
{
    uint32_t i, kc, fc, pos;
    ui_power_on();
    for (i = 0; i < NTRK; i++) memset(trk[i].step, 0, sizeof trk[i].step);
    tessera_reset();
    cord_clear();
    song.g[G_BPM] = 120;
    mix_block(fk_out, CTL);
    tessera_param_set(d, TX_MODE, TESS_ENG_GRIDS);
    tessera_param_set(b, TX_MODE, (int32_t)mode);
    tessera.seed[d] = 5, tessera.seed[b] = 77;
    if (rhy) {
        tessera.evolve[b].follow = (uint8_t)(d + 1u);
        tessera_param_set(b, TX_TW_FRHY, (int32_t)rhy);
    }
    memset(kick, 0, 128), memset(hit, 0, 128);
    transport_req = 1;
    kc = tessera.k_cnt[d], fc = tessera.f_cnt[b];
    for (i = 0; i < FS / CTL * 17u; i++) {
        mix_block(fk_out, CTL);
        pos = bar_n * 16u + beat_n * 4u + beat_pos * 4u / MIDI_BEAT_UNITS;
        if (pos < 128u) {
            if (tessera.k_cnt[d] != kc) kick[pos] = 1;
            if (tessera.f_cnt[b] != fc) hit[pos] = tessera.last_note[b];
        }
        kc = tessera.k_cnt[d], fc = tessera.f_cnt[b];
    }
    transport_req = 2;
    mix_block(fk_out, CTL);
    mix_block(fk_out, CTL);
}
static void kicks_test(void)
{
    static const uint8_t ORD[2][2] = {{0, 1}, {3, 0}};  /* (drums, bass: before it, after it) */
    static uint8_t k[128], own[128], h[128], k2[128];
    uint32_t o, i, on, off, same, after, n, kn;
    for (o = 0; o < 2u; o++) {
        uint32_t d = ORD[o][0], b = ORD[o][1];
        kicks_run(d, b, TESS_ENG_TURING, 0, k, own);
        kicks_run(d, b, TESS_ENG_TURING, TESS_FR_NOKICK, k2, h);
        for (on = off = same = kn = i = 0; i < 128u; i++) {
            kn += k2[i];
            on += h[i] && k2[i];
            off += own[i] && !k2[i] && !h[i];
            same += h[i] && h[i] == own[i];
        }
        for (n = i = 0; i < 128u; i++) n += h[i] != 0;
        CHECK(kn > 8u && n > 8u && !on && !off && same == n && !memcmp(k, k2, sizeof k),
              "NOKICK played, drums T%u, bass T%u: off all %u kicks, its other hits (%u) and their notes its own", d + 1u, b + 1u, kn, n);
        kicks_run(d, b, TESS_ENG_TURING, TESS_FR_AFTER, k2, h);
        for (on = after = n = i = 0; i < 128u; i++) {
            n += h[i] != 0;
            after += i && h[i] && k2[i - 1u];
            on += h[i] && k2[i];
        }
        CHECK(n > 8u && after == n && !on, "AFTER played, drums T%u, bass T%u: %u hits, each the step after a kick", d + 1u, b + 1u, n);
    }
}

/* a one-way source onto a CC at a negative AMOUNT: from the top down (KICK onto CC 7, the pump); up from 0 as before; with
 * an OFFSET (MAKE BED's) as before; a two-way source round 64 */
static int cc_now(void)
{
    uint32_t i;
    for (i = 0; i < 60u; i++) cord_tick();
    return cord_cc_was[0];
}
static void cc_run(uint32_t src, int amount, int offset, int *rest, int *kick)
{
    cord_t c = {0};
    cord_clear();
    c.src = (uint8_t)src, c.dst = CD_CC, c.dst_trk = 2, c.amount = (int8_t)amount, c.offset = (int8_t)offset;
    cord_set(0, &c);
    cord_cc_set(0, 7u);
    tessera.kick_at = 0;
    at(9, 0, 0);
    *rest = cc_now();
    tessera.kick_at = tess_beat_units();
    *kick = cc_now();
}
static void pump_test(void)
{
    int r, k, was = settings_midi_out;
    tessera_reset();
    song.playing = 1;
    settings_midi_out = MIDI_OUT_ALL;
    cc_run(CS_KICK, -50, 0, &r, &k);
    CHECK(r == 127 && k == 64, "KICK onto a CC at -50 %%: 127 at rest, 64 on the kick (%d, %d)", r, k);
    cc_run(CS_KICK, -100, 0, &r, &k);
    CHECK(r == 127 && k == 0, "  at -100 %%: down to 0 (%d, %d)", r, k);
    cc_run(CS_KICK, 50, 0, &r, &k);
    CHECK(r == 0 && k == 63, "  at +50 %%: from 0 up, as before (%d, %d)", r, k);
    cc_run(CS_KICK, -50, 100, &r, &k);
    CHECK(r == 127 && k == 64, "  with an OFFSET (MAKE BED's): as before (%d, %d)", r, k);
    cc_run(CS_BUSA, -50, 0, &r, &k);
    CHECK(r == 64, "  a two-way source (BUS A) rests at 64 (%d)", r);
    cord_clear();
    song.playing = 0;
    settings_midi_out = (uint8_t)was;
}

static void save_test(void)
{
    uint32_t n;
    tessera_reset();
    n = pack();
    CHECK(!load(proj_wire_u.raw, n) && !tsp_seen.at[TSP_GENRE], "nothing set: no TSP_GENRE");
    tessera.bd_into = 4, tessera.bd_bars = 4, tessera.bd_roll = 2, tessera.bd_cut = TESS_BD_CUT_BASS;
    tessera.evolve[3].follow = 1;
    tessera.follow_rhy[3] = TESS_FR_AFTER;
    tessera.follow_rhy[4] = TESS_FR_KICK;
    n = pack();
    tessera_reset();
    CHECK(!load(proj_wire_u.raw, n) && tsp_seen.len[TSP_GENRE] == 13u, "saved (13 bytes), read back");
    CHECK(tessera.bd_into == 4u && tessera.bd_bars == 4u && tessera.bd_roll == 2u && tessera.bd_cut == TESS_BD_CUT_BASS,
          "  BUILD: NEW, 16 bars, T2, BASS");
    CHECK(tessera.follow_rhy[3] == TESS_FR_AFTER && tessera.follow_rhy[4] == TESS_FR_KICK, "  T4 AFTER, T5 KICK");
    tessera_reset();
    CHECK(tessera.bd_bars == TESS_BD_BARS0 && !tessera.bd_into, "a new project: BUILD OFF, 4 bars");
}

/* genre tools 6 and 8 out of Tessera MIDI (2026-12-12): GROOVE ends at ACCNT, CHORD HIT at BUBBLE, a section's STAB (a
 * chop's BEAT) reads as OFFBEAT, TEMPO has no sheet, and nothing goes into TSP_GENRE2 */
static void g2_out_test(void)
{
    gen_chord_t g = {0};
    gen_sec_t sec = {0};
    uint32_t n;
    tessera_reset();
    CHECK(GP[G_GROOVE].max == 8 && !strcmp(GP[G_GROOVE].names[8], "ACCNT"), "no genre tools 6+8: GROOVE ends at ACCNT");
    CHECK(GEN_CH_HITS == 6u && TX_DESC[TX_CH_HIT].max == (int32_t)GEN_CH_BUBBLE, "  CHORD HIT ends at BUBBLE (no STAB)");
    sec.p0 = (uint8_t)(GEN_CH_BEAT << 5 | 1u << 7);    /* (Cosmati's snapshot of a STAB chord) */
    gen_chord_load(&g, &sec);
    CHECK(g.hit == GEN_CH_OFF, "  a section's STAB (a chop's BEAT) plays as OFFBEAT (%u)", g.hit);
    go_title("TEMPO");
    frame();
    hold(B_OCTUP);
    CHECK(pop.on != POP_SHEET, "  TEMPO: no Groove amount sheet");
    pop_close();
    n = pack();
    CHECK(!load(proj_wire_u.raw, n) && !tsp_seen.at[TSP_GENRE2], "  nothing saved in TSP_GENRE2");
}
#endif
#if TESS_GENRE2
static void groove_test(void)
{
    const param_desc_t *d = global_desc(G_GROOVE);
    tessera_reset();
    CHECK(d->max == 11 && !strcmp(d->names[9], "SHUF16") && !strcmp(d->names[10], "2STEP") && !strcmp(d->names[11], "JUNGLE"),
          "GROOVE: SHUF16, 2STEP, JUNGLE after ACCNT");
    CHECK(tessera.grv_amt == 100u && grv_byte(9, 1) == 0x6Au && grv_byte(9, 2) == 0x0Bu, "SHUF16 at 100 %%: the template");
    tessera.grv_amt = 50;
    CHECK(grv_byte(9, 1) == 0x3Bu, "  50 %%: half as late, half the accent (%02X)", (unsigned)grv_byte(9, 1));
    tessera.grv_amt = 0;
    CHECK(grv_byte(11, 0) == 0x0Cu && grv_byte(4, 1) == 0x0Cu, "  0 %%: none (as played, on time)");
}
static void hat_test(void)
{
    uint32_t k, lv, n[TESS_HR_LEVELS] = {0}, four = 0, fourlast = 1, two = 1, again = 1;
    tessera_reset();
    tessera.mode[0] = TESS_ENG_GRIDS;
    for (lv = 0; lv < TESS_HR_LEVELS; lv++) {
        tessera.hat_roll[0] = (uint8_t)lv;
        for (k = 0; k < 1600u; k++) {
            uint32_t r;
            seq_run_step[0] = k, fl_hits[0] = 0;
            r = tess_hat_roll(&trk[0], 0);
            n[lv] += r != 0u;
            if (lv == 1u && r && r != 2u) two = 0;
            if (r == 4u) four++, fourlast &= k % 16u >= 12u;
            if (r != tess_hat_roll(&trk[0], 0)) again = 0;
        }
    }
    CHECK(!n[0], "HAT ROLLS OFF: none");
    CHECK(n[1] > 100u && n[1] < 260u && two, "  SOME: about 1 hat in 10, 2 hits (%u of 1600)", n[1]);
    CHECK(n[2] > n[1] && n[3] > n[2] && n[3] < 900u, "  MORE, LOTS: more (%u, %u)", n[2], n[3]);
    CHECK(four && fourlast, "  LOTS: 4 hits only on a bar's last beat (%u)", four);
    CHECK(again, "  the same step, the same roll (SEED and step: replays the same)");
    fl_hits[0] = 3, seq_run_step[0] = 15;
    CHECK(!tess_hat_roll(&trk[0], 0), "  a FLOURISH or BUILD roll on the step: none of its own");
    {                                                   /* (the step: only the hat recorded, fl_hits its roll) */
        gen_out_t o;
        memset(&o, 0, sizeof o);
        o.parts = 7u;                                   /* (kick, snare, hat) */
        tessera.hat_roll[0] = 3;
        song.playing = 1;
        for (k = 0; k < 64u; k++) {
            seq_run_step[0] = k, fl_hits[0] = 0;
            if (tess_hat_roll(&trk[0], 0)) break;
        }
        fl_hits[0] = 0;
        seq_sub_begin(&trk[0]);
        tess_grids_play(&trk[0], 0, &o);
        CHECK(k < 64u && fl_hits[0] >= 2u && seq_sub[0].n == 1u && seq_sub[0].note[0] == gen_grids_note(&tessera.grids[0], 2),
              "  a rolled step: the hat alone repeats, x%u", fl_hits[0]);
        song.playing = 0;
    }
}
static void stab_test(void)
{
    gen_chord_t g = tessera.chord[0];
    gen_clock_t clk;
    gen_out_t o;
    gen_sec_t sec;
    uint32_t i, m = 0, v = 0;
    memset(&clk, 0, sizeof clk);
    clk.steps_per_bar = 16;
    g.hit = GEN_CH_STAB;
    g.bars = 3;                                         /* (a chord 4 bars long: no chord change within) */
    gen_chord_start(&g);
    for (i = 0; i < 32u; i++) {
        memset(&o, 0, sizeof o);
        gen_chord_tick(&g, &clk, &o);
        m |= (uint32_t)(o.gate != 0) << i;
        if (i == 2u) v = o.vel;
    }
    CHECK(m == 0x42444844u, "CHORD HIT STAB: the two-bar figure (%08X)", (unsigned)m);
    CHECK(v == 104u, "  the bar's first stab leads");
    CHECK(!strcmp(TX_N_CHHIT[GEN_CH_STAB], "STAB") && TX_DESC[TX_CH_HIT].max == (int32_t)GEN_CH_STAB, "  named STAB, the last");
    gen_chord_save(&g, &sec);
    g.hit = GEN_CH_HOLD;
    gen_chord_load(&g, &sec);
    CHECK(g.hit == GEN_CH_STAB && ((sec.p0 >> 5) & 3u) == GEN_CH_BEAT && (sec.p0 >> 7),
          "  a section's snapshot: a chop's BEAT, read back as STAB");
}
static void echo_test(void)
{
    track_t *t = &trk[0];
    uint32_t i, cc = 0, notes = 0, v[4] = {0};
    tessera_reset();
    t->p[P_MECHO] = 2, t->p[P_METIME] = 5, t->p[P_MEFADE] = 20, t->p[P_MEPIT] = 0;
    tessera.ecc[0] = 74;
    mfx_n = 0;
    mfx_on_at(0, 0, 60, 100, 100);
    mfx_on_at(0, 0, 64, 100, 100);                      /* (a chord's second note: no second set of CCs) */
    for (i = 0; i < mfx_n; i++) {
        if (mfx_q[i].ch & MO_KCC) { if (cc < 4u) v[cc] = mfx_q[i].vel; cc++; CHECK(mfx_q[i].note == 74u, "  CC 74"); }
        else if (mfx_q[i].vel) notes++;
    }
    CHECK(cc == 3u && v[0] == 100u && v[1] == 84u && v[2] == 68u, "ECHO CC: 100 with the note, -16 each echo (%u: %u %u %u)",
          cc, v[0], v[1], v[2]);
    CHECK(notes == 6u, "  the notes and 2 echoes each (%u)", notes);
    mfx_n = 0;
    tessera.ecc[0] = 0;
    tessera.e_loud[0] = 1;
    mfx_on_at(0, 0, 60, 100, 100);
    CHECK(mfx_n == 1u, "ECHO on LOUD: a soft note alone (%u)", mfx_n);
    mfx_n = 0;
    mfx_on_at(0, 0, 60, 120, 100);
    CHECK(mfx_n == 5u, "  an accented one thrown: 2 echoes (%u)", mfx_n);
    mfx_n = 0;
}
static void sheets2_test(void)
{
    char b[16];
    tessera_reset();
    go_title("TEMPO");
    frame();
    hold(B_OCTUP);
    CHECK(pop.on == POP_SHEET && pop.n == 1u && !strcmp(pop.rows[0].label, "Groove amount"), "TEMPO's sheet: Groove amount");
    pop.rows[0].value(b);
    CHECK(!strcmp(b, "100%"), "  100%% (%s)", b);
    pop.rows[0].turn(-30);
    CHECK(tessera.grv_amt == 70u, "  turned: 70");
    pop_close();                                        /* (ECHO CC and LOUD: no sheet; Tessera MIDI's ECHO page had it) */
}
static void save2_test(void)
{
    uint32_t n;
    tessera_reset();
    n = pack();
    CHECK(!load(proj_wire_u.raw, n) && !tsp_seen.at[TSP_GENRE2], "nothing set: no TSP_GENRE2");
    song.g[G_GROOVE] = 10;
    tessera.grv_amt = 70;
    tessera.hat_roll[2] = 2;
    tessera.chord[3].hit = GEN_CH_STAB;
    tessera.ecc[1] = 74, tessera.ecc_open[1] = 90, tessera.ecc_step[1] = -20, tessera.e_loud[1] = 1;
    n = pack();
    tessera_reset();
    song.g[G_GROOVE] = 0;
    CHECK(!load(proj_wire_u.raw, n) && tsp_seen.len[TSP_GENRE2] == 50u && !tsp_seen.at[TSP_CHOP], "saved (50 bytes, no TSP_CHOP), read back");
    CHECK(song.g[G_GROOVE] == 10 && tessera.grv_amt == 70u && tessera.hat_roll[2] == 2u && tessera.chord[3].hit == GEN_CH_STAB,
          "  GROOVE 2STEP 70 %%, T3 HAT ROLLS MORE, T4 STAB");
    CHECK(tessera.ecc[1] == 74u && tessera.ecc_open[1] == 90u && tessera.ecc_step[1] == -20 && tessera.e_loud[1] == 1u,
          "  T2 ECHO CC 74 from 90, -20 an echo, LOUD");
    {                                                   /* (what older firmware reads: GROOVE OFF, the chord OFFBEAT) */
        const uint8_t *m = proj_wire_u.raw + tsp_seen.at[TSP_META];
        CHECK(tsp_u16_at(m + 4u + 2u * G_GROOVE) == 0u, "  the global part: GROOVE OFF for older firmware");
    }
    tessera_reset();
    CHECK(tessera.grv_amt == 100u && !tessera.ecc[1] && tessera.ecc_open[1] == TESS_ECC_OPEN0, "a new project: 100 %%, no ECHO CC");
}
#endif

int main(void)
{
    ui_power_on();
#if TESSERA_MIDI_ONLY
    phrase_test();
    forms_test();
    sheet_test();
    build_test();
    follow_test();
    kick_test();
    kicks_test();
    pump_test();
    save_test();
    g2_out_test();
#endif
#if TESS_GENRE2
    groove_test();
    hat_test();
    stab_test();
    echo_test();
    sheets2_test();
    save2_test();
#endif
    printf("%s\n", fails ? "TM GENRE TEST FAILED" : "tm genre test: ok");
    return fails != 0;
}
