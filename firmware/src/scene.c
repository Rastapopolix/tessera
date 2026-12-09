/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Scenes (Tessera MIDI, GLO > SCENES): a crossfader between two mixes, as the Octatrack's, with a knob for its slider.
 * A scene holds every track's four HOME knob values (params.c tmk_what: a CC's value, or GATE; a GEN knob is not
 * held). XFADE moves each value from scene A's (0) to scene B's (127), in a straight line, and sends each CC as it
 * changes (ui_input.c tm_knob_send). Storing needs no key: with XFADE all the way left the knobs' values go into A as
 * they are turned, all the way right into B (the Octatrack locks a scene while its key is held; here the end the fader
 * rests at). A scene first picked takes the knobs as they are. Saved with the project (tessera.sc, TSP_SCENE).
 * A scene holds each track's MIXER LEVEL and PAN (CC 7, 10: cord.c cord_mix_tick sends them) and its ENV CC's and LFO
 * CC's BASE and DEPTH (midi_out.c tm_mod_tick) too, the same way (tessera.sc_ex, TSP_SCENEX; a scene from before them
 * takes them as they are when first played). The white keys on the page jump to a scene (ui_input.c sc_keys); XFADE
 * is a mod source (cord.c CS_XFADE) and a HOME knob can be it (params.c TMK_XFADE).
 * Cosmati and the Daisy (TESS_MIDI_FX): no HOME knobs; a scene holds every track's LEVEL, PAN and SEND 1..3 (sc_ex) and
 * the project's four MACROs (sc_mc) instead, each track's and the MACROs the same way (TSP_SCENEC).
 *
 * Contexts: main loop only (scene_tick, from ui_input); Cosmati, the Daisy: each block (midi_out.c mfx_tick) */
#if TESS_MIDI_FX
static uint8_t sc_was_a, sc_was_b, sc_was_x;           /* A, B, XFADE at the last look (tessera.sc_seen) */
#if TESSERA_MIDI_ONLY
static uint8_t *sc_xfade(void) { return &tessera.sc_x; }   /* (params.c: a HOME knob on XFADE) */

static uint32_t sc_get(const track_t *t, uint32_t k)    /* knob k's value now, 0..127; 0x80: none to hold */
{
    uint32_t w = tmk_what(t, k);
    if (w == TMK_GATE) return (uint32_t)clamp(t->p[P_SGATE], 1, 127);
    return w >= TMK_GENA ? 0x80u : tmk_value(t, k);
}
static void sc_put(track_t *t, uint32_t k, uint32_t v)  /* knob k to v, its CC sent when it changes */
{
    uint32_t w = tmk_what(t, k);
    if (w >= TMK_GENA && w != TMK_GATE) return;
    if (sc_get(t, k) == v) return;
    if (w == TMK_GATE) { t->p[P_SGATE] = (int16_t)clamp((int32_t)v, 1, 127); return; }
    t->p[TMK_VAL[k & 3u]] = (int16_t)(v ^ TMK_XOR);
    tm_knob_send(t, w, v);
}
static const struct { uint8_t p; int8_t off; } SC_X[TESS_SCX_N] = {   /* a scene's other values: the parameter, + this */
    {P_LEVEL, 0}, {P_PAN, 64}, {P_EBASE, 0}, {P_EDEPTH, 64}, {P_LBASE, 0}, {P_LDEPTH, 64}};
#define SC_XN TESS_SCX_N
#define SC_NK 4u                                        /* (the HOME knobs, each track's) */
#else
static const struct { uint8_t p; int8_t off; } SC_X[] = {   /* Cosmati, the Daisy: the parameter, + this */
    {P_LEVEL, 0}, {P_PAN, 64}, {P_FXSEND, 0}, {P_FXSEND2, 0}, {P_FXSEND3, 0}};
#define SC_XN (sizeof SC_X / sizeof SC_X[0])
_Static_assert(SC_XN <= TESS_SCX_N, "tessera.sc_ex: a track's values");
#define SC_NK 0u                                        /* (no HOME knobs: the MACROs, the project's) */
static uint32_t sc_get(const track_t *t, uint32_t k) { (void)t; (void)k; return 0x80u; }
static void sc_put(track_t *t, uint32_t k, uint32_t v) { (void)t; (void)k; (void)v; }
#endif
static void sc_take_x(uint32_t s)                       /* the other values as they are into scene s */
{
    for (uint32_t tr = 0; tr < TESSERA_TRACKS; tr++)
        for (uint32_t j = 0; j < SC_XN; j++)
            tessera.sc_ex[s][tr][j] = (uint8_t)clamp(trk[tr].p[SC_X[j].p] + SC_X[j].off, 0, 127);
#if !TESSERA_MIDI_ONLY
    for (uint32_t k = 0; k < 4u; k++) tessera.sc_mc[s][k] = tessera.macro[k];
#endif
    tessera.sc_xset |= (uint8_t)(1u << s);
}
static void sc_take(uint32_t s)                         /* the knobs as they are into scene s */
{
    uint32_t tr, k, v;
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        for (k = 0; k < SC_NK; k++)
            if ((v = sc_get(&trk[tr], k)) < 0x80u) tessera.sc[s][tr][k] = (uint8_t)v;
    tessera.sc_set |= (uint8_t)(1u << s);
    sc_take_x(s);
}
static uint32_t sc_mix(int32_t va, int32_t vb, uint32_t x) { return (uint32_t)(va + ((vb - va) * (int32_t)x + (vb > va ? 63 : -63)) / 127); }
static void sc_play(uint32_t a, uint32_t b, uint32_t x) /* the knobs at x between scenes a and b */
{
    uint32_t tr, k;
    if (!(tessera.sc_xset >> a & 1u)) sc_take_x(a);    /* (a scene from before the other values: as they are) */
    if (!(tessera.sc_xset >> b & 1u)) sc_take_x(b);
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        for (k = 0; k < SC_NK; k++)
            sc_put(&trk[tr], k, sc_mix(tessera.sc[a][tr][k], tessera.sc[b][tr][k], x));
        for (k = 0; k < SC_XN; k++)
            trk[tr].p[SC_X[k].p] = (int16_t)((int32_t)sc_mix(tessera.sc_ex[a][tr][k], tessera.sc_ex[b][tr][k], x) - SC_X[k].off);
    }
#if !TESSERA_MIDI_ONLY
    for (k = 0; k < 4u; k++)
        tessera_param_set(0, TX_MACRO1 + k, (int32_t)sc_mix(tessera.sc_mc[a][k], tessera.sc_mc[b][k], x));
#endif
}
#if TESS_LFORM
/* FOLLOW (tessera.lf[LF_SCF]; Cosmati's and the Daisy's too): XFADE moved by the piece while it plays, each frame before it is played. ARC: the ENERGY
 * tide (with a PIECE LENGTH, its shape; energy.c), sparse at A (0), full at B (127). FORM: the CHAIN's section (its FORM
 * on), A at 0, B at 127, C halfway, from the section's line; 1..8 BAR: the same, gliding there over that many bars
 * (counted in 16ths from PLAY) from where XFADE was. Stopped, OFF, or the CHAIN's FORM OFF: XFADE as set */
static uint8_t scf_from, scf_to = 0xFFu;               /* the glide: from, to (0xFF: none yet) */
static uint32_t scf_t0;                                /* .. its start, 16ths since PLAY */
static int32_t scf_target(void)                        /* FORM, n BAR: the section's XFADE; -1: none (also ui_mono.c) */
{
    uint32_t l, f = tessera.lf[LF_SCF];
    if (!f || f == SCF_ARC || !song.playing || !tessera.sc_set || !tessera.fc_form || !fchain.ok) return -1;
    l = fc_letter_at(fchain.now.pos);
    return l == 0u ? 0 : l == 1u ? 127 : 64;
}
static void scene_follow(void)
{
    uint32_t f = tessera.lf[LF_SCF], to, now, len, beat = seq_beat_samples();
    int32_t g;
    if (!f || !song.playing) { scf_to = 0xFFu; return; }
    if (f == SCF_ARC) { tessera.sc_x = (uint8_t)((uint32_t)(energy_now() + 32767) * 127u / 65534u); return; }
    if ((g = scf_target()) < 0) return;
    to = (uint32_t)g;
    now = (bar_n * 4u + beat_n) * 4u + (beat ? beat_pos % beat * 4u / beat : 0u);
    if (to != scf_to) scf_from = tessera.sc_x, scf_to = (uint8_t)to, scf_t0 = now;
    len = f >= SCF_G1 ? 16u << (f - SCF_G1) : 0u;
    if (len && now - scf_t0 < len)
        to = (uint32_t)((int32_t)scf_from + ((int32_t)to - (int32_t)scf_from) * (int32_t)(now - scf_t0) / (int32_t)len);
    tessera.sc_x = (uint8_t)to;
}
#endif
#if TESSERA_MIDI_ONLY
/* PIECE END NEXT (planner.c pl_next_req): stopped, the next saved project (after SLOT's, round A..D) loaded and
 * played; none but this one: this one again */
static void lf_next_tick(void)
{
    uint32_t k, s, cur = (uint32_t)song.g[G_SLOT] - 1u;  /* (SAVE > PROJECT's SLOT: the one loaded or saved) */
    if (!pl_next_req || song.playing || transport_req) return;
    pl_next_req = 0;
    for (k = 1; k <= 4u; k++)
        if (project_used(s = (cur + k) & 3u)) {
            project_load(s);
            song.g[G_SLOT] = (int16_t)(s + 1u);
            transport_req = 1;
            ui.force = 1;
            return;
        }
}
#endif
/* each frame: a new A or B (first time: the knobs taken), a new XFADE played; resting at an end, that scene follows
 * the knobs */
static void scene_tick(void)
{
    uint32_t a, b, x;
#if TESSERA_MIDI_ONLY
    lf_next_tick();
    reload_tick();                                      /* (PROJECT's Reload: project.c) */
#endif
#if TESS_LFORM
    if (tessera.sc_set) scene_follow();                 /* (FOLLOW: only with a scene stored) */
#endif
    a = tessera.sc_a % TESS_SC_N, b = (tessera.sc_b ^ 1u) % TESS_SC_N, x = tessera.sc_x;
    if (tessera.sc_seen && a == sc_was_a && b == sc_was_b && x == sc_was_x) {
        if (tessera.sc_set && (x == 0u || x == 127u)) sc_take(x ? b : a);   /* (no change: an end follows the knobs) */
        return;
    }
    if (!tessera.sc_seen) {                             /* (the first look, or a project loaded: nothing to play) */
        tessera.sc_seen = 1;
        sc_was_a = (uint8_t)a, sc_was_b = (uint8_t)b, sc_was_x = (uint8_t)x;
        return;
    }
    if (!(tessera.sc_set >> a & 1u)) sc_take(a);
    if (!(tessera.sc_set >> b & 1u)) sc_take(b);
    sc_play(a, b, x);
    sc_was_a = (uint8_t)a, sc_was_b = (uint8_t)b, sc_was_x = (uint8_t)x;
}
#endif
