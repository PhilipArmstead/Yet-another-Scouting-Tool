// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/** Looks for clubs on another thread, which gives what it finds to playerSearch_showClubs(). */
void clubSearch_start(const char *searchValue);
/** Drops whatever is still being looked for. */
void clubSearch_cancel(void);
