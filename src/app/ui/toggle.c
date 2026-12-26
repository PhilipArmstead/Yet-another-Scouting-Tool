// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "toggle.h"
#include "app/ui/canvas.h"
#include "app/ui/native-window.h"

#include <commctrl.h>

#define TOGGLE_TEXT_LENGTH 32
#define CHECK_SIZE 16.f

static bool isFocusShown(HWND toggle) {
	return GetFocus() == toggle && !(SendMessageW(toggle, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
}

static void drawCheckBox(HWND toggle, const char *text, const Box box) {
	const Palette *palette = canvas_getPalette();
	const float top = floorf((box.bottom - CHECK_SIZE) * .5f);
	const Box check = {0.f, top, CHECK_SIZE, top + CHECK_SIZE};
	const bool isChecked = toggle_isChecked(toggle);
	canvas_fillBox(check, 3.f, isChecked ? 0x3584e4ff : palette->control);
	canvas_strokeBox(check, 3.f, isChecked ? 0x1b6accff : palette->controlBorder);
	if (isChecked) {
		canvas_drawIcon(ICON_CHECK, 3.f, top + 4.f, 0xffffffff);
	}
	const Box label = {CHECK_SIZE + 4.f, 0.f, box.right, box.bottom};
	canvas_drawText(TEXT_LABEL, text, label, ALIGN_LEFT, palette->text);
	if (isFocusShown(toggle)) {
		canvas_strokeBox(box, 3.f, palette->focus);
	}
}

static void draw(HWND toggle, const Box box) {
	const Palette *palette = canvas_getPalette();
	char text[TOGGLE_TEXT_LENGTH];
	GetWindowTextA(toggle, text, sizeof(text)); // always ASCII
	if (!(GetWindowLongW(toggle, GWL_STYLE) & BS_PUSHLIKE)) {
		drawCheckBox(toggle, text, box);
		return;
	}

	Colour fill = 0x0000008c;
	Colour border = 0xffffff73;
	Colour colour = 0xf2f2f2ff;
	if (toggle_isChecked(toggle)) {
		fill = 0xf2f2f2ff;
		border = 0xffffffff;
		colour = 0x0b3d25ff;
	} else if (nativeWindow_isUnderMouse(toggle)) {
		fill = 0x000000a6;
		border = 0xffffffff;
	}
	if (isFocusShown(toggle)) {
		border = palette->link;
	}

	canvas_fillBox(box, 4.f, fill);
	canvas_strokeBox(box, 4.f, border);
	canvas_drawText(TEXT_TOGGLE, text, box, ALIGN_CENTRE, colour);
}

static LRESULT CALLBACK handleMessage(
	HWND toggle,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	(void)id;
	(void)data;
	if (nativeWindow_paintControl(toggle, message, wParam, draw)) {
		return 0;
	}
	nativeWindow_trackHover(toggle, message);
	switch (message) {
		case BM_SETSTATE:
		case BM_SETCHECK:
		case WM_SETFOCUS:
		case WM_KILLFOCUS:
		case WM_UPDATEUISTATE: {
			// Check boxes draw these straight away in Windows' own style, unless drawing is off
			const bool isVisible = GetWindowLongW(toggle, GWL_STYLE) & WS_VISIBLE;
			if (isVisible) {
				DefSubclassProc(toggle, WM_SETREDRAW, FALSE, 0);
			}
			const LRESULT result = DefSubclassProc(toggle, message, wParam, lParam);
			if (isVisible) {
				DefSubclassProc(toggle, WM_SETREDRAW, TRUE, 0);
				InvalidateRect(toggle, NULL, FALSE);
			}
			return result;
		}
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			if (nativeWindow_handleKey(GetParent(toggle), wParam)) {
				return 0;
			}
			break;
		default: break;
	}
	return DefSubclassProc(toggle, message, wParam, lParam);
}

static HWND create(HWND parent, const WORD id, const char *text, const bool isChecked, const DWORD style) {
	HWND toggle = CreateWindowA(
		"BUTTON",
		text,
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX | style,
		0,
		0,
		0,
		0,
		parent,
		(HMENU)(UINT_PTR)id,
		GetModuleHandleW(NULL),
		NULL);
	SetWindowSubclass(toggle, handleMessage, 0, 0);
	SendMessageW(toggle, BM_SETCHECK, isChecked ? BST_CHECKED : BST_UNCHECKED, 0);
	return toggle;
}

HWND toggle_create(HWND parent, const WORD id, const char *text, const bool isChecked) {
	return create(parent, id, text, isChecked, BS_PUSHLIKE);
}

HWND toggle_createCheckBox(HWND parent, const WORD id, const char *text, const bool isChecked) {
	return create(parent, id, text, isChecked, 0);
}

float toggle_measureCheckBox(const char *text) {
	return CHECK_SIZE + 4.f + canvas_measureText(TEXT_LABEL, text) + 4.f;
}

bool toggle_isChecked(HWND toggle) {
	return SendMessageW(toggle, BM_GETCHECK, 0, 0) == BST_CHECKED;
}
