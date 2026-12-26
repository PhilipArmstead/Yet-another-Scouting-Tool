// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/ui/canvas.h"

#include <stdbool.h>
#include <windows.h>

#define TOGGLE_WIDTH 44.f
#define TOGGLE_HEIGHT 22.f

/**
 * A check box that looks like a button, for turning a position on and off. It tells its parent about
 * clicks with BN_CLICKED, like any other.
 */
HWND toggle_create(HWND parent, WORD id, const char *text, bool isChecked);
/** The same with a box to tick beside its text. */
HWND toggle_createCheckBox(HWND parent, WORD id, const char *text, bool isChecked, TextStyle style);
/** One of several to choose between. The group ends at the next control with WS_GROUP. */
HWND toggle_createRadio(HWND parent, WORD id, const char *text, bool isChecked, bool isFirst);
/** @returns the width to give a check box or a radio button */
float toggle_measureCheckBox(const char *text, TextStyle style);
bool toggle_isChecked(HWND toggle);
/** Doesn't tell the parent. */
void toggle_setChecked(HWND toggle, bool isChecked);
