// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "favourites.h"
#include "app/helpers/date.h"
#include "app/helpers/vector.h"
#include "app/player-snapshot.h"
#include "core/logger.h"
#include "platform/platform.h"

#include <errno.h>
#include <inttypes.h>


/**
 * After the header, each line of a career's file is one of these, in the order they happened:
 *   favourite,<unique ID>,<date>
 *   unfavourite,<unique ID>,<date>
 *   snapshot,<unique ID>,<date>,<CA>,<value>,<attributes, in ATTR_* order>,<positions, in PositionCode order>
 * A date is "<year>,<day>" in the game: 1 January is day 1, and 29 February counts as the 28th.
 * A snapshot replaces any earlier line's that has the same or a later date: the user went back to an older save.
 */
#define FILE_HEADER "yast-career,1" // the format's version; raise it if ATTR_* or PositionCode ever change
#define LINE_LENGTH 512
#define POSITION_COUNT (sizeof(((Player *)0)->positions))
#define SNAPSHOT_FIELD_COUNT (5 + ATTRIBUTE_COUNT + POSITION_COUNT)

#define SNAPSHOT_MONTHS 1
#define REMOVED_MONTHS 6 // how long a removed player's snapshots are kept

typedef struct {
	uint32_t uid;
	Date lastSnapshot; // its year is 0 if there isn't one
	Date removed;			 // its year is 0 while he's a favourite
} Favourite;

static struct {
	Career career;
	Favourite *players; // a vector
	wchar_t path[PLATFORM_PATH_LENGTH];
	bool isOpen;
	bool isCutOff; // its last line is incomplete, from a write that failed
} file;

extern GameContext gameContext;

static Favourite *find(const uint32_t uid) {
	for (size_t i = 0; i < vector_length(file.players); ++i) {
		if (file.players[i].uid == uid) {
			return &file.players[i];
		}
	}
	return NULL;
}

static Date getToday(void) {
	return (Date){.days = gameContext.currentDate.days, .year = gameContext.currentDate.year};
}

static bool isUsable(void) {
	return file.isOpen && gameContext.currentDate.year != 0 && gameContext.currentDate.days != 0;
}

static bool isSnapshotDue(const Favourite *favourite, const Date today) {
	const Date last = favourite->lastSnapshot;
	return last.year == 0 ||
				 date_compare(today, last) < 0 || // an older save
				 date_compare(today, date_addMonths(last, SNAPSHOT_MONTHS)) >= 0;
}

static bool isExpired(const Favourite *favourite, const Date today) {
	return favourite->removed.year != 0 &&
				 date_compare(today, date_addMonths(favourite->removed, REMOVED_MONTHS)) >= 0;
}

// Reading

/** Reads exactly `count` numbers separated by commas, up to the end of the text. */
static bool parseNumbers(const char *text, uint32_t *out, const size_t count) {
	for (size_t i = 0; i < count; ++i) {
		if (*text < '0' || *text > '9') {
			return false;
		}
		char *end;
		out[i] = strtoul(text, &end, 10);
		if (*end != (i + 1 < count ? ',' : '\0')) {
			return false;
		}
		text = end + 1;
	}
	return true;
}

/** @returns what follows `type` and its comma, or NULL if the line is of another type */
static const char *getFields(const char *line, const char *type) {
	const size_t length = strlen(type);
	return strncmp(line, type, length) == 0 && line[length] == ',' ? line + length + 1 : NULL;
}

static bool applyLine(const char *line) {
	uint32_t numbers[SNAPSHOT_FIELD_COUNT];
	const char *added = getFields(line, "favourite");
	const char *removed = getFields(line, "unfavourite");
	const char *snapshot = getFields(line, "snapshot");
	const char *fields = added != NULL ? added : (removed != NULL ? removed : snapshot);
	if (
		fields == NULL || !parseNumbers(fields, numbers, fields == snapshot ? SNAPSHOT_FIELD_COUNT : 3) ||
		numbers[1] == 0 || numbers[1] > UINT16_MAX || numbers[2] == 0 || numbers[2] > 365) {
		return false;
	}

	const Date date = {.days = (uint16_t)numbers[2], .year = (uint16_t)numbers[1]};
	Favourite *favourite = find(numbers[0]);
	if (favourite == NULL) {
		if (added == NULL) {
			return false;
		}
		vector_push(file.players, ((Favourite){.uid = numbers[0]}));
	} else if (added != NULL) {
		favourite->removed = (Date){0};
	} else if (removed != NULL) {
		favourite->removed = date;
	} else {
		favourite->lastSnapshot = date;
	}
	return true;
}

/** @returns false if the file is there but can't be used, in which case it must be left alone */
static bool load(void) {
	FILE *source = _wfopen(file.path, L"rb");
	if (source == NULL) {
		if (errno == ENOENT) {
			return true; // it's created with the first favourite
		}
		LOG_ERROR("Could not open the career's favourites (%d)", errno);
		return false;
	}

	char line[LINE_LENGTH];
	bool isFirst = true;
	bool isKnown = true;
	uint32_t ignored = 0;
	while (isKnown && fgets(line, sizeof(line), source) != NULL) {
		const size_t length = strcspn(line, "\r\n");
		file.isCutOff = line[length] == '\0';
		line[length] = '\0';
		if (isFirst) {
			isKnown = !file.isCutOff && strcmp(line, FILE_HEADER) == 0;
			isFirst = false;
		} else if (file.isCutOff || !applyLine(line)) {
			++ignored;
		}
	}
	const bool isRead = ferror(source) == 0;
	fclose(source);
	if (!isKnown || !isRead) {
		LOG_ERROR(isKnown ? "Could not read the career's favourites" : "The career's favourites are in an unknown format");
		return false;
	}
	if (ignored > 0) {
		LOG_WARN("Ignored %" PRIu32 " damaged lines in the career's favourites", ignored);
	}
	return true;
}

void favourites_open(const Career career) {
	if (file.isOpen && career.id == file.career.id && career.created == file.career.created) {
		return;
	}

	vector_free(file.players);
	memset(&file, 0, sizeof(file));
	if (career.id == 0) {
		LOG_WARN("Could not tell which career this is, so it has no favourites");
		return;
	}

	wchar_t name[40];
	(void)swprintf(name, sizeof(name) / sizeof(*name), L"career-%08X-%08X.csv", career.id, career.created);
	file.career = career;
	file.isOpen = platform_getDataPath(name, file.path) && load();
	if (!file.isOpen) {
		vector_free(file.players);
	}
	LOG_INFO("Career %08X has %zu favourites on file", career.id, vector_length(file.players));
}

bool favourites_contains(const uint32_t uid) {
	const Favourite *favourite = find(uid);
	return favourite != NULL && favourite->removed.year == 0;
}

// Writing

static bool append(const char *text) {
	FILE *target = _wfopen(file.path, L"ab");
	if (target == NULL) {
		LOG_ERROR("Could not open the career's favourites to add to them (%d)", errno);
		return false;
	}
	fseek(target, 0, SEEK_END);
	const bool isNew = ftell(target) == 0;
	if (isNew) {
		fputs(FILE_HEADER "\n", target);
	} else if (file.isCutOff) {
		fputs("?\n", target); // ends the incomplete line, and makes sure that it can't pass for a whole one
	}
	fputs(text, target);
	const bool isWritten = ferror(target) == 0;
	const bool isSaved = fclose(target) == 0 && isWritten;
	if (!isSaved) {
		LOG_ERROR("Could not add to the career's favourites");
		if (isNew) {
			_wremove(file.path); // or an incomplete header would make it unreadable
		}
	}
	file.isCutOff = !isSaved && !isNew;
	return isSaved;
}

/** @returns the line's length */
static size_t formatSnapshot(const Player *player, const Date date, char out[LINE_LENGTH]) {
	int length = snprintf(
		out,
		LINE_LENGTH,
		"snapshot,%" PRIu32 ",%u,%u,%u,%" PRIu32,
		player->uid,
		date.year,
		date.days,
		player->ca,
		player->guideValue);
	for (size_t i = 0; i < ATTRIBUTE_COUNT + POSITION_COUNT; ++i) {
		const uint8_t value = i < ATTRIBUTE_COUNT ? player->attributes[i] : player->positions[i - ATTRIBUTE_COUNT];
		length += snprintf(out + length, LINE_LENGTH - (size_t)length, ",%u", value);
	}
	length += snprintf(out + length, LINE_LENGTH - (size_t)length, "\n");
	return (size_t)length;
}

bool favourites_toggle(const Player *player) {
	if (!isUsable()) {
		return false;
	}

	const Date today = getToday();
	const Favourite *existing = find(player->uid);
	Favourite favourite = existing != NULL ? *existing : (Favourite){.uid = player->uid};
	const bool isAdding = !favourites_contains(player->uid);
	char text[2 * LINE_LENGTH];
	const int length = snprintf(
		text,
		LINE_LENGTH,
		"%s,%" PRIu32 ",%u,%u\n",
		isAdding ? "favourite" : "unfavourite",
		player->uid,
		today.year,
		today.days);
	favourite.removed = isAdding ? (Date){0} : today;
	if (isAdding && isSnapshotDue(&favourite, today)) {
		formatSnapshot(player, today, text + length);
		favourite.lastSnapshot = today;
	}
	if (!append(text)) {
		return false;
	}

	if (existing != NULL) {
		*find(player->uid) = favourite;
	} else {
		vector_push(file.players, favourite);
	}
	return true;
}

/** Rewrites the file without the players who were removed long enough ago, as a copy that then takes its place. */
static void forgetRemoved(const Date today) {
	size_t expired = 0;
	for (size_t i = 0; i < vector_length(file.players); ++i) {
		expired += isExpired(&file.players[i], today);
	}
	if (expired == 0) {
		return;
	}

	wchar_t copyPath[PLATFORM_PATH_LENGTH + 4];
	(void)swprintf(copyPath, PLATFORM_PATH_LENGTH + 4, L"%ls.tmp", file.path);
	FILE *source = _wfopen(file.path, L"rb");
	FILE *copy = source != NULL ? _wfopen(copyPath, L"wb") : NULL;
	bool isCopied = copy != NULL;
	char line[LINE_LENGTH];
	while (isCopied && fgets(line, sizeof(line), source) != NULL) {
		const char *comma = strchr(line, ',');
		const bool isPlayers = getFields(line, "favourite") || getFields(line, "unfavourite") || getFields(line, "snapshot");
		const Favourite *favourite = isPlayers ? find(strtoul(comma + 1, NULL, 10)) : NULL;
		if (favourite == NULL || !isExpired(favourite, today)) {
			isCopied = fputs(line, copy) >= 0;
		}
	}
	if (source != NULL) {
		isCopied = isCopied && ferror(source) == 0;
		fclose(source);
	}
	if (copy != NULL) {
		isCopied = fclose(copy) == 0 && isCopied;
	}
	if (!isCopied || !platform_replaceFile(copyPath, file.path)) {
		LOG_ERROR("Could not forget %zu removed favourites; trying again later", expired);
		_wremove(copyPath);
		return;
	}

	for (size_t i = vector_length(file.players); i > 0; --i) {
		if (isExpired(&file.players[i - 1], today)) {
			Favourite forgotten;
			vector_splice(file.players, i - 1, &forgotten);
			LOG_INFO("Forgot player %" PRIu32 ", who was removed from the favourites", forgotten.uid);
		}
	}
}

void favourites_update(void) {
	if (!isUsable()) {
		return;
	}
	const Date today = getToday();
	forgetRemoved(today);

	size_t due = 0;
	for (size_t i = 0; i < vector_length(file.players); ++i) {
		due += file.players[i].removed.year == 0 && isSnapshotDue(&file.players[i], today);
	}
	PlayerLookup lookup;
	if (due == 0 || !playerLookup_build(&lookup)) {
		return;
	}

	Favourite *updated = NULL; // a vector to replace file.players with, if this is saved
	char *text = malloc(due * LINE_LENGTH);
	size_t length = 0;
	for (size_t i = 0; text != NULL && i < vector_length(file.players); ++i) {
		Favourite favourite = file.players[i];
		if (favourite.removed.year == 0 && isSnapshotDue(&favourite, today)) {
			const Player *player = playerLookup_find(&lookup, favourite.uid);
			if (player != NULL) { // otherwise he has left the game
				length += formatSnapshot(player, today, text + length);
				favourite.lastSnapshot = today;
			}
		}
		vector_push(updated, favourite);
	}
	if (length > 0 && append(text)) {
		vector_free(file.players);
		file.players = updated;
		LOG_INFO("Saved snapshots of the favourites that were due");
	} else {
		vector_free(updated);
	}
	free(text);
	playerLookup_destroy(&lookup);
}
