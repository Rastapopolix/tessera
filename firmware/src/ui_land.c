/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* LANDSCAPE (GLO, the Mono look): rain on water at night, played by the music. A track's note is a drop (busy music:
 * thinned, land_drop): where it lands across the water is its pitch (low at the left), how near is its track (T1 far,
 * T4 near; eight tracks: T5..T8 as T1..T4, in their own lighter inks), how wide its rings
 * open its velocity. ENERGY's tide gathers the clouds and lowers them (full) or thins them (sparse); while playing they
 * drift. Stars come out as the music thins, all of them when nothing has played for a while; then the reflections
 * ripple slowly, the only thing drawn again. Drawn from code; the notes come from land_feed.c, read only while the page is open. The
 * whole page below the header (no dials: the knobs are the project's MACRO 1..4, as on PERF, a readout while turned). GROUND LIGHT: the same water by day, a sun in the
 * moon's place and no stars.
 * The layers each tell something, and only when switched on: a PIECE's time moves the moon on its arc and its phase (a
 * thin crescent rising, full at the zenith, the other crescent setting), its
 * last tenth dusk by day and the stars coming out by night; each CHAIN
 * section has a shore of its own (the new one comes in from the right, the rain already on the water left behind with
 * the old) and a shooting star marks the FORM coming round;
 * in Tessera MIDI a boat, a boatman in his kasa poling a roofed wasen, crosses the water left to right over each
 * section, its lantern lit for the section's last bar, then sets out again from the left on the next;
 * ENERGY's tide is the wind in the clouds (right as it builds, left as it thins, still at the turns), its rests a mist
 * on the water. A named project is a place of its own: its name seeds the hills, the stars, where the moon rests, its
 * kind (islands, land cut by narrow channels, or all land) and one thing on each section's shore, never two: on A the
 * torii (all land: a seated Buddha in its place), on B..D a pagoda, a stone lantern lit by the music and a pine (rarely
 * a cherry, letting fall a few slow petals), in an order of its own, some shores bare; a channels place an arched
 * bridge over its first channel. Each stands in the water upside down, rippling (unnamed: the shore as before, bare).
 * Nothing else moves on the water but the rain and the petals. Included by ui_mono.c */
#define LAND_TOP 10                                     /* the scene's rows: LAND_TOP .. MO_PY1 - 1 */
#define LAND_H 66                                       /* the water's line */
#define LAND_RIP 12                                     /* rings at once (the oldest gives way) */
#define LAND_LIFE 1600u                                 /* ms a ring opens and fades */
#define LAND_GAP_TR 400u                                /* calm rain: a track's next drop this long after its last at the
                                                         * soonest (a sixteenth-note part: about one in three) */
#define LAND_GAP_ALL 150u                               /* .. and any drop this long after the last (about 7 a second at
                                                         * most, so the rings open and fade before they are taken) */
#define LAND_LONE 1000u                                 /* .. but a track quiet this long rains at once (a rare note shows) */
#define LAND_STARS 28
#if TESSERA_MIDI_ONLY || MELODEE_EXT                   /* (room in its flash, Cosmati's: the night alive while nothing plays) */
#define LAND_QUIET_FLICKER !(fm1_ms >> 8 & 15u)         /* the lantern flickers now and then */
#define LAND_TWINKLE(s) ((s >> 23 ^ fm1_ms >> 9) & 7u)  /* a bright star dims now and then */
#define LAND_NIGHT_T (ux.light ? 0u : fm1_ms >> 9)      /* so the night is drawn again twice a second */
#else
#define LAND_QUIET_FLICKER 0u
#define LAND_TWINKLE(s) 1u
#define LAND_NIGHT_T 0u
#endif
#define LAND_RIPT (song.playing ? fm1_ms / 80u : fm1_ms / 400u)   /* the reflections ripple stopped too, slower */
#define LAND_RIP_STOP 1
#define LAND_MX 94                                      /* the moon (LENGTH FREE: it stays here) */
#define LAND_MY 22
#define LAND_ML 8                                       /* a planned piece: its arc, rising at the left, highest */
#define LAND_MR 111                                     /* half way, setting at the right */
#define LAND_MT (LAND_TOP + 7)
#define LAND_MB (LAND_H - 4)
#define LAND_FISH_MS 30000u                             /* a fish jumps once the page has been quiet this long */
#define LAND_FISH_T 900u                                /* ms in the air */
#define LAND_TRAV_MS 1800u                              /* ms a new section's shore takes to come in */
#define LAND_STAR_MS 900u                               /* ms a shooting star takes to cross */
#define LAND_BOAT_Y (LAND_H + 6)                        /* the boat's top row; the far track's rings open behind it */
#define LAND_BOAT_W 21
#define LAND_PASSES (TESSERA_MIDI_ONLY ? 2u : 1u)       /* the rings in two passes round the boat (Tessera MIDI's alone) */

/* a MOSAIC kind of palette: each part of the scene an ink of its four that suits it (Theo, beta3): the moon, the far
 * hills, the water (its line and the moon in it), as track ink 0..3, or 4 the palette's white; the stars white; on GROUND
 * LIGHT the sun in the moon's place (SUNSET's moon ink is CHARCOAL on paper: its sun CRIMSON). A one-ink
 * palette: its ink, as before (its track inks are the ink, its white the ink) */
static const struct { char name[7]; uint8_t moon, hills, water, sun, gate; } LAND_INKS[] = {
    {"MOSAIC", 0, 3, 1, 0, 2},                          /* yellow moon, green hills, blue water; by day a sepia sun; a pink gate */
    {"SUNSET", 3, 2, 0, 1, 1},                          /* yellow moon, lilac hills, orange water; a crimson sun and gate */
    {"OCEAN", 4, 2, 1, 4, 3},                           /* white moon, green hills, teal water; a charcoal sun */
    {"NEON", 3, 2, 0, 3, 1},                            /* orange moon, lime hills, cyan water; a sepia sun */
};
static uint16_t land_ink(uint32_t part, int dim)       /* part: 0 moon (by day the sun), 1 hills, 2 water, 3 the gate */
{
    uint32_t i, k = 4u;
    for (i = 0; i < sizeof LAND_INKS / sizeof LAND_INKS[0]; i++)
        if (str_eq(UI_PALETTES[ux.pal].name, LAND_INKS[i].name))
            k = part == 0u ? (ux.light ? LAND_INKS[i].sun : LAND_INKS[i].moon) : part == 1u ? LAND_INKS[i].hills
                                                                                 : part == 2u ? LAND_INKS[i].water
                                                                                              : LAND_INKS[i].gate;
    if (k > 3u) return dim ? MO_DIM : MO_HOT;
    return dim ? mo_tdim(k) : T_TRK(k);
}

static struct {
    uint32_t t0[LAND_RIP];                              /* when the drop landed (fm1_ms) */
    int8_t x[LAND_RIP];                                 /* (signed: a travel carries it off at the left, land_carry) */
    uint8_t y[LAND_RIP], r[LAND_RIP], tr[LAND_RIP], vel[LAND_RIP], used[LAND_RIP];
    uint32_t last, drift, act, n, flk;                  /* last frame (ms), drift (ms played), notes lately (Q8), drops;
                                                         * the notes of the last half second or so (Q8: the lantern) */
    uint8_t gl;                                         /* the lantern's glow over its 4: 0..2 */
    uint8_t rd;                                         /* the feed read up to here */
    int32_t mx, my;                                     /* the moon (1/16 cells) */
    uint8_t mset;                                       /* placed since the page opened */
    uint32_t quiet, ft0;                                /* ms since the last note (page open), the fish's jump */
    uint8_t fish, fx;                                   /* 0 none this silence, 1 in the air, 2 jumped; where from */
    uint32_t seed;                                      /* the place: the project name's hash (0 unnamed: as before) */
    uint32_t lp, tt0, st0, tk;                          /* the piece played (Q16), a travel's start, a star's, the 100 ms tick */
    int32_t cdr, ew;                                    /* the clouds' drift (ms, signed: the wind), ENERGY at the last look */
    uint16_t ph;                                        /* the moon's phase: the PIECE's SHAPE now (Q15) */
    int8_t wind;                                        /* -3 .. 3: ENERGY falling .. rising (the clouds' speed) */
    uint8_t sec, from, cpos, mist, wt;                  /* CHAIN's section, the one travelled from, its place; mist 0..16 */
    uint8_t gx[4], gp[4], el[4], bx[4];                 /* each section's shore: its element's left column, its terrace's */
    uint8_t kind, wax;                                  /* height, what it is (LE_), the bridge's middle; the place's kind */
    int16_t bw;                                         /* the boat: 0..1024 across its section (-1: none, no FORM or stopped) */
    uint8_t bsec, blit;                                 /* the section it crosses; its lantern lit (the section's last bar) */
    uint8_t togo;                                       /* the travel's way the rings are still to be carried (120..0) */
    uint32_t lt[8], la;                                 /* when each track last rained (land_drop), any track */
} land;

/* the moon: still while LENGTH is FREE; a planned piece's time played moves it on an arc, left to right (planner.c's
 * time, so a tempo change never jumps it), gliding where the plan is drawn again; END STOP: it sets behind the hills
 * with the tails; stopped: where it was (just opened: rising); a new start, LOOP's or NEW's: rising again at once */
static void land_moon(uint32_t dt)
{
    uint32_t p = 0, left;
    int32_t tx, ty, d;
    if (!pl_secs()) {                                   /* (a named place: the moon rests where its name says) */
        uint32_t h = land.seed * 2654435761u;
        land.mx = (land.seed ? 20 + (int32_t)((h >> 8 & 127u) * 80u >> 7) : LAND_MX) * 16;
        land.my = (land.seed ? 17 + (int32_t)(h >> 28) * 11 / 15 : LAND_MY) * 16, land.mset = 0, land.lp = 0;
        return;
    }
    if (song.playing) tessera_piece_get(&p, &left);
    else if (land.mset) return;
    if (p > 65536u) p = 65536u;
    land.lp = p;                                        /* (the phase: how far the moon has climbed, evenly in its time: */
    left = p < 32768u ? p : 65536u - p;                 /*  a thin crescent at the horizon, full at the zenith half way, */
    land.ph = (uint16_t)(left > 32767u ? 32767u : left);   /* the other thin crescent as it sets) */
    land.wax = p < 32768u;                              /* (climbing: waxing) */
    tx = (LAND_ML + (int32_t)(p * (uint32_t)(LAND_MR - LAND_ML) >> 16)) * 16;
    ty = (LAND_MB * 16 - (LAND_MB - LAND_MT) * 16 * mo_sin((int32_t)(p >> 9)) / 127);
    if (song.playing && plan.ending) ty = (LAND_H + 8) * 16;
    if (!land.mset || (p < 1024u && land.mx > tx + 16 * 16)) {
        land.mx = tx, land.my = ty, land.mset = 1;
        return;
    }
    dt = dt > 500u ? 500u : dt;                         /* (a glide of about a second) */
    d = (tx - land.mx) * (int32_t)dt / 1000;
    land.mx += d ? d : (tx > land.mx) - (tx < land.mx);
    d = (ty - land.my) * (int32_t)dt / 1000;
    land.my += d ? d : (ty > land.my) - (ty < land.my);
}
/* a named place's kind, from its seed: 0 islands (most), 1 land with narrow channels (a quarter), 2 all land (1 in 8:
 * a seated Buddha in the torii's place) */
static uint32_t land_kind0(void)
{
    uint32_t k = (land.seed * 0x7FEB352Du) >> 28;
    return !land.seed ? 0u : k < 2u ? 2u : k < 6u ? 1u : 0u;
}
static uint32_t land_kind(void) { return land.kind; }   /* (land_place: once a name) */
static uint32_t land_hash(uint32_t sec)                /* a section's shore, from the place's seed */
{
    uint32_t h = ((land.seed ? land.seed : 0x6D2B79F5u) ^ (sec + 1u) * 0x9E3779B1u) * 0x2C1B3C6Du;
    return h ^ h >> 15;
}
/* a channels place's channel g of n on a shore (h its hash): its middle; its half-width w (the first: 8, the bridge's) */
static int32_t land_chan(uint32_t h, uint32_t g, uint32_t n, int32_t *w)
{
    *w = g ? 4 + (int32_t)(h >> (g * 5u + 3u) & 3u) : 8;
    return 10 + (int32_t)((h >> (g * 7u) & 127u) * 100u >> 7) / (int32_t)n + (int32_t)g * 100 / (int32_t)n;
}
/* a shore's height at x: section sec of the place (unnamed A: the shore as it always was; otherwise two waves and
 * sometimes a peak, from the seed, never above 15 so the moon is never buried; 0 or less: open water, so a place can
 * be islands) */
static int32_t land_sky0(int32_t x, uint32_t sec)
{
    uint32_t h;
    int32_t hh, pk;
    if (!land.seed && !sec) {
        hh = 3 + (mo_sin(x * 3) + mo_sin(x * 7 + 40) / 2) * 3 / 127;
        return hh < 1 ? 1 : hh;                         /* (the lake as it always was: one shore all along) */
    }
    h = land_hash(sec);
    hh = 2 + (int32_t)(h >> 16 & 3u) + (mo_sin(x * (2 + (int32_t)(h & 3u)) + (int32_t)(h >> 5 & 255u)) +
                                        mo_sin(x * (5 + (int32_t)(h >> 2 & 7u)) + (int32_t)(h >> 5 & 255u) * 3) / 2) *
                                           (5 + (int32_t)(h >> 13 & 3u) * 2) >> 7;
    pk = (mo_sin(x * 2 + (int32_t)(h >> 20 & 255u)) * (4 + (int32_t)(h >> 28 & 7u)) >> 7) - 2;
    if (!(h >> 18 & 3u) && pk > 0) hh += pk;
    if (land_kind()) {                                  /* (land: raised, never water; channels: two or three cut back in) */
        uint32_t g, n = 2u + (h >> 9 & 1u);
        hh = hh + 7 < 3 ? 3 : hh + 7;
        for (g = 0; land_kind() == 1u && g < n; g++) {
            int32_t w, d = x - land_chan(h, g, n, &w), c;
            d = d < 0 ? -d : d;
            c = (d - w) * 2;                            /* (banks sloping two cells a column) */
            if (c < hh) hh = c;
        }
        if (land_kind() == 1u) {                        /* (the bridge's ends: land up to its deck, 5, three columns */
            int32_t w, d = x - land_chan(h, 0, n, &w), a;   /*  past each end, sloping off one a column; under */
            d = d < 0 ? -d : d;                         /*  the deck's last column 4: low land never leaves it hanging) */
            a = d < 10 ? 0 : d == 10 ? 4 : d < 14 ? 5 : 18 - d;
            if (hh < a) hh = a;
        }
    }
    return hh > 15 ? 15 : hh;
}
/* the things on the shores (bit w - 1 the left column; LE_BRIDGE: its left half, 11 wide, mirrored), from
 * docs/design/landscape-places/models.py in the notes: the torii (the top beam's ends turned up, the tie beam, the
 * pillars); the seated Buddha with a halo (Theo's, 2026-12-31: Unari's logo, drawn again for 13 cells); the pagoda of
 * three tiers, P1; the stone lantern, L1 (its window the gap in row 3); the pine, T1; the cherry (blossom rows 0..5, the trunk); the drum bridge, its arch a half
 * circle on the water so its reflection closes it */
enum { LE_NONE, LE_TORII, LE_BUDDHA, LE_PAGODA, LE_LANTERN, LE_PINE, LE_CHERRY, LE_BRIDGE };   /* (0 nothing: a cleared land) */
static const uint16_t LAND_PICS[] = {
    0x401, 0x7FF, 0x3FE, 0x124, 0x7FF, 0x104, 0x104, 0x104, 0x104, 0x38E,                    /* torii */
    0x1F0, 0x60C, 0x842, 0x8E2, 0x11F1, 0x11F1, 0x11F1, 0x10E1, 0xBFA, 0x3F8, 0x7FC, 0x7FC, 0xFFE, 0x1FFF, 0xFFE,   /* Buddha */
    0x20, 0x20, 0x70, 0x104, 0xF8, 0x50, 0x202, 0x1FC, 0x88, 0x401, 0x3FE, 0x104, 0x104, 0x3FE,   /* pagoda */
    0x20, 0xF8, 0x3FE, 0x18C, 0x1FC, 0x70, 0x70, 0x70, 0x1FC, 0x3FE,                         /* lantern */
    0x78, 0x1FE, 0x20, 0x3E0, 0x7F7, 0x5F, 0x60, 0x20, 0x20, 0x70,                           /* pine */
    0x2A0, 0x5D4, 0xBEA, 0x15F4, 0xAEA, 0x4A8, 0xC0, 0x40, 0x40, 0xE0,                       /* cherry */
    0x5, 0x17, 0x58, 0x60, 0x187, 0x118, 0x220, 0x440, 0x40, 0x80, 0x80, 0x80                /* bridge (its left half) */
};
static const uint8_t LAND_PIC[8][3] = {{0, 0, 0}, {0, 11, 10}, {10, 13, 15}, {25, 11, 14}, {39, 11, 10}, {49, 11, 10},
                                       {59, 13, 10}, {69, 21, 12}};   /* (first row, width, height) */
/* where a section's element stands: the flattest columns of land as wide as it, nearest where the seed would put it,
 * clear of the bridge by 16; its terrace is raised to their top (at least 3: never water), so the land is only ever
 * built up under it, never cut */
static void land_gate_find(uint32_t sec)
{
    int32_t x, c, h, lo, hi, sc, best = 0x7FFFFFFF, w = LAND_PIC[land.el[sec]][1], b = land.bx[sec],
            want = 8 + (int32_t)(((land.seed ^ sec * 0x632BE5ABu) * 2246822519u) >> 9 & 127u) * 3 / 4;
    for (x = 4; x <= 116 - w; x++) {
        for (lo = 99, hi = -99, c = 0; c < w; c++)
            h = land_sky0(x + c, sec), lo = h < lo ? h : lo, hi = h > hi ? h : hi;
        sc = (hi - lo) * 64 + (lo < 3 ? 512 : 0) + (x > want ? x - want : want - x) +
             (land.kind == 1u && x + w + 16 > b - 10 && x < b + 11 + 16 ? 4096 : 0);
        if (sc < best) best = sc, land.gx[sec] = (uint8_t)x, land.gp[sec] = (uint8_t)(hi < 3 ? 3 : hi);
    }
}
/* a new name: its kind, each section's element (A the torii or the Buddha; B..D the pagoda, the lantern and the pine
 * in an order of the seed's, the pine a cherry at about 1 place in 6, about 1 shore in 4 of them bare), where each
 * stands and the bridge's place (unnamed: nothing) */
static void land_place(void)
{
    static const uint16_t ORD[6] = {0x345, 0x354, 0x435, 0x453, 0x534, 0x543};   /* (LE_PAGODA, LE_LANTERN, LE_PINE) */
    uint32_t sec, e, n, o = (land.seed * 0x85EBCA6Bu >> 16) % 6u, cherry = (land.seed * 0xC2B2AE35u >> 16) % 6u == 0u;
    int32_t w;
    land.kind = (uint8_t)land_kind0();
    for (sec = 0; sec < 4u; sec++) {
        e = !sec ? (land.kind == 2u ? LE_BUDDHA : LE_TORII) : ORD[o] >> (12u - sec * 4u) & 15u;
        if (e == LE_PINE && cherry) e = LE_CHERRY;
        if (!land.seed || (sec && !((land.seed ^ sec * 0x9E3779B9u) * 0x27D4EB2Fu >> 30))) e = LE_NONE;
        n = 2u + (land_hash(sec) >> 9 & 1u);
        land.el[sec] = (uint8_t)e, land.bx[sec] = (uint8_t)land_chan(land_hash(sec), 0, n, &w);
        if (e != LE_NONE) land_gate_find(sec);
    }
}
/* the shore: where a section has an element, its terrace, flat under it and sloping off three cells each side, only
 * ever above the land */
static int32_t land_sky(int32_t x, uint32_t sec)
{
    int32_t h = land_sky0(x, sec), d, g, w;
    sec &= 3u;
    if (land.el[sec] == LE_NONE) return h;
    g = land.gx[sec], w = LAND_PIC[land.el[sec]][1];
    d = x < g ? g - x : x > g + w - 1 ? x - g - w + 1 : 0;
    return d > 3 || h > (int32_t)land.gp[sec] - d ? h : (int32_t)land.gp[sec] - d;
}
static int32_t land_toff(void)                          /* a travel: how far the new shore has come in (120: arrived) */
{
    uint32_t a = fm1_ms - land.tt0;
    return a < LAND_TRAV_MS ? (int32_t)(a * 120u / LAND_TRAV_MS) : 120;
}
#define LAND_SEAM 20                                    /* (travelling: the two shores blended over twice this) */
static int32_t land_hill(int32_t x)                    /* the far shore's top at x (travelling: the old one going left) */
{
    int32_t w = x + land_toff(), h;
    if (w < 120 - LAND_SEAM) h = land_sky(w, land.from);
    else if (w >= 120 + LAND_SEAM) h = land_sky(w - 120, land.sec);
    else {                                              /* (where they meet: each shore carried on past its edge, mixed, */
        int32_t t = w - (120 - LAND_SEAM), o = land_sky(w, land.from), n = land_sky(w - 120, land.sec),   /*  so a hill runs */
                k = land_toff() < 120 - land_toff() ? land_toff() : 120 - land_toff();   /* on into the next; faded in */
        k = k > LAND_SEAM ? LAND_SEAM : k;              /*  and out at the screen's edges, so nothing jumps as it starts or ends) */
        h = ((t < LAND_SEAM ? o : n) * (LAND_SEAM - k) + (o * (2 * LAND_SEAM - t) + n * t) / (2 * LAND_SEAM) * k) / LAND_SEAM;
    }
    return LAND_H - (h < 0 ? 0 : h);                    /* (0: open water, the water's line) */
}
static void land_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)   /* mo_disc, behind the hills */
{
    for (int32_t y = -r; y <= r; y++) {
        int32_t w = 0, x;
        while ((w + 1) * (w + 1) + y * y <= r * r + r)
            w++;
        for (x = cx - w; x <= cx + w; x++)
            if (cy + y < land_hill(x)) mo_px(x, cy + y, c);
    }
}

/* a ring of its own (a fish's splash): no drop, no note, dim */
#define LAND_SPLASH 0xFFu                               /* (its track: none; 4..7 are tracks 5..8) */
static void land_splash(int32_t x, int32_t y)
{
    uint32_t i, k = 0;
    for (i = 0; i < LAND_RIP; i++) {
        if (!land.used[i]) { k = i; break; }
        if (fm1_ms - land.t0[i] > fm1_ms - land.t0[k]) k = i;
    }
    land.used[k] = 1, land.t0[k] = fm1_ms - 180u;       /* (past the drop) */
    land.x[k] = (int8_t)x, land.y[k] = (uint8_t)y, land.r[k] = 6, land.tr[k] = (uint8_t)LAND_SPLASH, land.vel[k] = 0;
}

/* where a drop lands: across by pitch (C1 .. C7), the track a band deeper and nearer, a little apart from the last.
 * Not every note in busy music: a track's drops at least LAND_GAP_TR apart (a chord: its first note), any two
 * LAND_GAP_ALL apart unless the track has been quiet LAND_LONE; sparse music rains every note as before */
static void land_drop(uint32_t tr, uint32_t note, uint32_t vel)
{
    uint32_t i, k = 0, b = tr % 4u, since = fm1_ms - land.lt[tr & 7u];
    int32_t x = 4 + ((int32_t)note - 24) * 112 / 72 + (int32_t)((note * 7u + land.n * 13u) % 5u) - 2;
    land.act += 256u, land.flk += 256u;                 /* (every note counts: the stars, the lantern, the fish) */
    land.quiet = 0, land.fish = 0;
    if (since < LAND_GAP_TR || (fm1_ms - land.la < LAND_GAP_ALL && since < LAND_LONE))
        return;                                         /* (calm: a busy part thinned, the water not crowded) */
    land.lt[tr & 7u] = land.la = fm1_ms;
    for (i = 0; i < LAND_RIP; i++) {                    /* a free slot, or the oldest */
        if (!land.used[i]) { k = i; break; }
        if (fm1_ms - land.t0[i] > fm1_ms - land.t0[k]) k = i;
    }
    land.used[k] = 1;
    land.t0[k] = fm1_ms;
    land.x[k] = (int8_t)(x < 3 ? 3 : x > 116 ? 116 : x);
    land.y[k] = (uint8_t)(LAND_H + 6 + (int32_t)b * 9 + (int32_t)((note + land.n) % 3u));
    land.r[k] = (uint8_t)(5u + b * 2u + vel / 32u);
    land.tr[k] = (uint8_t)tr;
    land.vel[k] = (uint8_t)vel;
    land.n++;
}

/* a travel carries the rain on the water left with the shore it fell by (a drop landing on the way too): the old
 * section's rings are left behind with it, gone once past the edge */
static void land_carry(void)
{
    int32_t to = 120 - land_toff(), d = land.togo - to, i, x;
    land.togo = (uint8_t)to;
    for (i = 0; d > 0 && i < (int32_t)LAND_RIP; i++) {
        if (!land.used[i]) continue;
        x = land.x[i] - d;
        if (x < -(int32_t)land.r[i]) land.used[i] = 0;
        else land.x[i] = (int8_t)x;
    }
}

/* a frame on: the drops since the last, the rings gone, how busy the music has been (falls back over ~4 s), the drift */
static void land_step(void)
{
    uint32_t at = land_ev_at, dt = fm1_ms - land.last, i;
    land.last = fm1_ms;
    uint8_t seq[4];
    uint32_t pos, left, n = tessera_chain_get(seq, &pos, &left), sec = n ? seq[pos & 3u] : 0u;
    char nm[13];                                        /* (project_cur_name: 12 + its end) */
    uint32_t was = land.seed;
    project_cur_name(nm);                               /* (the place: FNV-1a of the name) */
    for (land.seed = 2166136261u, i = 0; nm[i]; i++) land.seed = (land.seed ^ (uint8_t)nm[i]) * 16777619u;
    if (!nm[0]) land.seed = 0;
    if (land.seed != was || !land_open) land_place();
    if (!land_open) {                                   /* (just opened: what played before is not news) */
        land_open = 1;
        land.rd = (uint8_t)at;
        land.mset = 0;
        land.quiet = 0, land.fish = 0;
        dt = 0;
        land.sec = land.from = (uint8_t)sec, land.cpos = (uint8_t)pos, land.tt0 = fm1_ms - LAND_TRAV_MS;
        land.togo = 0;
        land.st0 = fm1_ms - LAND_STAR_MS, land.tk = fm1_ms, land.ew = energy_now(), land.mist = 0;
        land.wind = tessera.en_arc ? 0 : 1;
        land.bw = -1;                                   /* (no boat till the chain says where: Tessera MIDI) */
    }
    land_carry();
    if (sec != land.sec)                                /* a new section: travel there */
        land.from = land.sec, land.sec = (uint8_t)sec, land.tt0 = fm1_ms, land.togo = 120;
#if TESSERA_MIDI_ONLY
    {                                                   /* the boat: as far across as the section has played; never
                                                         * back a little while the section stays (one made longer: it
                                                         * waits), a long way only from the top (LOOP, NEW, PLAY again) */
        int last;
        int32_t w = tessera_section_way(&last);
        if (w < 0 || sec != land.bsec || w > land.bw || w + 512 < land.bw) land.bw = (int16_t)(w > 1024 ? 1024 : w);
        land.bsec = (uint8_t)sec, land.blit = (uint8_t)last;
    }
#endif
    if (n > 1u && song.playing && !pos && land.cpos == n - 1u)   /* the FORM came round: a shooting star */
        land.st0 = fm1_ms;
    land.cpos = (uint8_t)pos;
    if (fm1_ms - land.tk > 2000u) land.tk = fm1_ms - 100u;   /* (long away: no catching up) */
    for (; fm1_ms - land.tk >= 100u; land.tk += 100u) { /* each 0.1 s: the mist toward a rest; each second: the wind */
        if (energy_resting() && song.playing) { if (land.mist < 16u) land.mist++; }
        else if (land.mist) land.mist--;
        land.flk -= land.flk >> 2;
        if (land.wt & 1u) {                             /* the lantern, a step each 0.2 s at most: brighter as notes stand
                                                         * out from the last few seconds' (at any density), a flicker in
                                                         * the quiet now and then */
            uint32_t t = (land.flk * 16u > land.act) + (land.flk * 10u > land.act) + LAND_QUIET_FLICKER;
            land.gl = (uint8_t)(land.gl + (t > land.gl) - (t < land.gl));
        }
        if (++land.wt < 10u) continue;
        land.wt = 0;
        if (tessera.en_arc) {                           /* (the tide's slope, per second: about +-700 at most) */
            int32_t e = energy_now(), w = (e - land.ew) / 200;
            land.wind = (int8_t)(energy_resting() ? 0 : w > 3 ? 3 : w < -3 ? -3 : w), land.ew = e;
        } else land.wind = 1;                           /* (no tide: the clouds drift as they always did) */
    }
    if ((uint8_t)(at - land.rd) > LAND_EV)              /* (fallen behind: the newest ring's worth) */
        land.rd = (uint8_t)(at - LAND_EV);
    for (; land.rd != (uint8_t)at; land.rd++) {
        uint32_t e = land.rd & (LAND_EV - 1u);
        land_drop(land_ev_tr[e], land_ev_note[e], land_ev_vel[e]);
    }
    for (i = 0; i < LAND_RIP; i++)
        if (land.used[i] && fm1_ms - land.t0[i] >= LAND_LIFE)
            land.used[i] = 0;
    land.act = dt >= 4096u ? 0u : land.act - (land.act * dt >> 12);
    if (song.playing)
        land.drift += dt > 200u ? 200u : dt, land.cdr += (int32_t)(dt > 200u ? 200u : dt) * land.wind;
    land_moon(dt);
    if (land.quiet < LAND_FISH_MS) land.quiet += dt;
    if (!land.fish && land.quiet >= LAND_FISH_MS) {     /* a long silence: a fish, somewhere along the near water */
        land.fish = 1, land.ft0 = fm1_ms;
        land.fx = (uint8_t)(16u + (land.n * 37u + land.drift / 16u) % 72u);
        land_splash(land.fx, LAND_H + 5);
    } else if (land.fish == 1u && fm1_ms - land.ft0 >= LAND_FISH_T) {
        land.fish = 2;
        land_splash(land.fx + 18, LAND_H + 5);
    }
}
static int land_moving(void)
{
    for (uint32_t i = 0; i < LAND_RIP; i++)
        if (land.used[i]) return 1;
    return land.fish == 1u;
}
static uint32_t land_glow(void) { return 4u + land.gl; }   /* the lantern's glow: 4, up to 6 (land_step) */
static int land_rip(void) { return land_moving() || song.playing || LAND_RIP_STOP; }   /* the water moving: reflections shimmer */
#define LAND_STARS_MIN 10u                              /* (the stars always out at night, however busy) */
static uint32_t land_stars(void)                        /* the few at four notes a second, all once quiet */
{
    uint32_t q = land.act >> 8;
    return q >= 16u ? LAND_STARS_MIN : LAND_STARS_MIN + (16u - q) * (LAND_STARS - LAND_STARS_MIN) / 16u;
}
static uint32_t land_cover(void) { return (uint32_t)(energy_now() + 32767) >> 12; }   /* 0 sparse .. 15 full */

/* what the scene shows, for mo_signature: drawn again only when it changes (a ring opening: 25 frames a second) */
static uint32_t land_dusk(void)                         /* 0 .. 16 over a PIECE's last tenth */
{
    return pl_secs() && land.lp > 58982u ? (land.lp - 58982u) * 5u >> 11 : 0u;
}
static uint32_t land_sig(void)
{
    uint32_t anim;
    land_step();
    anim = land_toff() < 120 || fm1_ms - land.st0 < LAND_STAR_MS || (land.mist && land.mist < 16u);
    return (land_moving() || anim ? fm1_ms / 40u + 1u : 0u) ^ land_stars() << 20 ^ land_cover() << 26 ^
           (uint32_t)(land.cdr / 700) << 8 ^ (uint32_t)(land.mx >> 4) << 12 ^ (uint32_t)(land.my >> 4) << 19 ^
           (uint32_t)land.ph >> 11 << 24 ^ land_dusk() << 16 ^ land.seed ^ land.sec << 28 ^ (land.mist ? fm1_ms / 350u : 0u) << 5 ^
           (song.playing || LAND_RIP_STOP ? LAND_RIPT : 0u) << 2 ^ land_glow() << 4 ^ LAND_NIGHT_T << 7;         /* (playing: the moon's reflection shimmers, between notes too) */
}

static void land_ring(int32_t x, int32_t y, int32_t rx, int32_t ry, int dashed, uint16_t c)
{
    int32_t n = 12 + rx * 3, j, px = x + rx, py = y;     /* (dashed: every other side of the polygon) */
    for (j = 1; j <= n; j++) {
        int32_t a = j * 256 / n, qx = x + rx * mo_cos(a) / 127, qy = y + ry * mo_sin(a) / 127;
        if (!(dashed && (j & 1)) && py > LAND_H && qy > LAND_H && py < MO_PY1 && qy < MO_PY1)
            mo_line(px, py, qx, qy, c);
        px = qx, py = qy;
    }
}

static const uint8_t LAND_BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
#define LAND_BY(x, y) LAND_BAYER[((y) & 3) * 4 + ((x) & 3)]
/* an element el with its left column at gx: standing on the ground under its middle (the bridge: on the water), the
 * ground filled under it where the slope falls away; upside down in the water below, every other cell, the water's
 * dim ink, each two rows shifted by the ripples as the moon's */
/* an element el with its left column at gx: standing on the ground under its middle (the bridge: on the water), the
 * ground filled under it where the slope falls away; upside down in the water below, every other cell, the water's
 * dim ink, each two rows shifted by the ripples as the moon's. The lantern lit: a glow round its window in the sky,
 * then a dark cell round its stone (one ink: no blur), the stone, the window in the moon's ink */
static void land_pic(uint32_t el, int32_t gx, uint16_t hills)
{
    const uint8_t *p = LAND_PIC[el];
    int32_t w = p[1], h = p[2], pw = w > 16 ? 11 : w, gy, r, c, y, x, sh, pass, lit = el == LE_LANTERN && !ux.light;
    uint16_t moon = land_ink(0, 0), hl = land_ink(1, 0), gate = land_ink(3, 0), deep = land_ink(2, 1),
             ink = el == LE_BUDDHA ? moon : el == LE_PINE ? hl : el == LE_LANTERN ? (moon == MO_HOT ? MO_DIM : MO_HOT) : gate;
    gy = el == LE_BRIDGE ? LAND_H - 1 : land_hill(gx + w / 2);
    gy = (gy > LAND_H - 1 ? LAND_H - 1 : gy) + 1 - h;   /* (its top row) */
    if (lit)
        for (r = (int32_t)land_glow(), y = gy + 3 - r; y <= gy + 3 + r; y++)
            for (x = gx + 5 - r; x <= gx + 5 + r; x++) {
                int32_t d = (x - gx - 5) * (x - gx - 5) + (y - gy - 3) * (y - gy - 3);
                if (!((x + y) & 1) && d <= r * r + 1 && y < land_hill(x)) mo_px(x, y, d <= 5 ? moon : land_ink(0, 1));
            }
    for (pass = !lit; pass < 2; pass++)
        for (r = 0; r < h; r++) {
            y = LAND_H + h - r;                         /* (the reflection: the bottom row just under the water's line) */
            sh = land_rip() ? (int32_t)((LAND_RIPT + (uint32_t)(h - 1 - r) / 2u) % 3u) - 1 : 0;
            for (c = 0; c < w; c++) {
                if (!(LAND_PICS[p[0] + r] >> (pw - 1 - (c < pw ? c : w - 1 - c)) & 1)) continue;
                if (!pass) { if (r < h - 1) mo_fill(gx + c - 1, gy + r - 1, 3, 3, MO_BG); continue; }
                mo_px(gx + c, gy + r, el == LE_CHERRY && r > 5 ? hl : ink);
                if (!((gx + c + y) & 1) && y < MO_PY1 - 1) mo_px(gx + c + sh, y, deep);
            }
        }
    if (el == LE_LANTERN) mo_hl(gx + 4, gy + 3, 3, moon);
    if (el == LE_CHERRY)                                /* a few petals, slow: from the blossom down onto the water, */
        for (r = 0; r < 3; r++) {                       /*  drifting on it a while (moving only while playing) */
            int32_t t = (int32_t)((land.drift >> 1) + (uint32_t)r * 2731u) & 8191;   /* (8 s down, 8 s afloat) */
            x = gx + 3 + r * 3, y = gy + 2 + r;
            if (t < 4096) x += t >> 11, y += (LAND_H + 1 - y) * t >> 12;
            else x += 2 + ((t - 4096) >> 10), y = LAND_H + 1 + (r & 1) * 2;
            mo_px(x, y, gate);
        }
    if (el != LE_BRIDGE)
        for (c = 0; c < w; c++)
            for (y = gy + h; y < land_hill(gx + c); y++) mo_px(gx + c, y, hills);
}
static void land_shore(uint32_t sec, int32_t off, uint16_t hills)   /* a section's shore's things, off across */
{
    sec &= 3u;
    if (land.kind == 1u) land_pic(LE_BRIDGE, land.bx[sec] - 10 + off, hills);
    if (land.el[sec] != LE_NONE) land_pic(land.el[sec], land.gx[sec] + off, hills);
}

#if TESSERA_MIDI_ONLY
/* the boat, a wasen: the boatman's kasa ('h') and body ('m') in the moon's ink, the hull ('#') and its reed roof
 * ('r') the hills', the lantern ('c') on its pole ('p') at the bow dim, the gate's ink when lit, its light on the water */
static const char LAND_BOAT[7][LAND_BOAT_W + 1] = {
    "................p....",
    "..hhh...........p....",
    ".hhhhh.....rrrr.cc...",
    "..mm......rrrrrrcc...",
    "..mm......r....r...##",
    "#####################",
    ".##################..",
};
static void land_boat(uint16_t deep)
{
    int32_t bx = 2 + land.bw * (120 - LAND_BOAT_W - 2) / 1024, r, c, x, y;
    uint16_t man = land_ink(0, 0), wood = land_ink(1, 0), lamp = land.blit ? land_ink(3, 0) : MO_DIM;
    for (r = 0; r < 7; r++)
        for (c = 0; c < LAND_BOAT_W; c++) {
            char ch = LAND_BOAT[r][c];
            x = bx + c, y = LAND_BOAT_Y + r;
            if (ch == '.') continue;
            mo_px(x, y, ch == 'h' || ch == 'm' ? man : ch == 'c' ? lamp : ch == 'p' ? MO_DIM : wood);
            if (r >= 5 && !((x + r) & 1)) mo_px(x, LAND_BOAT_Y + 12 - r, deep);   /* (the hull in the water, dotted) */
        }
    if (land.blit)                                      /* the lantern lit: its light on the water under it */
        for (r = 0; r < 3; r++) mo_px(bx + 16 + (r & 1), LAND_BOAT_Y + 8 + r * 2, lamp);
}
#endif

static void mo_pic_land(void)
{
    uint32_t i, s = land.seed ? land.seed : 0x2545F491u, stars = land_stars(), cover = land_cover(), clouds = 1u + cover / 4u,
                dusk = land_dusk();
    uint16_t moon = land_ink(0, 0), hills = land_ink(1, 1), water = land_ink(2, 0), deep = land_ink(2, 1);
    int32_t x, y, mx = land.mx >> 4, my = land.my >> 4, toff = land_toff();
    if (!ux.light && dusk * LAND_STARS / 16u > stars) stars = dusk * LAND_STARS / 16u;   /* (night: the outro's stars) */
    if (ux.light && dusk)                                /* by day the outro: dusk, the sky thicker toward the hills */
        for (y = LAND_TOP; y < LAND_H; y++)
            for (x = 0; x < 120; x++)
                if ((uint32_t)(LAND_BY(x, y) + 1u) * 4u * 56u * 56u < dusk * (uint32_t)((y - LAND_TOP) * (y - LAND_TOP)) * (uint32_t)(y - LAND_TOP) / 56u)
                    mo_px(x, y, ux_mix(T_BG, moon, 45));
    for (i = 0; i < LAND_STARS && !ux.light; i++) {    /* the stars, always in the same places (by day none) */
        s = s * 1103515245u + 12345u;
        x = 2 + (int32_t)((s >> 8) % 116u);
        y = LAND_TOP + 2 + (int32_t)((s >> 20) % (uint32_t)(LAND_H - LAND_TOP - 12));
        if (i < stars + 3u && ((x - mx) * (x - mx) + (y - my) * (y - my) > 81))   /* (the next three: dim, coming or going) */
            mo_px(x, y, i < stars && (s >> 30) && LAND_TWINKLE(s) ? MO_HOT : MO_DIM);   /* (a bright one
                                                         * dims now and then: twinkling) */
    }
    if (ux.light) {                                     /* by day the sun: a ring, eight short rays */
        land_disc(mx, my, 4, moon);
        land_disc(mx, my, 3, MO_BG);
        for (i = 0; i < 16u; i++) {                     /* (each ray two cells: 6 and 7 out) */
            int32_t r = 6 + (int32_t)(i & 1u), a = (int32_t)(i >> 1) * 32;
            x = mx + r * mo_cos(a) / 127, y = my + r * mo_sin(a) / 127;
            if (y < land_hill(x)) mo_px(x, y, moon);
        }
    } else {
        land_disc(mx, my, 5, moon);                     /* a crescent; a PIECE's: as full as it has climbed, waxing as it rises */
        if (!pl_secs()) land_disc(mx + 3, my - 2, 4, MO_BG);
        else if (land.ph < 31784u)                      /* (the shadow 1..10 cells off: lit about 30 % .. all, near evenly) */
            land_disc(mx + (land.wax ? 1 : -1) * (1 + (((int32_t)land.ph * 9 + 16384) >> 15)),   /* (waxing: lit on the left, */
                      my - (land.ph < 16384u), 4, MO_BG);                                        /* waning: on the right: */
                                                                                                 /* facing into the scene) */
    }
    for (i = 0; i < clouds; i++) {                      /* the clouds: bands of dashes, lower and wider when full */
        int32_t w = 18 + (int32_t)cover + (int32_t)((i * 7u + (land.seed >> 27)) % 9u), cy = LAND_TOP + 6 + (int32_t)(i * 11u % 23u) +
                    (int32_t)cover / 2, cx = ((int32_t)(i * 37u) + land.cdr / 700) % 150, r;
        cx = (cx < 0 ? cx + 150 : cx) - 15;
        for (r = 0; r < 3; r++) {
            int32_t rw = w * (2 + r) / 4, rx = cx - rw / 2;
            mo_hl(rx, cy + r * 2 - 1, rw, MO_BG);
            mo_hl(rx, cy + r * 2, rw, MO_BG);
            for (x = rx + (r & 1); x < rx + rw; x += 2)
                if (x >= 0 && x < 120) mo_px(x, cy + r * 2, MO_DIM);
        }
    }
    for (x = 0; x < 120; x++) {                         /* the far shore: low hills */
        int32_t y0 = land_hill(x), yl = x > 0 ? land_hill(x - 1) : y0, yr = x < 119 ? land_hill(x + 1) : y0, ye;
        ye = yl > yr ? yl : yr;                         /* (a cliff: the outline down to the lower neighbour, solid) */
        for (y = y0; y < ye && y < LAND_H; y++) mo_px(x, y, hills);
        mo_px(x, y0, hills);
        for (y = y0 + 1 + ((x ^ y0) & 1); y < LAND_H; y += 2) mo_px(x, y, hills);   /* (dithered) */
    }
    if (!ux.light && fm1_ms - land.st0 < LAND_STAR_MS) {   /* the FORM came round: a star across, down to the left (night) */
        uint32_t a = fm1_ms - land.st0;
        int32_t hx = 96 + (int32_t)(land.seed & 15u) - (int32_t)(a * 46u / LAND_STAR_MS), hy = LAND_TOP + 6 + (int32_t)(a * 18u / LAND_STAR_MS);
        for (i = 5; i >= 1u; i--) mo_px(hx + (int32_t)(i * 5u / 2u), hy - (int32_t)i, i > 2u ? MO_DIM : MO_HOT);
        mo_px(hx, hy, MO_HOT);
    }
    if (toff < 120) land_shore(land.from, -toff, hills);   /* each shore's things: the one leaving, the one here */
    land_shore(land.sec, 120 - toff, hills);
    mo_hl(0, LAND_H, 120, water);
    for (y = LAND_H + 3, i = 0; my - 5 < land_hill(mx) && y < MO_PY1 - 2 && i < 6u - land.mist * 6u / 16u; y += 4, i++) {   /* the moon in the water (it shivers under rings) */
        int32_t w = 7 - (int32_t)i, sh = land_rip() ? (int32_t)((LAND_RIPT + i) % 3u) - 1 : 0;   /* (slower when stopped) */
        if (w < 2) break;
        for (x = 0; x < w; x += 2) mo_px(mx - w / 2 + x + sh, y, deep);
    }
    if (land.mist)                                      /* a rest: mist on the water, drifting */
        for (y = LAND_H - 5; y < LAND_H + 8; y++) {
            int32_t d = y - LAND_H - 1, sh = (int32_t)(fm1_ms / 350u);
            d = 8 - (d < 0 ? -d : d);
            for (x = 0; x < 120 && d > 0; x++)
                if ((uint32_t)LAND_BY(x + sh + (y & 1) * 2, y) * 32u < land.mist * (uint32_t)d) mo_px(x, y, deep);
        }
    if (land.fish == 1u) {                              /* the fish: out, over and back, nose first */
        uint32_t a = fm1_ms - land.ft0;
        int32_t fx = land.fx + (int32_t)(a * 18u / LAND_FISH_T), s = a * 2u < LAND_FISH_T ? -1 : 1,
                fy = LAND_H - 1 - 10 * mo_sin((int32_t)(a * 128u / LAND_FISH_T)) / 127;
        mo_px(fx + 1, fy + s, MO_INK), mo_px(fx, fy, MO_INK), mo_px(fx - 1, fy - s, MO_INK);
        mo_px(fx - 2, fy - s - 1, MO_INK), mo_px(fx - 2, fy - s + 1, MO_INK);
    }
    for (i = 0; i < LAND_PASSES * LAND_RIP; i++) {      /* the rings: open fast, slow down, go to dashes and fade (Tessera
                                                         * MIDI: the far track's, then the boat, then the nearer tracks') */
        uint32_t a, e, k = i % LAND_RIP;
        int32_t r, b;
#if TESSERA_MIDI_ONLY
        if (i == LAND_RIP && land.bw >= 0 && toff >= 120) land_boat(deep);
        if (land.used[k] && (land.y[k] > LAND_BOAT_Y + 6) != (i >= LAND_RIP)) continue;
#endif
        if (!land.used[k]) continue;
        a = fm1_ms - land.t0[k];
        e = LAND_LIFE - a;                              /* (ease out: 1 - (1 - a)^2, in 1/LIFE) */
        r = 1 + (int32_t)((uint32_t)(land.r[k] - 1u) * (LAND_LIFE * LAND_LIFE - e * e) / (LAND_LIFE * LAND_LIFE));
        b = (int32_t)land.y[k] - LAND_H;
        if (a < 90u) mo_vl(land.x[k], land.y[k] - 7 + (int32_t)a / 15, 3, MO_TRK(land.tr[k]));   /* (the drop) */
        else if (a < 180u) mo_px(land.x[k] - 1, land.y[k] - 2, MO_INK), mo_px(land.x[k] + 1, land.y[k] - 2, MO_INK);
        land_ring(land.x[k], land.y[k], r, 1 + r * (b + 12) / 100, a > LAND_LIFE / 2u,
                  a > LAND_LIFE * 2u / 3u || land.tr[k] == LAND_SPLASH ? MO_DIM : MO_TRK(land.tr[k]));
        if (land.vel[k] > 80u && a > 200u && a < LAND_LIFE * 2u / 3u && r > 5)
            land_ring(land.x[k], land.y[k], r / 2, 1 + r / 2 * (b + 12) / 100, 0, MO_DIM);
    }
}
