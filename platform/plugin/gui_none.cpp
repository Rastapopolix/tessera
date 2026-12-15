/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* macOS: no plugin window yet (gui.h). The plugin offers none, and plays as in phase 0. */
#include "gui.h"

const char *Gui::api() { return nullptr; }
int Gui::screen_width() { return 0; }
std::unique_ptr<Gui> Gui::make(const clap_host_t *, GuiLink *) { return nullptr; }
int Gui::ask_save_on_quit(const std::string &) { return QUIT_DONT; }
bool Gui::save_dialog(const std::string &, std::string &) { return false; }
void Gui::tell(const std::string &) {}
