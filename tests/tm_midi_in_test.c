/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI: notes from MIDI IN go out again, on the channel of the track they play, moved by its TRANSPOSE
 * (MIDI_ONLY.md "Live keys and MIDI in"). ROUT SEL: any channel plays the selected track (T6 here); ROUT CH1-8: channel
 * k plays track k. Each note-on gets its note-off; THRU OFF sends none; THRU and CLOCK TO are saved. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

static uint32_t ons, offs, got_ch, got_note;
static void drain(void)
{
    while (mo_r != mo_w) {
        uint32_t e = midi_out_q[mo_r++ % MQ], st = (e >> 8) & 0xF0u;
        if (st == 0x90u && (e >> 24)) { ons++; got_ch = (e >> 8) & 15u; got_note = (e >> 16) & 127u; }
        else if (st == 0x80u || st == 0x90u) offs++;
    }
}
static void in_note(uint32_t ch, uint32_t note, uint32_t vel)   /* a USB MIDI packet, as the host sends it */
{
    midi_in_event((vel ? 0x09u | (0x90u | ch) << 8 : 0x08u | (0x80u | ch) << 8) | note << 16 | vel << 24);
    for (uint32_t i = 0; i < 4u; i++) { events_block(CTL); frame(); }
}

int main(void)
{
    uint32_t k;
    char line[96];
    ui_power_on();
    tessera_ensure_init();
    usb.config = 1;
    settings_midi_out = MIDI_OUT_ALL;
    for (k = 0; k < NTRK; k++) {
        trk[k].p[P_MUTE] = 0;
        trk[k].p[P_SCALE] = 0;                          /* (CHR: every note its own) */
        tessera.midi_ch[k] = (uint8_t)(k + 1u);         /* track k on channel k + 1 */
    }
    tessera.midi_tr[5] = 2;
    song.sel = 5;
    song.g[G_ROUTE] = 1;                                /* SEL */
    mo_r = mo_w; ons = offs = 0;
    in_note(0, 60, 100);
    drain();
    snprintf(line, sizeof line, "SEL: ch 1 C4 in plays T6, out on its ch 6, +2 (got %u: ch %u note %u)",
             (unsigned)ons, (unsigned)got_ch + 1u, (unsigned)got_note);
    mcheck(line, ons == 1u && got_ch == 5u && got_note == 62u);
    in_note(0, 60, 0);
    drain();
    mcheck("SEL: its note-off follows", offs == 1u);

    song.g[G_ROUTE] = 0;                                /* CH1-8: channel k, track k */
    mo_r = mo_w; ons = offs = 0;
    in_note(2, 64, 90);
    drain();
    snprintf(line, sizeof line, "CH1-8: ch 3 E4 in plays T3, out on its ch 3 (got %u: ch %u note %u)",
             (unsigned)ons, (unsigned)got_ch + 1u, (unsigned)got_note);
    mcheck(line, ons == 1u && got_ch == 2u && got_note == 64u);
    in_note(2, 64, 0);
    drain();
    mcheck("CH1-8: its note-off follows", offs == 1u);

    song.g[G_THRU] = THRU_OFF;                          /* THRU OFF: the track plays, nothing goes out */
    mo_r = mo_w; ons = offs = 0;
    in_note(2, 64, 90);
    drain();
    mcheck("THRU OFF: nothing out", ons == 0u && (live_held[2][2] & 1u));
    song.g[G_THRU] = THRU_TRACK;                        /* (TRACK again while held: the off still goes out) */
    in_note(2, 64, 0);
    drain();
    mcheck("THRU OFF, a note held: no note-on later", ons == 0u);
    {
        persist_t p;                                    /* the setting saved and back (settings_persist.c) */
        memset(&p, 0, sizeof p);
        settings_thru[0] = THRU_OFF; settings_thru[2] = 3; settings_thru[3] = 16;
        settings_export(&p);
        memset(settings_thru, 0, sizeof settings_thru);
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        mcheck("THRU OFF, PASS ALL, CH 16 saved and back; older firmware's NOTES THRU byte OFF",
               settings_thru[0] == THRU_OFF && settings_thru[2] == 3u && settings_thru[3] == 16u &&
               p.favorites.factory[8][16] == IN_OUT_OFF_TAG);
        settings_thru[0] = THRU_RAW; settings_thru[2] = 0; settings_thru[3] = 0;
        settings_export(&p);
        settings_thru[0] = THRU_OFF;
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        mcheck("THRU RAW saved and back", settings_thru[0] == THRU_RAW);
        memset(&p, 0, sizeof p);                        /* settings from before THRU: NOTES THRU's byte decides */
        p.favorites.factory[8][16] = IN_OUT_OFF_TAG;
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        mcheck("  from older firmware: NOTES THRU OFF -> THRU OFF", settings_thru[0] == THRU_OFF && !settings_thru[1]);
        memset(&p, 0, sizeof p);
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        mcheck("  from older firmware: NOTES THRU ON (or never set) -> THRU TRACK", settings_thru[0] == THRU_TRACK);
        mo_clk_port = 1u << 3;
        settings_export(&p);
        mo_clk_port = 0;
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        mcheck("CLOCK TO DEV 4 saved and back", mo_clk_port == 8u);
        mo_clk_port = 0;
        settings_export(&p);
        settings_import(&p, (int)sizeof p);
        settings_thru[0] = THRU_TRACK;
        /* NOTES OUT (#1112): its own byte; settings from the standard build, whatever its NOTES OUT, come up ALL */
        memset(&p, 0, sizeof p);
        for (uint32_t v = 0; v < 3u; v++) {
            p.favorites.factory[15][30] = (uint8_t)(v << 5);
            p.favorites.factory[8][17] = 0;
            p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
            if (settings_midi_out != MIDI_OUT_ALL) break;
            if (v == 2u) mcheck("NOTES OUT: the standard build's KEYS / ALL / OFF all come up ALL", 1);
        }
        if (settings_midi_out != MIDI_OUT_ALL) mcheck("NOTES OUT: the standard build's KEYS / ALL / OFF all come up ALL", 0);
        for (uint32_t v = 0; v < 3u; v++) {
            settings_midi_out = (uint8_t)v;
            p.favorites.factory[15][30] = 2u << 5;      /* (the standard build's OFF, kept as it is) */
            settings_export(&p);
            settings_midi_out = 9;
            p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
            mcheck(v == 0u ? "NOTES OUT KEYS saved and back" : v == 1u ? "NOTES OUT ALL saved and back"
                                                                     : "NOTES OUT OFF saved and back", settings_midi_out == v);
            mcheck("  the standard build's NOTES OUT bits kept", ((p.favorites.factory[15][30] >> 5) & 3u) == 2u);
        }
        settings_midi_out = MIDI_OUT_ALL;
    }
    printf("%s\n", mfails ? "FAILED" : "all ok");
    return mfails != 0;
}
