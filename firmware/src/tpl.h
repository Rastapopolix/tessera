/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's device templates (tpl.c): the template and what the rest of the firmware calls. Included by tessera.h
 * (Tessera MIDI only), before the UI, which tpl.c follows in the FM-1's unity build */
#ifndef TPL_H
#define TPL_H
#define TPL_SLOTS 8u
#define TPL_PARAMS 40u
#define TPL_PADS (TESS_DL_N + TESS_DX_N)            /* the drum lanes, then the extra pads X1..X4 */
#define TPL_NAME 8u                                 /* a template's name, 0-padded */
#define TPL_PNAME 6u                                /* a parameter's name, 0-padded */
#define TPL_MAGIC 0x324C5054u                       /* "TPL2": with the roles (TPL1, without, is read too) */
#define TPL1_MAGIC 0x314C5054u                      /* "TPL1": the templates before the roles, 354 B each */
#define TPL1_SIZE 354u
/* a template's roles: which of its controls is the gear's cutoff, resonance, level, send (its space: reverb or delay),
 * attack, decay, so a feature wanting "the brightness" of the gear finds it (HOME's knobs from a template, a fade by
 * filter, BREATHE). Each the control's index + 1, 0 none */
/* a template's roles: the control that is the device's cutoff, resonance, level, effect send, attack, decay; then the
 * four it puts on HOME's knobs (a knob left at its default: HOME1 else CUTOFF, HOME2 else RESO, ..: params.c tmk_what) */
enum { TPL_R_CUTOFF, TPL_R_RESO, TPL_R_LEVEL, TPL_R_SEND, TPL_R_ATTACK, TPL_R_DECAY, TPL_R_HOME1, TPL_R_HOME2, TPL_R_HOME3,
       TPL_R_HOME4, TPL_ROLES };
enum { TPL_CC, TPL_CC14, TPL_NRPN };                /* a parameter's message (tpl_param_t.msg bits 14..15) */
#define TPL_TYPE(msg) ((uint32_t)(msg) >> 14)
#define TPL_NUM(msg) ((uint32_t)(msg) & 0x3FFFu)    /* CC 0..127; CC14 its MSB's 0..31 (the LSB's: +32); NRPN 0..16383 */
typedef struct {
    char     name[TPL_PNAME];
    uint16_t msg;                                   /* type << 14 | number */
} tpl_param_t;
typedef struct {
    uint8_t     used, n;                            /* used: 1; n parameters */
    char        name[TPL_NAME];
    uint8_t     note[TPL_PADS];                     /* 0 leave the pad's (AUTO), else 1..127 */
    uint8_t     ch[TPL_PADS];                       /* 0 leave the pad's (the track's), else 1..16 */
    tpl_param_t p[TPL_PARAMS];
    uint8_t     role[TPL_ROLES];                    /* TPL_R_*: the control's index + 1, 0 none (TPL2) */
} tpl_t;
_Static_assert(sizeof(tpl_param_t) == 8u && sizeof(tpl_t) == TPL1_SIZE + TPL_ROLES,
               "the device templates' record layout is stored: TPL1's, then the roles");
_Static_assert(TPL_PADS == 12u, "a template's pads: the drum lanes, then X1..X4");

static int32_t tpl_track(uint32_t tr);                   /* a track's DEVICE (TX_TPL): 0 NONE, else the slot + 1 */
static void tpl_track_set(uint32_t tr, uint32_t v);      /* .. turned to v: its name kept, its drum pads into the lanes */
static const char *tpl_name(uint32_t k);                 /* slot k's name (NUL padded to 8), all NUL empty */
static const tpl_t *tpl_params(uint32_t k);              /* slot k's template (its controls), 0 an empty slot */
static void tpl_tracks_loaded(void);                     /* a project loaded */
static void tpl_cache_read(void);                        /* the templates' names and pads into RAM (boot, a PUT) */
static int tpl_name_fix(char *s, uint32_t n);            /* a name of at most n, upper-cased in place: 1 good */
static const tpl_param_t *tpl_role(uint32_t tr, uint32_t role);   /* track tr's template's control for a role, 0 none */
static uint32_t tpl_cut_cc(uint32_t tr);                /* track tr's CUTOFF as a CC (its template's, else 74; from RAM) */
#if TESS_BREATH
static uint8_t bed_tr, bed_amt, bed_dub;                /* MAKE BED, MODS > BREATH's sheet (tpl.c; ui_popup.c comes first) */
static void bed_read(void);
static uint32_t bed_put(uint32_t was);
#endif
#endif
