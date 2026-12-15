/* SPDX-License-Identifier: GPL-3.0-only */
/* The Tessera MIDI video's sounds: Tessera MIDI makes none, so Tessera Synth's engines play the MIDI it sent
 * (tests/tm_film.c's log.csv, one channel), dry, a stereo WAV a channel:
 *   build/host/tm_voices LOG.csv CHANNEL SECS ENGINE PRESET TRANSPOSE OUT.wav [P=V ..]   (P: a parameter's number, p[])
 *   build/host/tm_voices presets                                                        the sounds, a line each
 * A drum channel (ENGINE 10): the General MIDI notes to the kit's keys. Built by tools/tm_film.py with Cosmati's engines. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <stdlib.h>

static const char *pname(uint32_t e, uint32_t k);
typedef struct { uint32_t f; uint8_t on, n, v; } ev_t;
static ev_t ev[20000];
static void w32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void w16(FILE *f, uint32_t v) { uint16_t h = (uint16_t)v; fwrite(&h, 2, 1, f); }
static const char *pname(uint32_t e, uint32_t k) { const preset_t *p = eng_preset(ENGINES[e], k); return p ? p->name : "-"; }
int main(int argc, char **argv)
{
    char l[400];
    uint32_t n = 0, i = 0, f, secs;
    static int32_t o[2u * CTL];
    if (argc == 2) {
        for (uint32_t e = 0; e < NENGINES; e++)
            if (eng_ok(e)) for (uint32_t k = 0; k < ENGINES[e]->npresets; k++) printf("%u %u %s %s\n", e, k, ENGINES[e]->name, pname(e, k));
        return 0;
    }
    if (argc < 8) return 2;
    FILE *in = fopen(argv[1], "r"), *w = fopen(argv[7], "wb");
    int ch = atoi(argv[2]), tr = atoi(argv[6]);
    if (!in || !w) return 1;
    secs = (uint32_t)atoi(argv[3]);
    while (fgets(l, sizeof l, in) && n < 20000u) {
        double t; char k[8]; int c, nt, v;
        if (sscanf(l, "%lf,%7[a-z],%d,%d,%d", &t, k, &c, &nt, &v) == 5 && c == ch && (!strcmp(k, "on") || !strcmp(k, "off")))
            ev[n++] = (ev_t){(uint32_t)(t * FS), (uint8_t)!strcmp(k, "on"), (uint8_t)nt, (uint8_t)v};
    }
    ui_power_on();
    usb.config = 0; song.master_q12 = 2048;
    engine_load_of(&trk[0], (uint32_t)atoi(argv[4]), (uint32_t)atoi(argv[5]));
    trk[0].engine = trk[0].eng_req;
    for (int a = 8; a < argc; a++) { int p, v; if (sscanf(argv[a], "%d=%d", &p, &v) == 2) trk[0].p[p] = (int16_t)v; }
    trk[0].p[P_FXSEND] = trk[0].p[P_FXSEND2] = 0; trk[0].p[P_FXTYPE] = 0; trk[0].p[P_QUANT] = 0; trk[0].p[P_CHRD] = 0;
    trk[0].p[P_LEVEL] = 90; trk[0].p[P_PAN] = 0;
    fwrite("RIFF", 1, 4, w); w32(w, 36u + secs * FS * 4u); fwrite("WAVEfmt ", 1, 8, w); w32(w, 16); w16(w, 1); w16(w, 2);
    w32(w, FS); w32(w, FS * 4u); w16(w, 4); w16(w, 16); fwrite("data", 1, 4, w); w32(w, secs * FS * 4u);
    for (f = 0; f < secs * FS; f += CTL) {
        for (; i < n && ev[i].f <= f; i++) {
            int nt = ev[i].n + tr;
            if (ev[i].on) trk_note_on(&trk[0], (uint32_t)nt, ev[i].v); else trk_note_off(&trk[0], (uint32_t)nt);
        }
        mix_block(o, CTL);
        for (uint32_t k = 0; k < 2u * CTL; k++) { int32_t s = o[k]; w16(w, (uint32_t)(uint16_t)(int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s)); }
    }
    fclose(w);
    return 0;
}
