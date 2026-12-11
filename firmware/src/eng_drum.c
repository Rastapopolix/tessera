/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* DRUM: synthesized TR-808 circuits, eight mono lanes per part, with GM note mapping.
 * Retriggers reuse a lane's voice; closed hats choke open hats. Key release does not end a hit.
 * KIT retains stored value 4 for existing patches. All older custom kits now use the 808.
 * Parameters and output processing remain live while the hit rings. No recorded material.
 * KIT SID (drum_sid.c): one Commodore 6581 for the part, on one voice; its drums are C64 frame programs,
 * DIGI ON plays KICK and SNARE on the volume register, TONE and RES are its filter's. */
/* Lane and GM roles shared by the grid and the synthesized 808. */
enum { DV_KICK, DV_SNARE, DV_CLAP, DV_HATC, DV_HATO, DV_TOM, DV_RIM, DV_BELL, DV_NLANE };
enum { DVT_PUNCH, DVT_ROUND, DVT_SNARE, DVT_CLAP, DVT_HATC, DVT_HATO, DVT_TOM, DVT_CONGA,
       DVT_RIM, DVT_CLAVE, DVT_BELL, DVT_CYM, DVT_COUNT };
#include "x0x/fastmath.h"
#include "drum_808.c"
#include "x0x/drum909.c"

enum { DK_808 = 4, DK_909 = 5, DK_SID = 6, DK_USER = 7 }; /* Retain the stored value of existing 808 patches. */
static const uint8_t DV_TYPE_LANE[DVT_COUNT] = {
    DV_KICK, DV_KICK, DV_SNARE, DV_CLAP, DV_HATC, DV_HATO, DV_TOM, DV_TOM, DV_RIM, DV_RIM, DV_BELL, DV_BELL,
};

typedef struct {
    dr8_t r;
    uint8_t owner;               /* the voice playing the lane: index + 1, 0 = none */
    uint8_t role;                /* the drum struck (DVT_*) */
    uint8_t sound;
    int8_t st;                   /* its semitones from the designed pitch (the GM map) */
} drum_lane_t;

static drum_lane_t *drum_kit_part(uint32_t part);  /* engines.c eng_state: the part's DV_NLANE lanes */

/* Allocate a kit only for its selected model; changing KIT invalidates old owners. */
typedef struct {
    drum909_t d;
    uint8_t owner[D9_NUM], ready;
    float *nz;
} drum909_part_t;
static drum909_part_t *drum909_part(uint32_t part);
static uint32_t drum_lane(uint32_t note);
static uint32_t drum_gm(const int16_t *p,uint32_t note,int32_t *st);
static int32_t drum_event_pitch;
static uint32_t drum_event_length;
static int drum_is909(const track_t *t) { return t->p[P_E0] == DK_909; }
static int drum_issid(const track_t *t) { return MELODEE_SID_KIT && t->p[P_E0] == DK_SID; }
#if TESS_KIT_USER
/* KIT USER: a pad a lane (DV_*), its sample the front end's (tess_core_pad: 16-bit mono at the core's rate, kept by
 * it while set; len 0 EMPTY: the lane plays the 808's), and its settings. A hit on a pad with a sample plays it in
 * place of the 808's circuit: the lane's voice, owner and level as ever */
typedef struct {
    const int16_t *data;         /* (the front end's; 0: EMPTY) */
    uint32_t len;                /* its samples */
    char name[16];               /* (shown: the file's name, the front end's) */
    int8_t tune;                 /* -24..24 semitones (the kit's TUNE on top) */
    uint8_t level;               /* 0..127 */
    uint8_t decay;               /* 0..127: a fade out, 127 plays to the end (the kit's DECY scales it) */
    uint8_t start;               /* 0..100 % into the sample */
    uint8_t vel;                 /* 0..127: how much the hit's velocity sets its level (0: none) */
    uint8_t choke;               /* 0 OFF, 1 A, 2 B: a hit cuts the group's other pads */
    uint8_t rev;                 /* 1: played backwards */
    uint32_t fsize, fhash;       /* (the file's: its size and a short hash, to find it again; the front end's) */
    char ref[112];               /* (where the file is: a path, the front end's; "" none. Saved: TSP_SMPL) */
    /* samples 6: up to three more files a pad (layers 2..4 in order: ly[0] is layer 2), the front end's as the first;
     * MODE picks among the layers held (the first and the ones after it with a sample, in a row): VELOCITY the hit's
     * velocity in equal bands, the first the softest; CYCLE each hit the next, in order (rr, not saved). Saved:
     * TSP_SLAYR */
    struct { const int16_t *data; uint32_t len, fsize, fhash; char ref[112]; } ly[3];
    uint8_t mode;                /* KPAD_VELOCITY, KPAD_CYCLE */
    uint8_t rr;                  /* (CYCLE: the next layer) */
} kpad_t;
enum { KPAD_REF = 112, KPAD_LAYERS = 4 };
enum { KPAD_VELOCITY, KPAD_CYCLE };
enum { KPAD_TUNE, KPAD_LEVEL, KPAD_DECAY, KPAD_START, KPAD_VEL, KPAD_CHOKE, KPAD_REV, KPAD_MODE, KPAD_NSET };
typedef struct {
    const int16_t *d;            /* the sample this hit plays (the pad's when struck) */
    uint32_t len, pos, frac;     /* (pos: the sample now; frac Q16 past it) */
    uint32_t step;               /* Q16 a sample */
    int32_t gain, fade, fk;      /* Q15: the pad's level and velocity; the fade's level now, its factor a sample */
    int32_t cut;                 /* a choke: the samples of a short fade left (0: none) */
    uint8_t on, rev;
} kplay_t;
static kpad_t kpad[NTRK][DV_NLANE];
static kplay_t kplay[NTRK][DV_NLANE];
static int drum_isuser(const track_t *t) { return t->p[P_E0] == DK_USER; }
static void kpad_defaults(kpad_t *p, uint32_t lane)
{
    p->tune = 0, p->level = 100, p->decay = 127, p->start = 0, p->vel = 100, p->rev = 0;
    p->choke = lane == DV_HATC || lane == DV_HATO ? 1u : 0u;   /* (the 808's closed hat cutting the open) */
}
static uint8_t kpads_ready;
static void kpads_init(void)                            /* (once, the first time a pad is asked for) */
{
    uint32_t t, l;
    if (kpads_ready) return;
    kpads_ready = 1;
    for (t = 0; t < NTRK; t++)
        for (l = 0; l < DV_NLANE; l++) {
            memset(&kpad[t][l], 0, sizeof kpad[t][l]);
            kpad_defaults(&kpad[t][l], l);
            kplay[t][l].on = 0;
        }
}
static uint32_t kpads_loads;                            /* (a record's load set the pads: tess_core_pads_loaded) */
static void kpads_clear(void)                           /* every pad EMPTY, its settings the defaults */
{
    kpads_ready = 0;
    kpads_init();
}
/* the layers pad p holds: the first and the ones after it with a sample, in a row (0: EMPTY) */
static uint32_t kpad_layers(const kpad_t *p)
{
    uint32_t n = 0;
    if (!p->data || !p->len) return 0;
    for (n = 1; n < KPAD_LAYERS && p->ly[n - 1u].data && p->ly[n - 1u].len; n++) {}
    return n;
}
/* the project's pads (TSP_SMPL, project_tsp.c): pad i (track i / 8, lane i % 8) as an entry, e: its length, 0 when it
 * holds nothing to keep (no file, the lane's default settings). An entry: track, lane, TUNE (int8) LEVEL DECAY START
 * VEL CHOKE REVERSE, the file's size and hash (u32 each, little-endian), its path's length, the path (no NUL) */
enum { KPAD_ENTRY = 18u + KPAD_REF };
static uint32_t kpad_entry(uint32_t i, uint8_t *e)
{
    const uint32_t t = i / DV_NLANE, l = i % DV_NLANE;
    const kpad_t *p;
    kpad_t d;
    uint32_t n;
    kpads_init();
    p = &kpad[t][l];
    memset(&d, 0, sizeof d);
    kpad_defaults(&d, l);
    if (!p->ref[0] && p->tune == d.tune && p->level == d.level && p->decay == d.decay && p->start == d.start &&
        p->vel == d.vel && p->choke == d.choke && p->rev == d.rev)
        return 0;
    e[0] = (uint8_t)t, e[1] = (uint8_t)l, e[2] = (uint8_t)p->tune, e[3] = p->level, e[4] = p->decay, e[5] = p->start;
    e[6] = p->vel, e[7] = p->choke, e[8] = p->rev;
    for (n = 0; n < 4u; n++) e[9u + n] = (uint8_t)(p->fsize >> (8u * n)), e[13u + n] = (uint8_t)(p->fhash >> (8u * n));
    for (n = 0; n < KPAD_REF - 1u && p->ref[n]; n++) e[18u + n] = (uint8_t)p->ref[n];
    e[17] = (uint8_t)n;
    return 18u + n;
}
/* a TSP_SMPL part's body (p, len): 1 a good one; apply: every pad as it says (the rest EMPTY, defaults), no sample
 * held (the front end finds the files again: tess_core_pads_loaded) */
static int kpads_read(const uint8_t *p, uint32_t len, int apply)
{
    uint32_t pos = 2, i, n;
    if (len < 2u || p[0] != 1u) return 0;
    if (apply) kpads_clear();
    for (i = 0; i < p[1]; i++) {
        const uint8_t *e = p + pos;
        kpad_t *k;
        if (pos + 18u > len || e[0] >= NTRK || e[1] >= DV_NLANE || (int8_t)e[2] < -24 || (int8_t)e[2] > 24 ||
            e[3] > 127u || e[4] > 127u || e[5] > 100u || e[6] > 127u || e[7] > 2u || e[8] > 1u ||
            e[17] >= KPAD_REF || pos + 18u + e[17] > len)
            return 0;
        pos += 18u + e[17];
        if (!apply) continue;
        k = &kpad[e[0]][e[1]];
        k->tune = (int8_t)e[2], k->level = e[3], k->decay = e[4], k->start = e[5], k->vel = e[6], k->choke = e[7];
        k->rev = e[8];
        k->fsize = k->fhash = 0;
        for (n = 0; n < 4u; n++) k->fsize |= (uint32_t)e[9u + n] << (8u * n), k->fhash |= (uint32_t)e[13u + n] << (8u * n);
        memcpy(k->ref, e + 18, e[17]);
        k->ref[e[17]] = 0;
    }
    return pos == len;
}
/* samples 6, the project's layers (TSP_SLAYR, project_tsp.c, after TSP_SMPL): pad i as an entry, e: its length, 0 when
 * it has nothing to keep (MODE VELOCITY, no layer's file). An entry: track, lane, MODE, n (the layers 2.. written, 0..3:
 * to the last with a file), then each: its file's size and hash (u32 each), its path's length, the path (no NUL). Its
 * samples come from the front end, as the first's */
enum { KSLAY_ENTRY = 4u + 3u * (9u + KPAD_REF) };
static uint32_t kslay_entry(uint32_t i, uint8_t *e)
{
    const uint32_t t = i / DV_NLANE, l = i % DV_NLANE;
    const kpad_t *p;
    uint32_t n, j, k, pos = 4;
    kpads_init();
    p = &kpad[t][l];
    for (n = 3; n && !p->ly[n - 1u].ref[0]; n--) {}
    if (!n && p->mode == KPAD_VELOCITY) return 0;
    e[0] = (uint8_t)t, e[1] = (uint8_t)l, e[2] = p->mode, e[3] = (uint8_t)n;
    for (j = 0; j < n; j++) {
        for (k = 0; k < 4u; k++)
            e[pos + k] = (uint8_t)(p->ly[j].fsize >> (8u * k)), e[pos + 4u + k] = (uint8_t)(p->ly[j].fhash >> (8u * k));
        for (k = 0; k < KPAD_REF - 1u && p->ly[j].ref[k]; k++) e[pos + 9u + k] = (uint8_t)p->ly[j].ref[k];
        e[pos + 8u] = (uint8_t)k;
        pos += 9u + k;
    }
    return pos;
}
/* a TSP_SLAYR part's body: 1 a good one; apply: each pad's MODE and layers' paths as it says (the pads it names; the
 * rest as kpads_read left them), no sample held */
static int kslay_read(const uint8_t *p, uint32_t len, int apply)
{
    uint32_t pos = 2, i, j, k;
    if (len < 2u || p[0] != 1u) return 0;
    for (i = 0; i < p[1]; i++) {
        const uint8_t *e = p + pos;
        kpad_t *q;
        if (pos + 4u > len || e[0] >= NTRK || e[1] >= DV_NLANE || e[2] > KPAD_CYCLE || e[3] > 3u) return 0;
        q = &kpad[e[0]][e[1]];
        if (apply) q->mode = e[2], q->rr = 0;
        pos += 4u;
        for (j = 0; j < e[3]; j++) {
            const uint8_t *f = p + pos;
            if (pos + 9u > len || f[8] >= KPAD_REF || pos + 9u + f[8] > len) return 0;
            if (apply) {
                q->ly[j].fsize = q->ly[j].fhash = 0;
                for (k = 0; k < 4u; k++) q->ly[j].fsize |= (uint32_t)f[k] << (8u * k), q->ly[j].fhash |= (uint32_t)f[4u + k] << (8u * k);
                memcpy(q->ly[j].ref, f + 9, f[8]);
                q->ly[j].ref[f[8]] = 0;
            }
            pos += 9u + f[8];
        }
    }
    return pos == len;
}
#endif
#if MELODEE_SID_KIT
typedef struct dsk_part dsk_part_t;
static uint32_t dsk_bytes(void);
#else                                          /* (drum_issid is 0: never called) */
static uint32_t dsk_bytes(void) { return 0; }
static void dsk_hit(track_t *t, uint32_t note, uint32_t vel) { (void)t; (void)note; (void)vel; }
static int dsk_tick(track_t *t) { (void)t; return 0; }
#endif
static uint32_t drum_bytes(const track_t *t) { return drum_is909(t) ? sizeof(drum909_part_t) : drum_issid(t) ? dsk_bytes() : sizeof(drum_lane_t)*DV_NLANE; }
static drum909_part_t *drum909_of(const track_t *t)
{
    drum909_part_t *k = drum909_part((uint32_t)(t-trk));
    if (k && !k->ready) { drum909_init(&k->d); k->ready=1; }
    return k;
}
static uint32_t drum909_ins(uint32_t note)
{
    if (note==49 || note==52 || note==55 || note==57) return D9_CR;
    if (note==51 || note==53 || note==59 || note==56) return D9_RD;
    switch (drum_lane(note)) {
    case DV_KICK:return D9_BD; case DV_SNARE:return D9_SD; case DV_CLAP:return D9_CP;
    case DV_HATC:return D9_CH; case DV_HATO:return D9_OH; case DV_RIM:return D9_RS;
    default:return note<45?D9_LT:note<48?D9_MT:D9_HT;
    }
}
static const uint8_t DRUM_SOUND_NOTE[16]={36,38,41,45,50,37,39,42,46,49,51,64,61,60,75,70};
static const char *const DRUM_SOUND_NAME[16]={"KICK","SNARE","TOM L","TOM M","TOM H","RIM","CLAP","HAT C","HAT O","CRASH","RIDE","CONGL","CONGM","CONGH","CLAVE","MARAC"};
#if TESSERA_MIDI_ONLY
/* Tessera MIDI has no kit to shape: DRUM HIT's KNOB 2 (ui.drum_sound) walks the 8 lanes, in the grid's order and
 * names (BD SD CP CH OH TM RS CB), not the kit's 16 sounds (the user on tm9: KICK SNARE TOM L .. CONGL, out of
 * the list's order) */
static const uint8_t DRUM_LANE_NOTE[NLANE];
static const char *drum_lane_name(const track_t *t, uint32_t l);
static uint32_t drum_sound_count(const track_t *t){(void)t;return NLANE;}
static uint32_t drum_sound_note(const track_t *t,uint32_t sound){(void)t;return DRUM_LANE_NOTE[sound%NLANE];}
static const char *drum_sound_name(const track_t *t,uint32_t sound){return drum_lane_name(t,sound);}
static uint32_t drum_sound_of(const track_t *t,uint32_t note){(void)t;return drum_lane(note)%NLANE;}
#else
static uint32_t drum_sound_count(const track_t *t){return drum_is909(t)?D9_NUM:16u;}
static uint32_t drum_sound_note(const track_t *t,uint32_t sound){return !drum_is909(t) && sound==D9_RD?56u:DRUM_SOUND_NOTE[sound];}
static const char *drum_sound_name(const track_t *t,uint32_t sound){return !drum_is909(t) && sound==D9_RD?"BELL":!drum_is909(t) && sound==D9_CR?"CYMB":DRUM_SOUND_NAME[sound];}
static uint32_t drum_sound_of(const track_t *t,uint32_t note)
{
    if(drum_is909(t))return drum909_ins(note);
    static const uint8_t map[DR_N]={D9_BD,D9_SD,D9_LT,D9_MT,D9_HT,11,12,13,D9_RS,14,D9_CP,15,D9_RD,D9_CR,D9_OH,D9_CH};
    int32_t st;uint32_t role=drum_gm(t->p,note,&st);return map[dr8_ins(note,role)];
}
#endif
static const char *drum_character(uint32_t sound)
{return sound==D9_SD?"SNAPPY":sound<=D9_HT?"ATTACK":"TONE";}
static void drum808_values(const track_t *t,uint32_t sound,int16_t *p)
{
    memcpy(p,t->p,sizeof t->p);const int8_t *c=drum_patch[t-trk].c[sound];
    p[P_E3]=(int16_t)clamp(p[P_E3]+c[1],0,127);
    if(sound==D9_SD)p[P_E4]=(int16_t)clamp(p[P_E4]+c[2],0,127);
}
static void drum909_values(track_t *t,drum909_part_t *k,uint32_t ins,int32_t pitch,uint32_t vel)
{
    drum909_t *d=&k->d;const int8_t *c=drum_patch[t-trk].c[ins];
    for(int j=0;j<d9_nspec[ins];j++){
        const d9_pspec_t *s=&d9_specs[ins][j];int32_t value=s->ui.def;
        if(s->field==D9_F_ATTACK || s->field==D9_F_SNAPPY || (ins>=D9_RS && s->field==D9_F_TUNE))value+=c[2]+(s->field==D9_F_SNAPPY?0:t->p[P_E2]-64);
        if(s->field==D9_F_SNAPPY)value+=t->p[P_E4]-64;
        if(s->field==D9_F_TONE)value+=t->p[P_E2]-64;
        d9_set_panel(d,(int)ins,j,value,1);
    }
    float ratio=fm_exp2f((float)(c[0]+pitch)/12.0f+(float)(t->p[P_E1]-64)*3.0f/192.0f);
    float decay=fm_exp2f((float)(c[1]+t->p[P_E3]-64)/24.0f);
    if(ins<=D9_HT){
        static const float dec[5]={1380.0f,320.0f,1700.0f,1050.0f,1100.0f};
        d->bt[ins].decay=dec[ins]*decay;
        if(ins==D9_SD){d->bt[ins].tune*=ratio;d->bt[ins].tune2=325.0f*ratio;d->bt[ins].noise_decay=1200.0f*fm_exp2f((float)(t->p[P_E2]-64)/24.0f)*decay;}
        else if(ins!=D9_BD)d->bt[ins].tune*=ratio;
    }else if(ins==D9_RS){d->rim.tune*=ratio;d->rim.tune2=220.0f*ratio;d->rim.decay=40.0f*decay;d9_rim_retune(&d->rim);}
    else if(ins==D9_CP){d->clap.tune*=ratio;d->clap.tail_decay*=decay;d9_clap_retune(&d->clap);}
    else {d->smp[ins-D9_CH].pitch*=ratio;d->smp[ins-D9_CH].decay*=decay;d9_smp_rate(&d->smp[ins-D9_CH]);}
    /* No sample runs between panel fields. Prepare only their final shape
     * and final tuned filters; histories and trigger ordering stay intact. */
    if(ins<=D9_HT)d9_shape_prep(&d->bt[ins].shape,d->bt[ins].drive,d->bt[ins].dist_type);
    else if(ins==D9_RS)d9_shape_prep(&d->rim.shape,d->rim.drive,d->rim.dist_type);
    else if(ins==D9_CP)d9_shape_prep(&d->clap.shape,d->clap.drive,d->clap.dist_type);
    else d9_shape_prep(&d->smp[ins-D9_CH].shape,d->smp[ins-D9_CH].drive,d->smp[ins-D9_CH].dist_type);
    d->accent=2.0f*(float)dr8_level(vel,t->p[P_E5])/(float)dr8_level(vel,100);
    if(ins==D9_BD && t->p[P_E6])d->bt[0].attack*=0.5f;
    drum909_trigger(d,(int)ins,(float)vel/127.0f);
    if(ins==D9_SD){d->bt[1].decay=340.0f*decay;d9_env_exp(&d->bt[1].amp,0.00001f,d->bt[1].decay*D9_MS);d->bt[1].mute=d9_ceil((d->bt[1].noise_decay+d->bt[1].decay+60.0f)*D9_MS);}
    if(ins==D9_RS){d->rim.decay=200.0f*decay;d9_env_exp(&d->rim.amp,0.00001f,d->rim.decay*D9_MS);d->rim.mute=d9_ceil((d->rim.decay+20.0f)*D9_MS);}
    if(ins==D9_BD){d->bt[0].bd_base*=ratio;d->bt[0].bd_df*=ratio*(t->p[P_E6]?0.5f:1.0f);d->bt[0].pitch.v*=ratio;}
}

static int drum909_live(const drum909_part_t *k, uint32_t ins)
{
    if(ins<=D9_SD)return k->d.bt[ins].mute>0;
    if(ins<=D9_HT)return k->d.tom[ins-D9_LT].mute>0;
    if(ins==D9_RS)return k->d.rim.mute>0;
    if(ins==D9_CP)return k->d.clap.mute>0;
    return k->d.smp[ins-D9_CH].mute>0;
}
static void drum_block(track_t *t)
{
    if(drum_is909(t)) { drum909_part_t *k=drum909_of(t); if(k)k->nz=d9_noise_block(&k->d,CTL); }
}

static const char *const N_DRUM_KIT[] = {"808", "808", "808", "808", "808", "909",
#if MELODEE_SID_KIT
                                              "SID",
#endif
#if TESS_KIT_USER
                                              "USER",
#endif
};
static const char *const N_DRUM_KICK[] = {"PUNCH", "ROUND"};

/* General MIDI notes 35..81 -> the drum (DVT_*; DVT_PUNCH: the kick KICK picks) and semitones from its
 * designed pitch */
static const int8_t DRUM_GM[47][2] = {
    {DVT_PUNCH, -2}, {DVT_PUNCH, 0}, {DVT_RIM, 0}, {DVT_SNARE, 0}, {DVT_CLAP, 0}, {DVT_SNARE, 2},     /* 35 */
    {DVT_TOM, -7}, {DVT_HATC, 0}, {DVT_TOM, -4}, {DVT_HATC, -2}, {DVT_TOM, 0}, {DVT_HATO, 0},         /* 41 */
    {DVT_TOM, 3}, {DVT_TOM, 5}, {DVT_CYM, 0}, {DVT_TOM, 8}, {DVT_CYM, -3}, {DVT_CYM, 2},              /* 47 */
    {DVT_BELL, 5}, {DVT_HATC, 5}, {DVT_CYM, 4}, {DVT_BELL, 0}, {DVT_CYM, 1}, {DVT_CLAVE, -12},        /* 53 */
    {DVT_CYM, -2}, {DVT_CONGA, 5}, {DVT_CONGA, 2}, {DVT_CONGA, 0}, {DVT_CONGA, 0}, {DVT_CONGA, -5},   /* 59 */
    {DVT_TOM, 10}, {DVT_TOM, 7}, {DVT_BELL, 7}, {DVT_BELL, 3}, {DVT_HATC, 3}, {DVT_HATC, 7},          /* 65 */
    {DVT_CLAVE, 7}, {DVT_CLAVE, 5}, {DVT_HATC, -4}, {DVT_HATC, -6}, {DVT_CLAVE, 0}, {DVT_CLAVE, -4},  /* 71 */
    {DVT_CLAVE, -7}, {DVT_CONGA, 7}, {DVT_CONGA, 3}, {DVT_BELL, 12}, {DVT_BELL, 12},                  /* 77 */
};
/* the drum of a note (DVT_*) and its semitones; KICK picks the kick, the 808 selects its instrument from the GM note */
static uint32_t drum_gm(const int16_t *p, uint32_t note, int32_t *st)
{
    uint32_t n = note >= 35u && note <= 81u ? note : 36u + (note + 120u - 36u) % 12u, t = (uint32_t)DRUM_GM[n - 35u][0];
    *st = DRUM_GM[n - 35u][1];
    if (t == DVT_PUNCH && p[P_E6] > 0)
        t = DVT_ROUND;
    return t;
}
#if MELODEE_SID_KIT
#include "drum_sid.c"                          /* KIT SID */
#endif

/* ----------------------------------------------------- the grid's lanes --- */
/* A step's lane hits (step_t.hit / acc, the DRUM grid: SEQ > STEP on a DRUM track) play these GM notes, on any
 * engine: DRUM strikes its lanes, a synth the pitches. Each is the designed pitch of
 * its lane (st 0 in DRUM_GM) */
static const uint8_t DRUM_LANE_NOTE[NLANE] = {36, 38, 39, 42, 46, 45, 37, 56};

/* the lane a GM note strikes */
static uint32_t drum_lane(uint32_t note)
{
    uint32_t n = note >= 35u && note <= 81u ? note : 36u + (note + 120u - 36u) % 12u;
    return DV_TYPE_LANE[DRUM_GM[n - 35u][0]];
}

/* the lane's name as the track's KIT plays it (5 characters at most) */
static const char *drum_lane_name(const track_t *t, uint32_t l)
{
    static const char *const N[NLANE] = {"KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"};
    if(drum_is909(t) && (l&(NLANE-1u))==DV_BELL)return "RIDE";
    return N[l & (NLANE - 1u)];
}
/* .. in two letters, the drum machine way (the grid's lane column) */
static const char *drum_lane_abbr(const track_t *t, uint32_t l)
{
    static const char *const N[NLANE] = {"BD", "SD", "CP", "CH", "OH", "TM", "RS", "CB"};
    if(drum_is909(t) && (l&(NLANE-1u))==DV_BELL)return "RD";
    return N[l & (NLANE - 1u)];
}

/* the lanes step s strikes: its hits, and its notes on their lanes (a NOTE step only) */
static uint32_t step_lanes(const step_t *s)
{
    uint32_t m = 0, i;
    if (s->time != ST_NOTE)
        return 0;
    for (i = 0; i < s->n && i < 4u; i++)
        m |= 1u << drum_lane(s->note[i]);
    return m | s->hit;
}

/* .. and which of them are accented */
static uint32_t step_accents(const step_t *s) { return s->flags & SF_ACCENT ? step_lanes(s) : s->hit ? s->acc & step_lanes(s) : 0u; }

/* a step's notes that are a lane's note become that lane's hits (the same note, the same velocity: nothing
 * sounds different). Other notes (a low tom 41, a crash 49) stay notes, shown on their lane. A step accent
 * of a step left with hits only becomes the hits' accents. Pattern loads into a DRUM track, projects of
 * before the grid, the grid's edits */
static void step_to_grid(step_t *s)
{
    if (!s->hit) s->acc = 0;                       /* recorded synth gate is not a drum accent */
    uint32_t i, k = 0;
    if (s->time != ST_NOTE)
        return;
    for (i = 0; i < s->n && i < 4u; i++) {
        uint32_t l = drum_lane(s->note[i]);
        if (s->note[i] == DRUM_LANE_NOTE[l])
            s->hit |= (uint8_t)(1u << l);
        else
            s->note[k++] = s->note[i];
    }
    for (i = k; i < 4u; i++)
        s->note[i] = 0;
    s->n = (uint8_t)k;
    if (!k && (s->flags & SF_ACCENT)) {
        s->acc |= s->hit;
        s->flags &= (uint8_t)~SF_ACCENT;
    }
}

static drum_lane_t *drum_kit_of(const track_t *t)
{
    return t >= &trk[0] && t < &trk[NPART] ? drum_kit_part((uint32_t)(t - trk)) : 0;
}

static int drum_live(const drum_lane_t *L) { return L->r.on; }
#if TESS_KIT_USER
/* a pad of track tr struck at lane: its sample from the top (START, REVERSE), its pitch (TUNE and the kit's), level
 * (LEVEL, VEL against the hit's velocity), fade (DECAY, the kit's DECY); its choke group's other pads cut short */
static void kpad_hit(const track_t *t, uint32_t lane, uint32_t vel)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, l, start, nl, at = 0, len;
    kpad_t *p;
    const int16_t *d;
    kplay_t *k = &kplay[tr][lane];
    kpads_init();
    p = &kpad[tr][lane];
    nl = kpad_layers(p);                                 /* (samples 6: the layer this hit plays) */
    if (nl > 1u) {
        if (p->mode == KPAD_CYCLE) at = p->rr % nl, p->rr = (uint8_t)((at + 1u) % nl);
        else at = (vel > 127u ? 127u : vel) * nl / 128u;
    }
    d = at ? p->ly[at - 1u].data : p->data;
    len = at ? p->ly[at - 1u].len : p->len;
    float st = (float)p->tune + (float)(t->p[P_E1] - 64) * 12.0f / 64.0f + (float)drum_event_pitch;
    int32_t vlev = (int32_t)vel * 32767 / 127, g;
    if (p->choke)
        for (l = 0; l < DV_NLANE; l++)
            if (l != lane && kpad[tr][l].choke == p->choke && kplay[tr][l].on && !kplay[tr][l].cut)
                kplay[tr][l].cut = 64;
    start = (uint32_t)((uint64_t)len * p->start / 100u);
    k->d = d, k->len = len, k->rev = p->rev, k->frac = 0, k->cut = 0;
    k->pos = p->rev ? len - 1u - start : start;
    k->step = (uint32_t)(fm_exp2f(st / 12.0f) * 65536.0f);
    if (k->step < 1024u) k->step = 1024u;
    if (k->step > 65536u * 8u) k->step = 65536u * 8u;
    g = 32767 - (int32_t)(((int64_t)(32767 - vlev) * p->vel) / 127);   /* (VEL 0: every hit full; 127: as hit) */
    k->gain = (int32_t)(((int64_t)g * p->level) / 127);
    k->fade = 32767;
    if (p->decay >= 127u) {
        k->fk = 32767;
    } else {                                             /* (a time constant 5 ms .. 2.5 s, x0.25 .. x4 by DECY) */
        float tau = 0.005f * fm_exp2f((float)p->decay * 9.0f / 127.0f) * fm_exp2f((float)(t->p[P_E3] - 64) / 32.0f);
        k->fk = (int32_t)(32767.0f * fm_exp2f(-1.4427f / (tau * (float)FS)));
    }
    k->on = k->d && k->len > start;
}
/* the pad's samples into y (n of them, the 808's scale), a 4-point Hermite read when pitched; 0: it has ended */
static int kpad_render(uint32_t tr, uint32_t lane, int32_t *y, uint32_t n)
{
    kplay_t *k = &kplay[tr % NTRK][lane & (DV_NLANE - 1u)];
    uint32_t i;
    if (!k->on) return 0;
    for (i = 0; i < n; i++) {
        int32_t s;
        if (!k->on) { y[i] = 0; continue; }
        if (k->step == 65536u) {
            s = k->d[k->pos];
        } else {                                         /* (Hermite on x[-1..2], frac Q16) */
            int32_t d = k->rev ? -1 : 1, p0 = (int32_t)k->pos;
            int32_t xm = k->d[clamp(p0 - d, 0, (int32_t)k->len - 1)], x0 = k->d[p0];
            int32_t x1 = k->d[clamp(p0 + d, 0, (int32_t)k->len - 1)], x2 = k->d[clamp(p0 + 2 * d, 0, (int32_t)k->len - 1)];
            float f = (float)k->frac / 65536.0f, c1 = 0.5f * (float)(x1 - xm),
                  c2 = (float)xm - 2.5f * (float)x0 + 2.0f * (float)x1 - 0.5f * (float)x2,
                  c3 = 0.5f * (float)(x2 - xm) + 1.5f * (float)(x0 - x1);
            s = (int32_t)(((c3 * f + c2) * f + c1) * f + (float)x0);
        }
        s = (int32_t)(((int64_t)s * k->gain) >> 15);
        s = (int32_t)(((int64_t)s * k->fade) >> 15);
        if (k->cut) { s = s * k->cut / 64; if (--k->cut == 0) k->on = 0; }
        y[i] = s * 3 / 4;                                /* (a full-scale sample near the 808's hits) */
        k->fade = (int32_t)(((int64_t)k->fade * k->fk) >> 15);
        if (k->fade < 8) k->on = 0;
        k->frac += k->step;
        {
            uint32_t adv = k->frac >> 16;
            k->frac &= 0xFFFFu;
            if (k->rev) { if (adv > k->pos) k->on = 0; else k->pos -= adv; }
            else { k->pos += adv; if (k->pos >= k->len) k->on = 0; }
        }
    }
    return 1;
}
static int kpad_live(const track_t *t, uint32_t lane)
{
    return kplay[(uint32_t)(t - trk) % NTRK][lane & (DV_NLANE - 1u)].on;
}
#endif

static void drum_choke(drum_lane_t *K)                   /* a closed hat chokes the open one */
{
    drum_lane_t *o = &K[DV_HATO];
    if (o->r.on && o->r.ins == DR_OH)
        o->r.choke = 1;
}

/* the lane voice v plays, 0 when it plays none (any more) */
static drum_lane_t *drum_lane_of(track_t *t, const voice_t *v)
{
#if TESS_KIT_USER
    if ((t->p[P_E0] >= DK_909 && !drum_isuser(t)) || v->s[2] == DK_909 || v->s[2] == DK_SID) return 0;
#else
    if (t->p[P_E0] >= DK_909 || v->s[2] == DK_909 || (MELODEE_SID_KIT && v->s[2] == DK_SID)) return 0;
#endif
    drum_lane_t *K = drum_kit_of(t), *L;
    uint32_t i = (uint32_t)(v - t->v);
    if (!K || i >= NVOICE)
        return 0;
    L = &K[(uint32_t)v->s[0] & (DV_NLANE - 1u)];
    return L->owner == i + 1u ? L : 0;
}

/* Different GM pitches on a lane still share its one sounding voice. */
static voice_t *drum_reuse(track_t *t, uint32_t note)
{
    if(drum_issid(t)) return t->v[0].active ? &t->v[0] : 0;   /* (the chip's one voice) */
    if(drum_is909(t)) {
        drum909_part_t *k=drum909_of(t); uint32_t ins=drum909_ins(note), o=k?k->owner[ins]:0;
        return o && o<=NVOICE && t->v[o-1].active && t->v[o-1].s[2]==DK_909 ? &t->v[o-1]:0;
    }
    drum_lane_t *K = drum_kit_of(t);
    uint32_t lane = drum_lane(note), owner = K ? K[lane].owner : 0;
    voice_t *v;
    if (!owner || owner > NVOICE)
        return 0;
    v = &t->v[owner - 1u];
    return v->active && (uint32_t)v->s[0] == lane ? v : 0;
}

/* lanes hit since the UI last looked, a bit per lane (drum_lane) and track: Stage flashes their names (ui_stage.c) */
static volatile uint8_t drum_flash[NTRK];
#define DRUM_FRESH 65536                                 /* v->s[7] of a hit not heard yet (voice.c voice_fresh) */
static void drum_note_on(track_t *t, voice_t *v)
{
    drum_flash[(uint32_t)(t - trk) % NTRK] |= (uint8_t)(1u << drum_lane(v->note));
    v->s[7]=DRUM_FRESH;                                  /* (its loudness: fresh, full, until it has played a block) */
    v->s[3]=(int32_t)drum_event_length; v->s[4]=drum_event_pitch; v->s[5]=drum_event_length!=0;
    if(drum_issid(t)) {                                  /* the hit's own length: its SID voice's gate */
        v->s[2]=DK_SID; v->s[5]=0; v->env_out=32767; dsk_hit(t,v->note,v->vel); return;
    }
    if(drum_is909(t)) {
        drum909_part_t *k=drum909_of(t); if(!k)return;
        uint32_t ins=drum909_ins(v->note), o=(uint32_t)(v-t->v)+1;
        for(uint32_t j=0;j<D9_NUM;j++)if(k->owner[j]==o)k->owner[j]=0;
        k->owner[ins]=(uint8_t)o; v->s[0]=drum_lane(v->note); v->s[1]=(int32_t)ins; v->s[2]=DK_909;
        drum909_values(t,k,ins,drum_event_pitch,v->vel); v->env_out=32767; return;
    }
    v->s[2]=DK_808;
    drum_lane_t *K = drum_kit_of(t), *L;
    uint32_t i = (uint32_t)(v - t->v), role, lane;
    int32_t st;
    if (!K || i >= NVOICE)
        return;
    role = drum_gm(t->p, v->note, &st);
    lane = DV_TYPE_LANE[role];
    L = &K[(uint32_t)v->s[0] & (DV_NLANE - 1u)];
    if (L->owner == i + 1u)                              /* this voice played another lane: it stops there */
        L->owner = 0;
    L = &K[lane];
    L->st = (int8_t)st;
    L->owner = (uint8_t)(i + 1u);                        /* (its last voice, if another, ends: drum_amp) */
    v->s[0] = (int32_t)lane;
    L->role = (uint8_t)role;
#if TESS_KIT_USER
    if (drum_isuser(t)) {                                /* a pad with a sample plays it; EMPTY: the 808's lane */
        uint32_t tr = (uint32_t)(t - trk) % NTRK;
        kpads_init();
        kplay[tr][lane].on = 0;
        if (kpad[tr][lane].data && kpad[tr][lane].len) {
            L->r.on = 0;
            kpad_hit(t, lane, v->vel);
            v->env_out = 32767;
            return;
        }
    }
#endif
    uint32_t ins = dr8_ins(v->note, role);
    L->sound=(uint8_t)drum_sound_of(t,v->note);
    int16_t local[P_COUNT];drum808_values(t,L->sound,local);
    L->r.decay=drum_patch[t-trk].c[L->sound][1];
    L->r.pitch=(drum_patch[t-trk].c[L->sound][0]+drum_event_pitch)*16;
    if (ins >= DR_LT && ins <= DR_HT) {                  /* the toms: two keys each (41 / 43, 45 / 47, 48 / 50), */
        static const uint8_t TOM_KEY[3] = {41, 45, 48};  /* the upper one the GM steps higher: six pitches, rising */
        int32_t s0;
        drum_gm(t->p, TOM_KEY[ins - DR_LT], &s0);
        L->r.pitch += (st - s0) * 16;
    }
    dr8_hit(&L->r, ins, v->vel, local);
    v->env_out = mulq15(127 * 258, dr8_level(v->vel, t->p[P_E5]));
    if (lane == DV_HATC && ins == DR_CH)
        drum_choke(K);
}

/* the voice's amplitude: the hit, not the ADSR (which still runs, held at full so a release never ends
 * it). A voice that plays no lane any more, or whose drum has rung out, ends here. The 808's hits have their
 * velocity in their trigger level: the voice's own (voice.c: x velocity) taken out again, ACC's put in */
static int32_t drum_amp(track_t *t, voice_t *v, int32_t adsr)
{
    if(MELODEE_SID_KIT && (v->s[2]==DK_SID || drum_issid(t))) {               /* the chip: on while any of it sounds */
        if(v->s[2]==DK_SID && drum_issid(t) && dsk_tick(t)) { v->env=1<<24; return 32767*127/(v->vel?v->vel:1); }
        v->active=v->gate=v->stage=0; v->env=0; return 0;
    }
    if(v->s[5] && v->s[3]<=0){v->active=v->gate=v->stage=0;v->env=0;return 0;}
    if(drum_is909(t) && v->s[2]==DK_909) {
        drum909_part_t *k=drum909_of(t); uint32_t ins=(uint32_t)v->s[1];
        if(k && ins<D9_NUM && k->owner[ins]==(uint32_t)(v-t->v)+1 && drum909_live(k,ins)) { v->env=1<<24; return 32767*127/(v->vel?v->vel:1); }
        v->active=v->gate=v->stage=0; v->env=0; return 0;
    }
    const drum_lane_t *L = drum_lane_of(t, v);
    (void)adsr;
    if (!v->active)                                      /* (taken for another part: env_tick ended it) */
        return 0;
#if TESS_KIT_USER
    if (L && drum_isuser(t) && kpad_live(t, (uint32_t)v->s[0])) {   /* (a pad's sample: its own level) */
        v->env = 1 << 24;
        return 32767 * 127 / (v->vel ? v->vel : 1);
    }
#endif
    if (!L || !drum_live(L)) {
        v->active = v->gate = 0;
        v->stage = 0;
        v->env = 0;
        return 0;
    }
    v->env = 1 << 24;
    return (int32_t)(((int64_t)(32767 * 127 / (v->vel ? v->vel : 1)) * dr8_level(v->vel, t->p[P_E5])) >> 15);
}

/* Optional processing has bounded helpers; the neutral output loop stays small. */
static __attribute__((noinline)) int drum_source(track_t *t,voice_t *v,drum_lane_t *L,int32_t *y,uint32_t n,dr_scratch_t *scratch,const int16_t *p)
{
    uint32_t i;
    if(p[P_E0]==DK_909) {
        drum909_part_t *k=drum909_of(t); if(!k || !k->nz)return 0;
        float f[CTL]={0}; drum909_render_voice(&k->d,v->s[1],k->nz,f,(int)n);
        for(i=0;i<n;i++)y[i]=(int32_t)(fm_clampf(f[i],-2.0f,2.0f)*12000.0f);
    }
#if TESS_KIT_USER
    else if(p[P_E0]==DK_USER && kpad_live(t,(uint32_t)v->s[0])) return kpad_render((uint32_t)(t-trk),(uint32_t)v->s[0],y,n);
#endif
    else {int16_t local[P_COUNT];for(uint32_t k=0;k<8u;k++)local[P_E0+k]=p[P_E0+k];const int8_t *c=drum_patch[t-trk].c[L->sound];
        local[P_E3]=(int16_t)clamp(local[P_E3]+c[1],0,127);
        if(L->sound==D9_SD)local[P_E4]=(int16_t)clamp(local[P_E4]+c[2],0,127);dr8_run_into(&L->r,local,y,n,scratch);}
    return 1;
}
static __attribute__((noinline)) void drum_limit(voice_t *v,int32_t *y,uint32_t n)
{
    uint32_t i;
    if(v->s[5]){
        uint32_t left=(uint32_t)v->s[3];
        for(i=0;i<n;i++)y[i]=i>=left?0:left-i<64u?y[i]*(int32_t)(left-i)/64:y[i];
        v->s[3]=left>n?(int32_t)(left-n):0;
    }
}
static __attribute__((noinline)) void drum_color(drum_lane_t *L,int32_t value,int32_t *y,uint32_t n)
{
    int32_t k=dr_lp1(dr_exp(4000u,value,24));
    for(uint32_t i=0;i<n;i++){L->r.color+=(int32_t)(((int64_t)(y[i]-L->r.color)*k)>>14);y[i]=value<0?L->r.color:y[i]+((y[i]-L->r.color)*value>>6);}
}
static void drum_render_into(track_t *t,voice_t *v,int32_t *out,uint32_t n,const vmod_t *m,dr_scratch_t *scratch,const int16_t *p)
{
#if MELODEE_SID_KIT
    if (p[P_E0] == DK_SID) {
        if (v->s[2] == DK_SID)
            dsk_render(t, out, n > CTL ? CTL : n, m, p);
        return;
    }
#endif
    drum_lane_t *L = drum_lane_of(t, v);
    int32_t y[CTL], drv = p[P_E7], g = 0, mk = 0;
    uint32_t i;
    if (!L && !drum_is909(t))
        return;
    if (n > CTL)
        n = CTL;
    if(!drum_source(t,v,L,y,n,scratch,p))return;
    if(v->s[5])drum_limit(v,y,n);
    if (drv > 0) {                                       /* DRV: x1..x4 into the soft clip, the level kept (Q12) */
        g = 4096 + drv * 3 * 4096 / 127;
        mk = (int32_t)((19661u << 15) / (uint32_t)softclip((19661 * g) >> 12));
    }
    uint32_t sound=drum_is909(t)?(uint32_t)v->s[1]:L->sound;
    const int8_t *c=drum_patch[t-trk].c[sound];
#if TESS_KIT_USER
    if(!drum_is909(t) && sound!=D9_SD && c[2] && !(drum_isuser(t) && kpad_live(t,(uint32_t)v->s[0])))drum_color(L,c[2],y,n);
#else
    if(!drum_is909(t) && sound!=D9_SD && c[2])drum_color(L,c[2],y,n);
#endif
    int32_t lv = clamp(p[P_LN0 + ((uint32_t)v->s[0] & (DV_NLANE - 1u))], 0, 127)*(127-c[3])/127;
    /* Fold lane gain into the block's amplitude ramp: no extra per-sample multiply. */
    vmod_t lane_mod;
    if (lv != 127) {
        int32_t lane_gain = lv * lv * 32767 / (127 * 127);
        lane_mod = *m;
        lane_mod.amp0 = mulq15(m->amp0, lane_gain);
        lane_mod.amp1 = mulq15(m->amp1, lane_gain);
        m = &lane_mod;
    }
    int32_t pk = 0;
    for (i = 0; i < n; i++) {                            /* x1.25 and the knee below, in 32 bits */
        int32_t s = y[i];
        if (g)
            s = (softclip((s * g) >> 12) * mk) >> 15;
        s = voice_amp(soft_knee(s + (s >> 2), 24000), m, i);
        out[i] += s << 1;
        pk |= s < 0 ? -s : s;                            /* (a bound of the peak: the OR's top bit is the peak's) */
    }
    v->s[7] = pk;                                        /* the voice's loudness this block, for the shedder (audio.c) */
}

static void drum_render(track_t *t,voice_t *v,int32_t *out,uint32_t n,const vmod_t *m)
{ drum_render_into(t,v,out,n,m,&dr_scratch,t->p); }

/* the GM drum map, the first C (key 7) is the kick (C2, 36) */
static int32_t drum_keys(const track_t *t, uint32_t k)
{
    (void)t;
    return clamp(29 + 12 * song.octave + (int32_t)k, 0, 127);
}

/* {KIT, TUNE, TONE, DECY, SNAP, ACC, KICK, DRV} (SID: DIGI, RES); every kit suggests the BEAT pattern (GM notes) */
static const preset_t DRUM_PRESETS[] = {
    {"808 KIT", {DK_808, 64, 64, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0},
    {"909 KIT", {DK_909, 64, 64, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0},
#if MELODEE_SID_KIT
    {"SID KIT", {DK_SID, 64, 80, 64, 64, 100, 0, 0}, {0, 100, 127, 100}, 0, 0},    /* every drum on the SID */
    {"SID DIGI", {DK_SID, 64, 80, 64, 64, 100, 1, 0}, {0, 100, 127, 100}, 0, 0},   /* kick, snare on $D418 */
#endif
};
#if MELODEE_SID_KIT
/* KIT SID: KICK is DIGI (KICK and SNARE on $D418), DRV the filter's resonance */
static const char *const N_DRUM_DIGI[] = {"OFF", "ON"};
static const param_desc_t DRUM_SID_DIGI = {"DIGI", F_ENUM, 0, 1, 0, N_DRUM_DIGI, 0};
static const param_desc_t DRUM_SID_RES = {"RES", F_PCT, 0, 127, 0, 0, 0};
static const param_desc_t *drum_desc(const track_t *t, uint32_t k)
{
    return !drum_issid(t) ? 0 : k == 6u ? &DRUM_SID_DIGI : k == 7u ? &DRUM_SID_RES : 0;
}
#else
static const param_desc_t *drum_desc(const track_t *t, uint32_t k) { (void)t; (void)k; return 0; }
#endif
#if MELODEE_SID_KIT
static uint32_t drum_cap(const track_t *t) { return drum_issid(t) ? 1u : DV_NLANE; }
#endif

static const engine_t ENG_DRUM = {
    .name = "DRUM",
    .page_title = {"KIT", "HIT"},
    .edit = {
        {"KIT", F_ENUM, DK_808, TESS_KIT_USER ? DK_USER : MELODEE_SID_KIT ? DK_SID : DK_909, DK_808, N_DRUM_KIT, 0},
        {"TUNE", F_PCT, 0, 127, 64, 0, 0},
        {"TONE", F_PCT, 0, 127, 64, 0, 0},
        {"DECY", F_PCT, 0, 127, 64, 0, 0},
        {"SNAP", F_PCT, 0, 127, 64, 0, 0},
        {"ACC", F_PCT, 0, 127, 100, 0, 0},
        {"KICK", F_ENUM, 0, 1, 0, N_DRUM_KICK, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = DRUM_PRESETS,
    .npresets = NELEM(DRUM_PRESETS),
#if TESSERA_MIDI_ONLY
    .note_on = midi_only_note_on,
    .render = midi_only_render,
#else
    .note_on = drum_note_on,
    .render = drum_render,
    .amp = drum_amp,
    .block = drum_block,
#endif
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = DV_NLANE,
#if MELODEE_SID_KIT
    .cap = drum_cap,
    .desc = drum_desc,
#endif
    .oneshot = 1,
    .keys = drum_keys,
};
