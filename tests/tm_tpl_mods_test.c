/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's device templates on the MODS CC map (ui_cords.c, tpl.c): a CC mod on a track whose DEVICE (FX >
 * PROGRAM) is a template shows the template's control by name where its TYPE and number match one (the row's four
 * letters too), OCT- + KNOB 3 steps through the template's controls (TYPE and number together), DEVICE NONE steps the
 * number again. The store and the protocol: tm_tpl_test. Built as Tessera MIDI */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_tpl_mods_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* a template of n controls named CUTOFF, CUT, CUT.. of type ty from number num up, into slot k */
static void put(uint32_t k, const char *name, uint32_t n, uint32_t ty, uint32_t num)
{
    static tpl_t t;
    memset(&t, 0, sizeof t);
    t.used = 1;
    t.n = (uint8_t)n;
    memcpy(t.name, name, strlen(name));
    for (uint32_t i = 0; i < n; i++) {
        memcpy(t.p[i].name, i ? "CUT" : "CUTOFF", i ? 3 : 6);
        t.p[i].msg = (uint16_t)(ty << 14 | (num + i));
    }
    CHECK(tpl_ok(&t) && !tpl_put(k, &t), "PUT %s into slot %u", name, k);
    tpl_cache_read();
    tpl_buf_at = 0;
}

int main(void)
{
    cord_t c = {0};
    uint32_t i;
    ui_power_on();
    put(2, "MONO", 3, TPL_CC, 74);                     /* (CUTOFF CC 74, CUT CC 75, CUT CC 76) */
    put(3, "NRPN", 2, TPL_NRPN, 300);                  /* (CUTOFF NRPN 300, CUT NRPN 301) */
    cord_clear();
    c.dst = CD_CC; c.dst_trk = 1; c.offset = 100;
    cord_set(0, &c);
    cord_cc_set(0, 74);
    tessera_param_set(1, TX_TPL, 0);
    CHECK(!strcmp(cu_dst_name(cord_get(0)), "CC 74") && !strcmp(cu_dst_mono(cord_get(0)), "CC74"),
          "a CC mod on a track without a template: CC 74, CC74");
    tessera_param_set(1, TX_TPL, 3);
    CHECK(!strcmp(cu_dst_name(cord_get(0)), "CUTOFF") && !strcmp(cu_dst_mono(cord_get(0)), "CUTO"),
          "T2 DEVICE MONO: CUTOFF, CUTO");
    tessera_param_set(0, TX_TPL, 4);
    CHECK(!strcmp(cu_dst_name(cord_get(0)), "CUTOFF"), "  another track's template: no change");
    cord_ui_sel = 0;
    (void)cu_cc_knob(1);
    CHECK(cord_cc_n14(0) == 75u && cord_cct[0] == CCT_CC && !strcmp(cu_dst_name(cord_get(0)), "CUT"),
          "OCT- + KNOB 3 right: the next control, CUT (CC 75)");
    for (i = 0; i < 5u; i++) (void)cu_cc_knob(1);
    CHECK(cord_cc_n14(0) == 76u, "  stops at the last (CC 76)");
    tessera_param_set(1, TX_TPL, 4);
    CHECK(!strcmp(cu_dst_name(cord_get(0)), "CC 76"), "T2 DEVICE NRPN: CC 76 is none of its controls: CC 76");
    (void)cu_cc_knob(1);
    CHECK(cord_cct[0] == CCT_NRPN && cord_cc_n14(0) == 300u && !strcmp(cu_dst_name(cord_get(0)), "CUTOFF"),
          "  KNOB 3: its first control, TYPE NRPN, 300");
    (void)cu_cc_knob(-1);
    CHECK(cord_cc_n14(0) == 300u, "  KNOB 3 left at the first: stays");
    tessera_param_set(1, TX_TPL, 0);
    (void)cu_cc_knob(1);
    CHECK(cord_cct[0] == CCT_NRPN && cord_cc_n14(0) == 301u && !strcmp(cu_dst_name(cord_get(0)), "NRPN 301"),
          "DEVICE NONE: KNOB 3 steps the number again (NRPN 301)");
    {                                                   /* HOME's knobs (params.c tmk_words, tmk_desc): CC 74 by name */
        char w[8];
        song.sel = 1;
        tessera_param_set(1, TX_TPL, 3);
        tmk_words(w, tmk_what(TSEL, 0));
        CHECK(!strcmp(w, "CUTOFF"), "HOME KNOB 1 (CC 74) on T2 DEVICE MONO: CUTOFF");
        tmk_words(w, 77);
        CHECK(!strcmp(w, "CC77"), "  CC 77, none of its controls: CC77");
        tessera_param_set(1, TX_TPL, 4);
        tmk_words(w, 74);
        CHECK(!strcmp(w, "CC74"), "  DEVICE NRPN (no plain CC 74): CC74");
        song.sel = 0;
        tessera_param_set(1, TX_TPL, 3);
        tmk_words(w, 74);
        CHECK(!strcmp(w, "CC74"), "  T1 selected, the template T2's: CC74");
    }
    printf("%s\n", fails ? "TM TEMPLATE MODS TEST FAILED" : "tm template mods test passed");
    return fails != 0;
}
