/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Melodee menu (HOME held): COLOR, HOLD (the layer threshold), LIGHTS (the keys' and buttons'
 * glow: ui_input.c ui_leds), NOTE LIGHTS (OFF, STEP or ALL: the keys a sequence plays lit; ui.c NLIGHT_SAVED),
 * OVERLOAD (BLINK or OFF: the header's four track dots filled a moment when the audio runs out of time; ui.c ovl_tick),
 * KNOB ACCEL (ui_input.c accel_by), TRACK KNOB (RIGHT: ALGORITHM picks the track, LEFT: PRESETS does; panel.c),
 * USB AUDIO (IN+OUT, IN, OUT or OFF; usb.c ua_off_set),
 * USB OUTPUT (what the FM-1 sends: the stereo mix or four track stems, both before MASTER; usb.c ua_tracks_set),
 * USB VOLUME (the computer's audio through the FM-1, 0..100 %, apart from MASTER; usb_audio_stream.c),
 * NOTES OUT (KEYS, ALL or OFF: the notes sent over USB MIDI; MIDI OUT until 3.3, renamed apart from GLO > MIDI OUT)
 * and CLOCK OUT (midi_out.c), MIDI CC IN (ON or OFF: CCs and
 * NRPNs that set parameters; midi_cc.c), MIDI SETUP (Tessera MIDI: the pages DEVICES .. CROW IN, FX's until tm12;
 * ui.c tm_setup_open), MIDI LEARN (a knob, then a CC; midi_learn.c, ui_learn.c), MUTES (GLO's
 * mute keys while playing: NOW, on the next BAR or PHRASE; entries.c mute_press), USB HOST (the USB-C port hosts a USB-MIDI device instead of talking to a
 * computer; not saved; usb_host.c), SIM CONTROL (the panel plays the web simulator only, while it mirrors the panel; not
 * saved; panel.c sim, ui_input.c sim_enter),
 * AUTOSAVE (automatic project saves after five seconds stopped and untouched),
 * CALIBRATION (the setup screen: HARDWARE CALIBRATION), ABOUT.
 * Inside a DAW (TESS_HOSTED: the plugin) the device's own rows are left out: KNOBS and LARGE VALUE (the mouse turns
 * the dials: DIAL, AUTO), SCREEN OFF (never), PANEL GAMMA, CLOCK OUT, the USB rows, SIM CONTROL and CALIBRATION.
 * PRESETS scrolls from ABOUT through all credits. ui.menu: 1 list, 2 information. */
/* ------------------------------------------------------------ menu --- */
#define MENU_HEAD 24                     /* the menu's own title strip (Stage and the pages: H_HEAD) */
/* the rows in groups (3.3): the screen, the controls, playing, MIDI, USB, then the tools and ABOUT (Tessera MIDI: its own
 * order below). MI_CLICK .. MI_ADD stay together (menu_value, menu_input take them as a range) */
#if TESSERA_MIDI_ONLY
/* Tessera MIDI (3.7.7): MIDI first, then playing, the controls, the screen, and the device (USB, BATTERY, the tools,
 * ABOUT). NOTE PREVIEW, NOTES OUT, CLOCK OUT and MIDI CC IN have no rows (MIDI SETUP > CLOCK has them): after MI_COUNT */
enum { MI_SETUP,
#if MELODEE_USB_HOST
       MI_USB_HOST, MI_HOST_ASK,
#endif
       MI_MIDI_LEARN,
       MI_MUTES, MI_CLICK, MI_CLICK_LEVEL, MI_COUNTIN, MI_ADD, MI_AUTOSAVE,
       MI_TRACK_KNOB, MI_MASTER, MI_HOLD, MI_ACCEL,
       MI_COLOR,
#if MELODEE_LOOK
       MI_GROUND,
#if !TESS_HOSTED
       MI_KNOBS, MI_LARGE,
#endif
       MI_TEXT, MI_IDLE,
#endif
       MI_LIGHTS, MI_NLIGHT,
#if !TESS_HOSTED
       MI_SCREEN,
       MI_GAMMA,
#endif
#if MELODEE_USB_AUDIO && !TESS_HOSTED
       MI_USB, MI_USB_VOLUME,
#endif
#if TESS_HAS_BATTERY
       MI_BATTERY,
#endif
#if MELODEE_VOICE_BUDGET
       MI_OVERLOAD,
#endif
#if !TESS_HOSTED
       MI_SIM,
       MI_PANEL,
#endif
       MI_ABOUT, MI_BACK,
       MI_COUNT,
       MI_PREVIEW, MI_MIDI_OUT, MI_CLOCK_OUT, MI_CC_IN   /* (no rows: never selected) */
};
#else
enum { MI_COLOR,
#if MELODEE_LOOK
       MI_GROUND,
#if !TESS_HOSTED
       MI_KNOBS, MI_LARGE,
#endif
       MI_TEXT, MI_IDLE,
#endif
       MI_LIGHTS, MI_NLIGHT,
#if !TESS_HOSTED
       MI_SCREEN,
#endif
#if TESS_HAS_BATTERY
       MI_BATTERY,
#endif
#if MELODEE_VOICE_BUDGET
       MI_OVERLOAD,
#endif
#if !TESS_HOSTED
       MI_GAMMA,
#endif
       MI_HOLD, MI_ACCEL, MI_TRACK_KNOB,
       MI_MUTES, MI_CLICK, MI_CLICK_LEVEL, MI_COUNTIN, MI_PREVIEW, MI_ADD, MI_AUTOSAVE,
       MI_MIDI_OUT,
#if !TESS_HOSTED
       MI_CLOCK_OUT,
#endif
       MI_CC_IN,
       MI_MIDI_LEARN,
#if MELODEE_USB_AUDIO && !TESS_HOSTED
       MI_USB,
       MI_USB_INPUT,
       MI_USB_VOLUME,
#endif
#if MELODEE_USB_HOST
       MI_USB_HOST,
#endif
#if !TESS_HOSTED
       MI_SIM,
       MI_PANEL,
#endif
       MI_ABOUT, MI_BACK,
       MI_COUNT
};
#endif
static const char *const GAMMA_NAME[GAMMA_N] = {"G2.2", "G1.8", "G2.5", "G1.0", "TUNED", "TUNED+VCOM"};   /* (lcd.c) */
#if TESSERA_MIDI_ONLY
static const char *const MI_NAME[MI_COUNT] = {"MIDI SETUP",
#if MELODEE_USB_HOST
                                              "USB HOST", "HOST ASK",
#endif
                                              "MIDI LEARN",
                                              "MUTES", "AUDIO CLICK", "CLICK LEVEL", "COUNT-IN", "CHORD ENTRY", "AUTOSAVE",
                                              "TRACK KNOB", "MASTER KNOB", "HOLD", "KNOB ACCEL",
                                              "COLOR",
#if MELODEE_LOOK
                                              "GROUND",
#if !TESS_HOSTED
                                              "KNOBS", "LARGE VALUE",
#endif
                                              "TEXT", "IDLE",
#endif
                                              "LIGHTS", "NOTE LIGHTS",
#if !TESS_HOSTED
                                              "SCREEN OFF",
                                              "PANEL GAMMA",
#endif
#if MELODEE_USB_AUDIO && !TESS_HOSTED
                                              "USB AUDIO", "USB VOLUME",
#endif
#if TESS_HAS_BATTERY
                                              "BATTERY",
#endif
#if MELODEE_VOICE_BUDGET
                                              "OVERLOAD",
#endif
#if !TESS_HOSTED
                                              "SIM CONTROL",
                                              "CALIBRATION",
#endif
                                              "ABOUT", "BACK"};
#else
static const char *const MI_NAME[MI_COUNT] = {"COLOR",
#if MELODEE_LOOK
                                              "GROUND",
#if !TESS_HOSTED
                                              "KNOBS", "LARGE VALUE",
#endif
                                              "TEXT", "IDLE",
#endif
                                              "LIGHTS", "NOTE LIGHTS",
#if !TESS_HOSTED
                                              "SCREEN OFF",
#endif
#if TESS_HAS_BATTERY
                                              "BATTERY",
#endif
#if MELODEE_VOICE_BUDGET
                                              "OVERLOAD",
#endif
#if !TESS_HOSTED
                                              "PANEL GAMMA",
#endif
                                              "HOLD", "KNOB ACCEL", "TRACK KNOB",
                                              "MUTES", "AUDIO CLICK", "CLICK LEVEL", "COUNT-IN", "NOTE PREVIEW", "CHORD ENTRY",
                                              "AUTOSAVE",
                                              "NOTES OUT",
#if !TESS_HOSTED
                                              "CLOCK OUT",
#endif
                                              "MIDI CC IN",
                                              "MIDI LEARN",
#if MELODEE_USB_AUDIO && !TESS_HOSTED
                                              "USB AUDIO",
                                              "USB OUTPUT",
                                              "USB VOLUME",
#endif
#if MELODEE_USB_HOST
                                              "USB HOST",
#endif
#if !TESS_HOSTED
                                              "SIM CONTROL",
                                              "CALIBRATION",
#endif
                                              "ABOUT", "BACK"};
#endif
_Static_assert(MI_ADD - MI_CLICK == (TESSERA_MIDI_ONLY ? 3 : 4), "MI_CLICK .. MI_ADD in a row");
#if MELODEE_USB_HOST
static uint8_t settings_host_no;   /* MENU > HOST ASK OFF (Tessera MIDI): no USB HOST? at start (settings_persist.c) */
#endif
static uint8_t menu_cols;   /* Mono: the COLOR sheet open (KNOB 2 or OCT+ on COLOR; KNOB 1 off it, OCT- or closing folds it:
                             * HOME held shows the list first, beta3 Theo) */
#if MELODEE_USB_AUDIO && !TESS_HOSTED
/* USB AUDIO's four settings, named from the FM-1's side (#494): IN+OUT, IN (the computer plays into the FM-1, so
 * recording is off: UA_OFF_REC), OUT (the FM-1 records into the computer: UA_OFF_PLAY), OFF. The bits are what the
 * settings keep, unchanged since 1.3: the two middle settings swap places, so each saved choice still does the same. */
static uint32_t mi_usb_swap(uint32_t v) { return v == 1u || v == 2u ? v ^ 3u : v; }
/* Tessera MIDI: USB AUDIO is ON (the computer plays through the FM-1) or OFF; no recording device, nor USB OUTPUT:
 * the FM-1 makes no sound of its own, and its click is added after the copy the computer gets (audio.c) */
#endif

static void hexs(char *b, uint32_t v)                /* v as 8 hex digits (the crash screen, ABOUT) */
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}
/* where a crash was, as the crash screen and ABOUT say it: "IN AUDIO, 812 S IN" or "UI MODS 7, 812 S IN" (the page
 * and the main loop's breadcrumb, main.c / ui_draw.c melodee_dbg.stage: 1 input, 2..6 drawing, 7 a popup, 9 done) */
static void crash_where(char *b, uint32_t audio, uint32_t stage, uint32_t page, uint32_t ms)
{
    char n[12];
    if (audio)
        str_cpy(b, "IN AUDIO", 9);
    else {
        str_cpy(b, "UI ", 4);
        str_cpy(b + 3, page < NPAGES ? PAGES[page].title : "?", 12);
        str_cpy(b + str_len(b), " ", 2);
        fmt_int(n, (int32_t)(stage & 15u));
        str_cpy(b + str_len(b), n, 3);
    }
    str_cpy(b + str_len(b), ", ", 3);
    fmt_int(n, (int32_t)(ms / 1000u > 99999u ? 99999u : ms / 1000u));
    str_cpy(b + str_len(b), n, 6);
    str_cpy(b + str_len(b), " S IN", 6);
}

/* https://github.com/Rastapopolix/tessera, QR version 3, correction M (segno; 38 bytes of M's 42).
 * One row per word, leftmost module in bit 0; the constant matrix needs no encoder or RAM. */
static const uint32_t ABOUT_QR[29] = {
    0x1FC26A7Fu, 0x10515D41u, 0x174C495Du, 0x1742295Du, 0x175D505Du, 0x10552E41u,
    0x1FD5557Fu, 0x00009F00u, 0x0E63E741u, 0x0DA8D501u, 0x0105806Fu, 0x022D5327u,
    0x10C9FFDEu, 0x19D79A3Cu, 0x07328FF3u, 0x1588551Bu, 0x06AB8CF1u, 0x1DC9B0ADu,
    0x130E82C7u, 0x0055B0B5u, 0x1DFA5AD1u, 0x0317CD00u, 0x075A8A7Fu, 0x19184841u,
    0x13F86C5Du, 0x163FFC5Du, 0x0FF9C05Du, 0x16C53641u, 0x05CA377Fu,
};

static void draw_about_qr(int32_t x, int32_t y)
{
    uint32_t row, col;
    cv_rect(x, y, 74, 74, UI_QR_LIGHT);             /* fixed light / dark, independent of the palette */
    for (row = 0; row < 29u; row++)
        for (col = 0; col < 29u; col++)
            if ((ABOUT_QR[row] >> col) & 1u)
                cv_rect(x + 8 + (int32_t)col * 2, y + 8 + (int32_t)row * 2, 2, 2, UI_QR_DARK);
}

/* All notices are in flash. Wrap at the font's actual width, without dropping URL
 * characters; the same layout computes the scroll limit and draws clipped bands.
 * Mixed case here (long text); S throughout, the title in L. */
#define MENU_DOC_H 216                                /* the document: screen rows 24..240 */
enum { MC_TEXT, MC_TITLE, MC_URL };
typedef struct { const char *text; uint8_t kind; } menu_credit_t;
static const menu_credit_t MENU_CREDITS[] = {
    {"TESSERA / THIS FIRMWARE", MC_TITLE},
    {"Tessera by Theo Dainis (Rastapopolix): the generators, engines and project format; a fork of Melodee / GPL-3.0", MC_TEXT},
    {"Thanks: Inputsignwave", MC_TEXT},
    {"A tessera is the small tile of a mosaic: short phrases set side by side into a larger form", MC_TEXT},
    {"https://github.com/Rastapopolix/tessera", MC_URL},
    {"", MC_TEXT},
    {"THANKS / TESTERS AND IDEAS", MC_TITLE},
    {"pavig-coder / u/paulvigo, for all the feedback", MC_TEXT},
    {"BobFromson, bambalaya, alxantdroid, resocut, Joao Duraes, tv-glotzer,", MC_TEXT},  /* Mono: ASCII only */
    {"il1893, fairplay, alexwlloyd, morgulbrut, nrittamurti, Charles Vestal (FM-1 Screen Reader),", MC_TEXT},
    {"u/dreaminganimal (a more consistent UI), jfworld (a calmer LANDSCAPE),", MC_TEXT},
    {"bitmap303 (the tagline: a pocket rabbit hole)", MC_TEXT},
    {"", MC_TEXT},
    {"MELODEE / ORIGINAL", MC_TITLE},                  /* Tessera is a modified Melodee */
    {"Kerem Kilic (keremimo), Ellic Studio / GPL-3.0", MC_TEXT},
    {"https://github.com/keremimo/melodee", MC_URL},
    {"", MC_TEXT},
    {"FELUCCA / UPSTREAM", MC_TITLE},                  /* Melodee is a modified Felucca */
    {"H\xFCgelton Instruments, Leo Kuroshita / GPL-3.0", MC_TEXT},
    {"https://github.com/hugelton/Felucca", MC_URL},
    {"", MC_TEXT},
    {"H\xFCgelton Instruments / OWN WORK", MC_TITLE},
    {"Leo Kuroshita", MC_TEXT},
#if !TESSERA_MIDI_ONLY                                 /* (Tessera MIDI: no sound, so none of the engines, patches or
                                                        * samples below are in its image; LICENSING.md lists them all) */
    {"CrispyZebra (PHASE waveforms), synthesized 808: GPL-3.0", MC_TEXT},
#endif
    {"https://github.com/hugelton", MC_URL},
    {"", MC_TEXT},
#if !TESSERA_MIDI_ONLY
    {"ZEN-1 AND FUMI-1 / FM6 PATCHES", MC_TITLE},
    {"aceyprime (ZEN-1), cartesive (FuMi-1): their own FM6 voices, SOFT PAD .. KUGO HARP / GPL-3.0", MC_TEXT},
    {"https://github.com/aceyprime/zen-1", MC_URL},
    {"https://github.com/cartesive/fumi-1", MC_URL},
    {"", MC_TEXT},
    {"KLATTSCH / VOICE REFERENCE", MC_TITLE},
    {"Tony Gies / MIT", MC_TEXT},
    {"https://github.com/tgies/klattsch", MC_URL},
    {"", MC_TEXT},
    {"DAISYSP / PHYS PORT", MC_TITLE},
    {"Electrosmith, Emilie Gillet", MC_TEXT},
    {"MIT", MC_TEXT},
    {"https://github.com/electro-smith/DaisySP", MC_URL},
    {"", MC_TEXT},
    {"DEXED + MSFA / FM6 PORT", MC_TITLE},
    {"Pascal Gauthier, Google Inc.", MC_TEXT},
    {"msfa: Apache-2.0, Dexed: GPL-3.0", MC_TEXT},
    {"https://github.com/asb2m10/dexed", MC_URL},
    {"", MC_TEXT},
#endif
#if MELODEE_SID || MELODEE_SID_KIT
    {"RESID / SID MODEL", MC_TITLE},
    {"Dag Lem / GPL-2.0-or-later", MC_TEXT},
    {"https://github.com/libsidplayfp/resid", MC_URL},
    {"", MC_TEXT},
#endif
#if MELODEE_PLAITS
    {"PLAITS / MACRO", MC_TITLE},
    {"Emilie Gillet / MIT", MC_TEXT},
    {"https://github.com/pichenettes/eurorack", MC_URL},
    {"", MC_TEXT},
#endif
    {"GRIDS / ATLAS DRUM MAP", MC_TITLE},              /* (its 25 patterns and their reading: gen_grids.h, gen.c) */
    {"Emilie Gillet / GPL-3.0", MC_TEXT},
    {"https://github.com/pichenettes/eurorack", MC_URL},
    {"", MC_TEXT},
#if !TESSERA_MIDI_ONLY
    {"RINGS / PHYS PORT", MC_TITLE},
    {"Emilie Gillet / MIT", MC_TEXT},
    {"https://github.com/pichenettes/eurorack", MC_URL},
    {"", MC_TEXT},
#endif
    {"CHAKRA PETCH / FONT", MC_TITLE},
    {"The Chakra Petch Project Authors", MC_TEXT},
    {"SIL Open Font License 1.1", MC_TEXT},
    {"https://github.com/m4rc1e/Chakra-Petch", MC_URL},
#if !TESSERA_MIDI_ONLY
    {"", MC_TEXT},
    {"VSCO-2 CE + VCSL / SAMPLES", MC_TITLE},
    {"Versilian Studios / CC0 1.0", MC_TEXT},
    {"https://github.com/sgossner/VSCO-2-CE", MC_URL},
    {"https://github.com/sgossner/VCSL", MC_URL},
    {"", MC_TEXT},
    {"VOICE / RESEARCH", MC_TITLE},
    {"Dennis H. Klatt (1980)", MC_TEXT},
    {"https://doi.org/10.1121/1.383940", MC_URL},
    {"Hillenbrand, Getty, Clark and Wheeler (1995)", MC_TEXT},
    {"https://doi.org/10.1121/1.411872", MC_URL},
#endif
};

#if MELODEE_LOOK
/* Mono: the 5 x 7 font, 19 characters a line (a word longer than that broken), 18 px apart as the detailed look's */
static int32_t menu_text(const char *s, int32_t y, uint16_t col, int draw)
{
    char a[128], line[24];                           /* the longest credit is 110 */
    const char *p = a;
    mo_ascii(a, s, sizeof a);
    while (*p) {
        uint32_t n = 0, take = 0;
        while (p[n] && n < 19u) {
            if (p[n] == ' ') take = n;
            n++;
        }
        if (!p[n] || !take) take = n;
        mo_cut(line, p, take);
        if (draw && y + 14 > 0 && y < MENU_DOC_H)
            mo_text(line, 3, y / 2, col == T_SEC ? MO_DIM : col);
        y += 18;
        p += take;
        while (*p == ' ') p++;
    }
    return y;
}
#else
static int32_t menu_text(const char *s, int32_t y, uint16_t col, int draw)
{
    while (*s) {
        char line[64];
        uint32_t n = 0, space = 0, take, prev = 0;
        int32_t pen = 0;                                 /* 1/16 px, as text_w adds it up */
        while (s[n] && n < sizeof line - 1u) {
            uint32_t c = (uint8_t)s[n];
            line[n] = s[n];
            line[n + 1u] = 0;
            pen += (prev ? kern(&AF_S, prev, c) : 0) + AF_S.g[glyph(&AF_S, c)].adv;
            prev = c;
            if ((pen + 8) >> 4 > 226)
                break;
            if (s[n] == ' ')
                space = n;
            n++;
        }
        take = s[n] && space ? space : n;
        if (!take) take = 1;                         /* progress even for an unusually wide glyph */
        line[take] = 0;
        if (draw && y + AF_S.h > 0 && y < MENU_DOC_H)
            cv_text(6, y, &AF_S, line, col);
        y += 18;
        s += take;
        while (*s == ' ') s++;
    }
    return y;
}
#endif

#ifdef FM1_IRQ_TARGET
static void space_report(uint32_t *flash, uint32_t *ram);   /* main.c */
#endif
static int32_t menu_document(int32_t y, int draw)
{
    uint32_t i;
#if MELODEE_LOOK                                        /* (Mono: the name twice the size, the QR code under the tempo) */
#ifdef TESS_EDITION
#define ABOUT_MIDI_H 34                                 /* (SYNTH or MIDI under the name, as on the splash) */
#else
#define ABOUT_MIDI_H 0
#endif
    if (draw) {
        char d[16];
        mo_text_s("TESSERA", 3, (y + 4) / 2, 2, MO_INK);
#ifdef TESS_EDITION
        mo_text_s(TESS_EDITION, 3, (y + 38) / 2, 2, MO_INK);
#endif
        mo_text("FOR THE FM-1", 3, (y + ABOUT_MIDI_H + 38) / 2, MO_INK);
        mo_text(TESS_VERSION_SHOWN, 3, (y + ABOUT_MIDI_H + 58) / 2, MO_INK);
        mo_ascii(d, __DATE__, sizeof d);
        mo_text(d, 3, (y + ABOUT_MIDI_H + 76) / 2, MO_DIM);
        draw_about_qr(158, y + 38);
    }
    y += 124 + ABOUT_MIDI_H;
    y = menu_text(TESSERA_MIDI_ONLY ? "TESSERA MIDI by Theo Dainis (Rastapopolix)" : CORE_TRACKS == 4 ?
                  "TESSERA SYNTH by Theo Dainis (Rastapopolix)" : "TESSERA by Theo Dainis (Rastapopolix)", y,
                  T_TEXT, draw);
    y = menu_text("Thanks: Inputsignwave", y, T_SEC, draw);
    y = menu_text("Based on MELODEE by Kerem Kilic", y, T_TEXT, draw);
    y = menu_text("(C) 2026 Kerem Kilic, Ellic Studio", y, T_SEC, draw);
    y = menu_text("and Felucca by Leo Kuroshita, Hugelton Instruments", y, T_TEXT, draw);
    y = menu_text("GPL-3.0-only", y, T_TEXT, draw);
    y = menu_text("github.com/Rastapopolix/tessera", y, T_MID, draw) + 12;
#else
    if (draw) {
        int32_t x;                                    /* (docs/design: mock/r6_pages About) */
        cv_text(6, y + 4, &AF_L, "Tessera", T_THEME);
        cv_text(6, y + 36, &AF_M, "for the FM-1", T_THEME);
        x = cv_text(6, y + 62, &AF_M, TESS_VERSION_SHOWN, T_TEXT);
        cv_text(x + 8, y + 67, &AF_X, __DATE__, T_MID);
        draw_about_qr(158, y + 4);
        cv_text(6, y + 94, &AF_S, "TESSERA by Theo Dainis (Rastapopolix)", T_TEXT);
        cv_text(6, y + 112, &AF_S, "Thanks: Inputsignwave", T_SEC);
        cv_text(6, y + 130, &AF_S, "Based on MELODEE by Kerem Kilic", T_TEXT);
        cv_text(6, y + 148, &AF_S, "\xA9 2026 Kerem Kilic, Ellic Studio", T_SEC);
        cv_text(6, y + 166, &AF_S, "and Felucca by Leo Kuroshita,", T_TEXT);
        cv_text(6, y + 184, &AF_S, "H\xFCgelton Instruments", T_SEC);
        cv_text(6, y + 202, &AF_S, "GPL-3.0-only", T_TEXT);
        cv_text(6, y + 220, &AF_S, "github.com/Rastapopolix/tessera", T_MID);
    }
    y += 246;
#endif
#if TESS_HAS_BATTERY
    {                                                 /* the battery and power as read (ui_draw.c batt_ext), for a
                                                       * report: the raw ADC, 5 V in, the P33 bytes */
        char b[32];
        str_cpy(b, "BATTERY ", sizeof b);
        fmt_int(b + str_len(b), song.batt_raw);
        str_cpy(b + str_len(b), ", ", 3);
        fmt_int(b + str_len(b), batt_level());
        str_cpy(b + str_len(b), batt_level() == 1 ? " BAR" : " BARS", 6);
        y = menu_text("POWER", y, T_THEME, draw);
        y = menu_text(b, y, T_TEXT, draw);
        str_cpy(b, song.pwr[0] & 0x20u ? "5V IN: YES" : "5V IN: NO", sizeof b);
        str_cpy(b + str_len(b), usb.config && !usb.suspended ? ", PC: YES" : ", PC: NO", 10);
        y = menu_text(b, y, T_TEXT, draw);
        {
            static const char HX[] = "0123456789ABCDEF";
            static const uint8_t REG[3] = {0xA1, 0x19, 0x1A};
            uint32_t n = 3;                           /* "P33 A1:25 19:00 1A:01" */
            str_cpy(b, "P33", sizeof b);
            for (uint32_t r = 0; r < 3u; r++) {
                b[n++] = ' ';
                b[n++] = HX[REG[r] >> 4], b[n++] = HX[REG[r] & 15u], b[n++] = ':';
                b[n++] = HX[song.pwr[r] >> 4], b[n++] = HX[song.pwr[r] & 15u];
            }
            b[n] = 0;
        }
        y = menu_text(b, y, T_SEC, draw) + 12;
    }
#endif
#ifdef FM1_IRQ_TARGET
    {                                                 /* what this build leaves free (main.c space_report): room for
                                                       * new features, "FLASH 18.9 KB FREE" */
        char b[24];
        uint32_t v[2];
        space_report(&v[0], &v[1]);
        y = menu_text("SPACE", y, T_THEME, draw);
        for (i = 0; i < 2u; i++) {
            uint32_t t = (v[i] * 10u + 512u) / 1024u;    /* tenths of a KB */
            str_cpy(b, i ? "RAM " : "FLASH ", sizeof b);
            fmt_fix(b + str_len(b), (int32_t)t, 1);
            str_cpy(b + str_len(b), " KB FREE", 9);
            y = menu_text(b, y, T_TEXT, draw);
        }
        y += 12;
    }
#endif
#if MELODEE_USB_HOST
    if (uh.on && uh_dg.root) {                        /* what USB HOST's last scan found, port by port (usb_host.c) */
        char b[24];
        y = menu_text("USB HOST SCAN", y, T_THEME, draw);
        for (i = 0; uh_diag_line(i, b); i++)
            y = menu_text(b, y, T_TEXT, draw);
        y += 12;
    }
#endif
#ifdef FM1_CRASH_MAGIC
    if (fm1_crash.magic == FM1_CRASH_MAGIC) {         /* the last crash's record (kept over the restart, gone at a
                                                       * power-off): what its screen said, for a report */
        char b[48], h[12];
        y = menu_text("LAST CRASH", y, T_THEME, draw);
        str_cpy(b, "VEC ", 5);
        hexs(h, fm1_crash.vec);
        str_cpy(b + 4, h + 6, 3);
        str_cpy(b + str_len(b), "  PC ", 6);
        hexs(h, fm1_crash.pc);
        str_cpy(b + str_len(b), h, 9);
        str_cpy(b + str_len(b), "  RETS ", 8);
        hexs(h, fm1_crash.rets);
        str_cpy(b + str_len(b), h, 9);
        y = menu_text(b, y, T_TEXT, draw);
        str_cpy(b, "EMU ", 5);
        hexs(h, fm1_crash.emu);
        str_cpy(b + 4, h, 9);
        str_cpy(b + str_len(b), "  DBG ", 7);
        hexs(h, fm1_crash.dbg);
        str_cpy(b + str_len(b), h, 9);
        y = menu_text(b, y, T_TEXT, draw);
        if (melodee_dbg.crash_magic == DBG_CRASH_MAGIC) {
            crash_where(b, melodee_dbg.crash_audio, melodee_dbg.crash_stage, melodee_dbg.crash_page,
                        fm1_crash.uptime_ms);
            y = menu_text(b, y, T_SEC, draw);
        }
        y += 12;
    }
#endif
    y = menu_text("CREDITS", y, T_THEME, draw) + 8;
    for (i = 0; i < NELEM(MENU_CREDITS); i++) {
        const menu_credit_t *c = &MENU_CREDITS[i];
        const char *text = c->text;
        /* Display host/path once; the full source URL stays in the flash table. */
        if (c->kind == MC_URL && str_len(text) >= 8u && !memcmp(text, "https://", 8))
            text += 8;
        if (!text[0]) y += 8;
        else y = menu_text(text, y, c->kind == MC_TITLE ? T_THEME : c->kind == MC_URL ? T_MID : T_TEXT, draw);
    }
    y = menu_text("LICENSES + SOURCE", y + 12, T_THEME, draw);
    y = menu_text("DRUM + own samples: GPL-3.0-only", y, T_TEXT, draw);
    y = menu_text("Fonts and icons: their licences travel with the source and the release files.", y, T_TEXT, draw);
    y = menu_text("NO WARRANTY", y, T_TEXT, draw);
    y = menu_text("Full notices in source:", y + 8, T_TEXT, draw);
    y = menu_text("github.com/Rastapopolix/tessera", y, T_MID, draw);
    return y + 4;
}
static int32_t menu_scroll_max(void)
{
    int32_t h = menu_document(0, 0);
    return h > MENU_DOC_H ? h - MENU_DOC_H : 0;
}

/* the menu's header (0..24): its title, the REC mark, the way back */
static void menu_head(void)
{
#if MELODEE_LOOK
    mo_dhead(ui.menu == 2 ? "ABOUT" : "SETTINGS", 0, batt_head());
    cv_begin(240, MENU_HEAD - H_HEAD, MO_BG);           /* (the menu's strip is taller than the pages' header) */
    cv_blit(0, H_HEAD);
    return;
#endif
    cv_begin(240, MENU_HEAD, T_BG);
    cv_text(8, 2, &AF_M, ui.menu == 2 ? "About" : "Settings", T_TEXT);
    if (ui.menu >= 2) {                               /* the way back at the right, the REC mark before it (then */
        cv_icon_mid(226, MENU_HEAD / 2, 12, ICON_X_UNDO, T_MID, T_BG);   /* (OCT-) */
        draw_rec_mark(204, T_BG);
    } else {
        draw_rec_mark(178, T_BG);
    }
    cv_blit(0, Y_HEAD);
}

/* the list (docs/design: mock/r5_pages, ref/settings): nine rows, 20 px, 22 apart from y 28: the name (S, secondary)
 * and its value (S, mid) at the right in words ("Night", "0.4 s"); the selected row lifted across the screen with a
 * bar in the track's colour, its name in text and its value in the track's colour; COLOR: the palettes as swatches,
 * the one chosen outlined. Under the rows where they are in the list. Drawn in two bands (the canvas holds 124
 * rows), split between two rows */
#if TESS_HAS_POINTER
/* SETUP's SETTINGS page (a front end's sections): the list a row shorter, SETUP's tabs under it */
#define MENU_TABS (ui_csec && !ui.home && ui.menu == 1 && cur_page()->graph == GR_SETTINGS)
#define MENU_VISIBLE (MENU_TABS ? 8u : 9u)
#else
#define MENU_VISIBLE 9u
#endif
#define MENU_Y0 28
#define MENU_ROW 22
#define MENU_RH 20
#define MENU_SPLIT 137
/* "AUDIO CLICK" -> "Audio click", "P5 OSC A" -> "Osc A" (acronyms and a letter alone stay capitals) */
static void menu_words(char *d, const char *s, uint32_t n)
{
    static const char *const AC[] = {"USB", "FX", "MIDI", "LFO", "EG", "FM", "OP", "PW", "DCW", "DCA", "DCO", "MPC"};
    uint32_t i, w = 0, a;
    str_cpy(d, s, n);
    for (i = 0; d[i]; i++) {
        int first = !i, ac = 0;
        if (d[i] == ' ' || d[i] == '+' || d[i] == '-' || d[i] == '/') { w = i + 1u; continue; }
        if (i == w) {                                   /* a word: an acronym, a letter alone stay */
            for (a = 0; a < NELEM(AC) && !ac; a++) {
                uint32_t l = str_len(AC[a]);
                ac = !memcmp(d + w, AC[a], l) && (!d[w + l] || d[w + l] == ' ' || d[w + l] == '/' || (d[w + l] >= '0' &&
                     d[w + l] <= '9'));
            }
            ac |= !d[i + 1] || d[i + 1] == ' ';
        }
        if (ac) { while (d[i + 1] && d[i + 1] != ' ' && d[i + 1] != '/') i++; continue; }
        if (!first && d[i] >= 'A' && d[i] <= 'Z') d[i] = (char)(d[i] + 32);
    }
}
#if TESSERA_MIDI_ONLY
/* MIDI SETUP > CLOCK (the menu's NOTES OUT, CLOCK OUT, CLOCK TO and MIDI CC IN until tm14, Theo 2026-12-03): KNOB k
 * row k's value, a step a detent; the device's, saved with the settings (settings_persist.c) */
static const char *tm_clk_value(uint32_t k)
{
    if (k == 0u) return (const char *const[]){"KEYS", "ALL", "OFF"}[settings_midi_out % MIDI_OUT_N];
    if (k == 1u) return settings_clock_out ? "ON" : "OFF";
    if (k == 2u) return mo_clk_port ? tm_dev_nm[__builtin_ctz(mo_clk_port) & 3] : "ALL";   /* (the USB host's devices:
                                                         * the device's name, midi_out.c mo_clk_port) */
    return settings_cc_off ? "OFF" : "ON";
}
static void tm_clk_knob(uint32_t k, int32_t s)
{
    int32_t d = s > 0 ? 1 : -1;
    if (!s) return;
    if (k == 0u) settings_midi_out = (uint8_t)clamp((int32_t)(settings_midi_out % MIDI_OUT_N) + d, 0, MIDI_OUT_N - 1);
    else if (k == 1u) settings_clock_out = s > 0;      /* (on: from the next PLAY; off: STOP goes out now) */
    else if (k == 2u) {                                 /* ALL, DEV 1..4 */
        int32_t v = clamp((mo_clk_port ? __builtin_ctz(mo_clk_port) + 1 : 0) + d, 0, 4);
        mo_clk_port = (uint8_t)(v ? 1u << (v - 1) : 0u);
    } else settings_cc_off = s < 0;                     /* (midi_cc.c: parameter CCs and NRPN) */
    settings_save();                                    /* (written when stopped) */
}
#endif
/* row i's value (menu_words makes it words), 0: none; b holds one made up ("0.4 s") */
static const char *menu_value(uint32_t i, char *b, uint32_t size)
{
    const char *value = 0;
    if (i >= MI_CLICK && i <= MI_ADD)
        value = i==MI_CLICK?(const char *const[]){"OFF","REC","ON"}[settings_click%3u]:
          i==MI_CLICK_LEVEL?(const char *const[]){"LOW","MID","HIGH"}[settings_click_level%3u]:
          i==MI_COUNTIN?(const char *const[]){"OFF","1 BAR","2 BARS"}[settings_countin%3u]:
          i==MI_PREVIEW?(settings_preview?"ON":"OFF"):(settings_chord_add?"ADD":"HOLD");
    if (i == MI_ACCEL) value = PREF_BITS & PREF_ACCEL_OFF ? "OFF" : "ON";
    if (i == MI_TRACK_KNOB) value = settings_knob_swap ? "LEFT" : "RIGHT";
#if TESSERA_MIDI_ONLY
    if (i == MI_MASTER) value = TMM_NAME[tm_master_dest()];
#endif
#if MELODEE_LOOK
#if MELODEE_LOOK
    if (i == MI_COLOR) value = pal_name(settings.palette);   /* (the screen reader says the ink too) */
#endif
    if (i == MI_GROUND) value = ux_ground ? "LIGHT" : "DARK";
#if !TESS_HOSTED
    if (i == MI_KNOBS) value = KNOBS_BAR ? "BAR" : "DIAL";
    if (i == MI_LARGE) value = (const char *const[]){"AUTO", "ON", "OFF"}[LARGE_MODE];
#endif
    if (i == MI_TEXT) value = TEXT_IDLE(TEXT_IDLE_BOLD) ? "BOLD" : "NORMAL";
    if (i == MI_IDLE) value = TEXT_IDLE(TEXT_IDLE_LAND) ? "LANDSCAPE" : "OFF";
#endif
#if TESSERA_MIDI_ONLY
    if (i == MI_SETUP) value = "OCT+";                  /* (opens its pages: ui.c tm_setup_open) */
#else
    if (i == MI_MIDI_OUT) value = (const char *const[]){"KEYS", "ALL", "OFF"}[settings_midi_out % MIDI_OUT_N];
#if !TESS_HOSTED
    if (i == MI_CLOCK_OUT) value = settings_clock_out ? "ON" : "OFF";
#endif
    if (i == MI_CC_IN) value = settings_cc_off ? "OFF" : "ON";
#endif
    if (i == MI_MIDI_LEARN && mlearn_ask) return "FORGET? OCT+";   /* (KNOB 2 left: OCT+ forgets them all) */
    if (i == MI_MIDI_LEARN) {                           /* how many CCs are learned */
        uint32_t n = mlearn_count();
        fmt_int(b, (int32_t)n);
        str_cpy(b + str_len(b), n == 1u ? " CC" : " CCS", size - str_len(b));
        value = n ? b : "NONE";
    }
#if MELODEE_USB_HOST
    if (i == MI_USB_HOST) value = uh.want ? "ON" : "OFF";
#if TESSERA_MIDI_ONLY
    if (i == MI_HOST_ASK) value = settings_host_no ? "OFF" : "ON";
#endif
#endif
#if !TESS_HOSTED
    if (i == MI_SIM) value = panel_out ? "OFF" : "NO SIM";   /* (on: the menu is out of reach, ui_input.c sim_input) */
#endif
    if (i == MI_MUTES) value = MUTE_Q_NAME[settings_mute_q % 3u];   /* (ui_popup.c: MIXER's sheet turns it too) */
    if (i == MI_AUTOSAVE) value = settings_autosave ? "ON" : "OFF";
#if TESS_HAS_BATTERY
    if (i == MI_BATTERY) value = settings_batt_off ? "WHEN LOW" : "ON";
#endif
#if MELODEE_VOICE_BUDGET
    if (i == MI_OVERLOAD) value = OVL_ON ? "BLINK" : "OFF";
#endif
#if !TESS_HOSTED
    if (i == MI_SCREEN) value = (const char *const[]){"NEVER", "5 MIN", "15 MIN", "30 MIN", "60 MIN"}[scr_get()];
    if (i == MI_GAMMA) value = GAMMA_NAME[gamma_get()];
#endif
    if (i == MI_LIGHTS) value = LIGHTS_NAME[settings_lights % LIGHTS_N];
    if (i == MI_NLIGHT) value = (const char *const[]){"OFF", "STEP", "ALL"}[NLIGHT_MODE];
#if MELODEE_USB_AUDIO && !TESS_HOSTED
#if !TESSERA_MIDI_ONLY
    if (i == MI_USB_INPUT) value = ua_tracks_want ? "4 TRACKS" : "STEREO";
#endif
    if (i == MI_USB_VOLUME) { fmt_int(b, settings_usb_volume); str_cpy(b + str_len(b), "%", 2); value = b; }
#if TESSERA_MIDI_ONLY
    if (i == MI_USB) value = ua_off_want & UA_OFF_PLAY ? "OFF" : "ON";
#else
    if (i == MI_USB) value = (const char *const[]){"In + Out", "In", "Out", "Off"}[mi_usb_swap(ua_off_want & 3u)];
#endif
#endif
    if (i == MI_HOLD) {                         /* "0.4 s" */
        str_cpy(b, "0.4 s", size);
        b[2] = (char)('0' + HOLD_MS[settings_hold % 4u] / 100u);
        value = b;
    }
    return value;
}
#if !MELODEE_LOOK
#define pal_shown(i) ((i) % NPALETTES)
#endif
static uint32_t menu_color_step(int32_t d)            /* COLOR's next ink, from the one shown (LIGHT skips the hidden) */
{
    uint32_t p = pal_shown(settings.palette);
    do p = (p + (d > 0 ? 1u : NPALETTES - 1u)) % NPALETTES; while (pal_shown(p) != p);
    return p;
}
#if MELODEE_LOOK
/* Mono: the rows 11 cells apart from row 12, the name at the left, the value at the right (dim), the row picked
 * inverted across the screen; a scroll bar a cell wide at the right. COLOR picked: its sheet in place of the rows below
 * it (menu_colors) */
/* MENU > COLOR's sheet: ONE INK, a box in each ink, and MOSAIC, a tile of four stripes in each palette's track colours
 * (tools/gen_ui_palettes.py keeps them to a row each, inks first); the one chosen framed, a cell clear round it, and
 * its name large below. GROUND LIGHT: the light inks, on paper; RED, HOT PINK and ORANGE left out (shown as PINK and YELLOW, pal_shown) */
static void menu_colors(void)
{
    uint32_t k, cur = pal_shown(settings.palette), ni = 0, nm = 0;
#if TESS_HAS_POINTER
    uint32_t at = 0, here = 0;                          /* (the zones: the swatches a list on KNOB 2, in its order) */
    for (k = 0; k < NPALETTES; k++)
        if (pal_shown(k) == k && k < cur)
            here++;
    if (!cv_oy) {                                       /* (the first canvas: the zones once) */
        uz_list_set(EN_K2, -1, (int32_t)here, 0, 0);
        uz_begin(UZ_G_LIST);
    }
#endif
    mo_text("ONE INK", 2, 16, MO_DIM);
    mo_text("MOSAIC", 2, 50, MO_DIM);
    for (k = 0; k < NPALETTES; k++) {
        const ui_pal_t *q = &UI_PALETTES[k];
        int32_t x, y, w, j;
        if (pal_shown(k) != k)
            continue;
        if (q->trk[0] == q->trk[1]) {                   /* one ink: a box 10 x 11 (the frames clear of the scroll bar) */
            x = 2 + (int32_t)ni++ * 13, y = 27, w = 10;
            mo_fill(x, y, w, 11, ux_ground ? pal_light(k, 0) : q->text);
        } else {                                        /* MOSAIC: its four, 6 cells each */
            x = 2 + (int32_t)nm++ * 29, y = 61, w = 24;
            for (j = 0; j < 4; j++)
                mo_fill(x + j * 6, y, 6, 11, ux_ground ? pal_light(k, (uint32_t)j) : q->trk[j]);
        }
        if (k == cur)
            mo_box(x - 2, y - 2, w + 4, 15, MO_HOT);
#if TESS_HAS_POINTER
        if (!cv_oy)                                     /* a swatch: KNOB 2 to it (click), the inks (wheel) */
            uz_add(UZ_G_LIST, UZ_ROW, x - 1, MENU_HEAD / 2 + y - 1, w + 2, 13, EN_K2, -1, (int32_t)at, pal_name(k), "");
        at++;
#endif
    }
    mo_hl(0, 82, 120, MO_DIM);
    mo_text_s(pal_name(cur), 2, 88, 2, MO_INK);
}
static void menu_mono(void)
{
    uint32_t first = ui.menu_sel >= MENU_VISIBLE ? ui.menu_sel - MENU_VISIBLE + 1u : 0u, i;
    int32_t top, hh = (int32_t)MENU_VISIBLE * 11;
#if TESSERA_MIDI_ONLY
    if (ui.menu_sel == MI_COLOR && menu_cols)           /* (the COLOR sheet draws below its row: COLOR on top) */
        first = MI_COLOR;
#endif
    UZ(uz_list_set(EN_K1, EN_K2, (int32_t)ui.menu_sel, (int32_t)first, 1));
    UZ(uz_begin(UZ_G_LIST));
    for (top = 0; top < 108; top += 54) {               /* (the rows below the menu's strip, in two canvases) */
        cv_begin(240, 108, MO_BG);
        cv_oy = -top * 2;
        for (i = first; i < first + MENU_VISIBLE && i < MI_COUNT && (i == MI_COLOR || ui.menu_sel != MI_COLOR || !menu_cols);
             i++) {
            int32_t y = 1 + (int32_t)(i - first) * 11, on = i == ui.menu_sel;
            uint16_t ink = on ? MO_BG : MO_INK, dim = on ? MO_BG : MO_DIM;
            char b[24], a[24];
            const char *value = menu_value(i, b, sizeof b);
            if (!top && ui.menu == 1)                   /* (zones: KNOB 1 the row, KNOB 2 its value) */
                UZ(uz_add(UZ_G_LIST, UZ_ROW, 0, MENU_HEAD / 2 + y, 118, 10, EN_K1, EN_K2, (int32_t)i, MI_NAME[i],
                          value ? value : ""));
            if (on)
                mo_fill(0, y, 118, 10, MO_HOT);
            mo_text(MI_NAME[i], 2, y + 2, on ? MO_BG : MO_DIM);
            if (value) {
                mo_ascii(a, value, sizeof a);
                mo_textr(a, 115, y + 2, i == MI_COLOR ? ink : dim);
            }
        }
        if (ui.menu_sel == MI_COLOR && menu_cols)
            menu_colors();
        if (MI_COUNT > MENU_VISIBLE) {
            int32_t th = hh * (int32_t)MENU_VISIBLE / (int32_t)MI_COUNT;
            int32_t ty = (int32_t)((uint32_t)(hh - th) * first / (MI_COUNT - MENU_VISIBLE));
            mo_vl(119, 1, hh, MO_DIM);
            mo_fill(118, 1 + ty, 2, th, MO_INK);
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)(MENU_HEAD + top * 2));
    }
}
#endif
static void draw_menu(void)
{
    uint32_t i, pass, sig = ui.menu * 7u + ui.menu_sel * 131u + menu_cols * 557u + settings.palette * 1009u + settings.lowcut * 7919u +
                            settings_hold * 3511u + settings_lights * 6151u + settings_autosave * 15485863u +
#if MELODEE_USB_AUDIO
                            ua_off_want * 92821u + ua_tracks_want * 324161u +
#endif
                            song.rec * 65537u + song.sel * 13u +
                            (ui.menu == 2 ? ui.menu_scroll * 48611u : 0u);
#if MELODEE_USB_HOST
    sig += ui.menu == 2 ? (uh.dg_n + uh.on * 256u) * 104729u : 0u;   /* (ABOUT's USB HOST SCAN) */
#endif
    sig += (uint32_t)(batt_head() + 1) * 2654435761u;   /* (the header's battery) */
    sig += ui.menu == 2 ? ((uint32_t)song.batt_raw * 131u + song.pwr[0] * 7u + song.pwr[1] * 977u + song.pwr[2] * 7919u +
                           (usb.config && !usb.suspended)) * 16777619u : settings_batt_off * 15485863u;   /* (POWER) */
#if TESS_HAS_POINTER
    sig += MENU_TABS ? ui.page * 33391u + 7u : 0u;     /* (SETUP's tabs under the list) */
#endif
    if (!ui.force && sig == ui.menu_sig)
        return;
    ui.menu_sig = sig;
    menu_head();
    if (ui.menu >= 2) {
        int32_t scroll = ui.menu_scroll, max = menu_scroll_max();
#if TESS_HAS_POINTER
        uz_begin(UZ_G_LIST);                            /* (zones: the document scrolls under the wheel, PRESETS's) */
        uz_add(UZ_G_LIST, UZ_SCROLL, 0, MENU_HEAD / 2, 120, (240 - MENU_HEAD) / 2, EN_PRESET, -1, 0, "ABOUT", "");
#endif
        int32_t thumb = MENU_DOC_H * MENU_DOC_H / (max + MENU_DOC_H);
        if (thumb < 12) thumb = 12;
        for (pass = 0; pass < 2u; pass++) {
            cv_begin(240, pass ? MENU_DOC_H - 124u : 124u, T_BG);
            cv_oy = pass ? -124 : 0;
            cv_scroll = 1;
            menu_document(-scroll, 1);
            cv_scroll = 0;
            cv_rrect(235, 2, 3, MENU_DOC_H - 4, 1, T_LINE, T_BG);           /* the scroll bar */
            cv_rrect(235, 2 + (max ? scroll * (MENU_DOC_H - 4 - thumb) / max : 0), 3, thumb, 1, T_THEME, T_LINE);
            cv_oy = 0;
            cv_blit(0, MENU_HEAD + pass * 124u);
        }
        return;
    }
#if MELODEE_LOOK
    menu_mono();
#if TESS_HAS_POINTER
    if (MENU_TABS) {                                    /* SETUP's page: its tabs */
        cv_begin(240, 240 - 216, MO_BG);
        cv_oy = -216;
        mo_foot();
        cv_oy = 0;
        cv_blit(0, 216);
    }
#endif
    return;
#endif
    for (pass = 0; pass < 2u; pass++) {
        int32_t top = pass ? MENU_SPLIT : MENU_HEAD;
        cv_begin(240, (uint32_t)(pass ? 240 - MENU_SPLIT : MENU_SPLIT - MENU_HEAD), T_BG);
        cv_oy = -top;                                 /* drawn in screen rows */
        uint32_t first=ui.menu_sel>=MENU_VISIBLE?ui.menu_sel-MENU_VISIBLE+1u:0u;
        for (i = first; i < first+MENU_VISIBLE && i<MI_COUNT; i++) {
            int32_t y = MENU_Y0 + (int32_t)(i-first) * MENU_ROW, yt = y + 3;
            int sel = i == ui.menu_sel;
            uint16_t bg = sel ? T_LIFT : T_BG, val = sel ? T_THEME : T_MID;
            const char *value = 0;
            char b[24], w[24];
            if (y + MENU_RH <= top || y >= top + (int32_t)cv_h)
                continue;
            if (sel) {
                cv_rect(0, y, 240, MENU_RH, T_LIFT);
                cv_rect(0, y, 3, MENU_RH, T_THEME);
            }
            menu_words(w, MI_NAME[i], sizeof w);
            cv_text_on(12, yt, &AF_S, w, sel ? T_TEXT : T_SEC, bg);
            value = menu_value(i, b, sizeof b);
            if (i == MI_COLOR) {                        /* the palettes as swatches, the one chosen outlined */
                uint32_t k;
                int32_t x;
                menu_words(w, UI_PALETTES[settings.palette % NPALETTES].name, sizeof w);
                x = cv_text_r(228, yt, &AF_S, w, val, bg) - 10 - 12 * (int32_t)NPALETTES;   /* (cv_text_r: its left) */
                for (k = 0; k < NPALETTES; k++) {
                    int on = k == settings.palette % NPALETTES;
                    cv_rrect(x + 12 * (int32_t)k, y + 5, 10, 10, 2, on ? T_THEME : T_MID, bg);
                    cv_rrect(x + 12 * (int32_t)k + 1, y + 6, 8, 8, 2,   /* (GRAY, the tests': greys) */
                             ux.mono ? ux_mix(T_BG, T_TEXT, 20u + 60u * k / (NPALETTES - 1u)) : UI_PALETTES[k].bg, on ? T_THEME : T_MID);
                }
            } else if (value) {
                menu_words(w, value, sizeof w);
                cv_text_r(228, yt, &AF_S, w, val, bg);
            }
        }
        {   /* where the rows are in the list */
            int32_t tw = 232 * (int32_t)MENU_VISIBLE / (int32_t)MI_COUNT;
            int32_t tx = MI_COUNT > MENU_VISIBLE ? (232 - tw) * (int32_t)first / (int32_t)(MI_COUNT - MENU_VISIBLE) : 0;
            cv_rrect(4, 228, 232, 2, 1, T_LINE, T_BG);
            cv_rrect(4 + tx, 228, tw, 2, 1, T_THEME, T_LINE);
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)top);
    }
}
static void enc_drop(void)                             /* knob turns nobody takes */
{
    uint32_t k;
    for (k = 0; k < NE; k++)
        panel_enc(k);
}
/* .. but the knobs in keep (a bit a role): a detent of theirs the scan ISR publishes after their take waits for the
 * next frame instead of being dropped (ui_input runs in a tight loop, so that window is most of a frame's time) */
static void enc_drop_but(uint32_t keep)
{
    uint32_t k;
    for (k = 0; k < NE; k++)
        if (!((keep >> k) & 1u)) panel_enc(k);
}

static void sim_enter(void);                           /* (ui_input.c) */
static void menu_close(void)
{
    settings_save();                                   /* palette / panel table, if changed */
    ui.menu = 0;
    menu_cols = 0;
    ui.force = 1;
    go_home();
}
#if TESS_HAS_POINTER
/* the menu closed for somewhere else (a section, a tab, the page map, a page button): the page stays to go from, not
 * HOME; however it opened (HOME held or SETUP's SETTINGS), from the list or ABOUT (a mouse's front end: nothing locks) */
static void menu_leave(void)
{
    if (!ui.menu)
        return;
    settings_save();
    mlearn_ask = 0;
    ui.menu = 0;
    menu_cols = 0;
    ui.force = 1;
}
#endif

/* menu: PRESETS moves, OCT+ confirms, OCT- cancels (ABOUT -> list -> close) */
static void menu_input(uint32_t oct)                  /* oct: ui_input.c oct_taps */
{
    int32_t s;
    uint32_t ok = (oct >> 1) & 1u, back = oct & 1u;
    mlearn_on = 0;                                      /* (the menu ends MIDI LEARN) */
    if (mlearn_ask && (back || ui.menu_sel != MI_MIDI_LEARN || ui.menu != 1)) {   /* FORGET ALL? called off: OCT-, */
        mlearn_ask = 0;                                 /* another row */
        ui.force = 1;
        if (back) {
            enc_drop();
            return;
        }
    }
    if (back && menu_cols) {                            /* OCT-: the COLOR sheet folds, the list stays */
        menu_cols = 0;
        ui.force = 1;
        enc_drop();
        return;
    }
    if (back) {
        if (ui.menu >= 2)
            ui.menu = 1, ui.force = 1;
        else
            menu_close();
        return;
    }
    if ((s = panel_enc(EN_K1)) != 0 && ui.menu == 1)  /* KNOB 1 the row, KNOB 2 its value (Tessera's lists) */
        ui.menu_sel = (uint8_t)clamp((int32_t)ui.menu_sel + s, 0, (int32_t)MI_COUNT - 1);
    if ((s = panel_enc(EN_PRESET)) != 0 && ui.menu == 1)
        ui.menu_sel = (uint8_t)((ui.menu_sel + (s > 0 ? 1u : MI_COUNT - 1u)) % MI_COUNT);
    else if (s != 0 && ui.menu >= 2) {             /* bounded document scrolling */
        ui.menu_scroll = (uint16_t)clamp((int32_t)ui.menu_scroll + clamp(s, -128, 128) * 18, 0, menu_scroll_max());
    }
    if (ui.menu_sel != MI_COLOR || ui.menu != 1)
        menu_cols = 0;
    s = panel_enc(EN_K2);
    if (ok && mlearn_ask && ui.menu == 1 && ui.menu_sel == MI_MIDI_LEARN) {   /* FORGET ALL? yes */
        mlearn_ask = 0;
        mlearn_forget();
        ui_message("CCS FORGOTTEN");
        ui.force = 1;
        enc_drop();
        return;
    }
#if TESSERA_MIDI_ONLY
    if ((s > 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_SETUP) {   /* KNOB 2 right or OCT+: DEVICES .. CROW IN,
                                                         * the page last used (SELECT turns them; ui.c tm_fx_at) */
        menu_close();
        tm_setup_open();
        return;
    }
#endif
    if ((s > 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_MIDI_LEARN) {
        mlearn_ask = 0;
        menu_close();                                   /* KNOB 2 right or OCT+: learn (a knob, then a CC, as often as
                                                         * wanted; OCT- or the menu ends it); KNOB 2 left asks FORGET
                                                         * ALL? (OCT+ yes, OCT- no) */
        mlearn_start();
        return;
    }
    if (s < 0 && ui.menu == 1 && ui.menu_sel == MI_MIDI_LEARN && mlearn_count()) {
        mlearn_ask = 1;
        ui.force = 1;
    }
    if (s != 0 && ui.menu == 1 && ui.menu_sel == MI_COLOR) {
        menu_cols = 1;
        settings.palette = (uint8_t)menu_color_step(s);   /* (wraps) */
        palette_set(settings.palette);              /* (the menu signature redraws) */
        ui.force = 1;
    }

#if MELODEE_USB_AUDIO && !TESS_HOSTED
#if !TESSERA_MIDI_ONLY
    if ((s != 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_USB_INPUT) {
        ua_tracks_set(s > 0 ? 1 : s < 0 ? 0 : !ua_tracks_want, fm1_ms);
        ok = 0;
    }
#endif
    if ((s != 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_USB_VOLUME) {
        /* the computer's audio: KNOB 2 steps 5 %, OCT+ steps and wraps (apart from MASTER; saved when the menu closes) */
        int32_t v = (int32_t)settings_usb_volume;
        settings_usb_volume = (uint8_t)(s ? clamp(v + s * 5, 0, 100) : v + 5 > 100 ? 0 : v + 5);
        ok = 0;
        ui.force = 1;
    }
    if ((s != 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_USB) {
        /* KNOB 2 steps IN+OUT IN OUT OFF, OCT+ steps and wraps; the host gets it once it rests (main.c) */
#if TESSERA_MIDI_ONLY
        ua_off_set(UA_OFF_PLAY, s > 0 || (!s && (ua_off_want & UA_OFF_PLAY)), fm1_ms);   /* (KNOB 2 right ON) */
#else
        uint32_t v = mi_usb_swap(ua_off_want & 3u);
        v = mi_usb_swap(s > 0 ? (v < 3u ? v + 1u : 3u) : s < 0 ? (v ? v - 1u : 0u) : (v + 1u) % 4u);
        ua_off_set(UA_OFF_PLAY, !(v & UA_OFF_PLAY), fm1_ms);
        ua_off_set(UA_OFF_REC, !(v & UA_OFF_REC), fm1_ms);
#endif
        ok = 0;
    }
#endif
    if ((s != 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_LIGHTS) {
        /* KNOB 2 steps OFF .. FULL, OCT+ steps and wraps (saved when the menu closes) */
        uint32_t v = settings_lights % LIGHTS_N;
        settings_lights = (uint8_t)(s > 0 ? (v + 1u < LIGHTS_N ? v + 1u : v) : s < 0 ? (v ? v - 1u : 0u) : (v + 1u) % LIGHTS_N);
        ok = 0;
    }
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_NLIGHT) {     /* KNOB 2 OFF, STEP, ALL; OCT+ steps round */
        uint32_t m = NLIGHT_MODE;
        m = s > 0 ? (m < NLIGHT_ALL ? m + 1u : m) : s < 0 ? (m ? m - 1u : m) : (m + 1u) % 3u;
        NLIGHT_SAVED = (uint8_t)(m == NLIGHT_STEP ? NLIGHT_STEP_TAG : m == NLIGHT_ALL ? NLIGHT_ALL_TAG : 0u);
        ui.force = 1; ok = 0;                          /* (saved with the favorites) */
    }
    if ((s != 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_HOLD) {
        /* KNOB 2 steps 0.3 .. 0.6 s, OCT+ steps and wraps */
        uint32_t v = settings_hold % 4u;
        settings_hold = (uint8_t)(s > 0 ? (v < 3u ? v + 1u : 3u) : s < 0 ? (v ? v - 1u : 0u) : (v + 1u) % 4u);
        ok = 0;
    }
    if((s || ok) && ui.menu==1 && ui.menu_sel>=MI_CLICK && ui.menu_sel<=MI_ADD){
        uint32_t id=ui.menu_sel-MI_CLICK+(TESSERA_MIDI_ONLY&&ui.menu_sel==MI_ADD),top=id<3?2:1;   /* (Tessera MIDI: no
                                                       * PREVIEW, 3) */
        uint32_t value=id==0?settings_click:id==1?settings_click_level:id==2?settings_countin:id==3?settings_preview:settings_chord_add;
        value=s>0?(value<top?value+1:value):s<0?(value?value-1:0):(value+1)%(top+1);
        if(id==0)settings_click=value;else if(id==1)settings_click_level=value;else if(id==2)settings_countin=value;else if(id==3)settings_preview=value;else settings_chord_add=value;
        ok=0;ui.force=1;
    }
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_AUTOSAVE) {
        settings_autosave = (uint8_t)(s > 0 ? 1u : s < 0 ? 0u : !settings_autosave);
        ui.force = 1; ok = 0;
    }
    if ((s || ok) && ui.menu==1 && ui.menu_sel==MI_ACCEL) {   /* KNOB 2 right ON, left OFF; OCT+ toggles */
        uint32_t on = s > 0 ? 1u : s < 0 ? 0u : !!(PREF_BITS & PREF_ACCEL_OFF);
        PREF_BITS = (uint8_t)(on ? PREF_BITS & ~PREF_ACCEL_OFF : PREF_BITS | PREF_ACCEL_OFF);
        ui.force=1; ok=0;
    }
#if MELODEE_LOOK
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_GROUND) {     /* KNOB 2 right LIGHT, left DARK; OCT+ toggles */
        ux_ground = (uint8_t)(s > 0 ? 1 : s < 0 ? 0 : !ux_ground);
        palette_set(settings.palette);              /* (saved when the menu closes) */
        ui.force = 1; ok = 0;
    }
#if !TESS_HOSTED
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_KNOBS) {      /* KNOB 2 right BAR, left DIAL; OCT+ toggles */
        KNOBS_SAVED = (uint8_t)((s > 0 ? 1 : s < 0 ? 0 : !KNOBS_BAR) ? KNOBS_BAR_TAG : 0u);
        ui.force = 1; ok = 0;                          /* (ui_mono.c mo_cols; saved with the favorites) */
    }
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_LARGE) {      /* KNOB 2 AUTO, ON, OFF; OCT+ steps round */
        uint32_t m = LARGE_MODE;
        m = s > 0 ? (m < LARGE_OFF ? m + 1u : m) : s < 0 ? (m ? m - 1u : m) : (m + 1u) % 3u;
        LARGE_SAVED = (uint8_t)(m == LARGE_ON ? LARGE_ON_TAG : m == LARGE_OFF ? LARGE_OFF_TAG : 0u);
        ui.force = 1; ok = 0;                          /* (ui_mono.c mo_turn, mo_stage_panel; saved with the favorites) */
    }
#endif
    if ((s || ok) && ui.menu == 1 && (ui.menu_sel == MI_TEXT || ui.menu_sel == MI_IDLE)) {   /* KNOB 2 right BOLD /
                                                       * LANDSCAPE, left NORMAL / OFF; OCT+ toggles */
        uint32_t bit = ui.menu_sel == MI_TEXT ? TEXT_IDLE_BOLD : TEXT_IDLE_LAND;
        text_idle_put(bit, s > 0 ? 1 : s < 0 ? 0 : !TEXT_IDLE(bit));
        ui.force = 1; ok = 0;                          /* (ui_mono.c mo_text_s, screen.c scr_idle; saved with the favorites) */
    }
#endif
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_TRACK_KNOB) {   /* KNOB 2 right RIGHT, left LEFT; OCT+ toggles */
        settings_knob_swap = (uint8_t)(s > 0 ? 0u : s < 0 ? 1u : !settings_knob_swap);
        ui.force = 1; ok = 0;                          /* (from the next turn: the menu itself uses KNOB 1 / 2) */
    }
#if !TESSERA_MIDI_ONLY                                  /* (Tessera MIDI: MIDI SETUP > CLOCK, tm_clk_knob) */
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_MIDI_OUT) {   /* KNOB 2 steps KEYS ALL OFF, OCT+ wraps */
        uint32_t v = settings_midi_out % MIDI_OUT_N;
        settings_midi_out = (uint8_t)(s > 0 ? (v + 1u < MIDI_OUT_N ? v + 1u : v) : s < 0 ? (v ? v - 1u : 0u) : (v + 1u) % MIDI_OUT_N);
        ui.force = 1; ok = 0;                          /* (notes already sent still send their note-offs) */
    }
#if !TESS_HOSTED
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_CLOCK_OUT) {  /* KNOB 2 right ON, left OFF; OCT+ toggles */
        settings_clock_out = (uint8_t)(s > 0 ? 1u : s < 0 ? 0u : !settings_clock_out);
        ui.force = 1; ok = 0;                          /* (on: from the next PLAY; off: STOP goes out now) */
    }
#endif
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_CC_IN) {      /* KNOB 2 right ON, left OFF; OCT+ toggles */
        settings_cc_off = (uint8_t)(s > 0 ? 0u : s < 0 ? 1u : !settings_cc_off);
        ui.force = 1; ok = 0;                          /* (midi_cc.c: parameter CCs and NRPN) */
    }
#endif
#if MELODEE_USB_HOST
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_USB_HOST) {   /* KNOB 2 right ON, left OFF; OCT+ toggles */
        uh.want = (uint8_t)(s > 0 ? 1u : s < 0 ? 0u : !uh.want);
        ui.force = 1; ok = 0;                          /* (not saved: the next boot is a USB device again; usb_host.c) */
    }
#if TESSERA_MIDI_ONLY
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_HOST_ASK) {   /* KNOB 2 right ON, left OFF; OCT+ toggles */
        settings_host_no = (uint8_t)(s > 0 ? 0u : s < 0 ? 1u : !settings_host_no);
        ui.force = 1; ok = 0;                          /* (saved as the menu closes: settings_persist.c) */
    }
#endif
#endif
#if !TESS_HOSTED
    if ((s > 0 || ok) && ui.menu == 1 && ui.menu_sel == MI_SIM) {   /* KNOB 2 right or OCT+: on, while the simulator */
        if (panel_out) {                                /* listens (editor.c PANEL); it closes the menu */
            sim_enter();
            return;
        }
        ui_message("NO SIMULATOR");
        ok = 0;
    }
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_GAMMA) {   /* KNOB 2 / OCT+ the next panel gamma (saved on leaving) */
        gamma_put((gamma_get() + (s < 0 ? GAMMA_N - 1u : 1u)) % GAMMA_N);
        lcd_gamma_switch(gamma_get());                 /* (the panel black and on again: ui.force draws it all) */
        ui.force = 1; ok = 0;
    }
#endif
#if TESSERA_MIDI_ONLY
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_MASTER) {    /* KNOB 2 steps through them, OCT+ wraps */
        uint32_t v = tm_master_dest();
        tm_master_pick(s ? (uint32_t)clamp((int32_t)v + (s > 0 ? 1 : -1), 0, TMM_N - 1) : (v + 1u) % TMM_N);
        ui.force = 1; ok = 0;                          /* (saved with the favorites) */
    }
#endif
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_MUTES) {      /* KNOB 2 steps NOW BAR PHRASE, OCT+ wraps */
        mute_q_step(s);
        ui.force = 1; ok = 0;                          /* (entries.c mute_press: GLO's mute keys while playing) */
    }
#if TESS_HAS_BATTERY
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_BATTERY) {   /* KNOB 2 right ON, left WHEN LOW; OCT+ toggles */
        settings_batt_off = (uint8_t)(s > 0 ? 0u : s < 0 ? 1u : !settings_batt_off);
        ui.force = 1; ok = 0;                          /* (the header's battery: ui_draw.c batt_head) */
    }
#endif
#if MELODEE_VOICE_BUDGET
    if ((s || ok) && ui.menu == 1 && ui.menu_sel == MI_OVERLOAD) {   /* KNOB 2 right BLINK, left OFF; OCT+ toggles */
        OVL_SAVED = (uint8_t)((s > 0 ? 1 : s < 0 ? 0 : !OVL_ON) ? 0u : OVL_OFF_TAG);
        ui.force = 1; ok = 0;                          /* (ui.c ovl_tick; saved with the favorites) */
    }
#endif
#if !TESS_HOSTED
    if ((s || ok) && ui.menu==1 && ui.menu_sel==MI_SCREEN) {
        uint32_t value=scr_get(), top=4u;
        value=s>0?(value<top?value+1u:value):s<0?(value?value-1u:0u):(value+1u)%(top+1u);
        scr_put(value);
        ui.force=1; ok=0;
    }
#endif
    if (ok && ui.menu == 1) {
        switch (ui.menu_sel) {
        case MI_COLOR:                                 /* OCT+ steps through the palettes too */
            menu_cols = 1;
            settings.palette = (uint8_t)menu_color_step(1);
            palette_set(settings.palette);
            ui.force = 1;
            break;
#if !TESS_HOSTED
        case MI_PANEL:
            panel_setup();
            ui.force = 1;
            break;
#endif
        case MI_ABOUT:
            ui.menu = 2;
            ui.menu_scroll = 0;
            ui.force = 1;
            break;
        default:
            menu_close();
            break;
        }
    }
    enc_drop();                                        /* swallow the rest while the menu is up */
}
