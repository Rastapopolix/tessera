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
 *
 * Contexts: main loop only (scene_tick, from ui_input) */
#if TESSERA_MIDI_ONLY
static uint8_t sc_was_a, sc_was_b, sc_was_x;           /* A, B, XFADE at the last look (tessera.sc_seen) */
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
static void sc_take_x(uint32_t s)                       /* the other values as they are into scene s */
{
    for (uint32_t tr = 0; tr < TESSERA_TRACKS; tr++)
        for (uint32_t j = 0; j < TESS_SCX_N; j++)
            tessera.sc_ex[s][tr][j] = (uint8_t)clamp(trk[tr].p[SC_X[j].p] + SC_X[j].off, 0, 127);
    tessera.sc_xset |= (uint8_t)(1u << s);
}
static void sc_take(uint32_t s)                         /* the knobs as they are into scene s */
{
    uint32_t tr, k, v;
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        for (k = 0; k < 4u; k++)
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
        for (k = 0; k < 4u; k++)
            sc_put(&trk[tr], k, sc_mix(tessera.sc[a][tr][k], tessera.sc[b][tr][k], x));
        for (k = 0; k < TESS_SCX_N; k++)
            trk[tr].p[SC_X[k].p] = (int16_t)((int32_t)sc_mix(tessera.sc_ex[a][tr][k], tessera.sc_ex[b][tr][k], x) - SC_X[k].off);
    }
}
/* each frame: a new A or B (first time: the knobs taken), a new XFADE played; resting at an end, that scene follows
 * the knobs */
static void scene_tick(void)
{
    uint32_t a = tessera.sc_a % TESS_SC_N, b = (tessera.sc_b ^ 1u) % TESS_SC_N, x = tessera.sc_x;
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
