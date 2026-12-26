// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "toggle.h"
#include "app/ui/button.h"
#include "app/ui/native-window.h"

#define TOGGLE_TEXT_LENGTH 32
#define CHECK_SIZE 16.f

static void drawCheckBox(HWND toggle, const char *text, const Box box) {
	const Palette *palette = canvas_getPalette();
	const float top = floorf((box.bottom - CHECK_SIZE) * .5f);
	const Box check = {0.f, top, CHECK_SIZE, top + CHECK_SIZE};
	const bool isRadio = (GetWindowLongW(toggle, GWL_STYLE) & BS_TYPEMASK) == BS_AUTORADIOBUTTON;
	const float radius = isRadio ? CHECK_SIZE * .5f : 3.f;
	const bool isChecked = toggle_isChecked(toggle);
	canvas_fillBox(check, radius, isChecked ? 0x3584e4ff : palette->control);
	canvas_strokeBox(check, radius, isChecked ? 0x1b6accff : palette->controlBorder);
	if (isChecked && isRadio) {
		canvas_fillBox((Box){5.f, top + 5.f, 11.f, top + 11.f}, 3.f, 0xffffffff);
	} else if (isChecked) {
		canvas_drawIcon(ICON_CHECK, 3.f, top + 4.f, 0xffffffff);
	}
	const Box label = {CHECK_SIZE + 4.f, 0.f, box.right, box.bottom};
	canvas_drawText((TextStyle)GetWindowLongPtrW(toggle, GWLP_USERDATA), text, label, ALIGN_LEFT, palette->text);
	if (button_isFocusShown(toggle)) {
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
	if (button_isFocusShown(toggle)) {
		border = palette->link;
	}

	canvas_fillBox(box, 4.f, fill);
	canvas_strokeBox(box, 4.f, border);
	canvas_drawText(TEXT_TOGGLE, text, box, ALIGN_CENTRE, colour);
}

static HWND create(HWND parent, const WORD id, const char *text, const bool isChecked, const DWORD style) {
	HWND toggle = CreateWindowA(
		"BUTTON",
		text,
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
		0,
		0,
		0,
		0,
		parent,
		(HMENU)(UINT_PTR)id,
		GetModuleHandleW(NULL),
		NULL);
	button_drawWith(toggle, draw);
	SendMessageW(toggle, BM_SETCHECK, isChecked ? BST_CHECKED : BST_UNCHECKED, 0);
	return toggle;
}

HWND toggle_create(HWND parent, const WORD id, const char *text, const bool isChecked) {
	return create(parent, id, text, isChecked, BS_AUTOCHECKBOX | BS_PUSHLIKE);
}

HWND toggle_createCheckBox(HWND parent, const WORD id, const char *text, const bool isChecked, const TextStyle style) {
	HWND toggle = create(parent, id, text, isChecked, BS_AUTOCHECKBOX);
	SetWindowLongPtrW(toggle, GWLP_USERDATA, style);
	return toggle;
}

HWND toggle_createRadio(HWND parent, const WORD id, const char *text, const bool isChecked, const bool isFirst) {
	HWND toggle = create(parent, id, text, isChecked, BS_AUTORADIOBUTTON | (isFirst ? WS_GROUP : 0));
	SetWindowLongPtrW(toggle, GWLP_USERDATA, TEXT_BODY);
	SendMessageW(toggle, BM_SETDONTCLICK, TRUE, 0); // or the focus alone would choose it
	return toggle;
}

float toggle_measureCheckBox(const char *text, const TextStyle style) {
	return CHECK_SIZE + 4.f + canvas_measureText(style, text) + 4.f;
}

bool toggle_isChecked(HWND toggle) {
	return SendMessageW(toggle, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void toggle_setChecked(HWND toggle, const bool isChecked) {
	SendMessageW(toggle, BM_SETCHECK, isChecked ? BST_CHECKED : BST_UNCHECKED, 0);
}
