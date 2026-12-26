// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Keeps the app's files in a made-up %LOCALAPPDATA%, whose name no code page has all the letters of.

#include "app/options.h"
#include "app/helpers/formatter.h"
#include "app/helpers/vector.h"
#include "app/types.h"
#include "app/ui.h"
#include "core/logger.h"
#include "platform/platform.h"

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
static int refreshes = 0;

void ui_refreshAllWindows(void) {
	++refreshes;
}

static void writeFile(const wchar_t *path, const char *text) {
	FILE *file = _wfopen(path, L"w");
	CHECK(file != NULL);
	if (file != NULL) {
		fputs(text, file);
		fclose(file);
	}
}

int main(void) {
	wchar_t root[MAX_PATH];
	GetTempPathW(MAX_PATH - 40, root);
	swprintf(root + wcslen(root), 40, L"yast-%lu-Жук-José-李", GetCurrentProcessId());
	CHECK(CreateDirectoryW(root, NULL));
	SetEnvironmentVariableW(L"LOCALAPPDATA", root);

	wchar_t log[PLATFORM_PATH_LENGTH];
	CHECK(logger_init());
	CHECK(platform_getDataPath(L"yast.log", log));
	CHECK(platform_getModifiedTime(log) != 0);

	// The first run gets a file to edit, whether it's the defaults or the one next to the app
	wchar_t options[PLATFORM_PATH_LENGTH];
	CHECK(platform_getDataPath(L"options.yaml", options));
	CHECK(platform_getModifiedTime(options) == 0);
	options_init();
	CHECK(platform_getModifiedTime(options) != 0);
	CHECK(vector_length(gameContext.options.formations) > 0);

	// After that, it's the one in use
	writeFile(options, "dark-mode: true\nformations:\n  - name: \"Mine\"\n    positions: GK DL DC DC DR MC MC MC AML AMR ST\n");
	options_init();
	CHECK(gameContext.options.darkMode);
	CHECK(vector_length(gameContext.options.formations) == 1);
	options_reloadIfChanged();
	CHECK(refreshes == 0);
	Sleep(20); // the clock that files are stamped with is a coarse one
	writeFile(options, "dark-mode: false\n");
	options_reloadIfChanged();
	CHECK(refreshes == 1 && !gameContext.options.darkMode);

	// Copying from next to the app, with this program as the file, never replaces anything
	wchar_t copy[PLATFORM_PATH_LENGTH];
	CHECK(platform_getDataPath(L"copy.exe", copy));
	CHECK(platform_copyFromExecutableDirectory(L"options-test.exe", copy));
	CHECK(!platform_copyFromExecutableDirectory(L"options-test.exe", copy));
	CHECK(!platform_copyFromExecutableDirectory(L"no-such-file", log));

	logger_shutdown();
	SetEnvironmentVariableW(L"LOCALAPPDATA", NULL);
	CHECK(!platform_getDataPath(L"yast.log", log) && log[0] == L'\0');

	const wchar_t *const files[] = {options, copy, L"yast.log"};
	for (int i = 0; i < 3; ++i) {
		wchar_t path[MAX_PATH * 2];
		swprintf(path, ARRAYSIZE(path), i == 2 ? L"%ls\\YaST\\%ls" : L"%.0ls%ls", root, files[i]);
		CHECK(DeleteFileW(path));
	}
	wchar_t folder[MAX_PATH * 2];
	swprintf(folder, ARRAYSIZE(folder), L"%ls\\YaST", root);
	CHECK(RemoveDirectoryW(folder));
	CHECK(RemoveDirectoryW(root));
	return failures;
}
