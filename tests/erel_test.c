/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* ENTRIES' RELATE (entries.c et_rel, an 8-track build's; tessera.et_rel, project part TSP_EREL). On a demo, 4-bar
 * phrases, FORM ABAC: T2 SWAP T1 and T3 WITH T2. With ENTRIES at 0 (the rules move nothing): T2 is out from PLAY (T1
 * plays) and T3 with it; T1 muted by hand, both come in on the next phrase line (not before); T1 back, both out on
 * the next. With ENTRIES at 100 over a long play, mid-phrase, T2 is out exactly when T1 plays and T3 exactly with T2,
 * and T1 has gone out and come back. None set: no part saved; set, it saves and loads the same, and the record is
 * written to OUT for the 4-track build to read (tests/core_tracks.sh).
 *   erel_test DEMO.tsp OUT.tsp      exit 0: passed */
#include "../platform/core/core_unit.c"

#include <stdio.h>

#if CORE_TRACKS != 8
#error "erel_test.c: build with -DCORE_TRACKS=8"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)
static float l[256], r[256];
static uint32_t has_part(const uint8_t *rec, uint32_t len, uint32_t id)
{
    uint32_t pos = TSP_HEAD, n = rec[8] | (uint32_t)rec[9] << 8, i;
    for (i = 0; i < n && pos + 4u <= len; i++) {
        if (rec[pos] == id) return 1;
        pos += 4u + (rec[pos + 2u] | (uint32_t)rec[pos + 3u] << 8);
    }
    return 0;
}
static uint32_t out_now(void)
{
    uint8_t role[TESSERA_TRACKS];
    uint32_t warn;
    return tessera_entries_get(&warn, role);
}
static void to_bar(uint32_t b)                           /* played up to bar b's middle */
{
    while (bar_n < b || (bar_n == b && beat_n < 2u)) tess_core_render(l, r, 0, 256);
}

int main(int argc, char **argv)
{
    static uint8_t buf[TSP_MAX + 64], rec[TSP_MAX + 64];
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : 0;
    size_t n = f ? fread(buf, 1, sizeof buf, f) : 0;
    uint32_t len, o, bar = 0xFFFFFFFFu, looks = 0, bad2 = 0, bad3 = 0, t1out = 0, t1in = 0;
    if (f) fclose(f);
    tess_core_boot();
    if (!n || tess_core_load(buf, (uint32_t)n)) {
        printf("erel_test: %s did not load\n", argc > 1 ? argv[1] : "(no file)");
        return 1;
    }
    len = tess_core_save(rec, sizeof rec);
    CHECK(len && !has_part(rec, len, TSP_EREL), "no track related: no RELATE part saved");

    tessera.fc_form = 2;                               /* (ABAC: sections, for the rules) */
    tessera.fc_phrase = 0;                             /* (4 bars a phrase) */
    tessera.et_amount = 0;                             /* (the rules: nothing) */
    for (uint32_t k = 0; k < TESSERA_TRACKS; k++) trk[k].p[P_MUTE] = 0, tessera.et_role[k] = 0;
    memset(tessera.et_grid, 0, sizeof tessera.et_grid);
    memset(tessera.et_bars, 0, sizeof tessera.et_bars);
    memset(tessera.et_parts, 0, sizeof tessera.et_parts);
    tessera.et_rel[1] = 1;                             /* (T2 SWAP T1) */
    tessera.et_rel[2] = 1u + TESSERA_TRACKS + 1u;      /* (T3 WITH T2) */
    tess_core_transport(1);
    to_bar(1);
    o = out_now();
    CHECK(!(o & 1u) && (o >> 1 & 1u) && (o >> 2 & 1u), "PLAY: T1 plays, T2 (SWAP T1) out, T3 (WITH T2) out (out %02X)", o);
    trk[0].p[P_MUTE] = 1;                              /* (T1 muted by hand, mid-phrase) */
    to_bar(2);
    o = out_now();
    CHECK((o >> 1 & 1u) && (o >> 2 & 1u), "T1 muted: T2 and T3 wait for the phrase line (out %02X)", o);
    to_bar(5);
    o = out_now();
    CHECK(!(o >> 1 & 1u) && !(o >> 2 & 1u), "..on it they come in (out %02X)", o);
    trk[0].p[P_MUTE] = 0;
    to_bar(9);
    o = out_now();
    CHECK((o >> 1 & 1u) && (o >> 2 & 1u), "T1 back: on the next line T2 and T3 out again (out %02X)", o);
    tess_core_transport(0);
    for (uint32_t k = 0; k < 8u; k++) tess_core_render(l, r, 0, 256);   /* (stopped a moment) */

    tessera.et_amount = 100;                           /* (the rules move the rest; T1 among them) */
    tessera.et_dwell = 1;
    tess_core_transport(1);
    while (bar_n < 160u) {
        tess_core_render(l, r, 0, 256);
        if (bar_n == bar || bar_n % 4u != 2u) continue;   /* (mid-phrase: the line's changes done) */
        bar = bar_n;
        o = out_now();
        looks++;
        bad2 += ((o >> 1 & 1u) != 0) == ((o & 1u) != 0);   /* (T2 out exactly when T1 plays) */
        bad3 += ((o >> 2 & 1u) != 0) != ((o >> 1 & 1u) != 0);
        if (o & 1u) t1out++; else t1in++;
    }
    tess_core_transport(0);
    CHECK(looks && !bad2, "ENTRIES 100: T2 out exactly while T1 plays (%u of %u mid-phrase looks)", looks - bad2, looks);
    CHECK(looks && !bad3, "..T3 with T2 (%u of %u)", looks - bad3, looks);
    CHECK(t1out && t1in, "..and T1 went out and came back (out %u, in %u looks)", t1out, t1in);

    len = tess_core_save(rec, sizeof rec);
    CHECK(len && has_part(rec, len, TSP_EREL), "RELATE saved (part %u)", (unsigned)TSP_EREL);
    memset(tessera.et_rel, 0, sizeof tessera.et_rel);
    CHECK(!tess_core_load(rec, len) && tessera.et_rel[1] == 1u && tessera.et_rel[2] == 10u && !tessera.et_rel[0],
          "..and loads the same");
    if (argc > 2 && (f = fopen(argv[2], "wb"))) fwrite(rec, 1, len, f), fclose(f);
    printf(fails ? "erel_test: %d FAILED\n" : "erel_test: ok\n", fails);
    return fails != 0;
}
