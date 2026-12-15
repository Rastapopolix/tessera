/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's ATLAS banks (gen.c): the packed copy (gen_atlas_packed.h, tools/gen_atlas_banks.py) unpacked by the
 * boot images' decoder (boot_lzma.h) is GEN_ATLAS_BANK byte for byte; a damaged copy is refused, not half used */
#include <stdio.h>
#include <string.h>
#include "boot_lzma.h"
#include "gen_atlas_packed.h"
#include "gen.h"                                        /* (GEN_AB_N) */
#include "gen_atlas_banks.h"
#include "gen_grids.h"                                    /* (GEN_GRIDS_NODE: packed after the banks) */

static uint8_t out[GEN_ATLAS_RAW];
static uint16_t probs[BOOT_LZMA_PROBS];

int main(void)
{
    static uint8_t bad[sizeof GEN_ATLAS_PACKED];
    int fails = 0, ok;
    ok = boot_lzma(out, GEN_ATLAS_RAW, GEN_ATLAS_PACKED, sizeof GEN_ATLAS_PACKED, probs);
    if (!ok || GEN_ATLAS_RAW != sizeof GEN_ATLAS_BANK + sizeof GEN_GRIDS_NODE || memcmp(out, GEN_ATLAS_BANK, sizeof GEN_ATLAS_BANK) ||
        memcmp(out + sizeof GEN_ATLAS_BANK, GEN_GRIDS_NODE, sizeof GEN_GRIDS_NODE)) fails++;
    printf("%s unpacked: %u B from %u, as GEN_ATLAS_BANK and GEN_GRIDS_NODE\n", fails ? "FAIL" : "ok  ", (unsigned)GEN_ATLAS_RAW,
           (unsigned)sizeof GEN_ATLAS_PACKED);
    memcpy(bad, GEN_ATLAS_PACKED, sizeof bad);
    bad[sizeof bad / 2u] ^= 0x5Au;
    ok = boot_lzma(out, GEN_ATLAS_RAW, bad, sizeof bad, probs);
    printf("%s a damaged copy refused\n", ok ? "FAIL" : "ok  ");
    fails += ok;
    printf(fails ? "atlas pack test: %d FAILED\n" : "atlas pack test: ok\n", fails);
    return fails != 0;
}
