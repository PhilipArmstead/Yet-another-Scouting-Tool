// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/entities.h"
#include "app/helpers/formatter.h"
#include "app/helpers/ratings.h"
#include "app/helpers/vector.h"
#include "app/player.h"
#include "app/ui.h"
#include "app/ui/canvas.h"
#include "app/ui/native-window.h"
#include "app/ui/toggle.h"
#include "core/logger.h"
#include "types/position-code-names.h"

#include <stdio.h>
#include <stdlib.h>
#include <windowsx.h>


#define MARGIN 30.f
#define TOGGLES_TOP 116.f
#define TOGGLE_GAP 6.f
#define CARDS_TOP 158.f
#define CARDS_MARGIN 62.f
#define CARD_GAP_X 22.f
#define CARD_GAP_Y 26.f
#define CARDS_BOTTOM_MARGIN 56.f
#define COLUMN_COUNT 3
#define CARD_PADDING 13.f // with the border
#define CARD_HEADING_HEIGHT 39.f
#define CARD_COLUMNS_HEIGHT 39.f
#define ROW_HEIGHT 43.f
#define MIN_NAME_WIDTH 150.f
#define MAX_NAME_WIDTH 210.f // longer ones end in "..."
#define AGE_WIDTH 55.f
#define RATING_WIDTH 70.f
#define MAX_ROWS 20
#define NO_ROW (-1)

/**
 * The positions the window offers, in display order. Drives the toggles and the cards. Positions with
 * no role in getRatingForPosition() are left out.
 */
static const uint8_t positionFilters[] = {
	POSITION_CODE_GK,
	POSITION_CODE_DL,
	POSITION_CODE_DC,
	POSITION_CODE_DR,
	POSITION_CODE_DM,
	POSITION_CODE_AMC,
	POSITION_CODE_AML,
	POSITION_CODE_AMR,
	POSITION_CODE_ST,
};

#define POSITION_COUNT (sizeof(positionFilters) / sizeof(*positionFilters))

/** A player eligible for one position, paired with their rating for that exact position. */
typedef struct {
	const Player *player;
	float rating;
} DepthRow;

typedef struct {
	NativeWindow window;
	// The window works from its own copy of the results: the indices point into a buffer the cache
	// is free to replace, and the players themselves are re-matched by uid after every publish.
	PlayerSnapshot *snapshot;
	HWND toggles[POSITION_COUNT];
	DepthRow rows[POSITION_COUNT][MAX_ROWS]; // best first
	uint8_t rowCounts[POSITION_COUNT];
	float nameWidth;
	int hoveredRow; // see findRow()
} SquadDepth;

/** Rating-descending. Ties break on uid so equal ratings keep a stable order between renders. */
static int compareDepthRows(const void *a, const void *b) {
	const DepthRow *rowA = a;
	const DepthRow *rowB = b;
	if (rowA->rating != rowB->rating) {
		return rowA->rating < rowB->rating ? 1 : -1;
	}

	return rowA->player->uid < rowB->player->uid ? -1 : rowA->player->uid > rowB->player->uid;
}

static void getName(const Player *player, char *out, const size_t size) {
	if (player->commonName[0] == '\0') {
		snprintf(out, size, "%s %s", player->forename, player->surname);
	} else {
		snprintf(out, size, "%s", player->commonName);
	}
}

/** Picks and sorts every position's players, so that drawing and filtering don't have to. */
static void updateRows(SquadDepth *depth) {
	const PlayerSnapshot *snapshot = depth->snapshot;
	for (uint32_t i = 0; i < snapshot->count; ++i) {
		snapshot->players[i].age = player_getAge(snapshot->players[i].dateOfBirth);
	}

	memset(depth->rowCounts, 0, sizeof(depth->rowCounts));
	depth->nameWidth = MIN_NAME_WIDTH;
	if (snapshot->count == 0) {
		return;
	}
	// One scratch buffer shared by every position: none can hold more than the whole snapshot.
	DepthRow *candidates = malloc(snapshot->count * sizeof(DepthRow));
	if (candidates == NULL) {
		LOG_ERROR("Failed to allocate memory for %u squad depth rows", snapshot->count);
		return;
	}

	for (uint8_t i = 0; i < POSITION_COUNT; ++i) {
		uint32_t count = 0;
		for (uint32_t j = 0; j < snapshot->count; ++j) {
			const Player *player = &snapshot->players[j];
			if (player->positions[positionFilters[i]] < MINIMUM_POSITIONAL_PROFICIENCY) {
				continue;
			}
			candidates[count++] = (DepthRow){player, getRatingForPosition(player, positionFilters[i])};
		}
		qsort(candidates, count, sizeof(*candidates), compareDepthRows);

		depth->rowCounts[i] = (uint8_t)min(count, MAX_ROWS);
		for (uint8_t j = 0; j < depth->rowCounts[i]; ++j) {
			depth->rows[i][j] = candidates[j];
			char name[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
			getName(candidates[j].player, name, sizeof(name));
			depth->nameWidth = fmaxf(depth->nameWidth, canvas_measureText(TEXT_NAME, name));
		}
	}
	depth->nameWidth = fminf(depth->nameWidth, MAX_NAME_WIDTH);
	free(candidates);
}

/** Where a shown position's card goes. The cards beside each other are as tall as the tallest of them. */
typedef struct {
	Box box;
	uint8_t position; // into positionFilters
} Card;

/** @returns how many cards it wrote to `cards` */
static uint8_t layOutCards(const SquadDepth *depth, const float width, Card cards[POSITION_COUNT]) {
	uint8_t count = 0;
	for (uint8_t i = 0; i < POSITION_COUNT; ++i) {
		if (toggle_isChecked(depth->toggles[i])) {
			cards[count++].position = i;
		}
	}

	const float cardWidth = CARD_PADDING * 2.f + depth->nameWidth + AGE_WIDTH + RATING_WIDTH;
	const uint8_t columnCount = min(count, COLUMN_COUNT);
	const float cardsWidth = cardWidth * columnCount + CARD_GAP_X * (float)(columnCount - 1);
	// Each column gets an equal share of the spare room, with its cards in the middle
	const float spare = columnCount > 0 ? fmaxf(0.f, width - CARDS_MARGIN * 2.f - cardsWidth) / columnCount : 0.f;
	float top = CARDS_TOP;
	for (uint8_t i = 0; i < count; i += COLUMN_COUNT) {
		uint8_t rowCount = 0;
		const uint8_t end = (uint8_t)min(i + COLUMN_COUNT, count);
		for (uint8_t j = i; j < end; ++j) {
			rowCount = max(rowCount, depth->rowCounts[cards[j].position]);
		}
		const float bottom = top + CARD_HEADING_HEIGHT + CARD_COLUMNS_HEIGHT + ROW_HEIGHT * rowCount + 2.f;
		for (uint8_t j = i; j < end; ++j) {
			const float left = floorf(CARDS_MARGIN + spare * .5f + (cardWidth + CARD_GAP_X + spare) * (float)(j - i));
			cards[j].box = (Box){left, top, left + cardWidth, bottom};
		}
		top = bottom + CARD_GAP_Y;
	}
	return count;
}

static Box getRowBox(const Card *card, const uint8_t row) {
	const float top = card->box.top + 1.f + CARD_HEADING_HEIGHT + CARD_COLUMNS_HEIGHT + ROW_HEIGHT * row;
	return (Box){card->box.left + 1.f, top, card->box.right - 1.f, top + ROW_HEIGHT};
}

/** Draws a line of a card's table, with its three texts in the table's columns. */
static void drawColumns(
	const SquadDepth *depth,
	const Box box,
	const TextStyle styles[3],
	const char *const texts[3],
	const Colour colours[3]) {
	const float nameLeft = box.left + CARD_PADDING - 1.f;
	const float ageLeft = nameLeft + depth->nameWidth;
	const float ratingLeft = ageLeft + AGE_WIDTH;
	const Box name = {nameLeft, box.top, ageLeft, box.bottom};
	const Box age = {ageLeft, box.top, ratingLeft, box.bottom};
	const Box rating = {ratingLeft, box.top, ratingLeft + RATING_WIDTH, box.bottom};
	canvas_drawText(styles[0], texts[0], name, ALIGN_LEFT, colours[0]);
	canvas_drawText(styles[1], texts[1], age, ALIGN_CENTRE, colours[1]);
	canvas_drawText(styles[2], texts[2], rating, ALIGN_RIGHT, colours[2]);
}

static void drawCard(const SquadDepth *depth, const Card *card) {
	const Palette *palette = canvas_getPalette();
	const Box *box = &card->box;
	canvas_fillBox(*box, 6.f, palette->card);

	const float left = box->left + 1.f;
	const float right = box->right - 1.f;
	const float columnsTop = box->top + 1.f + CARD_HEADING_HEIGHT;
	canvas_drawText(
		TEXT_BODY_STRONG,
		positionCodeNames[positionFilters[card->position]],
		(Box){box->left + CARD_PADDING, box->top + 1.f, right, columnsTop - 1.f},
		ALIGN_LEFT,
		palette->title);

	const Box columns = {left, columnsTop, right, columnsTop + CARD_COLUMNS_HEIGHT};
	canvas_fillBox(columns, 0.f, palette->header);
	canvas_fillBox((Box){left, columnsTop - 1.f, right, columnsTop}, 0.f, palette->rowBorder);
	drawColumns(
		depth,
		columns,
		(const TextStyle[]){TEXT_BODY_SEMI_BOLD, TEXT_BODY_SEMI_BOLD, TEXT_BODY_SEMI_BOLD},
		(const char *const[]){"NAME", "AGE", "RTG."},
		(const Colour[]){palette->columnHeading, palette->columnHeading, palette->columnHeading});

	for (uint8_t i = 0; i < depth->rowCounts[card->position]; ++i) {
		const DepthRow *row = &depth->rows[card->position][i];
		const Box rowBox = getRowBox(card, i);
		if (depth->hoveredRow == card->position * MAX_ROWS + i) {
			canvas_fillBox(rowBox, 0.f, palette->rowHover);
		}
		canvas_fillBox((Box){rowBox.left, rowBox.top, rowBox.right, rowBox.top + 1.f}, 0.f, palette->rowBorder);

		char name[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
		char age[8];
		char rating[FORMATTER_RATING_PLAIN_SIZE];
		getName(row->player, name, sizeof(name));
		snprintf(age, sizeof(age), "%u", row->player->age);
		formatter_formatRatingPlain(row->rating, rating);
		drawColumns(
			depth,
			rowBox,
			(const TextStyle[]){TEXT_NAME, TEXT_BODY, TEXT_BODY_SEMI_BOLD},
			(const char *const[]){name, age, rating},
			(const Colour[]){palette->text, palette->separator, canvas_toColour(formatter_ratingColour(row->rating))});
	}
	canvas_strokeBox(*box, 6.f, palette->cardBorder);
}

static void draw(NativeWindow *window, const float width) {
	const SquadDepth *depth = (const SquadDepth *)window;
	const Palette *palette = canvas_getPalette();
	canvas_drawText(TEXT_TITLE, "Squad Depth", (Box){MARGIN, 26.f, width, 62.f}, ALIGN_LEFT, palette->title);
	canvas_drawText(TEXT_BODY_STRONG, "FILTERS", (Box){MARGIN, 80.f, width, 97.f}, ALIGN_LEFT, palette->text);

	Card cards[POSITION_COUNT];
	const uint8_t count = layOutCards(depth, width, cards);
	for (uint8_t i = 0; i < count; ++i) {
		drawCard(depth, &cards[i]);
	}

	// The width of all three columns, so that switching positions off doesn't make the window jump
	const float cardWidth = CARD_PADDING * 2.f + depth->nameWidth + AGE_WIDTH + RATING_WIDTH;
	window->contentWidth = CARDS_MARGIN * 2.f + cardWidth * COLUMN_COUNT + CARD_GAP_X * (COLUMN_COUNT - 1);
	window->contentHeight = (count > 0 ? cards[count - 1].box.bottom : CARDS_TOP) + CARDS_BOTTOM_MARGIN;
}

/** @returns the row under a point in the window: its position times MAX_ROWS plus its index, or NO_ROW */
static int findRow(const SquadDepth *depth, const int x, const int y) {
	RECT client;
	GetClientRect(depth->window.handle, &client);
	const float left = nativeWindow_toDips(&depth->window, x);
	const float top = nativeWindow_toDips(&depth->window, y) + depth->window.scroll;
	Card cards[POSITION_COUNT];
	const uint8_t count = layOutCards(depth, nativeWindow_toDips(&depth->window, client.right), cards);
	for (uint8_t i = 0; i < count; ++i) {
		const Box first = getRowBox(&cards[i], 0);
		if (left < first.left || left >= first.right || top < first.top) {
			continue;
		}
		const int row = (int)((top - first.top) / ROW_HEIGHT);
		if (row < depth->rowCounts[cards[i].position]) {
			return cards[i].position * MAX_ROWS + row;
		}
	}
	return NO_ROW;
}

static void arrange(NativeWindow *window) {
	SquadDepth *depth = (SquadDepth *)window;
	HDWP places = BeginDeferWindowPos(POSITION_COUNT);
	for (uint8_t i = 0; i < POSITION_COUNT && places != NULL; ++i) {
		places = DeferWindowPos(
			places,
			depth->toggles[i],
			NULL,
			nativeWindow_toPixels(window, MARGIN + (TOGGLE_WIDTH + TOGGLE_GAP) * i),
			nativeWindow_toPixels(window, TOGGLES_TOP - window->scroll),
			nativeWindow_toPixels(window, TOGGLE_WIDTH),
			nativeWindow_toPixels(window, TOGGLE_HEIGHT),
			SWP_NOZORDER | SWP_NOACTIVATE);
	}
	if (places != NULL) {
		EndDeferWindowPos(places);
	}

	if (depth->hoveredRow != NO_ROW) { // the rows may have scrolled away from under the mouse
		POINT mouse;
		GetCursorPos(&mouse);
		ScreenToClient(window->handle, &mouse);
		depth->hoveredRow = findRow(depth, mouse.x, mouse.y);
	}
}

static void setHoveredRow(SquadDepth *depth, const int row) {
	if (depth->hoveredRow != row) {
		depth->hoveredRow = row;
		InvalidateRect(depth->window.handle, NULL, FALSE);
	}
}

static bool handleMessage(
	NativeWindow *window,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	LRESULT *result) {
	SquadDepth *depth = (SquadDepth *)window;
	(void)result;
	switch (message) {
		case WM_COMMAND:
			if (HIWORD(wParam) == BN_CLICKED) {
				depth->hoveredRow = NO_ROW;
				nativeWindow_refresh(window);
				return true;
			}
			return false;
		case WM_MOUSEMOVE: {
			TRACKMOUSEEVENT track = {.cbSize = sizeof(track), .dwFlags = TME_LEAVE, .hwndTrack = window->handle};
			TrackMouseEvent(&track);
			setHoveredRow(depth, findRow(depth, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
			return true;
		}
		case WM_MOUSELEAVE: setHoveredRow(depth, NO_ROW); return true;
		case WM_LBUTTONDBLCLK: {
			const int row = findRow(depth, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
			if (row != NO_ROW) {
				ui_createPlayerInfoWindow(depth->rows[row / MAX_ROWS][row % MAX_ROWS].player);
			}
			return true;
		}
		default: return false;
	}
}

static void destroy(NativeWindow *window) {
	SquadDepth *depth = (SquadDepth *)window;
	playerSnapshot_free(depth->snapshot);
	free(depth);
}

static const NativeWindowType squadDepthType = {
	.draw = draw,
	.arrange = arrange,
	.handleMessage = handleMessage,
	.destroy = destroy,
	.maxHeight = 690.f,
	.isPage = true,
};

void ui_createSquadDepthWindow(void) {
	const SharedPointer *results = gameContext.searchResults;
	const uint32_t *playerIds = results != NULL ? results->data : NULL;
	SquadDepth *depth = calloc(1, sizeof(SquadDepth));
	if (depth == NULL) {
		LOG_ERROR("Failed to allocate the squad depth window");
		return;
	}
	depth->snapshot = playerSnapshot_create(playerIds, playerIds != NULL ? vector_length(playerIds) : 0);
	if (depth->snapshot == NULL || !nativeWindow_create(&depth->window, &squadDepthType)) {
		destroy(&depth->window);
		return;
	}

	depth->hoveredRow = NO_ROW;
	for (uint8_t i = 0; i < POSITION_COUNT; ++i) {
		depth->toggles[i] = toggle_create(depth->window.handle, i, positionCodeNames[positionFilters[i]], true);
	}
	updateRows(depth);
	nativeWindow_open(&depth->window, WINDOW_SQUAD_DEPTH);
}

void ui_renderSquadDepthWindow(const WindowContext context) {
	updateRows(context.data);
	nativeWindow_refresh(context.data);
}

/** The snapshot's players are re-matched to the new cache by uid, so the window keeps the same players. */
void ui_rebindSquadDepthWindow(const WindowContext context, const PlayerLookup *lookup) {
	const SquadDepth *depth = context.data;
	playerSnapshot_refresh(depth->snapshot, lookup);
	ui_renderSquadDepthWindow(context);
}
