// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <windows.h>

#define TOGGLE_WIDTH 44.f
#define TOGGLE_HEIGHT 22.f

/**
 * A check box that looks like a button, for turning a position on and off. It tells its parent about
 * clicks with BN_CLICKED, like any other.
 */
HWND toggle_create(HWND parent, WORD id, const char *text, bool isChecked);
bool toggle_isChecked(HWND toggle);
