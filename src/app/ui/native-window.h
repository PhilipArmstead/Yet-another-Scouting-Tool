// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/types.h"
#include "app/ui/canvas.h"

#include <windows.h>


typedef struct NativeWindow NativeWindow;

/** What sets one kind of window apart. All but `draw` may be NULL. */
typedef struct {
	/**
	 * Draws the content for a window `width` wide, and sets the window's contentWidth and
	 * contentHeight. Also called outside canvas_begin(), just to set them.
	 */
	void (*draw)(NativeWindow *window, float width);
	/** Moves the window's controls to suit its size, scale and scroll. */
	void (*arrange)(NativeWindow *window);
	/** @returns whether it handled the message, with the answer in `result` */
	bool (*handleMessage)(NativeWindow *window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT *result);
	/** Frees the window's memory, `window` included. */
	void (*destroy)(NativeWindow *window);
	float openWidth; // that it opens with, or 0 for as wide and as tall as its content
	float openHeight;
	float maxHeight; // that it opens with, or 0 for as tall as the screen
	bool isPage;		 // whether the background is the page's rather than a card's
} NativeWindowType;

/**
 * A top-level window that scrolls and draws itself with the canvas. Goes first in the struct of each
 * kind of window, which is also what WindowContext.data points to. Sizes are in canvas units.
 */
struct NativeWindow {
	const NativeWindowType *type;
	HWND handle;
	UINT dpi;
	float contentWidth; // the narrowest the content fits in
	float contentHeight;
	float scroll;
};

/** Creates the window without showing it. On failure `window` is still the caller's to free. */
bool nativeWindow_create(NativeWindow *window, const NativeWindowType *type);
/** The same for a part of another window that scrolls by itself. It is visible from the start. */
bool nativeWindow_createChild(NativeWindow *window, const NativeWindowType *type, HWND parent);
/** Adds the window to the app's list, fits it to its content and shows it. */
void nativeWindow_open(NativeWindow *window, WindowType type);
/** Call this after the data or the palette changes. */
void nativeWindow_refresh(NativeWindow *window);
/** Fits the scroll bar and the controls to the window's size, and redraws it but not the controls. */
void nativeWindow_arrange(NativeWindow *window);

int nativeWindow_toPixels(const NativeWindow *window, float dips);
float nativeWindow_toDips(const NativeWindow *window, int pixels);

/**
 * Handles the keys that work the same whichever of the window's controls has the focus. The controls
 * pass theirs here.
 *
 * @returns whether it was one of them
 */
bool nativeWindow_handleKey(HWND window, WPARAM key);

// For the controls, which are Windows' own but drawn in the app's style

bool nativeWindow_isUnderMouse(HWND control);
/** Redraws the control as the mouse moves over it and leaves. Pass it every message. */
void nativeWindow_trackHover(HWND control, UINT message);
/**
 * Has `draw` draw all of the control, which fills `box`, over what its parent draws there.
 *
 * @returns whether the message was about that
 */
bool nativeWindow_paintControl(HWND control, UINT message, WPARAM wParam, void (*draw)(HWND control, Box box));
/** Moves a control to a place in the content, and so scrolls with it. */
void nativeWindow_placeControl(const NativeWindow *window, HWND control, Box box);
void nativeWindow_applyScrollBarTheme(HWND control);
/** For the text GDI draws: that of edits. The caller deletes it. */
HFONT nativeWindow_createFont(const NativeWindow *window, const wchar_t *family, float size, int weight);
/** @returns the answer to WM_CTLCOLOREDIT and WM_CTLCOLORSTATIC */
LRESULT nativeWindow_colourEdit(HDC dc, Colour text, Colour background);
