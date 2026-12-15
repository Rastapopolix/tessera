/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's arp (B3b, arp_tm.c): the ARP page as ever with every new setting 0 (against the old arp's own output),
 * the new MODEs, OCT to 8 and OCT MODE, FAST (its rate whatever the tempo, its gates, TIE on a LEGATO track), RESTART,
 * the arp steps (rests, offsets, ratchets, accents, gates), FROM another track; saved; the pages. Built as Tessera MIDI
 * by tests/run_tests.sh. -DARP_LEGACY=1 builds only the first part, which runs on the old arp too: its hash is
 * LEGACY_HASH below, taken at feat/tessera-midi e7318716 */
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

#if !TESSERA_MIDI_ONLY
#error "tm_arp_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* MIDI OUT as the USB side takes it, each event with the block it went out in */
#define LOG_MAX 16384u
static uint32_t lg[LOG_MAX], lt[LOG_MAX], ln, nblk, t0;   /* (t0: the block PLAY went in) */
static int32_t blk_out[2u * CTL];
static void drain(void) { for (; mo_r != mo_w; mo_r++) if (ln < LOG_MAX) lt[ln] = nblk, lg[ln++] = midi_out_q[mo_r % MQ]; }
static void blocks(uint32_t n) { while (n--) { mix_block(blk_out, CTL); nblk++; drain(); } }
static uint32_t st(uint32_t i) { return lg[i] >> 8 & 0xFFu; }
static uint32_t d1(uint32_t i) { return lg[i] >> 16 & 0x7Fu; }
static uint32_t d2(uint32_t i) { return lg[i] >> 24; }
static int is_on(uint32_t i) { return (st(i) & 0xF0u) == 0x90u && d2(i); }
static int is_off(uint32_t i) { return (st(i) & 0xF0u) == 0x80u || ((st(i) & 0xF0u) == 0x90u && !d2(i)); }
static int balanced(void)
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
/* the notes played in order (at most m), and how many */
static uint32_t seqn(uint8_t *out, uint32_t m)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < ln; i++) if (is_on(i)) { if (n < m) out[n] = (uint8_t)d1(i); n++; }
    return n;
}
static uint32_t hash_log(void)                  /* every note event: what, which, how hard, when */
{
    uint32_t h = 0x811C9DC5u;
    for (uint32_t i = 0; i < ln; i++)
        if (is_on(i) || is_off(i)) {
            uint32_t w = (is_on(i) ? 1u : 0u) | (st(i) & 15u) << 1 | d1(i) << 5 | (is_on(i) ? d2(i) : 0u) << 12 | (lt[i] - t0) << 19;
            h = (h ^ w) * 0x01000193u;
        }
    return h;
}

static void setup(void)
{
    track_t *t = &trk[0];
    uint32_t i;
    for (i = 0; i < NTRK; i++) { trk[i].p[P_AMODE] = 0; trk[i].nheld = 0; trk[i].arp_phys = 0; trk[i].arp_note = 0; }
    tessera.mode[0] = TESS_ENG_OFF;
    memset(t->step, 0, sizeof t->step);
    t->p[P_AMODE] = 1; t->p[P_ARATE] = 2; t->p[P_AOCT] = 1; t->p[P_AGATE] = 64; t->p[P_ASWING] = 0;
    t->p[P_APROB] = 127; t->p[P_AHOLD] = 0; t->p[P_AORDER] = 0; t->p[P_VOICE] = V_POLY;
    memset(tessera.ar_iv, 0, sizeof tessera.ar_iv);
    song.g[G_BPM] = 120; song.g[G_SWING] = 0; song.g[G_ROUTE] = 0;
    usb.config = 1; settings_midi_out = MIDI_OUT_ALL;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
#ifndef ARP_LEGACY
    memset(tessera.ar, 0, sizeof tessera.ar);
    memset(tessera.ar_sel, 0, sizeof tessera.ar_sel);
#endif
}
/* PLAY; the notes down (in that order), `beats` beats, the notes up, a beat more; STOP */
static void run(const uint8_t *nt, uint32_t n, uint32_t beats)
{
    uint32_t beat = 44100u * 60u / (uint32_t)song.g[G_BPM], i;
    blocks(64);
    mo_r = mo_w = 0; mo_blk = 0; ln = 0;
    transport_req = 1;
    blocks(4);
    t0 = nblk;
    for (i = 0; i < n; i++) input_on(&trk[0], nt[i], 100);
    blocks(beats * beat / CTL);
    for (i = 0; i < n; i++) input_off(&trk[0], nt[i]);
    blocks(beat / CTL);
    transport_req = 2;
    blocks(16);
    stop_transport();
    blocks(64);
    if (getenv("ARP_LOG")) {
        for (uint32_t k = 0; k < ln; k++) if (is_on(k)) printf(" %u@%u", d1(k), lt[k] - t0);
        printf("\n");
    }
}

static const uint8_t GCE[3] = {67, 60, 64};          /* G4 C4 E4, pressed in that order */

/* every old setting, the new ones all 0: the same notes at the same moments as the old arp (LEGACY_HASH) */
#define LEGACY_HASH 0x28f8b525u
static void legacy(void)
{
    static const uint8_t RATE[3] = {2, 5, 3};          /* 1/16, 16T, 1/32 */
    uint32_t h = 0x12345u, m, o, k, all_bal = 1, n = 0;
    for (m = 1; m <= 8u; m++)
        for (o = 1; o <= 4u; o++)
            for (k = 0; k < 6u; k++) {
                setup();
                trk[0].p[P_AMODE] = (int16_t)m; trk[0].p[P_AOCT] = (int16_t)o;
                trk[0].p[P_ARATE] = RATE[k % 3u];
                trk[0].p[P_AORDER] = (int16_t)(k & 1u);
                trk[0].p[P_ASWING] = k >= 3u ? 30 : 0;
                trk[0].p[P_AGATE] = k == 4u ? 127 : k == 5u ? 20 : 64;
                trk[0].p[P_APROB] = k == 5u ? 90 : 127;
                run(GCE, 3, 2);
                h = (h ^ hash_log()) * 0x01000193u;
                all_bal &= balanced();
                n += ln;
            }
    printf("legacy arp: hash 0x%08x over %u events\n", h, n);
    CHECK(all_bal, "the old settings: every note ended");
#ifndef ARP_LEGACY
    CHECK(!LEGACY_HASH || h == LEGACY_HASH, "MODE 1..8 x OCT 1..4 x RATE, ORDER, SWG, GATE, PROB: as the old arp, event for event");
#endif
}

#ifndef ARP_LEGACY
static void modes(void)
{
    static const uint8_t C4[4] = {60, 64, 67, 71};
    uint8_t s[64];
    uint32_t n;
    setup(); trk[0].p[P_AMODE] = 10;                   /* CONV */
    run(C4, 4, 2); n = seqn(s, 64);
    CHECK(n >= 6u && s[0] == 60 && s[1] == 71 && s[2] == 64 && s[3] == 67 && s[4] == 60, "CONV: C B E G, C again (%u %u %u %u)",
          s[0], s[1], s[2], s[3]);
    setup(); trk[0].p[P_AMODE] = 11;                   /* DIV */
    run(C4, 4, 2); seqn(s, 64);
    CHECK(s[0] == 67 && s[1] == 64 && s[2] == 71 && s[3] == 60, "DIV: G E B C (%u %u %u %u)", s[0], s[1], s[2], s[3]);
    setup(); trk[0].p[P_AMODE] = 12;                   /* THUMB */
    run(C4, 4, 2); seqn(s, 64);
    CHECK(s[0] == 60 && s[1] == 64 && s[2] == 60 && s[3] == 67 && s[4] == 60 && s[5] == 71 && s[6] == 60,
          "THUMB: C E C G C B C");
    setup(); trk[0].p[P_AMODE] = 13;                   /* PINKY */
    run(C4, 4, 2); seqn(s, 64);
    CHECK(s[0] == 71 && s[1] == 60 && s[2] == 71 && s[3] == 64 && s[4] == 71 && s[5] == 67, "PINKY: B C B E B G");
    setup(); trk[0].p[P_AMODE] = 9;                    /* SHUF: each pass every note once, not every pass the same */
    run(C4, 4, 8); n = seqn(s, 64);
    {
        uint32_t ok = n >= 28u, diff = 0, p, i;
        for (p = 0; p + 1u < 7u; p++) {
            uint32_t mask = 0;
            for (i = 0; i < 4u; i++) mask |= 1u << (s[p * 4u + i] - 60u) % 32u;
            ok &= mask == (1u << 0 | 1u << 4 | 1u << 7 | 1u << 11);
            for (i = 0; i < 4u; i++) diff += s[p * 4u + i] != s[p * 4u + 4u + i];
        }
        CHECK(ok && diff, "SHUF: every pass each note once (%u notes), the passes differ", n);
    }
    run(C4, 4, 8);
    {
        uint8_t s2[64];
        uint32_t same = seqn(s2, 64) == n, i;
        for (i = 0; i < 32u; i++) same &= s2[i] == s[i];
        CHECK(same, "  from PLAY again: the same shuffles (the SEED's)");
    }
}

static void octaves(void)
{
    static const uint8_t CE[2] = {60, 64};
    uint8_t s[64];
    uint32_t n;
    static const uint8_t CE1[2] = {24, 28};
    setup(); trk[0].p[P_AOCT] = 8;
    run(CE1, 2, 4); n = seqn(s, 64);
    CHECK(n >= 16u && s[0] == 24 && s[2] == 36 && s[14] == 24 + 84 && s[15] == 28 + 84,
          "OCT 8: C1 E1 an octave at a time up to C8 E8 (%u %u)", s[14], s[15]);
    setup(); trk[0].p[P_AOCT] = 3; tessera.ar[0].octm = TESS_AO_BOUNCE;
    run(CE, 2, 4); seqn(s, 64);
    CHECK(s[0] == 60 && s[2] == 72 && s[4] == 84 && s[6] == 72 && s[8] == 60 && s[9] == 64,
          "OCT MODE BOUNCE: octaves 0 1 2 1, then 0 again (%u %u %u %u %u)", s[0], s[2], s[4], s[6], s[8]);
    setup(); trk[0].p[P_AOCT] = 3; tessera.ar[0].octm = TESS_AO_EACH;
    run(CE, 2, 4); seqn(s, 64);
    CHECK(s[0] == 60 && s[1] == 72 && s[2] == 84 && s[3] == 64 && s[4] == 76 && s[5] == 88 && s[6] == 60,
          "OCT MODE EACH: C4 C5 C6 E4 E5 E6");
    setup(); trk[0].p[P_AOCT] = 3; tessera.ar_iv[0] = 7;
    run(CE, 2, 4); seqn(s, 64);
    CHECK(s[0] == 60 && s[1] == 64 && s[2] == 67 && s[3] == 71 && s[4] == 74 && s[5] == 78 && s[6] == 60,
          "INTERVAL 7: C4 E4, a fifth up G4 B4, again D5 F#5 (%u %u %u %u %u %u)", s[0], s[1], s[2], s[3], s[4], s[5]);
}

/* the blocks between note ons (the first n) */
static uint32_t gaps(uint32_t *g, uint32_t m)
{
    uint32_t n = 0, last = ~0u;
    for (uint32_t i = 0; i < ln; i++) if (is_on(i)) { if (last != ~0u && n < m) g[n++] = lt[i] - last; last = lt[i]; }
    return n;
}
static void fast(void)
{
    static const uint8_t CEG[3] = {60, 64, 67};
    uint32_t g[512], n, i, lo = ~0u, hi = 0, sum = 0, ons, short_ok = 1;
    setup(); tessera.ar[0].fast = 8;                   /* 50 Hz: 882 samples, 27.6 blocks */
    run(CEG, 3, 4);
    n = gaps(g, 512);
    for (i = 0; i < n; i++) { lo = g[i] < lo ? g[i] : lo; hi = g[i] > hi ? g[i] : hi; sum += g[i]; }
    CHECK(n >= 90u && n <= 102u && lo >= 24u && hi <= 32u && balanced(),
          "FAST 50 Hz at 120 BPM: %u notes in 2 s, %u..%u blocks apart (27.6 each, MIDI on its 4-block halves)", n + 1u, lo, hi);
    song.g[G_BPM] = 60;
    run(CEG, 3, 2);
    n = gaps(g, 512);
    CHECK(n >= 90u && n <= 102u, "  at 60 BPM the same rate: %u notes in 2 s", n + 1u);
    /* the gates: at least a half, the next on after a half and the gap */
    setup(); tessera.ar[0].fast = 9; trk[0].p[P_AGATE] = 1;   /* 60 Hz, the shortest gate */
    run(CEG, 3, 2);
    for (i = 0; i < ln; i++)
        if (is_off(i)) {
            uint32_t j;
            for (j = i; j > 0 && !(is_on(j - 1u) && d1(j - 1u) == d1(i)); j--) {}
            if (j && lt[i] == lt[j - 1u]) short_ok = 0; /* (an on and its off in one go: no note) */
        }
    CHECK(short_ok && balanced(), "FAST GATE 1: every note's off after its on's half");
    /* REPEAT at 60 Hz with a long gate: the same note again, never pushed late (the room left) */
    setup(); tessera.ar[0].fast = 9; trk[0].p[P_AGATE] = 120; trk[0].p[P_AMODE] = 6;
    run(CEG, 3, 2);
    n = gaps(g, 512); lo = ~0u; hi = 0;
    for (i = 0; i < n; i++) { lo = g[i] < lo ? g[i] : lo; hi = g[i] > hi ? g[i] : hi; }
    CHECK(n >= 55u && lo >= 19u && hi <= 27u && balanced(), "FAST 60 Hz REPEAT, GATE 120: %u ons in 1 s, %u..%u blocks apart (23, a half either way)",
          n + 1u, lo, hi);
    /* GATE at its top: tied, a LEGATO synth slides: each new on before the last one's off */
    setup(); tessera.ar[0].fast = 8; trk[0].p[P_AGATE] = 127; trk[0].p[P_VOICE] = V_LEGATO;
    run(CEG, 3, 1);
    {
        uint32_t sounding = 0, most = 0, gaps0 = 0;
        ons = 0;
        for (i = 0; i < ln; i++) {
            if (is_on(i)) { sounding++; ons++; }
            else if (is_off(i) && sounding) { sounding--; if (!sounding && i + 1u < ln) gaps0++; }
            most = sounding > most ? sounding : most;
        }
        CHECK(ons >= 22u && most == 2u && gaps0 <= 1u && balanced(),
              "FAST GATE 127, LEGATO: tied (%u ons, 2 at once at the change, silent %u times)", ons, gaps0);
    }
    /* MONO: the same tie, but each note ends before the next starts (a retrigger) */
    setup(); tessera.ar[0].fast = 8; trk[0].p[P_AGATE] = 127; trk[0].p[P_VOICE] = V_MONO;
    run(CEG, 3, 1);
    {
        uint32_t sounding = 0, most = 0;
        ons = 0;
        for (i = 0; i < ln; i++) {
            if (is_on(i)) { sounding++; ons++; }
            else if (is_off(i) && sounding) sounding--;
            most = sounding > most ? sounding : most;
        }
        CHECK(ons >= 22u && most == 1u && balanced(), "FAST GATE 127, MONO: one note at a time (%u ons)", ons);
    }
    setup();
}

static void restart(void)
{
    static const uint8_t C[1] = {60}, E[1] = {64}, G[1] = {67};
    uint8_t s[64];
    uint32_t n, i;
    /* CHORD: a note added mid-pattern starts the order again */
    setup(); trk[0].p[P_AOCT] = 2; tessera.ar[0].restart = TESS_AR_CHORD;
    blocks(64); mo_r = mo_w = 0; ln = 0; transport_req = 1; blocks(4); t0 = nblk;
    input_on(&trk[0], 60, 100); input_on(&trk[0], 64, 100);
    blocks(3u * 5512u / CTL);                          /* (three 1/16s: C E C5) */
    input_on(&trk[0], 67, 100);
    blocks(2u * 5512u / CTL);
    input_off(&trk[0], 60); input_off(&trk[0], 64); input_off(&trk[0], 67);
    transport_req = 2; blocks(16); stop_transport(); blocks(64);
    n = seqn(s, 64);
    CHECK(n >= 5u && s[3] == 60 && s[4] == 64, "RESTART CHORD: G added, the order from C again (%u %u %u, %u %u)", s[0], s[1],
          s[2], s[3], s[4]);
    /* BAR: the order from the top at each bar line, on it */
    setup(); trk[0].p[P_ARATE] = 4;                    /* 8T: 3 a beat, so 12 a bar: the pattern of 3 x 2 octaves .. */
    trk[0].p[P_AOCT] = 5; tessera.ar[0].restart = TESS_AR_BAR;   /* .. of 15 never fits a bar */
    run(GCE, 3, 8);
    n = seqn(s, 64);
    {
        uint32_t ok = n >= 24u;
        for (i = 0; i + 12u < n && i < 24u; i++) ok &= s[i] == s[i + 12u];
        CHECK(ok, "RESTART BAR: 15 notes round, each bar the same 12 (%u notes)", n);
    }
    (void)C; (void)E; (void)G;
}

static void steps(void)
{
    static const uint8_t CEG[3] = {60, 64, 67};
    uint8_t s[128];
    uint32_t n, i, vel_ok = 1, cnt[3] = {0};
    tess_arp_t *a = &tessera.ar[0];
    setup();
    a->len = 4;
    a->note[1] = TESS_AS_REST; a->note[2] = 12; a->fl[3] = TESS_AS_ACC;
    run(CEG, 3, 4);                                    /* 16 steps of 1/16 */
    n = seqn(s, 128);
    CHECK(n == 12u + 1u || n == 12u, "LEN 4, step 2 a REST: 3 notes of every 4 (%u)", n);
    CHECK(s[0] == 60 && s[1] == 64 + 12 && s[2] == 67 && s[3] == 60 && s[4] == 64 + 12,
          "  the rest waits (C, -, E+12, G; C, -, E+12 ..: %u %u %u %u %u)", s[0], s[1], s[2], s[3], s[4]);
    for (i = 0; i < ln; i++) if (is_on(i)) { vel_ok &= d2(i) == (d1(i) == 67 && cnt[2]++ < 9u ? 127u : d1(i) == 67 ? 127u : 100u); }
    {
        uint32_t acc = 0, all = 0;
        for (i = 0; i < ln; i++) if (is_on(i)) { all++; acc += d2(i) == 127u; }
        CHECK(acc == 4u && all == n && balanced(), "  step 4 accented: %u at 127", acc);
    }
    (void)vel_ok;
    /* RATCH x3 on step 1, its parts a third of a 1/16 apart */
    setup(); a->len = 1; a->fl[0] = 2;                 /* x3 */
    run(CEG, 3, 1);
    n = seqn(s, 128);
    {
        uint32_t g[64], k = gaps(g, 64), ok = 1;
        for (i = 0; i < k && i < 8u; i++) ok &= (i % 3u == 2u) ? g[i] >= 56u && g[i] <= 60u : g[i] >= 56u && g[i] <= 60u;
        CHECK(n == 12u && s[0] == s[1] && s[1] == s[2] && s[3] == 64 && ok && balanced(), "RATCH x3: each note 3 times, a 1/48 apart (%u ons)", n);
    }
    /* a step's GATE: 10 % against TIE */
    setup(); a->len = 2; a->fl[0] = 1u << TESS_AS_GSH; a->fl[1] = TESS_AG_TIE << TESS_AS_GSH;
    run(CEG, 3, 1);
    {
        uint32_t ok = 1, j, over = 0;
        for (i = 0; i < ln; i++) if (is_on(i)) {
            for (j = i + 1u; j < ln && !(is_off(j) && d1(j) == d1(i)); j++) if (is_on(j)) over++;
        }
        CHECK(ok && over >= 1u && balanced(), "step GATE TIE: the next on before its off (%u times)", over);
    }
    setup();
}

static void from_track(void)
{
    track_t *c = &trk[1];
    uint8_t s[64];
    uint32_t n;
    setup();
    tessera.ar[0].src = 2;                             /* T2's notes */
    c->eng_req = trk[0].eng_req;                       /* (T2 a STEP track: one chord C E G on step 1, 16 steps long) */
    tessera.mode[1] = TESS_ENG_OFF;
    memset(c->step, 0, sizeof c->step);
    c->p[P_SLEN] = 16; c->p[P_SDIV] = 2; c->p[P_SGATE] = 100; c->p[P_AMODE] = 0;
    c->step[0].n = 3; c->step[0].note[0] = 60; c->step[0].note[1] = 64; c->step[0].note[2] = 67; c->step[0].vel = 100;
    c->step[0].time = ST_NOTE;
    c->p[P_MUTE] = 1;                                  /* (only the arp heard) */
    run(GCE, 0, 2);
    n = seqn(s, 64);
    CHECK(n >= 7u && s[0] == 60 && s[1] == 64 && s[2] == 67 && s[3] == 60, "FROM T2: T2's chord arpeggiated, T2 muted (%u notes)", n);
    tessera.ar[0].src = 0; c->p[P_MUTE] = 0; memset(c->step, 0, sizeof c->step);
}

/* FROM AUTO: with no key held, while playing, the track's own steps (not sounded as steps), else a CHORD track's
 * chord, else the scale's root triad; keys held take over; stopped, nothing; a new project and ARP picked: AUTO; a
 * project from before: KEYS; saved */
static uint32_t seqn_from(uint8_t *out, uint32_t m, uint32_t from)   /* (seqn from block `from` on) */
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < ln; i++) if (is_on(i) && lt[i] >= from) { if (n < m) out[n] = (uint8_t)d1(i); n++; }
    return n;
}
static uint32_t ons_at(uint32_t blk) { uint32_t n = 0; for (uint32_t i = 0; i < ln; i++) n += is_on(i) && lt[i] == blk; return n; }
static void auto_src(void)
{
    track_t *t = &trk[0];
    uint8_t s[64];
    static const uint8_t DFA[3] = {62, 65, 69};
    uint32_t n, i, most = 0;
    setup();
    tessera.ar[0].src = TESS_AR_AUTO;
    t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_SGATE] = 100; t->p[P_ROOT] = 0;
    t->step[0].n = 3; t->step[0].note[0] = 60; t->step[0].note[1] = 64; t->step[0].note[2] = 67; t->step[0].vel = 100;
    t->step[0].time = ST_NOTE;
    run(GCE, 0, 2);
    n = seqn(s, 64);
    for (i = 0; i < ln; i++) if (is_on(i) && ons_at(lt[i]) > most) most = ons_at(lt[i]);
    CHECK(n >= 7u && s[0] == 60 && s[1] == 64 && s[2] == 67 && s[3] == 60 && most == 1u && balanced(),
          "AUTO: the track's own step chord arpeggiated, never sounded as a chord (%u notes, %u at once)", n, most);
    run(DFA, 3, 2);
    n = seqn_from(s, 64, t0);
    CHECK(n >= 7u && s[0] == 62 && s[1] == 65 && s[2] == 69 && balanced(), "AUTO: keys held take over (%u notes, first %u)", n, s[0]);
    memset(t->step, 0, sizeof t->step);
    run(GCE, 0, 2);
    n = seqn(s, 64);
    CHECK(n >= 7u && s[0] == 60 && s[1] == 64 && s[2] == 67 && s[3] == 60 && balanced(),
          "AUTO: no steps, no CHORD track: the scale's root triad (%u notes: %u %u %u)", n, s[0], s[1], s[2]);
    {   /* a CHORD track (T2, muted): its chord, not the root triad (T1's root D: D F# A) */
        track_t *c = &trk[1];
        uint32_t hit = 0, d = 0;
        t->p[P_ROOT] = 2;
        tessera_param_set(1, TX_MODE, TESS_ENG_CHORD);
        c->p[P_MUTE] = 1;
        run(GCE, 0, 4);
        n = seqn(s, 64);
        for (i = 0; i < n && i < 64u; i++) { hit += s[i] % 12u == 0u; d += s[i] % 12u == 2u; }
        CHECK(n >= 7u && tessera.mode[1] == TESS_ENG_CHORD && hit && balanced(),
              "AUTO: a CHORD track's chord (%u notes, %u of them C, %u D)", n, hit, d);
        tessera_param_set(1, TX_MODE, 0); c->p[P_MUTE] = 0; t->p[P_ROOT] = 0;
    }
    mo_r = mo_w = 0; mo_blk = 0; ln = 0;
    blocks(2u * 44100u / CTL);
    n = seqn(s, 64);
    CHECK(!n, "AUTO: stopped, nothing sent (%u notes, playing %u, first %u)", n, song.playing, n ? s[0] : 0u);
    tessera.ar[0].src = 0;
    run(GCE, 0, 2);
    CHECK(!seqn(s, 64), "KEYS: no key, nothing (as before)");
    /* saved, and the defaults */
    tessera.ar[0].src = TESS_AR_AUTO; tessera.ar[3].src = 0;
    {
        uint32_t len = rt_pack();
        static uint8_t rec[sizeof proj_wire_u.raw];
        memcpy(rec, proj_wire_u.raw, len);
        tessera.ar[0].src = 0; tessera.ar[3].src = 5;
        CHECK(len && !rt_load(rec, len) && tessera.ar[0].src == TESS_AR_AUTO && !tessera.ar[3].src,
              "AUTO saved and loaded; KEYS kept (%u, %u)", tessera.ar[0].src, tessera.ar[3].src);
    }
    tessera_reset();
    CHECK(tessera.ar[0].src == TESS_AR_AUTO && tessera.ar[7].src == TESS_AR_AUTO, "a new project: FROM AUTO");
    tessera.ar[2].src = 0; trk[2].p[P_AMODE] = 0; tessera.mode[2] = TESS_ENG_OFF;
    seqm_set(2, 1);
    CHECK(trk[2].p[P_AMODE] && tessera.ar[2].src == TESS_AR_AUTO, "ARP picked on a KEYS track: AUTO");
    tessera.ar[2].src = 0; seqm_set(2, 0); seqm_set(2, 1);
    CHECK(tessera.ar[2].src == 0u, "..KEYS set since: kept when ARP is picked again");
    trk[2].p[P_AMODE] = 0;
    memset(tessera.ar, 0, sizeof tessera.ar);
    setup();
}

/* the screen as DT_PPM/<name>.ppm (DT_PPM unset: nothing) */
static void shot(const char *name)
{
    const char *dir = getenv("DT_PPM");
    char path[256];
    FILE *f;
    uint32_t i;
    if (!dir) return;
    ui.force = 1;
    for (i = 0; i < 80u; i++) frame();
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        fputc((c >> 11) * 255 / 31, f), fputc(((c >> 5) & 63) * 255 / 63, f), fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
static int go(const char *title)
{
    for (uint32_t i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, title)) { ui.home = 0; ui.page = (uint8_t)i; page_entered(); frame(); return page_visible(i); }
    return 0;
}
static void octdn(int down)
{
    if (down) { fm1_in.buttons |= 1u << panel.btn[B_OCTDN]; host_pressed |= 1u << panel.btn[B_OCTDN]; }
    else fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame(); frame();
}
/* ARP+ and ARP SEQ: an ARP track's only; ARP's RATE past 1/32 into FAST; the knobs; ARP SEQ's OCT- layer */
static void pages(void)
{
    uint32_t i, seen = 0, taps;
    tess_arp_t *a = &tessera.ar[0];
    setup();
    song.sel = 0;
    trk[0].p[P_AMODE] = 0;
    for (i = 0; i < NPAGES; i++) seen += ar_page(&PAGES[i]) && page_visible(i);
    CHECK(!seen, "a STEP track: no ARP+, ARP SEQ");
    trk[0].p[P_AMODE] = 1;
    for (i = 0; i < NPAGES; i++) seen += ar_page(&PAGES[i]) && page_visible(i);
    CHECK(seen == 2u, "an ARP track: ARP+ and ARP SEQ (%u)", seen);
    ui.home = 1; frame();
    for (taps = 0; taps < 12u && !(!ui.home && str_eq(cur_page()->title, "ARP SEQ")); taps++) press(B_ARP);
    CHECK(!ui.home && str_eq(cur_page()->title, "ARP SEQ"), "ARP tapped: ARP SEQ reached (%u taps)", taps);
    CHECK(go("ARP"), "ARP shown");
    trk[0].p[P_ARATE] = 3;                             /* 1/32 */
    turn(EN_K2, 1);
    CHECK(a->fast == 1u && trk[0].p[P_ARATE] == 3, "RATE at 1/32, right: FAST 10HZ (%u)", a->fast);
    turn(EN_K2, 7);
    CHECK(a->fast == 8u, "  on right: 50HZ (%u)", a->fast);
    shot("arp_fast");
    turn(EN_K2, -8);
    CHECK(!a->fast && trk[0].p[P_ARATE] == 3, "  left past 10HZ: FAST OFF, RATE 1/32 again");
    turn(EN_K2, -1);
    CHECK(!a->fast && trk[0].p[P_ARATE] != 3, "  on left: the divisions as ever (%d)", trk[0].p[P_ARATE]);
    octdn(1);
    help_find(1);
    CHECK(help.pid == PID_TRACK(P_APROB), "OCT- held on ARP: ARP 2's layer as ever (KNOB 2 PROB)");
    octdn(0);
    CHECK(go("ARP+"), "ARP+ shown");
    turn(EN_K1, 1); turn(EN_K2, 2); turn(EN_K3, 3); turn(EN_K4, 6);
    CHECK(a->octm == TESS_AO_BOUNCE && a->restart == TESS_AR_BAR && a->src == 3u && a->len == 6u,
          "ARP+: OCT MODE BOUNCE, RESTART BAR, FROM T3, LEN 6 (%u %u %u %u)", a->octm, a->restart, a->src, a->len);
    help_find(2);
    CHECK(help.pid == PID_TESS(TX_AR_SRC), "  KNOB 3's help: ARP FROM");
    shot("arp_plus");
    a->src = 0;
    CHECK(go("ARP SEQ"), "ARP SEQ shown");
    turn(EN_K1, 2);                                    /* STEP 3 */
    turn(EN_K2, 5);                                    /* NOTE +5 */
    turn(EN_K3, 2);                                    /* RATCH x3 */
    turn(EN_K4, 1);                                    /* ACC */
    CHECK(tessera.ar_sel[0] == 2u && a->note[2] == 5 && (a->fl[2] & TESS_AS_RAT) == 2u && (a->fl[2] & TESS_AS_ACC) &&
          !a->note[0], "ARP SEQ: STEP 3, NOTE +5, RATCH x3, ACC on (%u %d %u)", tessera.ar_sel[0], a->note[2], a->fl[2]);
    turn(EN_K2, -40);
    CHECK(a->note[2] == TESS_AS_REST, "  NOTE all the way left: REST (%d)", a->note[2]);
    turn(EN_K2, 1);
    shot("arp_seq");
    octdn(1);
    turn(EN_K1, 4);                                    /* LEN 6 -> 10 */
    turn(EN_K2, 6);                                    /* GATE AUTO -> TIE */
    help_find(1);
    CHECK(a->len == 10u && (a->fl[2] >> TESS_AS_GSH & 7u) == TESS_AG_TIE && help.pid == PID_TESS(TX_AR_GATE),
          "OCT- held: KNOB 1 LEN 10, KNOB 2 the step's GATE TIE, its help GATE's (%u %u)", a->len, a->fl[2] >> TESS_AS_GSH & 7u);
    shot("arp_seq_layer");
    octdn(0);
    CHECK(!ui.home && str_eq(cur_page()->title, "ARP SEQ"), "OCT- let go after the layer: still on ARP SEQ (no Back)");
    octdn(1);
    turn(EN_K3, 5);                                    /* INTERVAL OCT -> 5 */
    help_find(2);
    CHECK(tessera.ar_iv[0] == 5u && help.pid == PID_TESS(TX_AR_OCTM),
          "OCT- held: KNOB 3 INTERVAL 5, its help OCT MODE's (%u)", tessera.ar_iv[0]);
    octdn(0);
    help_find(0);
    CHECK(help.pid == PID_TESS(TX_AR_STEP), "  let go: KNOB 1 STEP again");
    setup();
    ui.home = 1; frame();
}

/* saved with the project (TSP_ARP) and read back; all 0: no part */
static void saved(void)
{
    static uint8_t rec[TSP_MAX];
    uint32_t len;
    setup();
    tessera.ar[0].fast = 8; tessera.ar[0].len = 5; tessera.ar[0].note[1] = TESS_AS_REST; tessera.ar[0].note[2] = -24;
    tessera.ar[0].fl[3] = 3u | TESS_AS_ACC | TESS_AG_TIE << TESS_AS_GSH;
    tessera.ar[7].src = 3; tessera.ar[7].octm = TESS_AO_EACH; tessera.ar[7].restart = TESS_AR_BAR;
    tessera.ar_iv[6] = 11;
    trk[0].p[P_AMODE] = 13; trk[0].p[P_AOCT] = 8;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.ar, 0, sizeof tessera.ar); trk[0].p[P_AMODE] = 1; trk[0].p[P_AOCT] = 1;
    memset(tessera.ar_iv, 0, sizeof tessera.ar_iv);
    CHECK(len && !rt_load(rec, len) && tessera.ar[0].fast == 8u && tessera.ar[0].len == 5u &&
          tessera.ar[0].note[1] == TESS_AS_REST && tessera.ar[0].note[2] == -24 &&
          tessera.ar[0].fl[3] == (3u | TESS_AS_ACC | TESS_AG_TIE << TESS_AS_GSH) && tessera.ar[7].src == 3u &&
          tessera.ar[7].octm == TESS_AO_EACH && tessera.ar[7].restart == TESS_AR_BAR && !tessera.ar[1].len &&
          trk[0].p[P_AMODE] == 13 && trk[0].p[P_AOCT] == 8, "saved and read back: T1's FAST and steps, T8's FROM, MODE PINKY, OCT 8");
    CHECK(tessera.ar_iv[6] == 11u && tsp_seen.at[TSP_ARPIV], "  T7's INTERVAL 11 too (TSP_ARPIV)");
    tessera.ar_iv[6] = 0;
    memset(tessera.ar, 0, sizeof tessera.ar);
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.ar[2].len = 9;
    tessera.ar_iv[3] = 4;
    CHECK(len && !rt_load(rec, len) && !tsp_seen.at[TSP_ARP] && !tsp_seen.at[TSP_ARPIV] && !tessera.ar[2].len && !tessera.ar_iv[3],
          "all 0: no part saved, and a record without it reads as all 0");
    setup();
}
#endif

int main(void)
{
    ui_power_on();
    legacy();
#ifndef ARP_LEGACY
    modes();
    octaves();
    fast();
    restart();
    steps();
    from_track();
    auto_src();
    pages();
    saved();
#endif
    printf(fails ? "tm arp test: %d FAILED\n" : "tm arp test: ok\n", fails);
    return fails != 0;
}
