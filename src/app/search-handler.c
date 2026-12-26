// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "search-handler.h"
#include "app/player-table.h"
#include "app/search.h"
#include "app/ui/player-search.h"


void searchHandler_doSearch(const bool refreshFilterCache) {
	if (refreshFilterCache) {
		playerSearch_readFilters();
	}

	search_findPlayers();
	playerTable_populate();
}
