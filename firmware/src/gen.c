/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* The note generators (gen.h): their tables and pure helpers. Nothing here reads a track or the sequencer. */
static const uint16_t GEN_MORPH_PRESETS[8] = {
    0x8888u, /* 4-on-floor */
    0x2222u, /* Offbeats */
    0xAAAAu, /* Straight 8ths */
    0x8924u, /* Son clave */
    0x8512u, /* Rumba clave */
    0x9249u, /* Syncopated 3-3-2 */
    0xA5A5u, /* Alternating sync */
    0xB6D7u  /* Dense poly */
};

#include "gen_grids.h"

/* Scale degree to semitone intervals (natural minor; the track's scale snaps the notes afterwards) */
static const uint8_t GEN_SCALE_MIN[8] = {0, 2, 3, 5, 7, 8, 10, 12};

/* A track's random stream (xorshift32; never 0): each generator draws only from the stream it is handed, so a
 * track's seed alone decides its random choices. gen_stream: a seed's starting state */
static uint32_t gen_stream(uint32_t seed)
{
    uint32_t x = (seed + 1u) * 2654435761u;
    x ^= x >> 16;
    x *= 2246822519u;
    x ^= x >> 13;
    return x ? x : 0x6D2B79F5u;
}
static uint32_t gen_next(uint32_t *s)
{
    uint32_t x = *s ? *s : gen_stream(0);               /* (0 is xorshift's dead state: it would draw 0 for ever) */
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}
/* 0..n-1 from the stream; n == 0 draws nothing */
static uint32_t gen_rnd(uint32_t *s, uint32_t n) { return n ? gen_next(s) % n : 0u; }

/* 1 = step is a hit of the Euclidean pattern (pulses spread over steps, rotated) */
static int gen_euclid_hit(uint8_t step, uint8_t steps, uint8_t pulses, uint8_t rot)
{
    if (!pulses || !steps) return 0;
    if (pulses >= steps) return 1;
    uint32_t s = (step + rot) % steps;
    return (((s + 1u) * (uint32_t)pulses) / (uint32_t)steps) > ((s * (uint32_t)pulses) / (uint32_t)steps);
}

/* Euclid pitch: semitones 0..11 above C3 for a step. Seed 0 is the original pattern; any other seed
 * gives a different, repeatable one (a hash of seed and step): the track's SEED sets it, EVOLVE may change it. */
static uint32_t gen_euclid_degree(uint8_t seed, uint32_t step)
{
    uint32_t x;
    if (!seed) return (step * 3u) % 12u;
    x = (step + 1u) * 2654435761u ^ ((uint32_t)seed * 40503u);
    x ^= x >> 15;
    x *= 2246822519u;
    x ^= x >> 13;
    return x % 12u;
}

/* Markov: cumulative transition weights (0..100) from state s, derived from tension */
static void gen_markov_row(uint8_t tens, uint32_t s, uint8_t out[8])
{
    uint32_t raw[8], sum = 0, accum = 0;
    for (uint32_t d = 0; d < 8; d++) {
        int32_t dist = (int32_t)d - (int32_t)s;
        if (dist < 0) dist = -dist;
        if      (dist == 0) raw[d] = 15;
        else if (dist == 1) raw[d] = 50 - (tens * 30 / 100);
        else if (dist == 2) raw[d] = 25;
        else                raw[d] = 5 + (tens * 25 / 100);
        if (d == 0 || d == 7) raw[d] += (100 - tens) / 5;
        sum += raw[d];
    }
    if (!sum) sum = 1;
    for (uint32_t d = 0; d < 8; d++) {
        accum += (raw[d] * 100u) / sum;
        out[d] = (accum > 100u || d == 7) ? 100 : (uint8_t)accum;
    }
}

/* Awake's values: A's i-th (0 a rest, 1..8 a degree), B's (0..7); set */
static uint32_t gen_awake_a(const gen_awake_t *g, uint32_t i) { return (g->a[(i >> 1) & 7u] >> ((i & 1u) * 4u)) & 0xFu; }
static uint32_t gen_awake_b(const gen_awake_t *g, uint32_t i) { return (g->b[(i >> 1) & 7u] >> ((i & 1u) * 4u)) & 0xFu; }
static void gen_awake_put(uint8_t *v, uint32_t i, uint32_t x)
{
    uint32_t sh = (i & 1u) * 4u;
    v[(i >> 1) & 7u] = (uint8_t)((v[(i >> 1) & 7u] & ~(0xFu << sh)) | ((x & 0xFu) << sh));
}
/* Awake's 32 values from a seed (ROLL; a track's first): A a melody with rests (about one in four), B half its steps a
 * lift of 1..5 degrees (the rest 0), so the lower loop is heard at once */
static void gen_awake_fill(gen_awake_t *g, uint32_t seed)
{
    uint32_t s = gen_stream(seed * 13u + 5u), i;
    for (i = 0; i < 16u; i++) {
        gen_awake_put(g->a, i, gen_rnd(&s, 4u) ? 1u + gen_rnd(&s, 8u) : 0u);
        gen_awake_put(g->b, i, gen_rnd(&s, 2u) ? 0u : 1u + gen_rnd(&s, 5u));
    }
}
/* Poly's degrees over SPAN octaves (1..3) */
static uint32_t gen_poly_degs(const gen_poly_t *g) { return 7u * (g->span >= 1u && g->span <= 3u ? g->span : 1u); }
/* Poly's four pitches from a seed (ROLL; a track's first), over SPAN octaves */
static void gen_poly_fill(gen_poly_t *g, uint32_t seed)
{
    uint32_t s = gen_stream(seed * 29u + 11u), i, n = gen_poly_degs(g);
    for (i = 0; i < 4u; i++)
        g->pitch[i] = (uint8_t)gen_rnd(&s, n);
}

/* Quad's row from a seed (ROLL; a track's first): a rest one cell in six, the others over two octaves */
static void gen_quad_fill(gen_quad_t *g, uint32_t seed)
{
    uint32_t s = gen_stream(seed * 37u + 3u), i;
    for (i = 0; i < 4u; i++)
        g->cell[i] = (uint8_t)(gen_rnd(&s, 6u) ? 1u + gen_rnd(&s, 14u) : 0u);
}

/* Constellation: column c's star in layer l (0 the front, the one that plays; 1 and 2 the far ones, the picture's,
 * scrolling slower): 0 none, else bits 0..3 its height + 1, 4..5 its brightness, 6..7 its size. Worked out from the
 * sky's seed, so the sky needs no memory */
static uint32_t gen_cs_star(uint32_t sky, uint32_t c, uint32_t layer, uint32_t dens)
{
    uint32_t h = gen_stream(sky * 2654435761u ^ (c & 0xFFFFu) * 40503u ^ layer * 0x9E3779B9u);
    if (h % 100u >= dens) return 0;
    h >>= 8;
    return (h % GEN_CS_ROWS + 1u) | ((h >> 4) & 3u) << 4 | ((h >> 6) & 3u) << 6;
}
#if GEN_CS_PLANET
/* Constellation's planet: its sky's hash, 0 when the sky has none (three in four). Bits 2..4 its period's choice, 8..15
 * its phase, 16..18 its row, 20..23 its figure */
static uint32_t gen_cs_planet_of(uint32_t sky)
{
    uint32_t h = gen_stream(sky * 0x2C1B3C6Du ^ 0x504C4E54u);
    return h & 3u ? 0u : h | 1u << 31;
}
/* the planet at column c (PLANET on, the sky's, every 64..256 columns), or its code (c ~0): 0 none, else its row + 1 |
 * its figure << 4 */
static uint32_t gen_cs_planet(const gen_constel_t *g, uint32_t c)
{
    static const uint16_t PER[5] = {64, 96, 128, 192, 256};
    uint32_t h = g->planet ? gen_cs_planet_of(g->sky) : 0u;
    if (!h || (c != ~0u && (c + (h >> 8 & 255u)) % PER[(h >> 2 & 7u) % 5u])) return 0;
    return (((h >> 16) & 7u) + 1u) | ((h >> 20 & 15u) % 3u) << 4;
}
/* the flyby's note n (0..3) from the planet pl (gen_cs_planet's): a star's code. Its chord on its row, in the scale:
 * UP root third fifth octave, DOWN the other way, ROUND up and back; louder each, the last twice as long */
static uint32_t gen_cs_figure(uint32_t pl, uint32_t n)
{
    static const uint8_t FIG[3][4] = {{0, 2, 4, 7}, {7, 4, 2, 0}, {0, 4, 7, 4}};
    return ((pl & 15u) + FIG[(pl >> 4) % 3u][n & 3u]) | (n & 3u) << 4 | (n >= 3u ? 3u : 1u) << 6;
}
#define GEN_CS_PL(g, c) gen_cs_planet(g, c)
#else
#define GEN_CS_PL(g, c) 0u
#endif
/* Constellation from a seed (ROLL; a track's first): a new sky, the loop empty (the ship catches it again) */
static void gen_constel_fill(gen_constel_t *g, uint32_t seed)
{
    g->sky = (uint16_t)(gen_stream(seed * 53u + 17u) >> 8);
    for (uint32_t i = 0; i < 16u; i++) g->loop[i] = 0;
}
/* Constellation back to the sky's start (PLAY, a new section): the first column, the ship at Y, still */
static void gen_constel_start(gen_constel_t *g)
{
    g->col = 0;
    g->ship = (uint16_t)(g->y * 256u + 128u);
    g->drift = 0;
    g->caught = 0;
    g->held = 0;
    g->trail = 0;
    g->arp_n = g->arp_i = 0;
#if GEN_CS_PLANET
    g->fly = 0;
#endif
    g->filled = 0;
}

/* ------------------------------------------------------------------ the generators, one step each --- */
/* Each fills only what it plays: out arrives as {gate 0, note 60, vel 100, cv 0} (tessera.c), which a rest
 * keeps, so LOCK's recording sees exactly what it did before phase 1. The CV (the cords' source CV, Q15 0..32767)
 * is set on every step, a rest's too, from what the step already worked out: no draw of its own */

/* Turing's register picked from an entropy value (the adapter's: a timer at a human moment): never 0, the "not
 * picked yet" of the defaults, and its low two bits never both 0, so even LENGTH 2 has a hit */
static uint16_t gen_turing_pick(uint32_t entropy)
{
    uint32_t x = entropy * 2654435761u;
    x ^= x >> 15;
    x *= 2246822519u;
    x ^= x >> 13;
    x = (x ^ (x >> 16)) & 0xFFFFu;
    if (!(x & 3u)) x |= 1u;
    return (uint16_t)x;
}

/* Turing: the register shifts by one, its last bit fed back (flipped at PROB%); the low byte picks the note */
static void gen_turing_tick(gen_turing_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    uint8_t len = g->len ? g->len : 16;
    uint16_t bit0 = (g->reg >> (len - 1)) & 1u;
    (void)clk;
    if (g->prob > 0 && gen_rnd(rnd, 100u) < g->prob)
        bit0 ^= 1u;
    g->reg = ((g->reg << 1) | bit0) & 0xFFFFu;

    uint8_t span = g->oct_span ? g->oct_span : 1;
    uint16_t tmask = (len >= 16) ? 0xFFFFu : (uint16_t)((1u << len) - 1u);
    uint16_t mreg = g->reg & tmask;
    uint8_t raw = mreg & 0xFFu;
    uint8_t idx = raw % 7;
    uint8_t oct = (raw / 7) % span;
    out->note = (uint8_t)(36 + (oct * 12) + GEN_SCALE_MIN[idx]);
    out->vel = (uint8_t)(90 + ((mreg >> 8) & 0x1Fu));
    out->cv = (int16_t)(raw * 32767u / 255u);           /* the register as a number: a Turing machine's voltage */
    if (g->reg & 1u)
        out->gate = 1;
}

/* Euclid: the pattern's next step; a hit plays the step's pitch (seed 0: the original pattern) */
static void gen_euclid_tick(gen_euclid_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    uint8_t steps = g->steps ? g->steps : 16;
    uint8_t curr_step = g->step_idx;
    (void)clk;
    (void)rnd;
    g->step_idx = (curr_step + 1u) % steps;
    out->cv = (int16_t)(steps > 1u ? curr_step * 32767u / (steps - 1u) : 0u);   /* a ramp over the cycle */
    if (gen_euclid_hit(curr_step, steps, g->pulses, g->rot)) {
        out->note = (uint8_t)(48u + gen_euclid_degree(g->pitch_seed, curr_step));
        out->gate = 1;
        out->vel = 110;
    }
}

/* Markov: the next scale degree from the tension's row; the draws in this order: degree, octave, velocity, density */
static void gen_markov_tick(gen_markov_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    uint8_t row[8];
    gen_markov_row(g->tension, g->cur_state, row);
    uint32_t r = gen_rnd(rnd, 100u);
    uint8_t next_state = 0;
    for (uint8_t i = 0; i < 8; i++) {
        if (r < row[i]) {
            next_state = i;
            break;
        }
    }
    g->cur_state = next_state;
    out->cv = (int16_t)(next_state * 32767u / 7u);      /* the degree it moved to */

    uint8_t m_oct = g->oct_span ? g->oct_span : 1;
    out->note = (uint8_t)(36 + clk->root + (next_state * 2) + (12 * gen_rnd(rnd, m_oct)));
    out->vel = (uint8_t)(95 + gen_rnd(rnd, 20u));
    uint32_t dens = g->density ? g->density : 100;
    if (gen_rnd(rnd, 100u) < dens)
        out->gate = 1;
}

/* Morph: a step of A or B (B at MORPH_POS/128), each with its own degree pattern */
static void gen_morph_tick(gen_morph_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    uint8_t cur_s = (g->step_idx + 1u) & 0x0Fu;
    (void)clk;
    g->step_idx = (g->step_idx & 0xF0u) | cur_s;
    out->cv = (int16_t)(cur_s * 32767u / 15u);          /* a ramp over its 16 steps */

    uint8_t hit_a = (g->snap_a >> cur_s) & 1u;
    uint8_t hit_b = (g->snap_b >> cur_s) & 1u;

    uint32_t roll = gen_rnd(rnd, 128u);
    int hit = (roll < g->morph_pos) ? hit_b : hit_a;

    if (hit) {
        uint8_t deg_a = (cur_s * 2u) % 8u;
        uint8_t deg_b = (cur_s * 3u + 2u) % 8u;
        uint8_t chosen_deg = (roll < g->morph_pos) ? deg_b : deg_a;
        out->note = (uint8_t)(48 + GEN_SCALE_MIN[chosen_deg]);
        out->vel = (uint8_t)(90 + ((cur_s % 4u == 0) ? 25 : 10));
        out->gate = 1;
    }
}

/* Grids: the chance (0..255) of part `part`'s hit on step `step` (0..31, 32nds) at x, y: the four patterns around the
 * point blended by where it sits between them (Grids' ReadDrumMap and U8Mix) */
static uint32_t gen_grids_mix(uint32_t a, uint32_t b, uint32_t bal) { return (a * (255u - bal) + b * bal) >> 8; }
#if TESS_ATLAS_BANKS
#if TESSERA_MIDI_ONLY                                   /* (Tessera MIDI's flash: the banks packed, ~1 KB for 31,200 B) */
#define GEN_ATLAS_UNPACKED 1
#include "boot_lzma.h"
#include "gen_atlas_packed.h"
#endif
#include "gen_atlas_banks.h"
#if GEN_ATLAS_UNPACKED
static struct { uint8_t bank[GEN_AB_N - 1u][25][96]; uint8_t grids[25][96]; } gen_atlas_ram TM_POOL;   /* (Grids' own map last:
                                                         * Tessera MIDI keeps no other copy of it, gen_grids.h's GEN_GRIDS_NODE) */
#define GEN_ATLAS_BANK gen_atlas_ram.bank
#define GEN_GRIDS_NODE gen_atlas_ram.grids
static uint8_t gen_atlas_ok;                            /* 0 not yet, 1 unpacked, 2 malformed (no map: all zero) */
_Static_assert(GEN_ATLAS_RAW == sizeof gen_atlas_ram, "gen_atlas_packed.h: tools/gen_atlas_banks.py's banks and Grids' map");
/* the banks out of their packed copy (boot_lzma.h's decoder, the boot images'), once: main.c at power-on, before the
 * audio starts (~31 KB, a few ms); else the first use (the host tests, the web simulator) */
static void gen_atlas_unpack(void)
{
    static uint16_t probs[BOOT_LZMA_PROBS] TM_POOL;     /* (8 KB: no stack has room) */
    if (!gen_atlas_ok)
        gen_atlas_ok = boot_lzma(&gen_atlas_ram.bank[0][0][0], GEN_ATLAS_RAW, GEN_ATLAS_PACKED, sizeof GEN_ATLAS_PACKED,
                                 probs) ? 1u : 2u;
    if (gen_atlas_ok == 2u) memset(&gen_atlas_ram, 0, sizeof gen_atlas_ram);
}
#endif
/* the map BANK picks: Grids' own (ALL), else the genre's */
static const uint8_t (*gen_grids_map(const gen_grids_t *g))[96]
{
#if GEN_ATLAS_UNPACKED
    if (gen_atlas_ok != 1u) {
        gen_atlas_unpack();
        if (gen_atlas_ok != 1u) return GEN_GRIDS_NODE;
    }
#endif
    return g->bank && g->bank < GEN_AB_N ? GEN_ATLAS_BANK[g->bank - 1u] : GEN_GRIDS_NODE;
}
#else
#define gen_grids_map(g) GEN_GRIDS_NODE
#endif
static uint32_t gen_grids_level(const gen_grids_t *g, uint32_t step, uint32_t part)
{
    const uint8_t (*n)[96] = gen_grids_map(g);
    uint32_t x = g->x, y = g->y;
    uint32_t i = x >> 6, j = y >> 6, fx = (x << 2) & 0xFFu, fy = (y << 2) & 0xFFu, o = part * 32u + (step & 31u);
    uint32_t a = n[i * 5u + j][o], b = n[(i + 1u) * 5u + j][o];
    uint32_t c = n[i * 5u + j + 1u][o], d = n[(i + 1u) * 5u + j + 1u][o];
    return gen_grids_mix(gen_grids_mix(a, b, fx), gen_grids_mix(c, d, fx), fy);
}
/* Grids: steps in its bar: 32 (Grids' own 32nds) when the track's division makes 32 a bar, else 16 (its 16ths) */
static uint32_t gen_grids_steps(uint32_t steps_per_bar) { return steps_per_bar >= 32u ? 32u : 16u; }

/* Grids: part `part`'s line (0..255) its chance has to pass: DENS times the part's KICK, SNR or HAT (Grids'
 * EvaluateDrums' threshold, one a part) */
static uint32_t gen_grids_thr(const gen_grids_t *g, uint32_t part)
{
    uint32_t d = g->dens > 100u ? 100u : g->dens, s = g->thin[part] > 100u ? 0u : 100u - g->thin[part];
    return 255u - d * s * 255u / 10000u;
}
/* Grids: part `part`'s chance on step `step` of its bar (steps of them) plus the bar's push (none: push 0) */
static uint32_t gen_grids_lv(const gen_grids_t *g, uint32_t step, uint32_t steps, uint32_t part, const uint8_t *push)
{
    uint32_t lv = gen_grids_level(g, step * (32u / steps), part), u = push ? push[part] : 0u;
    return lv < 255u - u ? lv + u : 255u;
}
/* 1 = part `part` hits on step `step` of its bar (steps of them): the map's chance plus the bar's push (push 0: none)
 * over the part's line; *acc: 1 when it is an accent. The tom (GEN_GRIDS_TOM): neither the kick nor the snare hits,
 * but one of them is offered a hit and misses its line by less than TOMS' window (TOMS x DENS: half the scale at most),
 * never an accent */
static int gen_grids_hit(const gen_grids_t *g, uint32_t step, uint32_t steps, uint32_t part, const uint8_t *push, int *acc)
{
    uint32_t p, lv[2], win;
    if (acc) *acc = 0;
    if (part < 3u) {
        lv[0] = gen_grids_lv(g, step, steps, part, push);
        if (acc) *acc = lv[0] > 192u;
        return lv[0] > gen_grids_thr(g, part);
    }
    win = (uint32_t)(g->toms > 100u ? 100u : g->toms) * (g->dens > 100u ? 100u : g->dens) * 128u / 10000u;
    if (!win) return 0;
    for (p = 0; p < 2u; p++) {
        lv[p] = gen_grids_lv(g, step, steps, p, push);
        if (lv[p] > gen_grids_thr(g, p)) return 0;            /* (the kick or the snare plays) */
    }
    for (p = 0; p < 2u; p++)                                  /* (a step the map offers nothing: no near miss) */
        if (gen_grids_level(g, step * (32u / steps), p) && lv[p] + win > gen_grids_thr(g, p)) return 1;
    return 0;
}

/* Grids: kick, snare, hat and tom of this step, from the map at x, y. CHAOS draws the kick's, snare's and hat's push
 * at the bar's start (none drawn at 0: the pattern alone); the note is the first part's (GM 36 kick, 38 snare, 42
 * closed hat, 45 tom), the adapter plays every part (tessera.c) */
static const uint8_t GEN_GRIDS_NOTE[GEN_GRIDS_PARTS] = {36, 38, 42, 45};
/* the fourth part's sounds: the DRUM lanes besides the kick, snare and closed hat (eng_drum.c DRUM_LANE_NOTE) */
static const uint8_t GEN_GRIDS_P4_NOTE[GEN_GRIDS_P4_N] = {45, 39, 46, 37, 56};
static uint32_t gen_grids_note(const gen_grids_t *g, uint32_t p)
{
    if (p == GEN_GRIDS_TOM) return GEN_GRIDS_P4_NOTE[g->part4 % GEN_GRIDS_P4_N];
#if TESS_ATLAS_BANKS
    if (p == 1u && g->bank && g->bank < GEN_AB_N) return GEN_AB_SNARE[g->bank - 1u];   /* (the bank's snare lane: SD,
                                                                                        * RIM or CLAP) */
#endif
    return GEN_GRIDS_NOTE[p % GEN_GRIDS_PARTS];
}
static void gen_grids_tick(gen_grids_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    uint32_t steps = gen_grids_steps(clk->steps_per_bar), cur = g->step_idx % steps, p;
    g->step_idx = (uint8_t)((cur + 1u) % steps);
    if (!cur)
        for (p = 0; p < 3u; p++)
            g->perturb[p] = (uint8_t)(g->chaos ? (gen_rnd(rnd, 256u) * ((uint32_t)g->chaos * 255u / 100u >> 2)) >> 8 : 0u);
    out->cv = (int16_t)(gen_grids_level(g, cur * (32u / steps), 0u) * 32767u / 255u);   /* the kick's chance */
    for (p = 0; p < GEN_GRIDS_PARTS; p++) {
        int acc;
        if (!gen_grids_hit(g, cur, steps, p, g->perturb, &acc)) continue;
        if (!out->parts) {
            out->note = (uint8_t)gen_grids_note(g, p);
            out->vel = acc ? 127 : 96;
        }
        out->parts |= (uint8_t)(1u << p);
        if (acc) out->accent |= (uint8_t)(1u << p);
    }
    out->gate = out->parts != 0;
}

/* Bounce: sin of 0..90 degrees, x 127 (every 6 degrees, the rest between) */
static const uint8_t GEN_SIN90[16] = {0, 13, 26, 39, 52, 64, 75, 85, 94, 103, 110, 116, 121, 124, 126, 127};
static uint32_t gen_sin90(uint32_t a)
{
    uint32_t i, f;
    a = a > 90u ? 90u : a;
    i = a / 6u, f = a % 6u;
    return (GEN_SIN90[i] * (6u - f) + GEN_SIN90[i < 15u ? i + 1u : 15u] * f) / 6u;
}
/* Bounce's balls back to their start: ball 1 the floor's middle, going up and right; each other one from a place,
 * a direction and an angle offset (8..30 degrees, either way) of the seed's, so they never move as one */
static void gen_bounce_serve(gen_bounce_t *g, uint32_t seed)
{
    uint32_t s = gen_stream(seed * 37u + 3u), k;
    g->x[0] = 128, g->y[0] = 0, g->dir = 0, g->off[0] = 0, g->hit = 0;
    for (k = 1; k < GEN_BOUNCE_MAX; k++) {
        int32_t o = 8 + (int32_t)gen_rnd(&s, 23u);
        g->x[k] = (uint8_t)(16u + gen_rnd(&s, 224u));
        g->y[k] = (uint8_t)(16u + gen_rnd(&s, 224u));
        g->dir |= (uint8_t)(gen_rnd(&s, 4u) << (2u * k));
        g->off[k] = (int8_t)(gen_rnd(&s, 2u) ? o : -o);
    }
    for (k = 0; k < GEN_FALL_LEAVES; k++) {         /* FALL's leaves: at heights of their own, so they land apart */
        g->lx[k] = (uint8_t)gen_rnd(&s, 256u);
        g->ly[k] = (uint8_t)(64u + gen_rnd(&s, 192u));
        g->lv[k] = (uint8_t)((4u + gen_rnd(&s, 16u)) | (gen_rnd(&s, 7u) ? 0u : 0x80u));
        g->lt[k] = 0;
    }
    g->gust = 0;
}
/* FALL: a leaf from the top again, at a place, a speed and (one in seven) a bass of the track's stream's */
static void gen_fall_spawn(gen_bounce_t *g, uint32_t k, uint32_t *rnd)
{
    g->lx[k] = (uint8_t)gen_rnd(rnd, 256u);
    g->ly[k] = 255;
    g->lv[k] = (uint8_t)((4u + gen_rnd(rnd, 16u)) | (gen_rnd(rnd, 7u) ? 0u : 0x80u));
}
/* FALL: each falling leaf drops its speed x SPEED / 16 (one at least) and sways. The WIND (ANGLE - 45) blows it
 * towards the box's side it blows to, its share of the drop: |WIND| / 45 of the way there on a whole fall at most
 * three quarters, so the landings crowd that side and the melody leans up (right) or down. A wind blows in gusts too:
 * one starts on |WIND| / 3 % of the steps (a draw only in a wind) and blows 2..4 steps, the leaves dropping twice as far.
 * A leaf reaching the floor plays: where it lands two octaves of the scale left to right, a bass leaf an octave down,
 * faster ones louder; it rests 2..8 steps (the picture fades it), then falls again from the top. Leaves landing on the
 * same step play together, three notes at most, the lowest first */
#if TESS_MIDI_FX
static uint8_t gen_fall_bass;                           /* (the last step's bass leaves: bit 0 the note, 1 and 2 more[]; */
#define GEN_FALL_BASS(x) x                              /*  tessera.c's VEL AT GEN) */
#else
#define GEN_FALL_BASS(x)
#endif
static void gen_fall_tick(gen_bounce_t *g, uint32_t *rnd, gen_out_t *out)
{
    int32_t wind = (int32_t)(g->angle > 90u ? 90u : g->angle) - 45, sp = g->speed ? g->speed : 1, aw = wind < 0 ? -wind : wind;
    uint32_t k, got = 0, w;
    uint8_t note[GEN_FALL_LEAVES], vel[GEN_FALL_LEAVES];
    GEN_FALL_BASS(uint8_t bs[GEN_FALL_LEAVES]);
    GEN_FALL_BASS(gen_fall_bass = 0);
    g->hit = 0;
    if (g->gust) g->gust--;
    else if (aw && gen_rnd(rnd, 300u) < (uint32_t)aw) g->gust = (uint8_t)(2u + gen_rnd(rnd, 3u));
    for (k = 0; k < GEN_FALL_LEAVES; k++) {
        int32_t v = g->lv[k] & 31u, dy, ph, sw, x, y, room;
        if (g->lt[k]) {
            if (!--g->lt[k]) gen_fall_spawn(g, k, rnd);
            continue;
        }
        if (v < 4) v = 4;
        dy = (v * sp + 15) / 16 * (g->gust ? 2 : 1);
        ph = ((int32_t)g->ly[k] + (int32_t)k * 40) & 63;
        sw = ph < 32 ? ph - 16 : 48 - ph;               /* (-16..16: the sway, a triangle down the box) */
        room = wind > 0 ? 255 - (int32_t)g->lx[k] : (int32_t)g->lx[k];   /* (to the side the wind blows to) */
        x = (int32_t)g->lx[k] + (wind < 0 ? -1 : 1) * ((room * aw * dy + 4140) / 8280) + sw / 4;
        x = x < 0 ? 0 : x > 255 ? 255 : x;
        y = (int32_t)g->ly[k] - dy;
        g->lx[k] = (uint8_t)x;
        if (y > 0) {
            g->ly[k] = (uint8_t)y;
            continue;
        }
    {
            uint32_t deg = (uint32_t)x * 14u / 256u, n = 48u + 12u * (deg / 7u) + GEN_SCALE_MIN[deg % 7u], i;
            if (g->lv[k] & 0x80u) n -= 12u;
            for (i = got; i > 0 && note[i - 1u] > n; i--) {
                note[i] = note[i - 1u], vel[i] = vel[i - 1u];
                GEN_FALL_BASS(bs[i] = bs[i - 1u]);
            }
            note[i] = (uint8_t)n;
            vel[i] = (uint8_t)(70 + v * 3);
            GEN_FALL_BASS(bs[i] = (uint8_t)(g->lv[k] >> 7));
            got++;
        }
        g->ly[k] = 0;
        g->lt[k] = (uint8_t)(2u + gen_rnd(rnd, 7u));
        g->hit = 1;                                     /* (the floor) */
    }
    out->cv = (int16_t)(g->ly[0] * 32767 / 255);       /* leaf 1's height */
    for (k = 0, w = 0; k < got && w < 3u; k++) {
        if (k && note[k] == note[k - 1u]) continue;
        if (!w) {
            out->note = note[k];
            out->vel = vel[k];
            out->gate = 1;
        } else {
            out->more[out->more_n++] = note[k];
        }
        GEN_FALL_BASS(gen_fall_bass |= (uint8_t)(bs[k] << w));
        w++;
    }
}
/* Bounce: how far ball k moves a step across (dx) and up (dy): SPEED at its angle (ANGLE and its offset, folded into 0..90) */
static void gen_bounce_step(const gen_bounce_t *g, uint32_t k, int32_t *dx, int32_t *dy)
{
    int32_t sp = g->speed ? g->speed : 1, a = (int32_t)g->angle + g->off[k];
    if (a < 0) a = -a;
    if (a > 90) a = 180 - a;
    *dx = sp * (int32_t)gen_sin90((uint32_t)(90 - a)) / 127, *dy = sp * (int32_t)gen_sin90((uint32_t)a) / 127;
}
/* Bounce: the walls ball k hit on the last step (a bit each, as hit): its place is the mirror of where it went past the
 * wall, so it lies less than its step from the wall it now moves away from only after a hit (the picture draws it there) */
static uint32_t gen_bounce_touch(const gen_bounce_t *g, uint32_t k)
{
    uint32_t d = (g->dir >> (2u * k)) & 3u, t = 0;
    int32_t dx, dy;
    gen_bounce_step(g, k, &dx, &dy);
    if (dx && !(d & 1u) && g->x[k] < dx) t |= 2u;
    else if (dx && (d & 1u) && g->x[k] > 255 - dx) t |= 4u;
    if (dy && !(d & 2u) && g->y[k] < dy) t |= 1u;
    else if (dy && (d & 2u) && g->y[k] > 255 - dy) t |= 8u;
    return t & g->hit;                                  /* (served balls have hit nothing) */
}
/* Bounce: each ball moves its step (gen_bounce_step), off the walls as a mirror.
 * A wall hit plays its note: the wall (floor 0, left 1, right 2, top 3) two scale degrees apart, where along it eight
 * more (two octaves in all; the top's accented); a ball in a corner plays the floor's or the top's. Hits on the same
 * step play together, three at most, the lowest wall first (a note twice: once); no random draw */
static void gen_bounce_tick(gen_bounce_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    uint32_t n = g->balls >= 1u && g->balls <= GEN_BOUNCE_MAX ? g->balls : 1u, k, w, got = 0;
    uint8_t note[GEN_BOUNCE_MAX], wall[GEN_BOUNCE_MAX];
    (void)clk;
    if (g->balls == GEN_BOUNCE_FALL) {
        gen_fall_tick(g, rnd, out);
        return;
    }
    g->hit = 0;
    for (k = 0; k < n; k++) {
        int32_t hw = -1, at = 0;
        uint32_t d = (g->dir >> (2u * k)) & 3u;
        int32_t dx, dy, x, y;
        gen_bounce_step(g, k, &dx, &dy);
        x = (int32_t)g->x[k] + (d & 1u ? -dx : dx), y = (int32_t)g->y[k] + (d & 2u ? -dy : dy);
        if (dx && (d & 1u) && x <= 0) x = -x, d ^= 1u, hw = 1, at = y;   /* (reaching a wall is a hit) */
        else if (dx && !(d & 1u) && x >= 255) x = 510 - x, d ^= 1u, hw = 2, at = y;
        if (dy && (d & 2u) && y <= 0) y = -y, d ^= 2u, hw = 0, at = x;
        else if (dy && !(d & 2u) && y >= 255) y = 510 - y, d ^= 2u, hw = 3, at = x;
        g->x[k] = (uint8_t)(x < 0 ? 0 : x > 255 ? 255 : x);
        g->y[k] = (uint8_t)(y < 0 ? 0 : y > 255 ? 255 : y);
        g->dir = (uint8_t)((g->dir & ~(3u << (2u * k))) | d << (2u * k));
        if (hw >= 0) {
            uint32_t deg = (uint32_t)hw * 2u + (uint32_t)(at < 0 ? 0 : at > 255 ? 255 : at) * 8u / 256u, i;
            g->hit |= (uint8_t)(1u << hw);
            for (i = got; i > 0 && wall[i - 1u] > (uint32_t)hw; i--)   /* (in wall order, ball order within a wall) */
                note[i] = note[i - 1u], wall[i] = wall[i - 1u];
            note[i] = (uint8_t)(48u + 12u * (deg / 7u) + GEN_SCALE_MIN[deg % 7u]);
            wall[i] = (uint8_t)hw;
            got++;
        }
    }
    out->cv = (int16_t)(g->y[0] * 32767 / 255);         /* ball 1's height */
    for (k = 0, w = 0; k < got && w < 3u; k++) {
        uint32_t i, dup = 0;
        for (i = 0; i < k; i++) dup |= note[i] == note[k];
        if (dup) continue;
        if (!w) {
            out->note = note[k];
            out->vel = wall[k] == 3u ? 115 : 100;
            out->gate = 1;
        } else {
            out->more[out->more_n++] = note[k];
        }
        w++;
    }
}

/* Awake: A's step and B's, each on its own loop: A's value a scale degree (0 a rest), B's added to it, two octaves in
 * all; PROB the chance a step plays (a draw only below 100). The CV is A's value */
static void gen_awake_tick(gen_awake_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    uint32_t la = g->len_a >= 1u && g->len_a <= 16u ? g->len_a : 16u, lb = g->len_b >= 1u && g->len_b <= 16u ? g->len_b : 16u;
    uint32_t a = gen_awake_a(g, g->pos_a % la), b = gen_awake_b(g, g->pos_b % lb);
    (void)clk;
    g->pos_a = (uint8_t)((g->pos_a % la + 1u) % la);
    g->pos_b = (uint8_t)((g->pos_b % lb + 1u) % lb);
    out->cv = (int16_t)((a > 8u ? 8u : a) * 32767u / 8u);
    if (a && (g->prob >= 100u || gen_rnd(rnd, 100u) < g->prob)) {
        uint32_t deg = a - 1u + (b > 7u ? 7u : b);
        out->note = (uint8_t)(48u + 12u * (deg / 7u) + GEN_SCALE_MIN[deg % 7u]);
        out->vel = 100;
        out->gate = 1;
    }
}

/* Poly: the rhythms that land on this step (its count a multiple of their divider) advance the sequence a step and play
 * it, louder for each one more that lands with it; no draw. The CV: the step, a ramp over the four */
#define GEN_POLY_WRAP 720720u                           /* (every divider 1..16 divides it: the count wraps unheard) */
static void gen_poly_tick(gen_poly_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    uint32_t i, n = 0;
    (void)clk;
    (void)rnd;
    for (i = 0; i < 4u; i++)
        n += g->div[i] && g->div[i] <= 16u && g->tick % g->div[i] == 0u;
    g->tick = (g->tick + 1u) % GEN_POLY_WRAP;
    if (n) {
        uint32_t deg;
        g->pos = (uint8_t)((g->pos + 1u) & 3u);
        deg = g->pitch[g->pos] > 20u ? 20u : g->pitch[g->pos];
        out->note = (uint8_t)(48u + 12u * (deg / 7u) + GEN_SCALE_MIN[deg % 7u]);
        out->vel = (uint8_t)(88u + 13u * (n - 1u));
        out->gate = 1;
    }
    out->cv = (int16_t)((g->pos & 3u) * 32767u / 3u);
}

/* Quad: the playhead moves a cell (DIR; held: forward, for a LINK's move), the cell plays at PROB (a draw only below
 * 100 and on a note; RANDOM draws the cell first), its first cell louder. The CV: the cell's pitch, a rest 0 */
static void gen_quad_move(gen_quad_t *g, uint32_t *rnd)
{
    uint32_t p = g->pos;
    switch (g->dir) {
    case GEN_QD_BACK: p = p > 3u ? 3u : (p + 3u) & 3u; break;
    case GEN_QD_PEND:
        if (p > 3u) p = 0, g->back = 0;
        else if (g->back) { if (p) p--; else p = 1, g->back = 0; }
        else if (p < 3u) p++;
        else p = 2, g->back = 1;
        break;
    case GEN_QD_RAND: p = gen_rnd(rnd, 4u); break;
    default: p = p > 3u ? 0u : (p + 1u) & 3u; break;
    }
    g->pos = (uint8_t)p;
}
static const uint8_t GEN_QC_EVERY[GEN_QC_EVERY_N] = {1, 2, 3, 4, 6, 8, 16};
/* a cell's note: its degree over three octaves from 48, or RANGE's fold (one octave, two, or one either side of 48) */
static uint32_t gen_quad_note(uint32_t v, uint32_t range)
{
    uint32_t deg = v - 1u, base = range == GEN_QR_LOW ? 36u : 48u;
    if (range == GEN_QR_ONE) deg %= 7u;
    else if (range == GEN_QR_TWO || range == GEN_QR_LOW) deg %= 14u;
    return base + 12u * (deg / 7u) + GEN_SCALE_MIN[deg % 7u];
}
static void gen_quad_play(const gen_quad_t *g, uint32_t *rnd, gen_out_t *out)
{
    uint32_t v = g->pos > 3u ? 0u : g->cell[g->pos] > 21u ? 21u : g->cell[g->pos];
    out->cv = (int16_t)(v * 32767u / 21u);
    if (v && (g->prob >= 100u || gen_rnd(rnd, 100u) < g->prob)) {
        out->note = (uint8_t)gen_quad_note(v, g->range);
        out->vel = g->pos ? 96u : 112u;
        out->gate = 1;
    }
}
/* a step of the track's own clock: held, it rests where it is */
static void gen_quad_tick(gen_quad_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    (void)clk;
    if (g->dir == GEN_QD_HOLD) {
        out->cv = (int16_t)(g->pos > 3u ? 0u : (g->cell[g->pos] > 21u ? 21u : g->cell[g->pos]) * 32767u / 21u);
        return;
    }
    gen_quad_move(g, rnd);
    gen_quad_play(g, rnd, out);
}
/* a step another track's LINK gives it */
static void gen_quad_step(gen_quad_t *g, uint32_t *rnd, gen_out_t *out)
{
    gen_quad_move(g, rnd);
    gen_quad_play(g, rnd, out);
}

/* Constellation's ship: AUTO OFF at Y. A wander: its drift changes by -1..1 a step (a draw), kept within AUTO x 2,
 * turning back at the sky's edges. SEEK: towards the next star in reach (GEN_CS_AHEAD columns), a row and a half a
 * step at most, no draw */
static void gen_cs_steer(gen_constel_t *g, uint32_t *rnd)
{
    int32_t s = g->ship, top = (int32_t)(GEN_CS_ROWS - 1u) * 256 + 128;
    if (!g->autop) {
        g->ship = (uint16_t)(g->y * 256u + 128u);
        return;
    }
    if (g->autop >= GEN_CS_SEEK) {
        uint32_t k, st = 0;
        for (k = 0; k < GEN_CS_AHEAD && !st; k++)      /* (a planet in reach first) */
            st = GEN_CS_PL(g, g->col + k);
        for (k = 0; k < GEN_CS_AHEAD && !st; k++) st = gen_cs_star(g->sky, g->col + k, 0, g->dens);
        if (st) {
            int32_t d = (int32_t)((st & 15u) - 1u) * 256 + 128 - s;
            s += d > 384 ? 384 : d < -384 ? -384 : d;
        }
    } else {
        int32_t d = (int32_t)g->drift + (int32_t)gen_rnd(rnd, 3u) - 1, m = (int32_t)g->autop * 2;
        d = d > m ? m : d < -m ? -m : d;
        s += d * 16;
        if (s < 128) s = 256 - s, d = -d;
        if (s > top) s = 2 * top - s, d = -d;
        g->drift = (int8_t)d;
    }
    g->ship = (uint16_t)(s < 128 ? 128 : s > top ? top : s);
}
/* Constellation: the sky moves a column and the ship steers. The star crossing the crosshair within SIZE rows of it
 * plays now, and goes into the loop's slot for this step (a step with none empties it), so the loop holds the last 16
 * steps. LOCK: the chance the step plays its slot as it is instead, the sky passing unheard (a draw only between 0 and
 * 100). A star plays its height two octaves and a degree of the scale, its brightness the velocity, its size the length
 * (half the GATE to twice it). The CV: the ship's height */
static void gen_constel_tick(gen_constel_t *g, const gen_clock_t *clk, uint32_t *rnd, gen_out_t *out)
{
    uint32_t slot = clk->pos % (g->len >= 1u && g->len <= 16u ? g->len : 16u), st, v, hit = 0;
    int32_t row;
    g->col++;
    gen_cs_steer(g, rnd);
    row = g->ship >> 8;
    g->caught = 0;
    g->held = 0;
    st = gen_cs_star(g->sky, g->col, 0, g->dens);
#if GEN_CS_PLANET
    {                                                   /* (the planet hides its column's star; caught, its figure
                                                         * plays the next four steps, the sky's stars unheard) */
        uint32_t pl = gen_cs_planet(g, g->col);
        int32_t w = g->size > 7u ? 7 : (int32_t)g->size, d = (int32_t)(pl & 15u) - 1 - row;
        if (pl) st = 0;
        if (pl && d >= -w && d <= w) g->fly = 4;
        g->fly &= 7u;
        if (g->fly) {
            st = gen_cs_figure(gen_cs_planet(g, ~0u), 4u - g->fly);
            g->fly = (uint8_t)((g->fly - 1u) | 8u);
        }
    }
#endif
    if (st) {
        int32_t d = (int32_t)(st & 15u) - 1 - row, w = g->size > 7u ? 7 : (int32_t)g->size;
        hit = d >= -w && d <= w;
#if GEN_CS_PLANET
        hit |= g->fly >> 3;                              /* (the figure plays wherever the ship is) */
#endif
    }
    if (g->keep >= 100u || (g->keep && gen_rnd(rnd, 100u) < g->keep)) {
        g->held = (uint8_t)(slot + 1u);
        hit = 0;
    } else {
        g->loop[slot] = (uint8_t)(hit ? st : 0u);
        if (hit) g->caught = (uint8_t)(slot + 1u);
    }
#if GEN_CS_PLANET
    g->trail = (uint8_t)(g->trail << 1 | (hit && !(g->fly & 8u)));   /* (the figure isn't the sky's) */
#else
    g->trail = (uint8_t)(g->trail << 1 | hit);
#endif
    out->cv = (int16_t)(row * 32767 / (int32_t)(GEN_CS_ROWS - 1u));
    v = g->loop[slot];
    g->filled = 0;
    if (v & 15u) {
        if (!g->arp_n || g->arp[0] != v) {             /* (FILL ARP's list: newest first, no repeat of the last) */
            for (uint32_t k = GEN_CS_ARP - 1u; k > 0u; k--) g->arp[k] = g->arp[k - 1u];
            g->arp[0] = (uint8_t)v;
            if (g->arp_n < GEN_CS_ARP) g->arp_n++;
        }
    } else if (g->fill == GEN_CS_FILL_ARP && g->arp_n) {   /* the stars played, low to high in turn */
        uint32_t k, i = g->arp_i++ % g->arp_n;
        for (k = 0; k < g->arp_n; k++) {                 /* (the i-th lowest; equal heights: the newer first) */
            uint32_t q = 0, j;
            for (j = 0; j < g->arp_n; j++)
                if ((g->arp[j] & 15u) < (g->arp[k] & 15u) || ((g->arp[j] & 15u) == (g->arp[k] & 15u) && j < k)) q++;
            if (q == i) break;
        }
        v = g->arp[k < g->arp_n ? k : 0u] & 15u;         /* (brightness and size dropped: soft, at the GATE) */
        g->filled = (uint8_t)v;
        out->note = (uint8_t)(48u + 12u * ((v - 1u) / 7u) + GEN_SCALE_MIN[(v - 1u) % 7u]);
        out->vel = 60;
        out->gate = 1;
        return;
    }
    if (v & 15u) {
        uint32_t deg = (v & 15u) - 1u;
        out->note = (uint8_t)(48u + 12u * (deg / 7u) + GEN_SCALE_MIN[deg % 7u]);
        out->vel = (uint8_t)(70u + ((v >> 4) & 3u) * 19u);
        out->len = (uint8_t)(2u + ((v >> 6) & 3u) * 2u);
        out->gate = 1;
    }
}

/* ------------------------------------------------------------------ mutation (EVOLVE, FORM) --- */
/* amt 0..100: how much changes. The draws keep the order they had in tessera.c */

/* a new Euclid pitch seed, never 0 (the original pattern) nor the one it replaces */
static uint8_t gen_new_seed(uint8_t old, uint32_t *rnd)
{
    uint8_t n;
    do n = (uint8_t)(1u + gen_rnd(rnd, 255u)); while (n == old);
    return n;
}

/* Turing: AMOUNT% of the register's active bits flip, at least one. Never all its active bits alike: all 0 is
 * silence, all 1 one note on every step, and locked (PROB 0) it would stay so; one more flips then */
static void gen_turing_mutate(gen_turing_t *g, uint32_t amt, uint32_t *rnd)
{
    uint32_t len = g->len ? g->len : 16u;
    uint32_t n = (amt * len + 99u) / 100u;
    uint16_t m = len >= 16u ? 0xFFFFu : (uint16_t)((1u << len) - 1u);
    while (n--) g->reg ^= (uint16_t)(1u << gen_rnd(rnd, len));
    if (amt && ((g->reg & m) == 0u || (g->reg & m) == m))
        g->reg ^= (uint16_t)(1u << gen_rnd(rnd, len));
}

/* Euclid: the rotation nudged by one, less often a pulse more or fewer (kept 1..STEPS-1: never silent nor every
 * step; at a bound it turns back), and the pitches re-rolled */
static void gen_euclid_mutate(gen_euclid_t *g, uint32_t amt, uint32_t *rnd)
{
    uint32_t steps = g->steps ? g->steps : 16u;
    if (gen_rnd(rnd, 100u) < amt) {
        if (gen_rnd(rnd, 2u)) g->rot = (uint8_t)((g->rot + 1u) % steps);
        else g->rot = (uint8_t)(g->rot ? g->rot - 1u : steps - 1u);
    }
    if (gen_rnd(rnd, 100u) < amt / 2u) {
        uint32_t hi = steps > 1u ? steps - 1u : 1u, up = gen_rnd(rnd, 2u);
        if (g->pulses <= 1u) up = 1;
        if (g->pulses >= hi) up = 0;
        g->pulses = (uint8_t)(g->pulses + (up ? 1 : -1));
        if (g->pulses < 1u) g->pulses = 1;
        if (g->pulses > hi) g->pulses = (uint8_t)hi;
    }
    if (gen_rnd(rnd, 100u) < amt) g->pitch_seed = gen_new_seed(g->pitch_seed, rnd);
}

/* Markov: the tension (LEAP) moves by up to +-AMOUNT/2, turning back at 0 and 100 (clamped, it sat there for long
 * stretches) */
static void gen_markov_mutate(gen_markov_t *g, uint32_t amt, uint32_t *rnd)
{
    int32_t j = (int32_t)gen_rnd(rnd, amt + 1u) - (int32_t)(amt / 2u);
    int32_t v = (int32_t)g->tension + j;
    if (v < 0) v = -v;
    if (v > 100) v = 200 - v;
    g->tension = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
}

/* Morph: 1..3 bits of snapshot A flip, and the position moves by up to +-AMOUNT/2 */
static void gen_morph_mutate(gen_morph_t *g, uint32_t amt, uint32_t *rnd)
{
    uint32_t n = 1u + amt / 34u;
    while (n--) g->snap_a ^= (uint16_t)(1u << gen_rnd(rnd, 16u));
    int32_t j = (int32_t)gen_rnd(rnd, amt + 1u) - (int32_t)(amt / 2u);
    int32_t v = (int32_t)g->morph_pos + j;
    g->morph_pos = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
}

/* Grids: the point wanders: X, then Y, by up to +-AMOUNT/100 of a quarter of the map, turning back at the edges */
static uint8_t gen_grids_walk(uint32_t v, uint32_t amt, uint32_t *rnd)
{
    uint32_t r = amt * 64u / 100u;
    int32_t n = (int32_t)v + (int32_t)gen_rnd(rnd, 2u * r + 1u) - (int32_t)r;
    if (n < 0) n = -n;
    if (n > 255) n = 510 - n;
    return (uint8_t)(n < 0 ? 0 : n > 255 ? 255 : n);
}
static void gen_grids_mutate(gen_grids_t *g, uint32_t amt, uint32_t *rnd)
{
    g->x = gen_grids_walk(g->x, amt, rnd);
    g->y = gen_grids_walk(g->y, amt, rnd);
}

/* Bounce: the angle (FALL: the WIND) nudged by up to +-AMOUNT/100 of 15 degrees (one at least), turning back at 0 and 90 */
static void gen_bounce_mutate(gen_bounce_t *g, uint32_t amt, uint32_t *rnd)
{
    int32_t r = (int32_t)(amt * 15u / 100u) + 1, v = (int32_t)g->angle + (int32_t)gen_rnd(rnd, (uint32_t)(2 * r + 1)) - r;
    if (v < 0) v = -v;
    if (v > 90) v = 180 - v;
    g->angle = (uint8_t)(v < 0 ? 0 : v > 90 ? 90 : v);
}

/* Awake: 1 + AMOUNT/200 of A's loop's values drawn again (a rest one in four), as many of B's at AMOUNT % each (0 one
 * in two, else a lift of 1..5) */
static void gen_awake_mutate(gen_awake_t *g, uint32_t amt, uint32_t *rnd)
{
    uint32_t la = g->len_a >= 1u && g->len_a <= 16u ? g->len_a : 16u, lb = g->len_b >= 1u && g->len_b <= 16u ? g->len_b : 16u;
    uint32_t n = 1u + amt * la / 200u;
    if (!amt) return;
    while (n--) {
        uint32_t i = gen_rnd(rnd, la);
        gen_awake_put(g->a, i, gen_rnd(rnd, 4u) ? 1u + gen_rnd(rnd, 8u) : 0u);
    }
    n = 1u + amt * lb / 200u;
    while (n--)
        if (gen_rnd(rnd, 100u) < amt) {
            uint32_t i = gen_rnd(rnd, lb);
            gen_awake_put(g->b, i, gen_rnd(rnd, 2u) ? 0u : 1u + gen_rnd(rnd, 5u));
        }
}

/* Poly: each pitch at AMOUNT % moves a degree or two, turning back at the span's ends; the rhythms stay */
static void gen_poly_mutate(gen_poly_t *g, uint32_t amt, uint32_t *rnd)
{
    int32_t top = (int32_t)gen_poly_degs(g) - 1;
    for (uint32_t i = 0; i < 4u; i++) {
        int32_t v;
        if (gen_rnd(rnd, 100u) >= amt) continue;
        v = (int32_t)g->pitch[i] + (int32_t)(1u + gen_rnd(rnd, 2u)) * (gen_rnd(rnd, 2u) ? 1 : -1);
        if (v < 0) v = -v;
        if (v > top) v = 2 * top - v;
        g->pitch[i] = (uint8_t)(v < 0 ? 0 : v > top ? top : v);
    }
}

/* Quad alone (no other QUAD row to trade with): each cell at AMOUNT % moves a degree or two, turning back at the ends;
 * one in eight a note becomes a rest or a rest a note */
static void gen_quad_mutate(gen_quad_t *g, uint32_t amt, uint32_t *rnd)
{
    for (uint32_t i = 0; i < 4u; i++) {
        int32_t v;
        if (gen_rnd(rnd, 100u) >= amt) continue;
        if (!gen_rnd(rnd, 8u)) { g->cell[i] = (uint8_t)(g->cell[i] ? 0u : 1u + gen_rnd(rnd, 14u)); continue; }
        if (!g->cell[i]) continue;
        v = (int32_t)g->cell[i] + (int32_t)(1u + gen_rnd(rnd, 2u)) * (gen_rnd(rnd, 2u) ? 1 : -1);
        if (v < 1) v = 2 - v;
        if (v > 21) v = 42 - v;
        g->cell[i] = (uint8_t)(v < 1 ? 1 : v > 21 ? 21 : v);
    }
}

/* Constellation: each of the loop's stars let go at AMOUNT % (to be caught again) */
static void gen_constel_mutate(gen_constel_t *g, uint32_t amt, uint32_t *rnd)
{
    for (uint32_t i = 0; i < 16u; i++)
        if (g->loop[i] && gen_rnd(rnd, 100u) < amt) g->loop[i] = 0;
}

/* Series: the infinity series' number for i: from the top bit down, a 1 adds one, a 0 turns it over (0, 1, -1, 2, 1, 0,
 * -2, 3, ...) */
static int32_t gen_sr_value(uint32_t i)
{
    int32_t v = 0;
    uint32_t b = 1u << 16;
    while (b > i && b) b >>= 1;
    for (; b; b >>= 1) v = (i & b) ? v + 1 : -v;
    return v;
}
/* Series: the degree (0..14, two octaves of the scale and one more) step k from now plays: the series times INTV round
 * the middle, folded back at the edges */
static uint32_t gen_sr_degree(const gen_series_t *g, uint32_t k)
{
    uint32_t n = g->n + k, i = g->start + (g->loop ? n % g->loop : n);
    int32_t d = 7 + gen_sr_value(i) * (int32_t)(g->intv ? g->intv : 1u);
    d %= 28;
    if (d < 0) d += 28;
    return (uint32_t)(d > 14 ? 28 - d : d);
}
/* Series from a seed (ROLL): a new START */
static void gen_series_fill(gen_series_t *g, uint32_t seed)
{
    g->start = (uint8_t)((gen_stream(seed * 61u + 5u) >> 8) & 127u);
}
static void gen_series_start(gen_series_t *g) { g->n = 0; }
/* Series: a note every step, the degree the series gives; the velocity from the number's ones (an accent where the
 * series is busy). The CV: the degree */
static void gen_series_tick(gen_series_t *g, gen_out_t *out)
{
    uint32_t deg = gen_sr_degree(g, 0), i = g->start + (g->loop ? g->n % g->loop : g->n), ones = 0;
    for (; i; i &= i - 1u) ones++;
    g->n++;
    out->note = (uint8_t)(48u + 12u * (deg / 7u) + GEN_SCALE_MIN[deg % 7u]);
    out->vel = (uint8_t)(70u + (ones > 8u ? 8u : ones) * 7u);
    out->gate = 1;
    out->cv = (int16_t)(deg * 32767u / 14u);
}
/* Series: at AMOUNT %, a new START */
static void gen_series_mutate(gen_series_t *g, uint32_t amt, uint32_t *rnd)
{
    if (gen_rnd(rnd, 100u) < amt) g->start = (uint8_t)gen_rnd(rnd, 128u);
}
static void gen_series_save(const gen_series_t *g, gen_sec_t *s)
{
    s->reg = g->start;
    s->p0 = (uint8_t)((g->intv & 7u) | (g->loop & 31u) << 3);
}
static void gen_series_load(gen_series_t *g, const gen_sec_t *s)
{
    uint32_t l = (s->p0 >> 3) & 31u;
    g->start = (uint8_t)(s->reg & 127u);
    g->intv = (uint8_t)((s->p0 & 7u) ? s->p0 & 7u : 1u);
    g->loop = (uint8_t)(l > GEN_SR_LOOP ? GEN_SR_LOOP : l);
}

#if GEN_CELLS
/* Cells (after Anemoia's TREE, HijolGit/Anemoia anm_core.h, GPL-3.0): RULE's numbers (Wolfram's), the row a ring of
 * GEN_CL_W cells */
static const uint8_t GEN_CL_RULE[GEN_CL_RULES] = {30, 45, 54, 60, 90, 105, 110, 150, 184};
static uint32_t gen_cl_cell(uint32_t r, uint32_t i) { return r >> (i % GEN_CL_W) & 1u; }
/* a row sown DENS full from the stream, a cell at least */
static uint16_t gen_cl_sow(uint32_t dens, uint32_t *rnd)
{
    uint32_t r = 0, i;
    for (i = 0; i < GEN_CL_W; i++)
        if (gen_rnd(rnd, 100u) < dens) r |= 1u << i;
    return (uint16_t)(r ? r : 1u << gen_rnd(rnd, GEN_CL_W));
}
/* Cells from a seed (ROLL): a new first row */
static void gen_cells_fill(gen_cells_t *g, uint32_t seed)
{
    uint32_t s = gen_stream(seed * 73u + 11u);
    g->row0 = gen_cl_sow(g->dens ? g->dens : GEN_CL_DENS, &s);
}
/* Cells back to the first row (PLAY, a phrase boundary, a new section) */
static void gen_cells_start(gen_cells_t *g)
{
    g->row = g->row0 ? g->row0 : 1u;
    for (uint32_t i = 0; i < GEN_CL_HIST; i++) g->hist[i] = 0;   /* (no memset: this runs from RAM) */
    g->pos = 0;
    g->gen = 0;
    g->lit = 0;
    g->run = 0;
}
/* the next generation: each cell RULE's bit for it and its two neighbours (the left the high bit; the ring wraps);
 * dead or stuck, sown anew */
static void gen_cells_live(gen_cells_t *g, uint32_t *rnd)
{
    uint32_t rule = GEN_CL_RULE[g->rule < GEN_CL_RULES ? g->rule : 0u], nx = 0, i;
    for (i = GEN_CL_HIST - 1u; i; i--) g->hist[i] = g->hist[i - 1u];
    g->hist[0] = g->row;
    for (i = 0; i < GEN_CL_W; i++) {
        uint32_t nb = gen_cl_cell(g->row, i + GEN_CL_W - 1u) << 2 | gen_cl_cell(g->row, i) << 1 | gen_cl_cell(g->row, i + 1u);
        nx |= (rule >> nb & 1u) << i;
    }
    if (!nx || nx == g->row) { g->row = gen_cl_sow(g->dens, rnd); g->gen = 0; }
    else { g->row = (uint16_t)nx; g->gen++; }
}
/* Cells: a step a cell, a generation each time round. A live cell plays: its crowd (itself and the live cells two
 * either side, 1..5) its height over SPAN octaves of the scale and its velocity. The CV: the height */
static void gen_cells_tick(gen_cells_t *g, gen_out_t *out, uint32_t *rnd)
{
    uint32_t p = g->pos % GEN_CL_W, c = 0, j, top, deg;
    if (p == 0u && g->run) gen_cells_live(g, rnd);    /* (the first row plays once before it) */
    g->pos = (uint8_t)((p + 1u) % GEN_CL_W);
    g->run = 1;
    g->lit = 0;
    if (!gen_cl_cell(g->row, p)) return;
    for (j = 0; j < 5u; j++) c += gen_cl_cell(g->row, p + GEN_CL_W + j - 2u);
    top = 7u * (g->span >= 1u && g->span <= 3u ? g->span : 1u);
    deg = (c - 1u) * top / 4u;
    g->lit = (uint8_t)c;
    out->note = (uint8_t)(48u + 12u * (deg / 7u) + GEN_SCALE_MIN[deg % 7u]);
    out->vel = (uint8_t)(70u + c * 10u);
    out->gate = 1;
    out->cv = (int16_t)(deg * 32767u / 21u);
}
/* Cells: each cell turned over at AMOUNT / 4 %, in the row and the first row alike (a stuck row set going again; the
 * next PLAY begins from the changed one) */
static void gen_cells_mutate(gen_cells_t *g, uint32_t amt, uint32_t *rnd)
{
    for (uint32_t i = 0; i < GEN_CL_W; i++)
        if (gen_rnd(rnd, 400u) < amt) g->row ^= (uint16_t)(1u << i), g->row0 ^= (uint16_t)(1u << i);
    if (!g->row) g->row = (uint16_t)(1u << gen_rnd(rnd, GEN_CL_W));
    if (!g->row0) g->row0 = g->row;
}
static void gen_cells_save(const gen_cells_t *g, gen_sec_t *s)
{
    s->reg = g->row0;
    s->p0 = (uint8_t)(g->rule | g->span << 4);
    s->p1 = g->dens;
}
static void gen_cells_load(gen_cells_t *g, const gen_sec_t *s)
{
    uint32_t r = s->p0 & 15u, sp = s->p0 >> 4 & 3u;
    g->row0 = (uint16_t)(s->reg ? s->reg : 1u);
    g->rule = (uint8_t)(r < GEN_CL_RULES ? r : 0u);
    g->span = (uint8_t)(sp ? sp : 1u);
    g->dens = (uint8_t)(s->p1 >= 1u && s->p1 <= 100u ? s->p1 : GEN_CL_DENS);
}
#endif

#if GEN_GROW
/* Grow's plants: the axiom, up to two rules (the letter and what it becomes), the picture's turn (4096 a circle).
 * WEED, BUSH, FERN and VINE after The Algorithmic Beauty of Plants (Prusinkiewicz, Lindenmayer) 1.24; TWIG Flora's
 * example (ABOP 1.24 d), STAR Flora's other; KOCH a quadratic Koch curve; WILD r and ! */
typedef struct { char a, b; const char *ax, *sa, *sb; uint16_t turn; } gen_gw_plant_t;
static const gen_gw_plant_t GEN_GW_PLANT[GEN_GW_PLANTS] = {   /* (turn: 4096 a circle) */
    {'F', 0, "F", "F[+F]F[-F]F", "", 292},
    {'F', 0, "F", "FF-[-F+F+F]+[+F-F-F]", "", 256},
    {'X', 'F', "X", "F+[[X]-X]-F[-FX]+X", "FF", 284},
    {'F', 'G', "F", "G[+F]G[-F]+F", "GG", 341},
    {'F', 0, "F++F++F++F++F", "F++F++F|F-F++F", "", 410},
    {'X', 'F', "X", "F[+X][-X]FX", "FF", 292},
    {'F', 0, "F", "F[+rF]F[-!F]rF", "", 228},
    {'F', 0, "F", "F+F-F-F+F", "", 1024},
};
static const char GEN_GW_NAME[GEN_GW_PLANTS][5] = {"WEED", "BUSH", "FERN", "TWIG", "STAR", "VINE", "WILD", "KOCH"};
/* Grow's walk from the start (the plant read through, its picture): the axiom, the note home */
static void gen_gw_walk(gen_grow_t *g)
{
    g->lvl = 0;
    g->rule[0] = 0;
    g->pos[0] = 0;
    g->deg = GEN_GW_HOME;
    g->dir = 0;
    g->pm = 0;
    g->sp = 0;
    g->lit = 0;
    g->n = 0;
    g->rs = gen_stream(g->flip * 131u + g->plant * 7u + 5u);
}
/* Grow from the start (PLAY, a new section, a new PLANT or GEN): the walk, and AGE's growth from GEN again */
static void gen_grow_start(gen_grow_t *g)
{
    g->grown = 0;
    g->thru = 0;
    gen_gw_walk(g);
}
/* the rewrites now: GEN and what AGE has grown, 1..5 */
static uint32_t gen_gw_gens(const gen_grow_t *g)
{
    uint32_t n = (g->gens >= 1u && g->gens <= GEN_GW_GMAX ? g->gens : 1u) + g->grown;
    return n < GEN_GW_GMAX ? n : GEN_GW_GMAX;
}
/* read through: AGE's count; due, a generation more (at 5: a seedling at GEN again). Then from the start */
static void gen_gw_through(gen_grow_t *g)
{
    if (g->age && g->age < GEN_GW_AGES && ++g->thru >= 1u << (g->age - 1u)) {
        g->thru = 0;
        g->grown = (uint8_t)(gen_gw_gens(g) < GEN_GW_GMAX ? g->grown + 1u : 0u);
    }
    gen_gw_walk(g);
}
/* Grow from a seed (ROLL): FLIP (seed 0: none, the plant as it is) */
static void gen_grow_fill(gen_grow_t *g, uint32_t seed)
{
    g->flip = (uint8_t)(seed ? gen_stream(seed * 59u + 3u) : 0u);
}
/* the plant's next symbol, rewriting as it goes (a letter with a rule, short of GEN, opens the level above); 0: read
 * through */
static uint32_t gen_gw_sym(gen_grow_t *g)
{
    const gen_gw_plant_t *p = &GEN_GW_PLANT[g->plant % GEN_GW_PLANTS];
    uint32_t gens = gen_gw_gens(g);
    for (;;) {
        uint32_t l = g->lvl, r = g->rule[l], c;
        const char *s = r == 1u ? p->sa : r == 2u ? p->sb : p->ax;
        c = (uint8_t)s[g->pos[l]];
        if (!c) {
            if (!l) return 0;
            g->lvl--;
            continue;
        }
        g->pos[l]++;
        r = l < gens ? (c == (uint8_t)p->a ? 1u : p->b && c == (uint8_t)p->b ? 2u : 0u) : 0u;
        if (!r) return c;
        g->lvl = (uint8_t)(l + 1u);
        g->rule[l + 1u] = (uint8_t)r;
        g->pos[l + 1u] = 0;
    }
}
static void gen_gw_move(gen_grow_t *g, int32_t d)     /* the note d degrees on, round the three octaves */
{
    int32_t v = ((int32_t)g->deg + d) % (int32_t)GEN_GW_RANGE;
    g->deg = (uint8_t)(v < 0 ? v + (int32_t)GEN_GW_RANGE : v);
}
/* a symbol that does not move forward: the note's turns and branches. r and !: the stream's -1..1, -2..2 */
static void gen_gw_do(gen_grow_t *g, uint32_t c)
{
    int32_t d;
    switch (c) {
    case '+': case '-':
        d = g->ang >= 1u && g->ang <= GEN_GW_AMAX ? g->ang : 1;
        if ((c == '-') ^ g->dir ^ (g->flip >> (g->pm & 7u) & 1u)) d = -d;
        g->pm++;
        gen_gw_move(g, d);
        break;
    case '[':
        if (g->sp < GEN_GW_BR) g->bk[g->sp] = (uint8_t)(g->deg | g->dir << 7);
        if (g->sp < 255u) g->sp++;
        break;
    case ']':
        if (!g->sp) break;                              /* (a ] with no [: nothing to go back to) */
        g->sp--;
        if (g->sp < GEN_GW_BR) g->deg = g->bk[g->sp] & 127u, g->dir = g->bk[g->sp] >> 7;
        else g->deg = g->bk[GEN_GW_BR - 1u] & 127u, g->dir = g->bk[GEN_GW_BR - 1u] >> 7;
        break;
    case '|': g->dir ^= 1u; break;
    case 'r': gen_gw_move(g, (int32_t)gen_rnd(&g->rs, 3u) - 1); break;
    case '!': gen_gw_move(g, (int32_t)gen_rnd(&g->rs, 5u) - 2); break;
    default: break;
    }
}
/* Grow: a step a symbol that moves forward (F plays, G rests), the turns and branches before it read on the way; read
 * through, from the start again. Louder on the trunk, softer a branch deeper. The CV: the note's degree */
static void gen_grow_tick(gen_grow_t *g, gen_out_t *out)
{
    uint32_t i, wraps = 0, c;
    g->lit = 0;
    for (i = 0; i < 96u; i++) {                         /* (every plant moves forward well before: a guard) */
        c = gen_gw_sym(g);
        if (!c) {
            gen_gw_through(g);
            if (++wraps > 1u) return;
            continue;
        }
        if (c == 'F' || c == 'G') {
            g->n++;
            if (c == 'G') return;
            g->lit = (uint8_t)(1u + (g->sp < 4u ? g->sp : 4u));
            out->note = (uint8_t)(48u + 12u * (g->deg / 7u) + GEN_SCALE_MIN[g->deg % 7u]);
            out->vel = (uint8_t)(108u - 12u * (g->lit - 1u));
            out->gate = 1;
            out->cv = (int16_t)(g->deg * 32767u / (GEN_GW_RANGE - 1u));
            return;
        }
        gen_gw_do(g, c);
    }
}
/* Grow: each FLIP bit turned over at AMOUNT / 4 % (the next time through the plant, its turns differ) */
static void gen_grow_mutate(gen_grow_t *g, uint32_t amt, uint32_t *rnd)
{
    for (uint32_t i = 0; i < 8u; i++)
        if (gen_rnd(rnd, 400u) < amt) g->flip ^= (uint8_t)(1u << i);
}
static void gen_grow_save(const gen_grow_t *g, gen_sec_t *s)
{
    s->reg = g->flip;
    s->p0 = (uint8_t)(g->plant | g->gens << 4);
    s->p1 = (uint8_t)(g->ang | g->age << 4);
}
static void gen_grow_load(gen_grow_t *g, const gen_sec_t *s)
{
    uint32_t gn = s->p0 >> 4 & 7u;
    g->flip = (uint8_t)s->reg;
    g->plant = (uint8_t)(s->p0 & 7u);
    g->gens = (uint8_t)(gn >= 1u && gn <= GEN_GW_GMAX ? gn : 2u);
    g->ang = (uint8_t)((s->p1 & 15u) >= 1u && (s->p1 & 15u) <= GEN_GW_AMAX ? s->p1 & 15u : 1u);
    g->age = (uint8_t)((s->p1 >> 4) < GEN_GW_AGES ? s->p1 >> 4 : 0u);
}
#endif

/* Chord pad: the progressions as degrees of the scale (0 = the tonic): POP I V vi IV, 50S I vi IV V, 251 ii V I I,
 * CIRCLE the scale's fifths down (I IV vii iii vi ii V), TWO I IV, DRONE I alone; WALK the seed's (gen_chord_fill),
 * USER the keys' (its own length) */
static const uint8_t GEN_CH_PROG[GEN_CH_WALK][8] = {
    {0, 4, 5, 3}, {0, 5, 3, 4}, {1, 4, 0, 0}, {0, 3, 6, 2, 5, 1, 4}, {0, 3}, {0},
};
static const uint8_t GEN_CH_PROG_N[GEN_CH_PROGS] = {4, 4, 4, 7, 2, 1, GEN_CH_WALK_N, 0};
static uint32_t gen_chord_ulen(const gen_chord_t *g) { return g->ulen >= 1u && g->ulen <= GEN_CH_USER_N ? g->ulen : 1u; }
static uint32_t gen_chord_len(const gen_chord_t *g)
{
    if (g->prog == GEN_CH_USER) return gen_chord_ulen(g);
    return GEN_CH_PROG_N[g->prog < GEN_CH_PROGS ? g->prog : 0u];
}
/* the degree of chord i of the progression (from ROT on) */
static uint32_t gen_chord_degree(const gen_chord_t *g, uint32_t i)
{
    uint32_t p = g->prog < GEN_CH_PROGS ? g->prog : 0u, k = (i + g->rot) % gen_chord_len(g);
    return (p == GEN_CH_WALK ? g->walk[k] : p == GEN_CH_USER ? g->user[k] : GEN_CH_PROG[p][k]) % 7u;
}
/* chord i's quality (0: AUTO, the track's SCL CHORD; else a CHRD): USER's own, where the build keeps one */
#if TESS_CH_QUAL
static uint32_t gen_chord_quality(const gen_chord_t *g, uint32_t i)
{
    return g->prog == GEN_CH_USER ? g->uq[(i + g->rot) % gen_chord_ulen(g)] : 0u;
}
#else
#define gen_chord_quality(g, i) 0u
#endif
/* USER's progression, a key at a time (first: a new one): degree deg (0..6) the next chord, up to eight; 1 taken, 0
 * full (the eighth already in) */
static int gen_chord_user_add(gen_chord_t *g, uint32_t deg, int first)
{
    if (first) g->ulen = 0;
    if (g->ulen >= GEN_CH_USER_N) return 0;
#if TESS_CH_QUAL
    g->uq[g->ulen] = 0;                                 /* (AUTO: the track's CHRD) */
#endif
    g->user[g->ulen++] = (uint8_t)(deg % 7u);
    if (!TESS_CH_RHY) g->rot = 0;                       /* (the progression from its first chord, as played in; Tessera
                                                         * MIDI: from START's) */
    return 1;
}
/* a chord's length in steps: BARS of the clock's bars (1/2 bar: at least a step) */
static uint32_t gen_chord_steps(const gen_chord_t *g, uint32_t steps_per_bar)
{
    uint32_t spb = steps_per_bar ? steps_per_bar : 16u;
    return g->bars ? spb << (g->bars > 3u ? 2u : g->bars - 1u) : (spb / 2u ? spb / 2u : 1u);
}
/* the chord slot step n is in, since PLAY (its chord: the slot % the progression's length), BARS len steps a chord:
 * *in the step in it, *clen its length. RHYTHM (Tessera MIDI): the patterns' halves of len, two len a pattern (the bars
 * stay in step); PUSH each change beat steps early, the first chord that much shorter */
#if TESS_CH_RHY
static const uint8_t GEN_CH_RHY_W[GEN_CH_RHYS][3] = {{2}, {2, 1, 1}, {1, 1, 2}, {3, 1}, {2}};
#endif
static uint32_t gen_chord_slot(const gen_chord_t *g, uint32_t n, uint32_t len, uint32_t beat, uint32_t *in, uint32_t *clen)
{
#if TESS_CH_RHY
    uint32_t r = g->rhy < GEN_CH_RHYS ? g->rhy : GEN_CH_EVEN, m, j, c = 0, a = 0, b = 0;
    const uint8_t *w = GEN_CH_RHY_W[r];
    if (r == GEN_CH_PUSH && beat < len) {
        if (n + beat < len) { *in = n; *clen = len - beat; return 0; }
        n += beat;
    }
    if (r != GEN_CH_EVEN && r != GEN_CH_PUSH) {
        m = n % (2u * len);
        for (j = 0; j < 3u && w[j]; j++) {
            a = c * len / 2u;
            c += w[j];
            b = c * len / 2u;
            if (m < b) break;
        }
        *in = m - a; *clen = b - a;
        return n / (2u * len) * (r == GEN_CH_LS ? 2u : 3u) + j;
    }
#else
    (void)beat;
#endif
    *in = n % len; *clen = len;
    return n / len;
}
/* a walk from the tonic: each chord a fourth or fifth from the last, or the relative a third down (no chord twice) */
static void gen_chord_fill(gen_chord_t *g, uint32_t seed)
{
    static const uint8_t MOVE[4] = {3, 4, 5, 2};      /* (degrees up: a fourth, a fifth, a third down, a third up) */
    uint32_t r = gen_stream(seed * 97u + 11u), d = 0;
    g->walk[0] = 0;
    for (uint32_t i = 1; i < GEN_CH_WALK_N; i++) {
        d = (d + MOVE[gen_rnd(&r, 4u)]) % 7u;
        g->walk[i] = (uint8_t)d;
    }
}
static void gen_chord_start(gen_chord_t *g) { g->n = 0; }
/* Chord pad: a strike on the chord's first step (HOLD: held to its end), on every beat (BEAT) or every step (STEP);
 * OFF BEAT a stab on each beat's "and", halfway between the beats (a triplet beat: its last third; steps of a beat or
 * longer: every second step), for the step's GATE. The chops (8-track builds): DOUBLE the "and" and the 16th after it,
 * BUBBLE every 16th but the beat's (an organ bubble), the "and" louder; steps of an 8th or longer: OFF BEAT's. The note: the chord's degree (tessera.c makes the chord); the
 * first strike of a chord louder. The CV: the degree */
static void gen_chord_tick(gen_chord_t *g, const gen_clock_t *clk, gen_out_t *out)
{
    uint32_t len = gen_chord_steps(g, clk->steps_per_bar), in, beat = clk->steps_per_bar / 4u;
    uint32_t i, deg, off;
    if (!beat) beat = 1u;
    i = gen_chord_slot(g, g->n, len, beat, &in, &len) % gen_chord_len(g);
    deg = gen_chord_degree(g, i);
    off = beat < 2u ? 2u : beat;
    g->idx = (uint8_t)i;
    g->deg = (uint8_t)deg;
    if (g->hit == GEN_CH_OFF) out->gate = (uint8_t)(in % off == (off + 1u) / 2u);
#if TESS_CHOPS
    else if (g->hit == GEN_CH_DOUBLE)                   /* (the "and" and the 16th after it; 8th steps: the "and") */
        out->gate = (uint8_t)(in % off == (off + 1u) / 2u || (beat >= 4u && in % beat == beat / 2u + 1u));
    else if (g->hit == GEN_CH_BUBBLE)                   /* (every 16th but the beat's; 8th steps: the "and") */
        out->gate = (uint8_t)(beat >= 4u ? in % beat != 0u : in % off == (off + 1u) / 2u);
#if TESS_GENRE2
    else if (g->hit == GEN_CH_STAB)                     /* (two bars of 16ths from the chord's start: the "and" of 1, 2
                                                         * and 4 in both, bar 1 the "a" of 3, bar 2 its "e"; other
                                                         * steps: OFF BEAT's) */
        out->gate = (uint8_t)(beat == 4u ? (0x42444844u >> (g->n % (8u * beat))) & 1u : in % off == (off + 1u) / 2u);
#endif
#endif
    else out->gate = (uint8_t)(!in || g->hit == GEN_CH_STEP || (g->hit == GEN_CH_BEAT && !(in % beat)));
    g->hold = (uint16_t)(g->hit == GEN_CH_HOLD ? len : g->hit == GEN_CH_BEAT ? (len - in < beat ? len - in : beat) : 0u);
    {                                                   /* (the strike's place, for MOVE WHEN) */
        uint32_t per = g->hit == GEN_CH_STEP ? 1u : g->hit == GEN_CH_BEAT ? beat :
                       (TESS_CHOPS ? g->hit >= GEN_CH_OFF : g->hit == GEN_CH_OFF) ? off : len;
        uint32_t spb = clk->steps_per_bar ? clk->steps_per_bar : 16u;
        g->sk = (uint8_t)(g->n % spb / per);
        g->sn = (uint8_t)(spb / per);
        g->slast = (uint8_t)(in / per == (len - 1u) / per);
        g->bar = (uint8_t)(g->n / spb);
    }
    out->note = (uint8_t)deg;
#if TESS_CHOPS
#if TESS_GENRE2
    if (g->hit == GEN_CH_STAB)                          /* (the bar's first stab leads) */
        out->vel = (uint8_t)(beat == 4u && g->n % (4u * beat) == 2u ? 104u : 84u);
    else
#endif
    if (g->hit >= GEN_CH_DOUBLE)                   /* (the "and" leads; the chop's others softer) */
        out->vel = (uint8_t)(in % off == (off + 1u) / 2u ? 100u : g->hit == GEN_CH_DOUBLE ? 78u : 70u);
    else
#endif
    out->vel = (uint8_t)(in && !(g->hit == GEN_CH_OFF && in < off) ? 84u : 104u);
    out->cv = (int16_t)(deg * 32767u / 6u);
    g->n++;
}
/* Chord pad: at AMOUNT %, WALK changes one of its chords (never the first), another progression turns a chord on */
static void gen_chord_mutate(gen_chord_t *g, uint32_t amt, uint32_t *rnd)
{
    if (gen_rnd(rnd, 100u) >= amt) return;
    if (g->prog == GEN_CH_WALK) g->walk[1u + gen_rnd(rnd, GEN_CH_WALK_N - 1u)] = (uint8_t)gen_rnd(rnd, 7u);
    else g->rot = (uint8_t)((g->rot + 1u) & 7u);
}

/* ------------------------------------------------------------------ FORM sections --- */
static void gen_turing_save(const gen_turing_t *g, gen_sec_t *s) { s->reg = g->reg; }
static void gen_turing_load(gen_turing_t *g, const gen_sec_t *s) { g->reg = s->reg; }
static void gen_euclid_save(const gen_euclid_t *g, gen_sec_t *s) { s->p0 = g->pulses; s->p1 = g->rot; s->reg = g->pitch_seed; }
static void gen_euclid_load(gen_euclid_t *g, const gen_sec_t *s)
{
    g->pulses = s->p0;
    g->rot = s->p1;
    g->pitch_seed = (uint8_t)s->reg;
}
static void gen_markov_save(const gen_markov_t *g, gen_sec_t *s) { s->p0 = g->tension; }
static void gen_markov_load(gen_markov_t *g, const gen_sec_t *s) { g->tension = s->p0; }
static void gen_morph_save(const gen_morph_t *g, gen_sec_t *s) { s->reg = g->snap_a; s->p0 = g->morph_pos; }
static void gen_morph_load(gen_morph_t *g, const gen_sec_t *s) { g->snap_a = s->reg; g->morph_pos = s->p0; }
static void gen_grids_save(const gen_grids_t *g, gen_sec_t *s) { s->reg = (uint16_t)(g->x | g->y << 8); }
static void gen_grids_load(gen_grids_t *g, const gen_sec_t *s) { g->x = (uint8_t)s->reg; g->y = (uint8_t)(s->reg >> 8); }
static void gen_bounce_save(const gen_bounce_t *g, gen_sec_t *s) { s->p0 = g->angle; s->p1 = g->speed; s->reg = g->balls; }
static void gen_bounce_load(gen_bounce_t *g, const gen_sec_t *s)
{
    g->angle = s->p0 > 90u ? 90u : s->p0;
    g->speed = s->p1 < 1u ? 1u : s->p1 > 64u ? 64u : s->p1;
    g->balls = (uint8_t)(s->reg < 1u ? 1u : s->reg > GEN_BOUNCE_FALL ? GEN_BOUNCE_FALL : s->reg);
}
/* Awake: its lengths here; its 32 values in the section's phrase buffer (tessera.c tess_save_sec) */
static void gen_awake_save(const gen_awake_t *g, gen_sec_t *s) { s->p0 = g->len_a; s->p1 = g->len_b; }
static void gen_awake_load(gen_awake_t *g, const gen_sec_t *s)
{
    g->len_a = s->p0 < 1u ? 1u : s->p0 > 16u ? 16u : s->p0;
    g->len_b = s->p1 < 1u ? 1u : s->p1 > 16u ? 16u : s->p1;
}
static void gen_poly_save(const gen_poly_t *g, gen_sec_t *s)
{
    s->reg = (uint16_t)((g->pitch[0] & 15u) | (g->pitch[1] & 15u) << 4 | (g->pitch[2] & 15u) << 8 | (g->pitch[3] & 15u) << 12);
    s->p0 = (uint8_t)(g->span | (g->pitch[0] >> 4) << 4 | (g->pitch[1] >> 4) << 5 | (g->pitch[2] >> 4) << 6 |
                      (g->pitch[3] >> 4) << 7);
}
static void gen_poly_load(gen_poly_t *g, const gen_sec_t *s)
{
    for (uint32_t i = 0; i < 4u; i++) {
        uint32_t v = ((s->reg >> (i * 4u)) & 0xFu) | ((s->p0 >> (4u + i)) & 1u) << 4;
        g->pitch[i] = (uint8_t)(v > 20u ? 20u : v);
    }
    g->span = (s->p0 & 15u) >= 1u && (s->p0 & 15u) <= 3u ? s->p0 & 15u : 1u;
}
static void gen_quad_save(const gen_quad_t *g, gen_sec_t *s)
{
    s->reg = (uint16_t)((g->cell[0] & 31u) | (g->cell[1] & 31u) << 5 | (g->cell[2] & 31u) << 10);
    s->p0 = g->cell[3];
}
static void gen_quad_load(gen_quad_t *g, const gen_sec_t *s)
{
    for (uint32_t i = 0; i < 4u; i++) {
        uint32_t v = i < 3u ? (s->reg >> (i * 5u)) & 31u : s->p0;
        g->cell[i] = (uint8_t)(v > 21u ? 21u : v);
    }
}
/* Constellation: a section's sky, Y, SIZE and DENS (the loop carries on, caught over as it flies) */
static void gen_constel_save(const gen_constel_t *g, gen_sec_t *s)
{
    s->reg = g->sky;
    s->p0 = (uint8_t)((g->y & 15u) | (g->size & 7u) << 4);
    s->p1 = g->dens;
}
static void gen_constel_load(gen_constel_t *g, const gen_sec_t *s)
{
    g->sky = s->reg;
    g->y = (uint8_t)((s->p0 & 15u) < GEN_CS_ROWS ? s->p0 & 15u : GEN_CS_ROWS - 1u);
    g->size = (uint8_t)((s->p0 >> 4) & 7u);
    g->dens = s->p1 > 100u ? 100u : s->p1;
}
/* Chord pad: a section's progression, BARS, HIT, ROT and walk */
static void gen_chord_save(const gen_chord_t *g, gen_sec_t *s)
{
    s->reg = (uint16_t)((g->walk[0] & 7u) | (g->walk[1] & 7u) << 3 | (g->walk[2] & 7u) << 6 | (g->walk[3] & 7u) << 9 |
                        (g->rot & 7u) << 12);
    s->p0 = (uint8_t)((g->prog & 7u) | (g->bars & 3u) << 3 | ((TESS_CHOPS && g->hit == GEN_CH_STAB ? GEN_CH_BEAT : GEN_CH_SAVED(g->hit)) & 3u) << 5 |
                      GEN_CH_CHOP(g->hit) << 7);   /* (a chop: the 2 bits another firmware plays, bit 7 set; STAB a
                                                    * chop's BEAT, which no chop had) */
}
static void gen_chord_load(gen_chord_t *g, const gen_sec_t *s)
{
    uint32_t p = s->p0 & 7u, h = (s->p0 >> 5) & 3u;
    if (TESS_CHOPS && (s->p0 >> 7)) h = h == GEN_CH_OFF ? GEN_CH_DOUBLE : h == GEN_CH_STEP ? GEN_CH_BUBBLE :
                                        h == GEN_CH_BEAT ? (TESS_GENRE2 ? GEN_CH_STAB : GEN_CH_OFF) : h;   /* (a chop;
                                                         * STAB without the genre tools 8: OFFBEAT, as older firmware) */
    for (uint32_t i = 0; i < GEN_CH_WALK_N; i++) g->walk[i] = (uint8_t)(((s->reg >> (3u * i)) & 7u) % 7u);
    g->rot = (uint8_t)((s->reg >> 12) & 7u);
    g->prog = (uint8_t)(p < GEN_CH_PROGS ? p : GEN_CH_POP);
    g->bars = (uint8_t)((s->p0 >> 3) & 3u);
    g->hit = (uint8_t)(h < GEN_CH_HITS ? h : GEN_CH_HOLD);
}

/* ------------------------------------------------------------------ GRAVITY's pull (EVOLVE) --- */
/* A round of EVOLVE pulled home instead of changed (tessera.c tess_gv_round): h is the generator as it was last set by
 * hand. Each pull moves about as far as the generator's mutation would, but toward h and never past it */

/* v moved toward to by up to d (at least 1) */
static uint32_t gen_toward(uint32_t v, uint32_t to, uint32_t d)
{
    if (!d) d = 1;
    if (v < to) return to - v > d ? v + d : to;
    return v - to > d ? v - d : to;
}
/* of the bits set in d, one at random (0: none) */
static uint32_t gen_any_bit(uint32_t d, uint32_t *rnd)
{
    uint32_t n = 0, x, k;
    for (x = d; x; x &= x - 1u) n++;
    if (!n) return 0;
    for (k = gen_rnd(rnd, n); k--; ) d &= d - 1u;
    return d & (0u - d);
}
/* Turing: as many of the register's active bits as AMOUNT flips, each one that differs from home flipped back */
static void gen_turing_pull(gen_turing_t *g, const gen_turing_t *h, uint32_t amt, uint32_t *rnd)
{
    uint32_t len = g->len ? g->len : 16u, n = (amt * len + 99u) / 100u, b;
    uint32_t m = len >= 16u ? 0xFFFFu : (1u << len) - 1u;
    if (!n) n = 1;
    while (n-- && (b = gen_any_bit((g->reg ^ h->reg) & m, rnd)) != 0u) g->reg ^= (uint16_t)b;
}
/* Euclid: the rotation a step toward home's (the short way round), the pulses one toward home's (kept 1..STEPS-1), the
 * pitches home's again */
static void gen_euclid_pull(gen_euclid_t *g, const gen_euclid_t *h, uint32_t amt, uint32_t *rnd)
{
    uint32_t steps = g->steps ? g->steps : 16u, hi = steps > 1u ? steps - 1u : 1u, to = h->rot % steps;
    uint32_t up = (to + steps - g->rot % steps) % steps;
    (void)amt; (void)rnd;
    if (up) g->rot = (uint8_t)(up * 2u <= steps ? (g->rot + 1u) % steps : (g->rot + steps - 1u) % steps);
    g->pulses = (uint8_t)gen_toward(g->pulses, h->pulses < 1u ? 1u : h->pulses > hi ? hi : h->pulses, 1u);
    g->pitch_seed = h->pitch_seed;
}
/* Markov: the tension up to AMOUNT/2 toward home's */
static void gen_markov_pull(gen_markov_t *g, const gen_markov_t *h, uint32_t amt, uint32_t *rnd)
{
    (void)rnd;
    g->tension = (uint8_t)gen_toward(g->tension, h->tension, amt / 2u);
}
/* Morph: 1..3 of snapshot A's bits that differ from home's flipped back, the position up to AMOUNT/2 toward home's */
static void gen_morph_pull(gen_morph_t *g, const gen_morph_t *h, uint32_t amt, uint32_t *rnd)
{
    uint32_t n = 1u + amt / 34u, b;
    while (n-- && (b = gen_any_bit((uint32_t)(g->snap_a ^ h->snap_a), rnd)) != 0u) g->snap_a ^= (uint16_t)b;
    g->morph_pos = (uint8_t)gen_toward(g->morph_pos, h->morph_pos, amt / 2u);
}
/* Grids: the point toward home's, X and Y by up to AMOUNT/100 of a quarter of the map */
static void gen_grids_pull(gen_grids_t *g, const gen_grids_t *h, uint32_t amt, uint32_t *rnd)
{
    (void)rnd;
    g->x = (uint8_t)gen_toward(g->x, h->x, amt * 64u / 100u);
    g->y = (uint8_t)gen_toward(g->y, h->y, amt * 64u / 100u);
}
/* Bounce: the angle (FALL: the WIND) toward home's by up to AMOUNT/100 of 15 degrees, one at least */
static void gen_bounce_pull(gen_bounce_t *g, const gen_bounce_t *h, uint32_t amt, uint32_t *rnd)
{
    (void)rnd;
    g->angle = (uint8_t)gen_toward(g->angle, h->angle, amt * 15u / 100u + 1u);
}
/* Awake: as many of each loop's values as its mutation draws, each one that differs from home's put back */
static void gen_awake_pull_loop(uint8_t *v, const uint8_t *hv, uint32_t len, uint32_t n, uint32_t *rnd)
{
    while (n--) {
        uint32_t d = 0, i, b;
        for (i = 0; i < len; i++)
            if (((v[i >> 1] ^ hv[i >> 1]) >> ((i & 1u) * 4u)) & 0xFu) d |= 1u << i;
        if (!(b = gen_any_bit(d, rnd))) return;
        for (i = 0; !(b & 1u); b >>= 1) i++;
        gen_awake_put(v, i, (hv[i >> 1] >> ((i & 1u) * 4u)) & 0xFu);
    }
}
static void gen_awake_pull(gen_awake_t *g, const gen_awake_t *h, uint32_t amt, uint32_t *rnd)
{
    uint32_t la = g->len_a >= 1u && g->len_a <= 16u ? g->len_a : 16u, lb = g->len_b >= 1u && g->len_b <= 16u ? g->len_b : 16u;
    gen_awake_pull_loop(g->a, h->a, la, 1u + amt * la / 200u, rnd);
    gen_awake_pull_loop(g->b, h->b, lb, 1u + amt * lb / 200u, rnd);
}
/* Poly: each pitch a degree toward home's */
static void gen_poly_pull(gen_poly_t *g, const gen_poly_t *h, uint32_t amt, uint32_t *rnd)
{
    (void)amt; (void)rnd;
    for (uint32_t i = 0; i < 4u; i++) g->pitch[i] = (uint8_t)gen_toward(g->pitch[i], h->pitch[i], 1u);
}
/* Quad alone: each cell a degree toward home's; a rest where home has a note (or a note where it rests) home's */
static void gen_quad_pull(gen_quad_t *g, const gen_quad_t *h, uint32_t amt, uint32_t *rnd)
{
    (void)amt; (void)rnd;
    for (uint32_t i = 0; i < 4u; i++)
        g->cell[i] = (uint8_t)(!g->cell[i] || !h->cell[i] ? h->cell[i] : gen_toward(g->cell[i], h->cell[i], 1u));
}
/* Series: home's START again */
static void gen_series_pull(gen_series_t *g, const gen_series_t *h, uint32_t amt, uint32_t *rnd)
{
    (void)amt; (void)rnd;
    g->start = h->start;
}
#if GEN_CELLS
/* Cells: home's first row and RULE again, the row at the first */
static void gen_cells_pull(gen_cells_t *g, const gen_cells_t *h, uint32_t amt, uint32_t *rnd)
{
    (void)amt; (void)rnd;
    g->row0 = h->row0;
    g->rule = h->rule;
    g->row = g->row0;
    g->gen = 0;
}
#endif
#if GEN_GROW
/* Grow: home's plant, GEN, ANGLE, FLIP and AGE again, from the start */
static void gen_grow_pull(gen_grow_t *g, const gen_grow_t *h, uint32_t amt, uint32_t *rnd)
{
    (void)amt; (void)rnd;
    g->plant = h->plant, g->gens = h->gens, g->ang = h->ang, g->flip = h->flip, g->age = h->age;
    gen_grow_start(g);
}
#endif
/* Chord pad: WALK one of its chords that differs from home's put back; home's ROT again */
static void gen_chord_pull(gen_chord_t *g, const gen_chord_t *h, uint32_t amt, uint32_t *rnd)
{
    uint32_t d = 0, i, b;
    (void)amt;
    for (i = 1; i < GEN_CH_WALK_N; i++)
        if (g->walk[i] != h->walk[i]) d |= 1u << i;
    if ((b = gen_any_bit(d, rnd)) != 0u) {
        for (i = 0; !(b & 1u); b >>= 1) i++;
        g->walk[i] = h->walk[i];
    }
    g->rot = h->rot;
}
