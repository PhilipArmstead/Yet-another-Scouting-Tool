// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

void options_init(void);

/** Picks up edits to the options file. Cheap enough to call every second. */
void options_reloadIfChanged(void);
