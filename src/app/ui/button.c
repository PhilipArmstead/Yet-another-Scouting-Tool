// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "button.h"
#include "app/ui/native-window.h"

#include <commctrl.h>

#define TEXT_LENGTH 64
#define CHIP_CROSS_SIZE 10.f

static LRESULT CALLBACK handleMessage(
	HWND button,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR draw) {
	(void)id;
	if (nativeWindow_paintControl(button, message, wParam, (void (*)(HWND, Box))draw)) {
		return 0;
	}
	nativeWindow_trackHover(button, message);
	switch (message) {
		case BM_SETSTATE:
		case BM_SETCHECK:
		case WM_ENABLE:
		case WM_SETTEXT:
		case WM_SETFOCUS:
		case WM_KILLFOCUS:
		case WM_UPDATEUISTATE: {
			// Buttons draw these straight away in Windows' own style, unless drawing is off
			const bool isVisible = GetWindowLongW(button, GWL_STYLE) & WS_VISIBLE;
			if (isVisible) {
				DefSubclassProc(button, WM_SETREDRAW, FALSE, 0);
			}
			const LRESULT result = DefSubclassProc(button, message, wParam, lParam);
			if (isVisible) {
				DefSubclassProc(button, WM_SETREDRAW, TRUE, 0);
				InvalidateRect(button, NULL, FALSE);
			}
			return result;
		}
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			if (wParam == VK_RETURN) {
				SendMessageW(button, BM_CLICK, 0, 0);
				return 0;
			}
			if (
				(GetWindowLongW(button, GWL_STYLE) & BS_TYPEMASK) == BS_AUTORADIOBUTTON && wParam >= VK_LEFT &&
				wParam <= VK_DOWN) {
				HWND next = GetNextDlgGroupItem(GetParent(button), button, wParam == VK_LEFT || wParam == VK_UP);
				SetFocus(next);
				SendMessageW(next, BM_CLICK, 0, 0);
				return 0;
			}
			if (nativeWindow_handleKey(GetParent(button), wParam)) {
				return 0;
			}
			break;
		default: break;
	}
	return DefSubclassProc(button, message, wParam, lParam);
}

void button_drawWith(HWND button, void (*draw)(HWND button, Box box)) {
	SetWindowSubclass(button, handleMessage, 0, (DWORD_PTR)draw);
}

bool button_isFocusShown(HWND button) {
	return GetFocus() == button && !(SendMessageW(button, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
}

static void getText(HWND button, char text[TEXT_LENGTH * 3]) {
	wchar_t wide[TEXT_LENGTH];
	GetWindowTextW(button, wide, TEXT_LENGTH);
	WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, TEXT_LENGTH * 3, NULL, NULL);
}

static TextStyle getTextStyle(HWND button) {
	return GetWindowLongPtrW(button, GWLP_USERDATA) == BUTTON_FLAT ? TEXT_BODY : TEXT_NAME;
}

static void draw(HWND button, const Box box) {
	const Palette *palette = canvas_getPalette();
	const ButtonStyle style = (ButtonStyle)GetWindowLongPtrW(button, GWLP_USERDATA);
	const bool isHovered = nativeWindow_isUnderMouse(button);
	const bool isFocusShown = button_isFocusShown(button);
	char text[TEXT_LENGTH * 3];
	getText(button, text);

	float radius = 4.f;
	Box textBox = box;
	if (style == BUTTON_CHIP) {
		radius = 12.f;
		canvas_fillBox(box, radius, isHovered ? palette->buttonHover : palette->chip);
		textBox.left += 9.f;
		if (IsWindowEnabled(button)) {
			const float left = box.right - 25.f;
			textBox.right = left;
			canvas_drawIcon(ICON_CLOSE, left, (box.bottom - CHIP_CROSS_SIZE) * .5f, palette->separator);
		}
	} else if (isHovered && style != BUTTON_LINK) {
		canvas_fillBox(box, radius, palette->buttonHover);
	} else if (style == BUTTON_FRAMED) {
		canvas_fillBox(box, radius, palette->button);
	}
	if (isFocusShown || style == BUTTON_FRAMED || style == BUTTON_CHIP) {
		canvas_strokeBox(box, radius, isFocusShown ? palette->focus : palette->cardBorder);
	}

	const Colour colour = style == BUTTON_LINK ? palette->link : palette->text;
	canvas_drawText(getTextStyle(button), text, textBox, style == BUTTON_CHIP ? ALIGN_LEFT : ALIGN_CENTRE, colour);
}

HWND button_create(HWND parent, const WORD id, const char *text, const ButtonStyle style) {
	HWND button = CreateWindowW(
		L"BUTTON",
		NULL,
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
		0,
		0,
		0,
		0,
		parent,
		(HMENU)(UINT_PTR)id,
		GetModuleHandleW(NULL),
		NULL);
	SetWindowLongPtrW(button, GWLP_USERDATA, style);
	button_drawWith(button, draw);
	button_setText(button, text);
	return button;
}

void button_setText(HWND button, const char *text) {
	wchar_t wide[TEXT_LENGTH];
	if (MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, TEXT_LENGTH) > 0) {
		SetWindowTextW(button, wide);
	}
}

float button_measure(HWND button) {
	static const float paddings[] = {
		[BUTTON_FLAT] = 20.f,
		[BUTTON_FRAMED] = 18.f,
		[BUTTON_LINK] = 12.f,
		[BUTTON_CHIP] = 42.f, // with the cross
	};
	char text[TEXT_LENGTH * 3];
	getText(button, text);
	const float padding = IsWindowEnabled(button) ? paddings[GetWindowLongPtrW(button, GWLP_USERDATA)] : 18.f;
	return canvas_measureText(getTextStyle(button), text) + padding;
}
