/* SPDX-License-Identifier: GPL-3.0-only */
/* The Tessera MIDI video's modules, approximately: what crow was told (tests/tm_film.c's log.csv) played by small
 * stand-ins written for the video, none of the makers' code:
 *   build/host/tm_modules LOG.csv SECS jf|w|osc OUT.wav
 *   jf   Just Friends in its synth mode: six voices, a rise and a long fall, RUN (ii.jf.run) bending the wave
 *   w    W/ in its synth mode: four voices of two-operator FM through a low-pass gate, ii.wsyn.fm_index its index
 *   osc  an oscillator, a filter and an envelope on crow's outputs 1 (1 V an octave, 0 V C4) and 2 (the gate)
 * Dry, stereo, 44.1 kHz. Built by tools/tm_film.py. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FS 44100
typedef struct { uint32_t f; int k, v; float a, b; } ev_t;    /* k: 0 a voice (v 0 all), 1 the setting, 2 pitch, 3 gate */
static ev_t ev[60000];
static uint32_t nev;
static void put(uint32_t f, int k, int v, float a, float b) { if (nev < 60000u) ev[nev++] = (ev_t){f, k, v, a, b}; }
int main(int argc, char **argv)
{
    static char l[600];
    if (argc < 5) return 2;
    FILE *in = fopen(argv[1], "r"), *w = fopen(argv[4], "wb");
    uint32_t secs = (uint32_t)atoi(argv[2]), n = secs * FS, i = 0;
    int jf = !strcmp(argv[3], "jf"), ws = argv[3][0] == 'w', nv = jf ? 6 : ws ? 4 : 1;
    if (!in || !w) return 1;
    while (fgets(l, sizeof l, in)) {
        double t = atof(l);
        uint32_t f = (uint32_t)(t * FS);
        const char *p, *key = jf ? "ii.jf.play_voice(" : "ii.wsyn.play_voice(", *set = jf ? "ii.jf.run(" : "ii.wsyn.fm_index(";
        int v; float a, b;
        if (!strstr(l, ",crow,")) continue;
        if (!jf && !ws) {
            for (p = l; (p = strstr(p, "output[1].volts=")); p++) put(f, 2, 0, (float)atof(p + 16), 0);
            for (p = l; (p = strstr(p, "output[2].volts=")); p++) put(f, 3, 0, (float)atof(p + 16), 0);
            continue;
        }
        for (p = l; (p = strstr(p, key)); p++) if (sscanf(p + strlen(key), "%d,%f,%f", &v, &a, &b) == 3) put(f, 0, v, a, b);
        for (p = l; (p = strstr(p, set)); p++) put(f, 1, 0, (float)atof(p + strlen(set)), 0);
    }
    { uint32_t h[11]; memcpy(h, "RIFF", 4); h[1] = 36 + n * 4; memcpy(h + 2, "WAVEfmt ", 8); h[4] = 16; h[5] = 1 | 2 << 16; h[6] = FS;
      h[7] = FS * 4; h[8] = 4 | 16 << 16; memcpy(h + 9, "data", 4); h[10] = n * 4; fwrite(h, 4, 11, w); }
    struct { float hz, ph, mp, env, lvl, vel, lp, lp2, gl; int on; } vo[6];
    memset(vo, 0, sizeof vo);
    float set = 0, sets = 0, pit = 0, hz = 65;
    for (uint32_t f = 0; f < n; f++) {
        float L = 0, R = 0;
        for (; i < nev && ev[i].f <= f; i++) {
            ev_t *e = &ev[i];
            if (e->k == 1) set = e->a;
            else if (e->k == 2) pit = e->a;
            else if (e->k == 3) { vo[0].on = e->a > 1; if (vo[0].on) vo[0].vel = 1, vo[0].gl = 1; }
            else for (int v = 0; v < nv; v++) if (!e->v || e->v == v + 1) {
                if (e->b > 0) { vo[v].hz = 130.81f * powf(2, e->a); vo[v].vel = e->b / 5; vo[v].on = 1; if (ws) vo[v].gl = 1; }
                else vo[v].on = 0;
            }
        }
        sets += (set - sets) * 0.0006f;
        for (int v = 0; v < nv; v++) {
            float x, dt, cut;
            if (jf) {
                vo[v].env += vo[v].on ? (1 - vo[v].env) * 0.00028f : -vo[v].env * 0.000021f;     /* ~80 ms up, ~1 s down */
                vo[v].lvl += (vo[v].vel - vo[v].lvl) * 0.001f;
                for (int d = 0; d < 1; d++) {
                    dt = vo[v].hz / FS; vo[v].ph += dt; if (vo[v].ph >= 1) vo[v].ph -= 1;
                    vo[v].mp += dt * 1.0035f; if (vo[v].mp >= 1) vo[v].mp -= 1;
                }
                float tr = 4 * fabsf(vo[v].ph - 0.5f) - 1, t2 = 4 * fabsf(vo[v].mp - 0.5f) - 1;
                float fold = 1.1f + 0.45f * fmaxf(0, sets + 1.5f);          /* RUN: the triangle folded further */
                x = 0.6f * sinf(tr * fold * 1.5708f) + 0.4f * sinf(t2 * 1.5708f);
                cut = 0.05f + 0.10f * vo[v].env;
                vo[v].lp += (x - vo[v].lp) * cut; vo[v].lp2 += (vo[v].lp - vo[v].lp2) * cut;
                x = vo[v].lp2 * vo[v].env * vo[v].lvl * 0.34f;
            } else if (ws) {
                vo[v].gl *= vo[v].on ? 0.999945f : 0.99992f;                 /* the gate: a pluck's fall, ~0.4 s, faster let go */
                vo[v].env += (vo[v].gl - vo[v].env) * 0.012f;
                dt = vo[v].hz / FS; vo[v].ph += dt; if (vo[v].ph >= 1) vo[v].ph -= 1;
                vo[v].mp += dt * 2.0f; if (vo[v].mp >= 1) vo[v].mp -= (float)(int)vo[v].mp;
                float ix = (0.25f + 0.85f * fmaxf(0, sets + 1.0f)) * (0.35f + 0.65f * vo[v].env);
                x = sinf(6.28318f * vo[v].ph + ix * sinf(6.28318f * vo[v].mp));
                cut = 0.02f + 0.40f * vo[v].env * vo[v].env;
                vo[v].lp += (x - vo[v].lp) * cut;
                x = vo[v].lp * vo[v].env * vo[v].vel * 0.6f;
            } else {
                float tg = 261.63f * powf(2, pit);
                hz += (tg - hz) * 0.002f;
                vo[v].env += vo[v].on ? (1 - vo[v].env) * 0.01f : -vo[v].env * 0.00035f;
                vo[v].gl *= 0.99994f;
                dt = hz / FS; vo[v].ph += dt; if (vo[v].ph >= 1) vo[v].ph -= 1;
                x = 2 * vo[v].ph - 1;
                { float t = vo[v].ph; if (t < dt) t /= dt, x -= t + t - t * t - 1; else if (t > 1 - dt) t = (t - 1) / dt, x -= t * t + t + t + 1; }
                x = 0.5f * x + 0.7f * sinf(6.28318f * vo[v].ph);
                cut = 0.012f + 0.09f * vo[v].gl * vo[v].gl;
                vo[v].lp += (x - vo[v].lp) * cut; vo[v].lp2 += (vo[v].lp - vo[v].lp2) * cut;
                x = vo[v].lp2 * vo[v].env * 0.6f;
            }
            float pan = nv > 1 ? (v - (nv - 1) / 2.f) / nv * 0.9f : 0;
            L += x * (1 - pan) * 0.7f; R += x * (1 + pan) * 0.7f;
        }
        int16_t o[2] = {(int16_t)(32000 * tanhf(L)), (int16_t)(32000 * tanhf(R))};
        fwrite(o, 2, 2, w);
    }
    fclose(w);
    return 0;
}
