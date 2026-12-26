// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/ui/canvas.h"

#include <windows.h>

typedef enum {
	BUTTON_FLAT, // no more than its text until the mouse is over it
	BUTTON_FRAMED,
	BUTTON_LINK,
	BUTTON_CHIP, // a filter that clicking takes away, or just a label if it is disabled
} ButtonStyle;

/** It tells its parent about clicks with BN_CLICKED, like any other. */
HWND button_create(HWND parent, WORD id, const char *text, ButtonStyle style);
void button_setText(HWND button, const char *text);
/** @returns the width that fits its text */
float button_measure(HWND button);

/** Has `draw` draw a button of any of Windows' kinds. It fills `box`, over what its parent draws there. */
void button_drawWith(HWND button, void (*draw)(HWND button, Box box));
/** @returns whether to show that the button has the focus, which is only once the keyboard is used */
bool button_isFocusShown(HWND button);
