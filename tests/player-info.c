// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#define MOCKS_MODE

#include "app/entities.h"
#include "app/helpers/ratings.h"
#include "app/mocks.h"
#include "app/ui.h"
#include "window-test.h"

#include <commctrl.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>


static bool isSelected(const Picture *picture, const RECT *role) {
	const int y = (role->top + role->bottom) / 2;
	return (picture->pixels[y * picture->width + role->left - 2] & 0xffffff) == canvas_getPalette()->roleSelected >> 8;
}

static HWND openWindowFor(Player player) {
	player.height = 185;
	player.weight = 78;
	getSortedRoleRatings(&player);
	ui_createPlayerInfoWindow(&player);
	return getNewestWindow()->handle;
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
	CHECK(countPixels(&picture, palette->card) > picture.width * picture.height / 2);
	CHECK(countPixels(&picture, palette->attributeHigh) > 1000);
	CHECK(countPixels(&picture, palette->attributeMid) > 1000);
	CHECK(countPixels(&picture, palette->rule) > 500);
	CHECK(countPixels(&picture, palette->title) > 50); // the edit's text

	// Clicking a role selects it and highlights its attributes; clicking it again changes nothing
	uint8_t roleCount = 0;
	Player vini = PLAYER_VINI;
	getSortedRoleRatings(&vini);
	while (roleCount < ROLE_COUNT && vini.ratings[roleCount].value != CANNOT_PLAY_ROLE) {
		++roleCount;
	}
	CHECK(roleCount >= 2);
	const int tipCount = (int)SendMessageW(tooltip, TTM_GETTOOLCOUNT, 0, 0);
	TOOLINFOW best = {.cbSize = sizeof(best), .hwnd = window, .uId = (UINT_PTR)(tipCount - roleCount)};
	TOOLINFOW worst = {.cbSize = sizeof(worst), .hwnd = window, .uId = (UINT_PTR)(tipCount - 1)};
	wchar_t tip[112];
	best.lpszText = worst.lpszText = tip;
	CHECK(SendMessageW(tooltip, TTM_GETTOOLINFOW, 0, (LPARAM)&best));
	CHECK(SendMessageW(tooltip, TTM_GETTOOLINFOW, 0, (LPARAM)&worst));
	CHECK(isSelected(&picture, &best.rect) && !isSelected(&picture, &worst.rect));
	const LPARAM onWorst = MAKELPARAM(worst.rect.left + 5, (worst.rect.top + worst.rect.bottom) / 2);
	SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, onWorst);
	Picture clicked = takePicture(window);
	savePicture(&clicked, directory, "role-clicked");
	CHECK(!isSelected(&clicked, &best.rect) && isSelected(&clicked, &worst.rect));
	const size_t attributesSize = (size_t)(picture.width * (best.rect.top - 10)) * sizeof(*picture.pixels);
	CHECK(memcmp(picture.pixels, clicked.pixels, attributesSize) != 0);
	freePicture(&picture);
	SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, onWorst);
	picture = takePicture(window);
	CHECK(memcmp(picture.pixels, clicked.pixels, (size_t)(picture.width * picture.height) * sizeof(*picture.pixels)) == 0);
	freePicture(&clicked);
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
	picture = takePicture(window);
	CHECK(isSelected(&picture, &worst.rect)); // the selected role stays selected
	freePicture(&picture);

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
	CHECK(countPixels(&picture, palette->card) > picture.width * picture.height / 2);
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
