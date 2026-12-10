/* SPDX-License-Identifier: GPL-3.0-only */
/* The sound browser (the PRESETS knob, SAVE > PRESETS): one list of every sound, in ENGINE_ORDER each engine's factory
 * presets and then its native user slots, then the general user presets. LIST (KNOB 4 of PRESETS) shows all of it, the
 * favourites (FAV, favorites.filter as before), the sounds loaded lately (RECENT, kept in RAM) or one category.
 * Categories follow Felucca 1.4's category.c (Leo Kuroshita, Hügelton Instruments): its numbers 1..8, then Melodee's.
 * Factory presets have a letter each below; native and user slots take the category of a factory sound of their
 * engine with the same name, else the words in their name, cached until a user bank changes (up_gen).
 * A turn moves a pending place in the list, drawn at once; its sound loads when the knob rests (BROWSE_REST_MS) or at
 * once for a slow detent, so a fast turn does not load every sound it passes. Included by ui.c. */
static void preset_go(uint32_t n);

enum { CAT_NONE, CAT_BASS, CAT_LEAD, CAT_PAD, CAT_PLUCK, CAT_KEYS, CAT_DRUM, CAT_FX, CAT_OTHER,
       CAT_ORGAN, CAT_STRING, CAT_BRASS, CAT_WIND, CAT_BELL, CAT_N };
static const char *const CAT_NAME[CAT_N] = {"-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER",
                                            "ORGAN", "STRING", "BRASS", "WIND", "BELL"};
static const char CAT_LETTER[CAT_N + 1u] = "?BLPUKDFOGSRWE";   /* a letter's index is its CAT_* */
static const uint8_t CAT_ORDER[] = {CAT_BASS, CAT_LEAD, CAT_PAD, CAT_KEYS, CAT_ORGAN, CAT_STRING, CAT_BRASS, CAT_WIND,
                                    CAT_PLUCK, CAT_BELL, CAT_DRUM, CAT_FX, CAT_OTHER};   /* LIST's order */

/* the factory presets' categories, a letter per preset in its engine's order; tests/ui_test.c checks each string's
 * length against its engine's preset count. An engine without one: cat_of_engine */
static const char *const PRESET_CAT[NENGINES] = {
#if MELODEE_LEGACY_EXTRAS                                /* (retired: VOICE NOISE) */
    [5] = "PLBF",                                       /* VOICE: CHOIR AAH, VOX LEAD, WOW BASS, WHISPER */
    [11] = "FFFF",                                      /* NOISE */
#endif
#if MELODEE_SID
    [3] = "OLBBBBBBLLLLLLLLPSPPGGKKUUERFFFF"           /* SID */
#if TESS_SPRING
          "FF"                                          /* (DUB SIREN, PULL UP) */
#endif
    ,
#endif
#if TRIO_ON
    [6] = "BLLEPPSPPBLWFRPP",                           /* TRIO: FAT BASS .. CHIP CHOIR, then the warm set (WARM PAD .. SWEEP PAD) */
#endif
#if PHYS_ON
    [9] = "EKUSKDDSUEEPUUSDP",                          /* PHYS: BELL TREE, MARIMBA, PLUCK, BOWED METAL, KALIMBA, HAND DRUM, TOMS,
                                                         * DRONE STRING, HARP, VIBES, GONG, SINGING BOWL, DULCIMER, SITAR,
                                                         * BOWED STRING, TIMPANI, SYMPATHY */
#endif
    [10] = MELODEE_SID_KIT ? "DDDD" : "DD",             /* DRUM: the kits (808, 909; SID, SID DIGI) */
    [12] = "KEBRPEGUKRBEEKGSPLUEWEBEOPPPFEEEDEDDUUUU",  /* FM6, INIT VOICE, ZEN-1's (SOFT PAD .. KUGO HARP) */
#if MELODEE_ORACLE
    [19] = "OPPSRLBBBUEKKUPFFLPPUWKK",                     /* ORACLE (oracle_sounds.h): INIT ORACLE .. DUB CHORD */
#endif
#if MELODEE_PLAITS
    [21] = "OBPLKEBGUEE",                          /* MACRO (eng_macro.c MC_PRESETS) */
#endif
#if MELODEE_PHASE
    [15] = "RGSLEURRSPPPGGBBBBUUKKEEEPFLLLFLF"     /* PHASE (eng_phase.c PHASE_PRESETS): BRASS .. WIRE, FANFARE .. ORBIT */
#if TESS_SPRING
           "F"                                     /* (WAIL SIREN) */
#endif
    ,
#endif
};
static uint32_t cat_of_engine(uint32_t e) { return e == ENGI_DRUM ? CAT_DRUM : e == 11u ? CAT_FX : CAT_OTHER; }
static uint32_t preset_cat(uint32_t e, uint32_t k)           /* factory preset k of engine e */
{
    const char *s = e < NENGINES ? PRESET_CAT[e] : 0;
    uint32_t c;
    if (!s || !s[0] || k >= ENGINES[e]->npresets)
        return cat_of_engine(e);
    for (c = 1; c < CAT_N && CAT_LETTER[c] != s[k]; c++)
        ;
    return c < CAT_N ? c : cat_of_engine(e);
}

/* a name's category from its words: the first rule whose word starts a word of the name ('|': and ends it) */
static const struct { uint8_t cat; const char *w; } CAT_WORDS[] = {
    {CAT_KEYS, "PIANO"}, {CAT_KEYS, "EP|"}, {CAT_KEYS, "E.P"}, {CAT_KEYS, "TINE"}, {CAT_KEYS, "WURL"},
    {CAT_KEYS, "CLAV"}, {CAT_KEYS, "HARPSI"}, {CAT_KEYS, "KEYS"}, {CAT_KEYS, "HONKY"}, {CAT_KEYS, "RHODES"},
    {CAT_ORGAN, "ORGAN"}, {CAT_ORGAN, "DRAWBAR"}, {CAT_ORGAN, "HARMONIUM"}, {CAT_ORGAN, "ACCORDION"},
    {CAT_ORGAN, "LESLIE"}, {CAT_ORGAN, "CHURCH"},
    {CAT_BELL, "BELL"}, {CAT_BELL, "STEEL DRUM"}, {CAT_BELL, "TUNED"}, {CAT_BELL, "MARIMBA"}, {CAT_BELL, "XYLO"},
    {CAT_BELL, "VIBRAPHONE"}, {CAT_BELL, "VIBES"}, {CAT_BELL, "MALLET"}, {CAT_BELL, "KALIMBA"}, {CAT_BELL, "GAMELAN"},
    {CAT_BELL, "MUSIC BOX"}, {CAT_BELL, "TUBULAR"}, {CAT_BELL, "GONG"}, {CAT_BELL, "CHIME"}, {CAT_BELL, "CARILLON"},
    {CAT_BELL, "GLOCK"}, {CAT_BELL, "CELESTA"},
    {CAT_DRUM, "DRUM"}, {CAT_DRUM, "KIT|"}, {CAT_DRUM, "PERC"}, {CAT_DRUM, "CONGA"}, {CAT_DRUM, "BONGO"},
    {CAT_DRUM, "TAIKO"}, {CAT_DRUM, "HAT"}, {CAT_DRUM, "TIMPAN"}, {CAT_DRUM, "TOM|"}, {CAT_DRUM, "SNARE"},
    {CAT_DRUM, "KICK"}, {CAT_DRUM, "CLAP"}, {CAT_DRUM, "808"}, {CAT_DRUM, "909"},
    {CAT_BASS, "BASS"}, {CAT_BASS, "SUB|"},
    {CAT_LEAD, "LEAD"}, {CAT_LEAD, "LD|"}, {CAT_LEAD, "SOLO"}, {CAT_LEAD, "SYNC"}, {CAT_LEAD, "GLIDE"},
    {CAT_PAD, "PAD"}, {CAT_PAD, "CHOIR"}, {CAT_PAD, "CHORAL"}, {CAT_PAD, "VOICE"}, {CAT_PAD, "VOCAL"},
    {CAT_PAD, "VOX"}, {CAT_PAD, "AAH"}, {CAT_PAD, "SWELL"}, {CAT_PAD, "DREAM"}, {CAT_PAD, "DRONE"}, {CAT_PAD, "ATMOS"},
    {CAT_STRING, "STRING"}, {CAT_STRING, "CELLO"}, {CAT_STRING, "VIOL"}, {CAT_STRING, "ORCHESTRA"},
    {CAT_STRING, "ENSEMBLE"},
    {CAT_BRASS, "BRASS"}, {CAT_BRASS, "HORN"}, {CAT_BRASS, "TRUMPET"}, {CAT_BRASS, "TROMBONE"}, {CAT_BRASS, "TUBA"},
    {CAT_BRASS, "STAB"},
    {CAT_WIND, "FLUTE"}, {CAT_WIND, "SAX"}, {CAT_WIND, "CLARINET"}, {CAT_WIND, "REED"}, {CAT_WIND, "RECORDER"},
    {CAT_WIND, "HARMONICA"}, {CAT_WIND, "WHISTLE"}, {CAT_WIND, "OBOE"}, {CAT_WIND, "WINDS"},
    {CAT_PLUCK, "PLUCK"}, {CAT_PLUCK, "GUITAR"}, {CAT_PLUCK, "GTR"}, {CAT_PLUCK, "HARP|"}, {CAT_PLUCK, "KOTO"},
    {CAT_PLUCK, "SITAR"}, {CAT_PLUCK, "NYLON"}, {CAT_PLUCK, "PIZZ"}, {CAT_PLUCK, "ARP"}, {CAT_PLUCK, "BANJO"},
    {CAT_FX, "NOISE"}, {CAT_FX, "SWEEP"}, {CAT_FX, "ALIEN"}, {CAT_FX, "SIREN"}, {CAT_FX, "LASER"}, {CAT_FX, "RISER"},
    {CAT_FX, "FX"}, {CAT_FX, "SFX"}, {CAT_FX, "WIND|"}, {CAT_FX, "RAIN"}, {CAT_FX, "JET|"}, {CAT_FX, "ROBOT"},
};
static uint32_t up_ch(char c) { return (uint32_t)(c >= 'a' && c <= 'z' ? c - 32 : c); }
static int word_ch(char c)
{
    uint32_t u = up_ch(c);
    return (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9');
}
static int name_has_word(const char *nm, const char *w)
{
    uint32_t i, j;
    for (i = 0; nm[i]; i++) {
        if (i && word_ch(nm[i - 1u]))
            continue;
        for (j = 0; w[j] && w[j] != '|' && nm[i + j] && up_ch(nm[i + j]) == (uint32_t)w[j]; j++)
            ;
        if (w[j] == '|' ? !word_ch(nm[i + j]) : !w[j])
            return 1;
    }
    return 0;
}
static int name_same(const char *a, const char *b)           /* the first 12 characters, any case */
{
    uint32_t i;
    for (i = 0; i < 12u && (a[i] || b[i]); i++)
        if (up_ch(a[i]) != up_ch(b[i]))
            return 0;
    return 1;
}
static uint32_t cat_guess(uint32_t e, const char *nm)
{
    const engine_t *en = ENGINES[e % NENGINES];
    uint32_t k;
    if (e == ENGI_DRUM || e == 11u)
        return cat_of_engine(e);
    for (k = 0; k < en->npresets; k++)
        if (name_same(eng_preset(en, k)->name, nm))
            return preset_cat(e % NENGINES, k);
    for (k = 0; k < NELEM(CAT_WORDS); k++)
        if (name_has_word(nm, CAT_WORDS[k].w))
            return CAT_WORDS[k].cat;
    return CAT_OTHER;
}

/* list entries: src is the engine of a factory preset, else USER_NATIVE_FM (FM6's own user sounds) or USER_GENERAL;
 * k the preset or the slot. The slots' categories: a nibble each (0: not worked out yet), dropped when up_gen moves.
 * (The CZ-1's and the Prophet's user banks are kept, not listed: their engines retired 2026-10-22) */
#define BRW_FM 64u                                     /* (native_presets.c NATIVE_FM_SLOTS) */
#define BRW_DYN (BRW_FM + UP_SLOTS)
static uint8_t cat_dyn[BRW_DYN / 2u];
static uint32_t cat_dyn_gen = 0xFFFFFFFFu;
static int src_slot(uint32_t src)
{
    return src == USER_GENERAL || src == USER_NATIVE_FM;
}
static uint32_t src_engine(uint32_t src, uint32_t k)       /* the engine that plays entry src, k */
{
    return src == USER_NATIVE_FM ? ENGI_FM6 : src == USER_GENERAL ? up_engine(k) % NENGINES : src % NENGINES;
}
static uint32_t entry_cat(uint32_t src, uint32_t k)
{
    uint32_t i, c;
    char nm[16];
    if (!src_slot(src))
        return preset_cat(src % NENGINES, k);
    i = src == USER_NATIVE_FM ? k : BRW_FM + k;
    if (i >= BRW_DYN)
        return CAT_OTHER;
    if (cat_dyn_gen != up_gen) {
        memset(cat_dyn, 0, sizeof cat_dyn);
        cat_dyn_gen = up_gen;
    }
    c = (cat_dyn[i / 2u] >> (i % 2u * 4u)) & 15u;
    if (!c) {
        if (src == USER_GENERAL)
            up_name(k, nm);
        else
            native_name(src_engine(src, k), k, nm);
        c = cat_guess(src_engine(src, k), nm);
        cat_dyn[i / 2u] |= (uint8_t)(c << (i % 2u * 4u));
    }
    return c;
}
static int entry_ok(uint32_t src, uint32_t k)              /* (a RECENT entry may have been erased since) */
{
    if (src == USER_GENERAL)
        return up_used(k);
    if (src_slot(src))
        return native_used(src_engine(src, k), k);
    return src < NENGINES && eng_ok(src) && k < ENGINES[src]->npresets;
}

/* the entry track t plays (USER_GENERAL, UP_SLOTS: none of the list's) */
static void cur_entry_of(const track_t *t, uint32_t *src, uint32_t *k)
{
    uint32_t u = user_of(t), e = t->eng_req % NENGINES, np = ENGINES[e]->npresets;
    if (u < USER_NONE && t->user_native) {
        *src = USER_NATIVE_FM;
        *k = u;
    } else if (u < UP_SLOTS) {
        *src = USER_GENERAL;
        *k = u;
    } else {
        *src = e;
        *k = np ? t->preset % np : 0u;
    }
}
static void cur_entry(uint32_t *src, uint32_t *k) { cur_entry_of(TSEL, src, k); }

/* RECENT: the sounds loaded by browsing, newest first (src << 8 | k; RAM only) */
#define RECENT_N 8u
static uint16_t recent[RECENT_N];
static uint8_t recent_n;
static void recent_push(uint32_t src, uint32_t k)
{
    uint16_t v = (uint16_t)(src << 8 | (k & 0xFFu));
    uint32_t i, j = recent_n < RECENT_N ? recent_n : RECENT_N - 1u;
    for (i = 0; i < recent_n; i++)
        if (recent[i] == v) {
            j = i;
            break;
        }
    if (j == recent_n)
        recent_n++;
    for (; j; j--)
        recent[j] = recent[j - 1u];
    recent[0] = v;
}

/* LIST: 0 ALL, 1 FAV, 2 RECENT, then a category (CAT_ORDER), then an engine (ENGINE_ORDER: its sounds alone, factory
 * and user, so an ORACLE pad is easy to find; after the categories, so LIST's first places stay where they were and
 * the kinds of sound come before the engines that make them: 2026-11-17). Each track browses its own (list_trk, RAM):
 * the one picked while it was selected, so PRESETS on one track never turns its sound into the kind another track
 * picked (upstream Melodee 38aa10b). A track without one (power-on, a project) takes the last one picked, kept with
 * the settings: a category as the one of its own sound, an engine as its own engine. The category is kept in a byte
 * no engine uses (lcat: CAT_*, 0 none; earlier firmware ignores it and keeps showing ALL / FAV as favorites.filter
 * says, as do the editor and backups; settings_persist.c puts it back to ALL at a load: Tessera, 2026-10-21); RECENT
 * and an engine are not kept (RAM, list_recent and list_eng: UI state, ALL again at power-on) */
#define list_lcat (favorites.factory[15][29])
enum { LM_ALL, LM_FAV, LM_RECENT, LM_CAT };
#define LM_ENG (LM_CAT + NELEM(CAT_ORDER))                  /* the engines, eng_vis(m - LM_ENG) */
#define LM_N (LM_ENG + NENG_SHOWN)
static uint8_t list_recent, list_eng;
static uint8_t list_trk[NTRK];                             /* each track's LIST + 1, 0 none */
static struct { uint8_t on, trk, mode, x; uint16_t n; uint32_t t; } brw;   /* the pending place: list index n; x the
                                                                             * turn's acceleration (the browser's badge) */
static uint32_t list_cat(uint32_t c)                       /* category c's LIST (none: ALL) */
{
    uint32_t i;
    for (i = 0; i < NELEM(CAT_ORDER) && CAT_ORDER[i] != c; i++)
        ;
    return i < NELEM(CAT_ORDER) ? LM_CAT + i : LM_ALL;
}
static uint32_t list_saved(void)                            /* the last LIST picked */
{
    if (favorites.filter)
        return LM_FAV;
    if (list_recent)
        return LM_RECENT;
    if (list_eng)
        return LM_ENG;
    return list_lcat ? list_cat(list_lcat) : LM_ALL;
}
static uint32_t trk_list(uint32_t t)                        /* the LIST track t browses */
{
    uint32_t m = list_trk[t % NTRK], src, k;
    if (m)
        return m - 1u;
    m = list_saved();
    if (m < LM_CAT)
        return m;
    cur_entry_of(&trk[t % NTRK], &src, &k);
    return m >= LM_ENG ? LM_ENG + eng_rank(src_engine(src, k)) : list_cat(entry_cat(src, k));
}
static uint32_t list_mode(void) { return trk_list(song.sel); }
static void list_forget(void) { memset(list_trk, 0, sizeof list_trk); }   /* every track: the last LIST picked */
static void list_set(uint32_t m)                            /* the selected track's LIST (the others keep theirs) */
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        if (!list_trk[t])
            list_trk[t] = (uint8_t)(trk_list(t) + 1u);
    list_trk[song.sel % NTRK] = (uint8_t)(m + 1u);
    favorites.filter = m == LM_FAV;
    list_recent = m == LM_RECENT;
    list_eng = m >= LM_ENG;
    list_lcat = (uint8_t)(m >= LM_CAT && m < LM_ENG ? CAT_ORDER[m - LM_CAT] : 0u);
    brw.on = 0;
}
static const char *list_name(uint32_t m)
{
    return m == LM_ALL ? "ALL" : m == LM_FAV ? "FAV" : m == LM_RECENT ? "RECENT" :
           m >= LM_ENG ? ENGINES[eng_vis(m - LM_ENG)]->name :
           CAT_NAME[m - LM_CAT < NELEM(CAT_ORDER) ? CAT_ORDER[m - LM_CAT] : CAT_OTHER];
}
static int list_keep(uint32_t m, uint32_t src, uint32_t k)
{
    return m == LM_ALL ? 1 : m == LM_FAV ? favorite_has(src, k) :
           m >= LM_ENG ? m < LM_N && src_engine(src, k) == eng_vis(m - LM_ENG) :
           m >= LM_CAT ? entry_cat(src, k) == CAT_ORDER[m - LM_CAT] : 0;
}

#if TESS_HAS_POINTER
/* FIND (a mouse's builds: the browser's search box, Cosmati audit G5): the list keeps only sounds whose name has the
 * text typed, any case; empty: all. Cleared when the browser is left (browse_poll) */
static char br_find[16];
static void entry_label(uint32_t e, uint32_t k, char *tag, char *nm);   /* ui_graph.c */
static char find_up(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
static int list_found(uint32_t src, uint32_t k)
{
    char tag[8], nm[16];
    const char *h;
    uint32_t i, j;
    if (!br_find[0])
        return 1;
    tag[0] = nm[0] = 0;
    entry_label(src, k, tag, nm);
    h = nm[0] ? nm : tag;
    for (i = 0; h[i]; i++) {
        for (j = 0; br_find[j] && h[i + j] && find_up(h[i + j]) == find_up(br_find[j]); j++)
            ;
        if (!br_find[j])
            return 1;
    }
    return 0;
}
#else
#define list_found(src, k) 1
#endif

/* one pass over the list LIST keeps: *total its length; the place of entry (ws, wk) (total: not in it); entry n in
 * *as, *ak (USER_GENERAL, UP_SLOTS past the end). The segments: 2 per engine in ENGINE_ORDER (factory, native), then
 * the user presets */
#define LSEG_USER (2u * NENG_SHOWN)
static uint32_t lseg_src(uint32_t seg)
{
    uint32_t e;
    if (seg >= LSEG_USER)
        return USER_GENERAL;
    e = eng_vis(seg / 2u);
    return !(seg & 1u) ? e : USER_NATIVE_FM;   /* (a native segment: FM6's; the others have none, native_limit) */
}
static uint32_t lseg_len(uint32_t seg)
{
    uint32_t e;
    if (seg >= LSEG_USER)
        return UP_SLOTS;
    e = eng_vis(seg / 2u);
    return seg & 1u ? native_limit(e) : preset_shown(e);
}
static uint32_t list_scan(uint32_t m, uint32_t ws, uint32_t wk, uint32_t n, uint32_t *as, uint32_t *ak,
                          uint32_t *total)
{
    uint32_t seg, src, k, i, c = 0, pos = 0xFFFFFFFFu;
    *as = USER_GENERAL;
    *ak = UP_SLOTS;
    if (m == LM_RECENT) {
        for (i = 0; i < recent_n; i++) {
            src = recent[i] >> 8;
            k = recent[i] & 0xFFu;
            if (!entry_ok(src, k) || !list_found(src, k))
                continue;
            if (src == ws && k == wk)
                pos = c;
            if (c == n)
                *as = src, *ak = k;
            c++;
        }
    } else {
        for (seg = 0; seg <= LSEG_USER; seg++) {
            uint32_t len = lseg_len(seg), slot = seg >= LSEG_USER || (seg & 1u), init;
            src = lseg_src(seg);
            init = slot || !len ? 0u : preset_init(src);   /* (an engine's INIT first: FM6's comes after F24) */
            for (i = 0; i < len; i++) {
                k = !i ? init : i - 1u + (i - 1u >= init);  /* then the rest in order (FM6: F1.., ZEN-1's after F24) */
                if (slot && !(src == USER_GENERAL ? up_used(k) : native_used(src_engine(src, k), k)))
                    continue;
                if (!list_keep(m, src, k) || !list_found(src, k))
                    continue;
                if (src == ws && k == wk)
                    pos = c;
                if (c == n)
                    *as = src, *ak = k;
                c++;
            }
        }
    }
    *total = c;
    return pos == 0xFFFFFFFFu ? c : pos;
}
static uint32_t list_cur(uint32_t *total)                   /* the loaded sound's place (total: not in the list) */
{
    uint32_t s, k, as, ak;
    cur_entry(&s, &k);
    return list_scan(list_mode(), s, k, 0xFFFFFFFFu, &as, &ak, total);
}
/* the whole list (ALL), whatever LIST shows: the loaded sound's place, entry n */
static uint32_t preset_all_pos(uint32_t *total)
{
    uint32_t s, k, as, ak;
    cur_entry(&s, &k);
    return list_scan(LM_ALL, s, k, 0xFFFFFFFFu, &as, &ak, total);
}
static uint32_t preset_all_at(uint32_t n, uint32_t *k)
{
    uint32_t total, src;
    list_scan(LM_ALL, 0xFFFFFFFFu, 0, n, &src, k, &total);
    return src;
}
static int browse_pending(void) { return !TESSERA_MIDI_ONLY && brw.on && brw.trk == song.sel && brw.mode == list_mode(); }
static void recent_loaded(void)                            /* after a browsing load: the sound joins RECENT */
{
    uint32_t src, k;
    if (list_mode() == LM_RECENT)                           /* (browsing RECENT does not reorder it under the knob) */
        return;
    cur_entry(&src, &k);
    recent_push(src, k);
}

/* the place the list shows: the pending one while browsing, else the loaded sound's */
static uint32_t preset_pos(uint32_t *total)
{
    uint32_t cur = list_cur(total);
    return browse_pending() && brw.n < *total ? brw.n : cur;
}
static uint32_t preset_at(uint32_t n, uint32_t *k)         /* list entry n: its src, *k */
{
    uint32_t total, src;
    list_scan(list_mode(), 0xFFFFFFFFu, 0, n, &src, k, &total);
    return src;
}
/* the entry the PRESETS page and HOME show as the sound: the pending one, else the loaded one */
static uint32_t browse_shown(uint32_t *k)
{
    uint32_t src;
    if (browse_pending())
        return preset_at(brw.n, k);
    cur_entry(&src, k);
    return src;
}
static void browse_commit(void)                             /* load the pending sound now */
{
    uint32_t total, n = brw.n, cur;
    if (TESSERA_MIDI_ONLY || !brw.on)                       /* (Tessera MIDI: never browsed, so never pending) */
        return;
    brw.on = 0;
    if (brw.trk != song.sel || brw.mode != list_mode())
        return;
    cur = list_cur(&total);
    if (n < total && n != cur)
        preset_go(n);
    ui.force = 1;
}
#define BROWSE_REST_MS 120u
#if TESS_HAS_POINTER
/* AUDITION (a mouse's builds, Cosmati audit G5): a sound loaded from the browser while the transport is stopped plays a
 * short phrase on its track, so a click on a sound is heard: root, fifth, octave, root (a drum kit: kick, hat, snare,
 * hat). PLAY, a key played, another track or another load ends it */
static struct { uint8_t on, i, trk, note; uint32_t t; } aud;
static const uint16_t AUD_AT[5] = {0, 200, 400, 600, 1300};   /* each note's start, then the end (ms) */
static void audition_off(void)
{
    if (aud.note)
        trk_note_off(&trk[aud.trk % NTRK], aud.note);
    aud.note = 0;
}
static void audition_start(void)
{
    audition_off();
    aud.on = !song.playing;
    aud.i = 0;
    aud.trk = song.sel;
    aud.t = fm1_ms;
}
static void audition_poll(void)
{
    static const uint8_t MEL[4] = {0, 7, 12, 0}, DRM[4] = {36, 42, 38, 42};
    track_t *t = &trk[aud.trk % NTRK];
    uint32_t dt = fm1_ms - aud.t, held = live_held[aud.trk % NTRK][0] | live_held[aud.trk % NTRK][1] |
                                          live_held[aud.trk % NTRK][2] | live_held[aud.trk % NTRK][3];
    if (!aud.on)
        return;
    if (song.playing || aud.trk != song.sel || held || aud.i >= 4u && dt >= AUD_AT[4]) {
        audition_off();
        aud.on = 0;
        return;
    }
    if (aud.i < 4u && dt >= AUD_AT[aud.i]) {
        audition_off();
        aud.note = drum_track(t) ? DRM[aud.i] : (uint8_t)(48 + t->p[P_ROOT] % 12 + MEL[aud.i]);
        trk_note_on(t, aud.note, 96);
        aud.i++;
    }
}
#endif
static void browse_poll(void)
{
    if (brw.on && fm1_ms - brw.t >= BROWSE_REST_MS)
        browse_commit();
#if TESS_HAS_POINTER
    audition_poll();
    if (br_find[0] && (ui.home || cur_page()->graph != GR_BROWSE)) {   /* (the browser left: FIND cleared) */
        br_find[0] = 0;
        ui.force = 1;
    }
#endif
}

/* a turn of the knob role by s detents: the list moves by its acceleration (list_accel), wrapping at its ends on a
 * slow single detent as before; a slow detent loads at once, a fast turn waits for the knob to rest */
static int32_t list_accel(uint32_t role, int32_t s, uint32_t total, uint32_t *fast);
static void browse_turn(uint32_t role, int32_t s)
{
    uint32_t total, loaded, cur, n, fast, m = list_mode();
    int32_t d;
    if (brw.on && !browse_pending())
        brw.on = 0;
    loaded = list_cur(&total);
    if (!total) {
        ui_message(m == LM_FAV ? "NO FAVORITES" : m == LM_RECENT ? "NO RECENT SOUND" : "LIST IS EMPTY");
        return;
    }
    d = list_accel(role, s, total, &fast);
    brw.x = (uint8_t)clamp((d < 0 ? -d : d) / (s < 0 ? -s : s), 1, 99);
    cur = brw.on && brw.n < total ? brw.n : loaded;
    if (cur >= total)                                       /* the sound is not in the list: its first or last */
        n = d > 0 ? 0u : total - 1u;
    else if (!fast && (d == 1 || d == -1))
        n = (cur + (d > 0 ? 1u : total - 1u)) % total;
    else
        n = (uint32_t)clamp((int32_t)cur + d, 0, (int32_t)total - 1);
    if (fast) {
        brw.on = 1;
        brw.trk = song.sel;
        brw.mode = (uint8_t)m;
        brw.n = (uint16_t)n;
        brw.t = fm1_ms;
        return;
    }
    brw.on = 0;
    if (n != loaded)
        preset_go(n);
}
