// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/ui/canvas.h"
#include "app/ui/native-window.h"

/**
 * A drop-down list, which is a combo box drawn in the app's style. It tells its parent about a new
 * choice with CBN_SELCHANGE, and takes the CB_* messages like any other.
 */
HWND dropdown_create(HWND parent, WORD id);
void dropdown_addItem(HWND dropdown, const char *text);
void dropdown_place(HWND dropdown, const NativeWindow *window, Box box);
