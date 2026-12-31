/* SPDX-License-Identifier: GPL-3.0-only */
/* Cosmati's SPRING FX (fx.c FX_SPRING, type 13, TESS_SPRING: the plugin's and the Daisy's builds) and the dub sirens
 * (eng_sid.c DUB SIREN, PULL UP; eng_phase.c WAIL SIREN; ui.c SIREN_X): the type's name and knobs, REVERB's memory,
 * a bounded, repeatable tail unlike REVERB's that dies away; a siren's load sets its LFO on pitch and ECHO + SPRING
 * in empty FX slots only. Built as the plugin by tests/run_tests.sh. An argument: SPRING.wav there, to listen to */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

static int sfails;
static void scheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); sfails += !ok; }

static void reset_fx(void)
{
    fx_clear_all();
    memset(fx_state, 0, sizeof fx_state);
    for (uint32_t k = 0; k < FX_STATE_COUNT; k++) resource_release(RES_FX0 + k);
    memset(trk, 0, sizeof trk);
    spread_on = 0;
}

/* a short pluck then silence through one FX type: the hash, the energy in 0.4-0.9 s, in 1.5-2 s and in the last 0.5 s */
static uint64_t late2s;
static uint64_t render(uint32_t type, int size, int decay, uint64_t *mid, uint64_t *late, uint32_t *bytes, FILE *w)
{
    track_t *t = &trk[0];
    uint64_t h = 1469598103934665603ull;
    uint32_t phase = 0, frames = 4u * FS / CTL;
    int32_t b[CTL];
    reset_fx();
    t->p[P_FXTYPE] = (int16_t)type, t->p[P_FXMIX] = 100, t->p[P_FXRATE] = (int16_t)size, t->p[P_FXCHAR] = (int16_t)decay;
    *mid = *late = late2s = 0;
    *bytes = 0;
    for (uint32_t frame = 0; frame < frames; frame++) {
        for (uint32_t i = 0; i < CTL; i++) {
            uint32_t s = frame * CTL + i;
            phase += 0x02347120u;
            b[i] = s < FS / 20u ? (sine_i(phase) / 2) * (int32_t)(FS / 20u - s) / (int32_t)(FS / 20u) : 0;
        }
        int on = fx_process(t, b, CTL);
        if (resource[RES_FX0].size) *bytes = resource[RES_FX0].size;
        for (uint32_t i = 0; i < CTL; i++) {
            int32_t l = on ? fx_left[i] : b[i], r = on ? fx_right[i] : b[i];
            uint32_t s = frame * CTL + i;
            if (l < -1000000 || l > 1000000 || r < -1000000 || r > 1000000) return 0;
            h = (h ^ (uint32_t)l) * 1099511628211ull, h = (h ^ (uint32_t)r) * 1099511628211ull;
            uint64_t e = (uint64_t)(l < 0 ? -l : l) + (uint64_t)(r < 0 ? -r : r);
            if (s > FS * 2u / 5u && s < FS * 9u / 10u) *mid += e;
            if (s > FS * 3u / 2u && s < FS * 2u) late2s += e;
            if (s >= frames * CTL - FS / 2u) *late += e;
            if (w) wav_put(w, clamp(l, -32767, 32767), clamp(r, -32767, 32767));
        }
    }
    return h;
}

int main(int argc, char **argv)
{
    uint64_t mid, late, mid2, late2, rmid, rlate;
    uint32_t bytes, bytes2;
    ui_power_on();
    scheck("SPRING built: type 13 after SYNC ECHO, its name", TESS_SPRING && FX_SPRING == 13 && FX_COUNT == 14 + 2 * TESS_PECHO + 2 * TESS_RCRUSH + TESS_SPLASH &&
                                                              NELEM(N_FX) == FX_COUNT && !strcmp(N_FX[13], "SPRING"));
    trk[0].p[P_FXTYPE] = 13;
    scheck("SPRING's knobs: SIZE and DECAY", !strcmp(track_desc(&trk[0], P_FXRATE)->label, "SIZE") &&
                                               !strcmp(track_desc(&trk[0], P_FXCHAR)->label, "DECAY"));
    FILE *w = 0;
    if (argc > 1) {
        char path[512];
        snprintf(path, sizeof path, "%s/SPRING.wav", argv[1]);
        w = fopen(path, "wb");
        if (w) wav_hdr(w, 4u * FS / CTL * CTL);
    }
    uint64_t a = render(FX_SPRING, 80, 64, &mid, &late, &bytes, w);
    if (w) fclose(w);
    uint64_t b = render(FX_SPRING, 80, 64, &mid2, &late2, &bytes2, 0);
    uint64_t r = render(FX_REVERB, 80, 64, &rmid, &rlate, &bytes2, 0);
    printf("SPRING: tail %llu at 0.4-0.9 s, %llu in the last 0.5 s; REVERB %llu, %llu\n", (unsigned long long)mid,
           (unsigned long long)late, (unsigned long long)rmid, (unsigned long long)rlate);
    scheck("SPRING bounded and repeatable", a && a == b && mid == mid2);
    scheck("SPRING in REVERB's 4 KiB", bytes == FX_REVERB_BYTES);
    scheck("SPRING rings on after the pluck", mid > 2000000u);
    scheck("..and dies away (DECAY 64)", late * 50u < mid);
    scheck("SPRING is not REVERB", a != r);
    uint64_t lmid, llate, at2 = (render(FX_SPRING, 80, 64, &lmid, &llate, &bytes, 0), late2s);
    render(FX_SPRING, 80, 127, &lmid, &llate, &bytes, 0);
    printf("SPRING at 1.5-2 s: DECAY 64 %llu, 127 %llu\n", (unsigned long long)at2, (unsigned long long)late2s);
    scheck("DECAY up: a longer tail", late2s > at2 * 2u);

    /* the sirens: their place in the engines' lists and what a load sets */
    const engine_t *sid = ENGINES[3], *pd = ENGINES[15];
    scheck("SID's DUB SIREN, PULL UP; PHASE's WAIL SIREN (appended)",
           sid->npresets == 34u && !strcmp(sid->presets[32].name, "DUB SIREN") && !strcmp(sid->presets[33].name, "PULL UP") &&
               pd->npresets == 34u && !strcmp(pd->presets[33].name, "WAIL SIREN"));
    track_t *t = &trk[1];
    t->eng_req = 3;
    t->p[P_FXTYPE] = 0, t->p[P_FX2TYPE] = 0;
    apply_preset_to(t, 32u);
    scheck("DUB SIREN: the LFO a triangle on pitch, ECHO on the beat, SPRING",
           t->p[P_LWAVE] == 1 && t->p[P_LD_PIT] == 40 && t->p[P_LRATE] == 70 && t->p[P_FXTYPE] == 12 &&
               t->p[P_FX2TYPE] == 13 && t->p[P_FXMIX] == 55 && t->p[P_FX2MIX] == 35);
    t->p[P_FXTYPE] = 9, t->p[P_FXMIX] = 20, t->p[P_FX2TYPE] = 0;
    apply_preset_to(t, 33u);
    scheck("PULL UP over a CHORUS in FX 1: that kept, SPRING in FX 2, a rising saw",
           t->p[P_FXTYPE] == 9 && t->p[P_FXMIX] == 20 && t->p[P_FX2TYPE] == 13 && t->p[P_LWAVE] == 2 && t->p[P_LD_PIT] == 56);
    t->p[P_FXTYPE] = 0, t->p[P_FX2TYPE] = 0, t->p[P_LD_PIT] = 0;
    apply_preset_to(t, 2u);
    scheck("another SID sound: no siren extras", t->p[P_LD_PIT] == 0 && t->p[P_FXTYPE] == 0 && t->p[P_FX2TYPE] == 0);
    printf("cosmati spring test: %s\n", sfails ? "FAILED" : "ok");
    return sfails != 0;
}
