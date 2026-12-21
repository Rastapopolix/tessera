/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio) */
/* Tessera's SysEx, for usb.c (the platform's USB MIDI): included right after usb.c, wherever it is built (the
 * firmware, core_sources.h, the tests that take usb.c alone). Incoming notes, CCs and the clock reach the app
 * through usb.c's MIDI ring (midi_enqueue: USB and TRS, timestamped); the web editor's frames through ed_service. */

#if TESS_BIG_SCREEN
static void bs_hello_in(uint32_t k);                   /* screen_mirror.c: an app watching the screen */
#endif

static void app_sysex_byte(uint8_t b)                  /* each SysEx byte, and a status byte that ends one */
{
    (void)b;
#if defined(FM6_RX) && !TESSERA_MIDI_ONLY             /* (Tessera MIDI: no sounds to take in) */
    fm6_sx_byte(b);                                    /* DX7 voices, banks, parameter changes (eng_fm6.c) */
#endif
}

static int app_sysex_short(const uint8_t *m, uint32_t n)   /* a short whole message: 1 if Tessera took it */
{
    (void)m; (void)n;
#if TESS_BIG_SCREEN
    if (n == 6u && m[1] == 0x7Du && m[2] == 'F' && m[3] == 'S') {
        bs_hello_in(m[4]);                             /* BIG SCREEN's hello (screen_mirror.c) */
        return 1;
    }
#endif
    return 0;
}
