// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#define MOCKS_MODE

#include "app/entities.h"
#include "app/helpers/formatter.h"
#include "app/helpers/icons.h"
#include "app/helpers/ratings.h"
#include "app/helpers/vector.h"
#include "app/mocks.h"
#include "app/ui.h"
#include "app/ui/canvas.h"

#include <commctrl.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>


#define CHECK(condition)                                      \
	do {                                                        \
		if (!(condition)) {                                       \
			fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
			++failures;                                             \
		}                                                         \
	} while (0)

GameContext gameContext = {0};
static int failures = 0;

typedef struct {
	int width;
	int height;
	uint32_t *pixels; // 0x00RRGGBB
	HBITMAP bitmap;
	HDC dc;
} Picture;

// Draws the window as it would look on screen, wherever it is and whatever covers it
static Picture takePicture(HWND window) {
	RECT client;
	GetClientRect(window, &client);
	Picture picture = {.width = client.right, .height = client.bottom, .dc = CreateCompatibleDC(NULL)};
	const BITMAPINFO info = {
		.bmiHeader = {
			.biSize = sizeof(BITMAPINFOHEADER),
			.biWidth = picture.width,
			.biHeight = -picture.height,
			.biPlanes = 1,
			.biBitCount = 32,
		},
	};
	void *bits = NULL;
	picture.bitmap = CreateDIBSection(picture.dc, &info, DIB_RGB_COLORS, &bits, NULL, 0);
	picture.pixels = bits;
	SelectObject(picture.dc, picture.bitmap);
	SendMessageW(window, WM_PRINTCLIENT, (WPARAM)picture.dc, PRF_CLIENT);
	// WM_PRINT would draw the edit too, but offset by the window's frame
	HWND edit = FindWindowExW(window, NULL, L"EDIT", NULL);
	RECT place;
	GetWindowRect(edit, &place);
	MapWindowPoints(NULL, window, (POINT *)&place, 2);
	SetViewportOrgEx(picture.dc, place.left, place.top, NULL);
	SendMessageW(edit, WM_PRINTCLIENT, (WPARAM)picture.dc, PRF_CLIENT | PRF_ERASEBKGND);
	GdiFlush();
	return picture;
}

static void freePicture(const Picture *picture) {
	DeleteDC(picture->dc);
	DeleteObject(picture->bitmap);
}

static int countPixels(const Picture *picture, const Colour colour) {
	int count = 0;
	for (int i = 0; i < picture->width * picture->height; ++i) {
		count += (picture->pixels[i] & 0xffffff) == colour >> 8;
	}
	return count;
}

// Given a directory, the test leaves its pictures there to be looked at
static void savePicture(const Picture *picture, const char *directory, const char *name) {
	if (directory == NULL) {
		return;
	}
	char path[MAX_PATH];
	snprintf(path, sizeof(path), "%s/%s.bmp", directory, name);
	FILE *file = fopen(path, "wb");
	if (file == NULL) {
		return;
	}
	const DWORD size = (DWORD)(picture->width * picture->height) * 4;
	const BITMAPINFOHEADER info = {sizeof(info), picture->width, -picture->height, 1, 32, BI_RGB, size, 0, 0, 0, 0};
	const DWORD offset = sizeof(BITMAPFILEHEADER) + sizeof(info);
	const BITMAPFILEHEADER header = {.bfType = 0x4D42, .bfSize = offset + size, .bfOffBits = offset};
	fwrite(&header, sizeof(header), 1, file);
	fwrite(&info, sizeof(info), 1, file);
	fwrite(picture->pixels, size, 1, file);
	fclose(file);
}

static HWND openWindowFor(Player player) {
	player.height = 185;
	player.weight = 78;
	getSortedRoleRatings(&player);
	ui_createPlayerInfoWindow(&player);
	HWND window = NULL;
	while ((window = FindWindowExW(NULL, window, L"YastPlayerInfo", NULL)) != NULL) {
		if (GetWindowThreadProcessId(window, NULL) == GetCurrentThreadId()) {
			return window;
		}
	}
	return NULL;
}

static void setTheme(const bool isDark) {
	gameContext.options.darkMode = isDark;
	formatter_init();
}

int main(const int argc, char **argv) {
	const char *directory = argc > 1 ? argv[1] : NULL;
	Nation nations[251] = {[189] = PLAYER_BY_ID_NATION_1, [170] = PLAYER_BY_ID_NATION_2};
	gameContext.nations = nations;
	gameContext.nationCount = ARRAYSIZE(nations);
	Club *clubs = calloc(1126, sizeof(Club));
	clubs[1125] = PLAYER_BY_ID_CLUB;
	gameContext.clubs = clubs;
	gameContext.clubCount = 1126;
	setTheme(false);

	// The name can be read from its edit, accents and all
	HWND window = openWindowFor(PLAYER_VINI);
	CHECK(window != NULL);
	CHECK(vector_length(gameContext.windows) == 1);
	HWND edit = FindWindowExW(window, NULL, L"EDIT", NULL);
	wchar_t text[80] = {0};
	GetWindowTextW(edit, text, ARRAYSIZE(text));
	CHECK(wcscmp(text, L"Vinícius Júnior") == 0);
	CHECK(GetWindowLongW(edit, GWL_STYLE) & ES_READONLY);

	// Two flags, two shoes, a face and each role he can play have tooltips
	HWND tooltip = NULL;
	while ((tooltip = FindWindowExW(NULL, tooltip, TOOLTIPS_CLASSW, NULL)) != NULL && GetWindow(tooltip, GW_OWNER) != window) {
	}
	CHECK(tooltip != NULL);
	CHECK(SendMessageW(tooltip, TTM_GETTOOLCOUNT, 0, 0) >= 6);

	const Palette *palette = canvas_getPalette();
	Picture picture = takePicture(window);
	savePicture(&picture, directory, "light");
	CHECK(countPixels(&picture, palette->background) > picture.width * picture.height / 2);
	CHECK(countPixels(&picture, palette->attributeHigh) > 1000);
	CHECK(countPixels(&picture, palette->attributeMid) > 1000);
	CHECK(countPixels(&picture, palette->rule) > 500);
	CHECK(countPixels(&picture, palette->title) > 50); // the edit's text
	freePicture(&picture);

	// The cache's new copy of the player replaces the window's
	Player updated = PLAYER_VINI;
	strcpy(updated.commonName, "Somebody Else");
	getSortedRoleRatings(&updated);
	gameContext.players = &updated;
	gameContext.playerCount = 1;
	PlayerLookup lookup;
	CHECK(playerLookup_build(&lookup));
	ui_rebindPlayerInfoWindow(gameContext.windows[0], &lookup);
	playerLookup_destroy(&lookup);
	GetWindowTextW(edit, text, ARRAYSIZE(text));
	CHECK(wcscmp(text, L"Somebody Else") == 0);

	// Too short for its content, it scrolls: the name moves up, and the end is the end
	RECT before;
	GetWindowRect(edit, &before);
	SetWindowPos(window, NULL, 0, 0, 700, 400, SWP_NOMOVE | SWP_NOZORDER);
	GetWindowRect(edit, &before);
	SendMessageW(window, WM_VSCROLL, SB_BOTTOM, 0);
	RECT after;
	GetWindowRect(edit, &after);
	CHECK(after.top < before.top);
	SCROLLINFO scroll = {.cbSize = sizeof(scroll), .fMask = SIF_ALL};
	GetScrollInfo(window, SB_VERT, &scroll);
	CHECK(abs(scroll.nPos + (int)scroll.nPage - scroll.nMax - 1) <= 1);
	picture = takePicture(window);
	savePicture(&picture, directory, "scrolled");
	freePicture(&picture);

	SendMessageW(window, WM_CLOSE, 0, 0);
	CHECK(!IsWindow(window));
	CHECK(vector_length(gameContext.windows) == 0);

	setTheme(true);
	palette = canvas_getPalette();
	window = openWindowFor(PLAYER_JEFF);
	picture = takePicture(window);
	savePicture(&picture, directory, "dark");
	CHECK(countPixels(&picture, palette->background) > picture.width * picture.height / 2);
	CHECK(countPixels(&picture, palette->learnerFill) > 500);
	CHECK(countPixels(&picture, palette->prospectFill) > 500);
	freePicture(&picture);
	DestroyWindow(window);

	setTheme(false);
	window = openWindowFor(PLAYER_GK);
	picture = takePicture(window);
	savePicture(&picture, directory, "goalkeeper");
	freePicture(&picture);

	// As if it were dragged to a screen at 150%
	RECT place = {.left = 0, .top = 0, .right = 900, .bottom = 1100};
	SendMessageW(window, WM_DPICHANGED, MAKEWPARAM(144, 144), (LPARAM)&place);
	picture = takePicture(window);
	savePicture(&picture, directory, "goalkeeper-150");
	CHECK(countPixels(&picture, canvas_getPalette()->rule) > 1000);
	freePicture(&picture);
	DestroyWindow(window);

	free(clubs);
	return failures;
}
