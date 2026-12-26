// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spinner.h"
#include "app/ui/entry.h"

#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#define EDIT_WIDTH 41.f // up to the first button
#define BUTTON_WIDTH 35.f
#define EDIT_PADDING 7.f
#define PAGE_STEP 5

static void drawButtons(HWND upDown, const Box box) {
	const Palette *palette = canvas_getPalette();
	const Spinner *spinner = (const Spinner *)GetWindowLongPtrW(upDown, GWLP_USERDATA);

	RECT client;
	POINT mouse;
	GetClientRect(upDown, &client);
	GetCursorPos(&mouse);
	ScreenToClient(upDown, &mouse);
	const int hovered = nativeWindow_isUnderMouse(upDown) ? mouse.x * 2 / max(client.right, 1) : -1;
	const float middle = box.bottom * .5f;
	for (int i = 0; i < 2; ++i) {
		const bool isEnabled = i == 0 ? spinner->value > spinner->min : spinner->value < spinner->max;
		const float left = BUTTON_WIDTH * (float)i;
		if (isEnabled && hovered == i) {
			canvas_fillBox((Box){left + 1.f, 0.f, left + BUTTON_WIDTH, box.bottom}, 3.f, palette->highlight);
		}
		canvas_fillBox((Box){left, 0.f, left + 1.f, box.bottom}, 0.f, palette->controlDivider);

		const Colour colour = isEnabled ? palette->text : palette->controlDivider;
		const float centre = left + 18.f;
		canvas_fillBox((Box){centre - 5.f, middle - 1.f, centre + 5.f, middle + 1.f}, 0.f, colour);
		if (i == 1) {
			canvas_fillBox((Box){centre - 1.f, middle - 5.f, centre + 1.f, middle + 5.f}, 0.f, colour);
		}
	}
}

static LRESULT CALLBACK handleButtonsMessage(
	HWND upDown,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	(void)id;
	(void)data;
	if (nativeWindow_paintControl(upDown, message, wParam, drawButtons)) {
		return 0;
	}
	nativeWindow_trackHover(upDown, message);
	return DefSubclassProc(upDown, message, wParam, lParam);
}

static void step(const Spinner *spinner, const int amount) {
	char text[12];
	snprintf(text, sizeof(text), "%d", max(spinner->min, min(spinner->value + amount, spinner->max)));
	SetWindowTextA(spinner->edit, text);
}

static LRESULT CALLBACK handleEditMessage(
	HWND edit,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	const Spinner *spinner = (const Spinner *)data;
	HWND parent = GetParent(edit);
	(void)id;
	switch (message) {
		case WM_SETFOCUS:
		case WM_KILLFOCUS: InvalidateRect(spinner->upDown, NULL, FALSE); break; // it covers part of the frame
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			switch (wParam) {
				case VK_UP:
				case VK_DOWN:
				case VK_PRIOR:
				case VK_NEXT:
				case VK_RETURN:
					SendMessageW(parent, WM_HSCROLL, SB_ENDSCROLL, (LPARAM)spinner->upDown); // takes in what was typed
					if (wParam != VK_RETURN) {
						const int amount = wParam == VK_UP || wParam == VK_DOWN ? 1 : PAGE_STEP;
						step(spinner, wParam == VK_UP || wParam == VK_PRIOR ? amount : -amount);
						SendMessageW(parent, WM_HSCROLL, SB_ENDSCROLL, (LPARAM)spinner->upDown);
					}
					return 0;
				default: break;
			}
			break;
		default: break;
	}
	return DefSubclassProc(edit, message, wParam, lParam);
}

void spinner_create(Spinner *spinner, HWND parent, const int min, const int max, const int value) {
	HINSTANCE instance = GetModuleHandleW(NULL);
	*spinner = (Spinner){.min = min, .max = max, .value = value};
	spinner->edit = entry_create(parent, 0, ES_NUMBER, NULL);
	SendMessageW(spinner->edit, EM_LIMITTEXT, 3, 0);

	const INITCOMMONCONTROLSEX controls = {.dwSize = sizeof(controls), .dwICC = ICC_UPDOWN_CLASS};
	InitCommonControlsEx(&controls);
	spinner->upDown = CreateWindowW(
		UPDOWN_CLASSW,
		NULL,
		WS_CHILD | WS_VISIBLE | UDS_HORZ | UDS_SETBUDDYINT | UDS_NOTHOUSANDS,
		0,
		0,
		0,
		0,
		parent,
		NULL,
		instance,
		NULL);
	const UDACCEL steady = {.nInc = 1};
	SendMessageW(spinner->upDown, UDM_SETACCEL, 1, (LPARAM)&steady);
	SendMessageW(spinner->upDown, UDM_SETBUDDY, (WPARAM)spinner->edit, 0);
	SendMessageW(spinner->upDown, UDM_SETRANGE32, (WPARAM)min, max);
	SendMessageW(spinner->upDown, UDM_SETPOS32, 0, value);
	SetWindowLongPtrW(spinner->upDown, GWLP_USERDATA, (LONG_PTR)spinner);
	SetWindowSubclass(spinner->upDown, handleButtonsMessage, 0, 0);
	SetWindowSubclass(spinner->edit, handleEditMessage, 1, (DWORD_PTR)spinner);
	step(spinner, 0);
}

void spinner_setFont(const Spinner *spinner, HFONT font) {
	entry_setFont(spinner->edit, font);
}

void spinner_place(const Spinner *spinner, const NativeWindow *window, const float x, const float y) {
	const float buttonsLeft = x + EDIT_WIDTH;
	const float bottom = y + SPINNER_HEIGHT;
	entry_place(spinner->edit, window, (Box){x, y, buttonsLeft, bottom}, EDIT_PADDING, 2.f);
	const Box buttons = {buttonsLeft, y + 1.f, buttonsLeft + BUTTON_WIDTH * 2.f, bottom - 1.f};
	nativeWindow_placeControl(window, spinner->upDown, buttons);
}

void spinner_draw(const Spinner *spinner, const float x, const float y) {
	const Palette *palette = canvas_getPalette();
	const Box box = {x, y, x + SPINNER_WIDTH, y + SPINNER_HEIGHT};
	entry_draw(spinner->edit, box, palette->control, palette->controlBorder);
}

bool spinner_update(Spinner *spinner) {
	char text[8];
	const int previous = spinner->value;
	if (GetWindowTextA(spinner->edit, text, sizeof(text)) > 0) {
		spinner->value = max(spinner->min, min(atoi(text), spinner->max));
	}

	char corrected[12];
	snprintf(corrected, sizeof(corrected), "%d", spinner->value);
	SendMessageW(spinner->upDown, UDM_SETPOS32, 0, spinner->value);
	if (strcmp(text, corrected) != 0) {
		SetWindowTextA(spinner->edit, corrected);
	}
	InvalidateRect(spinner->upDown, NULL, FALSE);

	return spinner->value != previous;
}
