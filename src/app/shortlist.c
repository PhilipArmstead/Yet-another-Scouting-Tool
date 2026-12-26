// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "shortlist.h"
#include "app/constants.h"
#include "app/manager.h"
#include "app/maths.h"
#include "app/types.h"
#include "core/logger.h"
#include "helpers/vector.h"
#include "platform/platform.h"

#include <stdlib.h>


extern ProcessContext processContext;

/** Reads a game vector of pointers ({start, end} at `address`). Returns its length, or 0 if it is empty or implausible. */
static uint64_t readPointerVector(const uint64_t address, uint64_t **out) {
	const uint64_t start = manager_readPointer(address);
	const uint64_t end = manager_readPointer(address + 8);
	if (!start || end <= start || (end - start) % 8 || (end - start) / 8 > SHORTLIST_MAX_ENTRIES) {
		return 0;
	}

	const uint64_t count = (end - start) / 8;
	uint64_t *items = malloc(count * 8);
	if (items == NULL || !readFromMemory(processContext.handle, start, count * 8, (uint8_t *)items)) {
		free(items);
		return 0;
	}

	*out = items; // Little-endian on every supported platform, so the raw bytes are the pointers
	return count;
}

static int compareUids(const void *a, const void *b) {
	const uint32_t x = *(const uint32_t *)a;
	const uint32_t y = *(const uint32_t *)b;
	return (x > y) - (x < y);
}

uint32_t *shortlist_readPlayerUids(void) {
	uint32_t *uids = NULL;

#if !defined(MOCKS_MODE) && !defined(PLAYER_BY_ID)
	const uint64_t human = manager_getAddress();
	if (!human) {
		LOG_WARN("Could not find the human manager, so no shortlist was read");
		return NULL;
	}

	uint64_t *shortlists = NULL;
	const uint64_t shortlistCount = readPointerVector(human + HUMAN_OFFSET_SHORTLISTS, &shortlists);
	for (uint64_t s = 0; s < shortlistCount; ++s) {
		if (readByte(processContext.handle, shortlists[s] + SHORTLIST_OFFSET_TYPE) != 0) {
			continue;
		}

		uint64_t *entries = NULL;
		const uint64_t entryCount = readPointerVector(shortlists[s] + SHORTLIST_OFFSET_ENTRIES, &entries);
		for (uint64_t e = 0; e < entryCount; ++e) {
			const uint64_t person = manager_readPointer(entries[e] + SHORTLIST_ENTRY_OFFSET_PERSON);
			uint8_t bytes[4];
			if (person && readFromMemory(processContext.handle, person + PERSON_OFFSET_UNIQUE_ID, 4, bytes)) {
				vector_push(uids, (uint32_t)hexBytesToInt(bytes, 4));
			}
		}
		free(entries);
	}
	free(shortlists);

	// A player can sit on several shortlists; sort and drop repeats so callers can binary search
	const size_t count = vector_length(uids);
	if (count > 1) {
		qsort(uids, count, sizeof(*uids), compareUids);
		size_t unique = 1;
		for (size_t i = 1; i < count; ++i) {
			if (uids[i] != uids[unique - 1]) {
				uids[unique++] = uids[i];
			}
		}
		((Header *)uids - 1)->count = unique;
	}
#endif

	return uids;
}
