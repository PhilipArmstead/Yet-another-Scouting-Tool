// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "player-search.h"
#include "app/callbacks/club-search.h"
#include "app/callbacks/nationality-search.h"
#include "app/callbacks/player.h"
#include "app/entities.h"
#include "app/helpers/date.h"
#include "app/helpers/formatter.h"
#include "app/helpers/interest.h"
#include "app/helpers/vector.h"
#include "app/manager.h"
#include "app/player-table.h"
#include "app/search-handler.h"
#include "app/ui.h"
#include "app/ui/button.h"
#include "app/ui/dropdown.h"
#include "app/ui/entry.h"
#include "app/ui/suggestions.h"
#include "app/ui/tips.h"
#include "app/ui/toggle.h"
#include "app/version.h"

#include <windowsx.h>


#define TOPBAR_HEIGHT 45.f // these include the line along one side
#define STATUS_HEIGHT 27.f
#define SIDEBAR_WIDTH 238.f

#define CHIP_HEIGHT 34.f
#define CHIP_GAP 5.f

#define SIDEBAR_LEFT 10.f
#define SIDEBAR_RIGHT 228.f
#define PITCH_LEFT 31.f
#define PITCH_TOP 264.f
#define PITCH_WIDTH 176.f
#define PITCH_HEIGHT 256.f
#define POSITION_WIDTH 50.f

#define NUMBER_COUNT 8
#define BYTE_COUNT 6 // of those, the ones that aren't ratings
#define POSITION_COUNT 14

enum {
	ID_CURRENT_PLAYER = 1,
	ID_BEST_ELEVEN,
	ID_SQUAD_DEPTH,
	ID_MY_CLUB,
	ID_CLEAR_ALL,
	ID_CLEAR_FILTERS,
	ID_CLUB,
	ID_NATION,
	ID_SHORTLISTED,
	ID_TRANSFER,
	ID_LOAN,
	ID_INTEREST,
	ID_TABLE,
	ID_NUMBER = 20,
	ID_POSITION = 40,
	ID_CHIP = 60,
};

// Every filter has a chip of its own, which only shows while the filter is on. They are in this order.
enum {
	CHIP_NUMBER = 0,
	CHIP_CLUB = NUMBER_COUNT,
	CHIP_NATION,
	CHIP_POSITION,
	CHIP_SHORTLISTED = CHIP_POSITION + POSITION_COUNT,
	CHIP_INTEREST,
	CHIP_ALL,
	CHIP_COUNT,
};

static const struct {
	uint32_t filter;
	const char *name;
	Box box;
} numbers[NUMBER_COUNT] = {
	{FILTER_HAS_MIN_AGE, "Age ≥", {58.f, 105.f, 89.f, 127.f}},
	{FILTER_HAS_MAX_AGE, "Age ≤", {102.f, 105.f, 133.f, 127.f}},
	{FILTER_HAS_MIN_CA, "CA ≥", {58.f, 137.f, 89.f, 159.f}},
	{FILTER_HAS_MAX_CA, "CA ≤", {102.f, 137.f, 133.f, 159.f}},
	{FILTER_HAS_MIN_PA, "PA ≥", {58.f, 169.f, 89.f, 191.f}},
	{FILTER_HAS_MAX_PA, "PA ≤", {102.f, 169.f, 133.f, 191.f}},
	{FILTER_HAS_MIN_RATING, "Rating ≥", {58.f, 201.f, 89.f, 223.f}},
	{FILTER_HAS_MAX_RATING, "Rating ≤", {102.f, 201.f, 133.f, 223.f}},
};

// Indices line up with the POSITION_MASK_* bit positions
static const struct {
	const char *name;
	float x; // of its middle
	float y;
} positions[POSITION_COUNT] = {
	{"GK", 119.f, 490.f},
	{"DL", 64.f, 454.f},
	{"DC", 119.f, 454.f},
	{"DR", 174.f, 454.f},
	{"WBL", 64.f, 413.f},
	{"DM", 119.f, 413.f},
	{"WBR", 174.f, 413.f},
	{"ML", 64.f, 372.f},
	{"MC", 119.f, 372.f},
	{"MR", 174.f, 372.f},
	{"AML", 64.f, 331.f},
	{"AMC", 119.f, 331.f},
	{"AMR", 174.f, 331.f},
	{"ST", 119.f, 294.f},
};
// For Tab, which goes down the pitch
static const uint8_t positionOrder[POSITION_COUNT] = {13, 10, 11, 12, 7, 8, 9, 4, 5, 6, 1, 2, 3, 0};

static const Box clubBox = {SIDEBAR_LEFT, 31.f, SIDEBAR_RIGHT, 59.f};
static const Box nationBox = {SIDEBAR_LEFT, 65.f, SIDEBAR_RIGHT, 93.f};
static const Box interestBox = {SIDEBAR_LEFT, 584.f, SIDEBAR_RIGHT, 614.f};

/** There is only one, and it closes the app with it. */
static struct {
	NativeWindow window;
	NativeWindow sidebar;
	HWND currentPlayer;
	HWND bestEleven;
	HWND squadDepth;
	HWND myClub;
	HWND clearAll;
	HWND chips[CHIP_COUNT];
	HWND club;
	HWND nation;
	HWND numbers[NUMBER_COUNT];
	HWND positions[POSITION_COUNT];
	HWND transfer;
	HWND loan;
	HWND interest;
	HWND shortlisted;
	HWND clearFilters;
	Suggestions clubs;
	Suggestions nations;
	Tips tips;
	HFONT searchFont;
	HFONT numberFont;
	UINT fontDpi;
	float resultsLeft; // after the sidebar, its scroll bar if it has one, and the line
	float filterBarHeight;
	uint32_t shownChips; // one bit each
	bool hasMyClub;
	bool isFilling; // when the app changes the text of a search box, rather than the user
	char status[64];
} search;

extern ProcessContext processContext;
extern GameContext gameContext;

static bool isOpen(void) {
	return search.window.handle != NULL;
}

// Filters

void playerSearch_readFilters(void) {
	FilterOptions *options = &gameContext.filterOptions;
	options->filterMask &= FILTER_HAS_CLUB | FILTER_HAS_NATIONALITY;

	uint8_t *const bytes[BYTE_COUNT] = {
		&options->minAge,
		&options->maxAge,
		&options->minCA,
		&options->maxCA,
		&options->minPA,
		&options->maxPA,
	};
	for (uint8_t i = 0; i < NUMBER_COUNT; ++i) {
		char text[16];
		if (GetWindowTextA(search.numbers[i], text, sizeof(text)) == 0) {
			continue;
		}
		if (i >= BYTE_COUNT) {
			*(i == BYTE_COUNT ? &options->minRating : &options->maxRating) = strtof(text, NULL);
		} else {
			const long value = strtol(text, NULL, 10);
			if (value < 0 || value > UINT8_MAX) {
				SetWindowTextW(search.numbers[i], L"");
				continue;
			}
			*bytes[i] = (uint8_t)value;
		}
		options->filterMask |= numbers[i].filter;
	}

	options->positions = 0;
	for (uint8_t i = 0; i < POSITION_COUNT; ++i) {
		if (toggle_isChecked(search.positions[i])) {
			options->positions |= (uint16_t)(1u << i);
		}
	}
	if (options->positions) {
		options->filterMask |= FILTER_HAS_POSITION;
	}

	if (toggle_isChecked(search.shortlisted)) {
		options->filterMask |= FILTER_HAS_SHORTLIST;
	}

	options->isLoan = toggle_isChecked(search.loan);
	const LRESULT interest = SendMessageW(search.interest, CB_GETCURSEL, 0, 0);
	if (interest > 0) {
		// The list runs from "Any", then "Will talk" upwards
		options->minInterest = (uint8_t)(INTEREST_LEVEL_WILL_TALK + interest - 1);
		options->filterMask |= FILTER_HAS_MIN_INTEREST;
	}
}

static void applyFilters(void) {
	playerSearch_readFilters();
	if (gameContext.filterOptions.filterMask) {
		searchHandler_doSearch(false);
	} else {
		playerTable_clear();
	}
}

static void setSearchText(HWND entry, const char *text) {
	wchar_t wide[CLUB_LONG_NAME_LENGTH];
	if (MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, ARRAYSIZE(wide)) == 0) {
		wide[0] = L'\0';
	}
	search.isFilling = true;
	SetWindowTextW(entry, wide);
	search.isFilling = false;
	SendMessageW(entry, EM_SETSEL, ARRAYSIZE(wide), ARRAYSIZE(wide)); // the caret goes to the end
	InvalidateRect(search.sidebar.handle, NULL, FALSE);
}

static void clearFilters(void) {
	clubSearch_cancel();
	suggestions_hide(&search.clubs);
	suggestions_hide(&search.nations);
	setSearchText(search.club, "");
	setSearchText(search.nation, "");
	for (uint8_t i = 0; i < NUMBER_COUNT; ++i) {
		SetWindowTextW(search.numbers[i], L"");
	}
	for (uint8_t i = 0; i < POSITION_COUNT; ++i) {
		toggle_setChecked(search.positions[i], false);
	}
	toggle_setChecked(search.shortlisted, false);
	SendMessageW(search.interest, CB_SETCURSEL, 0, 0);

	gameContext.filterOptions.positions = 0;
	gameContext.filterOptions.filterMask = 0;
	playerTable_clear();
}

static void chooseClub(const int64_t index) {
	// The clubs may have been republished since the list was built
	const Club *club = entities_getClub(index);
	if (club == NULL) {
		return;
	}
	clubSearch_cancel();
	setSearchText(search.club, club->shortName);
	gameContext.filterOptions.filterMask |= FILTER_HAS_CLUB;
	gameContext.filterOptions.clubIndex = index;
	searchHandler_doSearch(true);
}

static void chooseNation(const int64_t index) {
	const Nation *nation = entities_getNation((uint8_t)index);
	if (nation == NULL) {
		return;
	}
	setSearchText(search.nation, nation->name);
	gameContext.filterOptions.filterMask |= FILTER_HAS_NATIONALITY;
	gameContext.filterOptions.nationalityIndex = (uint8_t)index;
	searchHandler_doSearch(true);
}

static void showMyClub(void) {
	const int64_t index = manager_getClubIndex();
	if (entities_getClub(index) != NULL) {
		clearFilters();
		chooseClub(index);
	}
}

static void onClubTyped(void) {
	gameContext.filterOptions.filterMask &= ~(uint32_t)FILTER_HAS_CLUB;
	wchar_t wide[CLUB_SEARCH_NAME_LENGTH];
	char text[CLUB_SEARCH_NAME_LENGTH * 3];
	GetWindowTextW(search.club, wide, ARRAYSIZE(wide));
	WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, sizeof(text), NULL, NULL);
	if (strlen(text) < 3) {
		clubSearch_cancel();
		suggestions_hide(&search.clubs);
	} else {
		clubSearch_start(text);
	}
}

void playerSearch_showClubs(const ClubMatch *matches, const uint64_t count) {
	if (!isOpen() || GetFocus() != search.club) {
		return;
	}
	suggestions_clear(&search.clubs);
	for (uint64_t i = 0; i < count; ++i) {
		suggestions_add(&search.clubs, matches[i].shortName, (int64_t)matches[i].index);
	}
	suggestions_show(&search.clubs, &search.sidebar, clubBox);
}

static void onNationTyped(void) {
	gameContext.filterOptions.filterMask &= ~(uint32_t)FILTER_HAS_NATIONALITY;
	wchar_t wide[MAX_NATION_STRING_LENGTH];
	char text[MAX_NATION_STRING_LENGTH * 3];
	GetWindowTextW(search.nation, wide, ARRAYSIZE(wide));
	WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, sizeof(text), NULL, NULL);

	suggestions_clear(&search.nations);
	if (text[0] != '\0') {
		uint64_t indices[NATIONALITY_SEARCH_LIMIT];
		const uint64_t count = nationalitySearch_find(text, indices);
		for (uint64_t i = 0; i < count; ++i) {
			const Nation *nation = &gameContext.nations[indices[i]];
			char label[MAX_NATION_STRING_LENGTH + 8];
			snprintf(label, sizeof(label), "%s (%s)", nation->name, nation->code);
			suggestions_add(&search.nations, label, (int64_t)indices[i]);
		}
	}
	suggestions_show(&search.nations, &search.sidebar, nationBox);
}

// Chips

static void setChip(const uint8_t index, const bool isShown, const char *text) {
	HWND chip = search.chips[index];
	if (isShown) {
		button_setText(chip, text);
		search.shownChips |= 1u << index;
	} else {
		if (GetFocus() == chip) {
			SetFocus(search.window.handle);
		}
		search.shownChips &= ~(1u << index);
	}
	ShowWindow(chip, isShown ? SW_SHOWNA : SW_HIDE);
}

void playerSearch_showResults(void) {
	if (!isOpen()) {
		return;
	}

	const FilterOptions *options = &gameContext.filterOptions;
	const uint32_t mask = options->filterMask;
	const uint8_t bytes[BYTE_COUNT] = {
		options->minAge,
		options->maxAge,
		options->minCA,
		options->maxCA,
		options->minPA,
		options->maxPA,
	};
	char text[64];
	for (uint8_t i = 0; i < NUMBER_COUNT; ++i) {
		if (i < BYTE_COUNT) {
			snprintf(text, sizeof(text), "%s %d", numbers[i].name, bytes[i]);
		} else {
			const float rating = i == BYTE_COUNT ? options->minRating : options->maxRating;
			snprintf(text, sizeof(text), "%s %+.2f", numbers[i].name, (double)rating);
		}
		setChip(CHIP_NUMBER + i, mask & numbers[i].filter, text);
	}

	const Club *club = mask & FILTER_HAS_CLUB ? entities_getClub(options->clubIndex) : NULL;
	snprintf(text, sizeof(text), "Club: %s", club != NULL ? club->shortName : "");
	setChip(CHIP_CLUB, club != NULL, text);
	const Nation *nation = mask & FILTER_HAS_NATIONALITY ? entities_getNation(options->nationalityIndex) : NULL;
	snprintf(text, sizeof(text), "Nationality: %s", nation != NULL ? nation->name : "");
	setChip(CHIP_NATION, nation != NULL, text);

	for (uint8_t i = 0; i < POSITION_COUNT; ++i) {
		snprintf(text, sizeof(text), "Pos: %s", positions[i].name);
		setChip(CHIP_POSITION + i, mask & FILTER_HAS_POSITION && options->positions & (1u << i), text);
	}

	setChip(CHIP_SHORTLISTED, mask & FILTER_HAS_SHORTLIST, "Shortlisted");
	snprintf(
		text,
		sizeof(text),
		"%s ≥ %s",
		options->isLoan ? "Loan" : "Transfer",
		interest_getLevelName(options->minInterest));
	setChip(CHIP_INTEREST, mask & FILTER_HAS_MIN_INTEREST, text);

	const bool hasResults = vector_length(gameContext.searchResults->data) > 0;
	setChip(CHIP_ALL, mask == 0 && hasResults, "Showing: all");
	if (!hasResults && GetFocus() == search.clearAll) {
		SetFocus(search.window.handle);
	}
	ShowWindow(search.clearAll, hasResults ? SW_SHOWNA : SW_HIDE);

	nativeWindow_arrange(&search.window);
}

static void removeFilter(const uint8_t chip) {
	if (chip < CHIP_CLUB) {
		SetWindowTextW(search.numbers[chip], L"");
	} else if (chip == CHIP_CLUB) {
		SetWindowTextW(search.club, L""); // which turns the filter off, as if the user had done it
	} else if (chip == CHIP_NATION) {
		SetWindowTextW(search.nation, L"");
	} else if (chip < CHIP_SHORTLISTED) {
		toggle_setChecked(search.positions[chip - CHIP_POSITION], false);
	} else if (chip == CHIP_SHORTLISTED) {
		toggle_setChecked(search.shortlisted, false);
	} else if (chip == CHIP_INTEREST) {
		SendMessageW(search.interest, CB_SETCURSEL, 0, 0);
	}
	applyFilters();
}

// Drawing

static float getResultsText(char *text, const size_t size) {
	const size_t count = vector_length(gameContext.searchResults->data);
	char number[FORMATTER_NUMBER_SIZE];
	snprintf(number, sizeof(number), "%zu", count);
	formatter_printNumber(number);
	snprintf(text, size, count == 1 ? "%s result" : "%s results", number);
	return canvas_measureText(TEXT_NAME, text);
}

static void drawTopbar(const float width) {
	const Palette *palette = canvas_getPalette();
	canvas_fillBox((Box){0.f, 0.f, width, TOPBAR_HEIGHT - 1.f}, 0.f, palette->topbar);
	canvas_fillBox((Box){0.f, TOPBAR_HEIGHT - 1.f, width, TOPBAR_HEIGHT}, 0.f, palette->border);
	const float bottom = TOPBAR_HEIGHT - 1.f;
	canvas_drawText(TEXT_BODY_STRONG, "Show:", (Box){10.f, 0.f, 48.f, bottom}, ALIGN_LEFT, palette->text);

	float right = width - 14.f;
	char text[96];
	if (gameContext.gameVersion[0] != '\0') {
		snprintf(text, sizeof(text), "📝 %s", gameContext.gameVersion);
		canvas_drawText(TEXT_BODY, text, (Box){right - 300.f, 0.f, right, bottom}, ALIGN_RIGHT, palette->dim);
		right -= canvas_measureText(TEXT_BODY, text) + 16.f;
	}
#ifndef MOCKS_MODE
	if (processContext.handle == NULL || !gameContext.gameKey) {
		return;
	}
#endif
	if (gameContext.currentDate.year > 1900) {
		const DayMonthYearTime date = date_prettify(gameContext.currentDate);
		snprintf(
			text,
			sizeof(text),
			"📅 %s %d%s, %d %s",
			date.month,
			date.day,
			date_getOrdinal(date.day),
			date.year,
			date.timeString);
		canvas_drawText(TEXT_BODY, text, (Box){right - 300.f, 0.f, right, bottom}, ALIGN_RIGHT, palette->dim);
	}
}

static void drawWindow(NativeWindow *window, const float width) {
	const Palette *palette = canvas_getPalette();
	window->contentWidth = 720.f;

	drawTopbar(width);

	const float barBottom = TOPBAR_HEIGHT + search.filterBarHeight;
	canvas_fillBox((Box){search.resultsLeft, TOPBAR_HEIGHT, width, barBottom}, 0.f, palette->topbar);
	canvas_fillBox((Box){search.resultsLeft, barBottom, width, barBottom + 1.f}, 0.f, palette->border);
	char text[FORMATTER_NUMBER_SIZE + 16];
	const float left = search.resultsLeft + 12.f;
	const float textRight = left + getResultsText(text, sizeof(text)) + 2.f;
	const Box results = {left, TOPBAR_HEIGHT + 6.f, textRight, TOPBAR_HEIGHT + 6.f + CHIP_HEIGHT};
	canvas_drawText(TEXT_NAME, text, results, ALIGN_LEFT, palette->separator);

	RECT client;
	GetClientRect(window->handle, &client);
	const float bottom = nativeWindow_toDips(window, client.bottom);
	const float statusTop = bottom - STATUS_HEIGHT;
	canvas_fillBox((Box){search.resultsLeft - 1.f, TOPBAR_HEIGHT, search.resultsLeft, statusTop}, 0.f, palette->border);
	canvas_fillBox((Box){0.f, statusTop, width, statusTop + 1.f}, 0.f, palette->cardBorder);
	const Box status = {6.f, statusTop + 1.f, width - 130.f, bottom};
	canvas_drawText(TEXT_BODY, search.status, status, ALIGN_LEFT, palette->text);
	snprintf(text, sizeof(text), "%s %d.%d.%d", APP_NAME, APP_VERSION_MAJOR, APP_VERSION_MINOR, APP_VERSION_PATCH);
	const Box version = {width - 130.f, statusTop + 1.f, width - 9.f, bottom};
	canvas_drawText(TEXT_BODY, text, version, ALIGN_RIGHT, palette->dim);
}

/** A line of the pitch, given in the units its markings are laid out in: 240 across and 360 down. */
static void drawLine(const float left, const float top, const float right, const float bottom) {
	const float x = PITCH_WIDTH / 240.f;
	const float y = PITCH_HEIGHT / 360.f;
	const Box line = {
		PITCH_LEFT + left * x - 1.5f,
		PITCH_TOP + top * y - 1.5f,
		PITCH_LEFT + right * x + 1.5f,
		PITCH_TOP + bottom * y + 1.5f,
	};
	canvas_fillBox(line, 0.f, 0xccccccff);
}

static void drawPitch(void) {
	const Colour dark = 0x009150ff;
	const Colour light = 0x17a45cff;
	const float right = PITCH_LEFT + PITCH_WIDTH;
	canvas_fillBox((Box){PITCH_LEFT, PITCH_TOP, right, PITCH_TOP + 40.f}, 10.f, dark);
	canvas_fillBox((Box){PITCH_LEFT, PITCH_TOP + 200.f, right, PITCH_TOP + PITCH_HEIGHT}, 10.f, light);
	for (int i = 0; i < 10; ++i) {
		const float top = PITCH_TOP + 18.f + 22.f * (float)i;
		canvas_fillBox((Box){PITCH_LEFT, top, right, top + 22.f}, 0.f, i % 2 == 0 ? light : dark);
	}

	drawLine(20.f, 20.f, 220.f, 20.f);
	drawLine(20.f, 340.f, 220.f, 340.f);
	drawLine(20.f, 20.f, 20.f, 340.f);
	drawLine(220.f, 20.f, 220.f, 340.f);
	drawLine(20.f, 180.f, 220.f, 180.f);
	canvas_strokeCircle(PITCH_LEFT + PITCH_WIDTH * .5f, PITCH_TOP + PITCH_HEIGHT * .5f, 24.6f, 3.f, 0xccccccff);
	drawLine(72.f, 20.f, 72.f, 68.f);
	drawLine(168.f, 20.f, 168.f, 68.f);
	drawLine(72.f, 68.f, 168.f, 68.f);
	drawLine(72.f, 292.f, 72.f, 340.f);
	drawLine(168.f, 292.f, 168.f, 340.f);
	drawLine(72.f, 292.f, 168.f, 292.f);
}

static void drawSearchBox(HWND entry, const Box box) {
	const Palette *palette = canvas_getPalette();
	entry_draw(entry, box, palette->entry, palette->cardBorder);
	canvas_drawIcon(ICON_SEARCH, box.left + 9.f, box.top + 6.f, palette->label);
	if (GetWindowTextLengthW(entry) > 0) {
		canvas_drawIcon(ICON_CLOSE, box.right - 19.f, box.top + 9.f, palette->separator);
	}
}

static void drawSidebar(NativeWindow *window, const float width) {
	const Palette *palette = canvas_getPalette();
	window->contentHeight = 696.f;
	canvas_fillBox((Box){0.f, 0.f, width, 1e4f}, 0.f, palette->sidebar);

	static const struct {
		const char *text;
		float top;
	} headings[] = {{"FILTERS", 10.f}, {"POSITIONS", 239.f}, {"INTEREST IN JOINING", 533.f}};
	for (uint8_t i = 0; i < ARRAYSIZE(headings); ++i) {
		const Box box = {SIDEBAR_LEFT, headings[i].top, SIDEBAR_RIGHT, headings[i].top + 16.f};
		canvas_drawText(TEXT_SECTION, headings[i].text, box, ALIGN_LEFT, palette->text);
	}

	drawSearchBox(search.club, clubBox);
	drawSearchBox(search.nation, nationBox);
	static const char *const labels[] = {"Age", "CA", "PA", "Rating"};
	for (uint8_t i = 0; i < NUMBER_COUNT; ++i) {
		const Box box = numbers[i].box;
		entry_draw(search.numbers[i], box, palette->entry, palette->cardBorder);
		if (i % 2 == 0) {
			const Box label = {SIDEBAR_LEFT, box.top, SIDEBAR_LEFT + 44.f, box.bottom};
			canvas_drawText(TEXT_NAME, labels[i / 2], label, ALIGN_CENTRE, palette->text);
			canvas_drawText(TEXT_BODY, "-", (Box){89.f, box.top, 102.f, box.bottom}, ALIGN_CENTRE, palette->muted);
		}
	}

	drawPitch();
}

// Layout

static void placeButton(HWND button, const float left, const float middle, const float height) {
	const float top = floorf(middle - height * .5f);
	const Box box = {left, top, left + button_measure(button), top + height};
	nativeWindow_placeControl(&search.window, button, box);
}

static void placeTopbar(void) {
	const HWND buttons[] = {search.currentPlayer, search.bestEleven, search.squadDepth, search.myClub};
	float left = 48.f;
	for (uint8_t i = 0; i < ARRAYSIZE(buttons); ++i) {
		placeButton(buttons[i], left, 22.f, 24.f);
		left += button_measure(buttons[i]) + 4.f;
	}
}

/** Puts the chips after the number of results, on as many lines as they need. */
static void placeChips(const float width) {
	char text[FORMATTER_NUMBER_SIZE + 16];
	const float lineStart = search.resultsLeft + 12.f;
	float left = lineStart + getResultsText(text, sizeof(text)) + 16.f;
	float middle = TOPBAR_HEIGHT + 6.f + CHIP_HEIGHT * .5f;
	for (uint8_t i = 0; i <= CHIP_COUNT; ++i) {
		const bool isChip = i < CHIP_COUNT;
		if (isChip && !(search.shownChips & (1u << i))) {
			continue;
		}
		HWND button = isChip ? search.chips[i] : search.clearAll;
		const float right = left + button_measure(button);
		if (right > width - 8.f && left > lineStart) {
			left = lineStart;
			middle += CHIP_HEIGHT + CHIP_GAP;
		}
		if (!isChip) {
			left += 8.f;
		}
		placeButton(button, left, middle, isChip ? CHIP_HEIGHT : 24.f);
		left += button_measure(button) + CHIP_GAP;
	}
	search.filterBarHeight = middle + CHIP_HEIGHT * .5f + 6.f - TOPBAR_HEIGHT;
}

static void setFonts(void) {
	const HFONT previous[] = {search.searchFont, search.numberFont};
	search.searchFont = nativeWindow_createFont(&search.window, L"Segoe UI", 12.f, FW_NORMAL);
	search.numberFont = nativeWindow_createFont(&search.window, L"Segoe UI", 13.2f, FW_NORMAL);
	search.fontDpi = search.window.dpi;
	entry_setFont(search.club, search.searchFont);
	entry_setFont(search.nation, search.searchFont);
	for (uint8_t i = 0; i < NUMBER_COUNT; ++i) {
		entry_setFont(search.numbers[i], search.numberFont);
	}
	DeleteObject(previous[0]);
	DeleteObject(previous[1]);
}

static void arrangeWindow(NativeWindow *window) {
	if (search.fontDpi != window->dpi) {
		search.sidebar.dpi = window->dpi;
		setFonts();
	}

	RECT client;
	GetClientRect(window->handle, &client);
	const float width = nativeWindow_toDips(window, client.right);
	const float bottom = nativeWindow_toDips(window, client.bottom) - STATUS_HEIGHT;

	drawSidebar(&search.sidebar, SIDEBAR_WIDTH); // for its height
	float sidebarWidth = SIDEBAR_WIDTH;
	if (search.sidebar.contentHeight > bottom - TOPBAR_HEIGHT) {
		sidebarWidth += nativeWindow_toDips(window, GetSystemMetricsForDpi(SM_CXVSCROLL, window->dpi));
	}
	nativeWindow_placeControl(window, search.sidebar.handle, (Box){0.f, TOPBAR_HEIGHT, sidebarWidth, bottom});

	search.resultsLeft = sidebarWidth + 1.f;

	placeTopbar();
	placeChips(width);
	const float tableTop = TOPBAR_HEIGHT + search.filterBarHeight + 1.f;
	playerTable_place((Box){search.resultsLeft, tableTop, width, fmaxf(tableTop, bottom)});
}

static void arrangeSidebar(NativeWindow *window) {
	suggestions_hide(&search.clubs);
	suggestions_hide(&search.nations);

	entry_place(search.club, window, clubBox, 31.f, 24.f);
	entry_place(search.nation, window, nationBox, 31.f, 24.f);
	for (uint8_t i = 0; i < NUMBER_COUNT; ++i) {
		entry_place(search.numbers[i], window, numbers[i].box, 5.f, 1.f);
	}
	for (uint8_t i = 0; i < POSITION_COUNT; ++i) {
		const float left = positions[i].x - POSITION_WIDTH * .5f;
		const float top = positions[i].y - TOGGLE_HEIGHT * .5f;
		const Box box = {left, top, left + POSITION_WIDTH, top + TOGGLE_HEIGHT};
		nativeWindow_placeControl(window, search.positions[i], box);
	}

	const float transferRight = SIDEBAR_LEFT + toggle_measureCheckBox("Transfer", TEXT_BODY);
	const float loanLeft = transferRight + 12.f;
	const float loanRight = loanLeft + toggle_measureCheckBox("Loan", TEXT_BODY);
	const float shortlistedRight = SIDEBAR_LEFT + toggle_measureCheckBox("Shortlisted only", TEXT_BODY);
	nativeWindow_placeControl(window, search.transfer, (Box){SIDEBAR_LEFT, 556.f, transferRight, 578.f});
	nativeWindow_placeControl(window, search.loan, (Box){loanLeft, 556.f, loanRight, 578.f});
	dropdown_place(search.interest, window, interestBox);
	nativeWindow_placeControl(window, search.shortlisted, (Box){SIDEBAR_LEFT, 620.f, shortlistedRight, 642.f});
	nativeWindow_placeControl(window, search.clearFilters, (Box){SIDEBAR_LEFT, 650.f, SIDEBAR_RIGHT, 686.f});
}

// Messages

static void onClick(const WORD id) {
	if (id >= ID_CHIP) {
		removeFilter((uint8_t)(id - ID_CHIP));
		return;
	}
	if (id >= ID_POSITION) {
		applyFilters();
		return;
	}
	switch (id) {
		case ID_CURRENT_PLAYER: callbacks_onShowCurrentPlayer(); break;
		case ID_BEST_ELEVEN: ui_createBestElevenWindow(); break;
		case ID_SQUAD_DEPTH: ui_createSquadDepthWindow(); break;
		case ID_MY_CLUB: showMyClub(); break;
		case ID_CLEAR_ALL:
		case ID_CLEAR_FILTERS: clearFilters(); break;
		case ID_SHORTLISTED: applyFilters(); break;
		case ID_TRANSFER:
		case ID_LOAN:
			// The Interest column follows this switch, so even an unfiltered list needs drawing again
			playerSearch_readFilters();
			if (gameContext.filterOptions.filterMask || vector_length(gameContext.searchResults->data) > 0) {
				searchHandler_doSearch(false);
			}
			break;
		default: break;
	}
}

static void onCommand(const WORD id, const WORD notification) {
	if (notification == BN_CLICKED) {
		onClick(id);
	} else if (id == ID_INTEREST && notification == CBN_SELCHANGE) {
		applyFilters();
	} else if (notification == ENTRY_ENTERED) {
		searchHandler_doSearch(true);
	} else if (notification == EN_CHANGE && (id == ID_CLUB || id == ID_NATION)) {
		InvalidateRect(search.sidebar.handle, NULL, FALSE); // for the button that clears it
		if (!search.isFilling && id == ID_CLUB) {
			onClubTyped();
		} else if (!search.isFilling) {
			onNationTyped();
		}
	}
}

/** @returns whether the click was on the frame of an entry, which then has the focus */
static bool clickEntry(HWND entry, const Box box, const float x, const float y) {
	if (x < box.left || x >= box.right || y < box.top || y >= box.bottom) {
		return false;
	}
	if ((entry == search.club || entry == search.nation) && x >= box.right - 26.f) {
		SetWindowTextW(entry, L"");
	}
	SetFocus(entry);
	return true;
}

static bool handleSidebarMessage(
	NativeWindow *window,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	LRESULT *result) {
	switch (message) {
		case WM_COMMAND: onCommand(LOWORD(wParam), HIWORD(wParam)); return true;
		case WM_CTLCOLOREDIT: {
			const Palette *palette = canvas_getPalette();
			*result = nativeWindow_colourEdit((HDC)wParam, palette->text, palette->entry);
			return true;
		}
		case WM_DRAWITEM: *result = SendMessageW(search.interest, message, wParam, lParam); return true;
		case WM_LBUTTONDOWN: {
			const float x = nativeWindow_toDips(window, GET_X_LPARAM(lParam));
			const float y = nativeWindow_toDips(window, GET_Y_LPARAM(lParam)) + window->scroll;
			bool isOnEntry = clickEntry(search.club, clubBox, x, y) || clickEntry(search.nation, nationBox, x, y);
			for (uint8_t i = 0; i < NUMBER_COUNT && !isOnEntry; ++i) {
				isOnEntry = clickEntry(search.numbers[i], numbers[i].box, x, y);
			}
			return isOnEntry;
		}
		default: return false;
	}
}

static bool handleWindowMessage(
	NativeWindow *window,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	LRESULT *result) {
	(void)window;
	switch (message) {
		case WM_COMMAND: onCommand(LOWORD(wParam), HIWORD(wParam)); return true;
		case WM_NOTIFY: return playerTable_handleNotify((const NMHDR *)lParam, result);
		case WM_MOVE:
			suggestions_hide(&search.clubs);
			suggestions_hide(&search.nations);
			return false;
		default: return false;
	}
}

static void destroyWindow(NativeWindow *window) {
	(void)window;
	clubSearch_cancel();
	playerTable_destroy();
	DeleteObject(search.searchFont);
	DeleteObject(search.numberFont);
	memset(&search, 0, sizeof(search));
	PostQuitMessage(0);
}

static const NativeWindowType windowType = {
	.draw = drawWindow,
	.arrange = arrangeWindow,
	.handleMessage = handleWindowMessage,
	.destroy = destroyWindow,
	.openWidth = 1255.f,
	.openHeight = 820.f,
	.isPage = true,
};

static const NativeWindowType sidebarType = {
	.draw = drawSidebar,
	.arrange = arrangeSidebar,
	.handleMessage = handleSidebarMessage,
};

// Opening

static void createSidebar(void) {
	HWND parent = search.sidebar.handle;
	search.club = entry_create(parent, ID_CLUB, 0, L"Filter by club");
	search.nation = entry_create(parent, ID_NATION, 0, L"Filter by nation");
	for (uint8_t i = 0; i < NUMBER_COUNT; ++i) {
		search.numbers[i] = entry_create(parent, ID_NUMBER + i, 0, NULL);
	}
	for (uint8_t i = 0; i < POSITION_COUNT; ++i) {
		const uint8_t position = positionOrder[i];
		search.positions[position] = toggle_create(parent, ID_POSITION + position, positions[position].name, false);
	}
	search.transfer = toggle_createRadio(parent, ID_TRANSFER, "Transfer", true, true);
	search.loan = toggle_createRadio(parent, ID_LOAN, "Loan", false, false);
	search.interest = dropdown_create(parent, ID_INTEREST);
	SetWindowLongW(search.interest, GWL_STYLE, GetWindowLongW(search.interest, GWL_STYLE) | WS_GROUP);
	dropdown_addItem(search.interest, "Any");
	for (InterestLevel i = INTEREST_LEVEL_WILL_TALK; i <= INTEREST_LEVEL_EXTREMELY_INTERESTED; ++i) {
		dropdown_addItem(search.interest, interest_getLevelName(i));
	}
	SendMessageW(search.interest, CB_SETCURSEL, 0, 0);
	search.shortlisted = toggle_createCheckBox(parent, ID_SHORTLISTED, "Shortlisted only", false, TEXT_BODY);
	search.clearFilters = button_create(parent, ID_CLEAR_FILTERS, "Clear filters", BUTTON_FRAMED);

	suggestions_create(&search.clubs, search.club, chooseClub);
	suggestions_create(&search.nations, search.nation, chooseNation);

	tips_create(&search.tips, &search.sidebar);
	wchar_t tip[] = L"The least interest to show";
	TOOLINFOW tool = {
		.cbSize = sizeof(tool),
		.uFlags = TTF_SUBCLASS | TTF_IDISHWND,
		.hwnd = parent,
		.uId = (UINT_PTR)search.interest,
		.lpszText = tip,
	};
	SendMessageW(search.tips.tooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool);
}

bool ui_createPlayerSearchWindow(void) {
	if (!nativeWindow_create(&search.window, &windowType)) {
		return false;
	}
	HWND parent = search.window.handle;
	search.currentPlayer = button_create(parent, ID_CURRENT_PLAYER, "Current player", BUTTON_FLAT);
	search.bestEleven = button_create(parent, ID_BEST_ELEVEN, "Best XI", BUTTON_FLAT);
	search.squadDepth = button_create(parent, ID_SQUAD_DEPTH, "Squad Depth", BUTTON_FLAT);
	search.myClub = button_create(parent, ID_MY_CLUB, "My club", BUTTON_FLAT);
	ShowWindow(search.myClub, SW_HIDE);

	if (!nativeWindow_createChild(&search.sidebar, &sidebarType, parent)) {
		DestroyWindow(parent);
		memset(&search, 0, sizeof(search));
		return false;
	}
	createSidebar();

	for (uint8_t i = 0; i < CHIP_COUNT; ++i) {
		search.chips[i] = button_create(parent, ID_CHIP + i, "", BUTTON_CHIP);
		ShowWindow(search.chips[i], SW_HIDE);
	}
	EnableWindow(search.chips[CHIP_ALL], FALSE);
	search.clearAll = button_create(parent, ID_CLEAR_ALL, "clear all", BUTTON_LINK);
	ShowWindow(search.clearAll, SW_HIDE);

	playerTable_create(&search.window, ID_TABLE);
	nativeWindow_open(&search.window, WINDOW_PLAYER_SEARCH);
	return true;
}

void ui_renderPlayerSearchWindow(void) {
	if (isOpen()) {
		playerTable_refresh();
		nativeWindow_refresh(&search.sidebar);
		nativeWindow_refresh(&search.window);
	}
}

/** Draws the text around the edges again. The controls stay as they are. */
static void redrawText(void) {
	if (isOpen()) {
		InvalidateRect(search.window.handle, NULL, FALSE);
	}
}

void ui_updateInGameDate(void) {
	redrawText();
}

void ui_updateGameVersion(void) {
	redrawText();
}

void ui_updateMyClubButton(void) {
	const bool hasMyClub = manager_getClubIndex() >= 0;
	if (isOpen() && hasMyClub != search.hasMyClub) {
		search.hasMyClub = hasMyClub;
		ShowWindow(search.myClub, hasMyClub ? SW_SHOWNA : SW_HIDE);
	}
}

void ui_setCurrentStatus(const char *status) {
	if (strcmp(status, search.status) != 0) { // it's set every second while the game isn't running
		snprintf(search.status, sizeof(search.status), "%s", status);
		redrawText();
	}
}
