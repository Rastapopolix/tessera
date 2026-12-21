/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio): MIDI LEARN, upstream Melodee 7bd7e4f
 * Copyright (C) 2026 Theo Dainis (melodee-tess): its Tessera form */
/* MIDI LEARN: a CC onto one knob's parameter (its central id, pid.h) of one track, whatever channel the CC comes on and
 * whatever page is shown. The MIDI handler sets it as the CC map does (midi_cc.c midi_pid: MOTION records it, cords add
 * on top); a learned CC no longer does what the fixed map gave it, MIDI CC IN OFF included (it was chosen). While
 * learning (MENU > MIDI LEARN) every CC only marks itself (mlearn_seen) for ui_learn.c. Up to MLEARN_N; the device's,
 * not a project's: kept in flash object OBJ_LEARN (project.c mlearn_load, settings_poll saves it when mlearn_dirty).
 * Included by seq.c after midi_cc.c.
 * MLEARN_PLUS (the plugin; the FM-1's MASTER is a pot, its image the same without): MASTER can be learned too, as the
 * parameter MLEARN_MASTER, and OCT+ clears the waiting knob's binding (ui_learn.c). */
#ifdef TESS_PLUGIN_IO
#define MLEARN_PLUS 1
#else
#define MLEARN_PLUS 0
#endif
#define MLEARN_N 16u
#define MLEARN_MASTER 0xFFF0u                            /* no parameter of pid.h's: MASTER, whatever the track (0) */
typedef struct { uint8_t cc, track; uint16_t pid; } mlearn_t;   /* cc 0: free */
static mlearn_t mlearn[MLEARN_N];
static uint8_t mlearn_dirty;                             /* changed since saved (main loop only) */
static volatile uint8_t mlearn_on;                       /* learning (the menu's MIDI LEARN until the menu again) */
static volatile int16_t mlearn_seen = -1;                /* learning: the last CC sent */
#if MLEARN_PLUS
static int16_t mlearn_master = -1;                       /* MASTER (0..1023) as a learned CC set it, for the front end to
                                                          * take (tess_core_master_learned); -1: none new */
#endif
static int mlearn_ok(uint32_t cc)                        /* not the CCs that play (wheel, data entry, pedal, RPN ..) */
{
    return cc != 0u && cc != 1u && cc != 6u && cc != 11u && cc != 32u && cc != 38u && cc != 64u &&
           (cc < 96u || cc > 101u) && cc < 120u;
}
/* midi_control.c: CC cc = value from any channel; 1 = taken */
static int mlearn_receive(uint32_t cc, uint32_t value)
{
    uint32_t k;
    if (!mlearn_ok(cc))
        return 0;
    if (mlearn_on) {
        mlearn_seen = (int16_t)cc;
        return 1;
    }
    for (k = 0; k < MLEARN_N; k++)
        if (mlearn[k].cc == cc) {
#if MLEARN_PLUS
            if (mlearn[k].pid == MLEARN_MASTER) {
                uint32_t m = (value * 1023u + 63u) / 127u;
                song.master_q12 = (m * m) >> 8;         /* (tess_core_master) */
                mlearn_master = (int16_t)m;
                return 1;
            }
#endif
            midi_pid(&trk[mlearn[k].track % NTRK], mlearn[k].pid, value, 127u);
            return 1;
        }
    return 0;
}
static uint32_t mlearn_count(void)
{
    uint32_t k, n = 0;
    for (k = 0; k < MLEARN_N; k++)
        n += mlearn[k].cc != 0u;
    return n;
}
