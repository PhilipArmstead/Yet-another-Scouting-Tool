// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui.h"
#include "app/cache.h"
#include "app/config.h"
#include "app/search-handler.h"
#include "app/helpers/vector.h"


extern GameContext gameContext;

bool ui_init(void) {
	if (!ui_createPlayerSearchWindow()) {
		return false;
	}

#ifdef MOCKS_MODE
	// In mock mode, we never have the process-connected callback run
	cache_run();
#endif
	return true;
}

void ui_refreshAllWindows(void) {
	for (uint64_t i = 0; i < vector_length(gameContext.windows); i++) {
		if (gameContext.windows[i].type == WINDOW_BEST_XI) {
			ui_renderBestElevenWindow(gameContext.windows[i]);
		} else if (gameContext.windows[i].type == WINDOW_PLAYER_INFO) {
			ui_renderPlayerInfoWindow(gameContext.windows[i]);
		} else if (gameContext.windows[i].type == WINDOW_SQUAD_DEPTH) {
			ui_renderSquadDepthWindow(gameContext.windows[i]);
		} else if (gameContext.windows[i].type == WINDOW_PLAYER_SEARCH) {
			ui_renderPlayerSearchWindow();
			if (gameContext.filterOptions.filterMask || gameContext.searchResults->data != NULL) {
				searchHandler_doSearch(false);
			}
		}
	}
}

static bool hasPlayerWindow(void) {
	for (uint64_t i = 0; i < vector_length(gameContext.windows); i++) {
		const WindowType type = gameContext.windows[i].type;
		if (type == WINDOW_BEST_XI || type == WINDOW_PLAYER_INFO || type == WINDOW_SQUAD_DEPTH) {
			return true;
		}
	}

	return false;
}

// `lookup` is NULL when the players themselves have not changed and only need drawing again.
static void renderPlayerWindows(const PlayerLookup *lookup) {
	for (uint64_t i = 0; i < vector_length(gameContext.windows); i++) {
		if (gameContext.windows[i].type == WINDOW_BEST_XI) {
			ui_rebindBestElevenWindow(gameContext.windows[i], lookup);
		} else if (gameContext.windows[i].type == WINDOW_PLAYER_INFO) {
			ui_rebindPlayerInfoWindow(gameContext.windows[i], lookup);
		} else if (gameContext.windows[i].type == WINDOW_SQUAD_DEPTH) {
			ui_rebindSquadDepthWindow(gameContext.windows[i], lookup);
		}
	}
}

/**
 * Called when the player cache is replaced. Every one of these windows owns a snapshot of the players they
 * were opened with, so each one is re-matched to the new buffer by uid — anyone still in the cache
 * picks up their latest data, anyone who has gone keeps the data we last saw — and then re-rendered.
 * The uid lookup costs a pass over the cache, so it is built once and shared.
 */
void ui_rebindPlayerWindows(void) {
	if (!hasPlayerWindow()) {
		return;
	}

	// A failed build leaves an empty lookup, which refreshing treats as "nothing to match against".
	PlayerLookup lookup;
	playerLookup_build(&lookup);
	renderPlayerWindows(&lookup);
	playerLookup_destroy(&lookup);
}

/**
 * Clubs and nations are published on their own, after the players that reference them, so the
 * windows are rendered again to pick up names that were not yet cached the first time round.
 */
void ui_rerenderPlayerWindows(void) {
	if (hasPlayerWindow()) {
		renderPlayerWindows(NULL);
	}
}
