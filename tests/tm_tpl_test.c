/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's device templates (tpl.c) through the editor's command 77 (editor_tpl.c): INFO's tag 0x44, LIST, PUT,
 * GET, ERASE round trips, names fixed (upper case) or refused, ranges refused, a wrong length refused, the store kept
 * as it was by a refused PUT. A track's DEVICE (TX_TPL, FX > PROGRAM): its value and name, the drum pads into the lanes,
 * TSP_DTPL saved and read, a template sent again in another slot found by its name. The MODS CC map: tm_tpl_mods_test.
 * The flash object itself:
 * storage_midi_test. Build as Tessera MIDI. */
#define EDITOR_TEST_NO_MAIN
#include "editor_test.c"

static const uint8_t *args(uint32_t n) { return n > 5u ? host_wire + 5 : host_wire; }   /* after F0, header, cmd */
static uint32_t put_frame(uint8_t *f, uint32_t slot, const char *name, uint32_t n, uint32_t type, uint32_t num)
{
    uint32_t at = 0, i, j;
    f[at++] = 2; f[at++] = (uint8_t)slot; f[at++] = (uint8_t)n;
    for (j = 0; name[j]; j++) f[at++] = (uint8_t)name[j];
    f[at++] = 0;
    for (i = 0; i < TPL_PADS; i++) { f[at++] = (uint8_t)(36u + i); f[at++] = (uint8_t)(i < 8u ? 10u : i - 7u); }
    for (i = 0; i < n; i++) {
        const char *pn = i ? "cut" : "Cutoff";
        for (j = 0; pn[j]; j++) f[at++] = (uint8_t)pn[j];
        f[at++] = 0;
        f[at++] = (uint8_t)type; f[at++] = (uint8_t)((num + i) >> 7); f[at++] = (uint8_t)((num + i) & 127u);
    }
    return at;
}
/* the roles (TPL2): sent after the parameters, back from GET, checked against n, none from an older editor; a TPL1
 * record from older firmware read as TPL2 with no roles; tpl_role on a track */
#if TESS_BREATH
/* MAKE BED (tpl.c bed_put): the mods onto a track's gear, rewritten not piled up, DUB's KICK pump, read back, moved to a
 * track with a template (its CUTOFF and SEND; LEVEL none: CC 7), a user's own mod left alone, OFF, no free mod */
static uint32_t bed_count(uint32_t tr, uint32_t *lvl, uint32_t *cut, uint32_t *snd)
{
    uint32_t i, n = 0;
    *lvl = *cut = *snd = CORD_MAX;
    bed_aim(tr);
    for (i = 0; i < CORD_LIVE; i++)
        if (bed_mine(i, tr)) {
            n++;
            if (cord_cc_n14(i) == bed_to.n[BED_LVL]) *lvl = i;
            else if (cord_cc_n14(i) == bed_to.n[BED_CUT]) *cut = i;
            else *snd = i;
        }
    return n;
}
static int bed_tests(void)
{
    uint32_t l, c, sd, i, n;
    int bad = 0, ok;
    const cord_t *p;
    cord_clear();
    tessera.bre_len = 0;
    bed_tr = 1, bed_amt = 50, bed_dub = 0;
    n = bed_put(0);
    ok = n == 2u && bed_count(0, &l, &c, &sd) == 2u && l < CORD_MAX && c < CORD_MAX && sd == CORD_MAX;
    p = ok ? cord_get(l) : 0;
    ok = ok && p->src == CS_BREATH && p->dst == CD_CC && p->amount == 50 && p->offset == 50 && cord_cc_n14(l) == 7u &&
         cord_cc_n14(c) == 74u && cord_get(c)->amount == 25 && cord_get(c)->offset == 38 && tessera.bre_len == 3u;
    bad += check("bed: T1, no template: BREATH onto CC 7 (50..100 %) and CC 74 (38..63 %), no send; LEN to 16 bars", ok);
    bed_amt = 80;
    n = bed_put(1);
    ok = n == 2u && bed_count(0, &l, &c, &sd) == 2u && cord_get(l)->amount == 80 && cord_get(l)->offset == 20;
    bad += check("bed: Amount 80: written again, not piled up (two mods, CC 7 from 20 %)", ok);
    bed_dub = 1;
    n = bed_put(1);
    ok = n == 2u && bed_count(0, &l, &c, &sd) == 2u && cord_get(l)->src == CS_KICK && cord_get(l)->amount == -40 &&
         cord_get(l)->offset == 100 && cord_get(c)->amount == 60;
    bad += check("bed: DUB: KICK ducks CC 7 by 40 %, BREATH on CC 74 by 60 %", ok);
    bed_tr = 0, bed_dub = 0;
    bed_read();
    bad += check("bed: read back from the mods: T1, DUB", bed_tr == 1u && bed_dub == 1u);
    {                                                   /* (a user's own BREATH mod onto track 3's CC 20) */
        cord_t u = {0};
        u.src = CS_BREATH, u.dst = CD_CC, u.dst_trk = 2, u.amount = 30;
        for (i = 0; cord_get(i)->src || cord_get(i)->dst; i++) {}
        (void)cord_set(i, &u);
        cord_cc_set(i, 20u);
    }
    bed_dub = 0, bed_amt = 40, bed_tr = 3;
    n = bed_put(1);
    ok = n == 3u && bed_count(0, &l, &c, &sd) == 0u && bed_count(2, &l, &c, &sd) == 3u && cord_cc_n14(l) == 7u &&
         cord_cc_n14(c) == 14u && cord_cc_n14(sd) == 16u && cord_get(sd)->amount == 10;
    bad += check("bed: moved to T3 (SHRUTHI): T1's gone; LEVEL CC 7, its CUTOFF CC 14, its SEND CC 16 (0..10 %)", ok);
    bed_tr = 0;
    n = bed_put(3);
    for (ok = 1, i = 0, l = 0; i < CORD_LIVE; i++)
        if (cord_get(i)->src) l++, ok &= cord_get(i)->dst_trk == 2 && cord_cc_n14(i) == 20u;
    bad += check("bed: OFF: its mods gone, the user's own BREATH mod onto CC 20 kept", !n && l == 1u && ok);
    {                                                   /* (every mod in use: the bed writes nothing) */
        cord_t u = {0};
        u.src = CS_LFO, u.dst = CD_CC, u.amount = 10;
        for (i = 0; i < CORD_LIVE; i++)
            if (!cord_get(i)->src) (void)cord_set(i, &u);
        bed_tr = 2;
        bad += check("bed: no free mod: none written", bed_put(0) == 0u);
        bed_tr = 0;
    }
    cord_clear();
    return bad;
}
#endif
static int role_tests(uint8_t *f)
{
    uint8_t q[2], raw[sizeof(tpl_rec_t)];
    uint32_t n, m, k;
    const uint8_t *r;
    int bad = 0, ok;
    m = put_frame(f, 6, "Shruthi", 3, TPL_CC, 14);
    f[m++] = 1; f[m++] = 2; f[m++] = 0; f[m++] = 3; f[m++] = 0; f[m++] = 0;   /* CUTOFF, RESO, -, SEND, -, - */
    f[m++] = 3; f[m++] = 0; f[m++] = 0; f[m++] = 1;                         /* HOME 1 the SEND, HOME 4 the CUTOFF */
    n = request(ED_TEMPLATE, f, m);
    bad += check("roles: PUT with the ten roles (six jobs, four HOME knobs) after the parameters", n > 7u && args(n)[1] == 0u);
    q[0] = 1; q[1] = 6;
    n = request(ED_TEMPLATE, q, 2);
    r = args(n);
    ok = n > 7u && r[1] == 0u;
    {
        const uint8_t *e = r + n - 5u - 1u - TPL_ROLES;   /* (the reply's data ends with the roles, then F7) */
        ok &= e[0] == 1u && e[1] == 2u && e[2] == 0u && e[3] == 3u && e[4] == 0u && e[5] == 0u && e[6] == 3u && e[9] == 1u;
    }
    bad += check("roles: GET sends them back after the parameters", ok);
    m = put_frame(f, 6, "Shruthi", 3, TPL_CC, 14);
    for (k = 0; k < TPL_ROLES; k++) f[m++] = k == TPL_R_HOME2 ? 4 : 0;   /* (control 4 of 3) */
    bad += check("roles: a role past n refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 7, "Old ed", 2, TPL_CC, 20);
    bad += check("roles: an older editor's PUT (no roles) taken", args(request(ED_TEMPLATE, f, m))[1] == 0u);
    q[1] = 7;
    n = request(ED_TEMPLATE, q, 2);
    r = args(n);
    ok = n > 7u && r[1] == 0u;
    for (k = 0; ok && k < TPL_ROLES; k++) ok &= r[n - 5u - 1u - TPL_ROLES + k] == 0u;
    bad += check("roles: .. and it has none", ok);
    tpl_track_set(2, 7);                              /* SHRUTHI on track 3 */
    {
        const tpl_param_t *c = tpl_role(2, TPL_R_CUTOFF), *s = tpl_role(2, TPL_R_SEND);
        bad += check("roles: tpl_role finds the track's template's CUTOFF and SEND",
                     c && c->msg == (TPL_CC << 14 | 14u) && s && s->msg == (TPL_CC << 14 | 16u) &&
                         !tpl_role(2, TPL_R_LEVEL) && !tpl_role(2, TPL_ROLES) && !tpl_role(1, TPL_R_CUTOFF) &&
                         tpl_role(2, TPL_R_HOME1) == s && !tpl_role(2, TPL_R_HOME2));
    }
    bad += check("roles: ENTRIES FADE CC CUTOFF's CC: SHRUTHI's CC 14 on track 3, CC 74 with no template",
                 tpl_cut_cc(2) == 14u && tpl_cut_cc(1) == 74u);
    {                                                 /* HOME's knobs at their default take the template's */
        int16_t was = trk[2].p[P_HK1];
        ok = tmk_what(&trk[2], 0) == 16u && tmk_what(&trk[2], 1) == 15u && tmk_what(&trk[2], 2) == 73u &&
             tmk_what(&trk[2], 3) == 14u && tmk_what(&trk[1], 0) == 74u && tmk_what(&trk[1], 3) == 72u;
        trk[2].p[P_HK1] = 20;
        ok &= tmk_what(&trk[2], 0) == 20u;
        trk[2].p[P_HK1] = was;
        bad += check("roles: HOME's knobs: HOME1 the SEND (CC 16), 2 the RESO, 3 none (73), 4 HOME4; a knob set keeps "
                     "its own; a track with none: 74 .. 72", ok);
    }
    {                                                 /* (no roles: an EP-40-like template in slot 4: CC 12, the
                                                       * sustain pedal 64, CC 13, CC 1) */
        static const uint8_t cc[4] = {12, 64, 13, 1};
        uint32_t at;
        m = put_frame(f, 4, "EP40", 0, TPL_CC, 0);
        f[2] = 4;
        for (at = m, k = 0; k < 4u; k++) {
            f[at++] = 'X'; f[at++] = 0;
            f[at++] = TPL_CC; f[at++] = 0; f[at++] = cc[k];
        }
        bad += check("roles: a template with no roles taken (EP40)", args(request(ED_TEMPLATE, f, at))[1] == 0u);
    }
    tpl_track_set(2, 5);
    bad += check("roles: a template with no roles: HOME's knobs its controls in order (CC 12, 13, 1; the sustain pedal "
                 "skipped), the fourth 72", tmk_what(&trk[2], 0) == 12u && tmk_what(&trk[2], 1) == 13u &&
                 tmk_what(&trk[2], 2) == 1u && tmk_what(&trk[2], 3) == 72u);
    tpl_track_set(2, 7);
#if TESS_BREATH
    bad += bed_tests();
#endif
    tpl_track_set(2, 0);
    /* an older record: TPL1, 354 B a template: read as TPL2 with no roles, every slot in its place */
    memset(raw, 0xEE, sizeof raw);
    {
        uint32_t magic = TPL1_MAGIC;
        memcpy(raw, &magic, 4);
    }
    for (k = 0; k < TPL_SLOTS; k++) memset(raw + 4u + k * TPL1_SIZE, (int)(0x10u + k), TPL1_SIZE);
    ok = tpl_rec_fix(raw, (int)(4u + TPL_SLOTS * TPL1_SIZE));
    {
        const tpl_rec_t *rec = (const tpl_rec_t *)(const void *)raw;
        ok &= rec->magic == TPL_MAGIC;
        for (k = 0; ok && k < TPL_SLOTS; k++) {
            const uint8_t *t = raw + TPL_AT(k);
            ok &= t[0] == 0x10u + k && t[TPL1_SIZE - 1u] == 0x10u + k;
            for (uint32_t j = 0; j < TPL_ROLES; j++) ok &= t[TPL1_SIZE + j] == 0u;
        }
    }
    bad += check("roles: a TPL1 record upgraded in place, slots in TPL2's places, no roles", ok);
    bad += check("roles: a TPL2 record kept; a short one or another magic refused",
                 tpl_rec_fix(raw, (int)sizeof(tpl_rec_t)) && !tpl_rec_fix(raw, (int)sizeof(tpl_rec_t) - 1) &&
                     !tpl_rec_fix(raw, 3) && !tpl_rec_fix(raw, -1));
    return bad;
}
static uint32_t pack(void)
{
    project_capture(&proj_scratch);
    proj_wire_gen++;
    return tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
}
static int load(const uint8_t *raw, uint32_t len)
{
    if (!tsp_valid(raw, len)) return 1;
    if (project_restore_runtime(&proj_scratch)) return 1;
    tsp_restore(raw);
    return 0;
}
static const char *shown(int32_t v)                /* DEVICE's value as a knob shows it */
{
    static char val[12];
    const char *u;
    param_format(&TX_DESC[TX_TPL], v, val, &u);
    return val;
}
static int track_tests(uint8_t *f)
{
    static uint8_t rec[sizeof proj_wire_u.raw];
    uint8_t q[2];
    uint32_t m, len;
    int bad = 0;
    tessera_reset();
    bad += check("DEVICE: slot 0 RYTM, slot 1 empty; NONE, RYTM, -- shown",
                 !strcmp(shown(0), "NONE") && !strcmp(shown(1), "RYTM") && !strcmp(shown(2), "--") &&
                 tessera_param_get(2, TX_TPL) == 0);
    tessera.dl[2][3].note = 99; tessera.dl[2][0].ch = 5; tessera.dx[2][1].note = 7;
    tessera_param_set(2, TX_TPL, 1);
    bad += check("DEVICE RYTM on T3: its name kept, value 1",
                 !memcmp(tessera.tpl[2], "RYTM\0\0\0\0", 8) && tessera_param_get(2, TX_TPL) == 1 && !tessera.tpl[1][0]);
    bad += check("DEVICE RYTM: its pads into T3's lanes (NOTE 36.., CH 10) and X1..X4 (NOTE 44.., CH 1..4)",
                 tessera.dl[2][0].note == 36 && tessera.dl[2][3].note == 39 && tessera.dl[2][0].ch == 10 &&
                 tessera.dl[2][7].note == 43 && tessera.dx[2][0].note == 44 && tessera.dx[2][1].note == 45 &&
                 tessera.dx[2][3].ch == 4 && tessera.dl[1][0].note == 0);
    tessera_param_set(2, TX_TPL, 0);
    bad += check("DEVICE NONE: the name gone, the lanes kept", !tessera.tpl[2][0] && tessera_param_get(2, TX_TPL) == 0 &&
                 tessera.dl[2][0].note == 36);
    tessera_param_set(2, TX_TPL, 2);
    bad += check("DEVICE on an empty slot: no name, value 2 (the knob passes it)", !tessera.tpl[2][0] &&
                 tessera_param_get(2, TX_TPL) == 2);
    m = put_frame(f, 1, "ep 40", 0, TPL_CC, 0);
    f[9] = 0; f[10] = 0; f[11] = 60; f[12] = 0;  /* (pad 1: leave its note and channel; pad 2's note 60, channel kept) */
    bad += check("PUT EP 40 (no parameters) into slot 1", !args(request(ED_TEMPLATE, f, m))[1]);
    tessera.dl[4][0].note = 50; tessera.dl[4][0].ch = 3; tessera.dl[4][1].ch = 2;
    tessera_param_set(4, TX_TPL, 2);
    bad += check("a pad's 0 leaves the lane's NOTE / CH", tessera.dl[4][0].note == 50 && tessera.dl[4][0].ch == 3 &&
                 tessera.dl[4][1].note == 60 && tessera.dl[4][1].ch == 2 && tessera.dl[4][2].note == 38 &&
                 !memcmp(tessera.tpl[4], "EP 40", 6) && !strcmp(shown(2), "EP 40"));
    tessera_param_set(4, TX_TPL, 0);
    len = pack();
    bad += check("no track with a template: no TSP_DTPL saved", len && !load(proj_wire_u.raw, len) && !tsp_seen.at[TSP_DTPL]);
    tessera_param_set(2, TX_TPL, 1);
    tessera_param_set(7, TX_TPL, 2);
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.tpl, 0, sizeof tessera.tpl);
    bad += check("TSP_DTPL saved (64 B) and read: T3 RYTM, T8 EP 40",
                 !load(rec, len) && tsp_seen.len[TSP_DTPL] == 64u && tessera_param_get(2, TX_TPL) == 1 &&
                 tessera_param_get(7, TX_TPL) == 2 && tessera_param_get(0, TX_TPL) == 0);
    q[0] = 3; q[1] = 0;
    (void)request(ED_TEMPLATE, q, 2);
    bad += check("RYTM erased: T3 shows NONE, its name kept", tessera_param_get(2, TX_TPL) == 0 &&
                 !memcmp(tessera.tpl[2], "RYTM", 5));
    len = pack();
    bad += check("a template the device lacks: its name saved again", !load(proj_wire_u.raw, len) &&
                 !memcmp(tessera.tpl[2], "RYTM", 5) && tessera_param_get(2, TX_TPL) == 0);
    m = put_frame(f, 5, "Rytm", 2, TPL_CC, 74);
    (void)request(ED_TEMPLATE, f, m);
    bad += check("RYTM sent again into slot 5: T3 finds it by name (6)", tessera_param_get(2, TX_TPL) == 6);
    tessera_param_set(7, TX_TPL, 2);
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    {
        uint32_t sum;
        bad += check("(T8 EP 40 saved)", !load(rec, len) && tsp_seen.at[TSP_DTPL] && !memcmp(tessera.tpl[7], "EP 40", 6));
        memcpy(rec + tsp_seen.at[TSP_DTPL] + 8u * 7u, "a~b", 4);
        sum = proj_hash(rec, len - 4u);
        memcpy(rec + len - 4u, &sum, 4);
    }
    bad += check("a saved name the device would not take: dropped", !load(rec, len) && !tessera.tpl[7][0] &&
                 !memcmp(tessera.tpl[2], "RYTM", 5));
    return bad;
}
int main(void)
{
    static uint8_t f[600];
    uint8_t q[2];
    uint32_t n, m, i, tagged = 0;
    const uint8_t *r;
    int bad = 0;
    reset();
    n = request(ED_INFO, 0, 0);
    for (i = 5; i + 4 < n; i++)
        if (host_wire[i] == 0x44u && host_wire[i + 1] == 2u && host_wire[i + 2] == TPL_SLOTS && host_wire[i + 3] == TPL_PARAMS &&
            host_wire[i + 4] == TPL_PADS && i + 5 < n && host_wire[i + 5] == TPL_ROLES) tagged = 1;
    bad += check("INFO carries tag 0x44 version 2: 8 slots, 40 parameters, 12 pads, 10 roles", tagged);
    q[0] = 0;
    n = request(ED_TEMPLATE, q, 1);
    r = args(n);
    bad += check("LIST of an empty store: 8 unused slots", n == 5u + 5u + 8u * 3u + 1u && r[0] == 0 && r[1] == 0 && r[2] == 8 &&
                                                         r[5] == 0 && r[6] == 0 && r[7] == 0);
    m = put_frame(f, 3, "Minilogue", 40, TPL_NRPN, 16300);
    n = request(ED_TEMPLATE, f, m);
    bad += check("PUT of a 9-letter name refused (rc 1)", n > 7u && args(n)[1] == 1u);
    m = put_frame(f, 3, "mlogue x", 40, TPL_NRPN, 16300);
    bad += check("PUT of a full template fits one SysEx frame (640 B)", m + 6u <= 640u);
    n = request(ED_TEMPLATE, f, m);
    r = args(n);
    bad += check("PUT of 40 NRPN parameters into slot 3", n > 7u && r[0] == 2 && r[1] == 0 && r[2] == 3);
    m = put_frame(f, 0, "Rytm", 2, TPL_CC, 74);
    n = request(ED_TEMPLATE, f, m);
    bad += check("PUT of 2 CCs into slot 0", n > 7u && args(n)[1] == 0);
    q[0] = 0;
    n = request(ED_TEMPLATE, q, 1);
    r = args(n);
    bad += check("LIST: slot 0 RYTM (2), slot 3 MLOGUE X (40)",
                 r[1] == 0 && r[5] == 1 && r[6] == 2 && !memcmp(r + 7, "RYTM", 5) &&
                 r[5 + 7 + 2 * 3] == 1 && r[5 + 7 + 2 * 3 + 1] == 40 && !memcmp(r + 5 + 7 + 2 * 3 + 2, "MLOGUE X", 9));
    q[0] = 1; q[1] = 3;
    n = request(ED_TEMPLATE, q, 2);
    r = args(n);
    {
        const uint8_t *p = r + 4 + 9 + 2 * TPL_PADS;   /* op rc slot n, "MLOGUE X\0", the pads */
        int ok = n > 7u && r[1] == 0 && r[2] == 3 && r[3] == 40 && !memcmp(r + 4, "MLOGUE X", 9) && r[13] == 36 &&
                 r[14] == 10 && r[13 + 2 * 11] == 47 && r[14 + 2 * 11] == 4;
        ok &= !memcmp(p, "CUTOFF", 7) && p[7] == TPL_NRPN && (p[8] << 7 | p[9]) == 16300;
        p += 10;
        ok &= !memcmp(p, "CUT", 4) && p[4] == TPL_NRPN && (p[5] << 7 | p[6]) == 16301;
        bad += check("GET slot 3: name, pads, parameters (upper-cased) as sent", ok);
    }
    m = put_frame(f, 1, "x", 1, TPL_CC, 128);
    bad += check("PUT of CC 128 refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "x", 1, TPL_CC14, 32);
    bad += check("PUT of CC14 32 refused (an MSB is 0..31)", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "x", 1, 3, 1);
    bad += check("PUT of type 3 refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "x", 41, TPL_CC, 1);
    bad += check("PUT of 41 parameters refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "a~b", 1, TPL_CC, 1);
    bad += check("PUT of a name with ~ refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 1, "x", 1, TPL_CC, 1);
    bad += check("PUT one byte short refused", args(request(ED_TEMPLATE, f, m - 1u))[1] == 1u);
    f[m] = 0;
    bad += check("PUT one byte long refused", args(request(ED_TEMPLATE, f, m + 1u))[1] == 1u);
    f[5u + 2u * 4u + 1u] = 17;                        /* pad 5's channel */
    bad += check("PUT of channel 17 refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    m = put_frame(f, 8, "x", 1, TPL_CC, 1);
    bad += check("PUT to slot 8 refused", args(request(ED_TEMPLATE, f, m))[1] == 1u);
    q[0] = 1; q[1] = 1;
    bad += check("refused PUTs stored nothing: GET slot 1 empty (rc 1)", args(request(ED_TEMPLATE, q, 2))[1] == 1u);
    q[0] = 3; q[1] = 3;
    n = request(ED_TEMPLATE, q, 2);
    bad += check("ERASE slot 3", n > 7u && args(n)[1] == 0 && args(n)[2] == 3);
    q[0] = 1;
    bad += check("GET slot 3 after ERASE: empty", args(request(ED_TEMPLATE, q, 2))[1] == 1u);
    q[1] = 0;
    n = request(ED_TEMPLATE, q, 2);
    bad += check("slot 0 kept", args(n)[1] == 0 && args(n)[3] == 2);
    q[0] = 9;
    bad += check("an unknown op: rc 1", args(request(ED_TEMPLATE, q, 2))[1] == 1u);
    bad += track_tests(f);
    bad += role_tests(f);
    printf("%s\n", bad ? "TM TEMPLATE TEST FAILED" : "tm template test passed");
    return bad != 0;
}
