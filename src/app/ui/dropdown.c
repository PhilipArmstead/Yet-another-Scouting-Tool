// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dropdown.h"

#include <commctrl.h>


#define ITEM_HEIGHT 32.f
#define ITEM_LENGTH 128
#define PADDING 10.f

static void drawItem(HWND dropdown, const WPARAM index, const Box box) {
	wchar_t wide[ITEM_LENGTH];
	char text[ITEM_LENGTH * 3];
	const LRESULT length = SendMessageW(dropdown, CB_GETLBTEXTLEN, index, 0);
	if (length == CB_ERR || length >= ITEM_LENGTH) {
		return;
	}
	SendMessageW(dropdown, CB_GETLBTEXT, index, (LPARAM)wide);
	WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, sizeof(text), NULL, NULL);
	canvas_drawText(TEXT_LABEL, text, box, ALIGN_LEFT, canvas_getPalette()->text);
}

static void draw(HWND dropdown, const Box box) {
	const Palette *palette = canvas_getPalette();
	canvas_fillBox(box, 5.f, nativeWindow_isUnderMouse(dropdown) ? palette->highlight : palette->control);
	canvas_strokeBox(box, 5.f, GetFocus() == dropdown ? palette->focus : palette->controlBorder);
	const LRESULT selected = SendMessageW(dropdown, CB_GETCURSEL, 0, 0);
	if (selected != CB_ERR) {
		drawItem(dropdown, (WPARAM)selected, (Box){PADDING, 0.f, box.right - 30.f, box.bottom});
	}
	canvas_drawIcon(ICON_CHEVRON, box.right - 23.f, box.bottom * .5f - 3.f, palette->text);
}

static LRESULT CALLBACK handleMessage(
	HWND dropdown,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	(void)id;
	(void)data;
	if (nativeWindow_paintControl(dropdown, message, wParam, draw)) {
		return 0;
	}
	nativeWindow_trackHover(dropdown, message);

	const Palette *palette = canvas_getPalette();
	switch (message) {
		case WM_DRAWITEM: { // from the open list
			const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *)lParam;
			const UINT dpi = GetDpiForWindow(dropdown);
			const Colour fill = item->itemState & ODS_SELECTED ? palette->highlight : palette->rowAlternate;
			if (item->itemID != (UINT)-1 && canvas_begin(item->hDC, &item->rcItem, dpi, fill)) {
				const float width = (float)(item->rcItem.right - item->rcItem.left) * 96.f / (float)dpi;
				drawItem(dropdown, item->itemID, (Box){PADDING, 0.f, width, ITEM_HEIGHT});
				canvas_end();
			}
			return TRUE;
		}
		case WM_CTLCOLORLISTBOX:
			SetDCBrushColor((HDC)wParam, canvas_toColorRef(palette->rowAlternate));
			return (LRESULT)GetStockObject(DC_BRUSH);
		case WM_MOUSEWHEEL: // scrolls the window, rather than changing the choice by accident
			if (!SendMessageW(dropdown, CB_GETDROPPEDSTATE, 0, 0)) {
				return SendMessageW(GetParent(dropdown), message, wParam, lParam);
			}
			break;
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN: {
			const bool isForList = wParam >= VK_PRIOR && wParam <= VK_DOWN; // with End, Home and the arrows
			if (!isForList && nativeWindow_handleKey(GetParent(dropdown), wParam)) {
				return 0;
			}
			break;
		}
		default: break;
	}

	const LRESULT result = DefSubclassProc(dropdown, message, wParam, lParam);
	switch (message) { // combo boxes draw over themselves in Windows' own style after these
		case CB_SETCURSEL:
		case CB_SHOWDROPDOWN:
		case WM_COMMAND:
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
		case WM_CHAR:
		case WM_SETFOCUS:
		case WM_KILLFOCUS:
		case WM_LBUTTONDOWN:
		case WM_LBUTTONUP:
		case WM_CAPTURECHANGED: InvalidateRect(dropdown, NULL, FALSE); break;
		default: break;
	}
	return result;
}

HWND dropdown_create(HWND parent, const WORD id) {
	HWND dropdown = CreateWindowW(
		L"COMBOBOX",
		NULL,
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS,
		0,
		0,
		0,
		0,
		parent,
		(HMENU)(UINT_PTR)id,
		GetModuleHandleW(NULL),
		NULL);
	SetWindowSubclass(dropdown, handleMessage, 0, 0);
	return dropdown;
}

void dropdown_addItem(HWND dropdown, const char *text) {
	wchar_t wide[ITEM_LENGTH];
	if (MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, ITEM_LENGTH) == 0) {
		wide[0] = L'\0'; // still added, so that the items' indices match their source
	}
	SendMessageW(dropdown, CB_ADDSTRING, 0, (LPARAM)wide);
}

void dropdown_place(HWND dropdown, const NativeWindow *window, const Box box) {
	const int width = nativeWindow_toPixels(window, box.right - box.left);
	const int height = nativeWindow_toPixels(window, box.bottom - box.top);
	RECT place;
	GetWindowRect(dropdown, &place);
	if (place.right - place.left != width || place.bottom - place.top != height) {
		// A combo box is as tall as its item plus a frame, which can only be found out by trying
		SendMessageW(dropdown, CB_SETITEMHEIGHT, 0, nativeWindow_toPixels(window, ITEM_HEIGHT));
		SendMessageW(dropdown, CB_SETITEMHEIGHT, (WPARAM)-1, height);
		GetWindowRect(dropdown, &place);
		SendMessageW(dropdown, CB_SETITEMHEIGHT, (WPARAM)-1, height * 2 - (place.bottom - place.top));
		SetWindowPos(dropdown, NULL, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	}
	SetWindowPos(
		dropdown,
		NULL,
		nativeWindow_toPixels(window, box.left),
		nativeWindow_toPixels(window, box.top - window->scroll),
		0,
		0,
		SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
