/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The standalone app's quit (Cosmati only; clap_wrapper_standalone.patch declares the same struct under the same id):
 * before its window closes or the app quits, the standalone asks the plugin, which asks the user about unsaved work.
 * A DAW never asks: it keeps the project itself. */
#pragma once
#include <clap/clap.h>

static const char TESSERA_STANDALONE_QUIT[] = "tessera.standalone-quit/1";

typedef struct tessera_standalone_quit
{
    /* [main-thread] true: quit (nothing unsaved, saved, or DON'T SAVE); false: stay open (CANCEL, or the save not
     * made). Asks the user at most once a quit: after a true it answers true without asking */
    bool(CLAP_ABI *may_quit)(const clap_plugin_t *plugin);
    /* [main-thread] the music differs from the project last opened, saved or loaded (no question asked; tests) */
    bool(CLAP_ABI *unsaved)(const clap_plugin_t *plugin);
} tessera_standalone_quit_t;
