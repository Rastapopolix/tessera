/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Engine table (order = PRESETS browsing order and the engine numbers of the editor protocol) and the parts'
 * sounds at power-on. */
#include "dsp.c"
#include "audio_batch.h"
#if MELODEE_SID || MELODEE_SID_KIT
#include "eng_sid.c"            /* SID: the chip (also DRUM's SID KIT); plugin and Daisy builds, not the FM-1 */
#endif
#if TESSERA_MIDI_ONLY
static void midi_only_note_on(struct track *t, voice_t *v) { (void)t; (void)v; }   /* (wip/midi-only-size) */
static void midi_only_render(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    (void)t; (void)v; (void)out; (void)n; (void)m;
}
#endif
#include "eng_formant.c"
#include "eng_trio.c"
#include "eng_wheel.c"
#include "eng_phys.c"           /* PHYS: DaisySP physical models (phys_dsp.c, MIT) */
#include "eng_drum.c"           /* DRUM: synthesized 808 circuits (drum_808.c), the 909, a C64's SID (drum_sid.c) */
#include "eng_noise.c"
#include "eng_fm6.c"            /* FM6: 6-operator FM rendered as Dexed renders it (fm6_core.c) */
#include "eng_oracle.c"         /* ORACLE: two oscillators, Poly-Mod, a 4-pole ladder (the Prophet engine, back) */
#if MELODEE_PHASE
#include "eng_phase.c"          /* PHASE: the CZ-1's phase distortion (CrispyZebra's waveforms); plugin and Daisy builds */
#endif
#if MELODEE_SLICE
#include "eng_slice.c"
#else
static void slice_gone_note_on(struct track *t, voice_t *v) { (void)t; (void)v; }
static void slice_gone_render(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    (void)t; (void)v; (void)out; (void)n; (void)m;
}
static const engine_t ENG_RETIRED = {         /* 13 without MELODEE_SLICE: reserved, never offered (eng_ok) */
    .name = "-",
    .page_title = {"-", "-"},
    .edit = {{"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0},
             {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0},
             {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}},
    .note_on = slice_gone_note_on,
    .render = slice_gone_render,
    .knob = {P_E4, P_E5, P_E6, P_REL},
};
#endif

#if MELODEE_EXT
/* EXT: no sound, the track's notes go out as ever (GLO > MIDI OUT, its channel): a DAW's instrument or a synth plays
 * them. Its voices run silent (the envelope still times them); no knobs of its own yet (CCs later, EXT_MIDI.md) */
static void ext_note_on(struct track *t, voice_t *v) { (void)t; (void)v; }
static void ext_render(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    (void)t; (void)v; (void)out; (void)n; (void)m;
}
static const preset_t EXT_PRESETS[] = {{.name = "EXT"}};
static const engine_t ENG_EXT = {
    .name = "EXT",
    .page_title = {"EXT", "-"},
    .edit = {{"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0},
             {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0},
             {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}},
    .presets = EXT_PRESETS,
    .npresets = 1,
    .note_on = ext_note_on,
    .render = ext_render,
    .knob = {P_E0, P_E1, P_E2, P_E3},
};
#endif

/* Each track owns only its selected engine's working state. Simple engines
 * use voice_t alone. State is released after the old engine's switch fade. */
#include "resources.c"
#include "eng_macro.c"          /* MACRO: Plaits' synthesis (MELODEE_PLAITS; macro_glue.cc, third_party/mi) */
static uint32_t eng_state_size(uint32_t e)
{
    switch (e) {
#if PHYS_ON
    case ENGI_PHYS: return sizeof(phys_slot_t) * PHYS_POLY;
#endif
#if MELODEE_LEGACY_EXTRAS
    case 7: return sizeof(drw_part_t);
#endif
#if MELODEE_SID || MELODEE_SID_KIT
    case 3: return sizeof(sid_part_t);              /* SID (eng_sid.c) */
#endif
#if MELODEE_PLAITS
    case ENGI_MACRO: return mc_bytes();             /* MACRO: Plaits' voice and its working memory (eng_macro.c) */
#endif
    case ENGI_DRUM: return sizeof(drum909_part_t);
    case ENGI_FM6: return sizeof(fm6_part_t);
#if MELODEE_ORACLE
    case ENGI_ORACLE: return sizeof(or_part_t);
#endif
#if MELODEE_PHASE
    case ENGI_PHASE: return sizeof(ph_part_t);      /* PHASE: its six envelopes per voice (eng_phase.c) */
#endif
#if MELODEE_SLICE
    case ENGI_SLICE: return sizeof(slc_rb_t);
#endif
    default: return 0;
    }
}
static void eng_state_clear(uint32_t part)
{
    if (part < NPART) resource_release(RES_ENGINE0 + part);
}
static void eng_state_reset(void) { for (uint32_t k = 0; k < NPART; k++) eng_state_clear(k); }
static int eng_state_prepare(const track_t *t)
{
    uint32_t size = t->engine==ENGI_DRUM?drum_bytes(t):eng_state_size(t->engine);
    return !size || resource_get(RES_ENGINE0 + (uint32_t)(t - trk), size) != 0;
}
static phys_slot_t *phys_slots(uint32_t part) { return resource_get(RES_ENGINE0 + part % NPART, sizeof(phys_slot_t) * PHYS_POLY); }
static drum909_part_t *drum909_part(uint32_t part) { return resource_get(RES_ENGINE0 + part % NPART, sizeof(drum909_part_t)); }
static drum_lane_t *drum_kit_part(uint32_t part) { return resource_get(RES_ENGINE0 + part % NPART, sizeof(drum_lane_t) * DV_NLANE); }
#if MELODEE_SID_KIT
static dsk_part_t *dsk_part(uint32_t part) { return resource_get(RES_ENGINE0 + part % NPART, sizeof(dsk_part_t)); }
#endif
static drw_part_t *drw_of(const track_t *t) { return resource_get(RES_ENGINE0 + (uint32_t)(t - trk), sizeof(drw_part_t)); }
static fm6_part_t *fm6_part(uint32_t part) { return resource_get(RES_ENGINE0 + part % NPART, sizeof(fm6_part_t)); }
static or_part_t *or_part(uint32_t part) { return resource_get(RES_ENGINE0 + part % NPART, sizeof(or_part_t)); }
#if MELODEE_PHASE
static ph_part_t *ph_part(uint32_t part) { return resource_get(RES_ENGINE0 + part % NPART, sizeof(ph_part_t)); }
#endif
#if MELODEE_SID || MELODEE_SID_KIT
static sid_part_t *sid_part(uint32_t part) { return resource_get(RES_ENGINE0 + part % NPART, sizeof(sid_part_t)); }
#endif
#if MELODEE_SLICE
static int16_t (*slc_rbuf(uint32_t part))[SLC_RB] { return resource_get(RES_ENGINE0 + part % NPART, sizeof(slc_rb_t)); }
#endif

/* the editor protocol, user presets and projects store these indices: append, never reorder */
static const engine_t *const ENGINES[NENGINES] = {
    &ENG_RETIRED,                /* 0: retired ANALOG; stored ID reserved */
    &ENG_RETIRED,                /* 1: retired DIGITAL; stored ID reserved */
    &ENG_RETIRED,                /* 2: retired PHASE; stored ID reserved (PHASE is back on 15, MELODEE_PHASE) */
#if MELODEE_SID
    &ENG_SID,                    /* 3: SID replaces LOFI without reusing a stored ID */
#else
    &ENG_RETIRED,                /* 3: SID left out (core.h); its tracks load FM's INIT */
#endif
    &ENG_RETIRED,                /* 4: retired SAMPLE; reserved to preserve stored indices */
#if MELODEE_LEGACY_EXTRAS
    &ENG_FORMANT,                /* 5 VOICE (eng_formant.c: "voice" is a sounding note in voice.c) */
#else
    &ENG_RETIRED,                /* 5: retired VOICE; stored ID reserved */
#endif
#if TRIO_ON
    &ENG_TRIO,
#else
    &ENG_RETIRED,                /* 6: retired TRIO; stored ID reserved */
#endif
#if MELODEE_LEGACY_EXTRAS
    &ENG_WHEEL,
#else
    &ENG_RETIRED,                /* 7: retired WHEEL; stored ID reserved */
#endif
    &ENG_RETIRED,                /* 8: retired GRAIN; stored index reserved */
#if PHYS_ON
    &ENG_PHYS,
#else
    &ENG_RETIRED,                /* 9: retired PHYS; stored ID reserved */
#endif
    &ENG_DRUM,                   /* 10 (ENGI_DRUM) */
#if MELODEE_LEGACY_EXTRAS
    &ENG_NOISE,                  /* 11 */
#else
    &ENG_RETIRED,                /* 11: retired NOISE; stored ID reserved */
#endif
#if MELODEE_FM6
    &ENG_FM6,                    /* 12 (ENGI_FM6) */
#else
    &ENG_RETIRED,                /* 12: FM6 left out of the build; stored ID reserved */
#endif
#if MELODEE_SLICE
    &ENG_SLICE,                  /* 13 (ENGI_SLICE) */
#else
    &ENG_RETIRED,             /* 13: reserved (MELODEE_SLICE=0 builds without SLICE) */
#endif
    &ENG_RETIRED,                /* 14: retired OBXF; stored index reserved */
#if MELODEE_PHASE
    &ENG_PHASE,                  /* 15: PHASE, the CZ-1's phase distortion (the native CZ-1 retired 2026-10-22, its tones too) */
#else
    &ENG_RETIRED,                /* 15: retired CZ-1 (2026-10-22); stored ID reserved (PHASE, MELODEE_PHASE) */
#endif
    &ENG_RETIRED, &ENG_RETIRED, &ENG_RETIRED, /* 16..18 reserved */
#if MELODEE_ORACLE
    &ENG_ORACLE,                 /* 19: ORACLE (2026-10-29: the Prophet engine, retired 2026-10-22, back as its own) */
#else
    &ENG_RETIRED,                /* 19: ORACLE left out of the build; stored ID reserved */
#endif
    &ENG_RETIRED,                /* 20: reserved (USER_NATIVE_P5, the browser's Prophet user bank) */
#if MELODEE_PLAITS
    &ENG_MACRO,                  /* 21: MACRO, Plaits' synthesis (Tessera) */
#else
    &ENG_RETIRED,                /* 21: MACRO left out of the build; stored ID reserved */
#endif
#if MELODEE_EXT
    &ENG_EXT,                    /* 22: EXT, a track that only sends MIDI (plugin, Daisy; NENGINES 22 without it) */
#endif
};

/* a track's engine number as an index (the audio paths: a compare, cheaper than % NENGINES; a bad number: 0) */
static inline uint32_t eng_idx(uint32_t e) { return e < NENGINES ? e : 0u; }

/* preset k (< npresets) of e: its row, or one made on demand (Prophet, CZ-1: their names live in the native data).
 * Made presets take turns in two slots: two can be held at once (main loop only) */
static const preset_t *eng_preset(const engine_t *e, uint32_t k)
{
    static preset_t made[2];
    static char made_name[2][21];
    static uint8_t turn;
    if (e->presets)
        return &e->presets[k];
    turn ^= 1u;
    memset(&made[turn], 0, sizeof made[turn]);
    made_name[turn][0] = 0;
    made[turn].name = made_name[turn];
    e->preset_make(k, &made[turn], made_name[turn]);
    return &made[turn];
}

/* the order the engines are shown in (PRESETS browsing and its ENG knob, the editor's list):
 * engine indices, never a retired one. The indices stay as they are (the
 * stores and the protocol hold them); only this table orders them */
static const uint8_t ENGINE_ORDER[NENG_SHOWN] = {
#if MELODEE_FM6
    12,                          /* FM6 */
#endif
#if MELODEE_ORACLE
    ENGI_ORACLE,                 /* ORACLE */
#endif
#if MELODEE_LEGACY_EXTRAS
    3, 5,                        /* SID VOICE */
    6, 7, 9,
    11,                          /* NOISE */
#else
#if MELODEE_SID
    3,                           /* SID */
#endif
#if MELODEE_TRIO
    6,                           /* TRIO */
#endif
#if MELODEE_PHYS
    9,                           /* PHYS */
#endif
#endif
#if MELODEE_PLAITS
    ENGI_MACRO,                  /* MACRO */
#endif
#if MELODEE_PHASE
    ENGI_PHASE,                  /* PHASE */
#endif
#if MELODEE_SLICE
    13,                          /* SLICE */
#endif
    10,                          /* DRUM */
#if MELODEE_EXT
    ENGI_EXT,                    /* EXT (last: not a sound) */
#endif
};

/* Retired synth records (ANALOG and DIGITAL since 2.0 too) retain their stored identity and render silence.
 * Never relabel retired records FM6. */
static int eng_extra_retired(uint32_t e)
{
    if (e == ENGI_ANALOG) return 1;
    return e == ENGI_DIGITAL || e == 2u || (!MELODEE_LEGACY_EXTRAS && (e == 5u || (e == 6u && !MELODEE_TRIO) || e == 7u || e == 11u));
}
/* the engines one can pick, in ENGINE_ORDER: eng_ok(e), the n-th of them
 * eng_vis(n), e's place among them eng_rank(e), the next / previous one eng_step(e, dir) (wraps) */
static int eng_ok(uint32_t e)
{
    return e < NENGINES && !(e >= 16u && e <= 18u) && !eng_extra_retired(e) && e != 4u && e != 8u && e != 14u && e != 20u && (MELODEE_SLICE || e != ENGI_SLICE) &&
           ENG_BUILT(e);
}
static uint32_t eng_sound_idx(uint32_t e)
{
    return eng_extra_retired(e) || eng_ok(e) ? e : ENGI_FALLBACK;
}
static uint32_t eng_vis(uint32_t n) { return ENGINE_ORDER[n % NENG_SHOWN]; }
static uint32_t eng_rank(uint32_t e)
{
    uint32_t n;
    if (!eng_ok(e))
        e = ENGI_FALLBACK;                       /* (a retired or reserved engine: FM6's place, or SID's) */
    for (n = 0; n < NENG_SHOWN && ENGINE_ORDER[n] != e; n++)
        ;
    return n < NENG_SHOWN ? n : 0u;
}
static uint32_t eng_step(uint32_t e, int32_t dir)
{
    return eng_vis((eng_rank(e % NENGINES) + (dir > 0 ? 1u : NENG_SHOWN - 1u)) % NENG_SHOWN);
}

/* The project at power-on and NEW (melodee_init, project_new_blank). 3.5 (Theo 2026-11-12): CEDAR RAIN's four sounds;
 * TRK_START_TESS (the device) adds KUMOI on E, 80 BPM, its REVERB and ECHO; 0: the parameters' defaults for tempo,
 * scale and sends, which the host tests are written for (hostsim.c). The sounds are the same either way (2026-11-12:
 * the host's SID start went with SID) */
#ifndef TRK_START_TESS
#define TRK_START_TESS 1
#endif
/* the parts at power-on (engine, preset; the steps empty): bass (TRK_START_TESS: a drone), pad, lead, drums */
static const uint8_t TRK_DEF[NPART][2] = {
    {ENGI_FM6, 39},                                 /* FM6 KUGO HARP (3.5: CEDAR RAIN's four, Theo 2026-11-12; was GLASS PAD) */
    {ENGI_FM6, 38},                                 /* FM6 KOTO WARM (was TRIO STRING MACH: two FM6 pads under generators
                                                     * crackled, 2026-10-28; these are plucks, which ring out) */
    {ENGI_FM6, 20},                                 /* FM6 FLUTE (was BELLS) */
    {ENGI_DRUM, 0}                                  /* DRUM KIT */
#if NPART > 4
    ,                                               /* tracks 5..8 (CORE_TRACKS 8): the pluck and the flute again */
    {ENGI_FM6, 39}, {ENGI_FM6, 38}, {ENGI_FM6, 20}, {ENGI_FM6, 39}
#endif
};
/* the power-on presets when project format 1 was written (project.c PROJ_DEF_SOUND): fixed, whatever TRK_DEF becomes */
static const uint8_t TRK_DEF_V1[NPART] = {4, 4, 0, 0};   /* (a project's tracks 1..4 only: PROJ_NTRK) */
#if TRK_START_TESS
#define TRK_DEF_BPM 80                              /* CEDAR RAIN's (85 before 3.5) */
#define TRK_DEF_SCALE 74                            /* KUMOI on E, CEDAR RAIN's (scales.h N_SCALE; MPEN on C before 3.5) */
#define TRK_DEF_ROOT 4
#else
#define TRK_DEF_BPM GP[G_BPM].def
#define TRK_DEF_SCALE TP[P_SCALE].def
#define TRK_DEF_ROOT TP[P_ROOT].def
#endif
/* the song's start (melodee_init, project_new_blank): BPM, and (TRK_START_TESS) CEDAR RAIN's send effects, 1 a
 * REVERB, 2 an ECHO, so the presets' sends are heard (both MIX full by default); the parameters' defaults stay OFF,
 * for older projects. Macros: the parameter tables come after this file */
#if TRK_START_TESS
#define TRK_DEF_SONG() do { song.g[G_BPM] = TRK_DEF_BPM;                                           \
        song.g[G_MFXTYPE] = 8; song.g[G_MFXRATE] = 96; song.g[G_MFXCHAR] = 84;   /* REVERB */   \
        song.g[G_MFX2TYPE] = 6; song.g[G_MFX2RATE] = 82; song.g[G_MFX2CHAR] = 60; /* ECHO */    \
    } while (0)
#else
#define TRK_DEF_SONG() (song.g[G_BPM] = TRK_DEF_BPM)
#endif
/* a melodic part's start: the scale and its root */
#define TRK_DEF_SCALE_OF(t) ((t)->p[P_SCALE] = TRK_DEF_SCALE, (t)->p[P_ROOT] = TRK_DEF_ROOT)
static uint32_t trk_def_engine(uint32_t i) { return TRK_DEF[i % NPART][0]; }
