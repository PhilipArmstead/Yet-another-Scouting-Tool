// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "nationality-search.h"
#include "app/helpers/text.h"
#include "core/logger.h"
#include "platform/platform.h"

#include <string.h>


extern GameContext gameContext;

uint64_t nationalitySearch_find(const char *searchValue, uint64_t indices[NATIONALITY_SEARCH_LIMIT]) {
#ifdef DEBUG
	const int64_t timeStart = platform_getMicroseconds();
#endif

	wchar_t query[TEXT_FOLD_LENGTH];
	text_foldQuery(searchValue, query);
	uint64_t count = 0;
	for (uint64_t i = 0; i < gameContext.nationCount && count < NATIONALITY_SEARCH_LIMIT; ++i) {
		const Nation *nation = &gameContext.nations[i];
		if (nation->name[0] == '\0') {
			continue;
		}

		if (
			text_matches(query, nation->name)
			|| text_matches(query, nation->code)
		) {
			indices[count] = i;
			++count;
		}
	}

	for (uint64_t i = 1; i < count; ++i) {
		const uint64_t nationIndex = indices[i];
		const char *key = gameContext.nations[nationIndex].name;
		int64_t j = (int64_t)i - 1;

		while (j >= 0 && strncmp(gameContext.nations[indices[j]].name, key, MAX_NATION_STRING_LENGTH) > 0) {
			indices[j + 1] = indices[j];
			--j;
		}
		indices[j + 1] = nationIndex;
	}

	LOG_DEBUG("Searched %" PRIu64 " nations in %" PRId64 " microseconds", count, platform_getMicroseconds() - timeStart);

	return count;
}
