// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "toggle.h"
#include "app/ui/canvas.h"
#include "app/ui/native-window.h"

#include <commctrl.h>

#define TOGGLE_TEXT_LENGTH 8

static bool isUnderMouse(HWND toggle) {
	POINT mouse;
	RECT place;
	GetCursorPos(&mouse);
	GetWindowRect(toggle, &place);
	return PtInRect(&place, mouse) && WindowFromPoint(mouse) == toggle;
}

static void paint(HWND toggle, HDC dc) {
	RECT client;
	GetClientRect(toggle, &client);
	const UINT dpi = GetDpiForWindow(toggle);
	const Palette *palette = canvas_getPalette();
	if (!canvas_begin(dc, &client, dpi, palette->page)) {
		return;
	}

	Colour fill = 0x0000008c;
	Colour border = 0xffffff73;
	Colour colour = 0xf2f2f2ff;
	if (toggle_isChecked(toggle)) {
		fill = 0xf2f2f2ff;
		border = 0xffffffff;
		colour = 0x0b3d25ff;
	} else if (isUnderMouse(toggle)) {
		fill = 0x000000a6;
		border = 0xffffffff;
	}
	if (GetFocus() == toggle && !(SendMessageW(toggle, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
		border = palette->link;
	}

	char text[TOGGLE_TEXT_LENGTH];
	GetWindowTextA(toggle, text, sizeof(text)); // position codes are ASCII
	const Box box = {0.f, 0.f, (float)client.right * 96.f / (float)dpi, (float)client.bottom * 96.f / (float)dpi};
	canvas_fillBox(box, 4.f, fill);
	canvas_strokeBox(box, 4.f, border);
	canvas_drawText(TEXT_TOGGLE, text, box, ALIGN_CENTRE, colour);
	canvas_end();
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
	switch (message) {
		case WM_ERASEBKGND: return 1; // paint() covers everything
		case WM_PAINT: {
			PAINTSTRUCT ps;
			paint(toggle, BeginPaint(toggle, &ps));
			EndPaint(toggle, &ps);
			return 0;
		}
		case WM_PRINTCLIENT: paint(toggle, (HDC)wParam); return 0;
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
		case WM_MOUSEMOVE: {
			TRACKMOUSEEVENT track = {.cbSize = sizeof(track), .dwFlags = TME_QUERY};
			TrackMouseEvent(&track);
			if (track.hwndTrack != toggle || !(track.dwFlags & TME_LEAVE)) { // it has only just come in
				track = (TRACKMOUSEEVENT){.cbSize = sizeof(track), .dwFlags = TME_LEAVE, .hwndTrack = toggle};
				TrackMouseEvent(&track);
				InvalidateRect(toggle, NULL, FALSE);
			}
			break;
		}
		case WM_MOUSELEAVE: InvalidateRect(toggle, NULL, FALSE); break;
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

HWND toggle_create(HWND parent, const WORD id, const char *text, const bool isChecked) {
	HWND toggle = CreateWindowA(
		"BUTTON",
		text,
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX | BS_PUSHLIKE,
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

bool toggle_isChecked(HWND toggle) {
	return SendMessageW(toggle, BM_GETCHECK, 0, 0) == BST_CHECKED;
}
