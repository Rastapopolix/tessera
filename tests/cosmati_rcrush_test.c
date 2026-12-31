/* SPDX-License-Identifier: GPL-3.0-only */
/* Cosmati's RING and CRUSH FX (fx.c fx_rcrush, types 16 and 17, TESS_RCRUSH: the plugin's and the Daisy's builds):
 * their names and knobs (FREQ, SHAPE; HOLD, BITS); RING's sine carrier moves a tone to f +- the carrier, none left
 * at f; a square SHAPE adds odd sidebands; CRUSH at its least is the dry tone, BITS fewer leaves steps, HOLD holds
 * samples (an image of the tone past half the held rate); no memory; bounded and repeatable. Built as the plugin by
 * tests/run_tests.sh. An argument: RING.wav and CRUSH.wav there, to listen to */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <math.h>

static int rfails;
static void rcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); rfails += !ok; }

static void reset_fx(void)
{
    fx_clear_all();
    memset(fx_state, 0, sizeof fx_state);
    for (uint32_t k = 0; k < FX_STATE_COUNT; k++) resource_release(RES_FX0 + k);
    memset(trk, 0, sizeof trk);
    spread_on = 0;
}

#define SECS 2u
static int32_t out[SECS * FS];
/* a 380 Hz tone for `tone` samples (a pluck: falling; else steady with short fades), then silence, through one type
 * fully wet: the hash (0: out of bounds), out[] its left */
static uint64_t render(uint32_t type, int time, int chr, uint32_t tone, int pluck, uint32_t *bytes, FILE *w)
{
    track_t *t = &trk[0];
    uint64_t h = 1469598103934665603ull;
    uint32_t phase = 0, frames = SECS * FS / CTL;
    int32_t b[CTL];
    reset_fx();
    t->p[P_FXTYPE] = (int16_t)type, t->p[P_FXMIX] = 127, t->p[P_FXRATE] = (int16_t)time, t->p[P_FXCHAR] = (int16_t)chr;
    *bytes = 0;
    for (uint32_t frame = 0; frame < frames; frame++) {
        for (uint32_t i = 0; i < CTL; i++) {
            uint32_t s = frame * CTL + i;
            int32_t env = s >= tone ? 0 : pluck ? (int32_t)(tone - s) * 256 / (int32_t)tone
                                                : (int32_t)(s < 256u ? s : tone - s < 256u ? tone - s : 256u);
            phase += 0x02347120u;
            b[i] = (sine_i(phase) / 2) * env / 256;
        }
        int on = fx_process(t, b, CTL);
        if (resource[RES_FX0].size) *bytes = resource[RES_FX0].size;
        for (uint32_t i = 0; i < CTL; i++) {
            int32_t l = on ? fx_left[i] : b[i], r = on ? fx_right[i] : b[i];
            if (l < -1000000 || l > 1000000 || r < -1000000 || r > 1000000) return 0;
            h = (h ^ (uint32_t)l) * 1099511628211ull, h = (h ^ (uint32_t)r) * 1099511628211ull;
            out[frame * CTL + i] = l;
            if (w) wav_put(w, clamp(l, -32767, 32767), clamp(r, -32767, 32767));
        }
    }
    return h;
}
static double power(uint32_t a, uint32_t b, double hz)   /* Goertzel: out[a..b)'s power at hz */
{
    double k = 2.0 * cos(2.0 * M_PI * hz / FS), s1 = 0, s2 = 0;
    for (uint32_t i = a; i < b; i++) {
        double s = out[i] + k * s1 - s2;
        s2 = s1, s1 = s;
    }
    return s1 * s1 + s2 * s2 - k * s1 * s2;
}
static double loud(uint32_t a, uint32_t b)
{
    double e = 0;
    for (uint32_t i = a; i < b; i++) e += fabs((double)out[i]);
    return e;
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
static int steps(uint32_t a, uint32_t b)   /* how many different values out[a..b) holds */
{
    static int32_t seen[4096];
    int n = 0;
    for (uint32_t i = a; i < b && n < 4096; i++) {
        int k;
        for (k = 0; k < n && seen[k] != out[i]; k++) {}
        if (k == n) seen[n++] = out[i];
    }
    return n;
}

int main(int argc, char **argv)
{
    const double f0 = 0x02347120u * (double)FS / 4294967296.0;
    uint32_t bytes, a = FS / 4u, z = FS * 3u / 4u, tone = FS;
    double fc = 20.0 * pow(2.0, 64.0 / 16.0);           /* (FREQ 64: 320 Hz) */
    ui_power_on();
    rcheck("built: RING 16, CRUSH 17 after REVERSE, named",
           TESS_RCRUSH && FX_RING == 16 && FX_CRUSH == 17 && FX_COUNT == 18 + TESS_SPLASH && NELEM(N_FX) == FX_COUNT &&
               !strcmp(N_FX[16], "RING") && !strcmp(N_FX[17], "CRUSH"));
    trk[0].p[P_FXTYPE] = 16;
    rcheck("RING's knobs: FREQ (0..127), SHAPE", !strcmp(track_desc(&trk[0], P_FXRATE)->label, "FREQ") &&
                                               track_desc(&trk[0], P_FXRATE)->max == 127 &&
                                               !strcmp(track_desc(&trk[0], P_FXCHAR)->label, "SHAPE"));
    trk[0].p[P_FXTYPE] = 17;
    rcheck("CRUSH's knobs: HOLD, BITS", !strcmp(track_desc(&trk[0], P_FXRATE)->label, "HOLD") &&
                                        !strcmp(track_desc(&trk[0], P_FXCHAR)->label, "BITS"));

    FILE *w = wav(argc, argv, "RING.wav");
    uint64_t h = render(FX_RING, 64, 0, tone, 0, &bytes, w), h2;
    if (w) fclose(w);
    double sum = power(a, z, f0 + fc), diff = power(a, z, f0 - fc), at = power(a, z, f0);
    printf("RING sine at %.0f Hz on %.0f Hz: %.3g at f+c, %.3g at f-c, %.3g at f\n", fc, f0, sum, diff, at);
    rcheck("RING, a sine carrier: the tone at f + c and f - c, none at f", sum > 50.0 * at && diff > 50.0 * at);
    h2 = render(FX_RING, 64, 0, tone, 0, &bytes, 0);
    rcheck("bounded and repeatable, no memory", h && h == h2 && !bytes);
    render(FX_RING, 64, 127, tone, 0, &bytes, 0);
    double odd = power(a, z, f0 + 3.0 * fc) + power(a, z, fabs(f0 - 3.0 * fc));
    printf("RING square: %.3g at f +- 3c\n", odd);
    rcheck("RING, SHAPE a square: sidebands at f +- 3c too", odd > 0.05 * power(a, z, f0 + fc) && odd > 50.0 * at);

    w = wav(argc, argv, "CRUSH.wav");
    h = render(FX_CRUSH, 0, 0, tone, 0, &bytes, 0);
    {
        int same = 1;
        for (uint32_t i = a; i < z && same; i++) same = abs(out[i] - (int32_t)((sine_i(0x02347120u * (i + 1u)) / 2))) < 4;
        rcheck("CRUSH at its least (HOLD 0, BITS 0): the tone as it was", same);
    }
    h = render(FX_CRUSH, 0, 127, tone, 0, &bytes, 0);
    printf("CRUSH BITS 127: %d values\n", steps(a, z));
    rcheck("BITS 127: a handful of steps (2 bits: 4 or so)", steps(a, z) <= 6);
    h = render(FX_CRUSH, 100, 0, tone, 0, &bytes, w);
    if (w) fclose(w);
    h2 = render(FX_CRUSH, 100, 0, tone, 0, &bytes, 0);
    {
        uint32_t hold = 1u + 100u * 100u / 256u, runs = 0, i;
        for (i = a + 1u; i < z; i++) runs += out[i] != out[i - 1u];
        printf("CRUSH HOLD 100: %u changes in %u samples (a hold of %u)\n", runs, z - a, hold);
        rcheck("HOLD 100: each sample held some 40 samples", runs <= (z - a) / (hold - 1u) + 2u && runs >= (z - a) / hold / 2u);
        double img = power(a, z, (double)FS / hold - f0);
        rcheck("..its image below the held rate", img > 0.01 * power(a, z, f0));
    }
    rcheck("CRUSH bounded and repeatable, no memory", h && h == h2 && !bytes);
    printf("cosmati rcrush test: %s\n", rfails ? "FAILED" : "ok");
    return rfails != 0;
}
