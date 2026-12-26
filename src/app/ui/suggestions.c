// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "suggestions.h"
#include "app/ui/canvas.h"

#include <commctrl.h>
#include <windowsx.h>


#define ITEM_HEIGHT 26.f
#define PADDING 10.f
#define TEXT_LENGTH 64
#define MAX_ROWS 12 // before it scrolls

static void getItem(HWND list, const int index, char text[TEXT_LENGTH * 3]) {
	wchar_t wide[TEXT_LENGTH];
	text[0] = '\0';
	const LRESULT length = SendMessageW(list, LB_GETTEXTLEN, (WPARAM)index, 0);
	if (length != LB_ERR && length < TEXT_LENGTH) {
		SendMessageW(list, LB_GETTEXT, (WPARAM)index, (LPARAM)wide);
		WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, TEXT_LENGTH * 3, NULL, NULL);
	}
}

static void paint(HWND list, HDC dc) {
	RECT client;
	GetClientRect(list, &client);
	const UINT dpi = GetDpiForWindow(list);
	const Palette *palette = canvas_getPalette();
	if (!canvas_begin(dc, &client, dpi, palette->rowAlternate)) {
		return;
	}
	const float scale = 96.f / (float)dpi;
	const int count = (int)SendMessageW(list, LB_GETCOUNT, 0, 0);
	const int selected = (int)SendMessageW(list, LB_GETCURSEL, 0, 0);
	for (int i = (int)SendMessageW(list, LB_GETTOPINDEX, 0, 0); i < count; ++i) {
		RECT place;
		SendMessageW(list, LB_GETITEMRECT, (WPARAM)i, (LPARAM)&place);
		if (place.top >= client.bottom) {
			break;
		}
		Box box = {0.f, (float)place.top * scale, (float)place.right * scale, (float)place.bottom * scale};
		if (i == selected) {
			canvas_fillBox(box, 0.f, palette->highlight);
		}
		char text[TEXT_LENGTH * 3];
		getItem(list, i, text);
		box.left = PADDING;
		canvas_drawText(TEXT_BODY, text, box, ALIGN_LEFT, palette->text);
	}
	canvas_end();
}

static void select(const Suggestions *suggestions, const int index) {
	if (index != (int)SendMessageW(suggestions->list, LB_GETCURSEL, 0, 0)) {
		SendMessageW(suggestions->list, WM_SETREDRAW, FALSE, 0); // or it draws the change its own way
		SendMessageW(suggestions->list, LB_SETCURSEL, (WPARAM)index, 0);
		SendMessageW(suggestions->list, WM_SETREDRAW, TRUE, 0);
		InvalidateRect(suggestions->list, NULL, FALSE);
	}
}

static void choose(const Suggestions *suggestions) {
	const LRESULT selected = SendMessageW(suggestions->list, LB_GETCURSEL, 0, 0);
	if (selected != LB_ERR) {
		const LRESULT index = SendMessageW(suggestions->list, LB_GETITEMDATA, (WPARAM)selected, 0);
		suggestions_hide(suggestions);
		suggestions->choose(index);
	}
}

/** Selects the item under the mouse. @returns whether there is one */
static bool selectAt(const Suggestions *suggestions, const LPARAM point) {
	const LRESULT item = SendMessageW(suggestions->list, LB_ITEMFROMPOINT, 0, point);
	if (HIWORD(item) != 0) { // outside the list
		return false;
	}
	select(suggestions, LOWORD(item));
	return true;
}

static LRESULT CALLBACK handleListMessage(
	HWND list,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	const Suggestions *suggestions = (const Suggestions *)data;
	(void)id;
	switch (message) {
		case WM_ERASEBKGND: return 1; // paint() covers everything
		case WM_PAINT: {
			PAINTSTRUCT ps;
			paint(list, BeginPaint(list, &ps));
			EndPaint(list, &ps);
			return 0;
		}
		case WM_PRINTCLIENT: paint(list, (HDC)wParam); return 0;
		case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
		case WM_MOUSEMOVE: selectAt(suggestions, lParam); return 0;
		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK: return 0; // the list would take the focus
		case WM_LBUTTONUP:
			if (selectAt(suggestions, lParam)) {
				choose(suggestions);
			}
			return 0;
		case WM_VSCROLL:
		case WM_MOUSEWHEEL: InvalidateRect(list, NULL, FALSE); break;
		default: break;
	}
	return DefSubclassProc(list, message, wParam, lParam);
}

static LRESULT CALLBACK handleEditMessage(
	HWND edit,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	const Suggestions *suggestions = (const Suggestions *)data;
	(void)id;
	if (message == WM_KILLFOCUS) {
		suggestions_hide(suggestions);
	}
	if (message == WM_KEYDOWN && GetWindowLongW(suggestions->list, GWL_STYLE) & WS_VISIBLE) {
		const int selected = (int)SendMessageW(suggestions->list, LB_GETCURSEL, 0, 0);
		const int count = (int)SendMessageW(suggestions->list, LB_GETCOUNT, 0, 0);
		switch (wParam) {
			case VK_DOWN: select(suggestions, min(selected + 1, count - 1)); return 0; // from none, the first
			case VK_UP: select(suggestions, max(selected - 1, 0)); return 0;
			case VK_ESCAPE: suggestions_hide(suggestions); return 0;
			case VK_RETURN:
				if (selected != LB_ERR) {
					choose(suggestions);
					return 0;
				}
				suggestions_hide(suggestions);
				break;
			default: break;
		}
	}
	return DefSubclassProc(edit, message, wParam, lParam);
}

void suggestions_create(Suggestions *suggestions, HWND edit, void (*chosen)(int64_t index)) {
	suggestions->edit = edit;
	suggestions->choose = chosen;
	suggestions->list = CreateWindowExW(
		WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
		L"LISTBOX",
		NULL,
		WS_POPUP | WS_BORDER | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
		0,
		0,
		0,
		0,
		GetAncestor(edit, GA_ROOT),
		NULL,
		GetModuleHandleW(NULL),
		NULL);
	SetWindowSubclass(suggestions->list, handleListMessage, 0, (DWORD_PTR)suggestions);
	SetWindowSubclass(edit, handleEditMessage, 1, (DWORD_PTR)suggestions);
}

void suggestions_clear(const Suggestions *suggestions) {
	SendMessageW(suggestions->list, LB_RESETCONTENT, 0, 0);
}

void suggestions_add(const Suggestions *suggestions, const char *text, const int64_t index) {
	wchar_t wide[TEXT_LENGTH];
	if (MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, TEXT_LENGTH) == 0) {
		return;
	}
	const LRESULT item = SendMessageW(suggestions->list, LB_ADDSTRING, 0, (LPARAM)wide);
	SendMessageW(suggestions->list, LB_SETITEMDATA, (WPARAM)item, index);
}

void suggestions_show(const Suggestions *suggestions, const NativeWindow *window, const Box box) {
	HWND list = suggestions->list;
	const int count = (int)SendMessageW(list, LB_GETCOUNT, 0, 0);
	if (count == 0) {
		suggestions_hide(suggestions);
		return;
	}

	float width = box.right - box.left;
	for (int i = 0; i < count; ++i) {
		char text[TEXT_LENGTH * 3];
		getItem(list, i, text);
		width = fmaxf(width, canvas_measureText(TEXT_BODY, text) + PADDING * 2.f + (count > MAX_ROWS ? 20.f : 0.f));
	}
	const int itemHeight = nativeWindow_toPixels(window, ITEM_HEIGHT);
	SendMessageW(list, LB_SETITEMHEIGHT, 0, itemHeight);
	POINT corner = {
		nativeWindow_toPixels(window, box.left),
		nativeWindow_toPixels(window, box.bottom - window->scroll + 2.f),
	};
	ClientToScreen(window->handle, &corner);
	SetWindowPos(
		list,
		HWND_TOP,
		corner.x,
		corner.y,
		nativeWindow_toPixels(window, width) + 2,
		itemHeight * min(count, MAX_ROWS) + 2, // with the border
		SWP_NOACTIVATE | SWP_SHOWWINDOW);
	nativeWindow_applyScrollBarTheme(list);
	InvalidateRect(list, NULL, FALSE);
}

void suggestions_hide(const Suggestions *suggestions) {
	ShowWindow(suggestions->list, SW_HIDE);
}
