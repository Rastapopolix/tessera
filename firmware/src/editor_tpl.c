/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's device templates (tpl.c), command 77: the web editor lists, reads, sends and erases them. Request: op,
 * then its arguments; reply: op, rc, then its data. rc 0 done, 1 bad arguments (or an empty slot to GET), 2 the flash
 * write failed. A name is 0-ended: a template's 1..8 characters, a parameter's 1..6, as a track's name (space A..Z 0..9
 * - . _ / # +; a..z upper-cased). A pad is note (0 leave, 1..127), channel (0 leave, 1..16); a parameter is its name,
 * type (0 CC, 1 CC14, 2 NRPN), number high 7 bits, low 7 bits.
 *   op 0 list:  -                              -> slots, params max, pads, per slot: used, n, name
 *   op 1 get:   slot                           -> slot, n, name, TPL_PADS x pad, n x parameter, TPL_ROLES x role
 *   op 2 put:   slot, n, name, TPL_PADS x pad, n x parameter [, TPL_ROLES x role] -> slot (the transport stops: a
 *               flash write; a role is the control's index + 1, 0 none; an older editor sends none: no roles)
 *   op 3 erase: slot                           -> slot */
#if TESSERA_MIDI_ONLY
#define ED_TEMPLATE 77u
/* a 0-ended name of at most n characters at a[*at] -> s (n bytes, 0-padded): 1 read */
static int ed_tpl_str(const uint8_t *a, uint32_t na, uint32_t *at, char *s, uint32_t n)
{
    uint32_t i = 0;
    memset(s, 0, n);
    for (; *at < na && a[*at]; (*at)++)
        if (i < n) s[i++] = (char)a[*at];
        else return 0;
    return (*at)++ < na;
}
static int ed_tpl_put(const uint8_t *a, uint32_t na, tpl_t *t)   /* op 2's arguments -> *t: 1 good */
{
    uint32_t at = 3, i;
    memset(t, 0, sizeof *t);
    t->used = 1;
    t->n = na > 2u ? a[2] : 0u;
    if (na < 3u || t->n > TPL_PARAMS || !ed_tpl_str(a, na, &at, t->name, TPL_NAME) || at + 2u * TPL_PADS > na)
        return 0;
    for (i = 0; i < TPL_PADS; i++, at += 2u) {
        t->note[i] = a[at];
        t->ch[i] = a[at + 1u];
    }
    for (i = 0; i < t->n; i++, at += 3u)
        if (!ed_tpl_str(a, na, &at, t->p[i].name, TPL_PNAME) || at + 3u > na || a[at] > TPL_NRPN) return 0;
        else t->p[i].msg = (uint16_t)(a[at] << 14 | a[at + 1u] << 7 | a[at + 2u]);
    if (at + TPL_ROLES == na)                       /* (the roles: an editor that knows them) */
        for (i = 0; i < TPL_ROLES; i++) t->role[i] = a[at++];
    return at == na && tpl_ok(t);
}
static int ed_tpl_handle(uint32_t cmd, const uint8_t *a, uint32_t na)
{
    uint32_t op = na ? a[0] : 127u, k = na > 1u ? a[1] : 127u, rc = 0, i;
    if (cmd != ED_TEMPLATE) return 0;
    tpl_buf_at = 0;                                  /* (tpl_buf is this command's now) */
    if (op == 0u) rc = na != 1u;
    else if (op == 1u) rc = na != 2u || tpl_get(k, &tpl_buf);
    else if (op == 3u) rc = na != 2u || k >= TPL_SLOTS;
    else if (op == 2u) rc = k >= TPL_SLOTS || !ed_tpl_put(a, na, &tpl_buf);
    else rc = 1;
    if (!rc && (op == 2u || op == 3u))
        rc = ed_flash_stop() ? 2u : (uint32_t)tpl_put(k, op == 2u ? &tpl_buf : 0);
    if (!rc && op >= 2u) {
        tpl_cache_read();                          /* (the tracks' TEMPLATE: new names, pads) */
        ui.force = 1;
    }
    ed_b(op); ed_b(rc);
    if (rc) return 1;
    if (op == 0u) {
        ed_b(TPL_SLOTS); ed_b(TPL_PARAMS); ed_b(TPL_PADS);
        for (k = 0; k < TPL_SLOTS; k++) {
            int got = !tpl_get(k, &tpl_buf);
            ed_b((uint32_t)got); ed_b(got ? tpl_buf.n : 0u); ed_str(got ? tpl_buf.name : "", TPL_NAME);
        }
        return 1;
    }
    ed_b(k);
    if (op == 1u) {
        ed_b(tpl_buf.n); ed_str(tpl_buf.name, TPL_NAME);
        for (i = 0; i < TPL_PADS; i++) { ed_b(tpl_buf.note[i]); ed_b(tpl_buf.ch[i]); }
        for (i = 0; i < tpl_buf.n; i++) {
            ed_str(tpl_buf.p[i].name, TPL_PNAME);
            ed_b(TPL_TYPE(tpl_buf.p[i].msg)); ed_b(TPL_NUM(tpl_buf.p[i].msg) >> 7); ed_b(TPL_NUM(tpl_buf.p[i].msg) & 127u);
        }
        for (i = 0; i < TPL_ROLES; i++) ed_b(tpl_buf.role[i]);
    }
    return 1;
}
#endif
