// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Keeps made-up careers' favourites in a made-up %LOCALAPPDATA%.

#include "app/favourites.h"
#include "app/helpers/date.h"
#include "core/logger.h"
#include "platform/platform.h"

#include <stdio.h>
#include <windows.h>

#define CHECK(condition)                                      \
	do {                                                        \
		if (!(condition)) {                                       \
			fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
			++failures;                                             \
		}                                                         \
	} while (0)

#define CAREER ((Career){.id = 0x312FAC, .created = 0x07EA5A7A})
#define OTHER_CAREER ((Career){.id = 0x312FAC, .created = 0x07EA8B65})

GameContext gameContext = {0};

static int failures = 0;
static Player players[3];
static wchar_t path[PLATFORM_PATH_LENGTH];

static void setDate(const uint16_t year, const uint16_t day) {
	gameContext.currentDate = (DateTime){.days = day, .year = year};
}

static void reload(void) {
	favourites_open((Career){0});
	favourites_open(CAREER);
}

static int countLines(const char *start) {
	int count = 0;
	char line[1024];
	FILE *file = _wfopen(path, L"rb");
	while (file != NULL && fgets(line, sizeof(line), file) != NULL) {
		count += strncmp(line, start, strlen(start)) == 0;
	}
	if (file != NULL) {
		fclose(file);
	}
	return count;
}

static void write(const wchar_t *mode, const char *text) {
	FILE *file = _wfopen(path, mode);
	CHECK(file != NULL);
	if (file != NULL) {
		fputs(text, file);
		fclose(file);
	}
}

static void testMonths(void) {
	static const struct {
		Date from;
		uint8_t months;
		Date to;
	} cases[] = {
		{{15, 2024}, 1, {46, 2024}},	// 15 January to 15 February
		{{31, 2024}, 1, {59, 2024}},	// 31 January to the end of February
		{{59, 2024}, 1, {87, 2024}},	// 28 February to 28 March
		{{90, 2024}, 1, {120, 2024}}, // 31 March to 30 April
		{{365, 2024}, 1, {31, 2025}}, // 31 December to 31 January
		{{335, 2024}, 1, {1, 2025}},	// 1 December to 1 January
		{{243, 2024}, 6, {59, 2025}}, // 31 August to the end of February
		{{1, 2024}, 12, {1, 2025}},
	};
	for (size_t i = 0; i < ARRAYSIZE(cases); ++i) {
		CHECK(date_compare(date_addMonths(cases[i].from, cases[i].months), cases[i].to) == 0);
	}
	CHECK(date_compare((Date){365, 2023}, (Date){1, 2024}) < 0);
	CHECK(date_compare((Date){2, 2024}, (Date){1, 2024}) > 0);
}

static void testSnapshots(void) {
	// Without a career there is nowhere to keep them
	setDate(2024, 15);
	favourites_open((Career){0});
	CHECK(!favourites_toggle(&players[0]) && !favourites_contains(1));

	// The first is taken at once, and the next a month later
	favourites_open(CAREER);
	CHECK(platform_getModifiedTime(path) == 0);
	CHECK(favourites_toggle(&players[0]) && favourites_contains(1) && !favourites_contains(2));
	CHECK(countLines("yast-career,1") == 1 && countLines("favourite,1,2024,15") == 1);
	CHECK(countLines("snapshot,1,2024,15,120,5000000,40,41,42,") == 1);
	setDate(2024, 45);
	favourites_update();
	CHECK(countLines("snapshot,") == 1);
	setDate(2024, 46);
	players[0].ca = 125;
	favourites_update();
	favourites_update();
	CHECK(countLines("snapshot,") == 2 && countLines("snapshot,1,2024,46,125,") == 1);
	reload();
	favourites_update();
	CHECK(favourites_contains(1) && countLines("snapshot,") == 2);

	// A long gap still gives one
	setDate(2024, 200);
	favourites_update();
	CHECK(countLines("snapshot,") == 3);

	// Going back to an older save starts again from there
	setDate(2024, 100);
	favourites_update();
	favourites_update();
	reload();
	favourites_update();
	CHECK(countLines("snapshot,") == 4 && countLines("snapshot,1,2024,100,") == 1);
	setDate(2024, 130);
	favourites_update();
	CHECK(countLines("snapshot,") == 5);

	// Every value is there: the type, ID, date, CA, value, attributes and positions
	char line[1024] = "";
	FILE *file = _wfopen(path, L"rb");
	while (file != NULL && fgets(line, sizeof(line), file) != NULL) {
	}
	if (file != NULL) {
		fclose(file);
	}
	int commas = 0;
	for (const char *at = line; *at != '\0'; ++at) {
		commas += *at == ',';
	}
	CHECK(commas == 5 + ATTRIBUTE_COUNT + 15);
	CHECK(strstr(line, ",101,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15\n") != NULL);

	// Careers don't share them, even with the same ID
	favourites_open(OTHER_CAREER);
	CHECK(!favourites_contains(1));
	CHECK(favourites_toggle(&players[1]));
	favourites_open(CAREER);
	CHECK(favourites_contains(1) && !favourites_contains(2) && countLines("favourite,2") == 0);

	// Someone who has left the game stays a favourite
	gameContext.playerCount = 0;
	setDate(2024, 200);
	favourites_update();
	CHECK(favourites_contains(1) && countLines("snapshot,") == 5);
	gameContext.playerCount = ARRAYSIZE(players);
}

static void testRemoval(void) {
	setDate(2024, 200);
	CHECK(favourites_toggle(&players[1]) && favourites_toggle(&players[2]));
	const int snapshots = countLines("snapshot,1,");

	// His snapshots stay, no more are taken, and he carries on if he's added again
	CHECK(favourites_toggle(&players[0]) && !favourites_contains(1));
	setDate(2024, 240);
	favourites_update();
	reload();
	CHECK(!favourites_contains(1) && countLines("snapshot,1,") == snapshots);
	CHECK(favourites_toggle(&players[0]) && favourites_contains(1));
	CHECK(countLines("snapshot,1,") == snapshots + 1);

	// Six months after 19 July is 19 January. Adding someone again saves him.
	setDate(2024, 200);
	CHECK(favourites_toggle(&players[0]) && favourites_toggle(&players[1]));
	setDate(2024, 210);
	CHECK(favourites_toggle(&players[1]));
	setDate(2025, 18);
	favourites_update();
	CHECK(countLines("snapshot,1,") == snapshots + 1);
	setDate(2025, 19);
	favourites_update();
	CHECK(countLines("snapshot,1,") == 0 && countLines("favourite,1,") == 0 && countLines("unfavourite,1,") == 0);
	CHECK(countLines("yast-career,1") == 1 && countLines("snapshot,2,") >= 2 && countLines("snapshot,3,") >= 2);
	reload();
	CHECK(!favourites_contains(1) && favourites_contains(2) && favourites_contains(3));
}

static void testDamage(void) {
	// A line that was cut off counts for nothing, even once more follow it
	const int snapshots = countLines("snapshot,2,");
	write(L"ab", "unfavourite,2,2025,2");
	reload();
	CHECK(favourites_contains(2));
	setDate(2025, 100);
	favourites_update();
	reload();
	CHECK(favourites_contains(2) && countLines("snapshot,2,") == snapshots + 1);
	CHECK(countLines("unfavourite,2,2025,2?") == 1);

	// Nothing changes if it can't be saved
	SetFileAttributesW(path, FILE_ATTRIBUTE_READONLY);
	CHECK(!favourites_toggle(&players[0]) && !favourites_contains(1));
	CHECK(!favourites_toggle(&players[1]) && favourites_contains(2));
	SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
	CHECK(favourites_toggle(&players[0]) && favourites_contains(1));

	// A file from a later version is left alone
	write(L"wb", "yast-career,2\nfavourite,1,2024,15\n");
	reload();
	CHECK(!favourites_contains(1) && !favourites_toggle(&players[0]));
	favourites_update();
	CHECK(countLines("") == 2);
}

int main(void) {
	wchar_t root[MAX_PATH];
	GetTempPathW(MAX_PATH - 40, root);
	swprintf(root + wcslen(root), 40, L"yast-favourites-%lu", GetCurrentProcessId());
	CHECK(CreateDirectoryW(root, NULL));
	SetEnvironmentVariableW(L"LOCALAPPDATA", root);
	CHECK(platform_getDataPath(L"career-00312FAC-07EA5A7A.csv", path));

	for (uint32_t i = 0; i < ARRAYSIZE(players); ++i) {
		players[i] = (Player){.uid = i + 1, .ca = 120, .guideValue = 5000000};
		for (uint8_t j = 0; j < ATTRIBUTE_COUNT; ++j) {
			players[i].attributes[j] = 40 + j;
		}
		for (uint8_t j = 0; j < sizeof(players[i].positions); ++j) {
			players[i].positions[j] = j + 1;
		}
	}
	gameContext.players = players;
	gameContext.playerCount = ARRAYSIZE(players);

	testMonths();
	testSnapshots();
	testRemoval();
	testDamage();

	CHECK(DeleteFileW(path));
	CHECK(platform_getDataPath(L"career-00312FAC-07EA8B65.csv", path) && DeleteFileW(path));
	*wcsrchr(path, L'\\') = L'\0';
	CHECK(RemoveDirectoryW(path)); // so no copies are left behind
	CHECK(RemoveDirectoryW(root));
	return failures;
}
