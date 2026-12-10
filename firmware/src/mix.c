/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Engine output -> optional stereo insert -> track level -> master.
 * The bypass retains the original level/pan/spread path exactly. */
#include "fx.c"
static int32_t part_storage[CTL],mix_l[CTL],mix_r[CTL];
static int32_t *part_buf=part_storage;
static uint8_t fx_send_on;
static uint32_t fx_extra_gain[FX_SLOTS-1u];
static __attribute__((noinline,section(".audio_text"),aligned(16))) void mix_extra_sends(uint32_t n)
{
    for(uint32_t i=0;i<n;i++){
        int32_t l=mix_l[i]-fx_bus_sum_l[i],r=mix_r[i]-fx_bus_sum_r[i];
        for(uint32_t slot=0;slot<FX_SLOTS-1u;slot++)if(fx_extra_gain[slot]){
            fx_send_extra_l[slot][i]+=fx_scale(l,fx_extra_gain[slot]);fx_send_extra_r[slot][i]+=fx_scale(r,fx_extra_gain[slot]);
        }
    }
}
static inline __attribute__((always_inline)) void mix_add(int32_t l,int32_t r,uint32_t i,uint32_t send)
{
    mix_l[i]+=l;mix_r[i]+=r;if(send){fx_send_l[i]+=fx_scale(l,send);fx_send_r[i]+=fx_scale(r,send);}
}
static volatile uint32_t kb_mask, kb_layer;
static volatile uint8_t kb_lock;
#define LIM_T 18000
static int32_t lim_env = LIM_T;
static int32_t dc_l, dc_r, dce_l, dce_r;
static inline __attribute__((always_inline)) int32_t output_clip(int32_t x)
{
    int32_t a = x < 0 ? -x : x, i = a >> 8, y;
    if (i >= 256) y = TANH_Q15[256];
    else y = TANH_Q15[i] + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 255)) >> 8);
    return x < 0 ? -y : y;
}

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (A rounded step of (x - dc) / 4096 would stop moving at |x - dc| < 2048 and leave an offset of up
 * to +-31 at the output after silence.) */
static inline __attribute__((always_inline)) int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = x * 64 - *dc + *err, d = e >> 12;
    *err = e - d * 4096;
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static __attribute__((noinline,section(".dsp_text"))) void master_out(int32_t *l, int32_t *r)
{
    int32_t al, ar, a;
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    
    al = *l < 0 ? -*l : *l;
    ar = *r < 0 ? -*r : *r;
    a = al > ar ? al : ar;
    if (a > lim_env)
        lim_env += (a - lim_env) >> 2;
    else if (lim_env > LIM_T)
        lim_env -= ((lim_env - LIM_T) >> 12) + 1;
    if (lim_env > LIM_T) {
        int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)lim_env);   /* < 32768 */
        *l = ((*l >> 4) * g) >> 11;                      /* >> 4 first: |l| may be far above Q15 */
        *r = ((*r >> 4) * g) >> 11;
    }
    *l = output_clip(*l);
    *r = output_clip(*r);
}

/* length of one division (N_DIV order) in samples at the song tempo */
static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};    /* original IDs stay fixed; slow rates append */
static uint8_t midi_sync_active;                 /* armed by an incoming Start/Continue/Stop, never a clock pulse */
static uint32_t midi_beat_samples;                    /* zero until an external clock has a measured tempo */
static volatile uint16_t seq_tempo_q12 = 4096;   /* a TEMPO mod's factor on CLK INT, 4096 = 1 (cord.c cord_tempo_tick) */
/* a beat in samples at the tempo set: an external clock's, or BPM (the planner's piece, which a TEMPO mod leaves) */
static uint32_t beat_samples_set(void)
{
    return midi_sync_active && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / (uint32_t)song.g[G_BPM];
}
/* ... and at the tempo playing: a TEMPO mod's too, on CLK INT */
static uint32_t beat_samples(void)
{
    if ((midi_sync_active && midi_beat_samples) || seq_tempo_q12 == 4096u)
        return beat_samples_set();
    return beat_samples_set() * 4096u / seq_tempo_q12;   /* (32 bits: at 40 BPM 66150 x 4096; the device has no 64-bit /) */
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter / DIV_DEN[div % 6u];
}

/* The sequencer runs on musical units on every clock (Melodee 1.6.1, 2f9b694), so tracks, recordings, ARPs, synced
 * LFOs and CLOCK OUT cannot slide against each other: 24 clocks/beat and every division divide exactly. A tempo only
 * sets how fast units pass (int_clock_units, or an external clock's pulses) and the display; it never moves an already
 * recorded step. (Before, CLK INT counted samples, each division's length rounded down: a 1/16 track drifted ~27 ms
 * in five minutes against the clock out, and the ARP restarted its count at each note.) */
#define MIDI_BEAT_UNITS 24576u
static uint32_t seq_beat_samples(void)
{
    return MIDI_BEAT_UNITS;
}
/* CLK INT: audio samples to units at exactly the BPM, the remainder carried (seq_start clears both). A TEMPO mod's
 * factor (Q12) first stretches the samples, its 1/4096ths of a sample carried too; all in 32 bits (the device's libgcc
 * has no 64-bit / or %) */
static uint32_t int_clock_rem, int_clock_frac;
#ifdef TESS_HOST_CLOCK
/* The plugin only (platform/plugin/tess_core.c; never defined for the FM-1): while a DAW plays, its beat position
 * gives CLK INT's units, so Tessera stays locked to the DAW's tempo, fractions and changes included */
static uint8_t tess_host_clock;
static uint32_t tess_host_units(uint32_t n);
#endif
static uint32_t int_clock_units(uint32_t n)
{
#ifdef TESS_HOST_CLOCK
    if (tess_host_clock)
        return tess_host_units(n);
#endif
    uint32_t per = (uint32_t)FS * 60u, units = 0;
    if (seq_tempo_q12 != 4096u) {
        uint32_t q = n * seq_tempo_q12 + int_clock_frac;
        int_clock_frac = q & 4095u;
        n = q >> 12;
    }
    while (n) {
        uint32_t chunk = n < CTL ? n : CTL, ticks = chunk * MIDI_BEAT_UNITS * (uint32_t)song.g[G_BPM] + int_clock_rem;
        int_clock_rem = ticks % per;
        units += ticks / per;
        n -= chunk;
    }
    return units;
}
/* a real-time length (samples) in the sequencer's units at the tempo playing: for timings set in ms or seconds */
static uint32_t seq_units_of(uint32_t samples)
{
    uint32_t beat = beat_samples();
    return beat ? (uint32_t)((uint64_t)samples * MIDI_BEAT_UNITS / beat) : samples;
}
static uint32_t seq_div_samples(uint32_t div)
{
    uint32_t quarter = seq_beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter / DIV_DEN[div % 6u];
}


static void events_block(uint32_t n);
#if MELODEE_USB_AUDIO
static int ua_capture_active(void);
#ifdef TESS_PLUGIN_IO
static uint8_t tess_plugin_stems;                   /* the plugin only (platform/plugin): its per-track outputs */
#endif
static uint8_t track_capture_on, master_capture_on;   /* track_capture holds the stems, or the stereo mix (L, R a frame) */
static int32_t track_capture[CTL * NTRK];
/* USB stereo recording before MASTER (upstream 1d02852): Tessera's MASTER sits before the limiter, so the recording
 * takes its own copy of the mix at a fixed MASTER (the default, 0.5) through its own DC blocker and limiter. */
#define CAP_MASTER_Q12 2048
static int32_t cap_lim = LIM_T, cap_dc[4];
static inline __attribute__((always_inline)) void cap_out(int32_t *l, int32_t *r)   /* (master_out's twin) */
{
    int32_t a, al, ar;
    *l = dc_block(*l, &cap_dc[0], &cap_dc[1]);
    *r = dc_block(*r, &cap_dc[2], &cap_dc[3]);
    al = *l < 0 ? -*l : *l;
    ar = *r < 0 ? -*r : *r;
    a = al > ar ? al : ar;
    if (a > cap_lim)
        cap_lim += (a - cap_lim) >> 2;
    else if (cap_lim > LIM_T)
        cap_lim -= ((cap_lim - LIM_T) >> 12) + 1;
    if (cap_lim > LIM_T) {
        int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)cap_lim);
        *l = ((*l >> 4) * g) >> 11;
        *r = ((*r >> 4) * g) >> 11;
    }
    *l = output_clip(*l);
    *r = output_clip(*r);
}
#endif

typedef struct {
    int16_t level, pan;
    uint8_t valid;
    int32_t lvl, gl, gr;
} mix_cache_t;
static mix_cache_t mix_cache[NTRK];
static __attribute__((noinline)) void mix_cache_update(const track_t *t, mix_cache_t *mc)
{
    mc->level=t->p[P_LEVEL];mc->pan=t->p[P_PAN];mc->valid=1;
    mc->lvl=LEVEL_Q12[mc->level & 127];
    mc->gl=4096-(mc->pan>0?mc->pan*64:0);mc->gr=4096+(mc->pan<0?mc->pan*64:0);
}
static __attribute__((noinline)) void mix_spread(track_t *t, int32_t *b, uint32_t n)
{
    uint32_t send=fx_send_on?fx_send_gain(t):0u;
    int32_t *d=spread_buf;
    int32_t lvl=LEVEL_Q12[t->p[P_LEVEL] & 127],pan=t->p[P_PAN],s=(t->p[P_SPRD]+1)>>1;
    int32_t pa=clamp(pan-s,-64,63),pb=clamp(pan+s,-64,63);
    int32_t gla=4096-(pa>0?pa*64:0),gra=4096+(pa<0?pa*64:0);
    int32_t glb=4096-(pb>0?pb*64:0),grb=4096+(pb<0?pb*64:0);
    int32_t glm=(gla+glb)>>1,grm=(gra+grb)>>1,gld=(gla-glb)>>1,grd=(gra-grb)>>1,pk=t->peak;
    for(uint32_t i=0;i<n;i++){
        int32_t x=clamp(((clamp(b[i],-884000,884000)>>2)*lvl)>>10,-524287,524287);
        int32_t y=clamp(((clamp((d[i]<<1)-b[i],-884000,884000)>>2)*lvl)>>10,-524287,524287);
        int32_t a=x<0?-x:x;
#if MELODEE_USB_AUDIO
        if(track_capture_on)track_capture[i*NTRK+(uint32_t)(t-trk)]=x;
#endif
        if(a>pk)pk=a;
        mix_add(((x*glm)>>12)+((y*gld)>>12),((x*grm)>>12)+((y*grd)>>12),i,send);
    }
    t->peak=pk;
}
static inline __attribute__((always_inline)) int32_t mix_clamp(int32_t x,int32_t lo,int32_t hi)
{ return x<lo?lo:x>hi?hi:x; }
static __attribute__((noinline,section(".dsp_text"))) void mix_mono_samples(track_t *t,int32_t *b,uint32_t n,const mix_cache_t *mc)
{
    uint32_t ti=(uint32_t)(t-trk);
    uint32_t send=fx_send_on?fx_send_gain(t):0u;
    int32_t lvl=mc->lvl,gl=mc->gl,gr=mc->gr,pk=t->peak;
    for(uint32_t i=0;i<n;i++){
        int32_t x=mix_clamp(((mix_clamp(b[i],-884000,884000)>>2)*lvl)>>10,-524287,524287),a=x<0?-x:x;
#if MELODEE_USB_AUDIO
        if(track_capture_on)track_capture[i*NTRK+ti]=x;
#endif
        if(a>pk)pk=a;
        mix_add((x*gl)>>12,(x*gr)>>12,i,send);
    }
    t->peak=pk;
}
#if CORE_TRACKS > 4
static int32_t solo_gain[NPART]={32768,32768,32768,32768,32768,32768,32768,32768};
#else
static int32_t solo_gain[NPART]={32768,32768,32768,32768};
#endif
#if CORE_TRACKS > 4   /* (8 tracks: 5..8 start in as 1..4 do; a 0 left them silent until ENTRIES ran) */
static int32_t entry_gain[NPART]={32768,32768,32768,32768,32768,32768,32768,32768};
#else
static int32_t entry_gain[NPART]={32768,32768,32768,32768};   /* Tessera: Entries' level of each track (entries.c) */
#endif
/* the gain MUTE, SOLO and Entries set (SOLO: heard whatever Entries says); inline: .dsp_text calls it from RAM */
#if TESS_KIT_FROM
static inline __attribute__((always_inline)) int32_t mix_to(const track_t *t,uint32_t ti)
{
    uint32_t lend=kit_lend(ti);                        /* (KIT FROM: a kit lent to other tracks plays their hits too; its
                                                        * own MUTE, SOLO and ENTRIES stop its own as they start) */
    if(lend)return !track_solo||((track_solo>>ti)&1u)||(track_solo&lend)?32768:0;
    return t->p[P_MUTE]?0:!track_solo?entry_gain[ti]:((track_solo>>ti)&1u)?32768:0;
}
#else
static inline __attribute__((always_inline)) int32_t mix_to(const track_t *t,uint32_t ti)
{ return t->p[P_MUTE]?0:!track_solo?entry_gain[ti]:((track_solo>>ti)&1u)?32768:0; }
#endif
/* A part no one can hear (LEVEL 0 as the cords leave it, or faded out by MUTE, SOLO or Entries) for MIX_QUIET blocks
 * (~46 ms: not a cord's or a fade's passing zero) renders nothing and its insert effects rest: on a busy project the
 * time goes to the parts that sound (#586). Its sequencer, LFO and FOLLOW leads go on; a part whose ENV a cord reads
 * always renders. Heard again: its effects start clean and MUTE's ramp fades it in. */
#define MIX_QUIET 64u
static uint8_t mix_quiet[NPART];
static int mix_unheard(const track_t *t)
{
    uint32_t ti=(uint32_t)(t-trk);
    if((!(t->p[P_LEVEL]&127) || (!solo_gain[ti] && !mix_to(t,ti))) && !((cord_envsrc>>ti)&1u)){
        if(mix_quiet[ti]==MIX_QUIET)return 1;
        mix_quiet[ti]++;return 0;
    }
    if(mix_quiet[ti]==MIX_QUIET)for(uint32_t slot=0;slot<FX_SLOTS;slot++)fx_state[ti*FX_SLOTS+slot].epoch=fx_epoch-1u;
    mix_quiet[ti]=0;return 0;
}
static void mix_solo(track_t *t,int32_t *b,uint32_t n)
{
    uint32_t ti=(uint32_t)(t-trk);
    /* muted: the notes still sounding go too, not only the new ones (voice.c), as an insert FX's do (upstream 8d29d95) */
    int32_t from=solo_gain[ti],to=mix_to(t,ti);
    if(from==32768 && to==32768)return;
    for(uint32_t i=0;i<n;i++){
        from += clamp(to-from,-256,256); /* 128 samples, the same ramp for GLO solo and MUTE */
        b[i]=mulq16(b[i],(uint32_t)from<<1);
        if(spread_on)spread_buf[i]=mulq16(spread_buf[i],(uint32_t)from<<1);
    }
    solo_gain[ti]=from;
}
static __attribute__((noinline,section(".dsp_text"))) void mix_fx_samples(track_t *t,uint32_t n)
{
    uint32_t ti=(uint32_t)(t-trk);int32_t lvl=LEVEL_Q12[t->p[P_LEVEL]&127],pk=t->peak;
    uint32_t send=fx_send_on?fx_send_gain(t):0u;
    int32_t gain=solo_gain[ti],to=mix_to(t,ti);
    for(uint32_t i=0;i<n;i++){
        gain+=mix_clamp(to-gain,-256,256);
        int32_t l=fx_scale(fx_left[i],(uint32_t)gain*2u),r=fx_scale(fx_right[i],(uint32_t)gain*2u);
        l=mix_clamp(fx_div_pow2((l>>2)*lvl,10),-524287,524287);r=mix_clamp(fx_div_pow2((r>>2)*lvl,10),-524287,524287);
        mix_add(l,r,i,send);int32_t a=l<0?-l:l,c=r<0?-r:r;if(c>a)a=c;if(a>pk)pk=a;
#if MELODEE_USB_AUDIO
        if(track_capture_on)track_capture[i*NTRK+ti]=fx_div_pow2(l+r,1);
#endif
    }
    solo_gain[ti]=gain;t->peak=pk;
}
#if MELODEE_BATCH_AUDIO && !MELODEE_LEGACY_EXTRAS
static int32_t batch_pcm[NPART][CTL],batch_spread[NPART][CTL];
static uint32_t batch_rendered[NPART];static uint8_t batch_spread_on[NPART],batch_unheard[NPART],batch_ready;
static __typeof__(mod) batch_mod[NPART];
static int16_t batch_params[NPART][P_COUNT];
static __attribute__((noinline)) void mix_prepare_batch(uint32_t n)
{
    audio_batch_active=1;
    for(uint32_t p=0;p<NPART;p++){
        track_t *t=&trk[p];mod_begin(t);batch_mod[p]=mod;memcpy(batch_params[p],t->p,sizeof t->p);
        spread_on=t->p[P_SPRD]>0 && (trk_vmode(t)==V_POLY || trk_vmode(t)==V_UNISON);
        batch_spread_on[p]=spread_on;spread_buf=batch_spread[p];
        batch_unheard[p]=(uint8_t)mix_unheard(t);
        batch_rendered[p]=batch_unheard[p]?track_render_unheard(t,batch_pcm[p],n):track_render_audio(t,batch_pcm[p],n,0);
        if(mod.on)mod_end(t);
    }
    audio_batch_flush();audio_batch_active=0;batch_ready=1;
}
#endif
#if TESS_INPUT
static void cord_in_block(uint32_t n);                  /* cord.c: FX > INPUT */
static int cord_in_add(const track_t *t,int32_t *b,int32_t *spread,uint32_t n,int rendered);
#endif
static __attribute__((noinline)) void mix_part(track_t *t,uint32_t n)
{
    uint32_t extra=0;
    int rendered,unheard;
#if MELODEE_BATCH_AUDIO && !MELODEE_LEGACY_EXTRAS
    if(batch_ready){
        uint32_t p=(uint32_t)(t-trk);mod=batch_mod[p];
        part_buf=batch_pcm[p];
        if(mod.on)for(uint32_t k=0;k<mod.nk;k++)t->p[mod.kid[k]]=batch_params[p][mod.kid[k]];
        spread_on=batch_spread_on[p];spread_buf=batch_spread[p];rendered=(int)batch_rendered[p];unheard=batch_unheard[p];
        if(rendered){
            if(spread_on)spread_sum(part_buf);
            const engine_t *e=ENGINES[t->engine];if(e->post)e->post(t,part_buf,n,(uint32_t)rendered);
        }
    }else
#endif
    {
        part_buf=part_storage;spread_buf=spread_storage;mod_begin(t);
        spread_on=t->p[P_SPRD]>0 && (trk_vmode(t)==V_POLY || trk_vmode(t)==V_UNISON);
        unheard=mix_unheard(t);
        rendered=(int)(unheard?track_render_unheard(t,part_buf,n):track_render_audio(t,part_buf,n,0));
    }
    /* SEND 2 / 3 as the mods move them (after mod_begin). Reuse the return workspace until the worker starts. The
     * difference is this track's exact post-fader/pan/solo contribution; CHAIN's sample loops stay unchanged and
     * zero extra sends need no extra mixing pass. */
    if(fx_send_on && fx_bus_separate)for(uint32_t slot=0;slot<FX_SLOTS-1u;slot++){
        uint32_t amount=(uint32_t)t->p[P_FXSEND2+slot];
#if TESS_DUB
        if(((dub_throw|DUB_FL_THROW)>>(uint32_t)(t-trk)&1u) && (dub_slots>>(slot+1u)&1u))amount=127u;   /* (THROW,
                                                                     * FLOURISH's ECHO: fx.c dub_slots) */
#endif
        fx_extra_gain[slot]=(amount+(amount==127u))*512u;extra|=amount;
    }
    if(extra){memcpy(fx_bus_sum_l,mix_l,n*sizeof *mix_l);memcpy(fx_bus_sum_r,mix_r,n*sizeof *mix_r);}
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    if(fx_profile_control>>30u && fx_profile_track((uint32_t)(t-trk))){for(uint32_t i=0;i<n;i++)part_buf[i]=((i&8u)?-8000:8000)+(int32_t)i*97;rendered=1;unheard=0;spread_on=0;}
#endif
#if TESS_INPUT
    if(!unheard && cord_in_add(t,part_buf,spread_on?spread_buf:0,n,rendered) && !rendered)rendered=1;   /* (FX > INPUT) */
#endif
    AP_START(mix_start);
    if(!unheard && (rendered || fx_active(t))){
        if(!rendered){memset(part_buf,0,n*sizeof *part_buf);if(spread_on)memset(spread_buf,0,n*sizeof *spread_buf);}
        AP_START(fx_start);int wet=fx_process(t,part_buf,n);AP_END(AP_FX,fx_start);
        if(wet){
            void (*volatile run)(track_t *,uint32_t)=mix_fx_samples;run(t,n);
        }else{
            mix_solo(t,part_buf,n);
            if(spread_on)mix_spread(t,part_buf,n);
            else{
            mix_cache_t *mc=&mix_cache[(uint32_t)(t-trk)];
            if(!mc->valid || mc->level!=t->p[P_LEVEL] || mc->pan!=t->p[P_PAN])mix_cache_update(t,mc);
            void (*volatile mix)(track_t *,int32_t *,uint32_t,const mix_cache_t *)=mix_mono_samples;
            mix(t,part_buf,n,mc);
            }
        }
    }
    AP_END(AP_MIX,mix_start);
    if(mod.on)mod_end(t);
    if(extra){void (*volatile run)(uint32_t)=mix_extra_sends;run(n);}
}
/* silence settled: no wet return, no ramp, the DC blockers at 0 (their remainders 0..4095 leave a 0 input at 0) and
 * the limiter at rest. master_out then gives 0 for a 0 input and keeps its state, so a silent block is zeros: a third
 * of the FM-1's idle work (host profile 2026-11-28) */
static inline __attribute__((always_inline)) int master_silent(uint32_t n)   /* (inlined: master_samples is in RAM) */
{
    if(fx_bus_result||fx_bus_mix!=fx_bus_target||dc_l||dc_r||lim_env>LIM_T)return 0;
#if MELODEE_USB_AUDIO
    if(master_capture_on)return 0;
#endif
    for(uint32_t i=0;i<n;i++)if(mix_l[i]|mix_r[i])return 0;
    return 1;
}
static __attribute__((noinline,section(".dsp_text"))) void master_samples(int32_t *out,uint32_t n)
{
    int32_t gain=fx_bus_mix,target=fx_bus_target;
    if(master_silent(n)){for(uint32_t i=0;i<2u*n;i++)out[i]=0;return;}   /* (no memset: out of branch range) */
    for(uint32_t i=0;i<n;i++){
        if(gain!=target)gain+=mix_clamp(target-gain,-128,128);
        int32_t l=mix_l[i],r=mix_r[i];
        if(fx_bus_result){uint32_t ret=(uint32_t)gain*2u;int32_t wl=fx_scale(fx_left[i],ret)>>2,wr=fx_scale(fx_right[i],ret)>>2;
            l+=(wl*(int32_t)song.master_q12)>>10;
            r+=(wr*(int32_t)song.master_q12)>>10;
#if MELODEE_USB_AUDIO
            if(master_capture_on){track_capture[2u*i]+=(wl*CAP_MASTER_Q12)>>10;track_capture[2u*i+1u]+=(wr*CAP_MASTER_Q12)>>10;}
#endif
        }
        master_out(&l,&r);out[2u*i]=l;out[2u*i+1u]=r;
#if MELODEE_USB_AUDIO
        if(master_capture_on)cap_out(&track_capture[2u*i],&track_capture[2u*i+1u]);   /* (the recording, before MASTER) */
#endif
    }
    fx_bus_mix=gain;
}
#if TESSERA_MIDI_ONLY
static void mfx_tick(uint32_t n), tm_mod_tick(uint32_t n), mo_block_end(void), ac_render(int32_t *out, uint32_t n);
                                                        /* midi_out.c */
#elif TESS_MIDI_FX
static void mfx_tick(uint32_t n);                       /* midi_out.c */
#endif
static __attribute__((noinline)) void mix_block(int32_t *out,uint32_t n)
{
#if TESSERA_MIDI_ONLY
    memset(out,0,n*2u*sizeof *out);                     /* (no sound: the block keeps the sequencer's clock) */
    events_block(n);
    mfx_tick(n);                                        /* (MIDI FX: STRUM, ECHO, HUMAN's late notes: midi_out.c) */
    tm_mod_tick(n);                                     /* (ENV and LFO, and their CCs: midi_out.c) */
    cord_tick();
    mo_block_end();                                     /* (the block's MIDI in its send order: midi_out.c) */
    ac_render(out,n);                                   /* (AUDIO CLK: the clock's pulses on the headphone jack) */
    return;
#endif
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    fx_profile_poll();
#endif
#if MELODEE_USB_AUDIO
    {int cap=ua_capture_active();
#ifdef TESS_PLUGIN_IO
     if(tess_plugin_stems)cap=4;                        /* (the USB stems, for the plugin's track outputs) */
#endif
     if(cap==2&&!master_capture_on){cap_lim=LIM_T;memset(cap_dc,0,sizeof cap_dc);}   /* (a recording starts clean) */
     track_capture_on=(uint8_t)(cap==4);master_capture_on=(uint8_t)(cap==2);}
    if(track_capture_on)memset(track_capture,0,n*NTRK*sizeof *track_capture);
#endif
    memset(mix_l,0,n*sizeof *mix_l);memset(mix_r,0,n*sizeof *mix_r);
    AP_START(events_start);events_block(n);AP_END(AP_EVENTS,events_start);
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
    mfx_tick(n);                                        /* (an EXT track's MIDI FX: midi_out.c) */
#endif
    cord_tick();                                        /* (Tessera: DRIFT's clock, cord.c) */
#if TESS_INPUT
    cord_in_block(n);                                   /* (FX > INPUT: the input's block, cord.c) */
#endif
    fx_bus_select();fx_send_on=(uint8_t)fx_bus_active();if(fx_send_on){memset(fx_send_l,0,n*sizeof *fx_send_l);memset(fx_send_r,0,n*sizeof *fx_send_r);
        if(fx_bus_separate){memset(fx_send_extra_l,0,sizeof fx_send_extra_l);memset(fx_send_extra_r,0,sizeof fx_send_extra_r);}}
#if MELODEE_BATCH_AUDIO && !MELODEE_LEGACY_EXTRAS
    mix_prepare_batch(n);
#endif
    {uint32_t b=voice_budget();voice_hurry=(uint8_t)(voices_busy()*4u>=b*3u);}   /* (voice.c: quiet tails hurry) */
    for(uint32_t i=0;i<NPART;i++)mix_part(&trk[i],n);
#if MELODEE_BATCH_AUDIO && !MELODEE_LEGACY_EXTRAS
    batch_ready=0;part_buf=part_storage;spread_buf=spread_storage;
#endif
#if MELODEE_USB_AUDIO
    /* The stems at the stereo recording's gain (half: a centred track at MASTER's default) through the outputs'
     * soft clip: a POLY chord's stem reached +5 dBFS and the 16-bit capture cut it hard (issue #586, a crackle). */
    if(track_capture_on)for(uint32_t i=0;i<n*NTRK;i++)track_capture[i]=output_clip(track_capture[i]>>1);
#endif
    fx_bus_start(n);
    /* Dry gain overlaps the shared wet processing; limiter sees their sum. */
#if MELODEE_USB_AUDIO
    if(master_capture_on)for(uint32_t i=0;i<n;i++){track_capture[2u*i]=((mix_l[i]>>2)*CAP_MASTER_Q12)>>10;track_capture[2u*i+1u]=((mix_r[i]>>2)*CAP_MASTER_Q12)>>10;}
#endif
    for(uint32_t i=0;i<n;i++){mix_l[i]=((mix_l[i]>>2)*(int32_t)song.master_q12)>>10;mix_r[i]=((mix_r[i]>>2)*(int32_t)song.master_q12)>>10;}
    fx_bus_join();
    void (*volatile run)(int32_t *,uint32_t)=master_samples;
    AP_START(output_start);run(out,n);AP_END(AP_OUTPUT,output_start);
}
