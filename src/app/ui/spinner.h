// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/ui/native-window.h"

#define SPINNER_WIDTH 112.f
#define SPINNER_HEIGHT 34.f

/**
 * A whole number that can be typed or stepped with - and + buttons: an edit and an up-down control.
 * It tells its parent about changes with WM_HSCROLL, or with EN_KILLFOCUS for a number typed without
 * pressing Enter. Both should be answered with spinner_update().
 */
typedef struct {
	HWND edit;
	HWND upDown;
	int min;
	int max;
	int value;
} Spinner;

/** `spinner` has to stay where it is for as long as the window exists. */
void spinner_create(Spinner *spinner, HWND parent, int min, int max, int value);
void spinner_setFont(const Spinner *spinner, HFONT font);
void spinner_place(const Spinner *spinner, const NativeWindow *window, float x, float y);
/** Draws the frame that the two controls sit in, as part of the window. */
void spinner_draw(const Spinner *spinner, float x, float y);
/** Takes in what the edit says, corrected if it is out of range. @returns whether `value` changed */
bool spinner_update(Spinner *spinner);
