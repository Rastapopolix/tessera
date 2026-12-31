/* SPDX-License-Identifier: GPL-3.0-only */
/* Three stereo inserts per track, four sections per side per filter slot.
 * The EQ accelerator is time-shared, not claimed as 32 independent lanes.
 * OFF / MIX 0 leaves the existing dry mixer bit-identical and allocates nothing.
 * Only the audio owner mutates DSP state or the optional short-delay memory. */
#include "../hal/fm1_eq.h"
/* The rates the effects run at. The FM-1: the filter inserts (PHASER WIDTH FORMANT SPIT TAPE) and ECHO / ROOM at FS/4,
 * REVERB's and SPRING's tank at FS/8 (its flash and CPU). The 8-track builds (TESS_FX_FULL: Cosmati, the Daisy): the
 * filter inserts at the full rate, ECHO / ROOM at FS/2 (their rings twice the FM-1's in samples, the same times) and the
 * tank at FS/2 (its lines four times as long, the same times). FX_FDEC FX_TDEC FX_KDEC: the decimations, _SH their
 * log2; FX_TS, FX_KS: the time and tank lengths' scale from the FM-1's */
#ifndef TESS_FX_FULL
#define TESS_FX_FULL (CORE_TRACKS > 4)
#endif
#if TESS_ECHO_LONG && !TESS_FX_FULL
#error "TESS_ECHO_LONG: the ring at FS/2 (TESS_FX_FULL)"
#endif
#if TESS_FX_FULL
#define FX_FDEC 1u
#define FX_TDEC 2u
#define FX_TSH 1u
#define FX_KDEC 2u
#define FX_KSH 1u
#else
#define FX_FDEC 4u
#define FX_TDEC 4u
#define FX_TSH 2u
#define FX_KDEC 8u
#define FX_KSH 3u
#endif
#define FX_TS (4u/FX_TDEC)
#define FX_KS (8u/FX_KDEC)
#define FX_RATE (FS/FX_FDEC)
#define FX_REV_DIV FX_KDEC
enum { FX_OFF, FX_PHASER, FX_WIDTH, FX_FORMANT, FX_TAPE, FX_SPIT, FX_ECHO, FX_ROOM, FX_REVERB, FX_CHORUS, FX_FILTER, FX_DRIVE,
#if MELODEE_ECHO_SYNC
       FX_SYNC,                   /* SYNC ECHO: ECHO on note values (appended: firmware without it plays DRIVE, the clamp) */
#endif
#if TESS_SPRING
       FX_SPRING,                 /* SPRING (8-track builds): REVERB's tank as a dub spring, its own dispersion chain */
#endif
#if TESS_PECHO
       FX_PITCH, FX_REVERSE,      /* PITCH ECHO, REVERSE (8-track builds): ECHO's ring, each repeat shifted or backwards */
#endif
#if TESS_RCRUSH
       FX_RING, FX_CRUSH,         /* RING, CRUSH (8-track builds): a ring modulator, a bit and rate crusher; no memory */
#endif
#if TESS_SPLASH
       FX_SPLASH,                 /* SPLASH (8-track builds): Soft Wax's two springs, driven */
#endif
       FX_COUNT };
#if TESS_SPLASH
_Static_assert(FX_SPLASH == 18, "SPLASH: type 18, saved in projects");
#define FX_IS_SPLASH(type) ((type)==FX_SPLASH)
#else
#define FX_IS_SPLASH(type) 0
#endif
#if TESS_RCRUSH
_Static_assert(FX_RING == 16 && FX_CRUSH == 17, "RING, CRUSH: types 16 and 17, saved in projects");
#endif
#if TESS_PECHO
_Static_assert(FX_PITCH == 14 && FX_REVERSE == 15, "PITCH ECHO, REVERSE: types 14 and 15, saved in projects");
#define FX_IS_PECHO(type) ((type)==FX_PITCH || (type)==FX_REVERSE)
#else
#define FX_IS_PECHO(type) 0
#endif
#if TESS_SPRING
_Static_assert(FX_SPRING == 13, "FX_SPRING: type 13, saved in projects");
#define FX_IS_TANK(type) ((type)==FX_REVERB || (type)==FX_SPRING)
#else
#define FX_IS_TANK(type) ((type)==FX_REVERB)
#endif
#if MELODEE_ECHO_SYNC
#define FX_IS_ECHO(type) ((type)==FX_ECHO || (type)==FX_SYNC)
#else
#define FX_IS_ECHO(type) ((type)==FX_ECHO)
#endif
#define FX_MEMORY(type) (((type)>=FX_ECHO && (type)<=FX_CHORUS) || FX_IS_ECHO(type) || FX_IS_TANK(type) || FX_IS_PECHO(type) || FX_IS_SPLASH(type))   /* (the effects with a delay line,
                                                                                       * resource RES_FX0..) */
typedef struct { float b0,b1,b2,a1,a2,z1,z2; } fx_bq_t;
typedef struct {
    fx_bq_t q[2][4];
#if MELODEE_HW_EQ
    float hw[2][4][8];
#endif
    uint32_t phase, age, epoch, pos;
    int32_t rng, random, mix;
    int16_t rate, character;
    uint8_t type, mono, decim, failed;
    int32_t echo, damp[4];
    uint16_t comb[4];
    uint16_t rev_pos[8], rev_span[8], rev_ap[8];
    int32_t rev_damp[8], rev_gain[8], rev_input, rev_input2, rev_l, rev_r, rev_prev_l, rev_prev_r;
    int32_t rev_bass[8];
    int16_t rev_rate, rev_char;
    float rev_dc;
    int32_t glide;                /* ECHO: the delay read now (Q8, quarter-rate samples), gliding to its TIME */
    uint8_t slow;                 /* REVERB: blocks since SIZE's lines last moved a sample */
#if TESS_FX_FULL
    uint32_t quiet;               /* (the 8-track builds' rings pass 65535 ticks) */
#else
    uint16_t quiet;               /* ECHO: ticks in a row that wrote and read only zeros (fx_time: asleep from ECHO_QUIET;
                                   * in the struct's padding, no RAM). (REVERB's sleep was taken out for 3.6-beta6: its
                                   * per-tick checks cost 15 % of the reverb while it plays, over the render-cost budget) */
#endif
} fx_state_t;
static fx_state_t fx_state[FX_STATE_COUNT];
static volatile uint32_t fx_epoch;
static int32_t fx_left[CTL],fx_right[CTL],fx_dry_l[CTL],fx_dry_r[CTL];
static int32_t fx_low_l[CTL/FX_FDEC+1u],fx_low_r[CTL/FX_FDEC+1u];
#if MELODEE_HW_EQ
static float fx_in[CTL],fx_out[CTL];
#endif
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
/* Opt-in laboratory override: audio owns histories and allocations; no track
 * parameters, notes or persistent objects are edited by the performance run. */
static volatile uint32_t fx_profile_request;
static uint32_t fx_profile_control,fx_profile_start,fx_profile_ticks[4],fx_profile_max[4],fx_profile_blocks[4],fx_profile_bus_setup;
static void fx_profile_poll(void)
{
    uint32_t request=fx_profile_request;
    if(request!=fx_profile_control){
        fx_profile_control=request;fx_profile_start=fm1_ticks();fx_epoch++;
        memset(fx_profile_ticks,0,sizeof fx_profile_ticks);memset(fx_profile_max,0,sizeof fx_profile_max);memset(fx_profile_blocks,0,sizeof fx_profile_blocks);
    }
    if(request && (uint32_t)(fm1_ticks()-fx_profile_start)>10u*24000000u)fx_profile_request=0;
}
static int fx_profile_track(uint32_t ti){return (fx_profile_control>>(26u+ti))&1u;}
#endif
static void fx_clear_all(void) { fx_epoch++; } /* consumed at the next audio block */
static inline __attribute__((always_inline)) float fx_bound(float x,float lim) { return x < -lim ? -lim : x > lim ? lim : x; }
static inline __attribute__((always_inline)) int32_t fx_scale(int32_t a,uint32_t k)
{return (a>>16)*(int32_t)k+(int32_t)(((uint32_t)(a&65535)*k)>>16);}
static inline __attribute__((always_inline)) int32_t fx_limit(int32_t a,int32_t lo,int32_t hi)
{return a<lo?lo:a>hi?hi:a;}
/* Preserve C's truncation towards zero with shifts rather than the target's
 * expensive integer divider. Callers' bounded DSP values leave sign headroom. */
static inline __attribute__((always_inline)) int32_t fx_div_pow2(int32_t x,uint32_t shift)
{return (x+(int32_t)(((uint32_t)x>>31)*((1u<<shift)-1u)))>>shift;}
static inline __attribute__((always_inline)) int32_t fx_sine(uint32_t phase)
{
    uint32_t i=phase>>22;int32_t a=SINE_PT(i),b=SINE_PT((i+1u)&1023u);
    return a+(((b-a)*(int32_t)((phase>>7)&32767u))>>15);
}
static void fx_coeff(fx_bq_t *q,uint32_t type,int32_t hz,float resonance,float gain)
{
    uint32_t ph=(uint32_t)clamp(hz,60,(int32_t)FX_RATE*45/100)*(uint32_t)(0x100000000ull/FX_RATE);
    float s=(float)sine_i(ph)*(1.0f/32768.0f),c=(float)sine_i(ph+0x40000000u)*(1.0f/32768.0f);
    float alpha=s/(2.0f*resonance),inv=1.0f/(1.0f+alpha);
    q->a1=-2.0f*c*inv;q->a2=(1.0f-alpha)*inv;
    if(type==0u){q->b0=q->a2;q->b1=q->a1;q->b2=1.0f;} /* all pass */
    else if(type==1u){q->b0=(1.0f-c)*0.5f*inv;q->b1=2.0f*q->b0;q->b2=q->b0;}
    else if(type==2u){q->b0=alpha*inv;q->b1=0;q->b2=-q->b0;} /* band pass */
    else { /* peaking EQ: bounded pole radius, gain is amplitude's square root */
        inv=1.0f/(1.0f+alpha/gain);
        q->a1=-2.0f*c*inv;q->a2=(1.0f-alpha/gain)*inv;
        q->b0=(1.0f+alpha*gain)*inv;q->b1=q->a1;q->b2=(1.0f-alpha*gain)*inv;
    }
}
static inline __attribute__((always_inline)) float fx_tick(fx_bq_t *q,float x)
{
    float y=q->b0*x+q->z1;
    q->z1=fx_bound(q->b1*x-q->a1*y+q->z2,2000000.0f);
    q->z2=fx_bound(q->b2*x-q->a2*y,2000000.0f);
    return fx_bound(y,1000000.0f);
}
static void fx_identity(fx_bq_t *q) { q->b0=1;q->b1=q->b2=q->a1=q->a2=0; }
static void fx_design(fx_state_t *f,uint32_t n)
{
    static const uint16_t vowel[5][3]={{800,1150,2900},{400,1700,2600},{300,2200,3000},{500,800,2800},{350,650,2700}};
    uint32_t first=!f->age,old=f->phase;int32_t previous=f->random;
    int32_t sweep=(sine_i(f->phase)+32768)>>9,cha=f->character;
    f->phase+=LFO_INC[f->rate]*n/CTL;
    if(f->phase<old || first)f->random=(int32_t)(noise32(&f->rng)&127u);
    f->age=1;
    /* Reverb's coefficient cache is idle in the filter modes. Histories keep
     * running, but coefficients change only when their actual inputs change. */
    int moving=f->type==FX_PHASER || f->type==FX_WIDTH;
    if(!first && f->rev_char==cha && (moving?f->rev_rate==sweep:previous==f->random))return;
    f->rev_rate=(int16_t)sweep;f->rev_char=(int16_t)cha;
    for(uint32_t k=0;k<4u;k++){
        fx_bq_t *q=&f->q[0][k];
        if(moving)fx_coeff(q,0,180+(int32_t)k*310+sweep*(3+cha/8),0.65f,1);
        else if(f->type==FX_FORMANT && k<3u)fx_coeff(q,3,vowel[(uint32_t)f->random%5u][k]*(80+cha)/144,4.0f,1.8f);
        else if(f->type==FX_SPIT && k==0u)fx_coeff(q,2,180+f->random*45,1.0f+cha*0.15f,1);
        else fx_identity(q);
        /* Both stereo sides use these coefficients and independent histories.
         * Width's processed left side needs no right-side design. */
        fx_bq_t *right=&f->q[1][k];
        right->b0=q->b0;right->b1=q->b1;right->b2=q->b2;right->a1=q->a1;right->a2=q->a2;
#if MELODEE_HW_EQ
        for(uint32_t ch=0;ch<2u;ch++){
            float *h=f->hw[ch][k];h[0]=q->b0;h[1]=-q->a2;h[2]=q->b2/q->b0;h[3]=-q->a1;h[4]=q->b1/q->b0;
        }
#endif
    }
}
/* Try the accelerator once with known nontrivial poles, then trust only a
 * finite, bounded output. Both channels own their hardware history. A failed
 * probe permanently selects the CPU path for this session. */
static uint8_t fx_hw_status; /* 0 untried, 1 verified, 2 CPU */
static void fx_probe(void)
{
#if MELODEE_HW_EQ && defined(FM1_IRQ_TARGET)
    fx_bq_t q[4]={{0}};float row[4][8]={{0}},want[CTL];
    for(uint32_t k=0;k<4u;k++){
        fx_coeff(&q[k],0,300+(int32_t)k*400,0.7f,1);
        row[k][0]=q[k].b0;row[k][1]=-q[k].a2;row[k][2]=q[k].b2/q[k].b0;row[k][3]=-q[k].a1;row[k][4]=q[k].b1/q[k].b0;
    }
    for(uint32_t i=0;i<CTL;i++){
        float x=i?0:8192;fx_in[i]=x;
        for(uint32_t k=0;k<4u;k++)x=fx_tick(&q[k],x);want[i]=x;
    }
    fx_hw_status=fm1_eq_run(row,fx_in,fx_out,CTL)?1:2;
    if(fx_hw_status==1)for(uint32_t i=0;i<CTL;i++)
        if(!(fx_out[i]>=want[i]-2 && fx_out[i]<=want[i]+2))fx_hw_status=2;
#else
    fx_hw_status=2;
#endif
}
/* Tape uses three pairs of stable one-poles instead of staging six biquad
 * passes. The fourth unused section stores shared coefficient/polarity
 * controls; z1/z2 hold each channel's independent filter histories. */
static void fx_tape_design(fx_state_t *f,uint32_t n)
{
    uint32_t first=!f->age,old_phase=f->phase;int32_t old_random=f->random;
    fx_bq_t *control=&f->q[0][3];
    f->phase+=LFO_INC[f->rate]*n/CTL;
    if(f->phase<old_phase || first)f->random=(int32_t)(noise32(&f->rng)&127u);
    f->age=1; /* initialization marker; it must not wrap during a long session */
    if(!first && old_random==f->random && control->b2==(float)f->character)return;
    int32_t cha=f->character,low=200+(f->random-64)*cha/64;
    int32_t hz[3]={low,clamp(1400+(f->random-64)*cha/4,low+150,8000),6500-cha*38};
    for(uint32_t k=0;k<3u;k++){
        float w=(float)clamp(hz[k],60,(int32_t)FX_RATE*45/100)*(6.28318530718f/FX_RATE);
        f->q[0][k].b1=w/(1.0f+w);
        if(first)f->q[0][k].b0=f->q[0][k].b1;
    }
    control->b1=cha>32 && (f->random&64)?-1.0f:1.0f;control->b2=(float)cha;
    if(first)control->b0=1.0f;
}
static inline __attribute__((always_inline)) float fx_tape_lp(fx_bq_t *q,float x,float g)
{
    q->z1+=(x-q->z1)*g;q->z2+=(q->z1-q->z2)*g;return q->z2;
}
static __attribute__((noinline,section(".dsp_text"))) void fx_tape(fx_state_t *restrict f,int32_t *restrict left,int32_t *restrict right,uint32_t n)
{
    /* About 15 ms of smoothing, even at the fastest random updates. Smooth
     * sign through zero; an instantaneous mid-band inversion makes a click. */
    const float slew=1.0f/(0.015f*FX_RATE);
    for(uint32_t i=0;i<n;i++){
        for(uint32_t k=0;k<4u;k++)f->q[0][k].b0+=(f->q[0][k].b1-f->q[0][k].b0)*slew;
        float blend=f->q[0][3].b0-1.0f;
        for(uint32_t ch=0;ch<(f->mono?1u:2u);ch++){
            int32_t *b=ch?right:left;float x=(float)b[i];
            float low=fx_tape_lp(&f->q[ch][0],x,f->q[0][0].b0);
            float upper=fx_tape_lp(&f->q[ch][1],x,f->q[0][1].b0);
            x+=blend*(upper-low);
            b[i]=(int32_t)fx_bound(fx_tape_lp(&f->q[ch][2],x,f->q[0][2].b0),1000000.0f);
        }
    }
    if(f->mono)for(uint32_t k=0;k<3u;k++){f->q[1][k].z1=f->q[0][k].z1;f->q[1][k].z2=f->q[0][k].z2;}
    /* Clear inaudible tails before they can become costly denormals. */
    for(uint32_t ch=0;ch<2u;ch++)for(uint32_t k=0;k<3u;k++){
        fx_bq_t *q=&f->q[ch][k];
        if(q->z1>-1e-9f && q->z1<1e-9f)q->z1=0;
        if(q->z2>-1e-9f && q->z2<1e-9f)q->z2=0;
    }
}
#if MELODEE_HW_EQ
#define FX_FILTER_SECTION ".audio_text"
#else
#define FX_FILTER_SECTION ".dsp_text"
#endif
static __attribute__((noinline,section(FX_FILTER_SECTION),aligned(16))) void fx_filter(fx_state_t *restrict f,uint32_t ch,int32_t *restrict b,uint32_t n)
{
#if MELODEE_HW_EQ
    if(fx_hw_status==1){
        for(uint32_t i=0;i<n;i++)fx_in[i]=(float)b[i];
        if(fm1_eq_run(f->hw[ch],fx_in,fx_out,n)){
            int ok=1;for(uint32_t i=0;i<n;i++)if(!(fx_out[i]>=-1000000 && fx_out[i]<=1000000))ok=0;
            if(ok){for(uint32_t i=0;i<n;i++)b[i]=(int32_t)fx_out[i];return;}
        }
        fx_hw_status=2;
    }
#endif
    uint32_t sections=f->type==FX_SPIT?1u:f->type==FX_FORMANT?3u:4u;
    for(uint32_t i=0;i<n;i++){
        float x=(float)b[i];for(uint32_t k=0;k<sections;k++)x=fx_tick(&f->q[ch][k],x);b[i]=(int32_t)x;
    }
    /* Denormal tails must not turn a silent insert into a costly one. */
    for(uint32_t k=0;k<sections;k++){
        fx_bq_t *q=&f->q[ch][k];if(q->z1>-1e-9f && q->z1<1e-9f)q->z1=0;if(q->z2>-1e-9f && q->z2<1e-9f)q->z2=0;
    }
}
/* Fuse interpolation/hold and the wet/dry return into one full-rate pass.
 * Equal mono histories need one channel of math; Width's right stays dry. */
static inline __attribute__((always_inline)) void fx_return(int32_t target,uint32_t type,uint32_t mono,uint32_t i,int32_t wl,int32_t wr,int32_t *mix)
{
    int32_t l=fx_dry_l[i],r=fx_dry_r[i];
    if(type==FX_PHASER){wl=fx_div_pow2(wl+l,1);wr=fx_div_pow2(wr+r,1);}
    if(type==FX_FORMANT){wl=fx_div_pow2(wl,1);wr=fx_div_pow2(wr,1);}
    if(*mix!=target)*mix+=fx_limit(target-*mix,-128,128);
    fx_left[i]=l+fx_scale(wl-l,(uint32_t)*mix*2u);
    fx_right[i]=mono?fx_left[i]:type==FX_WIDTH?r:r+fx_scale(wr-r,(uint32_t)*mix*2u);
}
/* FILTER: a resonant 12 dB low-pass (Cytomic's trapezoidal state-variable filter) at the full rate, so it is open
 * at the top: RATE the cutoff (CUT, 30 Hz .. 16 kHz, an engine's CUTOFF scale), CHAR the resonance (RES). The
 * coefficients glide across the block from the last block's (a knob, a cord: no steps). Histories: q[ch][0].z1/z2;
 * the coefficients a1 a2 a3: q[0][1].b0 b1 b2 (the last block's) */
static void fx_svf_design(const fx_state_t *f,float *c)
{
    uint32_t ph=cutoff_hz((uint32_t)f->rate)*(uint32_t)(0x80000000u/FS);   /* (pi fc / FS) */
    float g=(float)sine_i(ph)/(float)sine_i(ph+0x40000000u),k=2.0f-(float)f->character*(1.9f/127.0f);
    c[0]=1.0f/(1.0f+g*(g+k));c[1]=g*c[0];c[2]=g*c[1];
}
static __attribute__((noinline,section(".audio_text"),aligned(16))) void fx_svf(fx_state_t *restrict f,uint32_t n,const float *c,int32_t target)
{
    fx_bq_t *k=&f->q[0][1];
    float a1=k->b0,a2=k->b1,a3=k->b2,inv=1.0f/(float)(n?n:1u);
    float d1=(c[0]-a1)*inv,d2=(c[1]-a2)*inv,d3=(c[2]-a3)*inv;
    int32_t mix=f->mix;uint32_t channels=f->mono?1u:2u;
    for(uint32_t i=0;i<n;i++){
        int32_t y[2];
        a1+=d1;a2+=d2;a3+=d3;
        for(uint32_t ch=0;ch<channels;ch++){
            fx_bq_t *q=&f->q[ch][0];
            float x=(float)(ch?fx_right[i]:fx_left[i]),v3=x-q->z2,v1=a1*q->z1+a2*v3,v2=q->z2+a2*q->z1+a3*v3;
            q->z1=fx_bound(2.0f*v1-q->z1,2000000.0f);q->z2=fx_bound(2.0f*v2-q->z2,2000000.0f);
            y[ch]=(int32_t)fx_bound(v2,1000000.0f);
        }
        fx_return(target,FX_FILTER,f->mono,i,y[0],f->mono?y[0]:y[1],&mix);
    }
    k->b0=c[0];k->b1=c[1];k->b2=c[2];f->mix=mix;
    if(f->mono){f->q[1][0].z1=f->q[0][0].z1;f->q[1][0].z2=f->q[0][0].z2;}
    for(uint32_t ch=0;ch<2u;ch++){   /* (denormal tails: a silent insert stays cheap) */
        fx_bq_t *q=&f->q[ch][0];if(q->z1>-1e-9f && q->z1<1e-9f)q->z1=0;if(q->z2>-1e-9f && q->z2<1e-9f)q->z2=0;
    }
}
/* Tiny time effects run at FS/4. ECHO: 10..370 ms, 8 KiB. ROOM: four
 * damped combs at 13..26 ms, 2 KiB. They are intentionally lo-fi. ECHO's TIME
 * glides (at most 1/4 sample a tick, as a tape's speed: a pitch bend, no click).
 * The wet is interpolated back to FS as fx_up's is (Reverb's histories are free here): held, it mirrored the notes
 * around FS/4 as an audible whine. */
#ifndef FX_SLEEP_OFF
#define FX_SLEEP_OFF 0            /* (tests/fx_test.c: 1 keeps ECHO awake, to compare the output) */
#endif
/* ECHO asleep (fx_slot_run): after ECHO_QUIET ticks (a ring's more) that read and wrote only zeros the whole ring is
 * zero; with no input this block, TIME settled and MIX at its target, the block would read, write and return
 * zeros: move the ring's place and the tick phase only, and leave fx_left / fx_right (all zero) as they are. Exact */
#define ECHO_QUIET 4100u
#if MELODEE_ECHO_SYNC
/* SYNC ECHO's TIME (RATE 0..127, 14 even steps): a note value in 1/24 beats, short to long, each triplet and dotted
 * value between its straight neighbours (params.c N_ECHODIV names them) */
static const uint8_t FX_SYNC_DIV[14] = {3, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 72, 96};
static uint32_t beat_samples(void);                     /* mix.c: a beat at the tempo playing (DAW, MIDI clock, BPM) */
#endif
static inline __attribute__((always_inline)) uint32_t fx_ring(const fx_state_t *f)   /* ECHO's ring, quarter-rate
                                                                                       * samples (inlined: SRAM code) */
{
#if MELODEE_ECHO_SYNC
    if (f->type == FX_SYNC) return MELODEE_ECHO_RING;
#endif
#if TESS_ECHO_LONG
    return MELODEE_ECHO_RING;                           /* (TIME to 2.9 s: SYNC ECHO's ring) */
#endif
    (void)f;
    return 4096u*FX_TS;                                 /* (371 ms) */
}
/* the delay ECHO glides to (Q8, quarter-rate samples): TIME's ms, or SYNC ECHO's note value at the tempo playing,
 * halved until it fits the ring (a 1/2 note at 120 BPM in the FM-1's 371 ms: a 1/8). Flash code: fx_slot_prepare puts
 * it in rev_input (REVERB's history, free in ECHO) for fx_time and fx_time_asleep, which run from SRAM */
static int32_t fx_echo_want(const fx_state_t *f)
{
#if MELODEE_ECHO_SYNC
    if (f->type == FX_SYNC) {
        uint32_t back = beat_samples() * FX_SYNC_DIV[(uint32_t)f->rate * 14u >> 7] / (24u * FX_TDEC);
        while (back > MELODEE_ECHO_RING - 2u) back >>= 1;
        return (int32_t)((back ? back : 1u) << 8);
    }
#endif
    return (int32_t)(echo_q((uint32_t)f->rate) * FX_TS) << 8;
}
static inline __attribute__((always_inline)) int fx_time_asleep(fx_state_t *f,uint32_t n,int32_t target)
{
    if(FX_SLEEP_OFF || !FX_IS_ECHO(f->type) || f->quiet<fx_ring(f)+(ECHO_QUIET-4096u) || f->mix!=target || f->rev_l || f->rev_r || f->rev_prev_l || f->rev_prev_r)
        return 0;
    if(f->glide!=f->rev_input)return 0;                 /* (TIME still gliding: rev_input, fx_echo_want) */
    int32_t any=0;
    for(uint32_t i=0;i<n;i++)any|=fx_left[i]|fx_right[i];
    if(any)return 0;
    uint32_t first=(FX_TDEC-f->decim)&(FX_TDEC-1u),ticks=first<n?1u+((n-1u-first)>>FX_TSH):0u;
    f->pos=(f->pos+ticks)&(fx_ring(f)-1u);f->decim=(uint8_t)((f->decim+n)&(FX_TDEC-1u));
    return 1;
}
static __attribute__((noinline,section(".dsp_text"))) void fx_time(fx_state_t *restrict f,int16_t *restrict mem,uint32_t n,int32_t target)
{
    static const uint16_t len[4]={149,211,263,293};
    int32_t mix=f->mix,want=f->rev_input,at=f->glide?f->glide:want;   /* (want: fx_slot_prepare's fx_echo_want) */
    uint32_t echo=FX_IS_ECHO(f->type),m=fx_ring(f)-1u;
    int32_t feedback=echo?f->character*220:12000+f->character*120;
    if(f->type==FX_ROOM && (!f->rev_span[0] || f->rev_rate!=f->rate)){
        f->rev_rate=f->rate;for(uint32_t k=0;k<4u;k++)f->rev_span[k]=(uint16_t)((uint32_t)len[k]*FX_TS*(64u+(uint32_t)f->rate)/191u);
    }
#if TESS_FX_FULL
    int32_t half=f->rev_input2;                         /* (FS/2: the pair's average, no alias folded into the echo) */
#endif
    for(uint32_t i=0;i<n;i++){
        int32_t mono=fx_div_pow2(fx_left[i]+fx_right[i],1);
#if TESS_FX_FULL
        if(f->decim){half=mono;}else{int32_t m=mono;mono=fx_div_pow2(mono+half,1);half=m;}
#endif
        if(!f->decim){
            if(echo){
                if(at!=want)at+=fx_limit(want-at,-64,64);
                uint32_t back=(uint32_t)at>>8;int32_t a=mem[(f->pos+m+1u-back)&m],b=mem[(f->pos+m-back)&m];
                f->echo=a+(((b-a)*(at&255))>>8);
                int32_t w=fx_limit(mono+fx_div_pow2(f->echo*feedback,15),-32767,32767);
                mem[f->pos]=(int16_t)w;
                f->pos=(f->pos+1u)&m;
#if TESS_FX_FULL
                f->quiet=(a|b|w|f->echo)?0u:f->quiet+(f->quiet<0xFFFFFFFFu);
#else
                f->quiet=(a|b|w|f->echo)?0u:(uint16_t)(f->quiet+(f->quiet<0xFFFFu));
#endif
            }else{
                int32_t sum=0;uint32_t off=0;
                for(uint32_t k=0;k<4u;k++){
                    uint32_t span=f->rev_span[k];
                    if(f->comb[k]>=span)f->comb[k]=0;
                    int32_t x=mem[off+f->comb[k]];
                    f->damp[k]+=fx_div_pow2(x-f->damp[k],2u+FX_TS/2u);   /* (FS/2: 1/8, about FS/4's 1/4) */
                    mem[off+f->comb[k]]=(int16_t)fx_limit(fx_div_pow2(mono,2)+fx_div_pow2(f->damp[k]*feedback,15),-32767,32767);
                    if(++f->comb[k]>=span)f->comb[k]=0;off+=len[k]*FX_TS;sum+=x;
                }
                f->echo=fx_div_pow2(sum,1);
            }
            f->rev_prev_l=f->rev_l;f->rev_prev_r=f->rev_r;
            f->rev_l=f->echo;f->rev_r=f->type==FX_ROOM?f->damp[1]+f->damp[3]:f->echo;
        }
        int32_t l=f->rev_prev_l+fx_div_pow2((f->rev_l-f->rev_prev_l)*(f->decim+1),FX_TSH);
        int32_t r=f->mono?l:f->rev_prev_r+fx_div_pow2((f->rev_r-f->rev_prev_r)*(f->decim+1),FX_TSH);
        f->decim=(f->decim+1u)&(FX_TDEC-1u);
        fx_return(target,0,f->mono,i,l,r,&mix);
    }
    f->mix=mix;f->glide=at;
#if TESS_FX_FULL
    f->rev_input2=half;
#endif
}
#if TESS_PECHO
/* PITCH ECHO, REVERSE (Elta Solar's MAGIC cartridge's ideas): ECHO's ring at its TIME, as fx_time's ECHO.
 * PITCH ECHO: each repeat through a two-tap pitch shifter (a line after the ring, PE_N; two taps half a window PE_W
 * apart, each faded in and out by a triangle so the pair sums to 1) CHARACTER's -12..+12 semitones (25 zones) from
 * the last, fed back at PE_FB: a chord climbs or falls away. 0 st: a plain echo, half a window later.
 * REVERSE: the ring read backwards a TIME at a time (two readers half a TIME apart, triangle windows), TIME at most
 * half the ring; CHARACTER the repeats, as ECHO's */
#define PE_N 4096u                                      /* the shifter's line, after the ring */
#define PE_W 2048                                       /* its window: 93 ms at FS/2 */
#define PE_FB 19661                                     /* PITCH ECHO's feedback, Q15 0.6: some six repeats */
static const uint32_t PE_RATIO[25] = {32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386,
                                      61858, 65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218,
                                      116772, 123715, 131072};   /* 2^(st/12), Q16 */
static inline __attribute__((always_inline)) int32_t pe_tap(const int16_t *line,uint32_t w,int32_t d)
{
    uint32_t i=(uint32_t)d>>16,fr=((uint32_t)d>>8)&255u;
    int32_t a=line[(w-i)&(PE_N-1u)],b=line[(w-i-1u)&(PE_N-1u)];
    int32_t g=(int32_t)(i<(uint32_t)PE_W-i?i:(uint32_t)PE_W-i)*32;   /* (Q15: 1 at half the window) */
    return ((a+(((b-a)*(int32_t)fr)>>8))*g)>>15;
}
static __attribute__((noinline,section(".dsp_text"))) void fx_pecho(fx_state_t *restrict f,int16_t *restrict mem,uint32_t n,int32_t target)
{
    int32_t mix=f->mix,want=f->rev_input,at=f->glide?f->glide:want;
    uint32_t m=fx_ring(f)-1u,pitch=f->type==FX_PITCH;
    int16_t *line=mem+m+1u;
    int32_t feedback=pitch?PE_FB:f->character*220;
    int32_t step=65536-(int32_t)PE_RATIO[(uint32_t)f->character*25u>>7];   /* (the shifter's delay, per sample, Q16) */
#if TESS_FX_FULL
    int32_t half=f->rev_input2;
#endif
    for(uint32_t i=0;i<n;i++){
        int32_t mono=fx_div_pow2(fx_left[i]+fx_right[i],1);
#if TESS_FX_FULL
        if(f->decim){half=mono;}else{int32_t mm=mono;mono=fx_div_pow2(mono+half,1);half=mm;}
#endif
        if(!f->decim){
            if(at!=want)at+=fx_limit(want-at,-64,64);
            uint32_t back=(uint32_t)at>>8;
            int32_t out;
            if(pitch){
                int32_t a=mem[(f->pos+m+1u-back)&m],b=mem[(f->pos+m-back)&m],d=(int32_t)f->age;
                uint32_t w=f->comb[0];
                line[w]=(int16_t)(a+(((b-a)*(at&255))>>8));
                d+=step;
                if(d<0)d+=PE_W<<16;else if(d>=PE_W<<16)d-=PE_W<<16;
                f->age=(uint32_t)d;
                out=pe_tap(line,w,d)+pe_tap(line,w,d<(PE_W<<15)?d+(PE_W<<15):d-(PE_W<<15));
                f->comb[0]=(uint16_t)((w+1u)&(PE_N-1u));
            }else{
                uint32_t len=back<4u?4u:back,k,k2;
                if(len>(m+1u)/2u-2u)len=(m+1u)/2u-2u;
                k=f->phase%len;k2=(k+len/2u)%len;
                int32_t ga=(int32_t)((k<len-k?k:len-k)*32768u/(len/2u)),gb=(int32_t)((k2<len-k2?k2:len-k2)*32768u/(len/2u));
                out=(mem[(f->pos+m-2u*k)&m]*ga+mem[(f->pos+m-2u*k2)&m]*gb)>>15;
                f->phase=k+1u;
            }
            f->echo=out;
            mem[f->pos]=(int16_t)fx_limit(mono+fx_div_pow2(out*feedback,15),-32767,32767);
            f->pos=(f->pos+1u)&m;
            f->rev_prev_l=f->rev_l;f->rev_prev_r=f->rev_r;
            f->rev_l=f->rev_r=f->echo;
        }
        int32_t l=f->rev_prev_l+fx_div_pow2((f->rev_l-f->rev_prev_l)*(f->decim+1),FX_TSH);
        f->decim=(f->decim+1u)&(FX_TDEC-1u);
        fx_return(target,0,f->mono,i,l,l,&mix);
    }
    f->mix=mix;f->glide=at;
#if TESS_FX_FULL
    f->rev_input2=half;
#endif
}
#endif
/* Full-band stereo chorus: two fractional taps, no feedback or filters.
 * 512 stereo int16 frames cost 2 KiB. The 5.8 ms centre and +/-2.9 ms
 * modulation fit comfortably in the ring. Sines/divides run once per block;
 * the SRAM sample loop only ramps, interpolates and mixes with integers.
 * Reuse the idle reverb output fields for Q16 delay positions. */
#define FX_CHORUS_BYTES 2048u
static inline __attribute__((always_inline)) int32_t fx_chorus_read(const int16_t *mem,uint32_t pos,uint32_t ch,int32_t delay)
{
    uint32_t whole=(uint32_t)delay>>16,frac=((uint32_t)delay>>8)&255u;
    uint32_t at=(pos-whole)&511u;
    int32_t a=mem[at*2u+ch],b=mem[((at-1u)&511u)*2u+ch];
    return (a*256+(b-a)*(int32_t)frac)>>6;
}
/* Use the existing POOL SRAM code section; low DSP SRAM is already full. */
static __attribute__((noinline,section(".audio_text"),aligned(16))) void fx_chorus(fx_state_t *restrict f,int16_t *restrict mem,uint32_t n,const int32_t *step,int32_t target)
{
    int32_t l=f->rev_l,r=f->rev_r,mix=f->mix;uint32_t pos=f->pos;
    for(uint32_t i=0;i<n;i++){
        mem[pos*2u]=(int16_t)fx_limit(fx_left[i]>>2,-32767,32767);
        mem[pos*2u+1u]=(int16_t)fx_limit(fx_right[i]>>2,-32767,32767);
        l+=step[0];r+=step[1];
        int32_t wl=fx_chorus_read(mem,pos,0,l),wr=fx_chorus_read(mem,pos,1,r);
        fx_return(target,0,0,i,wl,wr,&mix);pos=(pos+1u)&511u;
    }
    f->pos=pos;f->rev_l=l;f->rev_r=r;f->mix=mix;
}
/* Eight-line orthogonal feedback tank, preceded by four input diffusers and
 * followed by two allpasses per output. Runs at FS/8 with input low-pass and
 * interpolated wet output. 1900 int16 samples fit one 4 KiB allocation.
 * Unlike ROOM, the delays exchange energy and have length-normalised decay. */
static const uint16_t REV_LEN[8] __attribute__((section(".data.fx_lengths")))={131,149,167,191,211,233,251,277};
static const uint16_t REV_AP_LEN[8] __attribute__((section(".data.fx_lengths")))={23,31,43,61,19,29,37,47};
#define FX_REVERB_BYTES (4096u*FX_KS)
#define RL(k) ((uint32_t)REV_LEN[k]*FX_KS)                  /* (a tank line's, an allpass's length at the tank's rate) */
#define RAL(k) ((uint32_t)REV_AP_LEN[k]*FX_KS)
#if TESS_FX_FULL
#define FX_KSL 2u                                       /* (log2 FX_KS) */
#else
#define FX_KSL 0u
#endif
_Static_assert((1u<<FX_KSL)==FX_KS, "FX_KSL");
#if TESS_SPRING
/* SPRING: the same tank, then a spring's own: its input through seven short allpasses at g 0.72 after the four
 * diffusers (the chirp of a hit spring: the highs come out of it first), at samples 1900.. of the same 4 KiB (2048);
 * shorter lines (SIZE from 40 not 64: a metallic flutter), a little darker, CHAR a shorter DECAY. Positions from
 * f->pos (free in REVERB), each line's place pos % its length */
static const uint8_t SPR_AP_LEN[7]={7,11,13,17,19,23,29};
#define SPR_AP_OFF (1900u*FX_KS)
_Static_assert(SPR_AP_OFF+(7u+11u+13u+17u+19u+23u+29u)*FX_KS<=FX_REVERB_BYTES/2u, "SPRING's allpasses in REVERB's memory");
#endif
/* SIZE moved (a knob, a mod): each line one sample nearer its length every 4 blocks, about 1/16 of a sample a tick,
 * a slight glide instead of a jump. The first block: there at once. 1 there, 0 moved, -1 a block between moves */
static int fx_span_glide(fx_state_t *f)
{
    uint32_t first=!f->rev_span[0],done=1;
    if(!first && (++f->slow&3u))return -1;
    for(uint32_t k=0;k<8u;k++){
#if TESS_SPRING
        uint32_t want=RL(k)*((f->type==FX_SPRING?40u:64u)+(uint32_t)f->rate)/191u,now=f->rev_span[k];
#else
        uint32_t want=RL(k)*(64u+(uint32_t)f->rate)/191u,now=f->rev_span[k];
#endif
#if TESS_FX_FULL
        now=first?want:now+FX_KS<want?now+FX_KS:now>want+FX_KS?now-FX_KS:want;   /* (the same glide in time) */
#else
        now=first?want:now<want?now+1u:now>want?now-1u:now;
#endif
        f->rev_span[k]=(uint16_t)now;done&=now==want;
    }
    return (int)done;
}
static void fx_reverb_setup(fx_state_t *f)
{
    if(f->rev_span[0] && f->rev_rate==f->rate && f->rev_char==f->character)return;
    if(f->rev_rate!=f->rate || !f->rev_span[0]){
        int moved=fx_span_glide(f);
        if(moved>0)f->rev_rate=f->rate;
        else if(moved<0 && f->rev_char==f->character)return;   /* (nothing moved: the gains as they are) */
    }
    f->rev_char=f->character;
    float decay=300.0f+(float)(f->character*f->character)*(5700.0f/(127.0f*127.0f));
#if TESS_SPRING
    if(f->type==FX_SPRING)decay=900.0f+(float)(f->character*f->character)*(2600.0f/(127.0f*127.0f));   /* (a spring: shorter) */
#endif
    for(uint32_t k=0;k<8u;k++){
        float x=6.907755f*(float)f->rev_span[k]*(1000.0f*FX_REV_DIV)/((float)FS*decay);
        f->rev_gain[k]=(int32_t)(65536.0f*(1.0f-x*0.5f)/(1.0f+x*0.5f));
    }
#if TESS_FX_FULL
    {                                                   /* (the lines' damping, CHAR's TONE, as the FM-1's at FS/8: a
                                                         * pole 1 - (1 - a)^(1/4) at FS/2, Q8 in comb[0]; comb is ROOM's) */
#if TESS_SPRING
        int32_t tone=f->type==FX_SPRING?156+f->character*80/127:166+f->character*80/127;
#else
        int32_t tone=166+f->character*80/127;
#endif
        float rest=1.0f-(float)tone*(1.0f/256.0f),y=1.0f;
        for(uint32_t pass=0;pass<2u;pass++){y=1.0f;for(uint32_t i=0;i<8u;i++)y=0.5f*(y+rest/y);rest=y;}   /* (Newton's
                                                         * square root, twice: the fourth root) */
        f->comb[0]=(uint16_t)(256.0f*(1.0f-rest)+0.5f);
    }
#endif
}
static inline __attribute__((always_inline)) int32_t fx_reverb_mul(int32_t x,uint32_t k)
{
    int32_t y=fx_scale(x,k);
    return y+(x<0 && (((uint32_t)(x&65535)*k)&65535u)); /* truncate towards zero: no negative limit cycle */
}
/* The existing softclip curve, inlined to avoid a SRAM-to-flash helper call
 * in the standard profile. No new lookup table or synth behavior. */
static inline __attribute__((always_inline)) int32_t fx_reverb_softclip(int32_t x)
{
    int32_t a=x<0?-x:x,i=a>>8,y;
    if(i>=256)y=TANH_Q15[256];
    else y=TANH_Q15[i]+((TANH_Q15[i+1]-TANH_Q15[i])*(a&255)>>8);
    return x<0?-y:y;
}
/* DRIVE: a soft clip (the tanh curve above) at the full rate, with no oversampling: RATE the drive (DRIVE, 1 to 32
 * times into the curve), CHAR the fold (FOLD: blends the clip into a triangle wavefolder, which turns the peaks back
 * instead of flattening them). The output is scaled back so a half-scale input stays about where it was. The gain
 * moves a quarter of the way to RATE's each block (about 3 ms: a knob or a cord turned fast makes no click) and
 * glides across the block with its make-up: f->glide, f->echo. */
static void fx_drive_design(fx_state_t *f,int32_t *c)
{
    int32_t g=256+f->rate*f->rate/2,d=g-f->glide;                       /* (Q8) */
    if(f->age)g=f->glide+fx_div_pow2(d,2)+(d>0)-(d<0);
    c[0]=g;c[1]=(int32_t)((16384u<<15)/(uint32_t)fx_reverb_softclip(16384*g>>8));   /* (Q15) */
    if(!f->age){f->glide=c[0];f->echo=c[1];f->age=1;}
}
#if TESS_RCRUSH
/* RING, CRUSH (Elta Solar's cartridge ideas).
 * RING: the signal times a carrier, RATE its pitch (20 Hz, then an octave each 16 steps: some 4.8 kHz at 127),
 * gliding across the block; CHARACTER its shape, a sine (0) to a square (127). The carrier's phase: f->phase, its
 * step: f->glide.
 * CRUSH: RATE holds each sample for 1 (0: none) to 64 samples, CHARACTER takes the 16 bits down to 2. The held
 * samples: f->rev_l, f->rev_r; the samples left to hold: f->pos */
static __attribute__((noinline,section(".audio_text"),aligned(16))) void fx_rcrush(fx_state_t *restrict f,uint32_t n,int32_t target)
{
    int32_t mix=f->mix,ch=f->character;
    if(f->type==FX_RING){
        uint32_t want=(uint32_t)(20.0f*exp2f((float)f->rate*(1.0f/16.0f))*(4294967296.0f/(float)FS));
        uint32_t inc=f->age?(uint32_t)f->glide:want;
        int32_t d=n?((int32_t)want-(int32_t)inc)/(int32_t)n:0;
        f->age=1;
        for(uint32_t i=0;i<n;i++){
            int32_t sn=fx_sine(f->phase),sq=(int32_t)(f->phase>>31)?-32767:32767;
            int32_t c=sn+(((sq-sn)*ch)>>7);
            inc=(uint32_t)((int32_t)inc+d);f->phase+=inc;
            int32_t l=(int32_t)(((int64_t)fx_left[i]*c)>>15),r=f->mono?l:(int32_t)(((int64_t)fx_right[i]*c)>>15);
            fx_return(target,FX_RING,f->mono,i,l,r,&mix);
        }
        f->glide=(int32_t)want;
    }else{
        uint32_t hold=1u+(uint32_t)(f->rate*f->rate)/256u,sh=(uint32_t)ch*14u/127u;
        int32_t round=sh?1<<(sh-1u):0;
        for(uint32_t i=0;i<n;i++){
            if(!f->pos){
                f->rev_l=((fx_left[i]+round)>>sh)<<sh;
                f->rev_r=f->mono?f->rev_l:((fx_right[i]+round)>>sh)<<sh;
                f->pos=hold;
            }
            f->pos--;
            fx_return(target,FX_CRUSH,f->mono,i,f->rev_l,f->rev_r,&mix);
        }
    }
    f->mix=mix;
}
#endif
#if TESS_SPLASH
/* SPLASH: Soft Wax's spring (Rastapopolix/soft-wax dsp/space.c), beside SPRING: a hit's splash, not its twang. At FS/2:
 *   the hit shakes the tank: noise goes in with it (the envelope's rise only: a held chord gets no hiss);
 *   RATE (DRIVE) into a soft clip, so past the middle a hit flattens and its splash stays up long after it;
 *   two diffusers in front, then two springs of unlike lengths (33, 41 ms) feeding each other, a diffuser in each: the
 *   echoes are soon too dense to count;
 *   six stretched allpasses a pass, the highs last (tssh; SPRING's come first), the lengths swaying a little.
 * CHARACTER: DECAY, 0.6 to 5 s. All of it in the slot's own memory, which starts zeroed; rung out, it sleeps */
#include "x0x/fastmath.h"
#define SPL_N 1024u                                     /* a spring's line, a diffuser's (powers of two) */
#define SPL_D 256u
#define SPL_AP 6u
#define SPL_QUIET (FS/32u)                            /* samples in a row under the floor before it sleeps */
#define SPL_LVL 2.9f                                    /* its level, and how much DRIVE's own loudness is taken back */
#define SPL_EVEN 0.5f
#define SPL_ONE 16384.0f                                /* 1.0 in the lines: room for 2 */
typedef struct {
    int16_t line[2][SPL_N],df[4][SPL_D];
    float ap[2][SPL_AP][3],hp[2],lp[2],y[2],env,slow,drive,out,g[2],half;
    uint32_t w,at[2],rng,quiet;
    int16_t decay;                                      /* CHARACTER g[] was made for, + 1 */
} fx_splash_t;
static const uint16_t SPL_LEN[2]={733,907},SPL_DLEN[4]={113,223,149,191};
static inline __attribute__((always_inline)) int16_t spl_put(float x){return (int16_t)fx_bound(x*SPL_ONE,32767.0f);}
static inline __attribute__((always_inline)) float spl_diff(fx_splash_t *s,uint32_t j,float x)
{
    float d=(float)s->df[j][(s->w-SPL_DLEN[j])&(SPL_D-1u)]*(1.0f/SPL_ONE),v=x+0.6f*d;
    s->df[j][s->w&(SPL_D-1u)]=spl_put(v);
    return d-0.6f*v;
}
static __attribute__((noinline,section(".dsp_text"))) void fx_splash(fx_state_t *restrict f,void *restrict mem,uint32_t n,int32_t target)
{
    fx_splash_t *s=mem;
    int32_t mix=f->mix,any=0;
    for(uint32_t i=0;i<n;i++)any|=fx_left[i]|fx_right[i];
    float want=0.5f*fm_exp2f((float)f->rate*(4.2f/127.0f));             /* (into the clip: 0.5 to 9 times) */
    float level=0.5f/fm_powf(want,SPL_EVEN);                           /* (DRIVE up: denser, not just louder; into the
                                                                         * tank, so a turn leaves the tail as it is) */
    if(!s->rng){s->rng=0x2545F491u;s->drive=want;s->out=level;}
    if(s->decay!=f->character+1){
        s->decay=(int16_t)(f->character+1);
        float secs=0.6f+(float)(f->character*f->character)*(4.4f/(127.0f*127.0f)),per=-3.0f*(float)FX_KDEC/((float)FS*secs);
        for(uint32_t c=0;c<2u;c++)s->g[c]=0.70711f*fm_exp2f(3.321928f*per*(float)(SPL_LEN[c]+SPL_DLEN[2u+c]+SPL_AP*(2u+c)));
    }
    if(!any && s->quiet>=SPL_QUIET){                                    /* (rung out: nothing but the dry fading) */
        for(uint32_t i=0;i<n;i++)fx_return(target,0,0,i,0,0,&mix);
        f->mix=mix;return;
    }
    float dd=(want-s->drive)*(64.0f/(float)FS),dl=(level-s->out)*(64.0f/(float)FS),t[2],peak=0.0f;   /* (DRIVE glides: 16 ms) */
    uint32_t k[2];
    f->phase+=n*87652u;                                                 /* (the sway: 0.9 Hz, some 2.5 samples) */
    for(uint32_t c=0;c<2u;c++){
        float off=(float)SPL_LEN[c]+3.0f+(float)fx_sine(f->phase+c*0x40000000u)*(2.5f/32768.0f);
        k[c]=(uint32_t)off;t[c]=off-(float)k[c];
    }
    for(uint32_t i=0;i<n;i++){
        float in=(float)(fx_left[i]+fx_right[i])*(0.5f/32768.0f);
        s->drive+=dd;s->out+=dl;
        if(!f->decim){s->half=in;}
        else{
            float x=0.5f*(in+s->half),a=x<0.0f?-x:x,r[2],u[2];
            s->env*=0.99955f;if(a>s->env)s->env=a;                      /* (falls in 100 ms) */
            s->slow+=0.0009f*(s->env-s->slow);                          /* (follows in 50 ms) */
            s->rng^=s->rng<<13;s->rng^=s->rng>>17;s->rng^=s->rng<<5;
            float rise=s->env-1.6f*s->slow;                             /* (well over it: a hit, not a chord's beating) */
            if(rise>0.0f)x+=0.8f*rise*(float)(int32_t)s->rng*(1.0f/2147483648.0f);
            x=fx_bound(x*s->drive,3.0f);x=s->out*x*(27.0f+x*x)/(27.0f+9.0f*x*x);   /* (tanh's shape) */
            for(uint32_t c=0;c<2u;c++){s->hp[c]+=0.1204f*(x-s->hp[c]);x-=s->hp[c];}   /* (450 Hz, twice) */
            x=spl_diff(s,0,x);x=spl_diff(s,1,x);
            for(uint32_t c=0;c<2u;c++){                                 /* each spring's far end, damped from 4.7 kHz */
                float d0=(float)s->line[c][(s->w-k[c])&(SPL_N-1u)],d1=(float)s->line[c][(s->w-k[c]-1u)&(SPL_N-1u)];
                s->lp[c]+=0.74f*((d0+(d1-d0)*t[c])*(1.0f/SPL_ONE)-s->lp[c]);r[c]=s->lp[c]*s->g[c];
            }
            u[0]=x+r[0]+r[1];u[1]=x+r[0]-r[1];                          /* into both, turned: no energy made */
            for(uint32_t c=0;c<2u;c++){
                float q=spl_diff(s,2u+c,u[c]);
                for(uint32_t j=0;j<SPL_AP;j++){                         /* stretched over 2 samples in one, 3 in the other */
                    float *z=&s->ap[c][j][s->at[c]],d=*z,v=q-0.6f*d;
                    *z=v;q=d+0.6f*v;
                }
                if(++s->at[c]>=2u+c)s->at[c]=0;
                s->line[c][s->w]=spl_put(q);u[c]=q;
            }
            s->w=(s->w+1u)&(SPL_N-1u);
            f->rev_prev_l=f->rev_l;f->rev_prev_r=f->rev_r;
            float wl=u[0]+0.35f*u[1],wr=u[1]+0.35f*u[0],m=wl<0.0f?-wl:wl;
            if(m>peak)peak=m;
            f->rev_l=fx_reverb_softclip((int32_t)fx_bound(wl*(SPL_LVL*32768.0f),200000.0f));
            f->rev_r=fx_reverb_softclip((int32_t)fx_bound(wr*(SPL_LVL*32768.0f),200000.0f));
        }
        int32_t l=f->decim?fx_div_pow2(f->rev_prev_l+f->rev_l,1):f->rev_l,r=f->decim?fx_div_pow2(f->rev_prev_r+f->rev_r,1):f->rev_r;
        f->decim^=1u;
        fx_return(target,0,0,i,l,r,&mix);
    }
    f->mix=mix;
    if(any || peak>6e-4f)s->quiet=0;
    else if((s->quiet+=n)>=SPL_QUIET){                                  /* (-64 dB for 30 ms: cleared for the next hit) */
        memset(s,0,__builtin_offsetof(fx_splash_t,rng));s->drive=want;s->out=level;s->decay=0;
        f->rev_l=f->rev_r=f->rev_prev_l=f->rev_prev_r=0;
    }
}
#endif
static __attribute__((noinline,section(".audio_text"),aligned(16))) void fx_drive(fx_state_t *restrict f,uint32_t n,const int32_t *c,int32_t target)
{
    int32_t g=f->glide,k=f->echo,step=n?(int32_t)n:1,dg=(c[0]-g)/step,dk=(c[1]-k)/step,fold=f->character,mix=f->mix;
    uint32_t channels=f->mono?1u:2u;
    for(uint32_t i=0;i<n;i++){
        int32_t y[2];g+=dg;k+=dk;
        for(uint32_t ch=0;ch<channels;ch++){
            int32_t u=((ch?fx_right[i]:fx_left[i])*g)>>8,a=fx_reverb_softclip(u);
            int32_t p=(u+32768)&0x1FFFF,t=p<65536?p-32768:98304-p;      /* (the fold: a triangle, period 4 x 32768) */
            y[ch]=((a+(((t-a)*fold)>>7))*k)>>15;
        }
        fx_return(target,FX_DRIVE,f->mono,i,y[0],f->mono?y[0]:y[1],&mix);
    }
    f->glide=c[0];f->echo=c[1];f->mix=mix;
}
static inline __attribute__((always_inline)) int32_t fx_reverb_ap(fx_state_t *f,int16_t *mem,uint32_t k,int32_t x,uint32_t off)
{
    uint32_t pos=f->rev_ap[k];int32_t delayed=mem[off+pos];
    int32_t y=delayed-fx_reverb_mul(x,42598u); /* g = 0.65 */
    mem[off+pos]=(int16_t)fx_limit(x+fx_reverb_mul(y,42598u),-32767,32767);
    if(++pos>=RAL(k))pos=0;f->rev_ap[k]=(uint16_t)pos;
    return y;
}
/* Two running sums and eighth-rate differences implement a fifteen-tap
 * triangular /64 decimator without a full-rate multiply or sample ring.
 * Unsigned arithmetic deliberately wraps the integrators; their differences
 * recover the bounded input exactly. Echo/Room histories are free in Reverb.
 * The eighth-rate pole and a small compensation shelf retain musical mids. */
static inline __attribute__((always_inline)) int32_t fx_reverb_input(fx_state_t *f,int32_t mono)
{
    f->rev_input=(int32_t)((uint32_t)f->rev_input+(uint32_t)mono);
    f->rev_input2=(int32_t)((uint32_t)f->rev_input2+(uint32_t)f->rev_input);
    if(!f->decim){
        uint32_t comb=(uint32_t)f->rev_input2-(uint32_t)f->echo;
        f->echo=f->rev_input2;
        int32_t input=fx_div_pow2((int32_t)(comb-(uint32_t)f->damp[0]),6);
        f->damp[0]=(int32_t)comb;
        f->damp[1]=fx_div_pow2(f->damp[1]+7*input,3);
    }
    return f->damp[1];
}
static __attribute__((noinline,section(".dsp_text"))) void fx_reverb(fx_state_t *restrict f,int16_t *restrict mem,uint32_t n,const int32_t *drift,int32_t target)
{
    /* DEPTH retains more body on each round trip and raises the wet return.
     * Keep this work at FS/8: no additional delay memory or synth-rate DSP. */
    int32_t a=f->rev_input,b=f->rev_input2,previous=f->echo,difference=f->damp[0],low=f->damp[1];
    uint32_t phase=f->decim;
    int32_t mix=f->mix,tone=166+f->character*80/127,level=724+f->character*3;
#if TESS_SPRING
    const uint32_t spring=f->type==FX_SPRING;
    if(spring)tone=156+f->character*80/127;
#endif
#if TESS_FX_FULL
    tone=f->comb[0];                                    /* (fx_reverb_setup: the same damping at FS/2) */
#endif
    for(uint32_t i=0;i<n;i++){
        int32_t mono=fx_div_pow2(fx_left[i]+fx_right[i],1);
        a=(int32_t)((uint32_t)a+(uint32_t)mono);b=(int32_t)((uint32_t)b+(uint32_t)a);
        if(!phase){
            uint32_t comb=(uint32_t)b-(uint32_t)previous;previous=b;
            int32_t input=fx_div_pow2((int32_t)(comb-(uint32_t)difference),2u*FX_KSH);difference=(int32_t)comb;
            low=fx_div_pow2(low+7*input,3);input=low;
            /* Cheap rate-conversion compensation restores upper-mid body
             * without increasing the bass return or allocating another filter. */
            int32_t previous_input=f->damp[2];f->damp[2]=input;
            input+=fx_div_pow2(input-previous_input,2);
            int32_t v[8],x;uint32_t off=0;
            f->rev_dc+=((float)input-f->rev_dc)*(0.006f/(float)FX_KS);
            x=fx_limit(fx_div_pow2((int32_t)((float)input-f->rev_dc),2),-16000,16000);
            off=1610u*FX_KS;
            for(uint32_t k=0;k<4u;k++){x=fx_reverb_ap(f,mem,k,x,off);off+=RAL(k);}
#if TESS_SPRING
            if(spring){
                uint32_t at=SPR_AP_OFF,count=f->pos++;
                for(uint32_t k=0;k<7u;k++){
                    uint32_t len=SPR_AP_LEN[k]*FX_KS,p=count%len;int32_t delayed=mem[at+p];
                    int32_t y=delayed-fx_reverb_mul(x,47186u);   /* g = 0.72 */
                    mem[at+p]=(int16_t)fx_limit(x+fx_reverb_mul(y,47186u),-32767,32767);
                    x=y;at+=len;
                }
            }
#endif
            off=0;int32_t sum=0;
            for(uint32_t k=0;k<8u;k++){
                uint32_t pos=f->rev_pos[k];
                int32_t read=(int32_t)(pos+RL(k)-f->rev_span[k])-(drift[k]>>10);
                if(read<0)read+=RL(k);else if(read>=(int32_t)RL(k))read-=RL(k);
                uint32_t prev=read?read-1u:RL(k)-1u;
                int32_t y=mem[off+(uint32_t)read];
                y+=fx_div_pow2((mem[off+prev]-y)*(drift[k]&1023),10);
                /* Remove sub-bass on each round trip so a long tail cannot
                 * accumulate one booming low mode and duck the dry mix. */
                f->rev_bass[k]=fx_div_pow2(((1<<(6u+FX_KSL))-1)*f->rev_bass[k]+y,6u+FX_KSL);y-=f->rev_bass[k];
                f->rev_damp[k]=fx_div_pow2(f->rev_damp[k]*256+(y-f->rev_damp[k])*tone,8);
                v[k]=f->rev_damp[k];sum+=v[k];off+=RL(k);
            }
            int32_t l=fx_div_pow2(v[0]-v[1]+v[2]-v[3],1),r=fx_div_pow2(v[4]-v[5]+v[6]-v[7],1);
            /* Householder H = I - 2 uu': for eight equal weights, subtract
             * sum/4 from each line. Orthogonal mixing with one sum replaces
             * the nested Hadamard butterflies and their normalization multiply. */
            int32_t shared=fx_div_pow2(sum,2);
            off=0;
            for(uint32_t k=0;k<8u;k++){
                int32_t feedback=fx_reverb_mul(v[k]-shared,(uint32_t)f->rev_gain[k]);
                mem[off+f->rev_pos[k]]=(int16_t)fx_limit(feedback+((k&1u)?-x:x),-32767,32767);
                if(++f->rev_pos[k]>=RL(k))f->rev_pos[k]=0;off+=RL(k);
            }
            off=1768u*FX_KS;
            l=fx_reverb_ap(f,mem,4,l,off);off+=RAL(4);l=fx_reverb_ap(f,mem,5,l,off);off+=RAL(5);
            r=fx_reverb_ap(f,mem,6,r,off);off+=RAL(6);r=fx_reverb_ap(f,mem,7,r,off);
            /* Round only hot wet peaks; the dry signal remains untouched. */
            f->rev_prev_l=f->rev_l;f->rev_prev_r=f->rev_r;
            f->rev_l=fx_reverb_softclip(fx_div_pow2(l*level,8));f->rev_r=fx_reverb_softclip(fx_div_pow2(r*level,8));
        }
        int32_t l=f->rev_prev_l+fx_div_pow2((f->rev_l-f->rev_prev_l)*(phase+1u),FX_KSH);
        int32_t r=f->rev_prev_r+fx_div_pow2((f->rev_r-f->rev_prev_r)*(phase+1u),FX_KSH);
        fx_return(target,0,0,i,l,r,&mix);
        phase=(phase+1u)&(FX_KDEC-1u);
    }
    f->mix=mix;f->decim=(uint8_t)phase;f->rev_input=a;f->rev_input2=b;f->echo=previous;f->damp[0]=difference;f->damp[1]=low;
}
/* The filter inserts use a quarter-rate triangular decimator and pole,
 * independently per stereo side. Their Reverb histories are idle.
 * At most ceil(CTL/4) wet samples are staged; the dry audio stays at FS. */
static inline __attribute__((always_inline)) int32_t fx_filter_input(fx_state_t *f,uint32_t ch,int32_t x,uint32_t phase)
{
    int32_t *h=f->rev_damp+ch*4u;
    h[0]=(int32_t)((uint32_t)h[0]+(uint32_t)x);h[1]=(int32_t)((uint32_t)h[1]+(uint32_t)h[0]);
    if(!phase){
        uint32_t comb=(uint32_t)h[1]-(uint32_t)h[2];h[2]=h[1];
        int32_t input=fx_div_pow2((int32_t)(comb-(uint32_t)h[3]),4);h[3]=(int32_t)comb;
        f->rev_bass[ch]=fx_div_pow2(f->rev_bass[ch]+3*input,2);
    }
    return f->rev_bass[ch];
}
#if TESS_FX_FULL
/* the 8-track builds: the filter inserts at the full rate, no decimator: the input staged as it is, the wet returned
 * as it comes (SPIT's clip on each sample) */
static __attribute__((noinline,section(".dsp_text"))) uint32_t fx_down(fx_state_t *restrict f,uint32_t n)
{
    uint32_t channels=f->mono || f->type==FX_WIDTH?1u:2u;
    memcpy(fx_low_l,fx_left,n*sizeof *fx_low_l);
    if(channels==2u)memcpy(fx_low_r,fx_right,n*sizeof *fx_low_r);
    return n;
}
static __attribute__((noinline,section(".dsp_text"))) void fx_up(fx_state_t *f,uint32_t n,int32_t target)
{
    int32_t mix=f->mix,drive=1+f->character/8;
    for(uint32_t i=0;i<n;i++){
        int32_t l=fx_low_l[i],r=f->mono?l:fx_low_r[i];
        if(f->type==FX_SPIT){l=fx_reverb_softclip(fx_limit(l,-100000,100000)*drive);r=f->mono?l:fx_reverb_softclip(fx_limit(r,-100000,100000)*drive);}
        fx_return(target,f->type,f->mono,i,l,r,&mix);
    }
    f->mix=mix;
}
#else
static __attribute__((noinline,section(".dsp_text"))) uint32_t fx_down(fx_state_t *restrict f,uint32_t n)
{
    uint32_t count=0,channels=f->mono || f->type==FX_WIDTH?1u:2u;
    for(uint32_t ch=0;ch<channels;ch++){
        int32_t *input=ch?fx_right:fx_left,*output=ch?fx_low_r:fx_low_l,*h=f->rev_damp+ch*4u;
        int32_t a=h[0],b=h[1],previous=h[2],difference=h[3],low=f->rev_bass[ch];
        uint32_t phase=f->decim;count=0;
        for(uint32_t i=0;i<n;i++){
            a=(int32_t)((uint32_t)a+(uint32_t)input[i]);b=(int32_t)((uint32_t)b+(uint32_t)a);
            if(!phase){
                uint32_t comb=(uint32_t)b-(uint32_t)previous;previous=b;
                int32_t x=fx_div_pow2((int32_t)(comb-(uint32_t)difference),4);difference=(int32_t)comb;
                low=fx_div_pow2(low+3*x,2);output[count++]=low;
            }
            phase=(phase+1u)&3u;
        }
        h[0]=a;h[1]=b;h[2]=previous;h[3]=difference;f->rev_bass[ch]=low;
    }
    if(channels==1u){for(uint32_t k=0;k<4u;k++)f->rev_damp[4+k]=f->rev_damp[k];f->rev_bass[1]=f->rev_bass[0];}
    return count;
}
static __attribute__((noinline,section(".dsp_text"))) void fx_up(fx_state_t *f,uint32_t n,int32_t target)
{
    uint32_t phase=f->decim,count=0;int32_t mix=f->mix,drive=1+f->character/8;
    for(uint32_t i=0;i<n;i++){
        if(!phase){
            f->rev_prev_l=f->rev_l;f->rev_prev_r=f->rev_r;
            int32_t l=fx_low_l[count],r=f->mono?l:fx_low_r[count];count++;
            if(f->type==FX_SPIT){l=fx_reverb_softclip(fx_limit(l,-100000,100000)*drive);r=fx_reverb_softclip(fx_limit(r,-100000,100000)*drive);}
            f->rev_l=l;f->rev_r=r;
        }
        int32_t l=f->rev_prev_l+fx_div_pow2((f->rev_l-f->rev_prev_l)*(phase+1u),2);
        int32_t r=f->mono?l:f->rev_prev_r+fx_div_pow2((f->rev_r-f->rev_prev_r)*(phase+1u),2);
        fx_return(target,f->type,f->mono,i,l,r,&mix);phase=(phase+1u)&3u;
    }
    f->decim=(uint8_t)phase;f->mix=mix;
}
#endif
static __attribute__((noinline,section(".dsp_text"))) void fx_copy(fx_state_t *f,uint32_t n)
{
    uint32_t mono=(f->type<=FX_ECHO && f->type!=FX_WIDTH) || f->type>=FX_FILTER;
    for(uint32_t i=0;i<n;i++){
        fx_dry_l[i]=fx_left[i];fx_dry_r[i]=fx_right[i];if(fx_left[i]!=fx_right[i])mono=0;
    }
    /* Fold only equal signals AND equal histories. Panning/spread transitions
     * keep their stereo tails; returning to mono never resets a filter. */
    for(uint32_t k=0;k<4u && mono;k++)if(f->q[0][k].z1!=f->q[1][k].z1 || f->q[0][k].z2!=f->q[1][k].z2 || f->rev_damp[k]!=f->rev_damp[4+k])mono=0;
    if(f->rev_bass[0]!=f->rev_bass[1] || f->rev_l!=f->rev_r || f->rev_prev_l!=f->rev_prev_r)mono=0;
#if MELODEE_HW_EQ
    if(fx_hw_status==1)mono=0; /* hardware histories are held in its rows */
#endif
    f->mono=(uint8_t)mono;
}
static __attribute__((noinline,section(".dsp_text"))) void fx_pan(track_t *t,int32_t *b,uint32_t n)
{
    if(!spread_on){
        for(uint32_t i=0;i<n;i++)fx_left[i]=fx_right[i]=fx_limit(b[i],-65536,65536);
        return;
    }
    int32_t pan=0,s=spread_on?(t->p[P_SPRD]+1)>>1:0;
    int32_t pa=fx_limit(pan-s,-64,63),pb=fx_limit(pan+s,-64,63);
    int32_t gla=4096-(pa>0?pa*64:0),gra=4096+(pa<0?pa*64:0),glb=4096-(pb>0?pb*64:0),grb=4096+(pb<0?pb*64:0);
    for(uint32_t i=0;i<n;i++){
        int32_t a=spread_on?spread_buf[i]:fx_div_pow2(b[i],1),c=b[i]-a;
        a=fx_limit(a,-262143,262143);c=fx_limit(c,-262143,262143);
        fx_left[i]=fx_limit(fx_div_pow2(a*gla+c*glb,12),-65536,65536);fx_right[i]=fx_limit(fx_div_pow2(a*gra+c*grb,12),-65536,65536);
    }
}
/* Position the finished track once. A mono engine stays mono through its
 * filter chain even when PAN is slightly off centre; stereo effects and
 * genuine engine spread retain their independent channels and tails. */
static __attribute__((noinline,section(".audio_text"),aligned(16))) void fx_post_pan(track_t *t,uint32_t n)
{
    int32_t pan=t->p[P_PAN];if(!pan)return;
    int32_t gl=4096-(pan>0?pan*64:0),gr=4096+(pan<0?pan*64:0);
    for(uint32_t i=0;i<n;i++){
        fx_left[i]=fx_scale(fx_left[i],(uint32_t)gl*16u);fx_right[i]=fx_scale(fx_right[i],(uint32_t)gr*16u);
    }
}
static __attribute__((noinline,section(".audio_text"),aligned(16))) void fx_zero(fx_state_t *f)
{
    typedef uint32_t word_t __attribute__((may_alias));word_t *words=(word_t *)f;for(uint32_t k=0;k<sizeof *f/4u;k++)words[k]=0;
}
static __attribute__((noinline)) void *fx_memory(uint32_t id,uint32_t bytes){return resource_get(id,bytes);}
static __attribute__((noinline,section(".audio_text"),aligned(16))) int fx_active(const track_t *t)
{
    uint32_t ti=(uint32_t)(t-trk);
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    if(fx_profile_track(ti))return 1;
#endif
    for(uint32_t slot=0;slot<FX_SLOTS;slot++){
        uint32_t base=P_FXTYPE+slot*FX_PARAMS;
        if((t->p[base] && t->p[base+1u]) || fx_state[ti*FX_SLOTS+slot].mix)return 1;
    }
    return 0;
}
typedef struct {fx_state_t *f;int16_t *mem;int32_t target;uint8_t active;} fx_plan_t;
/* CPU0 owns allocation, releases and control snapshots. A worker receives
 * only fixed handles, preventing a retired worker from interrupting the arena. */
static void fx_slot_prepare(fx_plan_t *plan,uint32_t si,const int16_t *p)
{
    plan->active=0;
    uint32_t type=(uint32_t)fx_limit(p[0],0,FX_COUNT-1);
    fx_state_t *f=&fx_state[si];
    int32_t amount=fx_limit(p[1],0,127);
    int32_t target=type?(amount+(amount==127))*256:0;
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    uint32_t slot=si%FX_SLOTS;
    uint32_t bus=fx_profile_control>>30u,profiling=bus?si/FX_SLOTS==NPART:si/FX_SLOTS<NPART && fx_profile_track(si/FX_SLOTS);
    if(bus && si/FX_SLOTS<NPART){type=0;target=0;}
    if(profiling){type=(fx_profile_control>>(slot*4u))&15u;target=type?(bus?32768:100*256):0;}
#endif
    if(f->type && type && f->type!=type && f->mix)target=0;
    if(!target && !f->mix){
        if(f->type || resource[RES_FX0+si].size){resource[RES_FX0+si].size=0;fx_zero(f);}
        return;
    }
    if(f->epoch!=fx_epoch || (type && f->type!=type && !f->mix)){
        resource[RES_FX0+si].size=0;fx_zero(f);
        f->epoch=fx_epoch;f->type=(uint8_t)type;f->rng=(int32_t)(0x73a9825du+si*997u);
    }
    f->rate=(int16_t)fx_limit(p[2],0,type==FX_ECHO || FX_IS_PECHO(type)?ECHO_TIME_MAX:127);f->character=(int16_t)fx_limit(p[3],0,127);
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    if(profiling){f->rate=(fx_profile_control>>12u)&127u;f->character=(fx_profile_control>>19u)&127u;}
#endif
    if(FX_IS_ECHO(f->type) || FX_IS_PECHO(f->type))f->rev_input=fx_echo_want(f);   /* (the delay to glide to: fx_time runs from SRAM) */
    int16_t *mem=0;
    if(FX_MEMORY(f->type)){
        uint32_t bytes=f->type==FX_CHORUS?FX_CHORUS_BYTES:f->type==FX_ROOM?2048u*FX_TS:FX_IS_TANK(f->type)?FX_REVERB_BYTES:
#if TESS_PECHO
                     f->type==FX_PITCH?(fx_ring(f)+PE_N)*2u:
#endif
#if TESS_SPLASH
                     f->type==FX_SPLASH?sizeof(fx_splash_t):
#endif
                     fx_ring(f)*2u;
        if(!f->failed && !resource[RES_FX0+si].size){
            void *(*volatile allocate)(uint32_t,uint32_t)=fx_memory;mem=allocate(RES_FX0+si,bytes);if(!mem)f->failed=1;
        }else if(resource[RES_FX0+si].size)mem=resource[RES_FX0+si].ptr;
        if(!mem){f->mix=0;return;}
    }
    plan->f=f;plan->mem=mem;plan->target=target;plan->active=1;
}
static __attribute__((noinline,section(".audio_text"),aligned(16))) int fx_slot_run(const fx_plan_t *plan,uint32_t n)
{
    if(!plan->active)return 0;
    fx_state_t *f=plan->f;int16_t *mem=plan->mem;int32_t target=plan->target;
    if(fx_time_asleep(f,n,target))return 1;
    void (*volatile copy)(fx_state_t *,uint32_t)=fx_copy;copy(f,n);
    if(f->type==FX_FILTER){
        float c[3];void (*volatile design)(const fx_state_t *,float *)=fx_svf_design;design(f,c);
        if(!f->age){f->q[0][1].b0=c[0];f->q[0][1].b1=c[1];f->q[0][1].b2=c[2];f->age=1;}
        void (*volatile run)(fx_state_t *,uint32_t,const float *,int32_t)=fx_svf;run(f,n,c,target);
    }else if(f->type==FX_DRIVE){
        int32_t c[2];void (*volatile design)(fx_state_t *,int32_t *)=fx_drive_design;design(f,c);
        void (*volatile run)(fx_state_t *,uint32_t,const int32_t *,int32_t)=fx_drive;run(f,n,c,target);
    }else if(f->type==FX_CHORUS){
        if(!n)return 1;
        if(!f->age){f->rev_l=f->rev_r=256*65536;f->age=1;}
        f->phase+=LFO_INC[f->rate]*n/CTL;
        int32_t depth=f->character*2,delay=256*65536+fx_sine(f->phase)*depth;
        int32_t step[2]={(delay-f->rev_l)/(int32_t)n,(512*65536-delay-f->rev_r)/(int32_t)n};
        void (*volatile run)(fx_state_t *,int16_t *,uint32_t,const int32_t *,int32_t)=fx_chorus;run(f,mem,n,step,target);
    }else if(FX_IS_TANK(f->type)){
        /* Design the slow drift beside the other block-rate coefficients,
         * keeping sine lookup calls outside the small SRAM sample kernel. */
        int32_t drift[8];for(uint32_t k=0;k<8u;k++)drift[k]=fx_sine(f->phase*(k+1u)+k*0x23456789u)*f->character/1024*(int32_t)FX_KS;
        f->phase+=n*11380u;void (*volatile setup)(fx_state_t *)=fx_reverb_setup;setup(f);
        void (*volatile run)(fx_state_t *,int16_t *,uint32_t,const int32_t *,int32_t)=fx_reverb;run(f,mem,n,drift,target);
    }
#if TESS_PECHO
    else if(FX_IS_PECHO(f->type)){void (*volatile run)(fx_state_t *,int16_t *,uint32_t,int32_t)=fx_pecho;run(f,mem,n,target);}
#endif
#if TESS_RCRUSH
    else if(f->type==FX_RING || f->type==FX_CRUSH){void (*volatile run)(fx_state_t *,uint32_t,int32_t)=fx_rcrush;run(f,n,target);}
#endif
#if TESS_SPLASH
    else if(f->type==FX_SPLASH){void (*volatile run)(fx_state_t *,void *,uint32_t,int32_t)=fx_splash;run(f,mem,n,target);}
#endif
    else if(f->type>=FX_ECHO){void (*volatile run)(fx_state_t *,int16_t *,uint32_t,int32_t)=fx_time;run(f,mem,n,target);}
    else {
        if(f->type==FX_TAPE){void (*volatile design)(fx_state_t *,uint32_t)=fx_tape_design;design(f,n);}
        else {if(!fx_hw_status){void (*volatile probe)(void)=fx_probe;probe();}void (*volatile design)(fx_state_t *,uint32_t)=fx_design;design(f,n);}
        uint32_t (*volatile down)(fx_state_t *,uint32_t)=fx_down;uint32_t count=down(f,n);
        if(f->type==FX_TAPE){void (*volatile run)(fx_state_t *,int32_t *,int32_t *,uint32_t)=fx_tape;run(f,fx_low_l,fx_low_r,count);}
        else {
            void (*volatile run)(fx_state_t *,uint32_t,int32_t *,uint32_t)=fx_filter;
            run(f,0,fx_low_l,count);
            if(f->mono){for(uint32_t k=0;k<4u;k++){f->q[1][k].z1=f->q[0][k].z1;f->q[1][k].z2=f->q[0][k].z2;}}
            else if(f->type!=FX_WIDTH)run(f,1,fx_low_r,count);
        }
        void (*volatile up)(fx_state_t *,uint32_t,int32_t)=fx_up;up(f,n,target);
    }
    return 1;
}
static __attribute__((noinline,section(".audio_text"),aligned(16))) int fx_slot_values(uint32_t si,const int16_t *p,uint32_t n)
{
    fx_plan_t plan;void (*volatile prepare)(fx_plan_t *,uint32_t,const int16_t *)=fx_slot_prepare;prepare(&plan,si,p);
    int (*volatile run)(const fx_plan_t *,uint32_t)=fx_slot_run;return run(&plan,n);
}
static __attribute__((noinline,section(".audio_text"),aligned(16))) int fx_process_impl(track_t *t,int32_t *b,uint32_t n)
{
    uint32_t ti=(uint32_t)(t-trk);
    if(!fx_active(t)){
        for(uint32_t slot=0;slot<FX_SLOTS;slot++){
            uint32_t si=ti*FX_SLOTS+slot;
            if(fx_state[si].type || resource[RES_FX0+si].size){resource[RES_FX0+si].size=0;fx_zero(&fx_state[si]);}
        }
        return 0;
    }
    void (*volatile pan)(track_t *,int32_t *,uint32_t)=fx_pan;pan(t,b,n);
    int active=0;for(uint32_t slot=0;slot<FX_SLOTS;slot++)active|=fx_slot_values(ti*FX_SLOTS+slot,t->p+P_FXTYPE+slot*FX_PARAMS,n);
    fx_post_pan(t,n);return active;
}
static inline int fx_process(track_t *t,int32_t *b,uint32_t n)
{
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    uint32_t ti=(uint32_t)(t-trk),on=!(fx_profile_control>>30u) && fx_profile_track(ti),start=0;
    if(on){for(uint32_t i=0;i<n;i++)b[i]=((i&8u)?-8000:8000)+(int32_t)i*97;start=fm1_ticks();}
#endif
    int result=fx_process_impl(t,b,n);
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    if(on){uint32_t elapsed=fm1_ticks()-start;fx_profile_ticks[ti]+=elapsed;if(elapsed>fx_profile_max[ti])fx_profile_max[ti]=elapsed;fx_profile_blocks[ti]++;}
#endif
    return result;
}

/* Shared send/return: one chain or three independent post-fader buses. CPU0 and CPU1 never
 * access this workspace concurrently; join before events or flash IO. */
static int32_t fx_send_l[CTL],fx_send_r[CTL];
static int32_t fx_send_extra_l[FX_SLOTS-1u][CTL],fx_send_extra_r[FX_SLOTS-1u][CTL];
static int32_t fx_bus_sum_l[CTL],fx_bus_sum_r[CTL];
static uint8_t fx_bus_separate;
static int32_t fx_bus_slot_mix[FX_SLOTS];
static uint32_t fx_bus_n;
#if TESS_DUB
static uint8_t dub_slots=1u;    /* the sends a THROW opens (fx_bus_settings): SPLIT's echo slots (none: slot 1's),
                                 * CHAIN's one send */
#endif
static inline __attribute__((always_inline)) uint32_t fx_send_gain(const track_t *t)
{
#if TESS_DUB
    if(((dub_throw|DUB_FL_THROW)>>(uint32_t)(t-trk)&1u) && (dub_slots&1u))return 65536u;   /* (THROW, FLOURISH's ECHO: in
                                                                                 * full, 127) */
#endif
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    if(fx_profile_control>>30u && fx_profile_track((uint32_t)(t-trk)))return 65536u;
#endif
    return (uint32_t)(t->p[P_FXSEND]+(t->p[P_FXSEND]==127))*512u;
}
static int fx_bus_result,fx_bus_pending;
#if MELODEE_AUDIO_PROFILE
static uint32_t fx_audio_ticks,fx_audio_ready;
#endif
static int32_t fx_bus_mix,fx_bus_target;
static fx_plan_t fx_bus_plan[FX_SLOTS];
/* the send effects' settings for this block: song.g's SEND FX 1..3 and RETURN as the mods move them (cord.c
 * cord_fx_bus); fx_bus_active, before anything reads them */
#define FX_BUS_G (G_FXRETURN-G_MFXTYPE+1)
static int16_t fx_bus_g[FX_BUS_G];
static void fx_bus_settings(void)
{
    memcpy(fx_bus_g,song.g+G_MFXTYPE,sizeof fx_bus_g);
    if(cord_gmask)cord_fx_bus(fx_bus_g);
#if TESS_DUB
    uint32_t m=0;
    for(uint32_t slot=0;slot<FX_SLOTS;slot++){
        int16_t *g=fx_bus_g+slot*FX_PARAMS;
        if(!FX_IS_ECHO(g[0]))continue;
        m|=1u<<slot;
        if(((dub_throw && dub_throw_fb) || DUB_FL_FB) && g[3]<DUB_THROW_FB)g[3]=DUB_THROW_FB;   /* (THROW + REPEAT, ECHO
                                                                     * at HEAT 3: the echo's REPEAT up) */
    }
    dub_slots=(uint8_t)(song.g[G_FXMODE] && m?m:1u);
#endif
}
/* Fade the return before changing topology, then reset only the global histories.
 * Inserts keep their state; separate send levels survive a round trip to CHAIN. */
static void fx_bus_select(void)
{
    uint8_t separate=song.g[G_FXMODE]!=0;
    if(separate==fx_bus_separate || fx_bus_mix)return;
    fx_bus_separate=separate;
    memset(fx_bus_slot_mix,0,sizeof fx_bus_slot_mix);
    for(uint32_t slot=0;slot<FX_SLOTS;slot++)fx_state[NPART*FX_SLOTS+slot].epoch=fx_epoch-1u;
}
static void fx_bus_kernel(void *unused)
{
    AP_START(audio_fx_start);
    (void)unused;fx_bus_result=0;
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    uint32_t on=fx_profile_control>>30u,start=on?fm1_ticks():0;
#endif
    if(fx_bus_separate){
        memset(fx_bus_sum_l,0,fx_bus_n*sizeof *fx_bus_sum_l);memset(fx_bus_sum_r,0,fx_bus_n*sizeof *fx_bus_sum_r);
        for(uint32_t slot=0;slot<FX_SLOTS;slot++){
            if(!fx_bus_plan[slot].active){fx_bus_slot_mix[slot]=0;continue;}
            const int32_t *l=slot?fx_send_extra_l[slot-1u]:fx_send_l,*r=slot?fx_send_extra_r[slot-1u]:fx_send_r;
            memcpy(fx_left,l,fx_bus_n*sizeof *l);memcpy(fx_right,r,fx_bus_n*sizeof *r);
            fx_bus_result|=fx_slot_run(&fx_bus_plan[slot],fx_bus_n);
            int32_t gain=fx_bus_slot_mix[slot],target=fx_bus_plan[slot].target?32768:0;
            for(uint32_t i=0;i<fx_bus_n;i++){
                if(gain!=target)gain+=fx_limit(target-gain,-128,128);
                fx_bus_sum_l[i]+=fx_scale(fx_left[i],(uint32_t)gain*2u);fx_bus_sum_r[i]+=fx_scale(fx_right[i],(uint32_t)gain*2u);
            }
            fx_bus_slot_mix[slot]=gain;
        }
        memcpy(fx_left,fx_bus_sum_l,fx_bus_n*sizeof *fx_left);memcpy(fx_right,fx_bus_sum_r,fx_bus_n*sizeof *fx_right);
    }else for(uint32_t slot=0;slot<FX_SLOTS;slot++)fx_bus_result|=fx_slot_run(&fx_bus_plan[slot],fx_bus_n);
#if MELODEE_AUDIO_PROFILE
    fx_audio_ticks=AUDIO_PROFILE_TICKS()-audio_fx_start;fx_audio_ready=1;
#endif
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    if(on){uint32_t elapsed=fm1_ticks()-start+fx_profile_bus_setup;fx_profile_ticks[0]+=elapsed;if(elapsed>fx_profile_max[0])fx_profile_max[0]=elapsed;fx_profile_blocks[0]++;}
#endif
}
static int fx_bus_active(void)
{
    uint32_t base=NPART*FX_SLOTS;
    fx_bus_settings();
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    if(fx_profile_control>>30u)return 1;
#endif
    for(uint32_t slot=0;slot<FX_SLOTS;slot++)if((fx_bus_g[slot*FX_PARAMS] && fx_bus_g[slot*FX_PARAMS+1u]) || fx_state[base+slot].mix)return 1;
    for(uint32_t slot=0;slot<FX_SLOTS;slot++)if(fx_state[base+slot].type || resource[RES_FX0+base+slot].size){resource[RES_FX0+base+slot].size=0;fx_zero(&fx_state[base+slot]);}
    return 0;
}
static void fx_bus_start(uint32_t n)
{
#if MELODEE_AUDIO_PROFILE
    fx_audio_ready=0;fx_audio_ticks=0;
#endif
    fx_bus_select();
    fx_bus_result=fx_bus_pending=0;fx_bus_target=0;fx_bus_n=n;if(!fx_bus_active())return;
    AP_START(audio_start);
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    uint32_t start=fm1_ticks();
#endif
    for(uint32_t slot=0;slot<FX_SLOTS;slot++)fx_slot_prepare(&fx_bus_plan[slot],NPART*FX_SLOTS+slot,fx_bus_g+slot*FX_PARAMS);
    for(uint32_t slot=0;slot<FX_SLOTS;slot++)if(fx_bus_plan[slot].active && fx_bus_plan[slot].target){
        int32_t amount=fx_limit(fx_bus_g[G_FXRETURN-G_MFXTYPE],0,127);fx_bus_target=(amount+(amount==127))*256;break;
    }
    if((song.g[G_FXMODE]!=0)!=fx_bus_separate)fx_bus_target=0;
    /* A later allocation may compact earlier handles; snapshot pointers only
     * after all three preparations have completed. */
    for(uint32_t slot=0;slot<FX_SLOTS;slot++)if(fx_bus_plan[slot].active && FX_MEMORY(fx_bus_plan[slot].f->type))fx_bus_plan[slot].mem=resource[RES_FX0+NPART*FX_SLOTS+slot].ptr;
    for(uint32_t i=0;i<n;i++){fx_left[i]=fx_send_l[i];fx_right[i]=fx_send_r[i];}
    AP_END(AP_FX,audio_start);
#if defined(MELODEE_FX_PROFILE) && MELODEE_FX_PROFILE && defined(FM1_IRQ_TARGET)
    fx_profile_bus_setup=fm1_ticks()-start;
#endif
#if MELODEE_DUAL_CORE && !MELODEE_HW_EQ
    if(audio_worker_submit(fx_bus_kernel,0)){fx_bus_pending=1;return;}
#endif
    fx_bus_kernel(0);
}
static void fx_bus_join(void)
{
#if MELODEE_DUAL_CORE
    if(fx_bus_pending && !audio_worker_join()){fx_bus_result=0;fx_bus_mix=0;for(uint32_t slot=0;slot<FX_SLOTS;slot++)fx_state[NPART*FX_SLOTS+slot].epoch=fx_epoch-1u;}
#endif
    fx_bus_pending=0;
#if MELODEE_AUDIO_PROFILE
    if(fx_audio_ready){audio_profile_add(AP_FX,fx_audio_ticks);fx_audio_ready=0;}
#endif
}
