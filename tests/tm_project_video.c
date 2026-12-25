/* SPDX-License-Identifier: GPL-3.0-only */
/* Any Tessera MIDI project (a .tsp, TSP1 as SAVE writes it or the editor's backup holds it) played from PLAY,
 * untouched, its screens as video frames: for a demo filmed on a device, the same piece drawn close up. The record
 * goes into slot A and loads as the device loads it (project_load), crow plugged in, MIDI out on; then PLAY, and
 * every 46 control blocks (1472 samples, 44100/1472 = 29.96 frames a second, as demo_projects.c's video) a frame.
 *   build/host/tm_project_video pages                      the pages this build has, a title a line
 *   build/host/tm_project_video new FILE.tsp               a new project as SAVE writes it (run_tests.sh's file)
 *   build/host/tm_project_video FILE.tsp SECS PAGE [TRACK] [LOG]
 *       PAGE: a page's title (LANDSCAPE, ENTRIES, PIECE, CHAIN ..), HOME (1-4), HOME58 (5-8), ALL (HOME's eight
 *       rows), GEN (the track's generator page); TRACK 1..8 the track selected (default: the project's own).
 *       TM_PV_COLOR=NAME (environment): MENU > COLOR's ink or colour set (YELLOW .. LILAC, MOSAIC, SUNSET ..)
 *       TM_PV_GROUND=LIGHT (environment): MENU > GROUND on LIGHT, that ink on paper (LANDSCAPE by day: a sun, no stars)
 *       stdout: the frames, 240 x 240 RGB24 each, one after another (tools/project_video.py makes the MP4s)
 *       LOG (a path, optional): what played, as CSV lines: "note,secs,midi,channel,note,velocity" for every
 *       note-on out, "crow,secs,"line"" for every line to crow but the outputs' level streams (.volts=),
 *       "form,secs,letter,out,warn,piece%,shape,energy,playing" when the CHAIN's section, the
 *       tracks ENTRIES takes out or the piece's place (to 1%) changes, checked every 10 ms
 * Built as Tessera MIDI by tests/run_tests.sh (tm_project_video), and by tools/project_video.py */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_project_video.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

#define PV_BLOCKS 46u                                   /* control blocks a frame: 1472 samples */

static FILE *pv_log;
static double pv_secs(uint32_t f) { return (double)f / FS; }
static void pv_midi(uint32_t f)                         /* the USB side: every note-on out, at its block */
{
    for (; mo_r != mo_w; mo_r++) {
        uint32_t e = midi_out_q[mo_r % MQ], st = e >> 8 & 0xFFu;
        if (pv_log && (st & 0xF0u) == 0x90u && e >> 24)
            fprintf(pv_log, "note,%.4f,midi,%u,%u,%u\n", pv_secs(f), (st & 15u) + 1u, e >> 16 & 0x7Fu, e >> 24);
    }
}
static char pv_line[256];
static uint32_t pv_ln;
static void pv_crow(uint32_t f)                         /* TIMER5's turns: crow's lines; a note's (ii, output) logged */
{
    uint8_t b[64];
    uint32_t n;
    while ((n = crow_take(b, sizeof b)) != 0)
        for (uint32_t i = 0; i < n; i++) {
            if (b[i] != '\n') { if (pv_ln + 1u < sizeof pv_line) pv_line[pv_ln++] = (char)b[i]; continue; }
            pv_line[pv_ln] = 0;
            if (pv_log && !strstr(pv_line, "].volts="))   /* (an output's level stream, an LFO's: not a note) */
                fprintf(pv_log, "crow,%.4f,\"%s\"\n", pv_secs(f), pv_line);
            pv_ln = 0;
        }
}
static void pv_form(uint32_t f)
{
    static int last_pos = -1, last_pc = -2, last_play = -1;
    static uint32_t last_out = ~0u, last_warn = ~0u;
    uint8_t seq[4], role[TESSERA_TRACKS];
    uint32_t pos = 0, left, warn = 0, out, x = 0, sl, k;
    uint32_t n = tessera_chain_get(seq, &pos, &left);
    int planned = tessera_piece_get(&x, &sl), pc = planned ? (int)(x * 100u >> 16) : -1;
    char letter = n ? (char)('A' + seq[pos % 4u]) : '-', outs[TESSERA_TRACKS + 1u], warns[TESSERA_TRACKS + 1u];
    out = tessera_entries_get(&warn, role);
    if ((int)pos == last_pos && out == last_out && warn == last_warn && pc == last_pc && song.playing == last_play) return;
    for (k = 0; k < TESSERA_TRACKS; k++) {
        outs[k] = out >> k & 1u ? (char)('1' + k) : '.';
        warns[k] = warn >> k & 1u ? (char)('1' + k) : '.';
    }
    outs[k] = warns[k] = 0;
    if (pv_log)
        fprintf(pv_log, "form,%.4f,%c,%s,%s,%d,%d,%d,%d\n", pv_secs(f), letter, outs, warns, pc,
                planned ? (int)tessera_piece_shape(x) : 0, (int)energy.e, song.playing ? 1 : 0);
    last_pos = (int)pos, last_out = out, last_warn = warn, last_pc = pc, last_play = song.playing;
}

static void pv_page(const char *page, int track)
{
    if (track > 0) track_select((uint32_t)track - 1u);
    if (!strcmp(page, "HOME") || !strcmp(page, "HOME58") || !strcmp(page, "ALL")) {
        go_home();
        if (track <= 0) track_select(!strcmp(page, "HOME58") ? 4u : 0u);
        tm_all = !strcmp(page, "ALL");
    } else if (!strcmp(page, "GEN")) {
        ui.home = 0; ui.page = (uint8_t)tm_gen_page(); page_entered();
    } else {
        uint32_t i;
        for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, page); i++)
            ;
        if (i >= NPAGES) { fprintf(stderr, "tm_project_video: no page %s (pages: the list)\n", page); exit(2); }
        ui.home = 0; ui.page = (uint8_t)i; page_entered();
    }
    ui.force = 1;
}

static uint8_t pv_raw[sizeof proj_wire_u.raw];
int main(int argc, char **argv)
{
    static uint8_t rgb[240u * 240u * 3u];
    static int32_t o[2u * CTL];
    uint32_t secs, f, frames, vb = 0, n, ms0;
    FILE *in;
    if (argc == 2 && !strcmp(argv[1], "pages")) {
        for (uint32_t i = 0; i < NPAGES; i++) printf("%s\n", PAGES[i].title);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "new")) {
        FILE *o = fopen(argv[2], "wb");
        ui_power_on();
        project_save(0);
        if (!o || !proj_bank_len[0] || fwrite(proj_bank_slot[0], 1, proj_bank_len[0], o) != proj_bank_len[0]) return 1;
        fclose(o);
        return 0;
    }
    if (argc < 4) { fprintf(stderr, "tm_project_video FILE.tsp SECS PAGE [TRACK] [LOG] | pages | new FILE.tsp\n"); return 2; }
    if (!(in = fopen(argv[1], "rb"))) { fprintf(stderr, "tm_project_video: cannot read %s\n", argv[1]); return 1; }
    n = (uint32_t)fread(pv_raw, 1, sizeof pv_raw, in);
    fclose(in);
    secs = (uint32_t)atoi(argv[2]);
    if (argc > 5 && !(pv_log = fopen(argv[5], "w"))) { fprintf(stderr, "tm_project_video: cannot write %s\n", argv[5]); return 1; }

    ui_power_on();                                      /* the device on, the record in slot A and loaded */
    if (getenv("TM_PV_COLOR")) {                        /* MENU > COLOR (a device setting, not the project's) */
        uint32_t i;
        for (i = 0; i < NPALETTES && !str_eq(UI_PALETTES[i].name, getenv("TM_PV_COLOR")); i++)
            ;
        if (i >= NPALETTES) { fprintf(stderr, "tm_project_video: no COLOR %s\n", getenv("TM_PV_COLOR")); return 2; }
        settings.palette = (uint8_t)i;
        palette_set(i);
    }
    if (getenv("TM_PV_GROUND")) {                       /* MENU > GROUND (a device setting too) */
        ux_ground = str_eq(getenv("TM_PV_GROUND"), "LIGHT");
        palette_set(settings.palette);
    }
    usb.config = 1;
    settings_midi_out = MIDI_OUT_ALL;
    uh_crow = 1;
    if (n == 0 || n >= sizeof pv_raw || !tsp_valid(pv_raw, n)) { fprintf(stderr, "tm_project_video: %s: not a project\n", argv[1]); return 1; }
    memcpy(proj_bank_slot[0], pv_raw, n);
    proj_bank_len[0] = n;
    project_load(0);
    for (uint32_t i = 0; i < 8u; i++) { frame(); }       /* (the load's messages drawn and gone with the frames below) */
    for (uint32_t b = 0; b < 64u; b++) { mix_block(o, CTL); mo_r = mo_w; while (crow_take(rgb, 64u)) ; }
    pv_page(argv[3], argc > 4 ? atoi(argv[4]) : 0);
    fm1_ms += 5000u;                                   /* (a message from the load gone) */
    ui.msg_t = 0;

    ms0 = fm1_ms;
    transport_req = 1;                                  /* PLAY */
    frames = secs * FS;
    for (f = 0; f < frames; f += CTL, vb++) {
        mix_block(o, CTL);
        pv_midi(f);
        pv_crow(f);
        if (f % 441u < CTL) pv_form(f);
        if (vb % PV_BLOCKS == 0) {
            fm1_ms = ms0 + f / (FS / 1000u);            /* (the UI's clock follows the music's) */
            host_ticks = fm1_ms * 1000u;
            ui_input();
            ui_draw();
            for (uint32_t i = 0; i < 240u * 240u; i++) {
                uint16_t c = (uint16_t)((host_screen[i] >> 8) | (host_screen[i] << 8));
                rgb[3u * i] = (uint8_t)((c >> 11) * 255u / 31u);
                rgb[3u * i + 1u] = (uint8_t)(((c >> 5) & 63u) * 255u / 63u);
                rgb[3u * i + 2u] = (uint8_t)((c & 31u) * 255u / 31u);
            }
            if (fwrite(rgb, 1, sizeof rgb, stdout) != sizeof rgb) return 1;
        }
    }
    if (pv_log) fclose(pv_log);
    fprintf(stderr, "tm_project_video: %s %s, %u s, %u frames\n", argv[1], argv[3], secs, (vb + PV_BLOCKS - 1u) / PV_BLOCKS);
    return 0;
}
