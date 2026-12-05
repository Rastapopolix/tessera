/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's device templates (tpl.c) through the editor's command 77 (editor_tpl.c): INFO's tag 0x44, LIST, PUT,
 * GET, ERASE round trips, names fixed (upper case) or refused, ranges refused, a wrong length refused, the store kept
 * as it was by a refused PUT. The flash object itself: storage_midi_test. Build as Tessera MIDI. */
#define EDITOR_TEST_NO_MAIN
#include "editor_test.c"

static const uint8_t *args(uint32_t n) { return n > 5u ? host_wire + 5 : host_wire; }   /* after F0, header, cmd */
static uint32_t put_frame(uint8_t *f, uint32_t slot, const char *name, uint32_t n, uint32_t type, uint32_t num)
{
    uint32_t at = 0, i, j;
    f[at++] = 2; f[at++] = (uint8_t)slot; f[at++] = (uint8_t)n;
    for (j = 0; name[j]; j++) f[at++] = (uint8_t)name[j];
    f[at++] = 0;
    for (i = 0; i < TPL_PADS; i++) { f[at++] = (uint8_t)(36u + i); f[at++] = (uint8_t)(i < 8u ? 10u : i - 7u); }
    for (i = 0; i < n; i++) {
        const char *pn = i ? "cut" : "Cutoff";
        for (j = 0; pn[j]; j++) f[at++] = (uint8_t)pn[j];
        f[at++] = 0;
        f[at++] = (uint8_t)type; f[at++] = (uint8_t)((num + i) >> 7); f[at++] = (uint8_t)((num + i) & 127u);
    }
    return at;
}
int main(void)
{
    static uint8_t f[600];
    uint8_t q[2];
    uint32_t n, m, i, tagged = 0;
    const uint8_t *r;
    int bad = 0;
    reset();
    n = request(ED_INFO, 0, 0);
    for (i = 5; i + 4 < n; i++)
        if (host_wire[i] == 0x44u && host_wire[i + 1] == 1u && host_wire[i + 2] == TPL_SLOTS && host_wire[i + 3] == TPL_PARAMS &&
            host_wire[i + 4] == TPL_PADS) tagged = 1;
    bad += check("INFO carries tag 0x44: 8 slots, 40 parameters, 12 pads", tagged);
    q[0] = 0;
    n = request(ED_TEMPLATE, q, 1);
    r = args(n);
    bad += check("LIST of an empty store: 8 unused slots", n == 5u + 5u + 8u * 3u + 1u && r[0] == 0 && r[1] == 0 && r[2] == 8 &&
                                                         r[5] == 0 && r[6] == 0 && r[7] == 0);
    m = put_frame(f, 3, "Minilogue", 40, TPL_NRPN, 16300);
    n = request(ED_TEMPLATE, f, m);
    bad += check("PUT of a 9-letter name refused (rc 1)", n > 7u && args(n)[1] == 1u);
    m = put_frame(f, 3, "mlogue x", 40, TPL_NRPN, 16300);
    bad += check("PUT of a full template fits one SysEx frame (640 B)", m + 6u <= 640u);
    n = request(ED_TEMPLATE, f, m);
    r = args(n);
    bad += check("PUT of 40 NRPN parameters into slot 3", n > 7u && r[0] == 2 && r[1] == 0 && r[2] == 3);
    m = put_frame(f, 0, "Rytm", 2, TPL_CC, 74);
    n = request(ED_TEMPLATE, f, m);
    bad += check("PUT of 2 CCs into slot 0", n > 7u && args(n)[1] == 0);
    q[0] = 0;
    n = request(ED_TEMPLATE, q, 1);
    r = args(n);
    bad += check("LIST: slot 0 RYTM (2), slot 3 MLOGUE X (40)",
                 r[1] == 0 && r[5] == 1 && r[6] == 2 && !memcmp(r + 7, "RYTM", 5) &&
                 r[5 + 7 + 2 * 3] == 1 && r[5 + 7 + 2 * 3 + 1] == 40 && !memcmp(r + 5 + 7 + 2 * 3 + 2, "MLOGUE X", 9));
    q[0] = 1; q[1] = 3;
    n = request(ED_TEMPLATE, q, 2);
    r = args(n);
    {
        const uint8_t *p = r + 4 + 9 + 2 * TPL_PADS;   /* op rc slot n, "MLOGUE X\0", the pads */
        int ok = n > 7u && r[1] == 0 && r[2] == 3 && r[3] == 40 && !memcmp(r + 4, "MLOGUE X", 9) && r[13] == 36 &&
                 r[14] == 10 && r[13 + 2 * 11] == 47 && r[14 + 2 * 11] == 4;
        ok &= !memcmp(p, "CUTOFF", 7) && p[7] == TPL_NRPN && (p[8] << 7 | p[9]) == 16300;
        p += 10;
        ok &= !memcmp(p, "CUT", 4) && p[4] == TPL_NRPN && (p[5] << 7 | p[6]) == 16301;
        bad += check("GET slot 3: name, pads, parameters (upper-cased) as sent", ok);
    }
    m = put_frame(f, 1, "x", 1, TPL_CC, 128);
    bad += check("PUT of CC 128 refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "x", 1, TPL_CC14, 32);
    bad += check("PUT of CC14 32 refused (an MSB is 0..31)", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "x", 1, 3, 1);
    bad += check("PUT of type 3 refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "x", 41, TPL_CC, 1);
    bad += check("PUT of 41 parameters refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "a~b", 1, TPL_CC, 1);
    bad += check("PUT of a name with ~ refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "x", 1, TPL_CC, 1);
    bad += check("PUT one byte short refused", args(request(ED_TEMPLATE, f, m - 1u))[1] == 1u);
    f[m] = 0;
    bad += check("PUT one byte long refused", args(request(ED_TEMPLATE, f, m + 1u))[1] == 1u);
    f[5u + 2u * 4u + 1u] = 17;                        /* pad 5's channel */
    bad += check("PUT of channel 17 refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 8, "x", 1, TPL_CC, 1);
    bad += check("PUT to slot 8 refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    q[0] = 1; q[1] = 1;
    bad += check("refused PUTs stored nothing: GET slot 1 empty (rc 1)", args(request(ED_TEMPLATE, q, 2))[1] == 1u);
    q[0] = 3; q[1] = 3;
    n = request(ED_TEMPLATE, q, 2);
    bad += check("ERASE slot 3", n > 7u && args(n)[1] == 0 && args(n)[2] == 3);
    q[0] = 1;
    bad += check("GET slot 3 after ERASE: empty", args(request(ED_TEMPLATE, q, 2))[1] == 1u);
    q[1] = 0;
    n = request(ED_TEMPLATE, q, 2);
    bad += check("slot 0 kept", args(n)[1] == 0 && args(n)[3] == 2);
    q[0] = 9;
    bad += check("an unknown op: rc 1", args(request(ED_TEMPLATE, q, 2))[1] == 1u);
    printf("%s\n", bad ? "TM TEMPLATE TEST FAILED" : "tm template test passed");
    return bad != 0;
}
