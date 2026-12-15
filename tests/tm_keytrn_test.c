/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's KEY TRNS (MIDI SETUP; midi_control.c, midi_out.c): notes on channel IN play nothing and transpose
 * every track but the drums by their distance from C4, until the next; OFF: those notes play as before; a note held
 * across a change still ends; IN saved with the settings, NOW not; a project load leaves both. Built as Tessera MIDI
 * by tests/run_tests.sh, and as Cosmati (midi_control.c, seq.c oxi_ktrn): there the sequenced notes move, live keys
 * play as played, and IN is the project's */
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
static void clear(void) { drain(); mo_r = mo_w; ons = offs = 0; }
static void run(uint32_t n)                             /* (the sequencer's blocks: TM's events and MIDI FX; Cosmati's mix) */
{
#if TESSERA_MIDI_ONLY
    while (n--) { events_block(CTL); mfx_tick(CTL); drain(); }
#else
    int32_t blk[2u * CTL];
    while (n--) { mix_block(blk, CTL); drain(); }
#endif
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
        tessera.midi_ch[k] = (uint8_t)(k + 1u);
    }
    song.g[G_ROUTE] = 0;                                /* CH1-8: channel k, track k */
    mcheck("power-on: KEY TRNS IN OFF, NOW 0", song.g[G_KTRNIN] == 0 && song.g[G_KTRN] == 0);
    clear();
    in_note(7, 65, 100);
    drain();
#if TESSERA_MIDI_ONLY
    mcheck("IN OFF: a note on ch 8 plays T8 as before", ons == 1u && got_note == 65u && song.g[G_KTRN] == 0);
#else
    mcheck("IN OFF: a note on ch 8 moves nothing", song.g[G_KTRN] == 0);   /* (Cosmati: MIDI IN's notes not echoed out) */
#endif
    in_note(7, 65, 0);
    song.g[G_KTRNIN] = 8;
    clear();
    in_note(7, 65, 100);
    drain();
    mcheck("IN CH8: the same note plays nothing", ons == 0u && song.g[G_KTRN] == 5);
    in_note(7, 65, 0);
    song.g[G_KTRN] = 0;

    song.g[G_KTRNIN] = 16;
    clear();
    in_note(15, 65, 100);
    drain();
    mcheck("IN CH16: F4 on ch 16 plays nothing, NOW +5", ons == 0u && song.g[G_KTRN] == 5);
    in_note(15, 65, 0);
    mcheck("... its note-off: NOW stays +5 (latched)", song.g[G_KTRN] == 5);
#if !TESSERA_MIDI_ONLY
    {                                                   /* (Cosmati: a STEP track's step moved, the keys not) */
        track_t *t = &trk[1];
        int32_t blk[2u * CTL];
        tessera.mode[1] = TESS_ENG_OFF;
        memset(t->step, 0, sizeof t->step);
        t->p[P_SLEN] = 4; t->p[P_SDIV] = 0;
        t->step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0, 100};
        song.g[G_BPM] = 120;
        clear();
        transport_req = 1;
        for (k = 0; k < 64u; k++) { mix_block(blk, CTL); drain(); }
        transport_req = 2;
        for (k = 0; k < 16u; k++) { mix_block(blk, CTL); drain(); }
        stop_transport();
        for (k = 0; k < 64u; k++) { mix_block(blk, CTL); drain(); }
        snprintf(line, sizeof line, "T2's step C4 goes out as F4 (got %u: note %u)", (unsigned)ons, (unsigned)got_note);
        mcheck(line, ons >= 1u && got_note == 65u);
        memset(t->step, 0, sizeof t->step);
    }
    clear();
    in_note(15, 57, 100);
    in_note(15, 57, 0);
    mcheck("A3 on ch 16: NOW -3", song.g[G_KTRN] == -3);
    in_note(15, 108, 100);
    in_note(15, 108, 0);
    mcheck("C8: at most +24", song.g[G_KTRN] == 24);
    in_note(15, 60, 100);
    in_note(15, 60, 0);
    mcheck("C4: back to 0", song.g[G_KTRN] == 0);
    mcheck("the project's (not kept on a load)", !glo_kept(G_KTRNIN) && !glo_kept(G_KTRN));
    for (k = 0; k < NPAGES && !str_eq(PAGES[k].title, "KEY TRNS"); k++)
        ;
    mcheck("KEY TRNS a page of SETUP", k < NPAGES && PAGES[k].id[0] == G_KTRNIN);
#else
    clear();
    in_note(1, 60, 100);
    drain();
    snprintf(line, sizeof line, "T2: C4 in goes out as F4 (got %u: note %u)", (unsigned)ons, (unsigned)got_note);
    mcheck(line, ons == 1u && got_note == 65u);
    clear();
    in_note(15, 57, 100);                               /* (A3: -3, while T2's F4 is held) */
    in_note(15, 57, 0);
    mcheck("A3 on ch 16: NOW -3", song.g[G_KTRN] == -3);
    in_note(1, 60, 0);
    drain();
    mcheck("T2's held note still ends", offs >= 1u);
    clear();
    in_note(1, 62, 100);
    drain();
    mcheck("T2: D4 now goes out as B3", ons == 1u && got_note == 59u);
    in_note(1, 62, 0);
    clear();
    in_note(3, 36, 100);                                /* (T4: the drum track) */
    drain();
    mcheck("the drum track (T4): not moved", ons == 1u && got_note == 36u);
    in_note(3, 36, 0);
    in_note(15, 108, 100);
    in_note(15, 108, 0);
    mcheck("C8: at most +24", song.g[G_KTRN] == 24);
    in_note(15, 60, 100);
    in_note(15, 60, 0);
    mcheck("C4: back to 0", song.g[G_KTRN] == 0);
    {
        persist_t p;                                    /* IN saved and back (settings_persist.c), NOW not */
        memset(&p, 0, sizeof p);
        settings_ktrn = 16;
        settings_export(&p);
        settings_ktrn = 0;
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        mcheck("IN CH16 saved and back", settings_ktrn == 16u);
        memset(&p, 0, sizeof p);
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        mcheck("untagged: OFF", settings_ktrn == 0u);
    }
    song.g[G_KTRNIN] = 3, song.g[G_KTRN] = 7;
    mcheck("both kept on a project load (the device's)", glo_kept(G_KTRNIN) && glo_kept(G_KTRN));
#endif
    {                                                   /* RUN HELD (midi_control.c krun_shut): T2's steps sound only while
                                                         * a key is held on IN; the drums are not held back */
        track_t *t = &trk[1];
        uint32_t quiet, held, after, i;
        tessera.mode[1] = TESS_ENG_OFF;
        memset(t->step, 0, sizeof t->step);
        t->p[P_SLEN] = 4; t->p[P_SDIV] = 0;
        for (i = 0; i < 4u; i++) t->step[i] = (step_t){{(uint8_t)(60u + 2u * i)}, 1, ST_NOTE, 0, 0, 100};
        song.g[G_BPM] = 120;
        song.g[G_KTRNIN] = 16, song.g[G_KTRN] = 0, song.g[G_KRUN] = 1;
        clear();
        transport_req = 1;
        run(2048);
        quiet = ons;
        in_note(15, 60, 100);                           /* (C4: held, no transpose) */
        clear();
        run(2048);
        held = ons;
        clear();
        in_note(15, 60, 0);
        drain();
        after = offs;
        clear();
        run(2048);
        snprintf(line, sizeof line, "RUN HELD: silent %u, a key held %u, its release ends %u, silent %u",
                 (unsigned)quiet, (unsigned)held, (unsigned)after, (unsigned)ons);
        mcheck(line, quiet == 0u && held >= 2u && ons == 0u);
        song.g[G_KRUN] = 0;
        clear();
        run(2048);
        mcheck("RUN FREE: T2 plays again with no key", ons >= 2u);
        transport_req = 2;
        run(16);
        stop_transport();
        run(64);
        memset(t->step, 0, sizeof t->step);
        song.g[G_KTRNIN] = 0;
        for (k = 0; k < NPAGES && !str_eq(PAGES[k].title, "KEY TRNS"); k++)
            ;
        mcheck("RUN on KEY TRNS's KNOB 3, saved with the project", k < NPAGES && PAGES[k].id[2] == G_KRUN && !glo_kept(G_KRUN));
        mcheck("RUN found by id", pid_find(PID_GLOBAL(G_KRUN)) != 0);
    }
    mcheck("found by id, named", pid_find(PID_GLOBAL(G_KTRNIN)) && pid_find(PID_GLOBAL(G_KTRN)));
    printf("%s\n", mfails ? "TM KEYTRN TEST FAILED" : "tm keytrn test passed");
    return mfails != 0;
}
