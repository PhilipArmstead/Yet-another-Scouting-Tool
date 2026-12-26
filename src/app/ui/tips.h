// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/ui/canvas.h"
#include "app/ui/native-window.h"

#include <commctrl.h>

#define TIPS_MAX 32

/** The tooltips of things a window draws itself. */
typedef struct {
	HWND tooltip;
	uint8_t count;
	struct {
		Box box;
		char text[112];
	} list[TIPS_MAX];
} Tips;

void tips_create(Tips *tips, const NativeWindow *window);
/** Records a tooltip for part of the content. Set `count` to 0 before recording them all afresh. */
__attribute__((format(printf, 3, 4))) void tips_add(Tips *tips, Box box, const char *format, ...);
/** Tells Windows where the recorded tooltips are. Call this whenever the content moves. */
void tips_place(const Tips *tips, const NativeWindow *window);
