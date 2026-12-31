// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#define MOCKS_MODE

#include "app/helpers/ratings.h"
#include "app/mocks.h"
#include "app/ui.h"
#include "types/position.h"
#include "window-test.h"

#include <commctrl.h>
#include <string.h>

#define PLAYER_COUNT 24
#define ID_EXCLUDE 3 // for the first row
#define ID_CHIP 14	 // for the first excluded player

static uint32_t openedPlayer = 0;

void ui_createPlayerInfoWindow(const Player *player) {
	openedPlayer = player->uid;
}

// Which player is in a row, going by who a double-click on it opens
static uint32_t getPlayerInRow(const NativeWindow *window, const int row) {
	openedPlayer = 0;
	const int x = nativeWindow_toPixels(window, 150.f);
	const int y = nativeWindow_toPixels(window, 159.f + 45.f * (float)row + 20.f - window->scroll);
	SendMessageW(window->handle, WM_LBUTTONDBLCLK, 0, MAKELPARAM(x, y));
	return openedPlayer;
}

static void click(const NativeWindow *window, const int id) {
	SendMessageW(GetDlgItem(window->handle, id), BM_CLICK, 0, 0);
}

static bool isShown(const NativeWindow *window, const int id) {
	HWND control = GetDlgItem(window->handle, id);
	return control != NULL && GetWindowLongW(control, GWL_STYLE) & WS_VISIBLE;
}

static void typeInto(HWND edit, const char *text) {
	SetFocus(edit);
	SetWindowTextA(edit, text);
	SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
}

static int getNumber(HWND edit) {
	char text[8];
	GetWindowTextA(edit, text, sizeof(text));
	return atoi(text);
}

static void savePictureOf(const NativeWindow *window, const char *directory, const char *name) {
	const Picture picture = takePicture(window->handle);
	savePicture(&picture, directory, name);
	freePicture(&picture);
}

int main(const int argc, char **argv) {
	const char *directory = argc > 1 ? argv[1] : NULL;
	setTheme(false);
	static Nation nations[251] = {[189] = PLAYER_BY_ID_NATION_1, [170] = PLAYER_BY_ID_NATION_2};
	gameContext.nations = nations;
	gameContext.nationCount = ARRAYSIZE(nations);

	const Formation formations[] = {
		{
			.name = "4-2-4 IF",
			.positions = {
				POSITION_CODE_GK,
				POSITION_CODE_DL,
				POSITION_CODE_DC,
				POSITION_CODE_DC,
				POSITION_CODE_DR,
				POSITION_CODE_DM,
				POSITION_CODE_DM,
				POSITION_CODE_AML,
				POSITION_CODE_AMR,
				POSITION_CODE_ST,
				POSITION_CODE_ST,
			},
		},
		{.name = "Tiki-taka ñ", .positions = {POSITION_CODE_GK, POSITION_CODE_ST, POSITION_CODE_ST}},
	};
	vector_push(gameContext.options.formations, formations[0]);
	vector_push(gameContext.options.formations, formations[1]);

	// Two for each place in the first formation, the second better, then a goalkeeper of each kind to
	// leave out: injured, tired and too old
	static Player players[PLAYER_COUNT + 1];
	uint32_t *playerIds = NULL;
	for (uint32_t i = 0; i < PLAYER_COUNT + 1; ++i) {
		players[i] = i % 2 ? PLAYER_VINI : PLAYER_JEFF;
		players[i].uid = i + 1;
		players[i].age = (uint8_t)(21 + i % 11);
		players[i].condition = (uint16_t)(8500 + i * 60);
		players[i].injury.duration = 0;
		memset(players[i].positions, 1, sizeof(players[i].positions));
		players[i].positions[i < 22 ? formations[0].positions[i % 11] : POSITION_CODE_GK] = 20;
		memset(players[i].attributes, (int)(50 + i), sizeof(players[i].attributes));
		getSortedRoleRatings(&players[i]);
		vector_push(playerIds, i);
	}
	players[22].injury.duration = 5;
	players[22].age = 20;
	players[23].condition = 7000;
	players[24].age = 60;
	gameContext.players = players;
	gameContext.playerCount = PLAYER_COUNT + 1;
	SharedPointer results = {.data = playerIds, .refCount = 1};
	gameContext.searchResults = &results;

	ui_createBestElevenWindow();
	CHECK(vector_length(gameContext.windows) == 1);
	CHECK(gameContext.windows[0].type == WINDOW_BEST_XI);
	NativeWindow *window = getNewestWindow();
	CHECK(window->contentWidth == 729.f && window->contentHeight == 714.f);
	RECT client;
	GetClientRect(window->handle, &client);
	CHECK(client.right == nativeWindow_toPixels(window, 729.f));
	const Picture picture = takePicture(window->handle);
	savePicture(&picture, directory, "eleven-light");
	CHECK(countPixels(&picture, canvas_getPalette()->rowAlternate) > 50000);
	freePicture(&picture);

	CHECK(getPlayerInRow(window, 0) == 12); // the best goalkeeper who is fit
	CHECK(getPlayerInRow(window, 1) == 13);
	CHECK(getPlayerInRow(window, 9) + getPlayerInRow(window, 10) == 21 + 22);
	CHECK(getPlayerInRow(window, 11) == 0); // the average

	// Excluding a player lets in the next best, until there is nobody left
	CHECK(!isShown(window, ID_CHIP));
	click(window, ID_EXCLUDE);
	CHECK(getPlayerInRow(window, 0) == 1);
	CHECK(isShown(window, ID_CHIP) && !isShown(window, ID_CHIP + 1));
	SetFocus(GetDlgItem(window->handle, ID_EXCLUDE));
	click(window, ID_EXCLUDE);
	CHECK(getPlayerInRow(window, 0) == 0);
	CHECK(!isShown(window, ID_EXCLUDE) && isShown(window, ID_EXCLUDE + 1));
	CHECK(GetFocus() == window->handle);
	CHECK(isShown(window, ID_CHIP + 1));
	savePictureOf(window, directory, "eleven-excluded");

	// Only in that window, and only until it closes
	ui_createBestElevenWindow();
	CHECK(getPlayerInRow(getNewestWindow(), 0) == 12);
	CHECK(!isShown(getNewestWindow(), ID_CHIP));
	DestroyWindow(getNewestWindow()->handle);

	// Clicking an excluded player lets them back in, and the rest move up
	click(window, ID_CHIP);
	CHECK(getPlayerInRow(window, 0) == 12);
	CHECK(isShown(window, ID_CHIP) && !isShown(window, ID_CHIP + 1));
	click(window, ID_EXCLUDE);
	CHECK(getPlayerInRow(window, 0) == 0); // the other goalkeeper is still excluded
	click(window, ID_CHIP);
	click(window, ID_CHIP);
	CHECK(getPlayerInRow(window, 0) == 12 && !isShown(window, ID_CHIP));

	// More than fit make the window's content taller
	for (int i = 0; i < 11; ++i) {
		click(window, ID_EXCLUDE + i);
	}
	CHECK(window->contentHeight > 714.f);
	savePictureOf(window, directory, "eleven-many-excluded");
	for (int i = 0; i < 11; ++i) {
		click(window, ID_CHIP);
	}
	CHECK(window->contentHeight == 714.f && !isShown(window, ID_CHIP));

	// Each filter lets somebody better in
	HWND dropdown = GetDlgItem(window->handle, 1);
	HWND excludeInjured = GetDlgItem(window->handle, 2);
	HWND edits[4];
	HWND upDowns[4];
	for (int i = 0; i < 4; ++i) {
		edits[i] = FindWindowExW(window->handle, i > 0 ? edits[i - 1] : NULL, L"EDIT", NULL);
		upDowns[i] = FindWindowExW(window->handle, i > 0 ? upDowns[i - 1] : NULL, UPDOWN_CLASSW, NULL);
		CHECK(edits[i] != NULL && (HWND)SendMessageW(upDowns[i], UDM_GETBUDDY, 0, 0) == edits[i]);
	}
	SendMessageW(excludeInjured, BM_CLICK, 0, 0);
	CHECK(getPlayerInRow(window, 0) == 23);
	typeInto(edits[2], "70");
	CHECK(getPlayerInRow(window, 0) == 24);
	typeInto(edits[2], "71");
	CHECK(getPlayerInRow(window, 0) == 23);

	// Numbers out of range are corrected, and none at all is the one before
	typeInto(edits[1], "99");
	CHECK(getNumber(edits[1]) == 50);
	typeInto(edits[1], "2");
	CHECK(getNumber(edits[1]) == 14);
	CHECK(getPlayerInRow(window, 0) == 0);
	savePictureOf(window, directory, "eleven-nobody");
	typeInto(edits[1], "");
	CHECK(getNumber(edits[1]) == 14);

	// A number typed without Enter counts once the focus goes elsewhere
	SetFocus(edits[1]);
	SetWindowTextA(edits[1], "50");
	CHECK(getPlayerInRow(window, 0) == 0);
	SendMessageW(window->handle, WM_LBUTTONDOWN, 0, 0);
	CHECK(getPlayerInRow(window, 0) == 23);

	// The keys and the buttons step, and stop at the ends
	SetFocus(edits[0]);
	SendMessageW(edits[0], WM_KEYDOWN, VK_DOWN, 0);
	CHECK(getNumber(edits[0]) == 14);
	SendMessageW(edits[0], WM_KEYDOWN, VK_UP, 0);
	CHECK(getNumber(edits[0]) == 15);
	SendMessageW(edits[0], WM_KEYDOWN, VK_PRIOR, 0);
	CHECK(getNumber(edits[0]) == 20);
	CHECK(getPlayerInRow(window, 0) == 23);
	SendMessageW(edits[0], WM_KEYDOWN, VK_UP, 0);
	CHECK(getPlayerInRow(window, 0) == 12); // player 23 is 20 years old
	RECT buttons;
	GetClientRect(upDowns[0], &buttons);
	const LPARAM minus = MAKELPARAM(buttons.right / 4, buttons.bottom / 2);
	const LPARAM plus = MAKELPARAM(buttons.right * 3 / 4, buttons.bottom / 2);
	SendMessageW(upDowns[0], WM_LBUTTONDOWN, MK_LBUTTON, minus);
	SendMessageW(upDowns[0], WM_LBUTTONUP, 0, minus);
	CHECK(getNumber(edits[0]) == 20);
	CHECK(getPlayerInRow(window, 0) == 23);
	SendMessageW(upDowns[0], WM_LBUTTONDOWN, MK_LBUTTON, plus);
	SendMessageW(upDowns[0], WM_LBUTTONUP, 0, plus);
	CHECK(getNumber(edits[0]) == 21);
	savePictureOf(window, directory, "eleven-focus");

	// Tab goes round them all in order
	SetFocus(window->handle);
	const HWND order[] = {dropdown, edits[0], edits[1], edits[2], edits[3], excludeInjured};
	for (int i = 0; i < 6; ++i) {
		HWND focus = GetFocus();
		SendMessageW(focus, WM_KEYDOWN, VK_TAB, 0);
		CHECK(GetFocus() == order[i]);
	}

	// Choosing another formation, whose name isn't ASCII
	SetFocus(dropdown);
	SendMessageW(dropdown, CB_SHOWDROPDOWN, TRUE, 0);
	COMBOBOXINFO combo = {.cbSize = sizeof(combo)};
	CHECK(GetComboBoxInfo(dropdown, &combo));
	const Picture list = takePicture(combo.hwndList);
	savePicture(&list, directory, "eleven-list");
	CHECK(countPixels(&list, canvas_getPalette()->highlight) > 1000);
	CHECK(countPixels(&list, canvas_getPalette()->rowAlternate) > 1000);
	freePicture(&list);
	SendMessageW(dropdown, CB_SHOWDROPDOWN, FALSE, 0);
	SendMessageW(dropdown, WM_KEYDOWN, VK_DOWN, 0);
	CHECK(SendMessageW(dropdown, CB_GETCURSEL, 0, 0) == 1);
	CHECK(getPlayerInRow(window, 1) + getPlayerInRow(window, 2) == 21 + 22);
	RECT place;
	GetClientRect(dropdown, &place);
	CHECK(place.right == nativeWindow_toPixels(window, 160.f) && place.bottom == nativeWindow_toPixels(window, 34.f));

	// New options keep the choice if they can
	ui_renderBestElevenWindow(gameContext.windows[0]);
	CHECK(SendMessageW(dropdown, CB_GETCURSEL, 0, 0) == 1);
	Formation removed;
	vector_splice(gameContext.options.formations, 1, &removed);
	ui_renderBestElevenWindow(gameContext.windows[0]);
	CHECK(SendMessageW(dropdown, CB_GETCURSEL, 0, 0) == 0);

	// New data: the first left-back is now the better, and has a long name
	SendMessageW(edits[0], WM_KEYDOWN, VK_NEXT, 0);
	SendMessageW(edits[0], WM_KEYDOWN, VK_NEXT, 0);
	typeInto(edits[2], "0");
	memset(players[1].attributes, 90, sizeof(players[1].attributes));
	getSortedRoleRatings(&players[1]);
	strcpy(players[1].commonName, "Yamanalage Lakshitha Jayathunga");
	PlayerLookup lookup;
	CHECK(playerLookup_build(&lookup));
	click(window, ID_EXCLUDE + 9);
	const uint32_t striker = getPlayerInRow(window, 9);
	setTheme(true);
	ui_rebindBestElevenWindow(gameContext.windows[0], &lookup);
	playerLookup_destroy(&lookup);
	CHECK(getPlayerInRow(window, 1) == 2);
	CHECK(getPlayerInRow(window, 9) == striker && isShown(window, ID_CHIP)); // still excluded
	CHECK(window->contentWidth > 729.f);
	GetClientRect(window->handle, &client);
	CHECK(nativeWindow_toDips(window, client.right) + 1.f >= window->contentWidth);
	click(window, ID_EXCLUDE + 1); // for a chip with the long name
	savePictureOf(window, directory, "eleven-dark");

	const RECT larger = {.left = 0, .top = 0, .right = 1300, .bottom = 900};
	SendMessageW(window->handle, WM_DPICHANGED, MAKEWPARAM(144, 144), (LPARAM)&larger);
	savePictureOf(window, directory, "eleven-dark-150");

	SendMessageW(window->handle, WM_CLOSE, 0, 0);
	CHECK(vector_length(gameContext.windows) == 0);

	// Neither having no players nor having no formations is a problem
	gameContext.searchResults = NULL;
	ui_createBestElevenWindow();
	CHECK(getPlayerInRow(getNewestWindow(), 0) == 0);
	DestroyWindow(getNewestWindow()->handle);
	vector_free(gameContext.options.formations);
	gameContext.searchResults = &results;
	ui_createBestElevenWindow();
	CHECK(getPlayerInRow(getNewestWindow(), 0) == 0);
	DestroyWindow(getNewestWindow()->handle);

	vector_free(playerIds);
	return failures;
}
