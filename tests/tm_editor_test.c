/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's editor protocol: scope 2 and up in GET, SET and DESC reach the selected track's Tessera settings by
 * their TX id (editor.c ed_tx), for the web editor's MIDI pages; INFO says so (tag 0x58). Build as Tessera MIDI. */
#define EDITOR_TEST_NO_MAIN
#include "editor_test.c"

static const uint8_t *reply_args(uint32_t n)       /* the reply's arguments (after F0, the header, the command) */
{
    return n > 5u ? host_wire + 5 : host_wire;
}
static int tx_scope(void)
{
    int bad = 0;
    uint32_t x = TX_MD_GATE, n, i, tagged = 0;
    uint8_t a[4] = {(uint8_t)(2u + (x >> 7)), (uint8_t)(x & 127u), 0, 0};
    const uint8_t *r;
    reset();
    song.sel = 3;
    n = request(ED_INFO, 0, 0);
    for (i = 5; i + 3 < n; i++)
        if (host_wire[i] == 0x58u && host_wire[i + 1] == 1u && host_wire[i + 2] == TX_COUNT >> 7 && host_wire[i + 3] == (TX_COUNT & 127u))
            tagged = 1;
    bad += check("INFO carries tag 0x58 with TX_COUNT", tagged);
    n = request(ED_DESC, a, 2);
    r = reply_args(n);
    bad += check("DESC of MODULAR GATE (scope 3): echoed, an enum of 3", n > 12u && r[0] == a[0] && r[1] == a[1] && r[2] == F_ENUM);
    a[2] = (uint8_t)((8192 + 2) & 127); a[3] = (uint8_t)((8192 + 2) >> 7);
    n = request(ED_SET, a, 4);
    r = reply_args(n);
    bad += check("SET MODULAR GATE 2 on the selected track", n >= 9u && (r[2] | r[3] << 7) - 8192 == 2 && tessera_param_get(3, TX_MD_GATE) == 2 &&
                                                              tessera_param_get(2, TX_MD_GATE) == 0);
    a[2] = (uint8_t)((8192 + 9) & 127); a[3] = (uint8_t)((8192 + 9) >> 7);
    (void)request(ED_SET, a, 4);
    bad += check("SET past the range is clamped", tessera_param_get(3, TX_MD_GATE) == 2);
    n = request(ED_GET, a, 2);
    r = reply_args(n);
    bad += check("GET reads it back", n >= 9u && (r[2] | r[3] << 7) - 8192 == 2);
    x = TX_CR_OUT;
    a[0] = (uint8_t)(2u + (x >> 7)); a[1] = (uint8_t)(x & 127u);
    n = request(ED_DESC, a, 2);
    bad += check("DESC of CROW OUTPUT (scope 3)", n > 12u);
    a[0] = 2u + (TX_COUNT >> 7); a[1] = TX_COUNT & 127u;
    n = request(ED_GET, a, 2);
    bad += check("an id past TX_COUNT: no reply", n == 0u);
    a[0] = 1; a[1] = 0;
    n = request(ED_GET, a, 2);
    bad += check("scope 1 (globals) still answers", n >= 9u);
    return bad;
}

int main(void)
{
    int bad = tx_scope();
    printf("%s\n", bad ? "TM EDITOR TEST FAILED" : "tm editor test passed");
    return bad != 0;
}
