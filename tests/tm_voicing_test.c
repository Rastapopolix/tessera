/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's chords and voices (B3, chord.c, midi_out.c): six-note chords (CHORD_MAX 6) and the new qualities
 * (9TH 11TH 13TH MIN9 DIM AUG M7B5 6/9) with their names; VOIC DROP2 / DROP3 and SPREAD (SCL > CHORD). Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <stdlib.h>

/* the project now, into proj_wire_u, and read back as a load (was generate.c's gen_pack_now / gen_load: Tessera MIDI
 * has no GENERATE) */
static uint32_t rt_pack(void)
{
    project_capture(&proj_scratch);
    proj_wire_gen++;
    return tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
}
static int rt_load(const uint8_t *raw, uint32_t len)   /* 0 loaded */
{
    if (!tsp_valid(raw, len)) return 1;
    if (project_restore_runtime(&proj_scratch)) return 1;
    tsp_restore(raw);
    ui.force = 1;
    return 0;
}

#if !TESSERA_MIDI_ONLY || CHORD_MAX != 6
#error "tm_voicing_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* the chord `mode` on note root of track 0 as it plays now -> its notes as text "48 52 55" and its name */
static uint32_t vt_chord(uint32_t mode, uint32_t root, char *notes, char *name)
{
    uint8_t out[CHORD_MAX];
    int32_t r;
    uint16_t mask;
    uint32_t n = chord_make_as(&trk[0], mode, root, out, &r, &mask), i;
    notes[0] = 0;
    for (i = 0; i < n; i++) sprintf(notes + strlen(notes), i ? " %u" : "%u", out[i]);
    chord_name(name, (uint32_t)r % 12u, mask);
    return n;
}

static void qualities(void)
{
    static const struct { uint8_t mode; const char *notes, *name; } Q[] = {
        {CH_9, "48 52 55 58 62", "C9"}, {CH_11, "48 55 58 62 65", "C11"}, {CH_13, "48 52 55 58 62 69", "C13"},
        {CH_MIN9, "48 51 55 58 62", "Cm9"}, {CH_DIM, "48 51 54", "Cdim"}, {CH_AUG, "48 52 56", "Caug"},
        {CH_M7B5, "48 51 54 58", "Cm7b5"}, {CH_69, "48 52 55 57 62", "C6/9"},
        {CH_DOM7, "48 52 55 58", "C7"}, {CH_ADD9, "48 52 55 62", "Cadd9"}, {CH_MAJ6, "48 52 55 57", "C6"},
    };
    char notes[40], name[12];
    for (uint32_t i = 0; i < sizeof Q / sizeof Q[0]; i++) {
        vt_chord(Q[i].mode, 48, notes, name);
        CHECK(!strcmp(notes, Q[i].notes) && !strcmp(name, Q[i].name), "%-5s on C3: %s (%s), want %s (%s)",
              N_CHRD[Q[i].mode], notes, name, Q[i].notes, Q[i].name);
    }
    trk[0].p[P_VOIC] = VC_BASS;                         /* +OCT on a six-note chord: the fifth goes, the root below */
    vt_chord(CH_13, 48, notes, name);
    CHECK(!strcmp(notes, "36 48 52 58 62 69"), "13TH +OCT: %s", notes);
    trk[0].p[P_VOIC] = VC_CLOSE;
    CHECK(sizeof N_CHRD / sizeof N_CHRD[0] == CH_N && !strcmp(N_CHRD[CH_69], "6/9"), "CHRD's names: %u", (unsigned)CH_N);
}

/* MIDI OUT, as the USB side takes it: each event's status and note (velocity 0: an off) */
#define LOG_MAX 4096u
static uint32_t lg[LOG_MAX], ln;
static int32_t blk_out[2u * CTL];
static void drain(void) { for (; mo_r != mo_w; mo_r++) if (ln < LOG_MAX) lg[ln++] = midi_out_q[mo_r % MQ]; }
static void blocks(uint32_t n) { while (n--) { mix_block(blk_out, CTL); drain(); } }
static uint32_t st(uint32_t i) { return lg[i] >> 8 & 0xFFu; }
static uint32_t d1(uint32_t i) { return lg[i] >> 16 & 0x7Fu; }
static uint32_t d2(uint32_t i) { return lg[i] >> 24; }
static int is_on(uint32_t i) { return (st(i) & 0xF0u) == 0x90u && d2(i); }
static int is_off(uint32_t i) { return (st(i) & 0xF0u) == 0x80u || ((st(i) & 0xF0u) == 0x90u && !d2(i)); }
static uint32_t ons(uint32_t ch, uint32_t note)  /* the ons of note on channel ch (0..15) */
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < ln; i++) n += is_on(i) && (st(i) & 15u) == ch && d1(i) == note;
    return n;
}
static uint32_t ons_all(void) { uint32_t n = 0; for (uint32_t i = 0; i < ln; i++) n += (uint32_t)is_on(i); return n; }
static int balanced(void)                         /* every on ended by an off on its channel */
{
    static uint16_t on[16][128];
    uint32_t c, k, n = 0;
    memset(on, 0, sizeof on);
    for (uint32_t i = 0; i < ln; i++) {
        if (is_on(i)) on[st(i) & 15u][d1(i)]++;
        else if (is_off(i) && on[st(i) & 15u][d1(i)]) on[st(i) & 15u][d1(i)]--;
    }
    for (c = 0; c < 16u; c++) for (k = 0; k < 128u; k++) n += on[c][k];
    return !n;
}
static void midi_reset(void)
{
    blocks(400);
    mo_r = mo_w = 0; mo_blk = 0; ln = 0; usb.config = 1;
    settings_midi_out = MIDI_OUT_ALL;
    song.g[G_ROUTE] = 0;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    memset(tessera.midi_tr, 0, sizeof tessera.midi_tr);
}
/* key k (its note kb_note) down on track 0, the blocks, up */
static void key(uint32_t k, uint32_t note)
{
    kb_note[k] = (uint8_t)note;
    key_on(k, &trk[0]);
    blocks(400);
    key_off(k, &trk[0]);
    blocks(400);
    if (getenv("VT_LOG")) {
        printf("  key %u:", note);
        for (uint32_t i = 0; i < ln; i++) printf(" %02x/%u/%u", st(i), d1(i), d2(i));
        printf("  held %08x %08x\n", midi_out_held[0][1], midi_out_held[0][2]);
    }
}

/* BASS (SCL > CHORD's KNOB 4) and BASS CH (FX > CHANNELS): the root below the chord, on its channel */
static void bass(void)
{
    char notes[40], name[12];
    trk[0].p[P_CHRD] = CH_MAJ7;
    tessera.ch_bass[0] = 1;
    vt_chord(CH_MAJ7, 60, notes, name);
    CHECK(!strcmp(notes, "48 60 64 67 71") && !strcmp(name, "Cmaj7"), "BASS -1 OCT: %s (%s)", notes, name);
    tessera.ch_bass[0] = 2;
    vt_chord(CH_MAJ7, 60, notes, name);
    CHECK(!strcmp(notes, "36 60 64 67 71"), "BASS -2 OCT: %s", notes);
    trk[0].p[P_VOIC] = VC_DROP2;                        /* (below the dropped note too) */
    tessera.ch_bass[0] = 1;
    vt_chord(CH_MAJ7, 60, notes, name);
    CHECK(!strcmp(notes, "48 55 60 64 71"), "BASS under DROP2: %s", notes);
    trk[0].p[P_VOIC] = VC_CLOSE;
    vt_chord(CH_13, 60, notes, name);                   /* (six notes: the fifth goes) */
    CHECK(!strcmp(notes, "48 60 64 70 74 81"), "BASS on a six-note 13TH: %s", notes);
    CHECK(vt_chord(CH_OFF, 60, notes, name) == 1u, "CHRD OFF: no bass, %s", notes);
    trk[0].p[P_VOICE] = V_MONO;
    CHECK(vt_chord(CH_MAJ7, 60, notes, name) == 1u, "MONO: no bass, %s", notes);
    trk[0].p[P_VOICE] = V_POLY;

    midi_reset();                                       /* the keys: the bass on BASS CH, the rest on the track's */
    tessera.midi_ch[0] = 3;                             /* (channel 3: 2 here) */
    tessera.ch_bassch[0] = 10;
    key(5, 60);
    CHECK(ons(9, 48) == 1u && ons(2, 60) == 1u && ons(2, 64) == 1u && ons(2, 71) == 1u && ons(2, 48) == 0u &&
          ons_all() == 5u && balanced(), "a key: bass 48 on ch 10, the chord on ch 3, every off on its on's channel");
    midi_reset();
    tessera.midi_ch[0] = 3;
    tessera.ch_bassch[0] = 0;                           /* SAME */
    key(5, 60);
    CHECK(ons(2, 48) == 1u && ons_all() == 5u && balanced(), "BASS CH SAME: the bass on the track's channel");
    midi_reset();
    tessera.ch_bass[0] = 0;
    tessera.ch_bassch[0] = 10;
    key(5, 60);
    CHECK(ons_all() == 4u && ons(9, 48) == 0u && ons(9, 60) == 0u, "BASS OFF: nothing on BASS CH (%u)", ons_all());

    midi_reset();                                       /* the CHORD generator */
    tessera.midi_ch[0] = 1;
    tessera.ch_bass[0] = 1;
    tessera_param_set(0, TX_MODE, TESS_ENG_CHORD);
    tessera.chord[0].hit = GEN_CH_BEAT;
    song.g[G_BPM] = 120;
    transport_req = 1;
    blocks(44100u / CTL * 2u);
    transport_req = 2;
    blocks(64);
    stop_transport();
    blocks(64);
    {
        uint32_t lowc = 0, bassn = 0, others = 0;
        for (uint32_t i = 0; i < ln; i++)
            if (is_on(i)) { if ((st(i) & 15u) == 9u) bassn++, lowc += d1(i) < 48u; else others++; }
        CHECK(bassn >= 4u && others >= 3u * bassn && lowc == bassn && balanced(),
              "CHORD BEAT: a bass note a strike on ch 10 (%u), the chord on ch 1 (%u), balanced", bassn, others);
    }
    tessera_param_set(0, TX_MODE, TESS_ENG_OFF);
    tessera.ch_bass[0] = 0;
    tessera.ch_bassch[0] = 0;
    trk[0].p[P_CHRD] = CH_OFF;
    go_page(GR_CHORD);                                  /* the pages: KNOB 4 BASS, FX > CHANNELS' KNOB 3 BASS CH */
    turn(EN_K4, 1);
    CHECK(tessera.ch_bass[0] == 1u, "CHORD's KNOB 4: BASS -1 OCT");
    tessera.ch_bass[0] = 0;
    for (uint32_t i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, "CHANNELS")) { ui.home = 0; ui.page = (uint8_t)i; page_entered(); }
    turn(EN_K3, 3);
    CHECK(str_eq(cur_page()->title, "CHANNELS") && tessera.ch_bassch[0] == 3u, "CHANNELS' KNOB 3: BASS CH 3 (%u)",
          tessera.ch_bassch[0]);
    help_find(2);
    CHECK(help.pid == PID_TESS(TX_CH_BASSCH), "its help: BASS CH's");
    tessera.ch_bassch[0] = 0;
    {                                                   /* KNOB 4: MIDI CH, the selected track's only (MIDI OUT's) */
        uint8_t was[TESSERA_TRACKS];
        uint32_t same = 1;
        memcpy(was, tessera.midi_ch, sizeof was);
        turn(EN_K4, 3);
        for (uint32_t k = 1; k < TESSERA_TRACKS; k++) same &= tessera.midi_ch[k] == was[k];
        CHECK(tessera.midi_ch[0] == was[0] + 3u && same, "CHANNELS' KNOB 4: T1's MIDI CH %u to %u, the others kept",
              was[0], tessera.midi_ch[0]);
        CHECK(midi_out_channel(&trk[0]) == was[0] + 2u, "its notes go out on channel %u", midi_out_channel(&trk[0]) + 1u);
        help_find(3);
        CHECK(help.pid == PID_TESS(TX_MIDI_CH), "its help: MIDI OUT CHANNEL's");
        song.sel = 1;
        turn(EN_K4, 2);
        CHECK(tessera.midi_ch[1] == was[1] + 2u && tessera.midi_ch[0] == was[0] + 3u,
              "T2 selected: KNOB 4 sets T2's (%u), T1's kept (%u)", tessera.midi_ch[1], tessera.midi_ch[0]);
        song.sel = 0;
        memcpy(tessera.midi_ch, was, sizeof was);
    }
}

/* the channel note's (last) on went out on, 16: none */
static uint32_t chan_of(uint32_t note)
{
    uint32_t c = 16;
    for (uint32_t i = 0; i < ln; i++) if (is_on(i) && d1(i) == note) c = st(i) & 15u;
    return c;
}
/* FX > CHANNELS' SPREAD over COUNT channels: CHORD a chord note a channel, ROUND the next free one; MONO stays; a
 * microtonal POLY track bends each note on its channel */
static void spread(void)
{
    track_t *t = &trk[0];
    uint32_t i, c[4];
    midi_reset();
    tessera.midi_ch[0] = 2;                             /* (channel 2: 1 here) */
    t->p[P_CHRD] = CH_MAJ7;
    tessera.ch_rr[0] = TESS_RR_CHORD;
    tessera.ch_rrn[0] = 4;
    key(5, 60);
    CHECK(chan_of(60) == 1u && chan_of(64) == 2u && chan_of(67) == 3u && chan_of(71) == 4u && balanced(),
          "CHORD over 4: 60 64 67 71 on ch 2 3 4 5 (%u %u %u %u), balanced", chan_of(60) + 1u, chan_of(64) + 1u,
          chan_of(67) + 1u, chan_of(71) + 1u);
    midi_reset();
    tessera.midi_ch[0] = 2;
    tessera.ch_rrn[0] = 2;
    key(5, 60);
    CHECK(chan_of(60) == 1u && chan_of(64) == 2u && chan_of(67) == 1u && chan_of(71) == 2u && balanced(),
          "CHORD over 2: ch 2 3 2 3");
    midi_reset();
    tessera.midi_ch[0] = 2;
    tessera.ch_rrn[0] = 4;
    tessera.ch_bass[0] = 1;
    tessera.ch_bassch[0] = 12;
    key(5, 60);
    CHECK(chan_of(48) == 11u && chan_of(60) == 1u && chan_of(64) == 2u && chan_of(71) == 4u && balanced(),
          "CHORD with BASS on ch 12: the bass there, the chord from ch 2 on");
    midi_reset();
    tessera.midi_ch[0] = 2;
    tessera.ch_bassch[0] = 0;                           /* (BASS on the track's own: counted, ch 2, the root ch 3) */
    key(5, 60);
    CHECK(chan_of(48) == 1u && chan_of(60) == 2u && chan_of(67) == 4u && chan_of(71) == 1u && balanced(), "CHORD with BASS SAME: 48 on ch 2, round past 4: 71 on ch 2");
    tessera.ch_bass[0] = 0;

    midi_reset();                                       /* ROUND: the next free channel */
    tessera.midi_ch[0] = 2;
    t->p[P_CHRD] = CH_OFF;
    tessera.ch_rr[0] = TESS_RR_ROUND;
    tessera.ch_rrn[0] = 3;
    for (i = 0; i < 3u; i++) { midi_out_note(t, 60u + i, 100); blocks(50); }
    midi_out_note(t, 61, 0);
    blocks(50);
    midi_out_note(t, 70, 100);                          /* (2, 3, 4 taken, 3 freed: 3) */
    blocks(50);
    for (i = 0; i < 4u; i++) c[i] = chan_of(i < 3u ? 60u + i : 70u);
    midi_out_note(t, 71, 100);                          /* (all busy: the next in turn, 4) */
    blocks(50);
    CHECK(c[0] == 1u && c[1] == 2u && c[2] == 3u && c[3] == 2u && chan_of(71) == 3u, "ROUND over 3: ch %u %u %u, then "
          "the freed %u, then all busy: %u", c[0] + 1u, c[1] + 1u, c[2] + 1u, c[3] + 1u, chan_of(71) + 1u);
    midi_out_flush(0);
    blocks(50);
    CHECK(balanced(), "ROUND: every off on its note's channel");
    midi_reset();
    tessera.midi_ch[0] = 2;
    t->p[P_VOICE] = V_MONO;                             /* MONO: one channel */
    for (i = 0; i < 3u; i++) { midi_out_note(t, 60u + i, 100); blocks(50); midi_out_note(t, 60u + i, 0); blocks(50); }
    CHECK(chan_of(60) == 1u && chan_of(61) == 1u && chan_of(62) == 1u && balanced(), "MONO: SPREAD left out");
    t->p[P_VOICE] = V_POLY;

    midi_reset();                                       /* 19EDO, POLY, ROUND: each note bent on its own channel */
    tessera.midi_ch[0] = 2;
    t->p[P_SCALE] = 26;
    {
        uint32_t ok = micro_active(t), bends = 0, centred = 1;
        int32_t bend[16];
        for (i = 0; i < 16u; i++) bend[i] = 8192;
        for (i = 0; i < 3u; i++) { midi_out_note(t, 61u + i, 100); blocks(50); }
        for (i = 0; i < 3u; i++) { midi_out_note(t, 61u + i, 0); blocks(50); }
        for (i = 0; i < ln; i++) {
            uint32_t ch = st(i) & 15u;
            if ((st(i) & 0xF0u) == 0xE0u) { bend[ch] = (int32_t)(d1(i) | d2(i) << 7); bends++; }
            else if (is_on(i)) {                        /* (its pitch: the semitone and its channel's bend) */
                int32_t p = (int32_t)d1(i) * 10000 + (bend[ch] - 8192) * 2 * 10000 / 8192, want = micro_pitch(t, (int32_t)(61u + (ch - 1u)));
                ok &= ch >= 1u && ch <= 3u && p - want <= 150 && want - p <= 150;
            }
        }
        midi_out_flush(0);
        blocks(50);
        for (i = 0; i < ln; i++) if ((st(i) & 0xF0u) == 0xE0u) bend[st(i) & 15u] = (int32_t)(d1(i) | d2(i) << 7);
        for (i = 0; i < 16u; i++) centred &= bend[i] == 8192;
        CHECK(ok && bends >= 2u && centred && balanced(), "19EDO POLY over 3 channels: each degree at its pitch on its "
              "own channel (%u bends), all centred after", bends);
    }
    t->p[P_SCALE] = 1;
    tessera.ch_rr[0] = 0;
    tessera.ch_rrn[0] = 0;
}

/* DROP2 / DROP3 (VOIC), SPREAD (SCL > CHORD's third knob, TX_CH_SPREAD) */
static void voicings(void)
{
    static const struct { uint8_t mode, voic, spread; const char *notes; } V[] = {
        {CH_MAJ7, VC_DROP2, 0, "43 48 52 59"}, {CH_MAJ7, VC_DROP3, 0, "40 48 55 59"}, {CH_MAJ, VC_DROP2, 0, "40 48 55"},
        {CH_MAJ, VC_DROP3, 0, "40 48 55"}, {CH_9, VC_DROP2, 0, "46 48 52 55 62"},
        {CH_MAJ, VC_CLOSE, 1, "48 52 67"}, {CH_MAJ, VC_CLOSE, 2, "48 64 79"}, {CH_MAJ7, VC_CLOSE, 3, "48 64 79 95"},
        {CH_MAJ7, VC_CLOSE, 1, "48 52 67 71"}, {CH_MAJ7, VC_DROP2, 1, "43 48 64 71"}, {CH_MAJ, VC_CLOSE, 0, "48 52 55"},
    };
    char notes[40], name[12];
    for (uint32_t i = 0; i < sizeof V / sizeof V[0]; i++) {
        trk[0].p[P_VOIC] = V[i].voic;
        tessera.ch_spread[0] = V[i].spread;
        vt_chord(V[i].mode, 48, notes, name);
        CHECK(!strcmp(notes, V[i].notes), "%s %s SPREAD %u: %s, want %s", N_CHRD[V[i].mode], N_VOIC[V[i].voic],
              V[i].spread, notes, V[i].notes);
    }
    trk[0].p[P_VOIC] = VC_CLOSE;
    tessera.ch_spread[0] = 0;
    trk[0].p[P_VOICE] = V_MONO;                         /* one voice: the root, whatever SPREAD says */
    tessera.ch_spread[0] = 2;
    CHECK(vt_chord(CH_MAJ7, 48, notes, name) == 1u && !strcmp(notes, "48"), "MONO with SPREAD: the root, %s", notes);
    trk[0].p[P_VOICE] = V_POLY;
    tessera.ch_spread[0] = 0;
    /* the page: SCL > CHORD's KNOB 3 turns SPREAD, its help is SPREAD's */
    song.sel = 0;
    go_page(GR_CHORD);
    turn(EN_K3, 1);
    turn(EN_K3, 1);
    CHECK(tessera.ch_spread[0] == 2u, "CHORD's KNOB 3: SPREAD %u", tessera.ch_spread[0]);
    help_find(2);
    CHECK(help.pid == PID_TESS(TX_CH_SPREAD), "CHORD's KNOB 3: SPREAD's help");
    turn(EN_K3, -5);
    CHECK(tessera.ch_spread[0] == 0u, "SPREAD back to OFF");
    turn(EN_K2, 9);
    CHECK(trk[0].p[P_VOIC] == VC_DROP3, "KNOB 2: VOIC up to DROP3 (%d)", trk[0].p[P_VOIC]);
    trk[0].p[P_VOIC] = VC_CLOSE;
}

/* MOVE BY STEPS' type and inversion a step (the STEPS page, OCT- held): played strike by strike, turned, saved */
/* two seconds of PLAY at 120 BPM on track 0 -> each strike's notes (got[i]: "48 51 55"), their number */
static uint32_t strikes(char got[8][32])
{
    uint32_t i, n = 0, inrun = 0;
    midi_reset();
    tessera.midi_ch[0] = 1;
    song.g[G_BPM] = 120;
    transport_req = 1;
    blocks(44100u / CTL * 2u);
    transport_req = 2;
    blocks(64);
    stop_transport();
    blocks(64);
    memset(got, 0, 8 * 32);
    for (i = 0; i < ln && n < 8u; i++) {                /* (a strike: the ons in a row) */
        if (is_on(i)) {
            sprintf(got[n] + strlen(got[n]), inrun ? " %u" : "%u", d1(i));
            inrun = 1;
        } else if (inrun) inrun = 0, n++;
    }
    return n;
}
static void step_types(void)
{
    static uint8_t rec[TSP_MAX];
    char got[8][32];
    uint32_t i, n = 0, len;
    midi_reset();
    tessera.midi_ch[0] = 1;
    trk[0].p[P_CHRD] = CH_OFF;
    tessera_param_set(0, TX_MODE, TESS_ENG_CHORD);
    tessera.chord[0].hit = GEN_CH_BEAT;
    tessera.chord[0].prog = GEN_CH_DRONE;
    tessera.ch_by[0] = TESS_CB_STEPS;
    tessera_param_set(0, TX_CH_SLEN, 2);
    memset(tessera.ch_stp[0], 0, TESS_CH_SLEN);
    memset(tessera.ch_sq[0], 0, TESS_CH_SLEN);
    tessera.ch_sq[0][0] = CH_MIN7;                      /* step 1 a MIN7, step 2 the chord's own, INV1 */
    tessera.ch_sq[0][1] = 1u << TESS_SQ_INV;
    tessera.ch_stp[0][1] = 2;                           /* (and step 2 up 2: MOVE BY STEPS) */
    n = strikes(got);
    CHECK(n >= 4u && !strcmp(got[0], "48 51 55 58") && !strcmp(got[1], "54 57 62") && !strcmp(got[2], "48 51 55 58") &&
          balanced(), "MOVE BY STEPS: MIN7, then +2 and INV1, round: [%s] [%s] [%s]", got[0], got[1], got[2]);
    tessera.ch_by[0] = TESS_CB_UP2;                     /* MOVE BY off STEPS (WHEN OFF): TYPE and INV still, no +2 */
    tessera.ch_when[0] = 0;
    n = strikes(got);
    CHECK(n >= 4u && !strcmp(got[0], "48 51 55 58") && !strcmp(got[1], "52 55 60") && !strcmp(got[2], "48 51 55 58") &&
          balanced(), "MOVE BY +2 ST: the steps' TYPE and INV play, their transpose not: [%s] [%s] [%s]", got[0], got[1],
          got[2]);
    tessera.chord[0].hit = GEN_CH_HOLD;                 /* HOLD: one strike, as the chord is */
    n = strikes(got);
    CHECK(n >= 1u && !strcmp(got[0], "48 52 55"), "HOLD: no step's type, [%s]", got[0]);
    tessera.chord[0].hit = GEN_CH_BEAT;
    tessera.ch_by[0] = TESS_CB_STEPS;
    tessera.ch_stp[0][1] = 0;
    /* the page, OCT- held: KNOB 2 the step's TYPE, KNOB 3 its INV */
    memset(tessera.ch_sq[0], 0, TESS_CH_SLEN);
    go_page(GR_CHSTEPS);
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    frame();
    for (i = 0; i < 4u; i++) turn(EN_K2, 1);
    for (i = 0; i < 2u; i++) turn(EN_K3, 1);
    help_find(1);
    i = help.hp == HP_CH_STYPE;
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    CHECK((tessera.ch_sq[0][0] & TESS_SQ_TYPE) == 4u && tessera.ch_sq[0][0] >> TESS_SQ_INV == 2u && i && !ui.home &&
          cur_page()->graph == GR_CHSTEPS, "OCT- held: KNOB 2 TYPE %s, KNOB 3 INV2, its help; the page stays",
          N_CHRD[tessera.ch_sq[0][0] & TESS_SQ_TYPE]);
    turn(EN_K2, 1);                                     /* (OCT- up: KNOB 2 the transpose again) */
    CHECK(tessera.ch_stp[0][0] == 1 && (tessera.ch_sq[0][0] & TESS_SQ_TYPE) == 4u, "OCT- up: KNOB 2 the transpose");
    tessera.ch_stp[0][0] = 0;
    tessera.ch_sq[3][15] = CH_69 | 3u << TESS_SQ_INV;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.ch_sq, 0, sizeof tessera.ch_sq);
    CHECK(len && !rt_load(rec, len) && tessera.ch_sq[3][15] == (CH_69 | 3u << TESS_SQ_INV) &&
          tessera.ch_sq[0][0] == (4u | 2u << TESS_SQ_INV), "saved and read back (TSP_CHSQI)");
    memset(tessera.ch_sq, 0, sizeof tessera.ch_sq);
    tessera_param_set(0, TX_MODE, TESS_ENG_OFF);
    tessera.ch_by[0] = 0;
}

/* CHANNELS' SPREAD CHORD on recorded steps: a step's notes as a chord, from the lowest up; a single note on the track's */
static void step_spread(void)
{
    char got[8][32];
    track_t *t = &trk[0];
    tessera_param_set(0, TX_MODE, TESS_ENG_OFF);
    t->p[P_CHRD] = CH_OFF;
    memset(t->step, 0, sizeof t->step);
    t->step[0].note[0] = 67, t->step[0].note[1] = 60, t->step[0].note[2] = 64, t->step[0].n = 3;   /* (unsorted) */
    t->step[2].note[0] = 72, t->step[2].n = 1;
    t->step[0].time = t->step[2].time = ST_NOTE;
    t->step[0].vel = t->step[2].vel = 100;
    t->p[P_SLEN] = 4; t->p[P_SGATE] = 64; t->p[P_AMODE] = 0;
    tessera.ch_rr[0] = TESS_RR_CHORD;
    tessera.ch_rrn[0] = 4;
    strikes(got);                                       /* (track 0 on channel 1: 0 here) */
    CHECK(chan_of(60) == 0u && chan_of(64) == 1u && chan_of(67) == 2u && chan_of(72) == 0u && balanced(),
          "a step's chord over 4 channels: 60 64 67 on ch 1 2 3 (%u %u %u), a single note on ch 1 (%u)",
          chan_of(60) + 1u, chan_of(64) + 1u, chan_of(67) + 1u, chan_of(72) + 1u);
    tessera.ch_rr[0] = 0;
    tessera.ch_rrn[0] = 0;
    memset(t->step, 0, sizeof t->step);
}

/* CHRD USER, the palette: key by key in the scale, the track's CHORD USER chords in turn, an octave up each round */
static uint32_t pal_chord(uint32_t note, char *notes)
{
    uint8_t out[CHORD_MAX];
    int32_t r;
    uint16_t mask;
    uint32_t n = chord_make(&trk[0], note, out, &r, &mask), i;
    notes[0] = 0;
    for (i = 0; i < n; i++) sprintf(notes + strlen(notes), i ? " %u" : "%u", out[i]);
    return n;
}
static void palette(void)
{
    static const struct { uint8_t note; const char *notes; } P[] = {
        {48, "48 52 55"}, {50, "53 57 60 64"}, {52, "55 59 62 65"}, {53, "57 60 64"}, {55, "60 64 67"},
        {49, "48 52 55"}, {47, "45 48 52"}, {60, "69 72 76"},
    };
    gen_chord_t *g = &tessera.chord[0];
    char notes[40];
    uint32_t i;
    trk[0].p[P_CHRD] = CH_PAL;
    trk[0].p[P_SCALE] = 1;
    trk[0].p[P_ROOT] = 0;
    g->ulen = 0;
    pal_chord(50, notes);
    CHECK(!strcmp(notes, "50 53 57"), "USER with no USER chords: DIA3 on the key, %s", notes);
    g->ulen = 4;
    g->user[0] = 0, g->user[1] = 3, g->user[2] = 4, g->user[3] = 5;
    g->uq[0] = 0, g->uq[1] = CH_MAJ7, g->uq[2] = CH_DOM7, g->uq[3] = 0;
    for (i = 0; i < sizeof P / sizeof P[0]; i++) {
        pal_chord(P[i].note, notes);
        CHECK(!strcmp(notes, P[i].notes), "USER: key %u plays %s, want %s", P[i].note, notes, P[i].notes);
    }
    midi_reset();                                       /* the keys themselves: key 2 (D3) is the second, Fmaj7 */
    key(5, 50);
    CHECK(ons_all() == 4u && ons(0, 53) == 1u && ons(0, 64) == 1u && balanced(), "a key: Fmaj7 out, balanced");
    tessera_chord_card(0, 1, TESS_CC_TYPE, 40);         /* (a USER chord's type: never USER itself) */
    CHECK(g->uq[1] == CH_QMAX && CH_QMAX == CH_69, "a USER chord's TYPE stops at 6/9");
    g->ulen = 0;
    trk[0].p[P_CHRD] = CH_OFF;
}

/* saved with the project (TSP_TMVOX) and read back; none: all off */
static void saved(void)
{
    static uint8_t rec[TSP_MAX];
    uint32_t len;
    tessera.ch_spread[0] = 2, tessera.ch_bass[0] = 1, tessera.ch_bassch[0] = 16, tessera.ch_rr[0] = TESS_RR_ROUND;
    tessera.ch_rrn[6] = 8, tessera.ch_rr[6] = TESS_RR_CHORD;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.ch_spread, 0, sizeof tessera.ch_spread); memset(tessera.ch_bass, 0, sizeof tessera.ch_bass);
    memset(tessera.ch_bassch, 0, sizeof tessera.ch_bassch); memset(tessera.ch_rr, 0, sizeof tessera.ch_rr);
    memset(tessera.ch_rrn, 0, sizeof tessera.ch_rrn);
    CHECK(len && !rt_load(rec, len) && tessera.ch_spread[0] == 2u && tessera.ch_bass[0] == 1u && tessera.ch_bassch[0] == 16u &&
          tessera.ch_rr[0] == TESS_RR_ROUND && tessera.ch_rrn[6] == 8u && tessera.ch_rr[6] == TESS_RR_CHORD &&
          !tessera.ch_rrn[0] && !tessera.ch_spread[6], "saved and read back: T1's and T7's voices");
    memset(tessera.ch_spread, 0, sizeof tessera.ch_spread); memset(tessera.ch_bass, 0, sizeof tessera.ch_bass);
    memset(tessera.ch_bassch, 0, sizeof tessera.ch_bassch); memset(tessera.ch_rr, 0, sizeof tessera.ch_rr);
    memset(tessera.ch_rrn, 0, sizeof tessera.ch_rrn);
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.ch_bass[3] = 2;
    CHECK(len && !rt_load(rec, len) && !tsp_seen.at[TSP_TMVOX] && !tessera.ch_bass[3],
          "all off: no part saved, and a record without it reads as all off");
}

int main(void)
{
    ui_power_on();
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_ROOT] = 0;
    qualities();
    voicings();
    bass();
    spread();
    step_types();
    step_spread();
    palette();
    saved();
    printf(fails ? "tm voicing test: %d FAILED\n" : "tm voicing test: ok\n", fails);
    return fails != 0;
}
