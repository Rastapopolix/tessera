/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's piece map (entries.c tessera_map_at, as GLO > MAP), command 81: the web editor's MAP tab reads it a
 * page of columns at a time. The piece is worked out from PLAY with the settings as they are now; nothing live moves.
 * Request: first phrase (2 x 7 bits, LSB first), per (phrases a column: 1..127; 0 as many as fill 100 columns).
 * Reply: rc (0; 1 bad arguments), then
 *   n, now (0xFFFFFFFF stopped), next_p (0xFFFFFFFF none) as u32 (5 x 7 bits, LSB first);
 *   first (2 x 7 bits), per, cols, bars, planned, moves, tracks;
 *   used, anchors, muted, next_in, next_out (track masks: 2 bytes each, bits 0..6 then bit 7); next_let;
 *   the phrase's length in ms at the tempo now (u32); tracks x ROLE (0 AUTO .. 6 TURNS, AUTO's guessed);
 *   cols x (letter: 0 A, 1 B, 2 C, 3 FORM OFF, + 64 where a section begins; out (2 bytes); energy 0..127)
 * Command 82 (INFO tag 0x57 version 1, after tag L), for composing on the map: Tessera's settings (TX_*, as scope 2.. of GET / SET, ed_tx) of any track, not
 * only the selected one. Request `82 track scope id [v14]` (track 0..7; with a value: set, as pid_set), reply
 * `82 rc track scope id v14` (rc 1: no such track or setting). Or `82 127 n (scope id) x n` (n 1..32): each setting's
 * value on every track, reply `82 0 127 n` then n x tracks x v14 (a setting the project keeps once: the same on all) */
#if TESS_MAP
#define ED_MAP 81u
static void ed_map_mask(uint32_t m) { ed_b(m & 127u); ed_b(m >> 7 & 1u); }
static int ed_map_handle(uint32_t cmd, const uint8_t *a, uint32_t na)
{
    static tess_map_t m;
    uint32_t i;
    if (cmd != ED_MAP) return 0;
    if (na != 3u) {
        ed_b(1);
        return 1;
    }
    tessera_map_at(&m, a[0] | (uint32_t)a[1] << 7, a[2]);
    ed_b(0);
    ed_bk_u32(m.n); ed_bk_u32(m.now); ed_bk_u32(m.next_p);
    ed_b(m.first & 127u); ed_b(m.first >> 7 & 127u);
    ed_b(m.per & 127u); ed_b(m.cols); ed_b(m.bars & 127u); ed_b(m.planned); ed_b(m.moves); ed_b(TESSERA_TRACKS);
    ed_map_mask(m.used); ed_map_mask(m.anchors); ed_map_mask(m.muted); ed_map_mask(m.next_in); ed_map_mask(m.next_out);
    ed_b(m.next_let);
    ed_bk_u32(m.bars * 4u * (seq_beat_samples() * 10u / 441u));   /* (ms: a beat's samples at 44.1 kHz) */
    for (i = 0; i < TESSERA_TRACKS; i++) ed_b(m.role[i]);
    for (i = 0; i < m.cols; i++) {
        ed_b((m.let[i] & 3u) | (m.let[i] >> 1 & 64u));
        ed_map_mask(m.out[i]);
        ed_b(m.en[i] >> 1);
    }
    return 1;
}
#define ED_TXT 82u
static int ed_txt_handle(uint32_t cmd, const uint8_t *a, uint32_t na)
{
    uint32_t i, tr, x;
    if (cmd != ED_TXT) return 0;
    if (na >= 2u && a[0] == 127u && a[1] && a[1] <= 32u && na == 2u + 2u * a[1]) {
        for (i = 0; i < a[1]; i++)
            if ((x = (a[2u + 2u * i] - 2u) << 7 | a[3u + 2u * i]) >= TX_COUNT || a[2u + 2u * i] < 2u) break;
        ed_b(i < a[1]);
        ed_b(127); ed_b(a[1]);
        if (i == a[1])
            for (i = 0; i < a[1]; i++)
                for (tr = 0; tr < TESSERA_TRACKS; tr++)
                    ed_v(pid_get(PID_TESS((a[2u + 2u * i] - 2u) << 7 | a[3u + 2u * i]), tr));
        return 1;
    }
    x = na >= 3u && a[1] >= 2u ? (a[1] - 2u) << 7 | a[2] : TX_COUNT;
    tr = na ? a[0] : 127u;
    if ((na != 3u && na != 5u) || tr >= TESSERA_TRACKS || x >= TX_COUNT || !pid_desc(PID_TESS(x), tr)) {
        ed_b(1);
        return 1;
    }
    if (na == 5u) {
        (void)pid_set(PID_TESS(x), tr, ed_rv(a + 3));
        ui.force = 1;
    }
    ed_b(0); ed_b(tr); ed_b(a[1]); ed_b(a[2]);
    ed_v(pid_get(PID_TESS(x), tr));
    return 1;
}
#endif
