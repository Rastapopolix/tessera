/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* TSP part TSP_XPID (CORE_XPID, core.h / project_tsp.c): a front end's own settings as (pid, value) pairs, built as
 * the Daisy builds the core (tests/tsp_cross.sh's daisy options, 8 tracks). A stand-in front end's hooks: its
 * settings save into the project and come back; a project without the part hands the front end none (its defaults);
 * a front end with nothing to save writes no part; negative values and the last pid survive; and a demo still loads
 * and saves (the rest of the record as without the hooks). Exit 0: passed.
 *   xpid_test DEMO.tsp */
#include "../platform/core/core_unit.c"

#if !CORE_XPID
#error "xpid_test.c: build with -DCORE_XPID=1"
#endif

static uint32_t nfail;
#define CHECK(c, ...) do { if (!(c)) { nfail++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static uint16_t fe_pid[8];                       /* the stand-in front end's settings */
static int16_t fe_val[8];
static uint32_t fe_n, loads, loaded_n;

static uint32_t fe_save(uint16_t *pid, int16_t *val, uint32_t max)
{
    uint32_t i;
    for (i = 0; i < fe_n && i < max; i++) pid[i] = fe_pid[i], val[i] = fe_val[i];
    return i;
}
static void fe_load(const uint16_t *pid, const int16_t *val, uint32_t n)
{
    uint32_t i;
    loads++;
    loaded_n = n;
    fe_n = 0;
    for (i = 0; i < n && i < 8u; i++) fe_pid[i] = pid[i], fe_val[i] = val[i], fe_n++;
}

static uint8_t demo[65536], a[65536], b[65536];

static int has_part(const uint8_t *r, uint32_t id)
{
    uint32_t pos = 12u, n = r[8] | (uint32_t)r[9] << 8, i;
    for (i = 0; i < n; i++) {
        if (r[pos] == id) return 1;
        pos += 4u + (r[pos + 2u] | (uint32_t)r[pos + 3u] << 8);
    }
    return 0;
}

int main(int argc, char **argv)
{
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : 0;
    uint32_t n, na, nb;
    if (!f) {
        fprintf(stderr, "usage: xpid_test DEMO.tsp\n");
        return 3;
    }
    n = (uint32_t)fread(demo, 1, sizeof demo, f);
    fclose(f);
    CHECK(TSP_HEAD == 12u, "the record's head is 12 bytes (has_part reads the table after it)");
    tess_core_boot();
    xpid_save_hook = fe_save;
    xpid_load_hook = fe_load;

    CHECK(tess_core_load(demo, n) == 0, "the demo loads");
    CHECK(loads == 1u && loaded_n == 0u, "a project without the part: the front end gets none (%u loads, %u pairs)",
          (unsigned)loads, (unsigned)loaded_n);

    na = tess_core_save(a, sizeof a);            /* nothing to save: no part */
    CHECK(na > 0 && !has_part(a, TSP_XPID), "nothing to save: no XPID part");

    fe_n = 3;
    fe_pid[0] = 0xE400u, fe_val[0] = 3;          /* (Andamento's voice stage, master bus, CV out) */
    fe_pid[1] = 0xE105u, fe_val[1] = -200;
    fe_pid[2] = 0xFFFFu, fe_val[2] = 32767;
    na = tess_core_save(a, sizeof a);
    CHECK(na > 0 && has_part(a, TSP_XPID), "the settings save as an XPID part");
    fe_n = 0;
    CHECK(tess_core_load(a, na) == 0, "the project loads back");
    CHECK(loaded_n == 3u && fe_pid[0] == 0xE400u && fe_val[0] == 3 && fe_pid[1] == 0xE105u && fe_val[1] == -200 &&
          fe_pid[2] == 0xFFFFu && fe_val[2] == 32767, "the settings come back (%u pairs)", (unsigned)loaded_n);

    nb = tess_core_save(b, sizeof b);            /* saved again: the same record (the part written once, afresh) */
    CHECK(nb == na && !memcmp(a, b, na), "saved again: the same record (%u, %u bytes)", (unsigned)na, (unsigned)nb);

    xpid_save_hook = 0;                          /* a build without the hooks: no part of its own */
    nb = tess_core_save(b, sizeof b);
    CHECK(!has_part(b, TSP_XPID), "no hook: no part written");

    if (nfail) {
        printf("xpid: %u failed\n", (unsigned)nfail);
        return 1;
    }
    printf("xpid %s: all checks passed\n", argv[1]);
    return 0;
}
