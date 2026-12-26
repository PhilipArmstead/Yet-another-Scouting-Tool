// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Runs the cache's threads and the queue that publishes their work on the main thread, with mock data.
// The rest of the app is replaced by the functions below.

#define MOCKS_MODE

#include "app/cache.c"

#include <stdio.h>

#define POSTING_THREADS 4
#define CALLS_PER_THREAD 1000

ProcessContext processContext = {0};
GameContext gameContext = {0};

static DWORD mainThreadId;
static int failures = 0;
static int finishedRuns = 0;

#define CHECK(condition)                                      \
	do {                                                        \
		if (!(condition)) {                                       \
			fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
			++failures;                                             \
		}                                                         \
	} while (0)

void ui_setCurrentStatus(const char *status) {
	CHECK(GetCurrentThreadId() == mainThreadId);
	CHECK(strcmp(status, "900 players cached") == 0);
	// Interest needs the clubs and nations, so they have to be published by now
	CHECK(gameContext.clubCount > 0 && gameContext.nationCount > 0);
	CHECK(gameContext.playerCount == 900);
	for (uint64_t i = 0; i < gameContext.playerCount; ++i) {
		CHECK(gameContext.players[i].uid != 0);
	}
	++finishedRuns;
}

void ui_rerenderPlayerWindows(void) {
}
void ui_rebindPlayerWindows(void) {
}
void playerTable_clear(void) {
}
void searchHandler_doSearch(const bool resetScroll) {
	(void)resetScroll;
}
void manager_readClub(ManagedClub *club) {
	(void)club;
}
void interest_update(Player *players, const uint64_t count) {
	(void)players;
	(void)count;
}

static void pumpMessages(void) {
	MSG message;
	while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
		DispatchMessageW(&message);
	}
}

static int lastCalls[POSTING_THREADS];
static int callCount = 0;

static void onCall(void *data) {
	const int thread = (int)((intptr_t)data / CALLS_PER_THREAD);
	const int call = (int)((intptr_t)data % CALLS_PER_THREAD);
	CHECK(GetCurrentThreadId() == mainThreadId);
	CHECK(call == lastCalls[thread]++);
	++callCount;
}

static unsigned __stdcall postCalls(void *data) {
	for (intptr_t i = 0; i < CALLS_PER_THREAD; ++i) {
		platform_runOnMainThread(onCall, (void *)((intptr_t)data * CALLS_PER_THREAD + i));
	}
	return 0;
}

int main(void) {
	mainThreadId = GetCurrentThreadId();
	CHECK(platform_initMainThread());

	HANDLE posting[POSTING_THREADS];
	for (intptr_t i = 0; i < POSTING_THREADS; ++i) {
		posting[i] = (HANDLE)_beginthreadex(NULL, 0, postCalls, (void *)i, 0, NULL);
	}
	WaitForMultipleObjects(POSTING_THREADS, posting, TRUE, INFINITE);
	pumpMessages();
	CHECK(callCount == POSTING_THREADS * CALLS_PER_THREAD);

	// Abandoned at every stage, as when the game's clock moves on: nothing half-finished may show up
	for (int i = 0; i < 200; ++i) {
		cache_run();
		if (i % 3 != 0) {
			Sleep(i % 3 == 1 ? 0 : 1);
			pumpMessages();
		}
		if (i % 10 == 0) {
			cache_reset();
			CHECK(gameContext.clubs == NULL && gameContext.nations == NULL);
		} else {
			cache_clear();
		}
		CHECK(gameContext.players == NULL && gameContext.playerCount == 0);
	}
	pumpMessages();
	CHECK(gameContext.players == NULL);

	finishedRuns = 0;
	for (int i = 0; i < 20; ++i) {
		const ULONGLONG deadline = GetTickCount64() + 5000;
		cache_run();
		while (finishedRuns <= i && GetTickCount64() < deadline) {
			MsgWaitForMultipleObjects(0, NULL, FALSE, 100, QS_ALLINPUT);
			pumpMessages();
		}
		CHECK(finishedRuns == i + 1);
	}
	cache_reset();

	// The options file is reloaded when this changes
	CHECK(platform_getModifiedTime("no-such-file") == 0);
	char path[] = "modified-time-test.txt";
	FILE *file = fopen(path, "w");
	CHECK(file != NULL);
	fclose(file);
	const uint64_t before = platform_getModifiedTime(path);
	Sleep(20);
	file = fopen(path, "w");
	fputs("changed", file);
	fclose(file);
	CHECK(before != 0 && platform_getModifiedTime(path) > before);
	remove(path);

	return failures;
}
