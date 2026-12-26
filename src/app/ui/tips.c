// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tips.h"

#include <stdarg.h>
#include <stdio.h>


void tips_create(Tips *tips, const NativeWindow *window) {
	const INITCOMMONCONTROLSEX controls = {.dwSize = sizeof(controls), .dwICC = ICC_BAR_CLASSES};
	InitCommonControlsEx(&controls);
	tips->tooltip = CreateWindowExW(
		WS_EX_TOPMOST,
		TOOLTIPS_CLASSW,
		NULL,
		WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		window->handle,
		NULL,
		GetModuleHandleW(NULL),
		NULL);
}

void tips_add(Tips *tips, const Box box, const char *format, ...) {
	if (tips->count == TIPS_MAX) {
		return;
	}
	tips->list[tips->count].box = box;
	va_list args;
	va_start(args, format);
	vsnprintf(tips->list[tips->count].text, sizeof(tips->list->text), format, args);
	va_end(args);
	++tips->count;
}

void tips_place(const Tips *tips, const NativeWindow *window) {
	// Windows keeps the text of each tip but wants its box moved whenever the content is
	for (uint8_t i = 0; i < TIPS_MAX; ++i) {
		TOOLINFOW tool = {.cbSize = sizeof(tool), .hwnd = window->handle, .uId = i};
		SendMessageW(tips->tooltip, TTM_DELTOOLW, 0, (LPARAM)&tool);
		if (i >= tips->count) {
			continue;
		}
		wchar_t text[ARRAYSIZE(tips->list->text)];
		MultiByteToWideChar(CP_UTF8, 0, tips->list[i].text, -1, text, ARRAYSIZE(text));
		const Box *box = &tips->list[i].box;
		tool.uFlags = TTF_SUBCLASS;
		tool.lpszText = text;
		tool.rect = (RECT){
			.left = nativeWindow_toPixels(window, box->left),
			.top = nativeWindow_toPixels(window, box->top - window->scroll),
			.right = nativeWindow_toPixels(window, box->right),
			.bottom = nativeWindow_toPixels(window, box->bottom - window->scroll),
		};
		SendMessageW(tips->tooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool);
	}
}
