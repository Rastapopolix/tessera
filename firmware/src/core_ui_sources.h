/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera's core, the shared include list (2 of 2): the FM-1's UI (drawn on whatever screen the HAL gives it), the
 * user presets and the projects (.tsp, project_tsp.c). After core_sources.h and a HAL (the FM-1's in melodee.c;
 * platform/core/host_hal.h everywhere else). With ANN_VER (MELODEE_ACCESS): the screen reader, announce.c first. */
#include "gfx.c"
#include "panel.c"
#include "ui.c"
#include "icons.c"
#include "ui_graph.c"
#include "page_random.c"
#include "ui_zones.c"               /* the screen's zones for a mouse (TESS_HAS_POINTER; else nothing) */
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"
#include "grid.c"                     /* a grid over the USB host (Tessera MIDI; else nothing) */
#include "scene.c"                    /* GLO > SCENES, a crossfader (Tessera MIDI; else nothing) */
#include "ui_tracks.c"               /* the TRACKS page, a second screen (TESS_SCR_COUNT > 1; else nothing) */
#include "ui_roll.c"                 /* NOTES' steps under a mouse (TESS_HAS_POINTER; else nothing) */
#ifdef ANN_VER
#include "ui_speak.c"
#endif
#include "upreset.c"
#include "project.c"
#include "tpl.c"                     /* the device templates (Tessera MIDI; else nothing) */
#include "fm6_store.c"
#include "generate.c"                /* GENERATE: a whole piece from a style and a seed (TESS_GENERATE; else nothing) */
