/* SPDX-License-Identifier: GPL-3.0-only */
/* GLO > MAP (entries.c tessera_map): the piece worked out before PLAY is the piece Entries and the CHAIN then play.
 * Eight generator tracks, ENTRIES with roles and an ANCHOR, a FORM; the transport stepped a beat at a time through
 * entries_tick (the phrase lines, the planner's clock): each phrase's letter and tracks out as played against the map's
 * column, for a planned piece (ARCH, 2 minutes: every phrase, its end), with WANDER and the arrangement grid, and FREE
 * (32 phrases). The map worked out mid-piece is the same and leaves the live state as it was; its NEXT is the next
 * phrase line where something changes. Played from a phrase (tessera_map_play, transport_req 4): the bar, the letters,
 * the tracks out and the plan's time from there as the map has them, stopped or playing. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <string.h>

#if !TESS_MAP
#error "tm_map_test.c: build as Tessera MIDI (TESS_MAP)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)
static tess_map_t map, mid;

static void setup(uint32_t form, uint32_t len, uint32_t wander, int grid)
{
    static const uint8_t MODE[8] = {TESS_ENG_TURING, TESS_ENG_EUCLID, TESS_ENG_CHORD, TESS_ENG_MARKOV,
                                    TESS_ENG_TURING, TESS_ENG_GRIDS, TESS_ENG_CHORD, TESS_ENG_MARKOV};
    static const uint8_t ROLE[8] = {ET_BASS, ET_RHYTHM, ET_HARMONY, ET_MELODY, ET_AUTO, ET_RHYTHM, ET_ANCHOR, ET_MELODY};
    uint32_t tr;
    ui_power_on();
    tessera_reset();
    stop_transport();
    song.g[G_BPM] = 120;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        tessera.mode[tr] = MODE[tr];
        tessera.et_role[tr] = ROLE[tr];
        tessera.seed[tr] = (uint16_t)(1234u + tr * 77u);
        trk[tr].p[P_MUTE] = 0;
    }
    tessera.fc_form = (uint8_t)form;
    tessera.fc_phrase = 0;                              /* (4 bars) */
    tessera.fc_wander = (uint8_t)wander;
    tessera.fc_rep[0] = 2, tessera.fc_rep[1] = 1, tessera.fc_rep[2] = 1, tessera.fc_rep[3] = 1;
    tessera.et_amount = 70, tessera.et_dwell = 1;
    tessera.pl_length = (uint8_t)len, tessera.pl_shape = PL_ARCH, tessera.pl_end = PL_END_STOP;
    tessera.et_grid[0] = tessera.et_grid[1] = tessera.et_grid[2] = 0;
    if (grid) tessera.et_grid[1] = (uint16_t)(ET_G_OUT << 0 | ET_G_IN << 6);   /* (B: T1 out, T4 in) */
}
/* PLAY, then the transport a beat at a time to phrase n: each phrase line's letter and tracks out against the map; at
 * phrase `at` the map worked out again (into mid), the live state compared before and after */
static uint32_t played(const tess_map_t *m, uint32_t n, uint32_t at, uint32_t *same_live)
{
    uint32_t beat, bars = fc_bars(), bad = 0, p;
    song.playing = 1;
    fchain_play();
    entries_play();
    planner_play();
    for (beat = 0; beat < n * bars * 4u; beat++) {
        uint32_t k;
        bar_n = beat / 4u, beat_n = beat % 4u, beat_pos = 0;
        for (k = 0; k < 16u; k++) entries_tick(MIDI_BEAT_UNITS / 16u);   /* (the planner's clock: a sixteenth a call) */
        if (beat % (bars * 4u)) continue;
        p = beat / (bars * 4u);
        if (p == at) {
            static et_state_t e0;
            static fc_st_t f0;
            e0 = et_live, f0 = fchain.now;
            tessera_map(&mid);
            *same_live = !memcmp(&e0, &et_live, sizeof e0) && !memcmp(&f0, &fchain.now, sizeof f0);
            if (!*same_live) printf("     live changed: entries %d, chain %d\n", memcmp(&e0, &et_live, sizeof e0) != 0,
                                    memcmp(&f0, &fchain.now, sizeof f0) != 0);
        }
        {
            uint32_t let = tessera.fc_form ? fc_letter_at(fc_at(p)->pos) : 3u, out = et_heard_out(&et_live);
            uint32_t c = p / m->per, ml = m->let[c] & 3u;
            if (m->per == 1u && (ml != let || m->out[c] != out)) {
                if (bad < 6u) printf("     phrase %u: played %c out %02X, map %c out %02X\n", p, 'A' + let, out, 'A' + ml, m->out[c]);
                bad++;
            }
        }
    }
    return bad;
}

/* from phrase p, through the transport; then on to the end as the map has it */
static uint32_t from(const tess_map_t *m, uint32_t p)
{
    static tess_map_t tmp;
    uint32_t beat, bars = m->bars, bad = 0, q, tr, playing = song.playing;
    if (!tessera_map_play(&tmp, p)) return 99;
    transport_req = 4;
    events_block(1u);                                   /* (between blocks: the start, the seek) */
    if (!song.playing || transport_req) return 98;
    if (bar_n != p * bars || beat_n) return 97;
    if (plan.last_b != p * bars * 4u) return 96;
    if (!playing && plan.at_b != p * bars * 4u * beat_samples()) return 95;   /* (the piece's time there) */
    et_live.heard = 0;                                  /* (that block's notes: AUTO's roles look again by what they hear,
                                                         * as in any play; this is about the rules) */
    memset(et_live.avg, 0, sizeof et_live.avg);
    for (tr = 0; tr < TESSERA_TRACKS; tr++)             /* (the levels are there at once: no fade of what is out) */
        if ((entry_gain[tr] == 0) != (int)(et_heard_out(&et_live) >> tr & 1u)) bad++;
    for (beat = p * bars * 4u; beat < m->n * bars * 4u; beat++) {
        uint32_t k;
        bar_n = beat / 4u, beat_n = beat % 4u, beat_pos = 0;
        for (k = 0; k < 16u; k++) entries_tick(MIDI_BEAT_UNITS / 16u);
        if (beat % (bars * 4u)) continue;
        q = beat / (bars * 4u);
        if (fc_letter_at(fc_at(q)->pos) != (m->let[q] & 3u) || et_heard_out(&et_live) != m->out[q]) {
            if (bad < 4u) printf("     from %u, phrase %u: out %02X, map %02X\n", p, q, et_heard_out(&et_live), m->out[q]);
            bad++;
        }
    }
    return bad;
}

/* the clock's messages the next blocks send: Song Position (its sixteenth) then START or CONTINUE, as "40 FB" */
static void sent(const tess_map_t *m, uint32_t p, char *b, uint32_t size)
{
    static tess_map_t tmp;
    static int16_t o[CTL * 2];
    uint32_t i;
    (void)m;
    b[0] = 0;
    stop_transport();
    usb.config = 1;
    settings_clock_out = 1;
    (void)tessera_map_play(&tmp, p);
    mo_r = mo_w;
    transport_req = 4;
    for (i = 0; i < 64u; i++) {
        mix_block(o, CTL);
        for (; mo_r != mo_w; mo_r++) {
            uint32_t e = midi_out_q[mo_r % MQ], st = e >> 8 & 0xFFu, l = (uint32_t)strlen(b);
            if (st == 0xF2u) snprintf(b + l, size - l, "%u ", (e >> 16 & 127u) | (e >> 24 & 127u) << 7);
            else if (st >= 0xFAu && st <= 0xFCu) snprintf(b + l, size - l, "%02X ", st);
        }
    }
    transport_req = 2;
    for (i = 0; i < 64u; i++) mix_block(o, CTL);        /* (STOP, its message out) */
    stop_transport();
}

int main(void)
{
    char clk[64];
    uint32_t bad, same = 0, i, changes = 0;   /* (the map mid-piece: a section's mark may move a phrase, as the
                                                 * time played counts the piece's end a beat either way) */
    setup(4, 2, 0, 0);                                  /* AABA, 4-bar phrases, 2 minutes at 120: 15 phrases */
    tessera_map(&map);
    CHECK(map.planned && map.n == 15u && map.per == 1u && map.cols == 15u && map.bars == 4u && map.moves &&
          map.now == 0xFFFFFFFFu, "planned, stopped: the piece's 15 phrases, a column each (%u, %u a column)", map.n, map.per);
    for (i = 0; i < map.cols; i++) changes += map.out[i] != map.out[0];
    CHECK(changes > 0u && !(map.out[0] & 1u << 6), "  tracks move (the intro layers in), the ANCHOR T7 never out");
    CHECK(map.en[0] < map.en[map.cols / 2u] && map.en[map.cols - 1u] < map.en[map.cols / 2u], "  the energy an ARCH (%u %u %u)",
          map.en[0], map.en[map.cols / 2u], map.en[map.cols - 1u]);
    CHECK((map.let[map.cols - 1u] & 3u) == 0u, "  its last phrases A (home)");
    bad = played(&map, map.n, 6, &same);
    CHECK(!bad, "played: every phrase's letter and tracks out as the map has them (%u differ)", bad);
    for (i = 0, bad = 0; i < map.cols; i++) bad += (mid.let[i] & 3u) != (map.let[i] & 3u) || mid.out[i] != map.out[i];
    CHECK(same && !bad && mid.n == map.n && mid.now == 6u, "  the map again at phrase 7: the same, the live state untouched");
    CHECK(mid.next_p > 6u && mid.next_p < map.n && ((mid.let[mid.next_p] & 3u) != (mid.let[mid.next_p - 1u] & 3u) ||
          mid.out[mid.next_p] != mid.out[mid.next_p - 1u]), "  NEXT: phrase %u, where something changes", mid.next_p + 1u);
    CHECK(mid.next_in == (uint8_t)(mid.out[mid.next_p - 1u] & ~mid.out[mid.next_p]) &&
          mid.next_out == (uint8_t)(mid.out[mid.next_p] & ~mid.out[mid.next_p - 1u]), "  .. its tracks in and out");

    setup(5, 2, 60, 1);                                 /* ABCA, WANDER 60, the grid: B has T1 out, T4 in */
    tessera_map(&map);
    bad = played(&map, map.n, 99, &same);
    CHECK(!bad, "WANDER 60 and the grid: played as mapped (%u differ)", bad);
    for (i = 0, bad = 0; i < map.cols; i++)
        if ((map.let[i] & 3u) == 1u) bad += !(map.out[i] & 1u) || (map.out[i] & 1u << 3);
    CHECK(!bad, "  the grid's B: T1 out, T4 in, in every B column");

    for (i = 0, bad = 0; i < map.n; i++) {              /* from every phrase, stopped first */
        stop_transport();
        bad += from(&map, i);
    }
    CHECK(!bad, "from each of the %u phrases, stopped: the rest plays as mapped (%u differ)", map.n, bad);
    bad = from(&map, 9);                                /* (playing at the end: back to phrase 10, then 3) */
    bad += from(&map, 2);
    CHECK(!bad, "  playing: a jump back plays as mapped too (%u differ)", bad);
    stop_transport();

    sent(&map, 5, clk, sizeof clk);
    CHECK(!strcmp(clk, "320 FB "), "  CLOCK OUT: Song Position at bar 21's sixteenth, then CONTINUE (\"%s\")", clk);
    trk[1].p[P_MNUDGE] = -10;                           /* (the clock waits with the notes) */
    sent(&map, 5, clk, sizeof clk);
    CHECK(!strcmp(clk, "320 FB "), "  .. with a NUDGE before the beat too (\"%s\")", clk);
    sent(&map, 0, clk, sizeof clk);
    CHECK(!strcmp(clk, "0 FA "), "  from phrase 1: the top, START (\"%s\")", clk);
    trk[1].p[P_MNUDGE] = 0;

    setup(4, 0, 0, 0);                                  /* FREE */
    tessera_map(&map);
    CHECK(!map.planned && map.n == 32u && map.cols == 32u, "FREE: 32 phrases from PLAY");
    bad = played(&map, 32, 99, &same);
    CHECK(!bad, "  played as mapped (%u differ)", bad);
    tessera.pl_length = 16;                             /* an hour: more phrases than columns */
    tessera_map(&map);
    CHECK(map.per > 1u && map.cols <= TESS_MAP_COLS && map.cols * map.per >= map.n, "an hour: %u phrases, %u a column, %u columns",
          map.n, map.per, map.cols);

    tessera.et_amount = 0;                              /* ENTRIES 0, no grid: nothing moves */
    tessera.pl_length = 0;
    tessera_map(&map);
    for (i = 0, bad = 0; i < map.cols; i++) bad += map.out[i] != 0u;
    CHECK(!map.moves && !bad, "ENTRIES 0: every track in throughout");
    puts(fails ? "tm map test: FAILED" : "tm map test: ok");
    return fails != 0;
}
