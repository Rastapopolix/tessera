/* SPDX-License-Identifier: GPL-3.0-only */
/* Cosmati's SPLASH FX (fx.c fx_splash, type 18, TESS_SPLASH: the plugin's and the Daisy's builds), Soft Wax's spring:
 * its name and knobs (DRIVE, DECAY) and memory; a bounded, repeatable tail that dies away and then sleeps, exactly
 * silent; less of a twang than SPRING (its tail repeats itself less); DECAY longer, DRIVE denser but about as loud; no
 * hiss under a held chord; a knob or a fast mod makes no click. Built as the plugin by tests/run_tests.sh. An argument:
 * SPLASH.wav and SPRING.wav there (a snare, a stab, a held chord), to listen to */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <math.h>

static int sfails;
static void scheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); sfails += !ok; }

#define SECS 6u
static int32_t outl[SECS * FS], outr[SECS * FS];
enum { SNARE, HELD, DEMO };
static uint32_t nz;
static int32_t source(int kind, uint32_t s)
{
    double t = (double)s / FS, x = 0;
    nz = nz * 1664525u + 1013904223u;
    double w = (double)(int32_t)nz / 2147483648.0;
    if (kind == SNARE || (kind == DEMO && s < FS * 2u)) {
        double h = kind == DEMO ? fmod(t, 1.0) : t;
        x = 0.6 * w * exp(-h * 28.0) + 0.5 * sin(2 * M_PI * 190.0 * h) * exp(-h * 22.0);
    } else if (kind == HELD) {   /* a chord, all of it (and what the clip adds) at multiples of 55 Hz */
        for (int k = 4; k < 7; k++) for (int n = 1; n < 7; n++) x += 0.1 / n * sin(2 * M_PI * 55.0 * k * n * t);
        x *= t < 0.02 ? t * 50.0 : 1.0;
    }
    else {
        double h = t - 2.0, e = h < 1.0 ? exp(-h * 14.0) : h < 2.5 ? (h < 1.1 ? (h - 1.0) * 10.0 : 1.0) * 0.5 : 0.0;
        static const double F[3] = {220.0, 261.63, 329.63};
        for (int k = 0; k < 3; k++) for (int n = 1; n < 7; n++) x += 0.16 * e / n * sin(2 * M_PI * F[k] * n * h);
    }
    return (int32_t)(x * 24000.0);
}
static uint32_t bytes;
static int asleep;
/* a source through one FX type: its hash (0: out of bounds), outl / outr. sweep: RATE jumps end to end */
static uint64_t render(uint32_t type, int rate, int chr, int mix, int kind, int sweep, FILE *w)
{
    track_t *t = &trk[0];
    uint64_t h = 1469598103934665603ull;
    int32_t b[CTL];
    fx_clear_all();
    memset(fx_state, 0, sizeof fx_state);
    for (uint32_t k = 0; k < FX_STATE_COUNT; k++) resource_release(RES_FX0 + k);
    memset(trk, 0, sizeof trk);
    spread_on = 0, nz = 1u, bytes = 0;
    t->p[P_FXTYPE] = (int16_t)type, t->p[P_FXMIX] = (int16_t)mix, t->p[P_FXRATE] = (int16_t)rate, t->p[P_FXCHAR] = (int16_t)chr;
    for (uint32_t frame = 0; frame < SECS * FS / CTL; frame++) {
        if (sweep) t->p[P_FXRATE] = (int16_t)(frame / 200u % 2u ? 127 : 0);
        for (uint32_t i = 0; i < CTL; i++) b[i] = source(kind, frame * CTL + i);
        int on = fx_process(t, b, CTL);
        if (resource[RES_FX0].size) bytes = resource[RES_FX0].size;
        for (uint32_t i = 0; i < CTL; i++) {
            int32_t l = on ? fx_left[i] : b[i], r = on ? fx_right[i] : b[i];
            if (l < -100000 || l > 100000 || r < -100000 || r > 100000) return 0;
            h = (h ^ (uint32_t)l) * 1099511628211ull, h = (h ^ (uint32_t)r) * 1099511628211ull;
            outl[frame * CTL + i] = l, outr[frame * CTL + i] = r;
            if (w) wav_put(w, clamp(l, -32767, 32767), clamp(r, -32767, 32767));
        }
    }
    asleep = type == FX_SPLASH && ((fx_splash_t *)resource[RES_FX0].ptr)->quiet >= SPL_QUIET;
    return h;
}
static double rms(double a, double b)
{
    double e = 0;
    uint32_t i, n = 0;
    for (i = (uint32_t)(a * FS); i < (uint32_t)(b * FS); i++, n++) e += (double)outl[i] * outl[i];
    return sqrt(e / n);
}
static double power(double a, double b, double hz)   /* Goertzel, a Hann window: the amplitude at hz */
{
    double k = 2.0 * cos(2.0 * M_PI * hz / FS), s1 = 0, s2 = 0;
    uint32_t lo = (uint32_t)(a * FS), n = (uint32_t)((b - a) * FS);
    for (uint32_t i = 0; i < n; i++) {
        double s = outl[lo + i] * (0.5 - 0.5 * cos(2 * M_PI * i / n)) + k * s1 - s2;
        s2 = s1, s1 = s;
    }
    return 4.0 * sqrt(fabs(s1 * s1 + s2 * s2 - k * s1 * s2)) / n;
}
static double twang(void)   /* how much the tail repeats itself: its autocorrelation's peak at 15 to 80 ms */
{
    double best = 0;
    uint32_t a = FS / 5u, n = FS / 3u;
    for (uint32_t lag = FS * 15u / 1000u; lag < FS * 80u / 1000u; lag++) {
        double c = 0, p = 0, q = 0;
        for (uint32_t i = a; i < a + n; i += 3u) {
            double x = outl[i], y = outl[i + lag];
            c += x * y, p += x * x, q += y * y;
        }
        c /= sqrt(p * q + 1.0);
        if (c > best) best = c;
    }
    return best;
}
static FILE *wav(int argc, char **argv, const char *name)
{
    char path[512];
    FILE *w;
    if (argc < 2) return 0;
    snprintf(path, sizeof path, "%s/%s", argv[1], name);
    w = fopen(path, "wb");
    if (w) wav_hdr(w, SECS * FS / CTL * CTL);
    return w;
}

int main(int argc, char **argv)
{
    ui_power_on();
    scheck("built: SPLASH 18 after CRUSH, named", TESS_SPLASH && FX_SPLASH == 18 && FX_COUNT == 19 && NELEM(N_FX) == FX_COUNT &&
                                                   !strcmp(N_FX[18], "SPLASH"));
    trk[0].p[P_FXTYPE] = 18, song.g[G_MFXTYPE] = 18;
    scheck("its knobs: DRIVE, DECAY, on a track and on the send FX",
           !strcmp(track_desc(&trk[0], P_FXRATE)->label, "DRIVE") && !strcmp(track_desc(&trk[0], P_FXCHAR)->label, "DECAY") &&
               !strcmp(global_desc(G_MFXTYPE + 2)->label, "DRIVE") && !strcmp(global_desc(G_MFXTYPE + 3)->label, "DECAY"));
    song.g[G_MFXTYPE] = 0;

    uint64_t a = render(FX_SPLASH, 80, 64, 127, SNARE, 0, 0);
    double mid = rms(0.3, 0.8), late = rms(4.0, 4.5), tw = twang(), early = rms(0.05, 0.3);
    uint32_t mem = bytes;
    int slept = asleep, silent = 1, wide = 0;
    for (uint32_t i = 5u * FS; i < SECS * FS / CTL * CTL; i++) silent &= !outl[i] && !outr[i];
    for (uint32_t i = FS / 5u; i < FS / 2u; i++) wide |= outl[i] != outr[i];
    printf("SPLASH: %.0f at 0.05-0.3 s, %.0f at 0.3-0.8 s, %.1f at 4 s; repeats itself %.2f; %u B\n", early, mid, late, tw, mem);
    scheck("bounded and repeatable", a && a == render(FX_SPLASH, 80, 64, 127, SNARE, 0, 0));
    scheck("in its own memory, under REVERB's", mem == ((sizeof(fx_splash_t) + 3u) & ~3u) && mem < FX_REVERB_BYTES);
    scheck("rings on after the hit, and wide", mid > 100.0 && wide);
    scheck("..dies away, then sleeps, exactly silent", late * 50.0 < mid && slept && silent);
    render(FX_SPRING, 80, 64, 127, SNARE, 0, 0);
    double stw = twang(), sear = rms(0.05, 0.3);
    int32_t top = 0;
    render(FX_SPLASH, 127, 64, 127, SNARE, 0, 0);
    for (uint32_t i = 0; i < FS; i++) if (abs(outl[i]) > top) top = abs(outl[i]);
    printf("the hit's wet peak at DRIVE 127: %d\n", top);
    printf("SPRING: %.0f at 0.05-0.3 s; repeats itself %.2f\n", sear, stw);
    scheck("less of a twang than SPRING", tw < stw);
    scheck("about as loud as SPRING (within 6 dB)", early > sear * 0.5 && early < sear * 2.0);

    render(FX_SPLASH, 80, 127, 127, SNARE, 0, 0);
    double lon = rms(1.5, 2.0);
    render(FX_SPLASH, 80, 0, 127, SNARE, 0, 0);
    printf("at 1.5-2 s: DECAY 127 %.1f, 0 %.1f\n", lon, rms(1.5, 2.0));
    scheck("DECAY up: a longer tail", lon > 10.0 * (rms(1.5, 2.0) + 0.1));
    render(FX_SPLASH, 0, 64, 127, SNARE, 0, 0);
    double q = rms(0.05, 0.3), qr = q / (rms(0.0, 0.05) + 1.0);
    render(FX_SPLASH, 127, 64, 127, SNARE, 0, 0);
    double l = rms(0.05, 0.3), lr = l / (rms(0.0, 0.05) + 1.0);
    printf("DRIVE 0: %.0f (%.2f of the hit), 127: %.0f (%.2f)\n", q, qr, l, lr);
    scheck("DRIVE up: more splash for the hit, no more than 9 dB louder", lr > qr && l < q * 2.8 && l > q * 0.7);

    render(FX_SPLASH, 90, 90, 127, HELD, 0, 0);
    double note = power(4.0, 5.5, 220.0), hiss = 0;
    for (int k = 0; k < 40; k++) hiss += power(4.0, 5.5, 1787.5 + 55.0 * k) / 40.0;
    printf("a held chord: %.0f at 220 Hz, between its harmonics %.2f\n", note, hiss);
    scheck("a held chord: no hiss (60 dB under)", hiss < note * 0.001);
    render(FX_SPLASH, 127, 90, 127, HELD, 0, 0);
    int32_t still = 0, moved = 0;
    for (uint32_t i = FS * 2u; i < FS * 5u; i++) if (abs(outl[i] - outl[i - 1u]) > still) still = abs(outl[i] - outl[i - 1u]);
    uint64_t sw = render(FX_SPLASH, 90, 90, 127, HELD, 1, 0);
    for (uint32_t i = FS * 2u; i < FS * 5u; i++) if (abs(outl[i] - outl[i - 1u]) > moved) moved = abs(outl[i] - outl[i - 1u]);
    printf("the largest step: %d held still, %d with DRIVE jumping\n", still, moved);
    scheck("DRIVE jumping end to end: no click", sw && moved < still * 3);
    int ok = 1;
    for (int r = 0; r < 128; r += 127) for (int c = 0; c < 128; c += 127) ok &= render(FX_SPLASH, r, c, 127, HELD, 0, 0) != 0;
    scheck("bounded at both ends of both knobs", ok);
    if (argc > 1) {
        FILE *w = wav(argc, argv, "SPLASH.wav");
        render(FX_SPLASH, 80, 64, 60, DEMO, 0, w);
        if (w) fclose(w);
        w = wav(argc, argv, "SPRING.wav");
        render(FX_SPRING, 80, 64, 60, DEMO, 0, w);
        if (w) fclose(w);
    }
    printf("cosmati splash test: %s\n", sfails ? "FAILED" : "ok");
    return sfails != 0;
}
