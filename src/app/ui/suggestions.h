// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/ui/native-window.h"

/** The list that drops down below an edit while its user types, without taking the focus from it. */
typedef struct {
	HWND edit;
	HWND list;
	void (*choose)(int64_t index);
} Suggestions;

/** `choose` is given the index that suggestions_add() was. `suggestions` has to stay where it is. */
void suggestions_create(Suggestions *suggestions, HWND edit, void (*choose)(int64_t index));
void suggestions_clear(const Suggestions *suggestions);
void suggestions_add(const Suggestions *suggestions, const char *text, int64_t index);
/** Drops the list down below `box` of the edit's window, or hides it if it is empty. */
void suggestions_show(const Suggestions *suggestions, const NativeWindow *window, Box box);
void suggestions_hide(const Suggestions *suggestions);
