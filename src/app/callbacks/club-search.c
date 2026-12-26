// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "club-search.h"
#include "app/cache.h"
#include "app/types.h"
#include "app/helpers/text.h"
#include "app/ui/player-search.h"
#include "core/logger.h"
#include "platform/platform.h"

#include <process.h>
#include <stdatomic.h>
#include <windows.h>


extern GameContext gameContext;

/**
 * Bumped on every keystroke, and once more when the window closes. Each worker carries
 * the value it started with, so anything that no longer matches belongs to a superceded keystroke —
 * or to a window that is going away — and is thrown away instead of touching the UI.
 *
 * Only the main thread writes it, but the workers read it.
 */
static atomic_int searchGeneration = 0;

static void runThreadedSearch(SearchContext *context);

void clubSearch_cancel(void) {
	atomic_fetch_add(&searchGeneration, 1);
}

void clubSearch_start(const char *searchValue) {
	SearchContext *context = malloc(sizeof(SearchContext));
	if (context == NULL) {
		LOG_ERROR("Not enough memory to search the clubs");
		return;
	}
	context->count = 0;
	// atomic_fetch_add returns the previous value, so this records the generation the keystroke
	// establishes; every search started before it is now stale.
	context->generation = atomic_fetch_add(&searchGeneration, 1) + 1;
	strncpy(context->searchValue, searchValue, CLUB_SEARCH_NAME_LENGTH - 1);
	context->searchValue[CLUB_SEARCH_NAME_LENGTH - 1] = '\0';

	runThreadedSearch(context);
}

// This runs on the main thread; it's safe to modify the UI
static void updateUIWithResults(void *userData) {
	SearchContext *context = userData;

	// Authoritative staleness check: this runs on the main thread, so neither a newer keystroke nor
	// the window closing can slip in between here and showing the names. Those are the ones the worker
	// copied under the clubs lock, as the buffer they came from may already have been republished.
	if (context->generation == atomic_load(&searchGeneration)) {
		playerSearch_showClubs(context->matches, context->count);
	}
	free(context);
}

// This runs on the worker thread; CPU-intensive work only
static void runSearch(SearchContext *context) {
#ifdef DEBUG
	const int64_t timeStart = platform_getMicroseconds();
#endif

	wchar_t query[TEXT_FOLD_LENGTH];
	text_foldQuery(context->searchValue, query);

	// Typing queues one worker per keystroke, so bail before taking the lock if a later keystroke
	// has already superseded this search. Purely an optimisation; updateUIWithResults re-checks.
	if (atomic_load(&searchGeneration) != context->generation) {
		free(context);
		return;
	}

	// The main thread frees and republishes the clubs, and this thread is detached, so the whole
	// scan is taken under the cache's lock rather than racing the swap.
	cache_lockClubs();

	// Collected as bare indices so the sort below shuffles 8 bytes per move rather than a whole
	// ClubMatch; the names are copied out once the order is settled.
	uint64_t indices[CLUB_SEARCH_LIMIT];
	uint64_t count = 0;

	// Add matching options
	for (uint64_t i = 0; i < gameContext.clubCount && count < CLUB_SEARCH_LIMIT; i++) {
		if (
			text_matches(query, gameContext.clubs[i].name)
			|| text_matches(query, gameContext.clubs[i].shortName)
		) {
			indices[count] = i;
			++count;
		}
	}

	for (uint64_t i = 1; i < count; ++i) {
		const uint64_t clubIndex = indices[i];
		const char *key = gameContext.clubs[clubIndex].shortName;
		int64_t j = (int64_t)i - 1;

		while (j >= 0 && strncmp(gameContext.clubs[indices[j]].shortName, key, CLUB_SHORT_NAME_LENGTH) > 0) {
			indices[j + 1] = indices[j];
			--j;
		}
		indices[j + 1] = clubIndex;
	}

	// Snapshot the names before dropping the lock: the main thread renders from these, so a
	// republish between here and updateUIWithResults can no longer blank out a valid result set.
	context->count = count;
	for (uint64_t i = 0; i < count; ++i) {
		ClubMatch *match = &context->matches[i];
		match->index = indices[i];
		memcpy(match->shortName, gameContext.clubs[indices[i]].shortName, CLUB_SHORT_NAME_LENGTH);
		match->shortName[CLUB_SHORT_NAME_LENGTH - 1] = '\0';
	}

	cache_unlockClubs();

	LOG_DEBUG(
		"Searched %" PRIu64 " clubs in %" PRId64 " microseconds",
		context->count,
		platform_getMicroseconds() - timeStart
	);

	// Schedule UI update on the main thread
	platform_runOnMainThread(updateUIWithResults, context);
}

static unsigned __stdcall threadFunction(void *arg) {
	runSearch(arg);
	return 0;
}

static void runThreadedSearch(SearchContext *context) {
	HANDLE thread = (HANDLE)_beginthreadex(NULL, 0, threadFunction, context, 0, NULL);
	if (thread == NULL) {
		LOG_ERROR("Failed to create club-search thread: %s", strerror(errno));
		free(context);
		return;
	}

	CloseHandle(thread); // leaves it running
}
