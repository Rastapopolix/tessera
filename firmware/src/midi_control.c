/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from MIDI control contribution by ChanceTheMaker (2026).
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Shared USB/TRS channel controls. Included by seq.c after its input helpers.
 * USB and TRS intentionally share channel state, matching the existing routing.
 * A synth part has one live bend/wheel state; channels assigned to the same part
 * share it (last controller wins). Drum hits ignore bend and sustain. CC1 keeps the existing matrix routing. */
typedef struct {
    int16_t bend;                           /* signed 14-bit value, zero = centre */
    uint8_t wheel, pedal, targets;
    uint8_t owned[NTRK];                    /* held/pedal notes per track, at most 128 per channel */
    uint8_t ready, semis, cents;
    uint8_t rpn_msb, rpn_lsb;
#if TESS_MPE
    uint8_t at, sl;                         /* its last channel pressure and CC74: an MPE note's start (voice.c) */
#endif
} midi_channel_t;
static midi_channel_t midi_ch[16];
#if TESSERA_MIDI_ONLY
/* GLO > THRU (Tessera MIDI; core.h G_THRU ..): MIDI IN out again. TRACK (as MENU > NOTES THRU was, the default): a note
 * goes out as the keys' do (midi_out_key), on the channel of the track it plays, through its TRANSPOSE and MIDI FX and
 * to its PORT; with PASS, a controller, bend, pressure or Program Change goes out on that track's channel and PORT.
 * RAW (midi_thru_raw, seq.c, as each comes): as it came, on its own channel or CH's, to every device on the USB host but
 * the one it came from. FROM: one input only (mi_dev). OFF where a DAW sends the FM-1's notes back (a loop). The clock
 * is not passed on (CLOCK OUT). settings_in_out: NOTES THRU as older firmware saved it (settings_persist.c) */
static uint8_t settings_in_out = 1;
#define IN_OUT_OFF_TAG 0x1Fu
static uint8_t mi_dev;                                  /* the event's input (seq.c): 1 USB, 2 TRS, 3..6 the host's DEV 1..4 */
static int thru_from(void) { return !song.g[G_THRUFROM] || (uint32_t)song.g[G_THRUFROM] == mi_dev; }
static int thru_pass(uint32_t st)                       /* st: the status's kind, 0x80 .. 0xE0 */
{
    uint32_t p = (uint32_t)song.g[G_THRUPASS];
    return st <= 0x90u ? 1 : st == 0xB0u ? p >= 1u : st == 0xE0u || st == 0xD0u ? p >= 2u : p >= 3u;
}
static int thru_track(void) { return song.g[G_THRU] == THRU_TRACK && thru_from(); }
static void midi_thru_track(const track_t *t, uint32_t st, uint32_t d1, uint32_t d2);   /* (midi_out.c) */
/* MODS' learn (ui_cords.c cu_learn_tick): with a CC mod picked and OCT- held, the next CC that comes is taken (it plays
 * nothing) as the mod's number and channel: move a knob on the gear it should play */
static volatile uint8_t cu_learn_on;
static volatile int16_t cu_learn_got = -1;             /* the CC taken, its number | channel << 8 (-1: none) */
#endif
/* A note's owner, a nibble per note (two notes a byte): bits 0..2 track + 1, bit 3 key released, held by its
 * channel's pedal. mn_get / mn_set speak the byte form: track + 1, MIDI_PEDAL_NOTE */
#if CORE_TRACKS > 4
static uint8_t midi_sel_on[16][128] TM_POOL;       /* (8 tracks: track + 1 needs four bits, a byte per note) */
#else
static uint8_t midi_sel_on[16][64];
#endif
static uint16_t midi_owners[NTRK];           /* avoids rescanning all 2048 entries for CC123 */
#define MIDI_PEDAL_NOTE 0x80u
#if CORE_TRACKS > 4
static uint32_t mn_get(uint32_t ch, uint32_t note) { return midi_sel_on[ch][note & 127u]; }
static void mn_set(uint32_t ch, uint32_t note, uint32_t v)
{
    midi_sel_on[ch][note & 127u] = (uint8_t)((v & 15u) | (v & MIDI_PEDAL_NOTE));
}
#else
_Static_assert(NTRK < 8u, "a note's owner fits three bits");
static uint32_t mn_get(uint32_t ch, uint32_t note)
{
    uint32_t v = (uint32_t)(midi_sel_on[ch][note >> 1] >> ((note & 1u) * 4u)) & 15u;
    return (v & 7u) | (v & 8u ? MIDI_PEDAL_NOTE : 0u);
}
static void mn_set(uint32_t ch, uint32_t note, uint32_t v)
{
    uint8_t *b = &midi_sel_on[ch][note >> 1];
    uint32_t s = (note & 1u) * 4u, n = (v & 7u) | (v & MIDI_PEDAL_NOTE ? 8u : 0u);
    *b = (uint8_t)((*b & ~(15u << s)) | n << s);
}
#endif

static midi_channel_t *midi_channel(uint32_t ch)
{
    midi_channel_t *c = &midi_ch[ch];
    if (!c->ready) {
        c->semis = 2;
        c->rpn_msb = c->rpn_lsb = 127;
        c->ready = 1;
    }
    return c;
}

static uint32_t midi_targets(uint32_t ch)
{
    track_t *t = midi_track(ch);
    return midi_channel(ch)->targets | (t ? 1u << trk_index(t) : 0u);
}

static void midi_expression(track_t *t, const midi_channel_t *c)
{
    int32_t range = ((int32_t)c->semis * 100 + c->cents) * 256 / 100;
    if (drum_track(t))
        return;
    midi_bend_target[trk_index(t)] = (int32_t)c->bend * range / (c->bend < 0 ? 8192 : 8191);
    t->bend_raw = c->bend;                        /* (FM6 bends by its own range: its DX7 function settings) */
}

#if TESS_MPE
/* channel ch's bend as its own notes take it (TESS_MPE): Q8 semitones by its RPN 0 range (MPE's members: 48) */
static int32_t mpe_bend_q8(uint32_t ch)
{
    const midi_channel_t *c = midi_channel(ch);
    int32_t range = ((int32_t)c->semis * 100 + c->cents) * 256 / 100;
    return (int32_t)c->bend * range / (c->bend < 0 ? 8192 : 8191);
}
/* the notes that came in on channel ch bend by its bend (key < 0) */
static void mpe_bend_channel(uint32_t ch)
{
    uint32_t i, k;
    int32_t b = mpe_bend_q8(ch);
    for (i = 0; i < NPART; i++)
        for (k = 0; k < NVOICE; k++)
            if (trk[i].v[k].active && trk[i].v[k].mch == ch + 1u) trk[i].v[k].mbt = (int16_t)b;
}
#endif

static void midi_expression_channel(uint32_t ch)
{
    uint32_t i, mask = midi_targets(ch);
    for (i = 0; i < NPART; i++)
        if (mask & (1u << i))
            midi_expression(&trk[i], midi_channel(ch));
#if TESS_MPE
    mpe_bend_channel(ch);
#endif
}

/* a MIDI note of track t sounds note: one played as itself, or a tone of one played as a chord (chord.c) */
static int midi_note_held(const track_t *t, uint32_t note)
{
    uint32_t ch, id = trk_index(t) + 1u;
    for (ch = 0; ch < 16u; ch++)
        if ((mn_get(ch, note) & 0x7Fu) == id && !mchord_of(ch, note, id))
            return 1;
    return mchord_held(id, note);
}

/* a key held on track t sounds note (the key's own note, or a tone of its chord) */
static int midi_local_held(const track_t *t, uint32_t note)
{
    uint32_t k, i;
    for (k = 0; k < 27u; k++)
        if (kb_chn[k] && kb_trk[k] == trk_index(t))
            for (i = 0; i < kb_chn[k]; i++)
                if (kb_chord[k][i] == note)
                    return 1;
    return 0;
}

static void midi_release(uint32_t ch, uint32_t note)
{
    uint32_t id = mn_get(ch, note) & 0x7Fu;
    mn_set(ch, note, 0);
    if (id) {
        midi_owners[id - 1u]--;
        if (!--midi_ch[ch].owned[id - 1u])
            midi_ch[ch].targets &= (uint8_t)~(1u << (id - 1u));
    }
    if (id) {
        step_midi_edge(id - 1u, 0, 0, ch, note);
        mchord_t *m = mchord_of(ch, note, id);
        uint8_t nn[CHORD_MAX];
        uint32_t n = 1, i;
        nn[0] = (uint8_t)note;
        if (m) {                                  /* a chord: exactly the notes it started */
            n = m->n;
            for (i = 0; i < n; i++)
                nn[i] = m->note[i];
            m->id = 0;
        }
        for (i = 0; i < n; i++) {
            if (!midi_local_held(&trk[id - 1u], nn[i])) {
#if TESSERA_MIDI_ONLY                                     /* (NOTES THRU: the off even if it was switched OFF since) */
                if (!midi_note_held(&trk[id - 1u], nn[i])) midi_out_key(&trk[id - 1u], nn[i], 0);
#endif
                input_off(&trk[id - 1u], nn[i]);  /* input_off also checks other MIDI owners */
            }
        }
    }
}

/* a MIDI note-on (ch, note) of track t: through the scale layouts (seq.c midi_map), then its chord (chord.c) or the
 * note alone. A note another key or MIDI note holds already sounds: not started again. What it plays is kept (an
 * mchord) whenever that is not the note itself, so the note-off ends exactly that. 0: it plays nothing */
static int midi_play(track_t *t, uint32_t ch, uint32_t note, uint32_t vel)
{
    uint8_t nn[CHORD_MAX];
    uint32_t m = midi_map(t, note), n, i, f = 0;
    if (m == KB_SILENT)
        return 0;
    n = chord_build(t, m, nn);
    if (n > 1u || nn[0] != note)
        for (f = 0; f < MCHORD_N && mchord[f].id; f++)
            ;
    if (f == MCHORD_N) {                          /* no room to keep a chord: the note alone, if it is itself */
        if (m != note)
            return 0;
        n = 1;
        nn[0] = (uint8_t)note;
    }
    for (i = 0; i < n; i++) {
        step_midi_edge(trk_index(t), nn[i], 1, ch, note);   /* (SEQ > STEP: the cursor step) */
        if (!midi_note_held(t, nn[i]) && !midi_local_held(t, nn[i])) {
            input_on(t, nn[i], vel);
#if TESSERA_MIDI_ONLY
            if (thru_track()) midi_out_key(t, nn[i], vel);   /* (THRU TRACK) */
#endif
        }
    }
    if (n > 1u || nn[0] != note) {
        mchord_t *m = &mchord[f];
        m->ch = (uint8_t)ch;
        m->src = (uint8_t)note;
        m->n = (uint8_t)n;
        for (i = 0; i < n; i++)
            m->note[i] = nn[i];
        m->id = (uint8_t)(trk_index(t) + 1u);
    }
    return 1;
}

#if TESS_OXI
/* KEY TRNS's RUN (G_KRUN): the keys held on IN, a bit each. HELD and none held while playing: a note of a track KEY TRNS
 * moves (not the drums, not ATLAS) does not start (voice.c trk_note_on), unless it is a key held live on the track;
 * the sequencer runs on underneath, so the tracks come back on their beat. The last key up ends what they sound */
static uint32_t krun_keys[4];
static int krun_moves(const track_t *t, uint32_t tr)
{
    return tr < TESSERA_TRACKS && !drum_track(t) && tessera.mode[tr] != TESS_ENG_GRIDS;
}
static int krun_shut(const track_t *t, uint32_t note)
{
    uint32_t tr = trk_index(t);
    if (!song.g[G_KRUN] || !song.playing || !song.g[G_KTRNIN] || (krun_keys[0] | krun_keys[1] | krun_keys[2] | krun_keys[3]))
        return 0;
    if (tr >= NTRK || !krun_moves(t, tr)) return 0;
    return !(live_held[tr][(note & 127u) >> 5] & (1u << (note & 31u)));
}
static void krun_key(uint32_t note, uint32_t vel)
{
    uint32_t k, any;
    note &= 127u;
    if (vel) { krun_keys[note >> 5] |= 1u << (note & 31u); return; }
    krun_keys[note >> 5] &= ~(1u << (note & 31u));
    any = krun_keys[0] | krun_keys[1] | krun_keys[2] | krun_keys[3];
    if (any || !song.g[G_KRUN]) return;
    for (k = 0; k < TESSERA_TRACKS && k < NTRK; k++)   /* (the last key up: their notes end, as a gate closing) */
        if (krun_moves(&trk[k], k)) panic_req |= (uint8_t)(1u << k);
}
#endif
static void midi_note_event(uint32_t ch, uint32_t note, uint32_t vel)
{
    midi_channel_t *c = midi_channel(ch);
    uint32_t id = mn_get(ch, note) & 0x7Fu;
#if TESS_OXI
    if (song.g[G_KTRNIN] && ch + 1u == (uint32_t)song.g[G_KTRNIN] && !id) {   /* KEY TRNS: the note transposes, plays
                                                         * nothing (a note held from before still ends below) */
        if (vel) song.g[G_KTRN] = (int16_t)clamp((int32_t)note - 60, -24, 24);
        krun_key(note, vel);                           /* (RUN HELD: the keys held) */
        return;
    }
#endif
    if (vel) {
        track_t *t = midi_track(ch);
        /* Repeated notes replace the previous press, including a pedal-held one. */
        if (id)
            midi_release(ch, note);
        if (!t)
            return;
        midi_expression(t, c);
        if (!midi_play(t, ch, note, vel))           /* (a note the layout silences: no owner) */
            return;
        if (t != TSEL)
            midi_hint = (uint8_t)(trk_index(t) + 1u);
        c->targets |= (uint8_t)(1u << trk_index(t));
        mn_set(ch, note, trk_index(t) + 1u);
        midi_owners[trk_index(t)]++;
        c->owned[trk_index(t)]++;
    } else if (id) {
        if (c->pedal && !drum_track(&trk[id - 1u])) {
            step_midi_edge(id - 1u, 0, 0, ch, note);   /* physical release ends step entry, even under sustain */
            mn_set(ch, note, mn_get(ch, note) | MIDI_PEDAL_NOTE);
        } else
            midi_release(ch, note);
    }
}

static void midi_pedal_up(uint32_t ch)
{
    uint32_t note;
    midi_channel(ch)->pedal = 0;
    for (note = 0; note < 128u; note++)
        if (mn_get(ch, note) & MIDI_PEDAL_NOTE)
            midi_release(ch, note);
}

/* Preset/project panic and CC120 must discard ownership so a later pedal-up
 * or note-off cannot release notes subsequently started on another patch. */
static void __attribute__((noinline)) midi_forget_track(uint32_t track)
{
    uint32_t ch, note;
    memset(live_held[track], 0, sizeof live_held[track]);
    step_midi_edge(track, 0, 2, 0, 0);          /* one UI release for the whole track */
    for (ch = 0; ch < 16u; ch++) {
        if (!(midi_ch[ch].targets & (1u << track)))
            continue;
        for (note = 0; note < 128u; note++)
            if ((mn_get(ch, note) & 0x7Fu) == track + 1u)
                mn_set(ch, note, 0);
        midi_ch[ch].targets &= (uint8_t)~(1u << track);
        midi_ch[ch].owned[track] = 0;
    }
    midi_owners[track] = 0;
    mchord_forget(track);
    midi_bend_q8[track] = midi_bend_target[track] = 0;
    trk[track].bend_raw = 0;
}

static void midi_silence_track(uint32_t track)
{
    track_t *t = &trk[track];
    uint32_t i;
    trk_all_off(t);
    t->nheld = t->arp_phys = t->arp_note = t->rh_n = 0;
    t->seq_n = t->seq_hold = t->slide_glide = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active)
            voice_kill(&t->v[i]);             /* one-block fade, regardless of RELEASE */
    midi_forget_track(track);
}

static int midi_track_held(uint32_t track)
{
    uint32_t k;
    if (midi_owners[track])
        return 1;
    for (k = 0; k < 27u; k++)
        if ((fm1_in.notes & (1u << k)) && kb_trk[k] == track)
            return 1;
    return 0;
}

/* Native envelope loops run only for their CC, outside the audio IRQ's hot loops. */
static __attribute__((noinline)) void midi_parameter(track_t *t,uint32_t cc,uint32_t value)
{
    uint32_t id=P_COUNT;
    switch(cc){case 5:id=P_GLIDE;break;case 7:id=P_LEVEL;break;case 10:id=P_PAN;break;
    case 72:id=P_REL;break;case 73:id=P_ATK;break;case 75:id=P_DEC;break;
    case 74:case 71:{
        static const uint8_t map[NENGINES]={0,0,0x30,MELODEE_SID?0x56:0,0,0x07,0,0,0,0,0x30,0x34,0x30,[15]=MELODEE_PHASE?0x30:0};
        uint32_t macro=(map[t->eng_req%NENGINES]>>(cc==74?4:0))&15u;
        if(macro)id=P_E0+macro-1u;
        break; }default:return;}
    if((cc==72 || cc==73 || cc==75) && motion_native_tag(t)){   /* (the engine's own envelope: its motion too) */
        uint8_t old[MO_NATIVE_N];uint32_t f=motion_guard();
        motion_native_peek(t,old);
        uint8_t raw[FP_SIZE+1u];memcpy(raw,fm6_patch[trk_index(t)],sizeof raw);   /* (FM6's: the only native one) */
        for(uint32_t op=0;op<6;op++)raw[op*FP_OP+(cc==72?3:cc==73?0:1)]=(uint8_t)(99u-value*99u/127u);
        fm6_put_patch(trk_index(t),raw,0);
        motion_native_edited(t,old);motion_unguard(f);return;
    }
    if(id>=P_COUNT)return;
    const param_desc_t *d=id<P_E0?&TP[id]:&ENGINES[t->eng_req]->edit[id-P_E0];
    if(d->max==d->min)return;
    int32_t v=d->min+(int32_t)(value*(uint32_t)(d->max-d->min)/127u);
    if(id==P_PAN)v=(int32_t)value-64;
    t->p[id]=(int16_t)v;motion_capture(t,id,v);
}
static void midi_control(uint32_t ch, uint32_t cc, uint32_t value)
{
    midi_channel_t *c = midi_channel(ch);
    uint32_t i, mask;
    track_t *t = midi_track(ch);
    if (t && !settings_cc_off) {                   /* (MIDI CC IN OFF: no parameter moves; midi_cc.c) */
        midi_parameter(t, cc, value);
        midi_cc(t, ch, cc, value);
    }
    switch (cc) {
    case 1:
        c->wheel = (uint8_t)value;
        break;
    case 120:                                      /* All Sound Off: ignores the pedal */
        mask = midi_targets(ch);
        for (i = 0; i < NTRK; i++)
            if (mask & (1u << i))
                midi_silence_track(i);
        break;
    case 123:                                      /* All Notes Off: normal releases, honours pedal */
        mask = midi_targets(ch);
        for (i = 0; i < 128u; i++)
            if (mn_get(ch, i))
                midi_note_event(ch, i, 0);
        for (i = 0; i < NTRK; i++)
            if ((mask & (1u << i)) && !midi_track_held(i)) {
                trk_all_off(&trk[i]);
                trk[i].nheld = trk[i].arp_phys = trk[i].arp_note = trk[i].rh_n = 0;
            }
        break;
    case 121:                                      /* Reset All Controllers, keep bend sensitivity */
        c->bend = 0;
        c->wheel = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        midi_expression_channel(ch);
        midi_pedal_up(ch);
        break;
    case 64:
        if (value >= 64u)
            c->pedal = 1;
        else
            midi_pedal_up(ch);
        break;
    case 101: c->rpn_msb = (uint8_t)value; break;
    case 100: c->rpn_lsb = (uint8_t)value; break;
    case 99: case 98:                              /* NRPN selection cancels RPN data entry */
        c->rpn_msb = c->rpn_lsb = 127;
        break;
    case 6: case 38:
#if TESS_MPE
        if (!c->rpn_msb && c->rpn_lsb == 6u && cc == 6u && (ch == 0u || ch == 15u)) {   /* MPE's configuration (MCM):
                                                    * VALUE member channels after (lower zone) or before (upper) the
                                                    * master; their bend range 48 semitones, the master's 2 */
            uint32_t k;
            for (k = 1; k <= value && k < 16u; k++) {
                midi_channel_t *m = midi_channel(ch ? 15u - k : k);
                m->semis = 48;
                m->cents = 0;
                mpe_bend_channel(ch ? 15u - k : k);     /* (its notes sounding: the new range at once) */
            }
            c->semis = 2;
            c->cents = 0;
        }
#endif
        if (!c->rpn_msb && !c->rpn_lsb) {           /* RPN 0: +/-0..24 semitones, 0..99 cents (TESS_MPE: 96, MPE's) */
            if (cc == 6u)
#if TESS_MPE
                c->semis = (uint8_t)(value > 96u ? 96u : value);
#else
                c->semis = (uint8_t)(value > 24u ? 24u : value);
#endif
            else
                c->cents = (uint8_t)(value > 99u ? 99u : value);
            midi_expression_channel(ch);
        }
        break;
    default: break;
    }
}

#if TESS_MPE
/* per-note expression (TESS_MPE): pressure (kind 0) or slide (1) v of the voices whose note came in on channel ch and,
 * key >= 0, key key (an MPE member channel's pressure and CC74: every note of its channel; Poly AT and a CLAP note
 * expression: one key). The voices of every track, held or releasing: a chord's tones and UNISON's voices together */
static void mpe_set(uint32_t ch, int32_t key, uint32_t kind, uint32_t v)
{
    uint32_t i, k;
    for (i = 0; i < NPART; i++)
        for (k = 0; k < NVOICE; k++) {
            voice_t *x = &trk[i].v[k];
            if (!x->active || x->mch != ch + 1u || (key >= 0 && x->mkey != (uint32_t)key)) continue;
            if (kind) x->msl = (uint8_t)v;
            else x->mat = (uint8_t)v;
        }
}
/* a CLAP note's TUNING (tess_core_note_tune), Q8 semitones: a queue of its own (the MIDI queue's packets have no room
 * for a key and a signed value), taken after the block's MIDI (seq.c), so after the note-on it follows */
#define MPE_TQ 64u
static struct { int8_t ch, key; int16_t q8; } mpe_tq[MPE_TQ];
static volatile uint32_t mpe_tq_w, mpe_tq_r;
static uint32_t mpe_tune_put(int32_t ch, int32_t key, int32_t q8)
{
    if (mpe_tq_w - mpe_tq_r >= MPE_TQ) return 0;
    mpe_tq[mpe_tq_w % MPE_TQ].ch = (int8_t)(ch < 0 ? -1 : ch & 15);
    mpe_tq[mpe_tq_w % MPE_TQ].key = (int8_t)(key < 0 ? -1 : key & 127);
    mpe_tq[mpe_tq_w % MPE_TQ].q8 = (int16_t)clamp(q8, -120 * 256, 120 * 256);
    mpe_tq_w++;
    return 1;
}
static void mpe_tune_take(void)
{
    uint32_t i, k;
    for (; mpe_tq_r != mpe_tq_w; mpe_tq_r++) {
        int32_t ch = mpe_tq[mpe_tq_r % MPE_TQ].ch, key = mpe_tq[mpe_tq_r % MPE_TQ].key;
        for (i = 0; i < NPART; i++)
            for (k = 0; k < NVOICE; k++) {
                voice_t *x = &trk[i].v[k];
                if (x->active && x->mch && (ch < 0 || x->mch == (uint32_t)ch + 1u) && (key < 0 || x->mkey == (uint32_t)key))
                    x->mtune = mpe_tq[mpe_tq_r % MPE_TQ].q8;
            }
    }
}
#endif

#if TESS_PC_IN
void tessera_pc_in(uint32_t n);                    /* (form_chain.c: a DAW's Program Change, sections and banks) */
#endif
/* Keep the occasional controller/panic dispatch outside the hot rendering loop. */
static void __attribute__((noinline)) midi_event(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
#if TESSERA_MIDI_ONLY
    if (st == 0xB0u && cu_learn_on && d1 < 120u) {     /* (MODS learning: midi_control.c cu_learn_*) */
        cu_learn_got = (int16_t)(d1 | ch << 8);
        return;
    }
#endif
    if (st == 0xB0u && mlearn_receive(d1, d2)) return;   /* (a learned CC, any channel: midi_learn.c) */
    track_t *t = midi_track(ch);
    /* Controllers retain channel state even outside ROUT, but only mapped/owned tracks receive them.
     * In particular, pedal-up must clear sustain even if the channel currently owns no notes. */
    if (st == 0x90u || st == 0x80u) {
#if TESS_MPE
        if (st == 0x90u && d2) {                    /* (the voices it starts: this channel's, voice.c voice_mpe_take) */
            mpe_on_ch = (uint8_t)(ch + 1u); mpe_on_key = (uint8_t)d1;
            mpe_on_at = midi_ch[ch].at; mpe_on_sl = midi_ch[ch].sl;
            mpe_on_bend = (int16_t)mpe_bend_q8(ch);
        }
#endif
        midi_note_event(ch, d1, st == 0x90u ? d2 : 0);
#if TESS_MPE
        mpe_on_ch = 0;
#endif
    } else if (st == 0xE0u) {
        midi_channel(ch)->bend = (int16_t)((int32_t)(d1 | (d2 << 7)) - 8192);
        midi_expression_channel(ch);
#if TESSERA_MIDI_ONLY
        if (t) midi_thru_track(t, st, d1, d2);
#endif
    } else if (st == 0xB0u) {
#if TESS_MPE
        if (d1 == 74u) { midi_ch[ch].sl = (uint8_t)d2; mpe_set(ch, -1, 1, d2); }   /* (MPE: slide) */
        else if (d1 == 121u) midi_ch[ch].at = midi_ch[ch].sl = 0;
#endif
        if (t) mod_midi(t, st, d1, d2);
#if TESSERA_MIDI_ONLY
        if (t) midi_thru_track(t, st, d1, d2);
#endif
        midi_control(ch, d1, d2);
    } else if (st == 0xD0u) {
#if TESS_MPE
        midi_ch[ch].at = (uint8_t)d1;               /* (MPE: each note's pressure on its own channel) */
        mpe_set(ch, -1, 0, d1);
#endif
        if (t) mod_midi(t, st, d1, d2);
#if TESSERA_MIDI_ONLY
        if (t) midi_thru_track(t, st, d1, d2);
#endif
    }
#if TESSERA_MIDI_ONLY
    else if (st == 0xA0u || st == 0xC0u) {
        if (t) midi_thru_track(t, st, d1, d2);
#if TESS_PC_IN
        if (st == 0xC0u) tessera_pc_in(d1);
#endif
    }
#endif
#if TESS_MPE
    else if (st == 0xA0u)
        mpe_set(ch, (int32_t)d1, 0, d2);           /* (Poly AT: one key's pressure; a CLAP note's PRESSURE) */
#endif
#if TESS_PC_IN && !TESSERA_MIDI_ONLY
    else if (st == 0xC0u)
        tessera_pc_in(d1);
#endif
}
