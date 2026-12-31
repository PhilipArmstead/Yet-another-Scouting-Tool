// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/entities.h"
#include "app/helpers/formatter.h"
#include "app/helpers/icons.h"
#include "app/helpers/ratings.h"
#include "app/helpers/vector.h"
#include "app/injury-names.h"
#include "app/maths.h"
#include "app/player.h"
#include "app/ui.h"
#include "app/ui/button.h"
#include "app/ui/canvas.h"
#include "app/ui/dropdown.h"
#include "app/ui/native-window.h"
#include "app/ui/spinner.h"
#include "app/ui/tips.h"
#include "app/ui/toggle.h"
#include "core/logger.h"
#include "platform/platform.h"
#include "types/position-code-names.h"

#include <windowsx.h>


#define MARGIN 16.f
#define FORMATION_LEFT 85.f
#define FORMATION_TOP 113.f
#define FORMATION_WIDTH 160.f
#define FORMATION_HEIGHT 34.f
#define TABLE_TOP 159.f
#define TABLE_WIDTH 378.f
#define ROW_HEIGHT 45.f
#define NAME_LEFT 98.f
#define NAME_WIDTH 140.f		 // that the rest of the layout leaves room for
#define MAX_NAME_WIDTH 210.f // longer ones end in "..."
#define ICON_SIZE 16.f
#define CROSS_COLUMN_WIDTH 28.f
#define CROSS_BUTTON_SIZE 24.f
#define CROSS_SIZE 10.f
#define FILTERS_WIDTH 251.f
#define FILTERS_RIGHT 40.f
#define MAX_SPINNER_LEFT 139.f // within the filters
#define AGE_TOP 116.f
#define CONDITION_TOP 218.f
#define EXCLUDE_TOP 269.f
#define EXCLUDE_HEIGHT 26.f
#define EXCLUDED_TOP 311.f
#define CHIPS_TOP 377.f
#define CHIP_HEIGHT 34.f
#define CHIP_GAP 5.f
#define CONTENT_WIDTH 729.f
#define CONTENT_HEIGHT 714.f
#define EXCLUDE_TEXT "Exclude injured?"
#define BUTTON_TEXT_SIZE 64 // the most that a button shows

enum {
	ID_FORMATION = 1,
	ID_EXCLUDE_INJURED,
	ID_EXCLUDE,																			 // one for each row
	ID_CHIP = ID_EXCLUDE + FORMATION_POSITION_COUNT, // one for each excluded player
};

typedef struct {
	const bool *isExcluded; // for each player
	uint16_t minCondition;
	uint16_t maxCondition;
	uint8_t minAge;
	uint8_t maxAge;
	bool excludeInjured;
} BestElevenFilters;

typedef enum {
	SPINNER_MIN_AGE,
	SPINNER_MAX_AGE,
	SPINNER_MIN_CONDITION,
	SPINNER_MAX_CONDITION,
	SPINNER_COUNT,
} SpinnerId;

typedef struct {
	NativeWindow window;
	// The window works from its own copy of the results: the indices point into a buffer the cache
	// is free to replace, and the players themselves are re-matched by uid after every publish.
	PlayerSnapshot *snapshot;
	HWND formationDropdown;
	Spinner spinners[SPINNER_COUNT];
	HWND excludeInjured;
	HWND excludeButtons[FORMATION_POSITION_COUNT];
	HWND *chips;				// a vector with one for each excluded player, then any hidden spares
	uint32_t *excluded; // a vector of indices into the snapshot, in the order they were excluded
	bool *isExcluded;		// the same, for each player in the snapshot
	HFONT font;
	Tips tips;
	Formation formation;
	BestElevenRow rows[FORMATION_POSITION_COUNT];
	float nameWidth;
} BestEleven;

// Far above any total of ratings, but small enough that floats this size still resolve hundredths
#define INFEASIBLE_COST 1000.f

/**
 * O(n³) Hungarian algorithm (shortest-augmenting-path / Jonker–Volgenant variant).
 * Solves the square minimisation assignment problem.
 * @param matrix n×n cost matrix (1-indexed internally)
 * @param n size of matrix
 * @param outAssignment array of indices
 * @returns outAssignment[row] = col (both 0-indexed)
 */
static void hungarian(float **matrix, const uint32_t n, uint32_t *outAssignment) {
	// u[i] = potential for row i (1-indexed), v[j] = potential for col j (1-indexed)
	float *u = calloc(n + 1, sizeof(float));
	float *v = calloc(n + 1, sizeof(float));
	// p[j] = row assigned to column j (1-indexed); p[0] is a sentinel
	uint32_t *p = calloc(n + 1, sizeof(uint32_t));
	int64_t *way = calloc(n + 1, sizeof(int64_t));
	float *minDist = malloc((n + 1) * sizeof(float));
	bool *used = malloc((n + 1) * sizeof(bool));

	for (uint32_t i = 0; i < n; i++) {
		outAssignment[i] = n;
	}

	for (uint32_t i = 0; i < n; i++) {
		p[0] = i + 1;
		int64_t j0 = 0;

		for (uint32_t j = 0; j <= n; ++j) {
			minDist[j] = INFINITY;
		}
		memset(used, 0, (size_t)(n + 1) * sizeof(bool));

		do {
			used[j0] = true;
			const uint32_t i0 = p[j0];
			float delta = INFINITY;
			int64_t j1 = -1;

			for (uint32_t j = 1; j <= n; j++) {
				if (!used[j]) {
					const float cur = matrix[i0 - 1][j - 1] - u[i0] - v[j];
					if (cur < minDist[j]) {
						minDist[j] = cur;
						way[j] = j0;
					}
					if (minDist[j] < delta) {
						delta = minDist[j];
						j1 = (int64_t)j;
					}
				}
			}

			if (j1 < 0) {
				LOG_ERROR("Assignment solver found no reachable column; leaving row %" PRIu32 " unassigned", i);
				j0 = -1;
				break;
			}

			for (uint32_t j = 0; j <= n; j++) {
				if (used[j]) {
					u[p[j]] += delta;
					v[j] -= delta;
				} else {
					minDist[j] -= delta;
				}
			}

			j0 = j1;
		} while (p[j0] != 0);

		if (j0 < 0) {
			continue;
		}

		do {
			const int64_t j1 = way[j0];
			p[j0] = p[j1];
			j0 = j1;
		} while (j0);
	}

	free(used);
	free(minDist);

	// Invert p: assignment[row] = col (0-indexed)
	for (uint32_t j = 1; j <= n; j++) {
		if (p[j] != 0) {
			outAssignment[p[j] - 1] = j - 1;
		}
	}

	free(way);
	free(p);
	free(v);
	free(u);
}

/**
 * Returns a player's rating for the role that goes with `position`, or
 * CANNOT_PLAY_ROLE if the player is not sufficiently proficient in `position`
 * or the position has no role yet. Higher is better.
 */
static float getPlayerPositionalRating(const Player *player, const PositionCode position) {
	if (player->positions[position] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return CANNOT_PLAY_ROLE;
	}

	return getRatingForPosition(player, position);
}

/**
 * Inserts (searchIndex, rating) into a rating-descending top-K list held in
 * topIndices/topValues, keeping at most `capacity` best entries. `*count` is the
 * current size. `searchIndex` is an index into the caller's playerIds array.
 */
static void insertTopK(
	uint32_t *topIndices,
	float *topValues,
	uint8_t *count,
	const uint8_t capacity,
	const uint32_t searchIndex,
	const float rating) {
	if (*count < capacity) {
		uint8_t pos = (*count)++;
		while (pos > 0 && topValues[pos - 1] < rating) {
			topValues[pos] = topValues[pos - 1];
			topIndices[pos] = topIndices[pos - 1];
			--pos;
		}
		topValues[pos] = rating;
		topIndices[pos] = searchIndex;
	} else if (capacity > 0 && rating > topValues[capacity - 1]) {
		uint8_t pos = capacity - 1;
		while (pos > 0 && topValues[pos - 1] < rating) {
			topValues[pos] = topValues[pos - 1];
			topIndices[pos] = topIndices[pos - 1];
			--pos;
		}
		topValues[pos] = rating;
		topIndices[pos] = searchIndex;
	}
}

/**
 * Assigns players from `players` to each slot in `positions` so as to maximise
 * the cumulative positional rating. A player is eligible for a slot only if they
 * meet MINIMUM_POSITIONAL_PROFICIENCY for the slot's position and have a rating
 * for the role that goes with it. Eligible cost = −rating (minimisation ≡
 * maximisation); ineligible/empty cost is chosen so the solver never prefers it
 * over a real, higher-rated candidate.
 *
 * Optimality-preserving pruning: with only FORMATION_POSITION_COUNT slots, an
 * optimal assignment can only ever draw from the top FORMATION_POSITION_COUNT
 * players per distinct slot-position. We therefore reduce the n players (which
 * may number in the tens of thousands) to a candidate set of at most
 * distinctPositions × FORMATION_POSITION_COUNT (≤ 121) before solving. Cost is
 * O(n · distinctPositions) for the scan plus O(dim³) for the solver, where
 * dim = max(FORMATION_POSITION_COUNT, candidateCount) is bounded by ~121.
 */
static void assignFormation(
	const Player *players,
	const uint32_t playerCount,
	const PositionCode positions[FORMATION_POSITION_COUNT],
	const BestElevenFilters filters,
	BestElevenRow outSlots[FORMATION_POSITION_COUNT]) {
	// Default every slot to empty; filled in as the solver assigns players.
	for (uint8_t i = 0; i < FORMATION_POSITION_COUNT; ++i) {
		outSlots[i] = (BestElevenRow){.player = NULL, .rating = 0};
	}

	if (playerCount == 0) {
		LOG_WARN("No players available to fill formation");
		return;
	}
	if (playerCount < FORMATION_POSITION_COUNT) {
		LOG_WARN("Not enough players (%" PRIu32 ") to fill formation; some slots will be empty", playerCount);
	}

	// Distinct positions requested by the formation.
	PositionCode distinctPositions[FORMATION_POSITION_COUNT];
	uint8_t distinctCount = 0;
	for (uint8_t i = 0; i < FORMATION_POSITION_COUNT; ++i) {
		bool seen = false;
		for (uint8_t d = 0; d < distinctCount; ++d) {
			if (distinctPositions[d] == positions[i]) {
				seen = true;
				break;
			}
		}
		if (!seen) {
			distinctPositions[distinctCount++] = positions[i];
		}
	}

	// Collect the union of the top-N eligible players for each distinct position.
	// `candidates` holds indices into players; `chosen` dedupes across positions.
	bool *chosen = calloc(playerCount, sizeof(bool));
	uint32_t *candidates = malloc((size_t)distinctCount * FORMATION_POSITION_COUNT * sizeof(uint32_t));
	uint32_t candidateCount = 0;

	uint32_t topIndices[FORMATION_POSITION_COUNT];
	float topValues[FORMATION_POSITION_COUNT];

	for (uint8_t d = 0; d < distinctCount; ++d) {
		const PositionCode position = distinctPositions[d];
		uint8_t topCount = 0;
		for (uint32_t j = 0; j < playerCount; ++j) {
			const Player *player = &players[j];

			if (
				filters.isExcluded[j] ||
				player->age < filters.minAge ||
				player->age > filters.maxAge ||
				player->condition < filters.minCondition ||
				player->condition > filters.maxCondition ||
				(filters.excludeInjured && player->injury.duration)) {
				continue;
			}

			const float rating = getPlayerPositionalRating(player, position);
			if (rating == CANNOT_PLAY_ROLE) {
				continue;
			}
			insertTopK(topIndices, topValues, &topCount, FORMATION_POSITION_COUNT, j, rating);
		}
		for (uint8_t k = 0; k < topCount; ++k) {
			const uint32_t searchIndex = topIndices[k];
			if (!chosen[searchIndex]) {
				chosen[searchIndex] = true;
				candidates[candidateCount++] = searchIndex;
			}
		}
	}

	// Square cost matrix over slots (rows) and candidates (cols), padded so the
	// solver always finds a perfect matching. Real eligible pairs get −rating so
	// minimisation maximises total rating; ineligible pairs and empty cols get
	// INFEASIBLE_COST, so a slot is only left empty when no feasible candidate
	// remains. Dummy rows cost 0.
	const uint32_t dim = candidateCount > FORMATION_POSITION_COUNT ? candidateCount : FORMATION_POSITION_COUNT;

	float **matrix = malloc(dim * sizeof(float *));
	for (uint32_t i = 0; i < dim; ++i) {
		matrix[i] = malloc(dim * sizeof(float));
		for (uint32_t j = 0; j < dim; ++j) {
			if (i < FORMATION_POSITION_COUNT && j < candidateCount) {
				const float rating = getPlayerPositionalRating(&players[candidates[j]], positions[i]);
				matrix[i][j] = rating == CANNOT_PLAY_ROLE ? INFEASIBLE_COST : -rating;
			} else {
				// Ratings can be negative, so a free empty slot would beat a weak player
				matrix[i][j] = i < FORMATION_POSITION_COUNT ? INFEASIBLE_COST : 0.f;
			}
		}
	}

	uint32_t *assignment = malloc(dim * sizeof(uint32_t));
	hungarian(matrix, dim, assignment);

	for (uint8_t i = 0; i < FORMATION_POSITION_COUNT; ++i) {
		const uint32_t col = assignment[i];
		if (col >= candidateCount) {
			continue; // slot matched to padding: no eligible player
		}

		const Player *player = &players[candidates[col]];
		const float rating = getPlayerPositionalRating(player, positions[i]);
		if (rating == CANNOT_PLAY_ROLE) {
			LOG_DEBUG("No player is eligible for position \"%s\"", positionCodeNames[positions[i]]);
			continue;
		}

		outSlots[i] = (BestElevenRow){.player = player, .rating = rating};
	}

	free(assignment);
	for (uint32_t i = 0; i < dim; ++i) {
		free(matrix[i]);
	}
	free(matrix);
	free(candidates);
	free(chosen);
}

static void getName(const Player *player, char *out, const size_t size) {
	if (player->commonName[0] == '\0') {
		snprintf(out, size, "%s %s", player->forename, player->surname);
	} else {
		snprintf(out, size, "%s", player->commonName);
	}
}

/** Picks the eleven for the chosen formation and filters, so that drawing doesn't have to. */
static void updateRows(BestEleven *eleven) {
	memset(eleven->rows, 0, sizeof(eleven->rows));
	eleven->nameWidth = NAME_WIDTH;
	const LRESULT selected = SendMessageW(eleven->formationDropdown, CB_GETCURSEL, 0, 0);
	if (selected < 0 || (uint64_t)selected >= vector_length(gameContext.options.formations)) {
		return;
	}
	eleven->formation = gameContext.options.formations[selected];

	const Spinner *spinners = eleven->spinners;
	const BestElevenFilters filters = {
		.isExcluded = eleven->isExcluded,
		.excludeInjured = toggle_isChecked(eleven->excludeInjured),
		.minAge = (uint8_t)spinners[SPINNER_MIN_AGE].value,
		.maxAge = (uint8_t)spinners[SPINNER_MAX_AGE].value,
		// Convert percentages to 0-10000 scale
		.minCondition = (uint16_t)(spinners[SPINNER_MIN_CONDITION].value * 100),
		.maxCondition = (uint16_t)(spinners[SPINNER_MAX_CONDITION].value * 100),
	};
	const PlayerSnapshot *snapshot = eleven->snapshot;
#ifdef DEBUG
	const int64_t timeStart = platform_getMicroseconds();
#endif
	assignFormation(snapshot->players, snapshot->count, eleven->formation.positions, filters, eleven->rows);
	LOG_DEBUG(
		"Found best XI for %" PRIu32 " players in %" PRId64 " microseconds",
		snapshot->count,
		platform_getMicroseconds() - timeStart);

	for (uint8_t i = 0; i < FORMATION_POSITION_COUNT; ++i) {
		if (eleven->rows[i].player != NULL) {
			char name[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
			getName(eleven->rows[i].player, name, sizeof(name));
			eleven->nameWidth = fmaxf(eleven->nameWidth, canvas_measureText(TEXT_LEAD, name));
		}
	}
	eleven->nameWidth = fminf(eleven->nameWidth, MAX_NAME_WIDTH);
}

/** Hides the button if `text` is NULL. */
static void setButton(HWND button, const char *text) {
	if (text != NULL) {
		button_setText(button, text);
	} else if (GetFocus() == button) {
		SetFocus(GetParent(button));
	}
	ShowWindow(button, text != NULL ? SW_SHOWNA : SW_HIDE);
}

/** Matches the crosses to the rows, and the chips to the excluded players. */
static void updateButtons(const BestEleven *eleven) {
	char name[BUTTON_TEXT_SIZE];
	for (uint8_t i = 0; i < FORMATION_POSITION_COUNT; ++i) {
		const Player *player = eleven->rows[i].player;
		char text[BUTTON_TEXT_SIZE] = "Exclude "; // only a cross is drawn, but screen readers say this
		if (player != NULL) {
			getName(player, name, sizeof(name));
			strncat(text, name, sizeof(text) - strlen(text) - 1);
		}
		setButton(eleven->excludeButtons[i], player != NULL ? text : NULL);
	}
	for (uint64_t i = 0; i < vector_length(eleven->chips); ++i) {
		const bool isUsed = i < vector_length(eleven->excluded);
		if (isUsed) {
			getName(&eleven->snapshot->players[eleven->excluded[i]], name, sizeof(name));
		}
		setButton(eleven->chips[i], isUsed ? name : NULL);
	}
}

static float getContentWidth(const BestEleven *eleven) {
	return CONTENT_WIDTH + eleven->nameWidth - NAME_WIDTH;
}

/** The filters keep to the right, and the table gets any spare room. */
static float getFiltersLeft(const BestEleven *eleven, const float width) {
	return fmaxf(width, getContentWidth(eleven)) - FILTERS_RIGHT - FILTERS_WIDTH;
}

static float getTableRight(const BestEleven *eleven, const float width) {
	return getFiltersLeft(eleven, width) - (CONTENT_WIDTH - FILTERS_RIGHT - FILTERS_WIDTH - MARGIN - TABLE_WIDTH);
}

static Box getRowBox(const BestEleven *eleven, const float width, const uint8_t row) {
	const float top = TABLE_TOP + ROW_HEIGHT * row;
	return (Box){MARGIN, top, getTableRight(eleven, width), top + ROW_HEIGHT};
}

static void drawRowBackground(const Box box, const uint8_t row) {
	const Palette *palette = canvas_getPalette();
	if (row % 2) {
		canvas_fillBox(box, 0.f, palette->rowAlternate);
	}
	canvas_fillBox((Box){box.left, box.bottom - 1.f, box.right, box.bottom}, 0.f, palette->rowBorder);
}

static void drawPlayer(BestEleven *eleven, const BestElevenRow *row, const Box box) {
	const Palette *palette = canvas_getPalette();
	const Player *player = row->player;
	const float iconTop = box.top + 14.f;

	const Nation *nation = entities_getNation(player->nationality[0]);
	if (nation != NULL) {
		const float left = box.left + 54.f;
		canvas_drawFlag(nation->code, left, iconTop, ICON_SIZE);
		tips_add(&eleven->tips, (Box){left, iconTop, left + ICON_SIZE, iconTop + ICON_SIZE}, "%s", nation->name);
	}

	char name[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
	getName(player, name, sizeof(name));
	const float ageLeft = box.right - 125.f;
	canvas_drawText(TEXT_LEAD, name, (Box){NAME_LEFT, box.top, ageLeft, box.bottom}, ALIGN_LEFT, palette->emphasis);

	char age[8];
	snprintf(age, sizeof(age), "%u yrs", player->age);
	canvas_drawText(TEXT_BODY, age, (Box){ageLeft, box.top, box.right - 85.f, box.bottom}, ALIGN_RIGHT, palette->text);

	const Box health = {box.right - 73.f, iconTop, box.right - 73.f + ICON_SIZE, iconTop + ICON_SIZE};
	if (player->injury.duration > 0) {
		canvas_drawText(
			TEXT_BODY,
			"🚑",
			(Box){health.left - 4.f, box.top, health.right + 4.f, box.bottom},
			ALIGN_CENTRE,
			palette->text);
		tips_add(&eleven->tips, health, "Injured: %s", injuryNames_get(player->injury.nameIndex));
	} else {
		const RGB colour = formatter_qualityColour(icons_conditionQuantise(player->condition));
		canvas_drawIcon(ICON_HEART, health.left, health.top, canvas_toColour(colour));
	}

	char rating[FORMATTER_RATING_PLAIN_SIZE];
	formatter_formatRatingPlain(row->rating, rating);
	canvas_drawText(
		TEXT_BODY,
		rating,
		(Box){health.right, box.top, box.right - 8.f, box.bottom},
		ALIGN_RIGHT,
		canvas_toColour(formatter_ratingColour(row->rating)));
}

static void drawAverage(const float average, const Box box) {
	char rating[FORMATTER_RATING_PLAIN_SIZE];
	formatter_formatRatingPlain(average, rating);
	const float right = box.right - 8.f;
	const float ratingLeft = right - canvas_measureText(TEXT_NAME, rating);
	canvas_drawText(
		TEXT_NAME,
		rating,
		(Box){ratingLeft - 1.f, box.top, right, box.bottom},
		ALIGN_RIGHT,
		canvas_toColour(formatter_ratingColour(average)));
	const Box label = {box.left, box.top, ratingLeft - 4.f, box.bottom};
	canvas_drawText(TEXT_LABEL, "Average:", label, ALIGN_RIGHT, canvas_getPalette()->text);
}

static void drawTable(BestEleven *eleven, const float width) {
	const Palette *palette = canvas_getPalette();
	uint8_t playerCount = 0;
	float ratingTotal = 0.f;
	for (uint8_t i = 0; i < FORMATION_POSITION_COUNT; ++i) {
		const Box box = getRowBox(eleven, width, i);
		drawRowBackground(box, i);
		canvas_drawText(
			TEXT_BODY_STRONG,
			positionCodeNames[eleven->formation.positions[i]],
			(Box){box.left + 8.f, box.top, box.left + 42.f, box.bottom},
			ALIGN_CENTRE,
			palette->separator);
		if (eleven->rows[i].player != NULL) {
			const Box cells = {box.left, box.top, box.right - CROSS_COLUMN_WIDTH, box.bottom};
			drawPlayer(eleven, &eleven->rows[i], cells);
			ratingTotal += eleven->rows[i].rating;
			++playerCount;
		}
	}

	if (playerCount > 0) {
		const Box box = getRowBox(eleven, width, FORMATION_POSITION_COUNT);
		drawRowBackground(box, FORMATION_POSITION_COUNT);
		const Box cells = {box.left, box.top, box.right - CROSS_COLUMN_WIDTH, box.bottom};
		drawAverage(ratingTotal / (float)playerCount, cells);
	}
}

static void drawExcludeButton(HWND button, const Box box) {
	const Palette *palette = canvas_getPalette();
	if (nativeWindow_isUnderMouse(button)) {
		canvas_fillBox(box, 4.f, palette->buttonHover);
	}
	const float offset = (CROSS_BUTTON_SIZE - CROSS_SIZE) * .5f;
	canvas_drawIcon(ICON_CLOSE, offset, offset, palette->separator);
	if (button_isFocusShown(button)) {
		canvas_strokeBox(box, 4.f, palette->focus);
	}
}

static void drawRange(const BestEleven *eleven, const SpinnerId min, const float left, const float top) {
	spinner_draw(&eleven->spinners[min], left, top);
	spinner_draw(&eleven->spinners[min + 1], left + MAX_SPINNER_LEFT, top);
	const Box to = {left + SPINNER_WIDTH, top + 17.f, left + MAX_SPINNER_LEFT, top + SPINNER_HEIGHT};
	canvas_drawText(TEXT_BODY, "to", to, ALIGN_CENTRE, canvas_getPalette()->text);
}

static void draw(NativeWindow *window, const float width) {
	BestEleven *eleven = (BestEleven *)window;
	const Palette *palette = canvas_getPalette();
	eleven->tips.count = 0;
	const float left = getFiltersLeft(eleven, width);

	canvas_drawText(TEXT_TITLE, "Best Eleven", (Box){MARGIN, 15.f, left, 51.f}, ALIGN_LEFT, palette->title);
	const char *const lead[] = {"Select a formation and view the best", "available combination of players."};
	canvas_drawText(TEXT_LEAD, lead[0], (Box){MARGIN, 62.f, left, 82.f}, ALIGN_LEFT, palette->text);
	canvas_drawText(TEXT_LEAD, lead[1], (Box){MARGIN, 82.f, left, 102.f}, ALIGN_LEFT, palette->text);
	const Box formation = {MARGIN, FORMATION_TOP, FORMATION_LEFT, FORMATION_TOP + FORMATION_HEIGHT};
	canvas_drawText(TEXT_BODY, "Formation:", formation, ALIGN_LEFT, palette->text);
	drawTable(eleven, width);

	const float right = left + FILTERS_WIDTH;
	canvas_drawText(TEXT_SUBTITLE, "Filters", (Box){left, 41.f, right, 65.f}, ALIGN_LEFT, palette->text);
	canvas_drawText(TEXT_LABEL, "Age", (Box){left, 81.f, right, 101.f}, ALIGN_LEFT, palette->text);
	drawRange(eleven, SPINNER_MIN_AGE, left, AGE_TOP);
	canvas_fillBox((Box){left, 166.f, right, 167.f}, 0.f, palette->controlBorder);
	canvas_drawText(TEXT_LABEL, "Condition (%)", (Box){left, 183.f, right, 203.f}, ALIGN_LEFT, palette->text);
	drawRange(eleven, SPINNER_MIN_CONDITION, left, CONDITION_TOP);
	canvas_fillBox((Box){left, EXCLUDED_TOP, right, EXCLUDED_TOP + 1.f}, 0.f, palette->controlBorder);
	const Box heading = {left, EXCLUDED_TOP + 17.f, right, EXCLUDED_TOP + 37.f};
	canvas_drawText(TEXT_LABEL, "Excluded players", heading, ALIGN_LEFT, palette->text);
	const Box help = {left, heading.bottom + 2.f, right, heading.bottom + 20.f};
	canvas_drawText(TEXT_BODY, "Click a player to remove them from the list.", help, ALIGN_LEFT, palette->text);

	window->contentWidth = getContentWidth(eleven);
	const float chipsHeight = (float)vector_length(eleven->excluded) * (CHIP_HEIGHT + CHIP_GAP);
	window->contentHeight = fmaxf(CONTENT_HEIGHT, CHIPS_TOP + chipsHeight + MARGIN);
}

static float getWidth(const BestEleven *eleven) {
	RECT client;
	GetClientRect(eleven->window.handle, &client);
	return nativeWindow_toDips(&eleven->window, client.right);
}

static void arrange(NativeWindow *window) {
	const BestEleven *eleven = (const BestEleven *)window;
	const Box formation = {
		FORMATION_LEFT,
		FORMATION_TOP,
		FORMATION_LEFT + FORMATION_WIDTH,
		FORMATION_TOP + FORMATION_HEIGHT,
	};
	dropdown_place(eleven->formationDropdown, window, formation);

	const float windowWidth = getWidth(eleven);
	for (uint8_t i = 0; i < FORMATION_POSITION_COUNT; ++i) {
		const Box row = getRowBox(eleven, windowWidth, i);
		const float crossLeft = row.right - CROSS_COLUMN_WIDTH;
		const float top = row.top + floorf((ROW_HEIGHT - CROSS_BUTTON_SIZE) * .5f);
		const Box cross = {crossLeft, top, crossLeft + CROSS_BUTTON_SIZE, top + CROSS_BUTTON_SIZE};
		nativeWindow_placeControl(window, eleven->excludeButtons[i], cross);
	}

	const float left = getFiltersLeft(eleven, windowWidth);
	for (uint8_t i = 0; i < SPINNER_COUNT; ++i) {
		const float top = i < SPINNER_MIN_CONDITION ? AGE_TOP : CONDITION_TOP;
		spinner_place(&eleven->spinners[i], window, left + (i % 2 ? MAX_SPINNER_LEFT : 0.f), top);
	}
	const float width = toggle_measureCheckBox(EXCLUDE_TEXT, TEXT_LABEL);
	const Box exclude = {left + 4.f, EXCLUDE_TOP, left + 4.f + width, EXCLUDE_TOP + EXCLUDE_HEIGHT};
	nativeWindow_placeControl(window, eleven->excludeInjured, exclude);
	for (uint64_t i = 0; i < vector_length(eleven->excluded); ++i) {
		const float top = CHIPS_TOP + (float)i * (CHIP_HEIGHT + CHIP_GAP);
		const float chipWidth = fminf(button_measure(eleven->chips[i]), FILTERS_WIDTH);
		nativeWindow_placeControl(window, eleven->chips[i], (Box){left, top, left + chipWidth, top + CHIP_HEIGHT});
	}
	tips_place(&eleven->tips, window);
}

static void applyFont(BestEleven *eleven) {
	HFONT previous = eleven->font;
	eleven->font = nativeWindow_createFont(&eleven->window, L"Segoe UI", 12.f, FW_NORMAL);
	for (uint8_t i = 0; i < SPINNER_COUNT; ++i) {
		spinner_setFont(&eleven->spinners[i], eleven->font);
	}
	if (previous != NULL) {
		DeleteObject(previous);
	}
}

static void update(BestEleven *eleven) {
	updateRows(eleven);
	updateButtons(eleven);
	nativeWindow_refresh(&eleven->window);
}

static void excludePlayer(BestEleven *eleven, const Player *player) {
	const uint32_t index = (uint32_t)(player - eleven->snapshot->players);
	const uint64_t count = vector_length(eleven->excluded);
	if (count == vector_length(eleven->chips)) {
		HWND chip = button_create(eleven->window.handle, (WORD)(ID_CHIP + count), "", BUTTON_CHIP);
		vector_push(eleven->chips, chip);
	}
	vector_push(eleven->excluded, index);
	eleven->isExcluded[index] = true;
	update(eleven);
}

static void includePlayer(BestEleven *eleven, const uint64_t chip) {
	uint32_t index = eleven->excluded[chip];
	vector_splice(eleven->excluded, chip, &index);
	eleven->isExcluded[index] = false;
	update(eleven);
}

static void updateSpinners(BestEleven *eleven) {
	bool hasChanged = false;
	for (uint8_t i = 0; i < SPINNER_COUNT; ++i) {
		hasChanged |= spinner_update(&eleven->spinners[i]);
	}
	if (hasChanged) {
		update(eleven);
	}
}

static void openPlayer(const BestEleven *eleven, const int x, const int y) {
	const NativeWindow *window = &eleven->window;
	const float left = nativeWindow_toDips(window, x);
	const float top = nativeWindow_toDips(window, y) + window->scroll;
	for (uint8_t i = 0; i < FORMATION_POSITION_COUNT; ++i) {
		const Box box = getRowBox(eleven, getWidth(eleven), i);
		const bool isInside = left >= box.left && left < box.right && top >= box.top && top < box.bottom;
		if (isInside && eleven->rows[i].player != NULL) {
			ui_createPlayerInfoWindow(eleven->rows[i].player);
		}
	}
}

static bool handleMessage(
	NativeWindow *window,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	LRESULT *result) {
	BestEleven *eleven = (BestEleven *)window;
	switch (message) {
		case WM_COMMAND:
			if ((HWND)lParam == eleven->formationDropdown) {
				if (HIWORD(wParam) == CBN_SELCHANGE) {
					update(eleven);
				}
			} else if ((HWND)lParam == eleven->excludeInjured) {
				if (HIWORD(wParam) == BN_CLICKED) {
					update(eleven);
				}
			} else if (HIWORD(wParam) == EN_KILLFOCUS) {
				updateSpinners(eleven);
			} else if (HIWORD(wParam) == BN_CLICKED) {
				const WORD id = LOWORD(wParam);
				if (id >= ID_CHIP && id - ID_CHIP < vector_length(eleven->excluded)) {
					includePlayer(eleven, id - ID_CHIP);
				} else if (id >= ID_EXCLUDE && id < ID_CHIP && eleven->rows[id - ID_EXCLUDE].player != NULL) {
					excludePlayer(eleven, eleven->rows[id - ID_EXCLUDE].player);
				}
			}
			return true;
		case WM_HSCROLL: updateSpinners(eleven); return true;
		case WM_CTLCOLOREDIT: {
			const Palette *palette = canvas_getPalette();
			*result = nativeWindow_colourEdit((HDC)wParam, palette->emphasis, palette->control);
			return true;
		}
		case WM_LBUTTONDBLCLK: openPlayer(eleven, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)); return true;
		case WM_DPICHANGED:
			window->dpi = LOWORD(wParam);
			applyFont(eleven);
			return false; // the window still has to be resized
		default: return false;
	}
}

static void destroy(NativeWindow *window) {
	BestEleven *eleven = (BestEleven *)window;
	if (eleven->font != NULL) {
		DeleteObject(eleven->font);
	}
	vector_free(eleven->chips);
	vector_free(eleven->excluded);
	free(eleven->isExcluded);
	playerSnapshot_free(eleven->snapshot);
	free(eleven);
}

static const NativeWindowType bestElevenType = {
	.draw = draw,
	.arrange = arrange,
	.handleMessage = handleMessage,
	.destroy = destroy,
	.isPage = true,
};

/** Lists the formations from the options, keeping the choice if it still exists. */
static void updateFormations(const BestEleven *eleven) {
	HWND dropdown = eleven->formationDropdown;
	const uint64_t count = vector_length(gameContext.options.formations);
	const LRESULT selected = SendMessageW(dropdown, CB_GETCURSEL, 0, 0);
	SendMessageW(dropdown, CB_RESETCONTENT, 0, 0);
	for (uint64_t i = 0; i < count; ++i) {
		dropdown_addItem(dropdown, gameContext.options.formations[i].name);
	}
	SendMessageW(dropdown, CB_SETCURSEL, selected > 0 && (uint64_t)selected < count ? (WPARAM)selected : 0, 0);
}

void ui_createBestElevenWindow(void) {
	const SharedPointer *results = gameContext.searchResults;
	const uint32_t *playerIds = results != NULL ? results->data : NULL;
	BestEleven *eleven = calloc(1, sizeof(BestEleven));
	if (eleven == NULL) {
		LOG_ERROR("Failed to allocate the best XI window");
		return;
	}
	eleven->snapshot = playerSnapshot_create(playerIds, playerIds != NULL ? vector_length(playerIds) : 0);
	if (eleven->snapshot != NULL) {
		eleven->isExcluded = calloc((size_t)eleven->snapshot->count + 1, sizeof(bool)); // never of nothing
	}
	if (eleven->isExcluded == NULL || !nativeWindow_create(&eleven->window, &bestElevenType)) {
		destroy(&eleven->window);
		return;
	}

	// In the order that Tab goes through them
	HWND handle = eleven->window.handle;
	eleven->formationDropdown = dropdown_create(handle, ID_FORMATION);
	spinner_create(&eleven->spinners[SPINNER_MIN_AGE], handle, 14, 50, 14);
	spinner_create(&eleven->spinners[SPINNER_MAX_AGE], handle, 14, 50, 50);
	spinner_create(&eleven->spinners[SPINNER_MIN_CONDITION], handle, 0, 100, 80);
	spinner_create(&eleven->spinners[SPINNER_MAX_CONDITION], handle, 0, 100, 100);
	eleven->excludeInjured = toggle_createCheckBox(handle, ID_EXCLUDE_INJURED, EXCLUDE_TEXT, true, TEXT_LABEL);
	for (uint8_t i = 0; i < FORMATION_POSITION_COUNT; ++i) {
		eleven->excludeButtons[i] = button_create(handle, ID_EXCLUDE + i, "", BUTTON_FLAT);
		button_drawWith(eleven->excludeButtons[i], drawExcludeButton);
	}
	tips_create(&eleven->tips, &eleven->window);
	applyFont(eleven);
	updateFormations(eleven);
	updateRows(eleven);
	updateButtons(eleven);
	nativeWindow_open(&eleven->window, WINDOW_BEST_XI);
}

void ui_renderBestElevenWindow(const WindowContext context) {
	updateFormations(context.data);
	update(context.data);
}

/** The snapshot's players are re-matched to the new cache by uid, so the window keeps the same players. */
void ui_rebindBestElevenWindow(const WindowContext context, const PlayerLookup *lookup) {
	BestEleven *eleven = context.data;
	playerSnapshot_refresh(eleven->snapshot, lookup);
	update(eleven);
}
