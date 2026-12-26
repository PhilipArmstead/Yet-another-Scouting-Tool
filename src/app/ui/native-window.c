// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "native-window.h"
#include "app/helpers/vector.h"
#include "app/ui/canvas.h"
#include "core/logger.h"

#include <dwmapi.h>
#include <uxtheme.h>


#define WINDOW_CLASS L"YastWindow"
#define WINDOW_STYLE (WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VSCROLL)

#define LINE_SCROLL 40.f
#define MIN_HEIGHT 200.f

extern GameContext gameContext;

int nativeWindow_toPixels(const NativeWindow *window, const float dips) {
	return (int)lroundf(dips * (float)window->dpi / 96.f);
}

float nativeWindow_toDips(const NativeWindow *window, const int pixels) {
	return (float)pixels * 96.f / (float)window->dpi;
}

static void paint(NativeWindow *window, HDC dc) {
	RECT client;
	GetClientRect(window->handle, &client);
	const Palette *palette = canvas_getPalette();
	if (!canvas_begin(dc, &client, window->dpi, window->type->isPage ? palette->page : palette->card)) {
		return;
	}
	canvas_offset(0.f, -window->scroll);
	window->type->draw(window, nativeWindow_toDips(window, client.right));
	canvas_end();
}

void nativeWindow_arrange(NativeWindow *window) {
	RECT client;
	GetClientRect(window->handle, &client);
	window->type->draw(window, nativeWindow_toDips(window, client.right));

	const float viewHeight = nativeWindow_toDips(window, client.bottom);
	window->scroll = fmaxf(0.f, fminf(window->scroll, window->contentHeight - viewHeight));
	const SCROLLINFO scroll = {
		.cbSize = sizeof(scroll),
		.fMask = SIF_RANGE | SIF_PAGE | SIF_POS,
		.nMax = max(nativeWindow_toPixels(window, window->contentHeight) - 1, 0),
		.nPage = (UINT)client.bottom,
		.nPos = nativeWindow_toPixels(window, window->scroll),
	};
	// Showing or hiding the bar changes the client area, which comes back here through WM_SIZE
	SetScrollInfo(window->handle, SB_VERT, &scroll, TRUE);

	if (window->type->arrange != NULL) {
		window->type->arrange(window);
	}
	InvalidateRect(window->handle, NULL, FALSE);
}

static void scrollTo(NativeWindow *window, const float scroll) {
	window->scroll = scroll;
	nativeWindow_arrange(window);
}

static void onScrollBar(NativeWindow *window, const WORD request) {
	SCROLLINFO scroll = {.cbSize = sizeof(scroll), .fMask = SIF_ALL};
	GetScrollInfo(window->handle, SB_VERT, &scroll);
	const float page = nativeWindow_toDips(window, (int)scroll.nPage);
	switch (request) {
		case SB_LINEUP: scrollTo(window, window->scroll - LINE_SCROLL); break;
		case SB_LINEDOWN: scrollTo(window, window->scroll + LINE_SCROLL); break;
		case SB_PAGEUP: scrollTo(window, window->scroll - page); break;
		case SB_PAGEDOWN: scrollTo(window, window->scroll + page); break;
		case SB_THUMBTRACK: scrollTo(window, nativeWindow_toDips(window, scroll.nTrackPos)); break;
		case SB_TOP: scrollTo(window, 0.f); break;
		case SB_BOTTOM: scrollTo(window, window->contentHeight); break;
		default: break;
	}
}

static SIZE getFrameSize(const NativeWindow *window) {
	RECT frame = {0};
	AdjustWindowRectExForDpi(&frame, WINDOW_STYLE & ~(DWORD)WS_VSCROLL, FALSE, 0, window->dpi);
	return (SIZE){.cx = frame.right - frame.left, .cy = frame.bottom - frame.top};
}

/** Sizes the window to its content, with a scroll bar if that is taller than the window may be. */
static void fitToContent(NativeWindow *window) {
	window->type->draw(window, 0.f);
	const SIZE frame = getFrameSize(window);
	int width = nativeWindow_toPixels(window, window->contentWidth) + frame.cx;
	int height = nativeWindow_toPixels(window, window->contentHeight) + frame.cy;

	MONITORINFO monitor = {.cbSize = sizeof(monitor)};
	GetMonitorInfoW(MonitorFromWindow(window->handle, MONITOR_DEFAULTTONEAREST), &monitor);
	const RECT *work = &monitor.rcWork;
	int maxHeight = work->bottom - work->top;
	if (window->type->maxHeight > 0.f) {
		maxHeight = min(maxHeight, nativeWindow_toPixels(window, window->type->maxHeight));
	}
	if (height > maxHeight) {
		height = maxHeight;
		width += GetSystemMetricsForDpi(SM_CXVSCROLL, window->dpi);
	}

	if (window->type->openWidth > 0.f) {
		width = min(nativeWindow_toPixels(window, window->type->openWidth), work->right - work->left);
		height = min(nativeWindow_toPixels(window, window->type->openHeight), work->bottom - work->top);
	}

	// Windows cascades new windows without knowing how big they will be
	RECT place;
	GetWindowRect(window->handle, &place);
	const int x = max(work->left, min(place.left, work->right - width));
	const int y = max(work->top, min(place.top, work->bottom - height));
	SetWindowPos(window->handle, NULL, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
	// Once more, as the first may have been held wider by a scroll bar that it did away with
	SetWindowPos(window->handle, NULL, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void nativeWindow_applyScrollBarTheme(HWND control) {
	(void)SetWindowTheme(control, gameContext.options.darkMode ? L"DarkMode_Explorer" : L"Explorer", NULL);
}

static void applyTheme(const NativeWindow *window) {
	nativeWindow_applyScrollBarTheme(window->handle);
	// The documented attribute, then the number it had before Windows 10 2004
	const BOOL isDark = gameContext.options.darkMode;
	if (FAILED(DwmSetWindowAttribute(window->handle, 20, &isDark, sizeof(isDark)))) {
		(void)DwmSetWindowAttribute(window->handle, 19, &isDark, sizeof(isDark));
	}
}

/** Scrolls the window that the control is in, if it has to for all of the control to be seen. */
static void scrollIntoView(HWND control) {
	NativeWindow *window = (NativeWindow *)GetWindowLongPtrW(GetParent(control), GWLP_USERDATA);
	RECT client;
	RECT place;
	GetClientRect(window->handle, &client);
	GetWindowRect(control, &place);
	MapWindowPoints(NULL, window->handle, (POINT *)&place, 2);
	if (window->contentHeight > nativeWindow_toDips(window, client.bottom)) {
		if (place.top < 0) {
			scrollTo(window, window->scroll + nativeWindow_toDips(window, place.top) - LINE_SCROLL);
		} else if (place.bottom > client.bottom) {
			scrollTo(window, window->scroll + nativeWindow_toDips(window, place.bottom - client.bottom) + LINE_SCROLL);
		}
	}
}

bool nativeWindow_handleKey(HWND window, const WPARAM key) {
	HWND root = GetAncestor(window, GA_ROOT);
	if (key == VK_F4 && GetKeyState(VK_MENU) < 0) {
		PostQuitMessage(0);
		return true;
	}
	if ((key == 'W' || key == VK_F4) && GetKeyState(VK_CONTROL) < 0) {
		PostMessageW(root, WM_CLOSE, 0, 0);
		return true;
	}

	WPARAM request;
	switch (key) {
		case VK_UP: request = SB_LINEUP; break;
		case VK_DOWN: request = SB_LINEDOWN; break;
		case VK_PRIOR: request = SB_PAGEUP; break;
		case VK_NEXT: request = SB_PAGEDOWN; break;
		case VK_HOME: request = SB_TOP; break;
		case VK_END: request = SB_BOTTOM; break;
		case VK_TAB: {
			HWND focus = GetFocus();
			HWND next = GetNextDlgTabItem(root, focus == root ? NULL : focus, GetKeyState(VK_SHIFT) < 0);
			if (next != NULL) {
				// The outline around the focused control only shows once the keyboard is used
				SendMessageW(root, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
				SetFocus(next);
				scrollIntoView(next);
			}
			return true;
		}
		default: return false;
	}
	SendMessageW(window, WM_VSCROLL, request, 0);
	return true;
}

bool nativeWindow_isUnderMouse(HWND control) {
	POINT mouse;
	GetCursorPos(&mouse);
	return WindowFromPoint(mouse) == control;
}

void nativeWindow_trackHover(HWND control, const UINT message) {
	if (message == WM_MOUSEMOVE) {
		TRACKMOUSEEVENT track = {.cbSize = sizeof(track), .dwFlags = TME_LEAVE, .hwndTrack = control};
		TrackMouseEvent(&track);
	}
	if (message == WM_MOUSEMOVE || message == WM_MOUSELEAVE) {
		InvalidateRect(control, NULL, FALSE);
	}
}

static void paintControl(HWND control, HDC dc, void (*draw)(HWND control, Box box)) {
	NativeWindow *window = (NativeWindow *)GetWindowLongPtrW(GetParent(control), GWLP_USERDATA);
	RECT client;
	GetClientRect(control, &client);
	if (window != NULL && canvas_begin(dc, &client, window->dpi, canvas_getPalette()->page)) {
		// Children can't be see-through, so what is behind them is drawn again
		POINT corner = {0};
		RECT behind;
		MapWindowPoints(control, window->handle, &corner, 1);
		GetClientRect(window->handle, &behind);
		canvas_offset(-nativeWindow_toDips(window, corner.x), -nativeWindow_toDips(window, corner.y) - window->scroll);
		window->type->draw(window, nativeWindow_toDips(window, behind.right));
		canvas_offset(0.f, 0.f);
		draw(control, (Box){0.f, 0.f, nativeWindow_toDips(window, client.right), nativeWindow_toDips(window, client.bottom)});
		canvas_end();
	}
}

bool nativeWindow_paintControl(
	HWND control,
	const UINT message,
	const WPARAM wParam,
	void (*draw)(HWND control, Box box)) {
	switch (message) {
		case WM_ERASEBKGND: return true; // drawing covers everything
		case WM_PAINT: {
			PAINTSTRUCT ps;
			paintControl(control, BeginPaint(control, &ps), draw);
			EndPaint(control, &ps);
			return true;
		}
		case WM_PRINTCLIENT: paintControl(control, (HDC)wParam, draw); return true;
		default: return false;
	}
}

void nativeWindow_placeControl(const NativeWindow *window, HWND control, const Box box) {
	const int left = nativeWindow_toPixels(window, box.left);
	const int top = nativeWindow_toPixels(window, box.top - window->scroll);
	SetWindowPos(
		control,
		NULL,
		left,
		top,
		nativeWindow_toPixels(window, box.right) - left,
		nativeWindow_toPixels(window, box.bottom - window->scroll) - top,
		SWP_NOZORDER | SWP_NOACTIVATE);
}

HFONT nativeWindow_createFont(const NativeWindow *window, const wchar_t *family, const float size, const int weight) {
	return CreateFontW(
		-nativeWindow_toPixels(window, size),
		0,
		0,
		0,
		weight,
		FALSE,
		FALSE,
		FALSE,
		DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS,
		CLEARTYPE_QUALITY,
		VARIABLE_PITCH | FF_SWISS,
		family);
}

LRESULT nativeWindow_colourEdit(HDC dc, const Colour text, const Colour background) {
	SetTextColor(dc, canvas_toColorRef(text));
	SetBkColor(dc, canvas_toColorRef(background));
	SetDCBrushColor(dc, canvas_toColorRef(background));
	return (LRESULT)GetStockObject(DC_BRUSH);
}

static void destroy(NativeWindow *window) {
	for (uint64_t i = 0; i < vector_length(gameContext.windows); ++i) {
		if (gameContext.windows[i].data == window) {
			WindowContext out;
			vector_splice(gameContext.windows, i, &out);
			break;
		}
	}
	if (window->type->destroy != NULL) {
		window->type->destroy(window);
	}
}

static LRESULT CALLBACK handleMessage(HWND handle, const UINT message, const WPARAM wParam, const LPARAM lParam) {
	NativeWindow *window = (NativeWindow *)GetWindowLongPtrW(handle, GWLP_USERDATA);
	if (window == NULL) { // still being created
		return DefWindowProcW(handle, message, wParam, lParam);
	}

	LRESULT result = 0;
	if (
		window->type->handleMessage != NULL &&
		window->type->handleMessage(window, message, wParam, lParam, &result)) {
		return result;
	}

	switch (message) {
		case WM_ERASEBKGND: return 1; // paint() covers everything
		case WM_PAINT: {
			PAINTSTRUCT ps;
			paint(window, BeginPaint(handle, &ps));
			EndPaint(handle, &ps);
			return 0;
		}
		case WM_PRINTCLIENT: paint(window, (HDC)wParam); return 0;
		case WM_SIZE:
			if (wParam != SIZE_MINIMIZED) {
				nativeWindow_arrange(window);
			}
			return 0;
		case WM_GETMINMAXINFO: {
			const SIZE frame = getFrameSize(window);
			POINT *smallest = &((MINMAXINFO *)lParam)->ptMinTrackSize;
			smallest->x = nativeWindow_toPixels(window, window->contentWidth) + frame.cx;
			if (GetWindowLongW(handle, GWL_STYLE) & WS_VSCROLL) {
				smallest->x += GetSystemMetricsForDpi(SM_CXVSCROLL, window->dpi);
			}
			smallest->y = nativeWindow_toPixels(window, MIN_HEIGHT) + frame.cy;
			return 0;
		}
		case WM_DPICHANGED: {
			const RECT *place = (const RECT *)lParam;
			window->dpi = LOWORD(wParam);
			SetWindowPos(
				handle,
				NULL,
				place->left,
				place->top,
				place->right - place->left,
				place->bottom - place->top,
				SWP_NOZORDER | SWP_NOACTIVATE);
			nativeWindow_arrange(window);
			return 0;
		}
		case WM_VSCROLL: onScrollBar(window, LOWORD(wParam)); return 0;
		case WM_MOUSEWHEEL:
			scrollTo(window, window->scroll - (float)GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA * LINE_SCROLL * 2.f);
			return 0;
		case WM_LBUTTONDOWN: SetFocus(GetAncestor(handle, GA_ROOT)); return 0; // takes it off the controls
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			if (nativeWindow_handleKey(handle, wParam)) {
				return 0;
			}
			break;
		case WM_NCDESTROY:
			SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
			destroy(window);
			break;
		default: break;
	}
	return DefWindowProcW(handle, message, wParam, lParam);
}

static bool registerWindowClass(void) {
	static bool isRegistered = false;
	if (!isRegistered) {
		const WNDCLASSW windowClass = {
			.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS,
			.lpfnWndProc = handleMessage,
			.hInstance = GetModuleHandleW(NULL),
			.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1)),
			.hCursor = LoadCursorW(NULL, IDC_ARROW),
			.lpszClassName = WINDOW_CLASS,
		};
		isRegistered = RegisterClassW(&windowClass) != 0;
	}
	return isRegistered;
}

bool nativeWindow_create(NativeWindow *window, const NativeWindowType *type) {
	HWND handle = NULL;
	if (registerWindowClass()) {
		handle = CreateWindowW(
			WINDOW_CLASS,
			L"Yet another Scouting Tool",
			WINDOW_STYLE,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			NULL,
			NULL,
			GetModuleHandleW(NULL),
			NULL);
	}
	if (handle == NULL) {
		LOG_ERROR("Could not open a window (%lu)", GetLastError());
		return false;
	}

	window->type = type;
	window->handle = handle;
	window->dpi = GetDpiForWindow(handle);
	return true;
}

bool nativeWindow_createChild(NativeWindow *window, const NativeWindowType *type, HWND parent) {
	window->type = type;
	window->dpi = GetDpiForWindow(parent);
	window->handle = CreateWindowExW(
		WS_EX_CONTROLPARENT,
		WINDOW_CLASS,
		NULL,
		WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_VSCROLL,
		0,
		0,
		0,
		0,
		parent,
		NULL,
		GetModuleHandleW(NULL),
		NULL);
	if (window->handle == NULL) {
		LOG_ERROR("Could not create part of a window (%lu)", GetLastError());
		return false;
	}
	SetWindowLongPtrW(window->handle, GWLP_USERDATA, (LONG_PTR)window);
	return true;
}

void nativeWindow_open(NativeWindow *window, const WindowType type) {
	SetWindowLongPtrW(window->handle, GWLP_USERDATA, (LONG_PTR)window);
	SendMessageW(window->handle, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);

	const WindowContext context = {.type = type, .data = window};
	vector_push(gameContext.windows, context);
	fitToContent(window);
	nativeWindow_refresh(window);
	ShowWindow(window->handle, SW_SHOWNORMAL);
	SetForegroundWindow(window->handle);
}

void nativeWindow_refresh(NativeWindow *window) {
	applyTheme(window);
	nativeWindow_arrange(window);

	// New data can need more room, such as a longer name
	RECT client;
	GetClientRect(window->handle, &client);
	if (nativeWindow_toDips(window, client.right) + 1.f < window->contentWidth) {
		fitToContent(window);
	}
	RedrawWindow(window->handle, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}
