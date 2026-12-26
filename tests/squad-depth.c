// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#define MOCKS_MODE

#include "app/helpers/ratings.h"
#include "app/mocks.h"
#include "app/player.h"
#include "app/ui.h"
#include "types/position.h"
#include "window-test.h"

#include <commctrl.h>
#include <string.h>

#define PLAYER_COUNT 60

static uint32_t openedPlayer = 0;

void ui_createPlayerInfoWindow(const Player *player) {
	openedPlayer = player->uid;
}

uint8_t player_getAge(const Date dateOfBirth) {
	return (uint8_t)dateOfBirth.days;
}

// Points at a card's row, given its column, its top and the row's index
static LPARAM getRowPoint(const NativeWindow *window, const int column, const float cardTop, const int row) {
	const float x = 62.f + 323.f * (float)column + 60.f;
	const float y = cardTop + 79.f + 43.f * (float)row + 20.f - window->scroll;
	return MAKELPARAM(nativeWindow_toPixels(window, x), nativeWindow_toPixels(window, y));
}

static void doubleClick(const NativeWindow *window, const LPARAM point) {
	openedPlayer = 0;
	SendMessageW(window->handle, WM_LBUTTONDBLCLK, 0, point);
}

int main(const int argc, char **argv) {
	const char *directory = argc > 1 ? argv[1] : NULL;
	setTheme(false);

	// Two goalkeepers, no defenders, and more attackers than fit
	static Player players[PLAYER_COUNT];
	uint32_t *playerIds = NULL;
	for (uint32_t i = 0; i < PLAYER_COUNT; ++i) {
		players[i] = i < 2 ? PLAYER_GK : (i % 2 ? PLAYER_VINI : PLAYER_JEFF);
		players[i].uid = i + 1;
		players[i].dateOfBirth.days = (uint16_t)(16 + i % 20);
		players[i].attributes[ATTR_PAC] = (uint8_t)(20 + i);
		players[i].attributes[ATTR_REF] = (uint8_t)(20 + i);
		getSortedRoleRatings(&players[i]);
		vector_push(playerIds, i);
	}
	gameContext.players = players;
	gameContext.playerCount = PLAYER_COUNT;
	SharedPointer results = {.data = playerIds, .refCount = 1};
	gameContext.searchResults = &results;

	ui_createSquadDepthWindow();
	CHECK(vector_length(gameContext.windows) == 1);
	CHECK(gameContext.windows[0].type == WINDOW_SQUAD_DEPTH);
	NativeWindow *window = getNewestWindow();
	const float fullHeight = window->contentHeight;
	CHECK(window->contentWidth == 1071.f);
	const Palette *palette = canvas_getPalette();
	Picture picture = takePicture(window->handle);
	savePicture(&picture, directory, "depth-light");
	CHECK(countPixels(&picture, palette->header) > 20000);
	CHECK(countPixels(&picture, palette->rowBorder) > 500);
	freePicture(&picture);

	// The better goalkeeper is first, and there is no third
	doubleClick(window, getRowPoint(window, 0, 158.f, 0));
	CHECK(openedPlayer == 2);
	doubleClick(window, getRowPoint(window, 0, 158.f, 1));
	CHECK(openedPlayer == 1);
	doubleClick(window, getRowPoint(window, 0, 158.f, 2));
	CHECK(openedPlayer == 0);
	doubleClick(window, getRowPoint(window, 1, 158.f, 0)); // left-backs
	CHECK(openedPlayer == 0);

	// The row under the mouse lights up, until the mouse leaves
	SendMessageW(window->handle, WM_MOUSEMOVE, 0, getRowPoint(window, 0, 158.f, 0));
	picture = takePicture(window->handle);
	savePicture(&picture, directory, "depth-hover");
	CHECK(countPixels(&picture, palette->rowHover) > 5000);
	freePicture(&picture);
	SendMessageW(window->handle, WM_MOUSELEAVE, 0, 0);
	picture = takePicture(window->handle);
	CHECK(countPixels(&picture, palette->rowHover) == 0);
	freePicture(&picture);

	// With all but the strikers switched off, theirs is the only card, of the 20 best
	HWND toggles[9];
	for (int i = 0; i < 9; ++i) {
		toggles[i] = GetDlgItem(window->handle, i);
		CHECK(toggles[i] != NULL);
		if (i < 8) {
			SendMessageW(toggles[i], BM_CLICK, 0, 0);
		}
	}
	CHECK(fabsf(window->contentHeight - (158.f + 80.f + 43.f * 20.f + 56.f)) < 1.f);
	CHECK(window->contentHeight < fullHeight);
	CHECK(window->contentWidth == 1071.f);
	picture = takePicture(window->handle);
	savePicture(&picture, directory, "depth-strikers");
	freePicture(&picture);

	// Scrolling takes the toggles along
	RECT before;
	RECT after;
	GetWindowRect(toggles[0], &before);
	SendMessageW(window->handle, WM_KEYDOWN, VK_NEXT, 0);
	GetWindowRect(toggles[0], &after);
	CHECK(after.top < before.top && window->scroll > 0.f);
	SendMessageW(window->handle, WM_KEYDOWN, VK_HOME, 0);
	CHECK(window->scroll == 0.f);

	// Tab goes round the toggles, whose keys still work for the window
	SetFocus(window->handle);
	SendMessageW(window->handle, WM_KEYDOWN, VK_TAB, 0);
	CHECK(GetFocus() == toggles[0]);
	SendMessageW(toggles[0], WM_KEYDOWN, VK_TAB, 0);
	CHECK(GetFocus() == toggles[1]);
	SendMessageW(toggles[1], WM_KEYDOWN, VK_SPACE, 0);
	SendMessageW(toggles[1], WM_KEYUP, VK_SPACE, 0);
	CHECK(SendMessageW(toggles[1], BM_GETCHECK, 0, 0) == BST_CHECKED);
	SendMessageW(toggles[1], WM_KEYDOWN, VK_END, 0);
	CHECK(window->scroll > 0.f);
	SendMessageW(toggles[1], WM_KEYDOWN, VK_HOME, 0);

	// New data reorders the players: the first goalkeeper is now the better one, and has a long name
	SendMessageW(toggles[0], BM_CLICK, 0, 0);
	players[0].attributes[ATTR_REF] = 100;
	getSortedRoleRatings(&players[0]);
	strcpy(players[0].commonName, "Yamanalage Lakshitha Jayathunga");
	PlayerLookup lookup;
	CHECK(playerLookup_build(&lookup));
	setTheme(true);
	ui_rebindSquadDepthWindow(gameContext.windows[0], &lookup);
	playerLookup_destroy(&lookup);
	doubleClick(window, getRowPoint(window, 0, 158.f, 0));
	CHECK(openedPlayer == 1);
	CHECK(window->contentWidth > 1071.f);
	RECT client;
	GetClientRect(window->handle, &client);
	CHECK(nativeWindow_toDips(window, client.right) + 1.f >= window->contentWidth);
	palette = canvas_getPalette();
	picture = takePicture(window->handle);
	savePicture(&picture, directory, "depth-dark");
	CHECK(countPixels(&picture, palette->page) > 100000);
	CHECK(countPixels(&picture, palette->card) > 100000);
	freePicture(&picture);

	RECT place = {.left = 0, .top = 0, .right = 1900, .bottom = 1000};
	SendMessageW(window->handle, WM_DPICHANGED, MAKEWPARAM(144, 144), (LPARAM)&place);
	picture = takePicture(window->handle);
	savePicture(&picture, directory, "depth-dark-150");
	freePicture(&picture);

	SendMessageW(window->handle, WM_CLOSE, 0, 0);
	CHECK(vector_length(gameContext.windows) == 0);

	// Before any search there is nobody to show
	gameContext.searchResults = NULL;
	ui_createSquadDepthWindow();
	CHECK(vector_length(gameContext.windows) == 1);
	picture = takePicture(getNewestWindow()->handle);
	savePicture(&picture, directory, "depth-empty");
	freePicture(&picture);
	DestroyWindow(getNewestWindow()->handle);

	vector_free(playerIds);
	return failures;
}
