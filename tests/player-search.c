// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Searches made-up players through the main window, as its user would. All of the app is linked in, but
// nothing looks for the game.
// Given a directory, it saves pictures of the window there and prints how long 89,000 players take.

#include "window-test.h"

#include "app/ui/player-search.c"

#include "app/favourites.h"
#include "app/helpers/ratings.h"
#include "platform/platform.h"

#define PLAYER_COUNT 300
#define MANY_PLAYERS 89000

ProcessContext processContext = {0};

static HWND list;
static const char *directory;

// IsWindowVisible() is also false when the desktop isn't on screen, as when a service runs the test
static bool isShown(HWND window) {
	return GetWindowLongW(window, GWL_STYLE) & WS_VISIBLE;
}

static void save(const char *name) {
	const Picture picture = takePicture(search.window.handle);
	savePicture(&picture, directory, name);
	freePicture(&picture);
}

static Player *createPlayers(const uint32_t count) {
	static const char *const surnames[] = {"Silva", "smith", "Ångström", "Zola", "Abbott", "Müller", "Muller", "Smithson"};
	static const uint8_t main[] = {
		POSITION_CODE_GK,
		POSITION_CODE_DL,
		POSITION_CODE_DC,
		POSITION_CODE_DM,
		POSITION_CODE_MC,
		POSITION_CODE_AML,
		POSITION_CODE_ST,
	};
	Player *players = calloc(count, sizeof(Player));
	for (uint32_t i = 0; i < count; ++i) {
		Player *player = &players[i];
		const uint32_t random = (i + 1) * 2654435761u;
		player->uid = i + 1;
		snprintf(player->forename, sizeof(player->forename), "Player %u", i);
		snprintf(player->surname, sizeof(player->surname), "%s", surnames[random >> 29]);
		memset(player->attributes, 20 + (random >> 8) % 60, sizeof(player->attributes));
		memset(player->positions, 1, sizeof(player->positions));
		player->positions[main[i % ARRAYSIZE(main)]] = 20;
		if (i % ARRAYSIZE(main) == 1) {
			player->positions[POSITION_CODE_DR] = 18;
		}
		player->age = (uint8_t)(15 + (random >> 4) % 25);
		player->ca = (uint8_t)(50 + (random >> 12) % 100);
		player->pa = (uint8_t)(player->ca + (random >> 20) % 50);
		memset(player->nationality, 0xff, sizeof(player->nationality));
		player->nationality[0] = (uint8_t)(i % 3);
		if (i % 5 == 0) {
			player->nationality[1] = (uint8_t)((i + 1) % 3);
		}
		player->clubIndex = i % 4 == 0 ? -1 : (int64_t)(i % 2);
		player->guideValue = random >> 6;
		player->homeReputation = (uint16_t)((random >> 3) % 10000);
		player->canDevelopQuickly = i % 6 == 0;
		player->isHotProspect = i % 4 == 0;
		player->injury.duration = i % 9 == 0 ? 5 : 0;
		player->transferInterest = (int32_t)(random >> 24) - 100;
		player->loanInterest = 100 - (int32_t)(random >> 24);
		getSortedRoleRatings(player);
	}
	return players;
}

static int getRowCount(void) {
	return (int)SendMessageW(list, LVM_GETITEMCOUNT, 0, 0);
}

static void getCell(const int row, const int column, char text[128]) {
	wchar_t wide[128] = L"";
	LVITEMW item = {.iSubItem = column, .pszText = wide, .cchTextMax = ARRAYSIZE(wide)};
	SendMessageW(list, LVM_GETITEMTEXTW, (WPARAM)row, (LPARAM)&item);
	WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, 128, NULL, NULL);
}

static int getNumber(const int row, const int column) {
	char text[128];
	getCell(row, column, text);
	return atoi(text);
}

// The players are called "Player" and their index
static const Player *getRowPlayer(const int row) {
	char text[128];
	getCell(row, 2, text);
	return &gameContext.players[atoi(text + 7)];
}

static void clickHeader(const int column) {
	RECT place;
	HWND header = (HWND)SendMessageW(list, LVM_GETHEADER, 0, 0);
	SendMessageW(list, LVM_SCROLL, (WPARAM)-10000, 0);
	SendMessageW(header, HDM_GETITEMRECT, (WPARAM)column, (LPARAM)&place);
	SendMessageW(list, LVM_SCROLL, (WPARAM)max(0, place.left - 50), 0); // or it couldn't be clicked
	SendMessageW(header, HDM_GETITEMRECT, (WPARAM)column, (LPARAM)&place);
	const LPARAM middle = MAKELPARAM((place.left + place.right) / 2, place.bottom / 2);
	SendMessageW(header, WM_LBUTTONDOWN, MK_LBUTTON, middle);
	SendMessageW(header, WM_LBUTTONUP, 0, middle);
	SendMessageW(list, LVM_SCROLL, (WPARAM)-10000, 0);
}

static void type(HWND edit, const wchar_t *text) {
	SetFocus(edit);
	SendMessageW(edit, EM_SETSEL, 0, -1);
	SendMessageW(edit, WM_CLEAR, 0, 0);
	for (; *text != L'\0'; ++text) {
		SendMessageW(edit, WM_CHAR, *text, 0);
	}
}

static void press(const WPARAM key) {
	SendMessageW(GetFocus(), WM_KEYDOWN, key, 0);
}

// Waits for the clubs to come from the other thread
static bool waitForList(HWND window) {
	for (int i = 0; i < 200 && !isShown(window); ++i) {
		MSG message;
		while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
			DispatchMessageW(&message);
		}
		Sleep(5);
	}
	return isShown(window);
}

static void drainMessages(void) {
	MSG message;
	while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
		DispatchMessageW(&message);
	}
}

static bool isChipShown(const int chip, const char *text) {
	wchar_t wide[64];
	char actual[192];
	GetWindowTextW(search.chips[chip], wide, ARRAYSIZE(wide));
	WideCharToMultiByte(CP_UTF8, 0, wide, -1, actual, sizeof(actual), NULL, NULL);
	return isShown(search.chips[chip]) && strcmp(actual, text) == 0;
}

static void testFilters(void) {
	// With nothing to go on, Enter shows everyone
	SetFocus(search.numbers[0]);
	press(VK_RETURN);
	CHECK(getRowCount() == PLAYER_COUNT);
	CHECK(isChipShown(CHIP_ALL, "Showing: all"));
	CHECK(isShown(search.clearAll));

	type(search.numbers[1], L"23");
	press(VK_RETURN);
	type(search.numbers[2], L"100");
	press(VK_RETURN);
	CHECK(getRowCount() > 0 && getRowCount() < PLAYER_COUNT);
	for (int i = 0; i < getRowCount(); ++i) {
		CHECK(getNumber(i, 3) <= 23 && getNumber(i, 5) >= 100);
	}
	CHECK(isChipShown(1, "Age ≤ 23"));
	CHECK(isChipShown(2, "CA ≥ 100"));
	CHECK(!isShown(search.chips[CHIP_ALL]));
	save("search");

	// One that makes no sense is blanked
	type(search.numbers[4], L"999");
	press(VK_RETURN);
	CHECK(GetWindowTextLengthW(search.numbers[4]) == 0);
	CHECK(!(gameContext.filterOptions.filterMask & FILTER_HAS_MIN_PA));
	type(search.numbers[7], L"-0.25");
	press(VK_RETURN);
	CHECK(isChipShown(7, "Rating ≤ -0.25"));

	// Clicking a chip takes its filter away
	for (int chip = 1; chip < 8; ++chip) {
		if (isShown(search.chips[chip])) {
			SendMessageW(search.chips[chip], BM_CLICK, 0, 0);
			CHECK(!isShown(search.chips[chip]));
			CHECK(GetWindowTextLengthW(search.numbers[chip]) == 0);
		}
	}
	CHECK(gameContext.filterOptions.filterMask == 0);
	CHECK(getRowCount() == 0);

	// Positions search at once
	SendMessageW(search.positions[1], BM_CLICK, 0, 0);
	SendMessageW(search.positions[13], BM_CLICK, 0, 0);
	CHECK(isChipShown(CHIP_POSITION + 1, "Pos: DL") && isChipShown(CHIP_POSITION + 13, "Pos: ST"));
	char text[128];
	for (int i = 0; i < getRowCount(); ++i) {
		getCell(i, 4, text);
		CHECK(strcmp(text, "DL/R") == 0 || strcmp(text, "ST") == 0);
	}
	SendMessageW(search.chips[CHIP_POSITION + 1], BM_CLICK, 0, 0);
	CHECK(!toggle_isChecked(search.positions[1]) && toggle_isChecked(search.positions[13]));
	SendMessageW(search.clearFilters, BM_CLICK, 0, 0);
	CHECK(!toggle_isChecked(search.positions[13]) && getRowCount() == 0 && search.shownChips == 0);

	// Interest, and what it is in
	SetFocus(search.interest);
	press(VK_DOWN);
	CHECK(isChipShown(CHIP_INTEREST, "Transfer ≥ Will talk"));
	SetFocus(search.transfer);
	press(VK_RIGHT);
	CHECK(GetFocus() == search.loan && toggle_isChecked(search.loan) && !toggle_isChecked(search.transfer));
	CHECK(isChipShown(CHIP_INTEREST, "Loan ≥ Will talk"));
	SendMessageW(search.transfer, BM_CLICK, 0, 0);
	SendMessageW(search.chips[CHIP_INTEREST], BM_CLICK, 0, 0);
	CHECK(SendMessageW(search.interest, CB_GETCURSEL, 0, 0) == 0);
	CHECK(gameContext.filterOptions.filterMask == 0);

	// So many that they need more than one line
	for (int i = 0; i < POSITION_COUNT; ++i) {
		SendMessageW(search.positions[i], BM_CLICK, 0, 0);
	}
	CHECK(search.filterBarHeight > 80.f);
	save("search-chips");
	SendMessageW(search.clearAll, BM_CLICK, 0, 0);
	CHECK(search.filterBarHeight == 46.f);
}

static void testSuggestions(void) {
	type(search.nation, L"spa");
	CHECK(isShown(search.nations.list));
	CHECK(SendMessageW(search.nations.list, LB_GETCOUNT, 0, 0) == 1);
	press(VK_ESCAPE);
	CHECK(!isShown(search.nations.list));
	type(search.nation, L"a"); // Albania, and Argentina
	CHECK(SendMessageW(search.nations.list, LB_GETCOUNT, 0, 0) == 2);
	press(VK_DOWN);
	press(VK_DOWN);
	const Picture picture = takePicture(search.nations.list);
	CHECK(countPixels(&picture, canvas_getPalette()->highlight) > 1000);
	savePicture(&picture, directory, "search-nations");
	freePicture(&picture);
	press(VK_RETURN);
	CHECK(!isShown(search.nations.list));
	CHECK(isChipShown(CHIP_NATION, "Nationality: Argentina"));
	CHECK(getRowCount() == 120); // a third of them and some with a second nationality

	type(search.club, L"mal");
	CHECK(waitForList(search.clubs.list));
	CHECK(SendMessageW(search.clubs.list, LB_GETCOUNT, 0, 0) == 1);
	SendMessageW(search.clubs.list, WM_LBUTTONUP, 0, MAKELPARAM(10, 10));
	CHECK(isChipShown(CHIP_CLUB, "Club: Málaga"));
	CHECK(getRowCount() > 0 && getRowCount() < 120);
	CHECK(GetWindowTextLengthW(search.club) == 6);

	// Typing again turns the filter off for the next search, and leaving drops what was being looked for
	type(search.club, L"mal");
	CHECK(!(gameContext.filterOptions.filterMask & FILTER_HAS_CLUB));
	SetFocus(search.numbers[0]);
	CHECK(!waitForList(search.clubs.list));

	// The cross in the box clears it
	const int x = nativeWindow_toPixels(&search.sidebar, SIDEBAR_RIGHT - 14.f);
	SendMessageW(search.sidebar.handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, 45));
	CHECK(GetWindowTextLengthW(search.club) == 0 && GetFocus() == search.club);
	SendMessageW(search.chips[CHIP_NATION], BM_CLICK, 0, 0);
	CHECK(GetWindowTextLengthW(search.nation) == 0 && getRowCount() == 0);
}

static void testTable(void) {
	SetFocus(search.numbers[0]);
	press(VK_RETURN);
	RECT first = {.left = LVIR_BOUNDS};
	SendMessageW(list, LVM_GETITEMRECT, 0, (LPARAM)&first);
	CHECK(first.top == 41 && first.bottom - first.top == 36);

	// It opens with the best rating first
	for (int i = 1; i < getRowCount(); ++i) {
		CHECK(getRowPlayer(i - 1)->ratings[0].value >= getRowPlayer(i)->ratings[0].value);
	}

	clickHeader(3);
	CHECK(getNumber(0, 3) == 15 && getNumber(getRowCount() - 1, 3) == 39);
	for (int i = 1; i < getRowCount(); ++i) {
		const Player *a = getRowPlayer(i - 1);
		const Player *b = getRowPlayer(i);
		CHECK(a->age < b->age || (a->age == b->age && a->ratings[0].value >= b->ratings[0].value));
	}

	// The selection follows its player, and the list doesn't scroll to him
	LVITEMW item = {.stateMask = LVIS_SELECTED | LVIS_FOCUSED, .state = LVIS_SELECTED | LVIS_FOCUSED};
	SendMessageW(list, LVM_SETITEMSTATE, 3, (LPARAM)&item);
	const Player *selected = getRowPlayer(3);
	clickHeader(3);
	CHECK(getNumber(0, 3) == 39);
	const int row = (int)SendMessageW(list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
	CHECK(row > 100 && getRowPlayer(row) == selected);
	CHECK(SendMessageW(list, LVM_GETTOPINDEX, 0, 0) == 0);

	// Names ignore case, and accents only settle ties
	clickHeader(2);
	static const char *const order[] = {"Abbott", "Ångström", "Muller", "Müller", "Silva", "smith", "Smithson", "Zola"};
	size_t place = 0;
	for (int i = 0; i < getRowCount(); ++i) {
		const char *surname = getRowPlayer(i)->surname;
		while (place < ARRAYSIZE(order) - 1 && strcmp(surname, order[place]) != 0) {
			++place;
		}
		CHECK(strcmp(surname, order[place]) == 0);
	}

	clickHeader(14); // the value can't be sorted by
	CHECK(strcmp(getRowPlayer(0)->surname, "Abbott") == 0);

	// The latest sort still counts after another search
	type(search.numbers[1], L"30");
	press(VK_RETURN);
	CHECK(strcmp(getRowPlayer(0)->surname, "Abbott") == 0);
	CHECK(SendMessageW(list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED) == -1);

	// The arrow keys move around the list and Enter opens a player, as double-clicking does
	SetFocus(list);
	press(VK_DOWN);
	press(VK_DOWN);
	const int current = (int)SendMessageW(list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
	CHECK(current >= 1);
	save("search-selected");
	SendMessageW(list, LVM_SCROLL, 700, 0);
	save("search-right");
	SendMessageW(list, LVM_SCROLL, (WPARAM)-700, 0);
	press(VK_RETURN);
	CHECK(vector_length(gameContext.windows) == 2);
	CHECK(gameContext.windows[1].type == WINDOW_PLAYER_INFO);
	DestroyWindow(getNewestWindow()->handle);
	CHECK(vector_length(gameContext.windows) == 1);

	// Fewer players than there were when the search was made
	gameContext.playerCount = 10;
	playerTable_populate();
	CHECK(getRowCount() <= 10);
	gameContext.playerCount = PLAYER_COUNT;
	SendMessageW(search.clearAll, BM_CLICK, 0, 0);
}

static bool isStarred(const int row) {
	char text[128];
	getCell(row, 0, text);
	CHECK(strcmp(text, "Favourite") == 0 || strcmp(text, "Not a favourite") == 0);
	return strcmp(text, "Favourite") == 0;
}

static void testFavourites(void) {
	SetFocus(search.numbers[0]);
	press(VK_RETURN);
	RECT place = {.left = LVIR_BOUNDS};
	SendMessageW(list, LVM_GETITEMRECT, 1, (LPARAM)&place);
	const LPARAM star = MAKELPARAM(18, (place.top + place.bottom) / 2);

	// Nothing is starred while the career is unknown
	SendMessageW(list, WM_LBUTTONDOWN, MK_LBUTTON, star);
	CHECK(!isStarred(1));
	favourites_open((Career){.id = 1, .created = 1});

	// Clicking the star, however fast, neither selects the row nor opens the player
	SendMessageW(list, WM_LBUTTONDOWN, MK_LBUTTON, star);
	CHECK(isStarred(1) && !isStarred(0) && favourites_contains(getRowPlayer(1)->uid));
	SendMessageW(list, WM_LBUTTONDBLCLK, MK_LBUTTON, star);
	CHECK(!isStarred(1));
	SendMessageW(list, WM_LBUTTONDOWN, MK_LBUTTON, star);
	CHECK(isStarred(1));
	CHECK(SendMessageW(list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED) == -1);
	CHECK(vector_length(gameContext.windows) == 1);

	// Space does the same to the selected player, once however long it's held
	const LVITEMW item = {.stateMask = LVIS_SELECTED | LVIS_FOCUSED, .state = LVIS_SELECTED | LVIS_FOCUSED};
	SetFocus(list);
	press(VK_SPACE);
	SendMessageW(list, LVM_SETITEMSTATE, 3, (LPARAM)&item);
	press(VK_SPACE);
	SendMessageW(list, WM_KEYDOWN, VK_SPACE, 1 << 30);
	CHECK(isStarred(3) && isStarred(1) && !isStarred(2));
	SendMessageW(list, LVM_SETITEMSTATE, 4, (LPARAM)&item);
	save("search-favourites");

	// Stars follow their players
	const uint32_t uid = getRowPlayer(1)->uid;
	clickHeader(3);
	for (int i = 0; i < getRowCount(); ++i) {
		CHECK(isStarred(i) == favourites_contains(getRowPlayer(i)->uid));
	}
	CHECK(favourites_contains(uid));
	SendMessageW(search.clearAll, BM_CLICK, 0, 0);
}

static void testKeys(void) {
	// Tab goes round everything once and comes back
	SetFocus(search.window.handle);
	press(VK_TAB);
	CHECK(GetFocus() == search.currentPlayer);
	int count = 1;
	for (; count < 100; ++count) {
		press(VK_TAB);
		if (GetFocus() == search.currentPlayer) {
			break;
		}
	}
	// Four in the top bar, two searches, eight numbers, fourteen positions, a radio button, three more
	// and the list
	CHECK(count == 33);
	SetFocus(search.shortlisted);
	press(VK_SPACE);
	SendMessageW(search.shortlisted, WM_KEYUP, VK_SPACE, 0);
	CHECK(isChipShown(CHIP_SHORTLISTED, "Shortlisted") == toggle_isChecked(search.shortlisted));
	SendMessageW(search.clearFilters, BM_CLICK, 0, 0);
}

static void timeManyPlayers(void) {
	Player *players = gameContext.players;
	gameContext.players = createPlayers(MANY_PLAYERS);
	gameContext.playerCount = MANY_PLAYERS;
	static const int sortable[] = {2, 3, 5, 6, 7, 8, 10, 11, 12, 13};
	for (size_t i = 0; i <= ARRAYSIZE(sortable) + 1; ++i) {
		const int64_t start = platform_getMicroseconds();
		if (i == 0 || i > ARRAYSIZE(sortable)) { // with one column to sort by, and then all of them
			searchHandler_doSearch(true);
		} else {
			clickHeader(sortable[i - 1]);
		}
		printf("step %zu: %lld ms\n", i, (platform_getMicroseconds() - start) / 1000);
	}
	const int64_t start = platform_getMicroseconds();
	for (int i = 0; i < 20; ++i) {
		const Picture picture = takePicture(list);
		freePicture(&picture);
	}
	printf("drawing the list: %lld ms\n", (platform_getMicroseconds() - start) / 20000);
	free(gameContext.players);
	gameContext.players = players;
	gameContext.playerCount = PLAYER_COUNT;
	playerTable_clear();
}

int main(const int argc, char **argv) {
	directory = argc > 1 ? argv[1] : NULL;
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	CHECK(platform_initMainThread());

	// The app's files go somewhere of their own, not among the user's
	wchar_t root[MAX_PATH];
	GetTempPathW(MAX_PATH - 40, root);
	swprintf(root + wcslen(root), 40, L"yast-search-%lu", GetCurrentProcessId());
	CHECK(CreateDirectoryW(root, NULL));
	SetEnvironmentVariableW(L"LOCALAPPDATA", root);

	Nation nations[] = {{.name = "Argentina", .code = "ARG"}, {.name = "Spain", .code = "ESP"}, {.name = "Albania", .code = "ALB"}};
	Club clubs[] = {{.name = "Málaga Club de Fútbol", .shortName = "Málaga"}, {.name = "Real Betis", .shortName = "Betis"}};
	gameContext.nations = nations;
	gameContext.nationCount = ARRAYSIZE(nations);
	gameContext.clubs = clubs;
	gameContext.clubCount = ARRAYSIZE(clubs);
	gameContext.players = createPlayers(PLAYER_COUNT);
	gameContext.playerCount = PLAYER_COUNT;
	gameContext.gameKey = 1;
	processContext.handle = GetCurrentProcess(); // for the date to show
	gameContext.currentDate = (DateTime){.days = 200, .year = 2024};
	strcpy(gameContext.gameVersion, "24.4.1");

	setTheme(false);
	CHECK(ui_createPlayerSearchWindow());
	list = GetDlgItem(search.window.handle, ID_TABLE);
	ui_setCurrentStatus("300 players cached");
	search.hasMyClub = false;
	ShowWindow(search.myClub, SW_SHOWNA);
	SetWindowPos(search.window.handle, NULL, 0, 0, 1255, 820, SWP_NOZORDER);
	save("search-empty");

	testFilters();
	testSuggestions();
	testTable();
	testFavourites();
	testKeys();

	setTheme(true);
	ui_refreshAllWindows();
	SetFocus(search.numbers[0]);
	press(VK_RETURN);
	SetFocus(search.window.handle);
	save("search-dark");
	SetWindowPos(search.window.handle, NULL, 0, 0, 1000, 600, SWP_NOZORDER);
	SetFocus(search.shortlisted);
	press(VK_TAB); // which has to scroll to be seen
	CHECK(search.sidebar.scroll > 0.f);
	save("search-dark-small");
	const RECT larger = {.right = 1500, .bottom = 1000};
	SendMessageW(search.window.handle, WM_DPICHANGED, MAKEWPARAM(144, 144), (LPARAM)&larger);
	save("search-dark-150");
	if (directory != NULL) {
		timeManyPlayers();
	}

	// Closing it ends the app, and what was still going on then does no harm
	type(search.club, L"real");
	SendMessageW(search.window.handle, WM_CLOSE, 0, 0);
	CHECK(!isOpen() && vector_length(gameContext.windows) == 0);
	playerTable_clear();
	ui_setCurrentStatus("Closed");
	Sleep(50);
	MSG message;
	bool hasQuit = false;
	while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
		hasQuit |= message.message == WM_QUIT;
		DispatchMessageW(&message);
	}
	CHECK(hasQuit);
	drainMessages();

	free(gameContext.players);
	wchar_t path[PLATFORM_PATH_LENGTH];
	CHECK(platform_getDataPath(L"career-00000001-00000001.csv", path) && DeleteFileW(path));
	*wcsrchr(path, L'\\') = L'\0';
	CHECK(RemoveDirectoryW(path) && RemoveDirectoryW(root));
	return failures;
}
