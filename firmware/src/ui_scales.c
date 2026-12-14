/* SPDX-License-Identifier: GPL-3.0-only */
/* SCL > SCALES as a screen of its own (docs/design: mock/r6_pages SCALES): the track and the page in a chip, the scales
 * in the family; the families down the left (KNOB 1), the family's scales down the right (KNOB 2; the one picked a card:
 * its name larger, its notes and period, a star when a favourite), where they are as a scrollbar; under them the
 * favourite's star and the keys: OCT- back, OCT+ done (both: SCL's list). The scale turned is the track's at once, as
 * before (scale_picker.c). Included by ui_draw.c */
#define SC_SIDE_W 74                                    /* the families: rows 19 px from y 28 */
#define SC_ROW 20                                       /* the scales: 20 px, the card 50, from y 24 */
#define SC_CARD 50

static void scales_back(void)                           /* OCT- / OCT+: SCL's list */
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "SCL"); i++)
        ;
    if (i < NPAGES) {
        ui.page = (uint8_t)i;
        page_entered();
    }
}
static void scales_name(char *b, uint32_t id, uint32_t n)   /* "53-tone equal division" -> "53-tone equal" */
{
    uint32_t l;
    str_cpy(b, scale_pick_title(id), n);
    l = str_len(b);
    if (l > 9u && str_eq(b + l - 9u, " division"))
        b[l - 9u] = 0;
}

static void scales_draw(void)
{
    uint32_t scale = scale_picker_selected(), total = scale_picker_count();
    uint32_t rank = scale_picker_rank(), r, fav = 0;
    for (r = 0; r < SCALE_TOTAL; r++)
        fav = (fav ^ (uint32_t)scale_favorite(r)) * 16777619u + r;
    for (r = 0; r < TUNE_SLOTS; r++)                    /* (and the tunings the editor sent) */
        fav = (fav ^ tune_micro[r].count ^ (uint32_t)tune_slot[r].name[0] << 8) * 16777619u + r;
    mo_scales(scale, total, rank, fav);
}
