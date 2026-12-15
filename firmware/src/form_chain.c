/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Form chaining (long form, slice 1): one FORM for the whole project, on the project's bar clock. The CHAIN page
 * (GLO): FORM (OFF, AB .. AABC, the per-track FORM's shapes), PHRASE (4 / 8 / 16 bars a phrase, counted from PLAY),
 * WANDER 0..100 and a REPEAT count of 1-8 phrases for each place in the FORM. Each phrase boundary the project moves on
 * (after its place's count of phrases); every generator track that FOLLOWs moves to the same letter at the same moment,
 * using its own A / B / C sections as a track's FORM does (recalled, DEVELOPed, or made new by its CONTRAST). OWN
 * tracks keep their own FORM. A track FOLLOWs unless set otherwise where its own FORM is OFF, so no older project
 * changes; FORM OFF (the default) changes nothing at all.
 *   WANDER: at each change of letter, with chance WANDER the next letter is drawn instead of read: from the FORM's
 *   letters; the letter now only if the FORM repeats it; a letter not heard yet only after a return to A since the last
 *   new one; A weighted more the longer the music has been away (A is home). A drawn letter takes its count from its
 *   first place in the FORM. Each further phrase away from A adds 10 to the CONTRAST of the next new section (up to 30),
 *   back to 0 on A.
 *   SKIP (a track's, 0..100): where the project moves on, the chance the track holds its section for one more phrase;
 *   never twice running.
 * Every draw is a hash of the project's SEEDs (taken at PLAY, as ENERGY's), the phrase's number and what is drawn, so
 * a piece replays from PLAY, and one track's SKIP never moves another's or WANDER's path. Included by tessera.c. */

#define FC_PHRASES TESS_FC_PHRASES                    /* PHRASE: 4, 8, 16 bars (8-track builds: 32, 64 too) */
#if TESS_PHRASE_LONG
static const uint8_t FC_PHRASE_BARS[FC_PHRASES] = {4, 8, 16, 32, 64};
#else
static const uint8_t FC_PHRASE_BARS[FC_PHRASES] = {4, 8, 16};
#endif
#define FC_HIST 16u                                   /* phrases of moves remembered (SKIP looks back, never further) */

typedef struct {
    uint32_t p;                                       /* the phrase this is: since PLAY */
    uint8_t pos, left;                                /* the place in the FORM, the phrases it still holds after this */
    uint8_t away;                                     /* phrases played away from A, up to this one */
    uint8_t fresh_ok, heard;                          /* a new letter allowed (back on A since the last); letters heard */
    uint8_t extra;                                    /* the CONTRAST this phrase's move adds to a new section */
    uint16_t moved;                                   /* bit i: the project moved on at phrase p - i */
} fc_st_t;
static struct {
    fc_st_t now, before;                              /* the newest phrase worked out, and the one before it */
    uint32_t seed;                                    /* the SEEDs' hash, at PLAY */
    uint8_t ok;                                       /* now / before hold */
    uint8_t pc_sent;                                  /* SECTION PC: the section last sent + 1, 0 none since PLAY */
#if TESS_PC_IN
    uint8_t cue;                                      /* a Program Change in's section + 1 (tessera_pc_in), 0 none */
#endif
} fchain __attribute__((section(".pool")));

static uint32_t fc_bars(void) { return FC_PHRASE_BARS[tessera.fc_phrase < FC_PHRASES ? tessera.fc_phrase : 1u]; }
static uint32_t fc_len(void) { return TESS_FORM_LEN[tessera.fc_form > 6u ? 0u : tessera.fc_form]; }
static uint32_t fc_letter_at(uint32_t pos) { return TESS_FORMS[tessera.fc_form > 6u ? 0u : tessera.fc_form][pos & 3u]; }
static uint32_t fc_rep(uint32_t pos) { uint32_t r = tessera.fc_rep[pos & 3u]; return r < 1u ? 1u : r > 8u ? 8u : r; }

static uint32_t fc_hash(uint32_t p, uint32_t salt)    /* a draw: the SEEDs, the phrase, what is drawn */
{
    uint32_t k = fchain.seed ^ (p * 0x9E3779B9u) ^ (salt * 0x85EBCA6Bu);
    k = (k ^ (k >> 16)) * 0x7FEB352Du;
    k = (k ^ (k >> 15)) * 0x846CA68Bu;
    return k ^ (k >> 16);
}

/* the FORM plays letter c twice running somewhere (AABA; ABCA round its end) */
static int fc_repeats(uint32_t c)
{
    uint32_t i, n = fc_len();
    for (i = 0; i < n; i++)
        if (fc_letter_at(i) == c && fc_letter_at((i + 1u) % n) == c) return 1;
    return 0;
}
static uint32_t fc_first(uint32_t c)                  /* letter c's first place in the FORM */
{
    uint32_t i, n = fc_len();
    for (i = 0; i < n; i++)
        if (fc_letter_at(i) == c) return i;
    return 0;
}

static void fc_top(fc_st_t *s, uint32_t p)            /* phrase p is A, the FORM's first place */
{
    memset(s, 0, sizeof *s);
    s->p = p;
    s->left = (uint8_t)(fc_rep(0) - 1u);
    s->fresh_ok = 1;
    s->heard = 1;
}
static void fc_begin(fc_st_t *s, uint32_t p)          /* .. and a Program Change in's cue, where one waits */
{
    fc_top(s, p);
#if TESS_PC_IN
    if (fchain.cue && song.playing) {                 /* (a Program Change in while stopped: PLAY starts on its letter) */
        uint32_t c = fchain.cue - 1u;
        fchain.cue = 0;
        if (c && fc_letter_at(fc_first(c)) == c) {
            s->pos = (uint8_t)fc_first(c);
            s->left = (uint8_t)(fc_rep(s->pos) - 1u);
            s->heard |= (uint8_t)(1u << c);
            s->fresh_ok = 0;
            s->away = 1;
        }
    }
#endif
}

static int planner_home(uint32_t p);                 /* (planner.c: the piece's last 15 %, A for good) */
static uint32_t planner_contrast(uint32_t p);         /* (planner.c: a new section's extra CONTRAST near the top) */
static uint32_t planner_end_phrase(void);             /* (planner.c: the phrase line a planned piece ends on) */
/* from phrase s->p to the next */
static void fc_step(fc_st_t *s)
{
    uint32_t n = fc_len(), cur, nx, c, q = s->p + 1u;
#if TESS_PC_IN
    uint32_t next = q == fchain.now.p + 1u;           /* (the next phrase line: a cue's; ENTRIES' copies see it too) */
#endif
    s->p = q;
    s->moved = (uint16_t)(s->moved << 1);
    if (!n) return;
    if (s->pos >= n) s->pos = 0;                      /* (FORM shorter since) */
    cur = fc_letter_at(s->pos);
#if TESS_PC_IN
    c = next ? fchain.cue : 0u;                       /* (a Program Change in: tessera_pc_in; over WANDER and the plan) */
    if (s == &fchain.now) fchain.cue = 0;             /* (the phrase played takes it; a look ahead leaves it) */
    if (c-- && fc_letter_at(fc_first(c)) == c) {      /* (the FORM may have changed since) */
        if (c == cur) {                               /* (the letter playing: it holds, its count from the start) */
            s->left = (uint8_t)(fc_rep(s->pos) - 1u);
            if (cur) s->away++;
            return;
        }
        nx = fc_first(c);
        goto fc_move;
    }
#endif
    if (planner_home(q)) {                            /* (a planned piece's end: A, held) */
        if (cur) {
            s->pos = 0;
            s->moved |= 1u;
            s->extra = 0;
            s->away = 0;
        }
        s->left = 0;
        return;
    }
    if (s->left && s->left >= fc_rep(s->pos)) s->left = (uint8_t)(fc_rep(s->pos) - 1u);   /* (a count lowered since) */
    if (s->left) {                                    /* the letter holds */
        s->left--;
        if (cur) s->away++;
        return;
    }
    nx = (s->pos + 1u) % n;
    if (tessera.fc_wander && fc_hash(q, 1u) % 100u < tessera.fc_wander) {
        uint32_t w[3] = {0, 0, 0}, sum = 0, r;
        for (c = 0; c < 3u; c++) {
            if (fc_first(c) == 0u && fc_letter_at(0) != c) continue;   /* (not in the FORM) */
            if (c == cur ? !fc_repeats(c) : !(s->heard >> c & 1u) && !s->fresh_ok) continue;
            w[c] = c ? 1u : 1u + s->away;             /* (A: home, the more wanted the longer away) */
            sum += w[c];
        }
        if (sum) {                                    /* (nothing allowed: as written) */
            r = fc_hash(q, 2u) % sum;
            for (c = 0; r >= w[c]; c++) r -= w[c];
            nx = fc_first(c);
        }
    }
#if TESS_PC_IN
fc_move:
#endif
    c = fc_letter_at(nx);
    s->pos = (uint8_t)nx;
    s->left = (uint8_t)(fc_rep(nx) - 1u);
    s->moved |= 1u;
    s->extra = (uint8_t)((c && s->away < 3u ? 10u * s->away : c ? 30u : 0u) + (c ? planner_contrast(q) : 0u));
    if (!(s->heard >> c & 1u)) {
        s->heard |= (uint8_t)(1u << c);
        s->fresh_ok = 0;
    }
    if (!c) {
        if (cur) s->fresh_ok = 1;                     /* (back home: a new letter may come next) */
        s->away = 0;
    } else if (s->away < 255u) {
        s->away++;
    }
}

/* the project at phrase p (since PLAY): the newest worked out, the one before, or on from them */
static const fc_st_t *fc_at(uint32_t p)
{
    if (!fchain.ok || p < fchain.before.p) {          /* (back in time: Song Position) from PLAY */
        fc_begin(&fchain.now, 0);
        fchain.before = fchain.now;
        fchain.ok = 1;
    }
    if (p + 1u == fchain.now.p) return &fchain.before;
    while (fchain.now.p < p) {
        fchain.before = fchain.now;
        fc_step(&fchain.now);
    }
    return &fchain.now;
}

/* seq.c seq_start: from the top, the draws from the project's SEEDs */
static uint32_t fc_seed(void)                         /* the draws' seed: the project's SEEDs */
{
    uint32_t tr, h = 0x43484149u;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) h = (h ^ tessera.seed[tr]) * 16777619u;
    return h;
}
void fchain_play(void)
{
    fchain.seed = fc_seed();
    fchain.ok = 0;
    fchain.pc_sent = 0;
}

/* track tr FOLLOWs the project's FORM: it is on, the track plays a generator, and it is set to FOLLOW (or not set,
 * with its own FORM OFF) */
static int fc_follows(uint32_t tr)
{
    uint32_t f = tessera.fc_follow[tr];
    return tessera.fc_form && tessera.mode[tr] != TESS_ENG_OFF && (f == 1u || (!f && !tessera.evolve[tr].form));
}

/* track tr held its section at phrase p (SKIP): the project moved on there and its draw said hold, unless it held the
 * phrase before (never twice running) */
static int fc_skips(const fc_st_t *s, uint32_t p, uint32_t tr)
{
    uint32_t skip = tessera.fc_skip[tr], i, run = 0;
    if (!skip) return 0;
    for (i = 0; i < FC_HIST && i <= p && (s->moved >> (s->p - p + i) & 1u) && fc_hash(p - i, 16u + tr) % 100u < skip; i++)
        run++;
    return run & 1u;                                  /* (a run of hits: hold, go, hold, ...) */
}

/* the bar track t's step k (since PLAY) falls in, 0xFFFFFFFF if k does not begin one. A step of 2 or 4 bars (DIV
 * 2 BAR, 4 BAR) begins 2 or 4 of them: tess_steps_per_bar counts such a step as one bar, which would put its phrase
 * behind the project's (and fc_at takes an earlier phrase for a jump back: the CHAIN from the top) */
static uint32_t fc_bar_of(const track_t *t, uint32_t k)
{
    uint32_t q = seq_div_samples(0u), d = seq_div_samples((uint32_t)t->p[P_SDIV]), spb;
    if (q && d >= 6u * q) return k * ((d + 2u * q) / (4u * q));
    spb = tess_steps_per_bar(t);
    return k % spb ? 0xFFFFFFFFu : k / spb;
}

/* KEY B / KEY C: the semitones track tr's notes move by now, its scale with them (A: the key as set, 0). A generator
 * track that FOLLOWs moves with its own section (so a SKIP holds the key too); a melodic STEP track not set OWN with the
 * project's section on its own phrase line (counted as a follower's, from its steps since PLAY). Playing only */
static int32_t fc_key(uint32_t tr)
{
    uint32_t c;
    if (tr >= TESSERA_TRACKS || !(tessera.fc_key[0] | tessera.fc_key[1]) || !tessera.fc_form || !song.playing) return 0;
    if (tessera.mode[tr] != TESS_ENG_OFF) {
        if (!fc_follows(tr)) return 0;
        c = tessera.evolve[tr].sec;
    } else {
        const track_t *t = &trk[tr];
        uint32_t k = seq_run_step[tr], q = seq_div_samples(0u), d = seq_div_samples((uint32_t)t->p[P_SDIV]), bar;
        if (tessera.fc_follow[tr] == 2u || k == 0xFFFFFFFFu || drum_track(t)) return 0;
        bar = q && d >= 6u * q ? fc_bar_of(t, k) : k / tess_steps_per_bar(t);   /* (within a bar too) */
        c = fc_letter_at(fc_at(bar / fc_bars())->pos);
    }
    return c == 1u ? tessera.fc_key[0] : c == 2u ? tessera.fc_key[1] : 0;
}
int32_t tessera_key_now(uint32_t tr) { return fc_key(tr); }

static void tess_sec_go(uint32_t tr, uint32_t sec, uint32_t extra);
/* a following track's step: on the project's phrase line its section changes with the project's (or holds, SKIP; or
 * catches up, behind for any reason) */
static void fc_track_step(const track_t *t, uint32_t tr)
{
    tessera_evolve_t *ev = &tessera.evolve[tr];
    uint32_t k = seq_run_step[tr], bars = fc_bars(), bar, p;
    const fc_st_t *s;
    if (!song.playing || k == 0xFFFFFFFFu || (bar = fc_bar_of(t, k)) == 0xFFFFFFFFu) return;
    ev->bar_cnt = (uint8_t)(bar % bars);              /* (FLOURISH: the phrase's last bar) */
    if (bar % bars) return;
    p = bar / bars;
    s = fc_at(p);
    if ((s->moved & 1u) && fc_skips(s, p, tr)) return;
    if ((s->moved & 1u) || ev->sec != fc_letter_at(s->pos)) tess_sec_go(tr, fc_letter_at(s->pos), s->extra);
}

/* SECTION PC (MIDI OUT's sheet, a track's: tessera.sec_pc), each block (entries_tick, before the downbeat's steps): on
 * a phrase line whose section is not the one last sent (or the first since PLAY), Program Change 0, 1 or 2 (A, B, C) on
 * the MIDI OUT channel of each track set ON, once a channel. The project's section, as the CHAIN page shows it (a
 * track's SKIP or OWN leave it alone). Nothing with FORM OFF, MIDI OUT OFF or the track's channel OFF; a muted track
 * still sends (its gear keeps the form while it rests). Tessera MIDI: a track's PROGRAM A, B or C (FX > PROGRAM, OCT-
 * held) goes instead, with its BANK, to its PORT (midi_out.c mo_prog_send), SECTION PC or not */
static void fc_pc_tick(void)
{
    uint32_t b = bar_n, bars = fc_bars(), c, tr, ch, sent = 0;
#if TESS_MIDI_FX
    uint32_t any = tessera.sec_pc;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) any |= (uint32_t)(tessera.rt[tr].prog_s[0] | tessera.rt[tr].prog_s[1] | tessera.rt[tr].prog_s[2]);
    if (!any || !tessera.fc_form || !song.playing || b % bars) return;
#else
    if (!tessera.sec_pc || !tessera.fc_form || !song.playing || b % bars) return;
#endif
    c = fc_letter_at(fc_at(b / bars)->pos);
    if (c + 1u == fchain.pc_sent) return;
    fchain.pc_sent = (uint8_t)(c + 1u);
    if (settings_midi_out == MIDI_OUT_OFF) return;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
#if TESS_MIDI_FX
        if (c < 3u && tessera.rt[tr].prog_s[c] && (ch = midi_out_channel(&trk[tr])) != MIDI_OUT_NONE) {
            mo_prog_send(tr, ch, tessera.rt[tr].prog_s[c]);
            continue;
        }
#endif
        if (!(tessera.sec_pc >> tr & 1u) || (ch = midi_out_channel(&trk[tr])) == MIDI_OUT_NONE || (sent >> ch & 1u))
            continue;
        sent |= 1u << ch;
#if TESSERA_MIDI_ONLY
        midi_out_event(0x0Cu | mo_port(tr) << 4 | (0xC0u | ch) << 8 | c << 16);
#else
        midi_out_event(0x0Cu | (0xC0u | ch) << 8 | c << 16);
#endif
    }
}

#if TESS_PC_IN
/* Program Change in (the plugin: a DAW's, on any channel; midi_control.c midi_event), the mirror of SECTION PC out:
 *   0..2   the CHAIN's section A, B or C from the next phrase line (FORM on and the letter in the FORM, else nothing;
 *          while stopped, the next PLAY starts on it). The letter playing holds and starts its count again.
 *   8..15  every track's pattern bank 1..8, as the PATTERNS page queues it (motion.c pattern_request: each track when
 *          its pattern comes round, at once while stopped, not while SONG runs).
 * Other numbers do nothing. Nothing is saved: a DAW sends its changes again as it plays */
void tessera_pc_in(uint32_t n)
{
    uint32_t i;
    if (n < 3u) {
        if (tessera.fc_form && fc_len() && fc_letter_at(fc_first(n)) == n) fchain.cue = (uint8_t)(n + 1u);
    } else if (n >= 8u && n < 8u + NPAT) {
        for (i = 0; i < NTRK; i++) (void)pattern_request(&trk[i], n - 8u);
    }
}
#endif

/* the CHAIN page's picture: the FORM's letters (n, 0 OFF), the place playing and the phrases left of it (stopped: the
 * top) */
uint32_t tessera_chain_get(uint8_t seq[4], uint32_t *pos, uint32_t *left)
{
    uint32_t n = fc_len(), i;
    for (i = 0; i < 4u; i++) seq[i] = (uint8_t)fc_letter_at(i);
    *pos = 0;
    *left = fc_rep(0) - 1u;
    if (n && song.playing && fchain.ok) {
        *pos = fchain.now.pos < n ? fchain.now.pos : 0u;
        *left = fchain.now.left;
    }
    return n;
}

/* LANDSCAPE's boat (ui_land.c): how far the project is through its section, the run of phrases on the letter playing
 * (two places of A in a row: one section), 0..1024; *last: 1 in its last bar. -1: no FORM, or stopped. Behind: the
 * places before on the same letter, as the FORM plays them (WANDER and a cue go to a letter's first place); ahead: the
 * phrases fc_step would play, worked out on a copy (the project as it is: a cue stays), 32 at most; a planned piece's
 * last A (held to the end) runs to the phrase line the piece ends on, and once it is ending the boat is there */
int32_t tessera_section_way(int *last)
{
    uint32_t n = fc_len(), bars = fc_bars(), b = bar_n, p = b / bars, beat = seq_beat_samples(), l, k, i, back, r;
    fc_st_t s;
    *last = 0;
    if (!n || !song.playing || !fchain.ok) return -1;
    s = fchain.now.p == p + 1u ? fchain.before : fchain.now;
    for (i = 0; s.p < p && i < 64u; i++) fc_step(&s);
    if (s.pos >= n) s.pos = 0;
    l = fc_letter_at(s.pos);
    r = fc_rep(s.pos);
    back = r - 1u - (s.left < r ? s.left : r - 1u);
    for (i = s.pos; i-- > 0u && fc_letter_at(i) == l;) back += fc_rep(i);
    for (k = 1; k < 32u; k++) {
        fc_step(&s);
        if (fc_letter_at(s.pos) != l) break;
    }
    i = planner_end_phrase();
    if (i == 0xFFFFFFFFu || (i && i <= p && planner_home(p))) return 1024;   /* (its line reached, ending: arrived) */
    if (i > p && planner_home(p + k - 1u)) k = i - p;
    *last = k == 1u && b % bars == bars - 1u;
    b = (back * bars + b % bars) * 4u + beat_n;         /* (beats into the section, then 1/256 of one) */
    return (int32_t)(((b << 8) + (beat ? beat_pos % beat * 256u / beat : 0u)) / ((back + k) * bars));   /* (x 1024 / 256 / 4) */
}

/* a setting of the CHAIN page changed (tess_param_set_body): FORM changed, the live phrase is A again for the project
 * and every follower (the per-track FORM's rule); on to OFF, the tracks stay where they are. PHRASE: the phrases
 * counted on its new length from PLAY, the place kept */
static void fc_changed(uint32_t x, uint32_t was)
{
    uint32_t tr;
    if (x == TX_FC_FORM) {
        if (tessera.fc_form == was) return;
        if (song.playing && fchain.ok) fc_begin(&fchain.now, fchain.now.p), fchain.before = fchain.now;
        if (!tessera.fc_form) return;
        for (tr = 0; tr < TESSERA_TRACKS; tr++)
            if (fc_follows(tr)) tess_form_restart(tr);
    } else if (x == TX_FC_PHRASE && song.playing && fchain.ok) {
        fchain.now.p = bar_n / fc_bars();
        fchain.before = fchain.now;
        if (fchain.before.p) fchain.before.p--;
    }
}
