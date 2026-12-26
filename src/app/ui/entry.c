// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "entry.h"

#include <commctrl.h>


#define TEXT_HEIGHT 16.f

static LRESULT CALLBACK handleMessage(
	HWND entry,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	HWND parent = GetParent(entry);
	(void)id;
	(void)data;
	switch (message) {
		case WM_SETFOCUS:
		case WM_KILLFOCUS:
			InvalidateRect(parent, NULL, FALSE); // the frame changes colour
			if (message == WM_SETFOCUS && GetKeyState(VK_TAB) < 0) {
				PostMessageW(entry, EM_SETSEL, 0, -1);
			}
			break;
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			if (wParam == VK_RETURN) {
				SendMessageW(parent, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(entry), ENTRY_ENTERED), (LPARAM)entry);
				return 0;
			}
			// Home and End move around the text
			if (wParam != VK_HOME && wParam != VK_END && nativeWindow_handleKey(parent, wParam)) {
				return 0;
			}
			break;
		case WM_CHAR:
			// These did their work as key presses, and the edit would only beep at them
			if (wParam == '\t' || wParam == '\r' || wParam == VK_ESCAPE || wParam == 'W' - '@') {
				return 0;
			}
			break;
		default: break;
	}
	return DefSubclassProc(entry, message, wParam, lParam);
}

HWND entry_create(HWND parent, const WORD id, const DWORD style, const wchar_t *placeholder) {
	HWND entry = CreateWindowW(
		L"EDIT",
		L"",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | style,
		0,
		0,
		0,
		0,
		parent,
		(HMENU)(UINT_PTR)id,
		GetModuleHandleW(NULL),
		NULL);
	SetWindowSubclass(entry, handleMessage, 0, 0);
	if (placeholder != NULL) {
		SendMessageW(entry, EM_SETCUEBANNER, TRUE, (LPARAM)placeholder);
	}
	return entry;
}

void entry_setFont(HWND entry, HFONT font) {
	SendMessageW(entry, WM_SETFONT, (WPARAM)font, FALSE);
	SendMessageW(entry, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
}

void entry_place(HWND entry, const NativeWindow *window, const Box box, const float left, const float right) {
	const float top = floorf((box.top + box.bottom - TEXT_HEIGHT) * .5f);
	nativeWindow_placeControl(window, entry, (Box){box.left + left, top, box.right - right, top + TEXT_HEIGHT});
}

void entry_draw(HWND entry, const Box box, const Colour fill, const Colour border) {
	canvas_fillBox(box, 4.f, fill);
	canvas_strokeBox(box, 4.f, GetFocus() == entry ? canvas_getPalette()->focus : border);
}
