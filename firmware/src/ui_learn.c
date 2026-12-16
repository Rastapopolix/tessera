/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio): MIDI LEARN, upstream Melodee 7bd7e4f
 * Copyright (C) 2026 Theo Dainis (melodee-tess): its Tessera form */
/* MIDI LEARN's screen side (midi_learn.c): while learning, a knob turned (it still edits) picks its parameter as the
 * help card finds it (ui_help.c help_find) and waits for a CC; the next CC binds to it ("CC 21 =", then "T1 CUTOFF"). A CC
 * leaves the knob it had, a knob the CC it had. Included by ui_pages.c after ui_modsc.c. */
static struct { uint8_t on, track; uint16_t pid; } mlearn_want;   /* on: a knob picked, waiting for its CC */
static uint8_t mlearn_ask;                              /* the menu's MIDI LEARN row: FORGET ALL? asked (ui_menu.c) */

/* "T1 CUTOFF" for parameter pid of track tr */
static void mlearn_name(char *b, uint32_t n, uint32_t tr, uint32_t pid)
{
    const param_desc_t *d;
#if MLEARN_PLUS
    if (pid == MLEARN_MASTER) {
        str_cpy(b, "MASTER", n);
        return;
    }
#endif
    d = pid_desc(pid, tr);
    str_cpy(b, "T1 ", n);
    b[1] = (char)('1' + tr % NTRK);
    str_cpy(b + 3, d && d->label ? d->label : "", n - 3u);
}
/* the waiting knob's line, after its name: what it waits for; bound already, by turns that OCT+ clears it */
static const char *mlearn_prompt(void)
{
#if MLEARN_PLUS
    static uint8_t turn;
    uint32_t k;
    for (k = 0; k < MLEARN_N; k++)
        if (mlearn[k].cc && mlearn[k].track == mlearn_want.track && mlearn[k].pid == mlearn_want.pid)
            return (turn ^= 1u) ? "OCT+ CLEARS" : "SEND A CC";
    turn = 0;
#endif
    return "SEND A CC";
}
/* parameter pid of track tr moved by hand while learning: it waits for a CC */
static void mlearn_pick(uint32_t tr, uint32_t pid)
{
    const pid_entry_t *e;
    char b[28];
    if (pid == PID_NONE || !(e = pid_find(pid)) || (e->flags & (PID_F_ACTION | PID_F_DEVICE)))
        return;                                         /* (no parameter, or not one a CC may set: midi_cc.c) */
    mlearn_want.on = 1;
    mlearn_want.track = (uint8_t)tr;
    mlearn_want.pid = (uint16_t)pid;
    mlearn_name(b, sizeof b, tr, pid);
    ui_say(b, "");                                      /* (the header has 15 cells: the name, then the ask) */
    str_cpy(ui.msg2, mlearn_prompt(), sizeof ui.msg2);
}
/* ui_input.c page_knob: KNOB k turned while learning */
static void mlearn_take(uint32_t k)
{
    __typeof__(help) keep = help;                       /* (the help card's own state left as it was) */
    uint32_t keep_tr = help_tr, pid, tr;
    help_find(k);
    pid = help.pid;
    tr = help_tr % NTRK;                                /* (MIXER: KNOB k is track k's) */
    help = keep;
    help_tr = keep_tr;
    mlearn_pick(tr, pid);
}
#if MLEARN_PLUS
/* the front end: MASTER turned by hand while learning (tess_core.c tess_core_master_turned) */
static void mlearn_take_master(void)
{
    char b[28];
    if (!mlearn_on || ui.menu)
        return;
    mlearn_want.on = 1;
    mlearn_want.track = 0;
    mlearn_want.pid = MLEARN_MASTER;
    mlearn_name(b, sizeof b, 0, MLEARN_MASTER);
    ui_say(b, "");
    str_cpy(ui.msg2, mlearn_prompt(), sizeof ui.msg2);
}
/* ui_input.c: OCT+ pressed while a knob waits: its binding is cleared, learning goes on. 1 if so (the press is taken) */
static int mlearn_clear_key(uint32_t pressed)
{
    uint32_t k, cc = 0;
    char b[28];
    if (!mlearn_on || !mlearn_want.on || ui.menu || !((pressed >> panel.btn[B_OCTUP]) & 1u))
        return 0;
    for (k = 0; k < MLEARN_N; k++)
        if (mlearn[k].cc && mlearn[k].track == mlearn_want.track && mlearn[k].pid == mlearn_want.pid) {
            cc = mlearn[k].cc;
            mlearn[k].cc = 0;                           /* (one byte: the MIDI handler sees it whole) */
            mlearn_dirty = 1;
        }
    mlearn_want.on = 0;
    mlearn_name(b, sizeof b, mlearn_want.track, mlearn_want.pid);
    ui_say(b, "");                                      /* "T1 CUTOFF", then "CC 85 CLEARED" */
    if (cc) {
        str_cpy(b, "CC ", sizeof b);
        fmt_int(b + 3, (int32_t)cc);
        str_cpy(b + str_len(b), " CLEARED", sizeof b - str_len(b));
    } else
        str_cpy(b, "HAS NO CC", sizeof b);
    str_cpy(ui.msg2, b, sizeof ui.msg2);
    return 1;
}
#endif
static void mlearn_bind(uint32_t cc)
{
    uint32_t k;
    char b[40];
    fm1_irq_off();
    for (k = 0; k < MLEARN_N; k++)                      /* the CC leaves its old knob, the knob its old CC */
        if (mlearn[k].cc == cc || (mlearn[k].cc && mlearn[k].track == mlearn_want.track && mlearn[k].pid == mlearn_want.pid))
            mlearn[k].cc = 0;
    for (k = 0; k < MLEARN_N && mlearn[k].cc; k++) ;
    if (k < MLEARN_N) {
        mlearn[k].track = mlearn_want.track;
        mlearn[k].pid = mlearn_want.pid;
        mlearn[k].cc = (uint8_t)cc;                     /* (the MIDI handler matches it from here) */
    }
    fm1_irq_on();
    mlearn_dirty = 1;                                   /* (settings_poll saves it) */
    if (k == MLEARN_N) {
        ui_message("LEARN FULL");
        return;
    }
    mlearn_want.on = 0;
    str_cpy(b, "CC ", sizeof b);
    fmt_int(b + 3, (int32_t)cc);
    str_cpy(b + str_len(b), " =", sizeof b - str_len(b));
    ui_say(b, "");                                      /* "CC 85 =", then "T1 CUTOFF" */
    mlearn_name(ui.msg2, sizeof ui.msg2, mlearn_want.track, mlearn_want.pid);
}
/* each UI pass (ui_input.c): a CC sent while a knob waits binds it */
static void mlearn_poll(void)
{
    int32_t cc = mlearn_seen;
    if (cc < 0)
        return;
    mlearn_seen = -1;
    if (mlearn_on && mlearn_want.on)
        mlearn_bind((uint32_t)cc);
}
/* each UI pass: while learning, the header says so once any other message is over (the knob waiting for its CC, else
 * MIDI LEARN ON); OCT- ends learning (ui_input.c, before the page sees it) */
static void mlearn_show(void)
{
    if (!mlearn_on || ui.msg_t || ui.menu)
        return;
    if (mlearn_want.on) {
        char b[28];
        mlearn_name(b, sizeof b, mlearn_want.track, mlearn_want.pid);
        ui_say(b, "");
        str_cpy(ui.msg2, mlearn_prompt(), sizeof ui.msg2);
    } else {
        ui_say("MIDI LEARN ON", "");
        str_cpy(ui.msg2, "OCT- ENDS IT", sizeof ui.msg2);
    }
}
static int mlearn_end_key(uint32_t pressed)             /* OCT- pressed while learning: learning ends. 1 if so */
{
    if (!mlearn_on || ui.menu || !((pressed >> panel.btn[B_OCTDN]) & 1u))
        return 0;
    mlearn_on = 0;
    mlearn_want.on = 0;
    ui.msg_t = 0;
    ui_message("LEARN ENDED");
    return 1;
}
/* the menu: learning starts (closing the menu), or every CC forgotten */
static void mlearn_start(void)
{
    mlearn_want.on = 0;
    mlearn_seen = -1;
    mlearn_on = 1;
    ui_message("LEARN: A KNOB");
}
static void mlearn_forget(void)
{
    fm1_irq_off();
    memset(mlearn, 0, sizeof mlearn);
    fm1_irq_on();
    mlearn_dirty = 1;
}
