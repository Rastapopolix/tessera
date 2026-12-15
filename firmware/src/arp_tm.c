/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* The 8-track builds' arp (Tessera MIDI's B3b, Cosmati's, the Daisy's: TESS_ARP_X; included by seq.c in place of its
 * arp_step: the FM-1 synth keeps its own). The ARP page's
 * MODE RATE OCT GATE and ARP 2's SWG PROB HOLD ORD as ever, and the track's tessera.ar (tessera.h tess_arp_t), all 0
 * as before:
 *   MODE past RND1: SHUF (a new shuffle each pass), CONV (outside in), DIVG (inside out), THUMB (the first note of the
 *   order between each of the others), PINKY (the last). OCT up to 8, in OCT MODE's order.
 *   FAST: a rate in Hz, whatever the tempo (in units each block, so an external clock too). Its notes last at least
 *   ARP_GMIN (an on and its off in different halves: one USB packet is a note of no length to most synths) and leave
 *   ARP_GROOM before the next (MIDI OUT's retrigger gap and its half: midi_out.c MFX_GAP); GATE at its top ties.
 *   RESTART: the pattern and the arp steps from the top at each new note (CHORD) or bar line (BAR, on time).
 *   FROM: the notes another track plays (the last it sounded, kept while it rests; none while stopped). AUTO: the
 *   keys while held, else, playing, the track's own steps, a CHORD track's chord or the scale's root triad (arp_auto).
 *   LEN: the arp steps. Each fire takes the next: a REST leaves its time empty (the note order waits), else its
 *   offset, ratchet (equal parts, each at least ARP_RMIN apart: a same-note retrigger), accent (velocity 127), gate. */
static uint32_t beat_samples(void);                   /* (mix.c) */
#define ARP_LMAX 128u                                 /* the note list: 16 held notes over 8 octaves */
static const uint16_t ARP_FAST_SMP[TESS_AF_N] = {4410, 3675, 2940, 2205, 1764, 1470, 1102, 882, 735};   /* 10..60 Hz */
#define ARP_GMIN 133u                                 /* samples: 3 ms (core.h HALF_FRAMES 2.9 ms) */
#define ARP_GROOM 194u                                /* samples: 1.5 ms + a half */
#define ARP_RMIN 384u                                 /* samples: 8.7 ms, a ratchet's part at least */
static uint8_t arp_once[NTRK][ARP_LMAX] TM_POOL;     /* RND1's order, SHUF's (a pass's) */
static uint32_t arp_once_key[NTRK];
static uint8_t ar_src_n[NTRK], ar_src_h[NTRK][16];   /* FROM: the source's notes last sounded */
static uint32_t ar_tied, ar_bar;                      /* bit tr: the arp note sounding is tied; a bar line came */
static uint8_t ar_rleft[NTRK], ar_rnote[NTRK], ar_rvel[NTRK];   /* a ratchet's repeats left, their note, velocity */
static uint32_t ar_rlen[NTRK], ar_rpos[NTRK], ar_rgate[NTRK];   /* their spacing, the place since the last, gate */
static uint32_t arp_units(uint32_t smp)              /* samples to the sequencer's units at the tempo playing (32 bits:
                                                       * 4410 x 24576 fits) */
{
    uint32_t b = beat_samples();
    return b ? smp * seq_beat_samples() / b : smp;
}
/* RND1's one shuffle (arp_shuffle_once as the synth builds have it, on bytes) and SHUF's, one a pass */
static void arp_shuffle8(uint32_t tr, uint8_t *list, uint32_t len, uint32_t key, uint32_t salt)
{
    uint32_t i, j;
    uint8_t tmp[ARP_LMAX];
    if (key != arp_once_key[tr]) {                     /* a Fisher-Yates over the positions */
        for (i = 0; i < len; i++) arp_once[tr][i] = (uint8_t)i;
        for (i = len; i > 1u; i--) {
            uint8_t x;
            j = (tr < TESSERA_TRACKS ? seq_hum_draw(tr, i + salt, 0x524E31u ^ key) : rng()) % i;
            x = arp_once[tr][i - 1u]; arp_once[tr][i - 1u] = arp_once[tr][j]; arp_once[tr][j] = x;
        }
        arp_once_key[tr] = key;
    }
    for (i = 0; i < len; i++) tmp[i] = list[arp_once[tr][i]];
    for (i = 0; i < len; i++) list[i] = tmp[i];
}
static uint32_t arp_once_of(const track_t *t, uint32_t tr, const uint8_t *list, uint32_t len)
{
    uint32_t key = 0x811C9DC5u ^ len, i;
    if (tr < TESSERA_TRACKS) key ^= (uint32_t)tessera.seed[tr] << 8;   /* (a new SEED: a new order) */
    for (i = 0; i < len; i++) key = (key ^ list[i]) * 0x01000193u;
    (void)t;
    return key ? key : 1u;
}
static void arp_end(track_t *t, uint32_t note)      /* an arp note ends (arp_off's, for one no longer arp_note) */
{
    if (!recording_owns(t, note)) trk_note_off(t, note);
    if (rec_on(t))
        rec_release(t, note);
}
/* FROM's notes: the source track s's notes sounding (the last it sounded, kept while it rests; none while stopped),
 * into the track's copy (ar_src_h) and h. A new chord: RESTART CHORD starts again; the first: at once, as a first key */
static uint32_t arp_follow(track_t *t, uint32_t tr, const track_t *s, uint8_t *h)
{
    uint32_t i, m = s->seq_n < 16u ? s->seq_n : 16u, same = m == ar_src_n[tr];
    if (!song.playing) ar_src_n[tr] = 0;
    else if (m) {
        for (i = 0; i < m; i++) same &= ar_src_h[tr][i] == s->seq_notes[i];
        if (!same) {
            for (i = 0; i < m; i++) ar_src_h[tr][i] = s->seq_notes[i];
            if (ar_src_n[tr] && tessera.ar[tr].restart == TESS_AR_CHORD) arp_restart(t, tr);
            if (!ar_src_n[tr]) { t->arp_pos = 0xFFFFFFF; arp_restart(t, tr); }
            ar_src_n[tr] = (uint8_t)m;
        }
    }
    for (i = 0; i < ar_src_n[tr]; i++) h[i] = ar_src_h[tr][i];
    return ar_src_n[tr];
}
/* FROM AUTO with no key held, while playing (arp_held): the track's own steps' notes (arp_auto_step: each step's notes,
 * latched to the next step with notes), else the first other CHORD track's chord, else the scale's root triad
 * from middle C's octave (a scale of 5 to 7 notes: its own; else major), so picking ARP plays at once. Stopped: nothing (a stopped Tessera sends no notes) */
static uint8_t ar_auto_n[NTRK], ar_auto_h[NTRK][4];   /* the track's last step chord (AUTO) */
static int32_t tess_scale_steps(const track_t *t, int32_t n, int32_t k);   /* (tessera.c) */
static uint32_t arp_auto(track_t *t, uint32_t tr, uint8_t *h)
{
    uint32_t i, x;
    if (!song.playing) { ar_auto_n[tr] = 0; ar_src_n[tr] = 0; return 0; }
    if (ar_auto_n[tr]) {
        for (i = 0; i < ar_auto_n[tr]; i++) h[i] = ar_auto_h[tr][i];
        return ar_auto_n[tr];
    }
    for (x = 0; x < TESSERA_TRACKS; x++)
        if (x != tr && tessera.mode[x] == TESS_ENG_CHORD) {
            uint32_t n = arp_follow(t, tr, &trk[x], h);
            if (n) return n;
            break;                                     /* (the chord not played yet: the root triad meanwhile) */
        }
    {
        int32_t r = 60 + t->p[P_ROOT] % 12;
        uint32_t m = scale_mask(t) & 0xFFFu, k = 0;
        for (; m; m &= m - 1u) k++;                   /* (a scale of 5..7 notes: its own triad; else major) */
        h[0] = (uint8_t)r;
        h[1] = (uint8_t)clamp(k >= 5u && k <= 7u ? tess_scale_steps(t, r, 2) : r + 4, 0, 127);
        h[2] = (uint8_t)clamp(k >= 5u && k <= 7u ? tess_scale_steps(t, r, 4) : r + 7, 0, 127);
        if (ar_src_n[tr] != 3u) { t->arp_pos = 0xFFFFFFF; arp_restart(t, tr); ar_src_n[tr] = 3u; }   /* (at once) */
    }
    return 3u;
}
/* a step of an AUTO ARP track (seq.c seq_step): its notes become the arp's chord, not sounded. 1: taken */
static int arp_auto_step(track_t *t, const step_t *s)
{
    uint32_t tr = trk_index(t), i, n = s->n < 4u ? s->n : 4u, same;
    if (tr >= TESSERA_TRACKS || !t->p[P_AMODE] || tessera.ar[tr].src != TESS_AR_AUTO || !n) return 0;
    same = n == ar_auto_n[tr];
    for (i = 0; i < n; i++) same &= ar_auto_h[tr][i] == s->note[i];
    if (!same) {
        for (i = 0; i < n; i++) ar_auto_h[tr][i] = s->note[i];
        if (!t->nheld) {                               /* (keys held play on: the steps wait under them) */
            if (!ar_auto_n[tr]) { t->arp_pos = 0xFFFFFFF; arp_restart(t, tr); }   /* (the first: at once) */
            else if (tessera.ar[tr].restart == TESS_AR_CHORD) arp_restart(t, tr);
        }
        ar_auto_n[tr] = (uint8_t)n;
    }
    return 1;
}
/* the notes the arp plays into h: the keys held, or FROM's track's, or AUTO's (arp_auto) */
static uint32_t arp_held(track_t *t, uint32_t tr, uint8_t *h)
{
    uint32_t i, n = t->nheld, src = tr < TESSERA_TRACKS ? tessera.ar[tr].src : 0u;
    if (src == TESS_AR_AUTO && !n) return arp_auto(t, tr, h);
    if (src && src != TESS_AR_AUTO && src - 1u != tr && src - 1u < NTRK) return arp_follow(t, tr, &trk[src - 1u], h);
    for (i = 0; i < n; i++) h[i] = t->held[i];
    return n;
}
/* which of the list's len notes plays at ix (arp_idx less the rests) in MODE m */
static uint32_t arp_pick(const track_t *t, uint32_t tr, uint32_t len, uint32_t ix, uint32_t m)
{
    uint32_t cyc = len > 1u ? 2u * len - 2u : 1u, k = ix % len;
    switch (m) {
    case 2: return len - 1u - k;
    case 3: k = ix % cyc; return k < len ? k : cyc - k;
    case 4: return arp_rand(t, 0x41524Fu) % len;
    case 7: k = ix % cyc; return k < len ? len - 1u - k : k - (len - 1u);   /* DNUP: down, then up; the ends once */
    case 9:                                            /* SHUF: a new order each pass (RND1's array; it keys anew) */
        if (!k || arp_once_key[tr] != 2u + len) {
            uint32_t i, j;
            for (i = 0; i < len; i++) arp_once[tr][i] = (uint8_t)i;
            for (i = len; i > 1u; i--) {
                uint8_t x;
                j = arp_rand(t, 0x534855u) % i;
                x = arp_once[tr][i - 1u]; arp_once[tr][i - 1u] = arp_once[tr][j]; arp_once[tr][j] = x;
            }
            arp_once_key[tr] = 2u + len;               /* (RND1's key a hash: it shuffles anew after SHUF) */
        }
        return arp_once[tr][k];
    case 10: return (k & 1u) ? len - 1u - k / 2u : k / 2u;               /* CONV: the ends in to the middle */
    case 11: k = len - 1u - k; return (k & 1u) ? len - 1u - k / 2u : k / 2u;   /* DIVG: CONV backwards */
    case 12: if (len < 2u) return 0; k = ix % cyc; return (k & 1u) ? 1u + k / 2u : 0u;           /* THUMB */
    case 13: if (len < 2u) return 0; k = ix % cyc; return (k & 1u) ? k / 2u : len - 1u;          /* PINKY */
    default: return k;
    }
}
/* the note list: the held notes (sorted unless ORD / ORDER PLAY) over OCT octaves in OCT MODE's order */
static uint32_t arp_list(const track_t *t, uint32_t tr, const uint8_t *h, uint32_t cnt, uint8_t *list)
{
    uint32_t i, j, o, len = 0, oct = (uint32_t)clamp(t->p[P_AOCT], 1, 8), om = tr < TESSERA_TRACKS ? tessera.ar[tr].octm : 0u;
    uint32_t no = om == TESS_AO_BOUNCE && oct > 1u ? 2u * oct - 2u : oct;   /* (BOUNCE: up and back, the ends once) */
    int32_t iv = tr < TESSERA_TRACKS && tessera.ar_iv[tr] ? (int32_t)tessera.ar_iv[tr] % 12 : 12;
    uint8_t base[16];
    for (i = 0; i < cnt; i++) base[i] = h[i];
    if (!t->p[P_AORDER] && t->p[P_AMODE] != 5)       /* (ORD: always as pressed) */
        for (i = 1; i < cnt; i++)
            for (j = i; j > 0 && base[j - 1] > base[j]; j--) { uint8_t x = base[j]; base[j] = base[j - 1]; base[j - 1] = x; }
    for (o = 0; o < no * cnt && len < ARP_LMAX; o++) {
        uint32_t oc = om == TESS_AO_EACH ? o % oct : o / cnt, n = om == TESS_AO_EACH ? o / oct : o % cnt;
        if (om == TESS_AO_EACH && n >= cnt) break;
        if (oc >= oct) oc = no - oc;                  /* (BOUNCE's way back) */
        if (micro_active(t)) {
            uint32_t note = micro_degree_map(t, (int32_t)base[n] - 60 + (int32_t)scale_note_period(t) * (int32_t)oc, 0, 1);
            if (note < 128u) list[len++] = (uint8_t)note;
        } else {
            list[len++] = (uint8_t)clamp((int32_t)base[n] + iv * (int32_t)oc, 0, 127);   /* (INTERVAL: OCT's 12 or less) */
        }
    }
    return len;
}
static void arp_step(track_t *t, uint32_t n, uint32_t gate_n)
{
    static const uint8_t SGATE[6] = {0, 13, 32, 64, 96, 128};   /* a step's GATE, of 128 (TESS_AS_GSH) */
    uint32_t tr = trk_index(t), period, cnt, len, j, fast = 0, slen = 0;
    uint8_t list[ARP_LMAX], h[16];
    const tess_arp_t *a = tr < TESSERA_TRACKS ? &tessera.ar[tr] : 0;
    int32_t sw;
    if (t->arp_note) {
        if (t->arp_off <= gate_n)
            arp_off(t);
        else
            t->arp_off -= gate_n;
    }
    cnt = arp_held(t, tr, h);
    if (!t->p[P_AMODE] || !cnt) {
        if (!cnt && t->arp_note)
            arp_off(t);
        ar_rleft[tr] = 0;
        ar_tied &= ~(1u << tr);
        return;
    }
    if (ar_rleft[tr]) {                   /* a ratchet's repeats: the same note again, ar_rlen apart */
        ar_rpos[tr] += n;
        while (ar_rleft[tr] && ar_rpos[tr] >= ar_rlen[tr]) {
            ar_rpos[tr] -= ar_rlen[tr];
            ar_rleft[tr]--;
            if (t->arp_note) arp_off(t);
            t->arp_note = ar_rnote[tr];
            t->arp_off = ar_rgate[tr];
            if (rec_on(t)) rec_note(t, t->arp_note, ar_rvel[tr]);
            trk_note_on(t, t->arp_note, ar_rvel[tr]);
            if (t->arp_off <= ar_rpos[tr]) arp_off(t);
            else t->arp_off -= ar_rpos[tr];
        }
    }
    if (a) { fast = a->fast; slen = a->len; }
    if (ar_bar >> tr & 1u) {                           /* RESTART BAR: on the line (the block after it) */
        ar_bar &= ~(1u << tr);
        if (a && a->restart == TESS_AR_BAR) { arp_restart(t, tr); t->arp_pos = 0xFFFFFFF; }
    }
    period = fast ? arp_units(ARP_FAST_SMP[(fast - 1u) % TESS_AF_N]) : seq_div_samples((uint32_t)t->p[P_ARATE]);
    if (!period) period = 1;
    sw = t->p[P_ASWING] * (int32_t)period / 250;
    t->arp_pos += n;
    for (;;) {
        uint32_t fl = 0, tie, r = 1, ix;
        int32_t off = 0;
        if (t->arp_pos < period + (uint32_t)((t->arp_idx & 1u) ? sw : -sw) && t->arp_pos != 0xFFFFFFF + n)
            return;
        if (t->arp_pos >= 0xFFFFFFFu)
            t->arp_pos = 0;
        else                                           /* (the residue carried on every clock: no drift) */
            t->arp_pos -= period + (uint32_t)((t->arp_idx & 1u) ? sw : -sw);
        ar_rleft[tr] = 0;
        len = arp_list(t, tr, h, cnt, list);
        if (!len) return;
        if (t->p[P_AMODE] == 6) { list[0] = h[cnt - 1u]; len = 1; }   /* REPEAT: last played note, no octave traversal */
        if (t->p[P_AMODE] == 8) arp_shuffle8(tr, list, len, arp_once_of(t, tr, list, len), 0);   /* RND1: one shuffle,
                                                         * then played as UP */
        t->arp_idx++;
        if (slen) {                                    /* the arp steps: this fire's */
            uint32_t k = ar_spos[tr] % slen;
            ar_spos[tr] = (uint8_t)(k + 1u);
            off = a->note[k];
            fl = a->fl[k];
            if (off == TESS_AS_REST) {                 /* a rest: its time empty, the order waits */
                ar_skip[tr]++;
                if (t->arp_note && (ar_tied >> tr & 1u)) arp_off(t);
                ar_tied &= ~(1u << tr);
                goto next;
            }
        }
        ix = t->arp_idx - ar_skip[tr];
        j = arp_pick(t, tr, len, ix, (uint32_t)t->p[P_AMODE]);
        tie = (fl >> TESS_AS_GSH & 7u) == TESS_AG_TIE || (fast && !(fl >> TESS_AS_GSH & 7u) && t->p[P_AGATE] >= 127);
        if (t->arp_note && !(ar_tied >> tr & 1u))
            arp_off(t);
        if ((uint32_t)(arp_rand(t, 0x415250u) & 127u) <= (uint32_t)t->p[P_APROB]) {
            uint32_t vel = (fl & TESS_AS_ACC) ? 127u : 100u, cut = 0, g, was = t->arp_note;
            int32_t note = (int32_t)list[j] + off;
            if (tr < TESSERA_TRACKS) {                  /* TWEAK: SHIFT in semitones; HUMAN: velocity +-HUMAN/5, up to
                                                         * HUMAN/2 % off the gate (as a STEP track's, seq_sub.c) */
                uint32_t hu = (uint32_t)cord_tess_get(tr, TX_TW_HUMAN);
                note += cord_tess_get(tr, TX_TW_SHIFT);
                if (hu) {
                    uint32_t x = seq_hum_draw(tr, arp_draws[tr], 0x415248u), jv = hu / 5u;   /* (its own draw: the notes stay) */
                    vel = (uint32_t)clamp((int32_t)vel + (int32_t)((x & 0xFFFFu) % (2u * jv + 1u)) - (int32_t)jv, 1, 127);
                    cut = (x >> 16) % (hu / 2u + 1u);
                }
            }
            r = (fl & TESS_AS_RAT) + 1u;
            if (r > 1u) {                              /* (its parts no closer than a retrigger allows) */
                uint32_t most = period / arp_units(ARP_RMIN);
                if (r > most) r = most ? most : 1u;
            }
            g = SGATE[(fl >> TESS_AS_GSH & 7u) % 6u];
            if (!g) g = (uint32_t)t->p[P_AGATE];
            t->arp_note = (uint8_t)clamp(note, 0, 127);
            if (tr < TESSERA_TRACKS && tessera.mode[tr] == TESS_ENG_OFF) tessera.last_note[tr] = t->arp_note;   /* (NOTE mod) */
            t->arp_off = period / r * g / 128u * (100u - cut) / 100u;
            if (fast) {                                /* (FAST: long enough to be a note, short enough for the next) */
                uint32_t lo = arp_units(ARP_GMIN), room = arp_units(ARP_GROOM), hi = period > room + lo ? period - room : lo;
                t->arp_off = t->arp_off < lo ? lo : t->arp_off > hi ? hi : t->arp_off;
            }
            if (tie && r == 1u) t->arp_off = 2u * period + 1u;   /* (held into the next note: it ends that one's on) */
            if (!(was && was == t->arp_note && (ar_tied >> tr & 1u))) {   /* (tied into the same note: it goes on) */
                if (rec_on(t))
                    rec_note(t, t->arp_note, vel);     /* recording: what the arp plays */
                trk_note_on(t, t->arp_note, vel);
                if (was && (ar_tied >> tr & 1u)) arp_end(t, was);   /* TIE: the note before ends after this one's on */
                {   /* Capture: what the arp plays, so REC held prints it (issue #530; its gate in 1/256 of a step) */
                    uint32_t sp = seq_div_samples((uint32_t)t->p[P_SDIV]);
                    cap_gen(t, t->arp_note, vel, sp ? (t->arp_off > 0xFFFFFFu ? 0xFFFFFFu : t->arp_off) * 256u / sp : 256u);
                }
            }
            if (tie && r == 1u) ar_tied |= 1u << tr; else ar_tied &= ~(1u << tr);
            if (r > 1u) {                              /* the ratchet's repeats (above, from the next block) */
                ar_rleft[tr] = (uint8_t)(r - 1u);
                ar_rnote[tr] = t->arp_note;
                ar_rvel[tr] = (uint8_t)vel;
                ar_rlen[tr] = period / r;
                ar_rgate[tr] = t->arp_off;
                ar_rpos[tr] = t->arp_pos;
            }
        } else if (t->arp_note) {                      /* (a tied note the toss skipped: it ends) */
            arp_off(t);
            ar_tied &= ~(1u << tr);
        }
    next:
        /* A recovered clock burst may cross several ARP steps. Consume them all
         * and retain the residual phase, just as the sequencer does. */
        if (t->arp_note) {
            if (t->arp_off <= t->arp_pos) { arp_off(t); ar_tied &= ~(1u << tr); }
            else t->arp_off -= t->arp_pos;
        }
    }
}
