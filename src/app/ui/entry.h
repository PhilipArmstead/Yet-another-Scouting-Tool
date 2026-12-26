// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/ui/canvas.h"
#include "app/ui/native-window.h"

/** What an entry tells its parent with WM_COMMAND when Enter is pressed, besides EN_CHANGE and the like. */
#define ENTRY_ENTERED 0x8001

/** An edit without a frame, for the parent to draw one around. `placeholder` may be NULL. */
HWND entry_create(HWND parent, WORD id, DWORD style, const wchar_t *placeholder);
void entry_setFont(HWND entry, HFONT font);
/** Puts the text inside `box`, `left` and `right` in from its sides. */
void entry_place(HWND entry, const NativeWindow *window, Box box, float left, float right);
/** Draws the frame, as part of the window. */
void entry_draw(HWND entry, Box box, Colour fill, Colour border);
