/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's project storage (TESSERA_MIDI_ONLY, storage.c): twelve sectors a copy, the extra two from the sound's
 * idle storage. Each copy round-trips a full 46,048-byte record; no sector shared between copies or with an object
 * still in use (settings, MIDI LEARN); every sector inside the HAL's storage areas (hal/fm1_flash.h FL_STORE_OK), never
 * the app area or the OTA staging, its tail left erased (the update loader's scan); the first ten sectors of each copy
 * the standard build's (a record of ten sectors or fewer reads the same in both); the sound's objects never load and
 * a save of one (a restored backup) writes nothing. Built and run by tests/run_tests.sh. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define TESSERA_MIDI_ONLY 1
static uint8_t nor[0x100000];
static uint32_t writes;
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { writes++; memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    writes++;
    for (uint32_t i = 0; i < n; i++) nor[off + i] &= s[i];
    return 0;
}
#include "../firmware/src/storage.c"
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && (uint32_t)(n) <= (hi) - (uint32_t)(off))
#define FL_STORE_OK(off, n) (FL_IN(off, n, 0x93000u, 0x97000u) || FL_IN(off, n, 0x97000u, 0xE0000u) || \
                             FL_IN(off, n, 0xFC000u, 0xFF000u) || FL_IN(off, n, 0xE5000u, 0xFB000u))   /* (hal/fm1_flash.h) */
/* a VM as the official firmware leaves it: the magic, then 106 107 187 108 113 109 (Melodee's measurement); long: a
 * 120-byte record more, so the log no longer fits the copy -> the log's length */
static uint32_t vm_rec(uint8_t *p, uint32_t id, const uint8_t *d, uint32_t len)
{
    p[0] = (uint8_t)vm_crc16(d, len, 0);
    p[1] = (uint8_t)id;
    p[2] = (uint8_t)(id >> 8 | (len & 15u) << 4);
    p[3] = (uint8_t)(len >> 4);
    memcpy(p + 4, d, len);
    return 4u + len;
}
static uint32_t vm_build(uint8_t *vm, int long_log)
{
    static const uint16_t ids[7] = {106, 107, 187, 108, 113, 109, 200};
    static const uint8_t lens[7] = {2, 7, 68, 20, 10, 5, 120};
    uint8_t d[128];
    uint32_t n = 4, r, i, c;
    memset(vm, 0xFF, ST_SECTOR);
    vm[0] = 0x55, vm[1] = 0xAA, vm[2] = 0xAA, vm[3] = 0x55;
    for (r = 0; r < (long_log ? 7u : 6u); r++) {
        for (i = 0; i < lens[r]; i++) d[i] = (uint8_t)(r * 31u + i * 7u + 3u);
        if (ids[r] == 187) {                         /* (its own CRC, little-endian at 64, then 00 00) */
            c = vm_crc16(d, 64, 0);
            d[64] = (uint8_t)c, d[65] = (uint8_t)(c >> 8), d[66] = d[67] = 0;
        }
        n += vm_rec(vm + n, ids[r], d, lens[r]);
    }
    return n;
}
static int check(const char *what, int ok)
{
    printf("%-64s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}
int main(void)
{
    static uint8_t payload[ST_PROJ_MAX], got[ST_PROJ_MAX];
    static int16_t owner[0x100000 / ST_SECTOR];
    /* the standard build's first ten sectors of each copy (storage.c's other ST_PROJ_RUN) */
    static const uint32_t STD[8][2][2] = {{{0xA0000u, 10}}, {{0xAA000u, 10}}, {{0xB4000u, 10}}, {{0xBE000u, 10}},
                                          {{0xC8000u, 10}}, {{0xEA000u, 10}}, {{0x93000u, 10}}, {{0xD2000u, 6}, {0xF4000u, 4}}};
    int bad = 0, ok = 1, inside = 1, tails = 1, clash = 0, same = 1;
    uint32_t i, k, copy, o;
    for (i = 0; i < sizeof owner / sizeof owner[0]; i++) owner[i] = -1;
    for (i = 0; i < sizeof payload; i++) payload[i] = (uint8_t)(i * 37u + 11u);
    memset(nor, 0xFF, sizeof nor);
    bad += check("a project copy holds 46,048 B (twelve sectors)", ST_PROJ_SECTORS == 12u && st_capacity(OBJ_PROJ0) == 46048u);
    for (k = 0; k < 4u; k++)
        for (copy = 0; copy < 2u; copy++) {
            ok &= st_save(OBJ_PROJ0 + k, payload, sizeof payload) == 0;
            ok &= st_load(OBJ_PROJ0 + k, got, sizeof got) == (int)sizeof got && !memcmp(got, payload, sizeof got);
            for (i = 0; i < ST_PROJ_SECTORS; i++) {
                uint32_t sec = st_proj_sector(OBJ_PROJ0 + k, copy, i), c = k * 2u + copy, std;
                inside &= FL_STORE_OK(sec, ST_SECTOR) && !(sec < 0xE5000u && sec + ST_SECTOR > 0xE0000u) && sec >= 0x93000u &&
                          sec < 0xFC000u;
                for (uint32_t j = ST_SECTOR - ST_TAIL; j < ST_SECTOR; j++) tails &= nor[sec + j] == 0xFFu;
                clash += owner[sec / ST_SECTOR] >= 0;
                owner[sec / ST_SECTOR] = (int16_t)c;
                if (i < 10u) {
                    std = i < STD[c][0][1] ? STD[c][0][0] + i * ST_SECTOR : STD[c][1][0] + (i - STD[c][0][1]) * ST_SECTOR;
                    same &= sec == std;
                }
            }
        }
    bad += check("four slots, both copies, a full record round trip each", ok);
    bad += check("every sector inside the storage areas (no app area, OTA, settings)", inside);
    bad += check("every sector's last 256 B erased (update records)", tails);
    bad += check("no sector in two project copies", !clash);
    bad += check("the first ten sectors of each copy are the standard build's", same);
    for (o = 0; o < 2u; o++) {                         /* settings, MIDI LEARN: still in use, their sectors their own */
        uint32_t obj = o ? OBJ_LEARN : OBJ_SETTINGS;
        for (copy = 0; copy < 2u; copy++) clash += owner[st_sector(obj, copy) / ST_SECTOR] >= 0;
    }
    bad += check("settings and MIDI LEARN keep their own sectors", !clash);
    ok = 1;
    for (o = 0; o < OBJ_COUNT; o++)
        if (st_gone(o)) {
            uint32_t w = writes;
            ok &= st_save(o, payload, 64u) == 0 && writes == w && st_load(o, got, sizeof got) < 0 && !st_exists(o);
        }
    bad += check("the sound's objects: a save writes nothing, nothing loads", ok);
    ok = st_load(OBJ_PROJ0, got, sizeof got) == (int)sizeof got && !memcmp(got, payload, sizeof got);
    bad += check("the projects untouched by those saves", ok);
    /* the device templates (OBJ_TPL, tpl.c): one sector, idle in this build, rewritten in place */
    {
        uint32_t sec = st_sector(OBJ_TPL, 0), cap = st_capacity(OBJ_TPL), sz = 2884u, w;
        for (copy = 0; copy < 2u; copy++) clash += owner[sec / ST_SECTOR] >= 0 || st_sector(OBJ_TPL, copy) != sec;
        bad += check("templates: 0xFA000, one sector for both copies, no project's", sec == 0xFA000u && !clash);
        bad += check("templates: inside the storage areas, not settings or OTA", FL_STORE_OK(sec, ST_SECTOR) && !st_gone(OBJ_TPL));
        bad += check("templates: room for the record (8 x 360 B + magic: TPL2)", cap >= sz);
        ok = 1;
        for (k = 0; k < 5u; k++) {                    /* saves alternate the header's copy in the same sector */
            for (i = 0; i < sz; i++) payload[i] = (uint8_t)(i * 13u + k);
            w = writes;
            ok &= st_save(OBJ_TPL, payload, sz) == 0 && writes > w;
            ok &= st_load(OBJ_TPL, got, sizeof got) == (int)sz && !memcmp(got, payload, sz);
            ok &= st_load_at(OBJ_TPL, 4u + 360u * 3u, got, 360u) == 0 && !memcmp(got, payload + 4u + 360u * 3u, 360u);
        }
        ok &= st_load_at(OBJ_TPL, sz - 4u, got, 8u) != 0;   /* (past the record) */
        for (i = ST_SECTOR - ST_TAIL; i < ST_SECTOR; i++) ok &= nor[sec + i] == 0xFFu;
        bad += check("templates: five saves round trip, a slot read alone, tail erased", ok);
        nor[sec + 32u + 100u] ^= 0x55u;             /* a broken body: nothing read */
        bad += check("templates: a broken record reads as none", st_load_at(OBJ_TPL, 0, got, 4u) != 0);
        for (i = 0; i < sizeof payload; i++) payload[i] = (uint8_t)(i * 37u + 11u);
        ok = st_load(OBJ_PROJ0 + 3u, got, sizeof got) == (int)sizeof got && !memcmp(got, payload, sizeof got);
        bad += check("templates: the projects untouched", ok);
    }
    /* the official firmware's VM (radio calibration) at 0xE8000: kept with the settings, put back for the official
     * firmware; a short project in slot C / D leaves 0xE7000..0xE9FFF alone */
    {
        static uint8_t vm[ST_SECTOR], set[604];
        uint32_t n, at[4], w, vlen, sz;
        int pass;
        for (pass = 0; pass < 2; pass++) {          /* 0: the log fits (kept whole); 1: a long log (the RF records) */
            memset(nor, 0xFF, sizeof nor);
            vlen = vm_build(vm, pass);
            memcpy(nor + 0xE8000u, vm, vlen);
            for (i = 0; i < sizeof set; i++) set[i] = (uint8_t)(i + pass);
            ok = vm_scan(0xE8000u, at) == vlen;
            ok &= st_save(OBJ_SETTINGS, set, sizeof set) == 0;
            st_vm_keep();
            n = vm_kept(0);                              /* (the first save: copy A) */
            ok &= n != 0 && (pass ? n == VM_KEEP_HDR + 117u : n == VM_KEEP_HDR + vlen);
            w = writes;
            st_vm_keep();
            ok &= writes == w;                           /* kept once */
            bad += check(pass ? "VM: a long log kept as its four RF records" : "VM: kept whole at boot (no erase)", ok);
            ok = st_save(OBJ_SETTINGS, set, sizeof set) == 0 && st_save(OBJ_SETTINGS, set, sizeof set) == 0;
            ok &= vm_kept(0) == n && vm_kept(1) == n && st_load(OBJ_SETTINGS, got, sizeof got) == (int)sizeof set &&
                  !memcmp(got, set, sizeof set);
            bad += check("VM: carried by settings saves, the settings intact", ok);
            sz = 3000u, ok = 1;                          /* short projects in slots C and D: the VM and BTIF untouched */
            for (k = 0; k < 4u; k++)
                ok &= st_save(OBJ_PROJ0 + 2u + k / 2u, payload, sz) == 0;
            for (i = 0xE7000u; i < 0xEA000u; i++)
                ok &= i - 0xE8000u < vlen ? nor[i] == vm[i - 0xE8000u] : nor[i] == 0xFFu;
            ok &= st_load(OBJ_PROJ0 + 2u, got, sizeof got) == (int)sz && !memcmp(got, payload, sz);
            bad += check("VM: short slot C / D projects leave 0xE7000..0xE9FFF alone", ok);
            w = writes;
            ok = st_vm_put() == 0 && writes == w;
            bad += check("VM: whole: nothing put back", ok);
            for (k = 0; k < 2u; k++)                     /* a long project in slot C (copy B over the VM) */
                ok &= st_save(OBJ_PROJ0 + 2u, payload, sizeof payload) == 0;
            ok &= vm_scan(0xE8000u, at) == 0 && st_load(OBJ_PROJ0 + 2u, got, sizeof got) == (int)sizeof got;
            ok &= st_save(OBJ_SETTINGS, set, sizeof set) == 0 && vm_kept(0) == n && vm_kept(1) == n;
            ok &= st_vm_put() == 0 && vm_scan(0xE8000u, at) != 0;
            if (!pass)
                ok &= !memcmp(nor + 0xE8000u, vm, vlen);
            for (i = 0xE8000u + (pass ? 117u : vlen); i < 0xE9000u; i++)
                ok &= nor[i] == 0xFFu;
            bad += check(pass ? "VM: the RF records put back, a whole VM" : "VM: put back byte for byte", ok);
            ok = st_load(OBJ_PROJ0 + 2u, got, sizeof got) == (int)sizeof got;   /* (slot C: its A copy) */
            bad += check("VM: slot C still loads after the put", ok);
        }
        memset(nor, 0xFF, sizeof nor);                  /* a unit whose VM is gone: nothing kept, nothing put */
        ok = st_save(OBJ_SETTINGS, set, sizeof set) == 0;
        w = writes;
        st_vm_keep();
        ok &= writes == w && st_vm_put() == 0 && writes == w && !vm_kept(0) && !vm_kept(1);
        vm_build(vm, 0);
        vm[4 + 4 + 2 + 4 + 3] ^= 1u;                    /* (107's data: its check fails, the log ends there) */
        memcpy(nor + 0xE8000u, vm, 140u);
        st_vm_keep();
        ok &= writes == w && !vm_kept(0);
        bad += check("VM: gone or broken: nothing kept, nothing written", ok);
        vm_build(vm, 0);
        memcpy(nor + 0xE8000u, vm, 140u);
        st_vm_keep();
        nor[st_sector(OBJ_SETTINGS, 0) + VM_KEEP_AT + 20u] ^= 0x10u;   /* a damaged copy: neither used nor carried */
        ok = !vm_kept(0) && st_save(OBJ_SETTINGS, set, sizeof set) == 0 && !vm_kept(1);
        bad += check("VM: a damaged copy is not carried", ok);
    }
    printf("storage_midi_test %s\n", bad ? "FAILED" : "passed");
    return !!bad;
}
