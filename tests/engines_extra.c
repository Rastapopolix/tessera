/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The engines the FM-1 leaves out for flash, built where they fit: SID (engine 3), DRUM's SID KIT and SID DIGI, and
 * MACRO (engine 21, Plaits), PHASE (engine 15, the CZ-1's phase distortion) and EXT (engine 22, no sound: the notes go
 * out only). On in the plugin (platform/plugin/core_defs.txt) and the Daisy (platform/daisy, Andamento),
 * off on the FM-1 (core.h). Built with a target's options (tests/tsp_cross.sh: plugin at 44.1 kHz, daisy at 48 kHz),
 * with MELODEE_SID, MELODEE_SID_KIT, MELODEE_PLAITS and MELODEE_PHASE on and Plaits' objects linked. For each: the engine is offered
 * (eng_ok, in the engine order), a track of it plays a held note (sounding, finite, within full scale) and stops after
 * its release, and a .tsp saved with it loads back with the same engine and sound, byte for byte.
 *   engines_extra        exit 0: passed */
#include "../platform/core/core_unit.c"

#if !MELODEE_SID || !MELODEE_SID_KIT || !MELODEE_PLAITS || !MELODEE_PHASE || !MELODEE_EXT
#error "engines_extra.c: build with -DMELODEE_SID=1 -DMELODEE_SID_KIT=1 -DMELODEE_PLAITS=1 -DMELODEE_PHASE=1 -DMELODEE_EXT=1"
#endif

static uint8_t tsp_a[65536], tsp_b[65536];
static float l[512], r[512];
static int fails;

static void check(int ok, const char *what)
{
    printf("engines_extra: %-72s %s\n", what, ok ? "ok" : "FAILED");
    fails += !ok;
}

/* frames of audio: the peak and the mean square of both sides; 0 when any sample is not finite */
static int play(uint32_t frames, double *peak, double *ms)
{
    uint32_t k, i;
    double s = 0, p = 0;
    for (k = 0; k < frames; k += 512u) {
        tess_core_render(l, r, 0, 512u);
        for (i = 0; i < 512u; i++) {
            if (!isfinite(l[i]) || !isfinite(r[i]))
                return 0;
            s += (double)l[i] * l[i] + (double)r[i] * r[i];
            if (fabs(l[i]) > p) p = fabs(l[i]);
            if (fabs(r[i]) > p) p = fabs(r[i]);
        }
    }
    *peak = p;
    *ms = s / (2.0 * frames);
    return 1;
}

static int offered(uint32_t e)
{
    uint32_t n;
    if (!eng_ok(e))
        return 0;
    for (n = 0; n < NENG_SHOWN; n++)
        if (ENGINE_ORDER[n] == e)
            return 1;
    return 0;
}

/* track tr on engine e, preset p: a note held 1 s, released, 3 s more; then a save and a load */
static void one(const char *name, uint32_t tr, uint32_t e, uint32_t p, uint32_t note)
{
    char what[96];
    double pk = 0, ms = 0, pk2 = 0, ms2 = 0;
    uint32_t i, na, nb, rate = tess_core_rate();
    track_t *t = &trk[tr];
    tess_core_boot();
    tess_core_transport(0);
    for (i = 0; i < NTRK; i++)                    /* (only this track sounds) */
        trk[i].p[P_MUTE] = i != tr;
    engine_load_of(t, e, p);
    play(rate / 4u, &pk, &ms);                    /* (the switch's fade) */
    snprintf(what, sizeof what, "%s: offered (in the engine list), the track's engine", name);
    check((e == ENGI_DRUM || offered(e)) && t->engine == e, what);
    trk_note_on(t, note, 100);
    int fin = play(rate, &pk, &ms);
    trk_note_off(t, note);
    fin &= play(3u * rate, &pk2, &ms2);
    pk2 = 0;
    fin &= play(rate / 2u, &pk2, &ms2);           /* (the last half second: the release is over) */
    printf("engines_extra:   %s: held note peak %.3f, rms %.4f; after its release peak %.5f\n", name, pk, sqrt(ms), pk2);
    snprintf(what, sizeof what, "%s: a held note sounds, finite, within full scale", name);
    check(fin && sqrt(ms) > 0.001 && pk <= 1.0, what);
    snprintf(what, sizeof what, "%s: silent after the note's release", name);
    check(pk2 < 0.001, what);
    na = tess_core_save(tsp_a, sizeof tsp_a);
    tess_core_boot();
    nb = !tess_core_load(tsp_a, na) && trk[tr].engine == e ? tess_core_save(tsp_b, sizeof tsp_b) : 0;
    snprintf(what, sizeof what, "%s: saved as .tsp (%u B), loaded: the same engine, the same bytes", name, (unsigned)na);
    if (getenv("EE_DUMP") && nb == na) for (i = 0; i < na; i++) if (tsp_a[i] != tsp_b[i]) printf("  diff at %u: %u %u\n", (unsigned)i, tsp_a[i], tsp_b[i]);
    check(na && nb == na && !memcmp(tsp_a, tsp_b, na), what);
}

/* PHASE with EG SPLIT: its own envelopes (P_FM1..P_FM4) take part, show PHASE's labels and pages, and save */
static void split_env(void)
{
    track_t *t = &trk[0];
    double pk = 0, ms = 0, pk2 = 0, ms2 = 0;
    uint32_t i, rate = tess_core_rate(), na, nb, pages = 0;
    tess_core_boot();
    tess_core_transport(0);
    for (i = 0; i < NTRK; i++)
        trk[i].p[P_MUTE] = i != 0;
    engine_load_of(t, ENGI_PHASE, 0);
    t->p[P_E7] = 1;                               /* EG SPLIT */
    t->p[P_FM3_REL] = 90;                         /* DCA 2: a long release */
    t->p[P_E4] = 20;                              /* the second line on */
    song.sel = 0;
    for (i = 0; i < NELEM(PAGES); i++)
        pages += page_visible(i) && PAGES[i].id[0] >= P_FM1_ATK && PAGES[i].id[0] <= P_FM4_LEVEL;
    check(pages == 5u && str_eq(track_desc(t, P_FM1_ATK)->label, "AW1") && str_eq(track_desc(t, P_FM4_LEVEL)->label, "LVP"),
          "PHASE: EG SPLIT shows its 5 pages, its labels (AW1 .. LVP)");
    t->p[P_E7] = 0;
    pages = 0;
    for (i = 0; i < NELEM(PAGES); i++)
        pages += page_visible(i) && PAGES[i].id[0] >= P_FM1_ATK && PAGES[i].id[0] <= P_FM4_LEVEL;
    check(!pages, "PHASE: EG LINK hides them");
    t->p[P_E7] = 1;
    play(rate / 4u, &pk, &ms);
    trk_note_on(t, 60, 100);
    int fin = play(rate, &pk, &ms);
    trk_note_off(t, 60);
    fin &= play(rate / 2u, &pk2, &ms2);
    printf("engines_extra:   PHASE (EG SPLIT): held peak %.3f, rms %.4f; 0.5 s after release peak %.4f\n", pk, sqrt(ms), pk2);
    check(fin && sqrt(ms) > 0.001 && pk <= 1.0 && pk2 > 0.0005, "PHASE: EG SPLIT sounds, DCA 2's release rings on");
    na = tess_core_save(tsp_a, sizeof tsp_a);
    tess_core_boot();
    nb = !tess_core_load(tsp_a, na) && trk[0].engine == ENGI_PHASE && trk[0].p[P_E7] == 1 && trk[0].p[P_FM3_REL] == 90 ?
         tess_core_save(tsp_b, sizeof tsp_b) : 0;
    check(na && nb == na && !memcmp(tsp_a, tsp_b, na), "PHASE: EG SPLIT's settings save and load (TSP_TRACKS)");
}

/* every PHASE preset: a held note sounds (a peak of 0.1 or more: plucks and bells decay inside the held second, so
 * their rms is low), within full scale, and is gone after its release (PHASE_ALL=1: the levels, for tuning the bank) */
static void phase_bank(void)
{
    const engine_t *en = ENGINES[ENGI_PHASE];
    uint32_t k, i, rate = tess_core_rate(), loud = 0, quiet = 0, ringing = 0, bad = 0;
    double lo = 1, hi = 0;   /* (the peaks') */
    for (k = 0; k < en->npresets; k++) {
        double pk = 0, ms = 0, pk2 = 0, ms2 = 0;
        track_t *t = &trk[0];
        uint32_t note = en->presets[k].mono ? 40u : 60u;
        tess_core_boot();
        tess_core_transport(0);
        for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = i != 0;
        engine_load_of(t, ENGI_PHASE, k);
        play(rate / 4u, &pk, &ms);
        trk_note_on(t, note, 100);
        int fin = play(rate, &pk, &ms);
        trk_note_off(t, note);
        fin &= play(3u * rate, &pk2, &ms2);
        pk2 = 0;
        fin &= play(rate / 2u, &pk2, &ms2);
        double rms = sqrt(ms);
        if (getenv("PHASE_ALL"))
            printf("engines_extra:   PHASE %-10s peak %.3f rms %.4f tail %.5f\n", en->presets[k].name, pk, rms, pk2);
        bad += !fin;
        loud += pk > 0.9;
        quiet += pk < 0.1 || rms < 0.005;
        ringing += pk2 >= 0.001;
        if (pk < lo) lo = pk;
        if (pk > hi) hi = pk;
    }
    char what[96];
    snprintf(what, sizeof what, "PHASE: all %u presets sound, finite, peaks 0.1 .. 0.9 (%.3f .. %.3f)",
             (unsigned)en->npresets, lo, hi);
    check(!bad && !loud && !quiet, what);
    check(!ringing, "PHASE: every preset silent 3.5 s after its release");
}

/* EXT: offered last, a held note silent while its note goes out on the track's channel (the plugin's MIDI out), saved
 * and loaded as EXT; GENERATE keeps an EXT track EXT */
static void ext(void)
{
    double pk = 0, ms = 0;
    uint32_t i, na, nb, rate = tess_core_rate(), on = 0;
    track_t *t = &trk[1];
    tess_core_boot();
    tess_core_transport(0);
    for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = i != 1u;
    engine_load_of(t, ENGI_EXT, 0);
    play(rate / 4u, &pk, &ms);
    check(offered(ENGI_EXT) && ENGINE_ORDER[NENG_SHOWN - 1u] == ENGI_EXT && t->engine == ENGI_EXT &&
          str_eq(ENGINES[ENGI_EXT]->name, "EXT"), "EXT: offered, last in the engine list, the track's engine");
    midi_out_seq = 1;
    trk_note_on(t, 60, 100);
    midi_out_seq = 0;
    int fin = play(rate, &pk, &ms);
#ifdef TESS_PLUGIN_IO
    {
        uint32_t pkt, fr;
        while (tess_core_midi_out(&pkt, &fr)) on |= (pkt >> 8 & 0xF0u) == 0x90u && (pkt >> 16 & 0x7Fu) == 60u && pkt >> 24;
    }
#else
    on = 1;                                       /* (a build without the plugin's MIDI out ring) */
#endif
    trk_note_off(t, 60);
    play(rate / 2u, &pk, &ms);
    check(fin && pk < 0.0001 && on, "EXT: a held note silent, its note on out on MIDI");
    na = tess_core_save(tsp_a, sizeof tsp_a);
    tess_core_boot();
    nb = !tess_core_load(tsp_a, na) && trk[1].engine == ENGI_EXT ? tess_core_save(tsp_b, sizeof tsp_b) : 0;
    check(na && nb == na && !memcmp(tsp_a, tsp_b, na), "EXT: saved as .tsp, loaded: EXT, the same bytes");
#if TESS_GENERATE
    generate(0, 7, 50, 0);
    check(trk[1].eng_req == ENGI_EXT && trk[0].eng_req != ENGI_EXT, "EXT: GENERATE keeps the EXT track EXT, rolls no other");
#endif
}

/* an EXT track's MIDI FX (midi_out.c mfx_*, core.h P_MECHO ..): off on a new EXT track; ECHO and PITCH's DOUBLE on its
 * notes, not on a PHASE track's whose slots hold the same values (its EG SPLIT's); their pages on the EXT track only;
 * saved and loaded with negative values and past 127 kept */
static void ext_fx(void)
{
    double pk = 0, ms = 0;
    uint32_t i, rate = tess_core_rate(), na, nb, pages[2] = {0, 0}, ons[2] = {0, 0};
    track_t *t = &trk[1], *u = &trk[2];
    tess_core_boot();
    tess_core_transport(0);
    for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = i != 1u && i != 2u;
    engine_load_of(t, ENGI_PHASE, 0);
    t->p[P_MVMAX] = 9;                            /* (PHASE's: EXT's VELOCITY HIGH starts over) */
    engine_load_of(t, ENGI_EXT, 0);
    engine_load_of(u, ENGI_PHASE, 0);
#ifdef TESS_PLUGIN_IO
    {
        uint32_t pkt, fr;
        play(rate / 8u, &pk, &ms);                /* (the loads' panic done) */
        while (tess_core_midi_out(&pkt, &fr)) {}  /* (the ring empty: what the checks before sent) */
    }
#endif
    check(t->p[P_METIME] == 5 && t->p[P_MVMAX] == 127 && t->p[P_MSCURVE] == 127 && t->p[P_MDVEL] == 100 && !t->p[P_MECHO],
          "EXT FX: off on a new EXT track");
    for (i = 0; i < NPAGES; i++) {
        song.sel = 1; pages[0] += mfx_page(i) && page_visible(i);
        song.sel = 2; pages[1] += mfx_page(i) && page_visible(i);
    }
    song.sel = 0;
    if (pages[0] != 11u || pages[1]) printf("  pages %u %u\n", (unsigned)pages[0], (unsigned)pages[1]);
    check(pages[0] == 11u && !pages[1], "EXT FX: ECHO .. TIMING, CHANNELS .. MODULAR on the EXT track only");
    t->p[P_MECHO] = u->p[P_MECHO] = 2; t->p[P_METIME] = u->p[P_METIME] = 8;   /* (2 repeats 10 ms apart) */
    t->p[P_MEPIT] = 4; t->p[P_MDBL] = -12;
    midi_out_seq = 1;
    trk_note_on(t, 60, 100);
    trk_note_on(u, 67, 100);
    midi_out_seq = 0;
    play(rate / 4u, &pk, &ms);
    trk_note_off(t, 60);
    trk_note_off(u, 67);
    play(rate / 4u, &pk, &ms);
#ifdef TESS_PLUGIN_IO
    {
        uint32_t pkt, fr, want = 0, got = 0;
        while (tess_core_midi_out(&pkt, &fr)) {
            uint32_t ch = pkt >> 8 & 15u, n = pkt >> 16 & 0x7Fu;
            if ((pkt >> 8 & 0xF0u) != 0x90u || !(pkt >> 24) || ch < 1u || ch > 2u) continue;
            ons[ch - 1u]++;
            if (ch == 1u) got |= (n == 60u) | (n == 64u) << 1 | (n == 68u) << 2 | (n == 48u) << 3 | (n == 52u) << 4 | (n == 56u) << 5;
        }
        want = 63u;
        if (ons[0] != 6u || got != want || ons[1] != 1u)
            printf("  ons %u %02X %u\n", (unsigned)ons[0], (unsigned)got, (unsigned)ons[1]);
        check(ons[0] == 6u && got == want && ons[1] == 1u, "EXT FX: the EXT track's note, its DOUBLE and two echoes of each, "
              "the PHASE track's alone");
    }
#endif
    t->p[P_MEPIT] = -5; t->p[P_MNUDGE] = 7; t->p[P_MSCURVE] = 200; t->p[P_MDBL] = -24;
    na = tess_core_save(tsp_a, sizeof tsp_a);
    tess_core_boot();
    nb = !tess_core_load(tsp_a, na) ? tess_core_save(tsp_b, sizeof tsp_b) : 0;
    check(trk[1].p[P_MEPIT] == -5 && trk[1].p[P_MNUDGE] == 7 && trk[1].p[P_MSCURVE] == 200 && trk[1].p[P_MDBL] == -24 &&
          trk[1].p[P_MECHO] == 2 && na && nb == na && !memcmp(tsp_a, tsp_b, na), "EXT FX: saved and loaded as they were");
#if TESS_GENERATE
    generate(0, 7, 50, 0);
    check(trk[1].eng_req == ENGI_EXT && trk[1].p[P_MEPIT] == -5 && trk[1].p[P_MECHO] == 2, "EXT FX: GENERATE keeps them");
#endif
}

/* an EXT track's routing (TX_*: SPLIT, VEL LAYER, CHANNELS ROUND, PROGRAM, MODULAR's ACC CC and GATE TRIG): the
 * channels its notes go out on, the Program Change, the CC before the first note, each note's off 10 ms on; saved */
static void ext_route(void)
{
    double pk = 0, ms = 0;
    uint32_t i, rate = tess_core_rate(), na, nb;
    track_t *t = &trk[1];
    tess_core_boot();
    tess_core_transport(0);
    for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = i != 1u;
    engine_load_of(t, ENGI_EXT, 0);
    tessera_param_set(1, TX_RT_SPLO, 72); tessera_param_set(1, TX_RT_SPCH, 5);
    tessera_param_set(1, TX_RT_VLAT, 120); tessera_param_set(1, TX_RT_VLCH, 7);
    tessera_param_set(1, TX_CH_RR, TESS_RR_ROUND); tessera_param_set(1, TX_CH_RRN, 3);
    tessera_param_set(1, TX_RT_PROG, 10); tessera_param_set(1, TX_MD_ACC, 20); tessera_param_set(1, TX_MD_GATE, 1);
#ifdef TESS_PLUGIN_IO
    {
        uint32_t pkt, fr, got = 0, offs = 0, bad = 0;
        play(rate / 8u, &pk, &ms);
        while (tess_core_midi_out(&pkt, &fr)) {}
        play(rate / 2u, &pk, &ms);                /* (PROGRAM: once the knob rests) */
        midi_out_seq = 1;
        trk_note_on(t, 60, 100); trk_note_on(t, 62, 100); trk_note_on(t, 74, 100); trk_note_on(t, 64, 125);
        midi_out_seq = 0;
        play(rate / 8u, &pk, &ms);
        trk_note_off(t, 60); trk_note_off(t, 62); trk_note_off(t, 74); trk_note_off(t, 64);
        play(rate / 8u, &pk, &ms);
        while (tess_core_midi_out(&pkt, &fr)) {
            uint32_t st = pkt >> 8 & 0xF0u, ch = pkt >> 8 & 15u, n = pkt >> 16 & 0x7Fu, v = pkt >> 24;
            if (st == 0xC0u) got |= (ch == 1u && n == 9u) << 0;
            else if (st == 0xB0u) got |= (ch == 1u && n == 20u && !v && !(got & 0x3Cu)) << 1;   /* (before the notes) */
            else if (st == 0x90u && v) {
                got |= (n == 60u && ch == 1u) << 2 | (n == 62u && ch == 2u) << 3 | (n == 74u && ch == 4u) << 4 |
                       (n == 64u && ch == 6u) << 5;
                bad += n != 60u && n != 62u && n != 74u && n != 64u;
            } else if (st == 0x80u || st == 0x90u) offs++;
        }
        if (got != 63u || offs != 4u || bad) printf("  route %02X offs %u bad %u\n", (unsigned)got, (unsigned)offs, (unsigned)bad);
        check(got == 63u && offs == 4u && !bad, "EXT ROUTE: PROGRAM, ACC CC first, ROUND, SPLIT, VEL LAYER; TRIG's offs");
    }
#endif
    na = tess_core_save(tsp_a, sizeof tsp_a);
    tess_core_boot();
    nb = !tess_core_load(tsp_a, na) ? tess_core_save(tsp_b, sizeof tsp_b) : 0;
    check(tessera_param_get(1, TX_RT_SPHI) == 127 && tessera_param_get(1, TX_RT_SPCH) == 5 &&
          tessera_param_get(1, TX_CH_RRN) == 3 && tessera_param_get(1, TX_MD_GATE) == 1 &&
          tessera_param_get(1, TX_RT_PROG) == 10 && na && nb == na && !memcmp(tsp_a, tsp_b, na),
          "EXT ROUTE: saved and loaded as it was");
}

/* SCENES (Cosmati, the Daisy): every track's LEVEL, PAN, sends and the four MACROs; an end follows what is set there,
 * XFADE between; XFADE a mod source; saved */
static void scenes(void)
{
    double pk = 0, ms = 0;
    uint32_t rate = tess_core_rate(), na, nb, lv, mc;
    tess_core_boot();
    tess_core_transport(0);
    trk[0].p[P_LEVEL] = 100; trk[0].p[P_FXSEND2] = 40; tessera_param_set(0, TX_MACRO1, 10);
    play(rate / 50u, &pk, &ms);                   /* (the first look, then A takes them) */
    play(rate / 50u, &pk, &ms);
    tessera_param_set(0, TX_SC_X, 127);
    play(rate / 50u, &pk, &ms);
    trk[0].p[P_LEVEL] = 20; trk[0].p[P_FXSEND2] = 0; tessera_param_set(0, TX_MACRO1, 90);
    play(rate / 50u, &pk, &ms);                   /* (B follows) */
    tessera_param_set(0, TX_SC_X, 0);
    play(rate / 50u, &pk, &ms);
    check(trk[0].p[P_LEVEL] == 100 && trk[0].p[P_FXSEND2] == 40 && tessera.macro[0] == 10, "SCENES: XFADE 0 plays A");
    tessera_param_set(0, TX_SC_X, 64);
    play(rate / 50u, &pk, &ms);
    lv = (uint32_t)trk[0].p[P_LEVEL]; mc = tessera.macro[0];
    if (lv < 55u || lv > 65u || mc < 45u || mc > 55u) printf("  xfade %u %u\n", (unsigned)lv, (unsigned)mc);
    check(lv >= 55u && lv <= 65u && mc >= 45u && mc <= 55u, "SCENES: XFADE 64 halfway (LEVEL, MACRO 1)");
    check(cord_src_name(CS_XFADE) && str_eq(cord_src_name(CS_XFADE), "XFADE") && cord_src(CS_XFADE, 0) > 16000,
          "SCENES: XFADE a mod source");
#if TESS_CORE_UI
    {
        uint32_t i, n = 0;
        song.sel = 0;
        for (i = 0; i < NPAGES; i++) n += page_visible(i) && PAGES[i].scope == SC_TMTX && PAGES[i].id[0] == TXID_SC_A;
        check(n == 1u && trk[0].eng_req != ENGI_EXT, "SCENES: its page on a synth track");
    }
#endif
    na = tess_core_save(tsp_a, sizeof tsp_a);
    tess_core_boot();
    nb = !tess_core_load(tsp_a, na) ? tess_core_save(tsp_b, sizeof tsp_b) : 0;
    check(tessera.sc_x == 64u && tessera.sc_ex[1][0][0] == 20u && tessera.sc_mc[1][0] == 90u && tessera.sc_mc[0][0] == 10u &&
          na && nb == na && !memcmp(tsp_a, tsp_b, na), "SCENES: saved and loaded as they were");
}

#if TESS_ARP_X
/* the arp's extras (Tessera MIDI's, arp_tm.c): ARP SEQ's steps (an offset, a REST), FAST (a rate in Hz, whatever the
 * tempo), the new MODEs and OCT past 4 offered, all saved */
static void arp_x(void)
{
    double pk = 0, ms = 0;
    uint32_t i, rate = tess_core_rate(), bad = 0, n = 0, ch = 0, prev = 0;
    uint8_t seen[128] = {0};
    track_t *t = &trk[0];
    tess_core_boot();
    tess_core_transport(0);
    for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = i != 0u;
    engine_load_of(t, ENGI_FM6, 0);
    check(TP[P_AMODE].max == 13 && TP[P_AOCT].max == 8, "ARP: MODE to PINKY, OCT to 8");
    t->p[P_AMODE] = 1; t->p[P_ARATE] = 2; t->p[P_AOCT] = 1;   /* (UP, 1/16) */
    tessera_param_set(0, TX_AR_LEN, 2);
    tessera_param_set(0, TX_AR_STEP, 1); tessera_param_set(0, TX_AR_NOTE, 12);
    tessera_param_set(0, TX_AR_STEP, 2); tessera_param_set(0, TX_AR_NOTE, TESS_AS_REST);
    play(4096u, &pk, &ms);                        /* (the engine loaded: its switch done) */
    tess_core_transport(1);                       /* (the plugin's clock is the DAW's: playing) */
    arp_add(t, 60); arp_add(t, 64); arp_add(t, 67);
    for (i = 0; i < 2u * rate / 512u; i++) {      /* (two seconds: 16 steps at 120) */
        play(512u, &pk, &ms);
        if (t->arp_note) seen[t->arp_note & 127u] = 1;
    }
    for (i = 0; i < 128u; i++) bad += seen[i] && i != 72u && i != 76u && i != 79u, n += seen[i];
    if (bad || n != 3u) for (i = 0; i < 128u; i++) if (seen[i]) printf("  arp played %u\n", (unsigned)i);
    check(!bad && n == 3u, "ARP SEQ: +12 then REST, UP over C E G: C5 E5 G5 only");
    check(fabs(pk) <= 1.0, "  sounding within full scale");
    tessera_param_set(0, TX_AR_LEN, 0);
    tessera_param_set(0, TX_AR_FAST, 1);          /* (FAST: 10 Hz) */
    for (i = 0; i < rate / 512u; i++) {
        play(512u, &pk, &ms);
        if (t->arp_note && t->arp_note != prev) ch++;
        prev = t->arp_note;
    }
    if (ch < 8u || ch > 12u) printf("  FAST: %u notes\n", (unsigned)ch);
    check(ch >= 8u && ch <= 12u, "FAST 10 Hz: about 10 notes in a second");
    {
        uint32_t len = tess_core_save(tsp_a, sizeof tsp_a);
        tessera.ar[0].fast = 0, tessera.ar[0].len = 0, tessera.ar[0].note[0] = 0, tessera.ar[0].note[1] = 0;
        tess_core_load(tsp_a, len);
        check(tessera.ar[0].fast == 1u && tessera.ar[0].len == 0u && tessera.ar[0].note[0] == 12 &&
              tessera.ar[0].note[1] == TESS_AS_REST, "the arp's settings and steps saved (TSP_ARP)");
    }
    arp_remove(t, 60); arp_remove(t, 64); arp_remove(t, 67);
    tess_core_transport(0);
}
#endif

#if TESS_DLANES
/* the drum lanes (Tessera MIDI's, drum_lanes.c): a DRUM track's lane with its own LEN (polymeter), EUCL over it, DIV;
 * all 0 the grid as ever; saved (TSP_DLANE, 8 tracks wide in every build). Each lane's hits counted as they start
 * (drum_lanes.c dl_on: on for half a hit) */
static uint32_t dl_count(uint32_t tr, uint32_t lane, uint32_t steps)
{
    double pk = 0, ms = 0;
    uint32_t rate = tess_core_rate(), step = rate * 15u / 120u, n = 0, f, was = 0;
    tess_core_transport(1);
    for (f = 0; f + 512u <= steps * step - step / 8u; f += 512u) {
        uint32_t on;
        play(512u, &pk, &ms);
        on = dl_on[tr] >> lane & 1u;
        n += on && !was;
        was = on;
    }
    tess_core_transport(0);
    play(8192u, &pk, &ms);
    return n;
}
static void dlanes(void)
{
    double pk = 0, ms = 0;
    uint32_t i, a, b, c, d, len;
    track_t *t = &trk[3];
    tess_core_boot();
    tess_core_transport(0);
    for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = i != 3u;
    engine_load_of(t, ENGI_DRUM, 0);
    play(4096u, &pk, &ms);
    tessera.mode[3] = TESS_ENG_OFF;
    song.g[G_BPM] = 120; song.g[G_SWING] = 0;
    t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_SSWING] = 0;
    memset(seq_steps(t), 0, sizeof(step_t) * NSTEP);
    for (i = 0; i < 16u; i++) {
        step_t *s = &seq_steps(t)[i];
        s->time = ST_NOTE;
        s->hit = (uint8_t)((i == 0u) | 1u << 3);    /* (the kick on the first step, the hat on every one) */
    }
    a = dl_count(3, 0, 16);
    tessera_param_set(3, TX_DL_LEN, 3);           /* (on lane 0, the kick: tessera.dl_sel 0) */
    b = dl_count(3, 0, 16);
    tessera.dl_sel[3] = 1;
    tessera_param_set(3, TX_DL_LEN, 8);
    tessera_param_set(3, TX_DL_EUCL, 3);          /* (the snare: no hits on the grid, EUCL plays) */
    c = dl_count(3, 1, 16);
    tessera.dl_sel[3] = 3;
    tessera_param_set(3, TX_DL_DIV, 1 + 3);       /* (the hat in 1/32: core.h N_DIV 3) */
    d = dl_count(3, 3, 16);
    if (a || b != 6u || c != 6u || d != 32u) printf("  lanes: %u %u %u %u\n", (unsigned)a, (unsigned)b, (unsigned)c, (unsigned)d);
    check(!a && b == 6u, "LANE: all 0 the grid's (none here); LEN 3 against 16, 6 kicks");
    check(c == 6u, "LANE+: EUCL 3 over LEN 8, 6 snares in 16 steps");
    check(d == 32u, "LANE: DIV 1/32 on a 1/16 track, 32 hats");
    check(tessera_param_get(3, TX_DL_DIV) == 4 && tessera_param_get(3, TX_DL_CHANCE) == 100, "  the knobs read the lane picked");
    len = tess_core_save(tsp_a, sizeof tsp_a);
    memset(tessera.dl, 0, sizeof tessera.dl);
    tess_core_load(tsp_a, len);
    check(tessera.dl[3][0].len == 3u && tessera.dl[3][1].len == 8u && tessera.dl[3][1].eucl == 3u &&
          tessera.dl[3][3].div == 4u && tessera.dl[0][0].len == 0u, "the lanes saved (TSP_DLANE)");
    memset(tessera.dl, 0, sizeof tessera.dl);
}
#endif

int main(void)
{
    printf("engines_extra: rate %u\n", (unsigned)tess_core_rate());
    tess_core_boot();                             /* (a first boot's project saves a few bytes apart from what it loads as:
                                                   * a project round trip first, so the checks compare like with like) */
    tess_core_load(tsp_a, tess_core_save(tsp_a, sizeof tsp_a));
    one("FM6 (the reference)", 0, ENGI_FM6, 0, 60);
    one("SID (INIT)", 0, ENGI_SID, 0, 60);
    one("SID (preset 26)", 0, ENGI_SID, 26, 48);
    one("MACRO (INIT VA)", 0, ENGI_MACRO, 0, 57);
    one("PHASE (BRASS)", 0, ENGI_PHASE, 0, 60);
    one("PHASE (RESO)", 0, ENGI_PHASE, 3, 48);
    one("PHASE (WIRE: two lines)", 0, ENGI_PHASE, 5, 57);
    split_env();
    phase_bank();
    one("DRUM SID KIT", 3, ENGI_DRUM, 2, 36);
    one("DRUM SID DIGI", 3, ENGI_DRUM, 3, 38);
    ext();
    ext_fx();
    ext_route();
    scenes();
#if TESS_ARP_X
    arp_x();
#endif
#if TESS_DLANES
    dlanes();
#endif
    printf(fails ? "engines_extra: %d FAILED\n" : "engines_extra: all passed\n", fails);
    return fails != 0;
}
