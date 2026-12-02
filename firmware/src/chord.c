/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Chord keys (SCL > CHORD: P_CHRD, P_VOIC): one key, MIDI note or arp input plays a chord. Included by seq.c
 * after kb_map; runs in the audio ISR with the rest of the note input.
 *   CHRD OFF; DIA3 / DIA7: the triad / seventh of the track's scale (ROOT, SCALE) built on the key, every tone
 *        in key (a key outside the scale takes the scale note below it, as QNT SNAP does; CHR builds on the
 *        major scale of ROOT); MAJ MIN DOM7 MAJ7 MIN7 SUS4 POW SUS2 7SUS4 ADD9 MAJ6: that shape on the key,
 *        whatever the scale (the last four appended: CHRD values are saved); 2NDS / 4THS / 5THS (3.7.2, issue
 *        #852): the scale's 2nds (three neighbouring degrees), 4ths or 5ths (four tones) stacked as DIA stacks
 *        its 3rds, in key, a microtonal scale's own degrees too. Older firmware plays their root alone.
 *   VOIC CLOSE (root position); OPEN (the second tone an octave up: 1-5-3); INV1 / INV2 (the lowest tone, then
 *        the next, an octave up); +OCT (the root an octave down added; a seventh drops its fifth); the 8-track builds'
 *        DROP2 / DROP3 (the second / third tone from the top an octave down). At most CHORD_MAX notes, notes
 *        outside 0..127 left out. Tessera MIDI's and Cosmati's SPREAD (TX_CH_SPREAD) then opens the voicing over 1..3 octaves,
 *        and its BASS (TX_CH_BASS) adds the root 1 or 2 octaves down, below the rest (on BASS CH: midi_out.c).
 * The key is mapped first (kb_map: QNT SNAP / WHITE, TRN, the octave), the chord is built on the note it gives.
 * MONO / LEGATO / UNISON parts play the chord's root only; a kit (the DRUM engine, SAMPLE PERC, slices: an
 * engine that maps the keys itself) ignores CHRD. Every source keeps the notes it started (kb_chord for a
 * key, mchord for a MIDI note) and its release ends exactly those, so CHRD / VOIC changed while it is held
 * leave nothing hanging. A note several sources hold sounds once and ends with the last of them. */
/* Tessera MIDI, Cosmati and the Daisy (TESS_CHORD6: Tessera MIDI's B3) have six-note chords (CHORD_MAX 6, for a
 * six-voice polysynth) and more shapes after 5THS: 9TH 11TH 13TH MIN9 DIM AUG M7B5 6/9 (an 11th without its third, a
 * 13th without its 11th), then USER, the palette: the keys play the track's CHORD USER chords (chord_pal). Older
 * firmware, and the FM-1 synth build, play their root alone */
#if TESS_CHORD6
enum { CH_OFF, CH_DIA3, CH_DIA7, CH_MAJ, CH_MIN, CH_DOM7, CH_MAJ7, CH_MIN7, CH_SUS4, CH_POW,
       CH_SUS2, CH_7SUS4, CH_ADD9, CH_MAJ6, CH_2NDS, CH_4THS, CH_5THS,
       CH_9, CH_11, CH_13, CH_MIN9, CH_DIM, CH_AUG, CH_M7B5, CH_69,
       CH_PAL, CH_N };                   /* (saved: append only, before CH_N; CH_PAL the last, no chord of its own) */
#define CHORD_MAX 6u
#define CH_QMAX (CH_PAL - 1u)           /* a chord's type at most (USER's, a step's): every CHRD but USER */
#define CS_(a, b, c, d) {a, b, c, d, -1, -1}
#define CH_STACKED(m) ((m) >= CH_2NDS && (m) <= CH_5THS)
#define CH_SHAPE(m) ((m) > CH_5THS ? CHORD_SHAPE6[(m) - CH_9] : CHORD_SHAPE[(m) - CH_MAJ])
static const int8_t CHORD_SHAPE6[CH_PAL - CH_9][CHORD_MAX] = {
    {0, 4, 7, 10, 14, -1}, {0, 7, 10, 14, 17, -1}, {0, 4, 7, 10, 14, 21}, {0, 3, 7, 10, 14, -1},
    {0, 3, 6, -1, -1, -1}, {0, 4, 8, -1, -1, -1}, {0, 3, 6, 10, -1, -1}, {0, 4, 7, 9, 14, -1},
};
#else
enum { CH_OFF, CH_DIA3, CH_DIA7, CH_MAJ, CH_MIN, CH_DOM7, CH_MAJ7, CH_MIN7, CH_SUS4, CH_POW,
       CH_SUS2, CH_7SUS4, CH_ADD9, CH_MAJ6, CH_2NDS, CH_4THS, CH_5THS, CH_N };   /* (saved: append only, before CH_N) */
#define CHORD_MAX 4u
#define CS_(a, b, c, d) {a, b, c, d}
#define CH_STACKED(m) ((m) >= CH_2NDS)
#define CH_SHAPE(m) CHORD_SHAPE[(m) - CH_MAJ]
#define CH_QMAX (CH_N - 1u)
#endif
#if TESS_CHORD6
enum { VC_CLOSE, VC_OPEN, VC_INV1, VC_INV2, VC_BASS, VC_DROP2, VC_DROP3 };   /* (saved: append only) */
#else
enum { VC_CLOSE, VC_OPEN, VC_INV1, VC_INV2, VC_BASS };
#endif
#define MCHORD_N 24u                     /* MIDI notes held as chords at once (more: their root alone) */
#if TESS_MIDI_FX
static uint8_t chord_bass;               /* the last chord_make_as's BASS note + 1 (0: none) */
#endif

static const int8_t CHORD_SHAPE[CH_MAJ6 + 1 - CH_MAJ][CHORD_MAX] = {
    CS_(0, 4, 7, -1), CS_(0, 3, 7, -1), CS_(0, 4, 7, 10), CS_(0, 4, 7, 11), CS_(0, 3, 7, 10), CS_(0, 5, 7, -1),
    CS_(0, 7, 12, -1), CS_(0, 2, 7, -1), CS_(0, 5, 7, 10), CS_(0, 4, 7, 14), CS_(0, 4, 7, 9),
};
_Static_assert(sizeof N_CHRD / sizeof N_CHRD[0] == CH_N, "CHRD's names (params.c) and CH_* in step");

static uint8_t kb_chord[27][CHORD_MAX], kb_chn[27];   /* the notes key k started (kb_chn 0: none) */
typedef struct { uint8_t id, ch, src, n, note[CHORD_MAX]; } mchord_t;   /* id: track + 1, 0 = free */
static mchord_t mchord[MCHORD_N];
/* the last chord played per track (the CHORD page shows it): its root, notes, and the shape's tones above the
 * root (bit i = i semitones, 0..11) */
static struct { uint8_t root, n, note[CHORD_MAX]; uint16_t mask; uint8_t gen; } chord_last[NTRK];

/* 1 = the track's keys are a kit: no chords */
static int chord_kit(const track_t *t)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    return e->oneshot || (e->keys && e->keys(t, 0) >= 0);
}

/* a chord stacked on the scale (DIA3 DIA7 2NDS 4THS 5THS): the degrees between its tones (2: every other one), else
 * 0 (a fixed shape); *np its tones */
static uint32_t chord_stack(uint32_t mode, uint32_t *np)
{
    static const uint8_t STEP[3] = {1, 3, 4};                   /* 2NDS 4THS 5THS */
    *np = mode == CH_DIA3 || mode == CH_2NDS ? 3u : 4u;
    return mode < CH_MAJ ? 2u : CH_STACKED(mode) ? STEP[mode - CH_2NDS] : 0u;
}

/* the tones of the chord (semitones above *root, ascending, iv[0] = 0) -> their number; a stack may move *root
 * down onto the scale */
static uint32_t chord_tones(const track_t *t, uint32_t mode, int32_t *root, int32_t *iv)
{
    uint32_t n = 0, i, cnt, step = chord_stack(mode, &cnt);
    if (micro_active(t)) {
        if (step) {
            n = cnt;
            for (i = 0; i < n; i++) iv[i] = (int32_t)(step * i);
        } else {
            for (i = 0; i < CHORD_MAX && CH_SHAPE(mode)[i] >= 0; i++) {
                int32_t target = micro_pitch(t, *root) + CH_SHAPE(mode)[i] * 10000;
                int32_t lo = 0, hi = 127;
                while (lo < hi) {
                    int32_t mid = (lo + hi) / 2;
                    if (micro_pitch(t, mid) < target) lo = mid + 1; else hi = mid;
                }
                if (lo && target - micro_pitch(t, lo - 1) < micro_pitch(t, lo) - target) lo--;
                iv[n++] = lo - *root;
            }
        }
        return n;
    }
    if (!step) {
        for (i = 0; i < CHORD_MAX && CH_SHAPE(mode)[i] >= 0; i++)
            iv[n++] = CH_SHAPE(mode)[i];
        return n;
    }
    {
        uint32_t mask = scale_mask(t), deg[12], c = 0, at = 0, guard = 12;
        int32_t r = t->p[P_ROOT];
        if (mask == 0xFFFu)
            mask = SCALE_MASK[1];                       /* CHR: no key of its own, the major scale of ROOT */
        while (guard-- && !((mask >> (uint32_t)((*root - r + 120) % 12)) & 1u))
            (*root)--;                                  /* outside the scale: the scale note below */
        for (i = 0; i < 12u; i++)
            if ((mask >> i) & 1u) {
                if (i == (uint32_t)((*root - r + 120) % 12))
                    at = c;
                deg[c++] = i;
            }
        for (i = 0; i < cnt; i++) {                     /* every step-th note of the scale */
            uint32_t k = at + step * i;
            iv[n++] = (int32_t)deg[k % c] + 12 * (int32_t)(k / c) - (int32_t)deg[at];
        }
        return n;
    }
}

/* the chord `mode` (CH_*) on note `root` as track t plays it now -> out (ascending), the number of notes (1..CHORD_MAX);
 * *rp its root, *maskp its tones above the root (bit i: i semitones; 0 = no chord). The root alone when CHRD
 * is OFF, on a kit, or for MONO / LEGATO / UNISON (their chord's root) */
static uint32_t chord_make_as(const track_t *t, uint32_t mode, uint32_t root, uint8_t *out, int32_t *rp, uint16_t *maskp)
{
    int32_t iv[CHORD_MAX + 1u], r = (int32_t)root, x;
    uint32_t n, i, j, m = 0;
    int32_t period = (int32_t)scale_note_period(t);
    uint16_t mask = 0;
#if TESS_MIDI_FX
    chord_bass = 0;
#endif
    *rp = r;
    *maskp = 0;
#if TESS_CHORD6
    if (mode == CH_PAL) mode = CH_DIA3;                 /* (USER resolved by chord_make; anywhere else: DIA3) */
#endif
    if (!mode || mode >= CH_N || chord_kit(t)) {
        out[0] = (uint8_t)root;
        return 1;
    }
    n = chord_tones(t, mode, &r, iv);
    for (i = 0; i < n; i++)
        mask |= (uint16_t)(1u << (micro_active(t) ?
            ((micro_pitch(t, r + iv[i]) - micro_pitch(t, r) + 5000) / 10000 % 12) : iv[i] % 12));
    *rp = r;
    *maskp = mask;
    if (trk_vmode(t) != V_POLY) {                       /* one voice: the root */
        out[0] = (uint8_t)clamp(r, 0, 127);
        return 1;
    }
    switch (t->p[P_VOIC]) {
    case VC_OPEN:                                       /* 1-5-3(-7): the second tone an octave up */
        if (n >= 3u)
            iv[1] += period;
        break;
    case VC_INV2:
    case VC_INV1:
        for (j = 0; j < (t->p[P_VOIC] == VC_INV2 ? 2u : 1u); j++) {   /* the lowest tone an octave up */
            x = iv[0] + period;
            for (i = 1; i < n; i++)
                iv[i - 1u] = iv[i];
            iv[n - 1u] = x;
        }
        break;
    case VC_BASS:                                       /* the root an octave down; a seventh drops its fifth */
        if (n == CHORD_MAX) {
#if TESS_CHORD6
            for (i = 2; i + 1u < n; i++) iv[i] = iv[i + 1u];
#else
            iv[2] = iv[3];
#endif
            n--;
        }
        for (i = n; i > 0; i--)
            iv[i] = iv[i - 1u];
        iv[0] = -period;
        n++;
        break;
#if TESS_CHORD6
    case VC_DROP2:                                      /* the second tone from the top an octave down (DROP3: the
                                                         * third), a three-note chord's DROP3 as DROP2 */
    case VC_DROP3:
        if (n >= 3u)
            iv[n - (t->p[P_VOIC] == VC_DROP3 && n >= 4u ? 3u : 2u)] -= period;
        break;
#endif
    default:
        break;
    }
    for (i = 1; i < n; i++)                             /* ascending */
        for (j = i; j > 0 && iv[j - 1u] > iv[j]; j--) {
            x = iv[j];
            iv[j] = iv[j - 1u];
            iv[j - 1u] = x;
        }
#if TESS_MIDI_FX
    {   /* SPREAD (TX_CH_SPREAD): the voicing opened over 1..3 octaves more, the lowest tone stays, the top one goes up
         * them all, those between in proportion (a half rounded down) */
        uint32_t s = trk_index(t) < TESSERA_TRACKS ? tessera.ch_spread[trk_index(t)] : 0u;
        for (i = 1; s && n > 1u && i < n; i++)
            iv[i] += period * (int32_t)((2u * i * s + n - 2u) / (2u * (n - 1u)));
    }
#endif
    for (i = 0; i < n && m < CHORD_MAX; i++) {          /* inside 0..127, each note once */
        x = r + iv[i];
        if (x < 0 || x > 127 || (m && out[m - 1u] == (uint8_t)x))
            continue;
        if (micro_active(t) && (micro_pitch(t, x) < 0 || micro_pitch(t, x) > 1270000)) continue;
        out[m++] = (uint8_t)x;
    }
    if (!m) {
        out[0] = (uint8_t)clamp(r, 0, 127);
        return 1;
    }
#if TESS_MIDI_FX
    if (m > 1u && trk_index(t) < TESSERA_TRACKS && tessera.ch_bass[trk_index(t)]) {   /* BASS: the root, 1 or 2 octaves
                                                         * down, below every note (full: the fifth, else the top, goes) */
        x = r - period * (int32_t)tessera.ch_bass[trk_index(t)];
        while (x >= (int32_t)out[0]) x -= period;
        if (x >= 0) {
            if (m == CHORD_MAX) {
                for (j = 1; j + 1u < m && (micro_active(t) || (out[j] - r + 120) % 12 != 7); j++) ;
                for (; j + 1u < m; j++) out[j] = out[j + 1u];
                m--;
            }
            for (i = m; i > 0; i--) out[i] = out[i - 1u];
            out[0] = (uint8_t)x;
            m++;
            chord_bass = (uint8_t)(x + 1);
        }
    }
#endif
    return m;
}

#if TESSERA_MIDI_ONLY
/* the chord a track plays now, for MIDI OUT (midi_out.c mo_route: CH SPREAD's CHORD a channel a note, BASS CH): its
 * notes as they go out (ascending), the first BASS's when bass; set by chord_build and tessera.c tess_chord_play */
static struct { uint8_t n, bass, note[CHORD_MAX]; } chord_out[NTRK];
static void chord_out_set(uint32_t k, const uint8_t *out, uint32_t n, int bass, int32_t by)
{
    uint32_t i;
    k %= NTRK;
    chord_out[k].n = (uint8_t)(n > CHORD_MAX ? CHORD_MAX : n);
    chord_out[k].bass = (uint8_t)(bass != 0);
    for (i = 0; i < chord_out[k].n; i++) chord_out[k].note[i] = (uint8_t)clamp((int32_t)out[i] + by, 0, 127);
}
#endif

#if TESS_CHORD6
/* CHRD USER, the palette: note's place in the track's scale counted in degrees from the home root (C3 and ROOT, as the
 * CHORD generator's; a note outside the scale takes the one below) picks the track's CHORD USER chord at that place
 * round its n chords, an octave higher each time round: its root note (its degree on the home octave), *mode its type
 * (AUTO: DIA3). No USER chords yet, or a microtonal scale: DIA3 on the note itself */
static uint32_t chord_pal(const track_t *t, uint32_t note, uint32_t *mode)
{
    const gen_chord_t *g = &tessera.chord[trk_index(t) % TESSERA_TRACKS];
    uint32_t mask = scale_mask(t) & 0xFFFu, cnt = 0, i, n, slot, deg;
    int32_t r0 = 48 + t->p[P_ROOT] % 12, s = (int32_t)note - r0, o, d, x;
    *mode = CH_DIA3;
    if (trk_index(t) >= TESSERA_TRACKS || !g->ulen || micro_active(t)) return note;
    if (mask == 0xFFFu || !mask) mask = SCALE_MASK[1];  /* (CHR: ROOT's major scale, as the CHORD generator's) */
    o = s >= 0 ? s / 12 : -((11 - s) / 12);
    s -= 12 * o;
    while (!((mask >> (uint32_t)s) & 1u)) s--;          /* (the scale note below; the root is always in) */
    for (i = 0; i < 12u; i++) cnt += (mask >> i) & 1u;
    for (i = 0, d = 0; i < (uint32_t)s; i++) d += (int32_t)((mask >> i) & 1u);
    d += o * (int32_t)cnt;                              /* (the degrees from the home root) */
    n = gen_chord_ulen(g);
    slot = (uint32_t)(((d % (int32_t)n) + (int32_t)n) % (int32_t)n);
    o = (d - (int32_t)slot) / (int32_t)n;
    deg = g->user[slot] % 7u;
    for (x = r0; deg; )                                 /* (the chord's degree on the home octave) */
        if ((mask >> (uint32_t)(++x - r0) % 12u) & 1u) deg--;
#if TESS_CH_QUAL                                        /* (a chord's own quality: an 8-track build's CHORD USER) */
    *mode = g->uq[slot] && g->uq[slot] <= CH_QMAX ? g->uq[slot] : CH_DIA3;
#endif
    return (uint32_t)clamp(x + 12 * o, 0, 127);
}
#endif

/* chord_make_as with the track's CHRD (a CHORD generator passes its own: tessera.c tess_chord_play) */
static uint32_t chord_make(const track_t *t, uint32_t root, uint8_t *out, int32_t *rp, uint16_t *maskp)
{
#if TESS_CHORD6
    uint32_t mode = (uint32_t)t->p[P_CHRD];
    if (mode == CH_PAL) root = chord_pal(t, root, &mode);
    return chord_make_as(t, mode, root, out, rp, maskp);
#else
    return chord_make_as(t, (uint32_t)t->p[P_CHRD], root, out, rp, maskp);
#endif
}

/* chord_make for a note played now: a chord is kept in chord_last (the CHORD page shows it) */
static uint32_t chord_build(track_t *t, uint32_t root, uint8_t *out)
{
    int32_t r;
    uint16_t mask;
    uint32_t m = chord_make(t, root, out, &r, &mask), i, k = trk_index(t);
#if TESSERA_MIDI_ONLY
    chord_out_set(k, out, m, chord_bass && m > 1u, 0);
#endif
    if (m > 1u) {
        chord_last[k].root = (uint8_t)clamp(r, 0, 127);
        chord_last[k].mask = mask;
        chord_last[k].n = (uint8_t)m;
        for (i = 0; i < CHORD_MAX; i++)
            chord_last[k].note[i] = i < m ? out[i] : 0u;
        chord_last[k].gen++;
    }
    return m;
}

/* a chord's name from its root and tones (bit i: i semitones above the root): "C", "Cm7", "F#m7b5", "Gsus4",
 * "Dadd9", "A5" -> b (12 bytes) */
static void chord_name(char *b, uint32_t root, uint32_t mask)
{
    uint32_t mi = (mask >> 3) & 1u, ma = (mask >> 4) & 1u, b5 = (mask >> 6) & 1u, p5 = (mask >> 7) & 1u;
    uint32_t s5 = (mask >> 8) & 1u, d7 = (mask >> 9) & 1u, m7 = (mask >> 10) & 1u, M7 = (mask >> 11) & 1u;
    const char *q, *x = "";
    str_cpy(b, N_NOTE[root % 12u], 12);
#if TESS_CHORD6
    uint32_t n9 = (mask >> 2) & 1u, n4 = (mask >> 5) & 1u;   /* (the 9th, the 11th: 6/9 9 11 13 m9) */
    if (n9 && m7 && n4 && !mi && !ma) {
        str_cpy(b, N_NOTE[root % 12u], 12);
        str_cpy(b + str_len(b), "11", 12 - str_len(b));
        return;
    }
    if (n9 && !b5 && !s5 && (ma != mi) && (m7 || (d7 && !M7))) {
        str_cpy(b, N_NOTE[root % 12u], 12);
        str_cpy(b + str_len(b), mi ? (m7 ? "m9" : "m6/9") : !m7 ? "6/9" : d7 ? "13" : "9", 12 - str_len(b));
        return;
    }
#endif
    if (mi && !ma && b5 && !p5)
        q = d7 ? "dim7" : m7 ? "m7b5" : "dim";
    else if (ma && !mi && s5 && !p5)
        q = m7 ? "+7" : M7 ? "+M7" : "aug";
    else if (ma && !mi)
        q = m7 ? "7" : M7 ? "maj7" : d7 ? "6" : (mask >> 2) & 1u ? "add9" : "";
    else if (mi)
        q = m7 ? "m7" : M7 ? "mM7" : d7 ? "m6" : "m";
    else if ((mask >> 5) & 1u) {                        /* no third: suspended */
        q = m7 ? "7" : "";
        x = "sus4";
    } else if ((mask >> 2) & 1u) {
        q = m7 ? "7" : "";
        x = "sus2";
    } else
        q = "5";
    str_cpy(b + str_len(b), q, 12 - str_len(b));
    str_cpy(b + str_len(b), x, 12 - str_len(b));
}

/* the MIDI note (ch, src) of track id - 1 that plays a chord, 0 = none */
static mchord_t *mchord_of(uint32_t ch, uint32_t src, uint32_t id)
{
    uint32_t i;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == id && mchord[i].ch == ch && mchord[i].src == src)
            return &mchord[i];
    return 0;
}

/* a MIDI-held chord of track id - 1 sounds note */
static int mchord_held(uint32_t id, uint32_t note)
{
    uint32_t i, j;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == id)
            for (j = 0; j < mchord[i].n; j++)
                if (mchord[i].note[j] == note)
                    return 1;
    return 0;
}

static void mchord_forget(uint32_t track)               /* panic: the track's MIDI chords are gone */
{
    uint32_t i;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == track + 1u)
            mchord[i].id = 0;
}
