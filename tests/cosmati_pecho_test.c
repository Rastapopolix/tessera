/* SPDX-License-Identifier: GPL-3.0-only */
/* Cosmati's PITCH ECHO and REVERSE FX (fx.c fx_pecho, types 14 and 15, TESS_PECHO: the plugin's and the Daisy's builds):
 * their names and knobs (TIME, PITCH in semitones, REPEAT); PITCH ECHO's first repeat an octave up at +12, at pitch at
 * 0 and an octave down at -12; REVERSE a pluck's repeat backwards (rising, not falling), dying away at REPEAT 0;
 * bounded and repeatable; the memory each takes. Built as the plugin by tests/run_tests.sh. An argument: PITCH.wav and
 * REVERSE.wav there, to listen to */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <math.h>

static int pfails;
static void pcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); pfails += !ok; }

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

int main(int argc, char **argv)
{
    const double f0 = 0x02347120u * (double)FS / 4294967296.0;
    uint32_t bytes, bytes2, tone = FS * 3u / 20u, a = FS * 23u / 100u, z = FS * 33u / 100u;   /* (TIME 60: 179 ms) */
    char val[8];
    const char *unit = "";
    ui_power_on();
    pcheck("built: PITCH ECHO 14, REVERSE 15 after SPRING, named",
           TESS_PECHO && FX_PITCH == 14 && FX_REVERSE == 15 && FX_COUNT == 16 + 2 * TESS_RCRUSH + TESS_SPLASH && NELEM(N_FX) == FX_COUNT &&
               !strcmp(N_FX[14], "PITCH ECHO") && !strcmp(N_FX[15], "REVERSE"));
    trk[0].p[P_FXTYPE] = 14;
    pcheck("PITCH ECHO's knobs: TIME (to 2.9 s as ECHO's), PITCH",
           !strcmp(track_desc(&trk[0], P_FXRATE)->label, "TIME") && track_desc(&trk[0], P_FXRATE)->max == ECHO_TIME_MAX &&
               !strcmp(track_desc(&trk[0], P_FXCHAR)->label, "PITCH"));
    param_format(track_desc(&trk[0], P_FXCHAR), 127, val, &unit);
    pcheck("PITCH 127: +12 st", !strcmp(val, "+12") && !strcmp(unit, "st"));
    param_format(track_desc(&trk[0], P_FXCHAR), 64, val, &unit);
    pcheck("PITCH 64: 0", !strcmp(val, "0"));
    param_format(track_desc(&trk[0], P_FXCHAR), 0, val, &unit);
    pcheck("PITCH 0: -12", !strcmp(val, "-12"));
    trk[0].p[P_FXTYPE] = 15;
    pcheck("REVERSE's knobs: TIME, REPEAT", !strcmp(track_desc(&trk[0], P_FXRATE)->label, "TIME") &&
                                            !strcmp(track_desc(&trk[0], P_FXCHAR)->label, "REPEAT"));

    FILE *w = wav(argc, argv, "PITCH.wav");
    uint64_t h = render(FX_PITCH, 60, 127, tone, 0, &bytes, w), h2;
    if (w) fclose(w);
    double up = power(a, z, 2.0 * f0), at = power(a, z, f0);
    printf("PITCH +12: the first repeat %.3g at 2f, %.3g at f\n", up, at);
    pcheck("PITCH +12: the first repeat an octave up", up > 8.0 * at);
    h2 = render(FX_PITCH, 60, 127, tone, 0, &bytes2, 0);
    pcheck("bounded and repeatable", h && h == h2);
    pcheck("its memory: the ring and the shifter's line", bytes == (fx_ring(&fx_state[0]) + PE_N) * 2u);
    render(FX_PITCH, 60, 64, tone, 0, &bytes, 0);
    pcheck("PITCH 0: at pitch", power(a, z, f0) > 8.0 * power(a, z, 2.0 * f0) && power(a, z, f0) > 8.0 * power(a, z, f0 / 2.0));
    render(FX_PITCH, 60, 0, tone, 0, &bytes, 0);
    pcheck("PITCH -12: an octave down", power(a, z, f0 / 2.0) > 8.0 * power(a, z, f0));
    pcheck("..and dies away (six repeats or so)", loud(FS * 3u / 2u, SECS * FS) * 20.0 < loud(a, z));

    w = wav(argc, argv, "REVERSE.wav");
    h = render(FX_REVERSE, 60, 0, FS / 10u, 1, &bytes, w);
    if (w) fclose(w);
    h2 = render(FX_REVERSE, 60, 0, FS / 10u, 1, &bytes2, 0);
    pcheck("REVERSE bounded and repeatable, ECHO's ring", h && h == h2 && bytes == fx_ring(&fx_state[0]) * 2u);
    {
        uint32_t peak = 0, s;
        int32_t big = 0;
        for (s = FS / 10u; s < FS; s++)
            if ((out[s] < 0 ? -out[s] : out[s]) > big) big = out[s] < 0 ? -out[s] : out[s], peak = s;
        printf("REVERSE: the pluck's loudest repeat at %u ms\n", peak * 1000u / FS);
        double before = loud(peak - FS / 25u, peak), after = loud(peak, peak + FS / 25u);
        pcheck("REVERSE: the pluck comes back backwards (rising into its loudest, not falling from it)",
               big > 2000 && before > 2.0 * after);
    }
    pcheck("REPEAT 0: one pass, then quiet", loud(FS, SECS * FS) < 1000.0);
    render(FX_ECHO, 60, 0, FS / 10u, 1, &bytes, 0);
    {
        uint32_t peak = 0, s;
        int32_t big = 0;
        for (s = FS / 10u; s < FS; s++)
            if ((out[s] < 0 ? -out[s] : out[s]) > big) big = out[s] < 0 ? -out[s] : out[s], peak = s;
        pcheck("(ECHO's repeat the other way: falling from its loudest)",
               loud(peak, peak + FS / 25u) > 2.0 * loud(peak - FS / 25u, peak));
    }
    printf("cosmati pecho test: %s\n", pfails ? "FAILED" : "ok");
    return pfails != 0;
}
