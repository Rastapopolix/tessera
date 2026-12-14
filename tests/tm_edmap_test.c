/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's piece map through the editor's command 81 (editor_map.c, the web editor's MAP tab): INFO's tag 0x4C;
 * a reply decoded as the web editor reads it is tessera_map's (the piece, its masks, the ROLEs, every column); a page
 * of single phrases from phrase 5 is the whole map's phrases 5.. (the piece still played from PLAY); a wrong length
 * refused (rc 1); a reply fits one frame. Command 82 (tag 0x57): a track's ROLE read and set whichever track is selected,
 * the map taking it; a track out of range refused; every track's ROLE and the project's FORM at once. Build as Tessera
 * MIDI. */
#define EDITOR_TEST_NO_MAIN
#include "editor_test.c"

static const uint8_t *r;
static uint32_t at;
static uint32_t b(void) { return r[at++]; }
static uint32_t u32(void) { uint32_t v = 0, k; for (k = 0; k < 5u; k++) v |= b() << (7u * k); return v; }
static uint32_t mask(void) { uint32_t lo = b(); return lo | b() << 7; }

static void piece(void)                                 /* AABA, 4-bar phrases, ENTRIES 70, a 2-minute ARCH */
{
    static const uint8_t MODE[8] = {TESS_ENG_TURING, TESS_ENG_EUCLID, TESS_ENG_CHORD, TESS_ENG_MARKOV,
                                    TESS_ENG_TURING, TESS_ENG_GRIDS, TESS_ENG_CHORD, TESS_ENG_MARKOV};
    static const uint8_t ROLE[8] = {ET_BASS, ET_RHYTHM, ET_HARMONY, ET_MELODY, ET_AUTO, ET_RHYTHM, ET_ANCHOR, ET_MELODY};
    uint32_t tr;
    tessera_reset();
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        tessera.mode[tr] = MODE[tr];
        tessera.et_role[tr] = ROLE[tr];
        tessera.seed[tr] = (uint16_t)(1234u + tr * 77u);
    }
    tessera.fc_form = 4, tessera.fc_phrase = 0;
    tessera.fc_rep[0] = 2, tessera.fc_rep[1] = tessera.fc_rep[2] = tessera.fc_rep[3] = 1;
    tessera.et_amount = 70, tessera.et_dwell = 1;
    tessera.pl_length = 2, tessera.pl_shape = PL_ARCH, tessera.pl_end = PL_END_STOP;
}

int main(void)
{
    static tess_map_t m;
    uint8_t q[3];
    uint32_t n, i, tagged = 0, ok, cols, per, first, tracks, ms;
    int bad = 0;
    reset();
    piece();
    n = request(ED_INFO, 0, 0);
    for (i = 5; i + 2 < n; i++)
        if (host_wire[i] == 0x4Cu && host_wire[i + 1] == 1u && host_wire[i + 2] == TESS_MAP_COLS) tagged = 1;
    bad += check("INFO carries tag 0x4C version 1: 100 columns", tagged);

    tessera_map(&m);
    q[0] = q[1] = q[2] = 0;
    n = request(ED_MAP, q, 3);
    r = host_wire + 5, at = 0;
    ok = b() == 0u && u32() == m.n && u32() == 0xFFFFFFFFu && u32() == 0xFFFFFFFFu;
    first = b(); first |= b() << 7;
    per = b(), cols = b();
    ok = ok && first == 0u && per == m.per && cols == m.cols && b() == m.bars && b() == m.planned && b() == m.moves;
    tracks = b();
    ok = ok && tracks == TESSERA_TRACKS && mask() == m.used && mask() == m.anchors && mask() == m.muted && mask() == 0u &&
         mask() == 0u;
    b();                                                /* (next_let: nothing next while stopped) */
    ms = u32();
    ok = ok && ms == 16u * (seq_beat_samples() * 10u / 441u);   /* (4 bars of 4 beats) */
    for (i = 0; i < tracks; i++) ok = ok && b() == m.role[i];
    bad += check("the whole piece: 15 phrases, stopped, the masks, a phrase's ms, the ROLEs (T7 ANCHOR)",
                 ok && m.n == 15u && m.role[6] == ET_ANCHOR && (m.anchors >> 6 & 1u));
    for (i = 0, ok = 1; i < cols; i++) {
        uint32_t l = b(), o = mask(), e = b();
        ok = ok && (l & 3u) == (m.let[i] & 3u) && !(l & 64u) == !(m.let[i] & 128u) && o == m.out[i] && e == m.en[i] >> 1;
    }
    bad += check("  every column: the letter, a section's start, the tracks out, the energy", ok && 5u + at + 1u == n);
    bad += check("  the reply fits one frame", n <= 1024u);

    q[0] = 5, q[1] = 0, q[2] = 1;
    n = request(ED_MAP, q, 3);
    r = host_wire + 5, at = 0;
    ok = b() == 0u && u32() == m.n;
    u32(); u32();
    first = b(); first |= b() << 7;
    per = b(), cols = b();
    ok = ok && first == 5u && per == 1u && cols == m.n - 5u;
    at += 4u + 10u + 1u + 5u + tracks;                  /* (bars .. tracks, the masks, next_let, ms, the ROLEs) */
    for (i = 0; i < cols; i++) {
        uint32_t l = b(), o = mask();
        b();
        ok = ok && (l & 3u) == (m.let[5u + i] & 3u) && o == m.out[5u + i];
    }
    bad += check("from phrase 6, a phrase a column: the whole map's phrases 6..15", ok);

    n = request(ED_MAP, q, 2);
    bad += check("a request of 2 bytes: rc 1", n == 7u && host_wire[5] == 1u);

    /* command 82: any track's TX settings (composing on the map) */
    {
        uint8_t w[8];
        uint32_t sc = 2u + (TX_ET_ROLE >> 7), id = TX_ET_ROLE & 127u, x;
        n = request(ED_INFO, 0, 0);
        for (i = 5, tagged = 0; i + 1 < n; i++) if (host_wire[i] == 0x57u && host_wire[i + 1] == 1u && host_wire[i - 3] == 0x4Cu) tagged = 1;
        bad += check("INFO carries tag 0x57 version 1 after tag L", tagged);
        song.sel = 0;
        w[0] = 2, w[1] = (uint8_t)sc, w[2] = (uint8_t)id;
        n = request(82u, w, 3);
        bad += check("82: T3's ROLE read, T1 selected (HARMONY)", n == 12u && host_wire[5] == 0u && host_wire[6] == 2u &&
                     (host_wire[9] | host_wire[10] << 7) == 8192u + ET_HARMONY);
        w[3] = (uint8_t)((8192u + ET_ANCHOR) & 127u), w[4] = (uint8_t)((8192u + ET_ANCHOR) >> 7);
        n = request(82u, w, 5);
        bad += check("82: T3's ROLE set to ANCHOR, the selected track's left alone", host_wire[5] == 0u &&
                     tessera.et_role[2] == ET_ANCHOR && tessera.et_role[0] == ET_BASS);
        tessera_map(&m);
        bad += check("  the map takes it: T3 an ANCHOR, never out", (m.anchors >> 2 & 1u) && !(m.out[0] >> 2 & 1u));
        w[0] = 8;
        n = request(82u, w, 3);
        bad += check("82: track 9: rc 1", n == 7u && host_wire[5] == 1u);
        w[0] = 127, w[1] = 2, w[2] = (uint8_t)sc, w[3] = (uint8_t)id, w[4] = (uint8_t)(2u + (TX_FC_FORM >> 7)), w[5] = TX_FC_FORM & 127u;
        n = request(82u, w, 6);
        r = host_wire + 5, at = 0;
        ok = b() == 0u && b() == 127u && b() == 2u;
        for (i = 0; i < TESSERA_TRACKS; i++) { x = b(); x |= b() << 7; ok = ok && x - 8192u == tessera.et_role[i]; }
        for (i = 0; i < TESSERA_TRACKS; i++) { x = b(); x |= b() << 7; ok = ok && x - 8192u == tessera.fc_form; }
        bad += check("82, all tracks: every track's ROLE, the project's FORM on each", ok && n == 5u + 3u + 32u + 1u);
    }
    puts(bad ? "tm editor map test: FAILED" : "tm editor map test: ok");
    return bad != 0;
}
