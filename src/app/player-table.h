// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/ui/native-window.h"

/** Creates the list of search results in `window`, sorted by rating. */
void playerTable_create(const NativeWindow *window, WORD id);
void playerTable_destroy(void);
void playerTable_place(Box box);
/** Handles a WM_NOTIFY of the window. @returns whether it was the table's, with the answer in `result` */
bool playerTable_handleNotify(const NMHDR *notification, LRESULT *result);
/** Call this after the palette changes. */
void playerTable_refresh(void);

void playerTable_clear(void);
void playerTable_populate(void);
