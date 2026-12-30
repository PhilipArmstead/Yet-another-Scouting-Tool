// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "player-table.h"
#include "app/entities.h"
#include "app/favourites.h"
#include "app/helpers/development.h"
#include "app/helpers/formatter.h"
#include "app/helpers/interest.h"
#include "app/helpers/ratings.h"
#include "app/helpers/vector-shared-pointer.h"
#include "app/helpers/vector.h"
#include "app/injury-names.h"
#include "app/ui.h"
#include "app/ui/button.h"
#include "app/ui/player-search.h"
#include "app/ui/tips.h"
#include "core/logger.h"
#include "platform/platform.h"
#include "types/position-code-names.h"

#include <windowsx.h>


#define HEADER_HEIGHT 41.f // these include the line along the bottom
#define ROW_HEIGHT 36.f
#define CELL_PADDING 8.f
#define CELL_LENGTH 128

#define STAR_SIZE 16.f
#define STAR_COLOUR 0xf2b01eff
#define FLAG_LEFT 6.f
#define FLAG_SIZE 16.f
#define FLAG_PITCH 18.f
#define BADGE_PITCH 20.f
#define BADGE_COUNT 3

typedef enum {
	COLUMN_FAVOURITE,
	COLUMN_NATIONALITIES,
	COLUMN_NAME,
	COLUMN_AGE,
	COLUMN_POSITIONS,
	COLUMN_CA,
	COLUMN_PA,
	COLUMN_CA_PA_DELTA,
	COLUMN_POTENTIAL_CHANCE,
	COLUMN_STATUS,
	COLUMN_RATING,
	COLUMN_CORNER_TARGET,
	COLUMN_PENALTIES,
	COLUMN_INTEREST,
	COLUMN_VALUE,
	COLUMN_CLUB,
	COLUMN_REPUTATION_HOME,
	COLUMN_REPUTATION_CURRENT,
	COLUMN_REPUTATION_WORLD,
	COLUMN_COUNT,
} Column;

static const struct {
	const char *title;
	float width;
	TextAlign align;
	bool isSortable;
} columns[COLUMN_COUNT] = {
	[COLUMN_FAVOURITE] = {"", 36.f, ALIGN_CENTRE, false},
	[COLUMN_NATIONALITIES] = {"", 80.f, ALIGN_LEFT, false},
	[COLUMN_NAME] = {"Name", 170.f, ALIGN_LEFT, true},
	[COLUMN_AGE] = {"Age", 62.f, ALIGN_CENTRE, true},
	[COLUMN_POSITIONS] = {"Positions", 170.f, ALIGN_LEFT, false},
	[COLUMN_CA] = {"CA", 58.f, ALIGN_CENTRE, true},
	[COLUMN_PA] = {"PA", 58.f, ALIGN_CENTRE, true},
	[COLUMN_CA_PA_DELTA] = {"Diff", 62.f, ALIGN_CENTRE, true},
	[COLUMN_POTENTIAL_CHANCE] = {"PA chance", 116.f, ALIGN_CENTRE, true},
	[COLUMN_STATUS] = {"Status", 74.f, ALIGN_LEFT, false},
	[COLUMN_RATING] = {"Rating", 78.f, ALIGN_CENTRE, true},
	[COLUMN_CORNER_TARGET] = {"Corner target", 124.f, ALIGN_CENTRE, true},
	[COLUMN_PENALTIES] = {"Penalties", 98.f, ALIGN_CENTRE, true},
	[COLUMN_INTEREST] = {"Interest", 142.f, ALIGN_LEFT, true},
	[COLUMN_VALUE] = {"Value", 104.f, ALIGN_LEFT, false},
	[COLUMN_CLUB] = {"Club", 150.f, ALIGN_LEFT, false},
	[COLUMN_REPUTATION_HOME] = {"Home rep", 80.f, ALIGN_CENTRE, false},
	[COLUMN_REPUTATION_CURRENT] = {"Current rep", 90.f, ALIGN_CENTRE, false},
	[COLUMN_REPUTATION_WORLD] = {"World rep", 84.f, ALIGN_CENTRE, false},
};

typedef struct {
	Column column;
	bool isDescending;
} Sort;

static struct {
	const NativeWindow *window;
	HWND list;
	HWND header;
	HWND tooltip;
	UINT dpi;									// that the columns and rows are sized for
	uint32_t *rows;						// a vector of the results in the order they are shown
	Sort sorts[COLUMN_COUNT]; // the latest first; the earlier ones settle its ties
	uint8_t sortCount;
	int hoveredRow; // or -1
	RECT tipPlace;
} table = {.hoveredRow = -1};

extern GameContext gameContext;

static const Player *getPlayer(const int row) {
	if (row < 0 || (size_t)row >= vector_length(table.rows) || table.rows[row] >= gameContext.playerCount) {
		return NULL;
	}
	return &gameContext.players[table.rows[row]];
}

// Cells

static void append(char out[CELL_LENGTH], const char *separator, const char *text) {
	const size_t length = strlen(out);
	snprintf(out + length, CELL_LENGTH - length, "%s%s", length > 0 ? separator : "", text);
}

/** Lists the positions he can play, such as "DL/R, DM". */
static void formatPositions(const uint8_t *positions, char out[CELL_LENGTH]) {
	static const PositionCode groups[][2] = {
		{POSITION_CODE_GK, POSITION_CODE_GK},
		{POSITION_CODE_DL, POSITION_CODE_DR},
		{POSITION_CODE_DC, POSITION_CODE_DC},
		{POSITION_CODE_WBL, POSITION_CODE_WBR},
		{POSITION_CODE_DM, POSITION_CODE_DM},
		{POSITION_CODE_ML, POSITION_CODE_MR},
		{POSITION_CODE_MC, POSITION_CODE_MC},
		{POSITION_CODE_AML, POSITION_CODE_AMR},
		{POSITION_CODE_AMC, POSITION_CODE_AMC},
		{POSITION_CODE_ST, POSITION_CODE_ST},
	};
	out[0] = '\0';
	for (uint8_t i = 0; i < ARRAYSIZE(groups); ++i) {
		const PositionCode left = groups[i][0];
		const PositionCode right = groups[i][1];
		const bool isLeft = positions[left] >= MINIMUM_POSITIONAL_PROFICIENCY;
		const bool isRight = positions[right] >= MINIMUM_POSITIONAL_PROFICIENCY;
		if (isLeft) {
			append(out, ", ", positionCodeNames[left]);
		}
		if (isRight && right != left) {
			append(out, isLeft ? "" : ", ", isLeft ? "/R" : positionCodeNames[right]);
		}
	}
}

static void formatNumber(const int64_t value, char out[CELL_LENGTH]) {
	snprintf(out, CELL_LENGTH, "%" PRId64, value);
	if (value > 999 || value < -999) {
		formatter_printNumber(out);
	}
}

static void formatCell(const Player *player, const Column column, char out[CELL_LENGTH]) {
	out[0] = '\0';
	switch (column) {
		case COLUMN_FAVOURITE:
			snprintf(out, CELL_LENGTH, "%s", favourites_contains(player->uid) ? "Favourite" : "Not a favourite");
			break;
		case COLUMN_NATIONALITIES:
			for (uint8_t i = 0; i < ARRAYSIZE(player->nationality); ++i) {
				const Nation *nation = entities_getNation(player->nationality[i]);
				if (nation != NULL) {
					append(out, ", ", nation->name);
				}
			}
			break;
		case COLUMN_NAME:
			if (player->commonName[0] == '\0') {
				snprintf(out, CELL_LENGTH, "%s %s", player->forename, player->surname);
			} else {
				snprintf(out, CELL_LENGTH, "%s", player->commonName);
			}
			break;
		case COLUMN_AGE: formatNumber(player->age, out); break;
		case COLUMN_POSITIONS: formatPositions(player->positions, out); break;
		case COLUMN_CA: formatNumber(player->ca, out); break;
		case COLUMN_PA: formatNumber(player->pa, out); break;
		case COLUMN_CA_PA_DELTA: formatNumber(player->pa - player->ca, out); break;
		case COLUMN_POTENTIAL_CHANCE: {
			const int percentage = (int)lroundf(100.f * getPotentialChance(player));
			const uint8_t ceiling = getAbilityCeiling(player);
			if (ceiling < player->pa) {
				snprintf(out, CELL_LENGTH, "%d%% (%d PA)", percentage, ceiling);
			} else {
				// His cap isn't known until the game rolls it
				snprintf(out, CELL_LENGTH, player->abilityCapTier == 0 ? "%d%% (?)" : "%d%%", percentage);
			}
			break;
		}
		case COLUMN_STATUS:
			if (player->injury.duration > 0) {
				append(out, "", "Injured");
			}
			if (player->canDevelopQuickly) {
				append(out, ", ", "Can develop quickly");
			}
			if (player->isHotProspect) {
				append(out, ", ", "A hot prospect");
			}
			break;
		case COLUMN_RATING: formatter_formatRatingPlain(player->ratings[0].value, out); break;
		case COLUMN_CORNER_TARGET: snprintf(out, CELL_LENGTH, "%+.2f", (double)getCornerTargetBonus(player)); break;
		case COLUMN_PENALTIES: snprintf(out, CELL_LENGTH, "%.1f", (double)getPenaltyTakerScore(player)); break;
		case COLUMN_INTEREST: {
			const InterestLevel level = interest_getLevel(player, gameContext.filterOptions.isLoan);
			snprintf(out, CELL_LENGTH, "%s", interest_getLevelName(level));
			break;
		}
		case COLUMN_VALUE:
			snprintf(out, CELL_LENGTH, "%" PRIu64, (uint64_t)player->guideValue);
			formatter_printCurrency(out);
			break;
		case COLUMN_CLUB: {
			const Club *club = entities_getClub(player->clubIndex);
			snprintf(out, CELL_LENGTH, "%s", club != NULL ? club->shortName : "");
			break;
		}
		case COLUMN_REPUTATION_HOME: formatNumber(player->homeReputation, out); break;
		case COLUMN_REPUTATION_CURRENT: formatNumber(player->currentReputation, out); break;
		case COLUMN_REPUTATION_WORLD: formatNumber(player->worldReputation, out); break;
		default: break;
	}
}

/** Lists the pictures in his Status cell, with what each one means. @returns how many there are */
static uint8_t getBadges(const Player *player, const char *icons[BADGE_COUNT], const char *meanings[BADGE_COUNT]) {
	uint8_t count = 0;
	if (player->injury.duration > 0) {
		icons[count] = "🚑";
		meanings[count++] = NULL; // the injury's name
	}
	if (player->canDevelopQuickly) {
		icons[count] = "🧠";
		meanings[count++] = "Can develop quickly";
	}
	if (player->isHotProspect) {
		icons[count] = "🔥";
		meanings[count++] = "A hot prospect";
	}
	return count;
}

// Sorting

typedef struct {
	uint64_t key;
	uint32_t row; // where it was, which settles ties
} SortItem;

// Windows' sort keys for the surnames, which compare as bytes
// shortcut: names that only differ after about 20 letters count as equal, lengthen this if that ever matters.
#define NAME_KEY_LENGTH 48
static uint8_t (*nameKeys)[NAME_KEY_LENGTH]; // of each row, only while sorting by name
static int sortDirection;

static int compareItems(const void *a, const void *b) {
	const SortItem *x = a;
	const SortItem *y = b;
	int order = (x->key > y->key) - (x->key < y->key);
	if (order == 0 && nameKeys != NULL) {
		order = memcmp(nameKeys[x->row], nameKeys[y->row], NAME_KEY_LENGTH);
	}
	return order != 0 ? order * sortDirection : (x->row > y->row) - (x->row < y->row);
}

static uint64_t getFloatKey(const float value) {
	const float normal = value + 0.f; // so that -0 equals 0
	int32_t bits;
	memcpy(&bits, &normal, sizeof(bits));
	return (uint64_t)((bits < 0 ? INT64_C(0) - (bits & INT32_MAX) : (int64_t)bits) + INT32_MAX);
}

static uint64_t getNameKey(const char *name, uint8_t out[NAME_KEY_LENGTH]) {
	wchar_t wide[PERSON_SURNAME_LENGTH + 1];
	uint8_t full[ARRAYSIZE(wide) * 16];
	memset(out, 0, NAME_KEY_LENGTH);
	const int length = MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, ARRAYSIZE(wide));
	const int size = LCMapStringEx(
		LOCALE_NAME_USER_DEFAULT,
		LCMAP_SORTKEY | LINGUISTIC_IGNORECASE,
		wide,
		length,
		(wchar_t *)full,
		sizeof(full),
		NULL,
		NULL,
		0);
	memcpy(out, full, (size_t)min(max(size, 0), NAME_KEY_LENGTH));
	uint64_t key;
	memcpy(&key, out, sizeof(key));
	return _byteswap_uint64(key); // its first byte counts most
}

static uint64_t getSortKey(const Player *player, const Column column) {
	switch (column) {
		case COLUMN_AGE: return player->age;
		case COLUMN_CA: return player->ca;
		case COLUMN_PA: return player->pa;
		case COLUMN_CA_PA_DELTA: return (uint64_t)(player->pa - player->ca + UINT8_MAX);
		case COLUMN_POTENTIAL_CHANCE: return getFloatKey(getPotentialChance(player));
		case COLUMN_RATING: return getFloatKey(player->ratings[0].value);
		case COLUMN_CORNER_TARGET: return getFloatKey(getCornerTargetBonus(player));
		case COLUMN_PENALTIES: return getFloatKey(getPenaltyTakerScore(player));
		case COLUMN_INTEREST: {
			// By level first, because players refuse at different scores
			const bool isLoan = gameContext.filterOptions.isLoan;
			const int32_t score = isLoan ? player->loanInterest : player->transferInterest;
			return (uint64_t)interest_getLevel(player, isLoan) << 32 | ((uint32_t)score ^ 0x80000000u);
		}
		default: return 0;
	}
}

/** Players that are equal in this column stay in the order they are in. */
static void sortRows(const Sort sort) {
	const size_t count = vector_length(table.rows);
	if (count < 2) {
		return;
	}
	SortItem *items = malloc(count * sizeof(*items));
	uint32_t *sorted = malloc(count * sizeof(*sorted));
	const bool isByName = sort.column == COLUMN_NAME;
	nameKeys = isByName ? malloc(count * sizeof(*nameKeys)) : NULL;
	if (items == NULL || sorted == NULL || (isByName && nameKeys == NULL)) {
		LOG_ERROR("Not enough memory to sort %zu players", count);
	} else {
		for (uint32_t i = 0; i < count; ++i) {
			const Player *player = &gameContext.players[table.rows[i]];
			items[i].row = i;
			items[i].key = isByName ? getNameKey(player->surname, nameKeys[i]) : getSortKey(player, sort.column);
		}
		sortDirection = sort.isDescending ? -1 : 1;
		qsort(items, count, sizeof(*items), compareItems);
		for (size_t i = 0; i < count; ++i) {
			sorted[i] = table.rows[items[i].row];
		}
		memcpy(table.rows, sorted, count * sizeof(*sorted));
	}
	free(nameKeys);
	nameKeys = NULL;
	free(sorted);
	free(items);
}

static void sortBy(const Column column) {
	uint8_t previous = 0;
	while (previous < table.sortCount && table.sorts[previous].column != column) {
		++previous;
	}
	const bool isDescending = previous == 0 && table.sortCount > 0 && !table.sorts[0].isDescending;
	if (previous == table.sortCount) {
		++table.sortCount;
	}
	memmove(&table.sorts[1], &table.sorts[0], previous * sizeof(Sort));
	table.sorts[0] = (Sort){column, isDescending};

	const int selected = (int)SendMessageW(table.list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
	const uint32_t playerId = getPlayer(selected) != NULL ? table.rows[selected] : UINT32_MAX;
	sortRows(table.sorts[0]);

	// The selection stays with its player, though he may now be out of sight
	LVITEMW item = {.stateMask = LVIS_SELECTED | LVIS_FOCUSED};
	SendMessageW(table.list, LVM_SETITEMSTATE, (WPARAM)-1, (LPARAM)&item);
	for (size_t i = 0; playerId != UINT32_MAX && i < vector_length(table.rows); ++i) {
		if (table.rows[i] == playerId) {
			item.state = item.stateMask;
			SendMessageW(table.list, LVM_SETITEMSTATE, i, (LPARAM)&item);
			break;
		}
	}
	InvalidateRect(table.list, NULL, FALSE);
	InvalidateRect(table.header, NULL, FALSE);
}

// Drawing

/** @returns where the column is in the list, in pixels */
static RECT getColumnPlace(const Column column) {
	RECT place = {0};
	SendMessageW(table.header, HDM_GETITEMRECT, column, (LPARAM)&place);
	MapWindowPoints(table.header, table.list, (POINT *)&place, 2);
	return place;
}

static RECT getRowPlace(const int row) {
	RECT place = {.left = LVIR_BOUNDS};
	SendMessageW(table.list, LVM_GETITEMRECT, (WPARAM)row, (LPARAM)&place);
	return place;
}

static void drawCell(const Player *player, const Column column, const Box cell, const bool isSelected) {
	if (column == COLUMN_NATIONALITIES) {
		float x = cell.left + FLAG_LEFT;
		for (uint8_t i = 0; i < ARRAYSIZE(player->nationality); ++i) {
			const Nation *nation = entities_getNation(player->nationality[i]);
			if (nation != NULL && x < cell.right) {
				canvas_drawFlag(nation->code, x, cell.top + 10.f, FLAG_SIZE);
				x += FLAG_PITCH;
			}
		}
		return;
	}

	const Palette *palette = canvas_getPalette();
	if (column == COLUMN_FAVOURITE) {
		const float x = (cell.left + cell.right - STAR_SIZE) / 2.f;
		const float y = (cell.top + cell.bottom - STAR_SIZE) / 2.f;
		if (favourites_contains(player->uid)) {
			canvas_drawIcon(ICON_STAR, x, y, STAR_COLOUR);
		} else {
			canvas_strokeIcon(ICON_STAR, x, y, 1.f, isSelected ? 0xffffffff : palette->separator);
		}
		return;
	}
	if (column == COLUMN_STATUS) {
		const char *icons[BADGE_COUNT];
		const char *meanings[BADGE_COUNT];
		const uint8_t count = getBadges(player, icons, meanings);
		for (uint8_t i = 0; i < count; ++i) {
			const float left = cell.left + CELL_PADDING + BADGE_PITCH * (float)i;
			canvas_drawText(TEXT_NAME, icons[i], (Box){left, cell.top, left + 30.f, cell.bottom}, ALIGN_LEFT, palette->text);
		}
		return;
	}

	char text[CELL_LENGTH];
	formatCell(player, column, text);
	Colour colour = palette->text;
	if (isSelected) {
		colour = 0xffffffff;
	} else if (column == COLUMN_RATING) {
		colour = canvas_toColour(formatter_ratingColour(player->ratings[0].value));
	}
	const Box box = {cell.left + CELL_PADDING, cell.top, cell.right - CELL_PADDING, cell.bottom};
	canvas_drawText(TEXT_NAME, text, box, columns[column].align, colour);
}

static void drawRow(const int row, const Box box, const Box cells[COLUMN_COUNT]) {
	const Palette *palette = canvas_getPalette();
	const bool isSelected = SendMessageW(table.list, LVM_GETITEMSTATE, (WPARAM)row, LVIS_SELECTED) != 0;
	if (isSelected) {
		canvas_fillBox(box, 0.f, palette->link);
	} else if (row == table.hoveredRow) {
		canvas_fillBox(box, 0.f, palette->rowHover);
	} else if (row % 2 != 0) {
		canvas_fillBox(box, 0.f, palette->rowAlternate);
	}
	canvas_fillBox((Box){box.left, box.bottom - 1.f, box.right, box.bottom}, 0.f, palette->rowBorder);

	const Player *player = getPlayer(row);
	for (Column i = 0; player != NULL && i < COLUMN_COUNT; ++i) {
		if (cells[i].right > 0.f && cells[i].left < box.right) {
			drawCell(player, i, (Box){cells[i].left, box.top, cells[i].right, box.bottom - 1.f}, isSelected);
		}
	}
	const bool isFocused = SendMessageW(table.list, LVM_GETITEMSTATE, (WPARAM)row, LVIS_FOCUSED) != 0;
	if (isFocused && button_isFocusShown(table.list)) {
		canvas_strokeBox(box, 0.f, isSelected ? palette->text : palette->focus);
	}
}

static void paintList(HDC dc, const RECT *dirty) {
	RECT client;
	GetClientRect(table.list, &client);
	if (!canvas_begin(dc, &client, table.dpi, canvas_getPalette()->page)) {
		return;
	}
	const float scale = 96.f / (float)table.dpi;
	const float width = (float)client.right * scale;
	Box cells[COLUMN_COUNT];
	for (Column i = 0; i < COLUMN_COUNT; ++i) {
		const RECT place = getColumnPlace(i);
		cells[i] = (Box){.left = (float)place.left * scale, .right = (float)place.right * scale};
	}
	const int count = (int)vector_length(table.rows);
	for (int row = (int)SendMessageW(table.list, LVM_GETTOPINDEX, 0, 0); row < count; ++row) {
		const RECT place = getRowPlace(row);
		if (place.top >= dirty->bottom) {
			break;
		}
		if (place.bottom > dirty->top) {
			drawRow(row, (Box){0.f, (float)place.top * scale, width, (float)place.bottom * scale}, cells);
		}
	}
	canvas_end();
}

static void paintHeader(HDC dc) {
	RECT client;
	GetClientRect(table.header, &client);
	const Palette *palette = canvas_getPalette();
	if (!canvas_begin(dc, &client, table.dpi, palette->page)) {
		return;
	}
	const float scale = 96.f / (float)table.dpi;
	const float bottom = (float)client.bottom * scale;
	for (Column i = 0; i < COLUMN_COUNT; ++i) {
		RECT place;
		SendMessageW(table.header, HDM_GETITEMRECT, i, (LPARAM)&place);
		const float left = (float)place.left * scale + CELL_PADDING;
		const float right = (float)place.right * scale;
		canvas_drawText(
			TEXT_NAME,
			columns[i].title,
			(Box){left, 0.f, right - 2.f, bottom - 1.f},
			ALIGN_LEFT,
			palette->separator);
		const float iconLeft = left + canvas_measureText(TEXT_NAME, columns[i].title) + 10.f;
		if (columns[i].isSortable && iconLeft + 8.f <= right) {
			const bool isSorted = table.sorts[0].column == i;
			const IconId icon = isSorted && table.sorts[0].isDescending ? ICON_SORT_DESCENDING : ICON_SORT_ASCENDING;
			const Colour faint = (palette->separator & 0xffffff00) | 0x33;
			canvas_drawIcon(icon, iconLeft, 15.f, isSorted ? palette->separator : faint);
		}
	}
	canvas_fillBox((Box){0.f, bottom - 1.f, (float)client.right * scale, bottom}, 0.f, palette->cardBorder);
	canvas_end();
}

// Tooltips and the row under the mouse

static void showTip(const RECT place, const char *text) {
	if (EqualRect(&place, &table.tipPlace)) {
		return;
	}
	table.tipPlace = place;
	wchar_t wide[CELL_LENGTH];
	MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, ARRAYSIZE(wide));
	wide[ARRAYSIZE(wide) - 1] = L'\0';
	TOOLINFOW tool = {.cbSize = sizeof(tool), .hwnd = table.list, .rect = place, .lpszText = wide};
	SendMessageW(table.tooltip, TTM_POP, 0, 0);
	SendMessageW(table.tooltip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&tool);
	SendMessageW(table.tooltip, TTM_NEWTOOLRECTW, 0, (LPARAM)&tool);
}

/** Has the tooltip explain the flag or the picture that is under the mouse, if there is one. */
static void updateTip(const POINT mouse, const int row) {
	const Player *player = getPlayer(row);
	const float scale = (float)table.dpi / 96.f;
	const RECT star = getColumnPlace(COLUMN_FAVOURITE);
	const RECT flags = getColumnPlace(COLUMN_NATIONALITIES);
	const RECT status = getColumnPlace(COLUMN_STATUS);
	RECT place = getRowPlace(row);
	if (player != NULL && mouse.x >= star.left && mouse.x < star.right) {
		place.left = star.left;
		place.right = star.right;
		showTip(place, favourites_contains(player->uid) ? "Remove from favourites" : "Add to favourites");
		return;
	}
	if (player != NULL && mouse.x >= flags.left && mouse.x < flags.right) {
		int index = (int)floorf(((float)(mouse.x - flags.left) / scale - FLAG_LEFT) / FLAG_PITCH);
		place.left = flags.left + (int)lroundf((FLAG_LEFT + FLAG_PITCH * (float)index) * scale);
		place.right = place.left + (int)lroundf(FLAG_SIZE * scale);
		for (uint8_t i = 0; i < ARRAYSIZE(player->nationality) && index >= 0; ++i) {
			const Nation *nation = entities_getNation(player->nationality[i]);
			if (nation != NULL && index-- == 0) {
				showTip(place, nation->name);
				return;
			}
		}
	} else if (player != NULL && mouse.x >= status.left && mouse.x < status.right) {
		const char *icons[BADGE_COUNT];
		const char *meanings[BADGE_COUNT];
		const int index = (int)floorf(((float)(mouse.x - status.left) / scale - CELL_PADDING) / BADGE_PITCH);
		if (index >= 0 && index < getBadges(player, icons, meanings)) {
			place.left = status.left + (int)lroundf((CELL_PADDING + BADGE_PITCH * (float)index) * scale);
			place.right = place.left + (int)lroundf(BADGE_PITCH * scale);
			char text[CELL_LENGTH];
			if (meanings[index] == NULL) {
				snprintf(text, sizeof(text), "Injured: %s", injuryNames_get(player->injury.nameIndex));
			} else {
				snprintf(text, sizeof(text), "%s", meanings[index]);
			}
			showTip(place, text);
			return;
		}
	}
	showTip((RECT){0}, "");
}

static void redrawRow(const int row) {
	if (row >= 0) {
		const RECT place = getRowPlace(row);
		InvalidateRect(table.list, &place, FALSE);
	}
}

static void updateHover(void) {
	LVHITTESTINFO hit = {.iItem = -1};
	GetCursorPos(&hit.pt);
	const bool isOver = WindowFromPoint(hit.pt) == table.list;
	ScreenToClient(table.list, &hit.pt);
	const int row = isOver ? (int)SendMessageW(table.list, LVM_HITTEST, 0, (LPARAM)&hit) : -1;
	if (row != table.hoveredRow) {
		redrawRow(table.hoveredRow);
		redrawRow(row);
		table.hoveredRow = row;
	}
	updateTip(hit.pt, row);
}

static void toggleFavourite(const int row) {
	const Player *player = getPlayer(row);
	if (player == NULL) {
		return;
	}
	if (!favourites_toggle(player)) {
		ui_setCurrentStatus("Could not save the change to your favourites");
		return;
	}
	redrawRow(row);
	table.tipPlace = (RECT){.left = -1}; // its text has changed
	updateHover();
}

/** @returns the row whose star is at the point, or -1 */
static int getStarRow(const POINT point) {
	const RECT star = getColumnPlace(COLUMN_FAVOURITE);
	LVHITTESTINFO hit = {.pt = point};
	const int row = (int)SendMessageW(table.list, LVM_HITTEST, 0, (LPARAM)&hit);
	return point.x >= star.left && point.x < star.right ? row : -1;
}

// Messages

static LRESULT CALLBACK handleListMessage(
	HWND list,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	(void)id;
	(void)data;
	switch (message) {
		case WM_ERASEBKGND: return 1; // painting covers everything
		case WM_PAINT: {
			PAINTSTRUCT ps;
			HDC dc = BeginPaint(list, &ps);
			paintList(dc, &ps.rcPaint);
			EndPaint(list, &ps);
			return 0;
		}
		case WM_PRINTCLIENT: {
			RECT client;
			GetClientRect(list, &client);
			paintList((HDC)wParam, &client);
			return 0;
		}
		case WM_CHAR: return 0; // would look for a row by its text
		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK: {
			const int row = getStarRow((POINT){GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
			if (row >= 0) { // the row is neither selected nor opened
				SetFocus(list);
				toggleFavourite(row);
				return 0;
			}
			break;
		}
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN: {
			if (wParam == VK_SPACE && message == WM_KEYDOWN) {
				if (!(lParam & (1 << 30))) { // not when it's held down
					toggleFavourite((int)SendMessageW(list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED));
				}
				return 0;
			}
			const bool isForList = (wParam >= VK_PRIOR && wParam <= VK_DOWN); // with End, Home and the arrows
			if (!isForList && nativeWindow_handleKey(GetParent(list), wParam)) {
				return 0;
			}
			break;
		}
		case WM_MOUSEMOVE: {
			TRACKMOUSEEVENT track = {.cbSize = sizeof(track), .dwFlags = TME_LEAVE, .hwndTrack = list};
			TrackMouseEvent(&track);
			updateHover();
			break;
		}
		default: break;
	}

	const LRESULT result = DefSubclassProc(list, message, wParam, lParam);
	switch (message) {
		case WM_MOUSELEAVE:
		case WM_VSCROLL:
		case WM_HSCROLL:
		case WM_MOUSEWHEEL:
		case WM_MOUSEHWHEEL:
		case WM_KEYDOWN: updateHover(); break;
		case WM_SETFOCUS:
		case WM_KILLFOCUS:
		case WM_UPDATEUISTATE: InvalidateRect(list, NULL, FALSE); break;
		default: break;
	}
	return result;
}

static LRESULT CALLBACK handleHeaderMessage(
	HWND header,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	(void)id;
	(void)data;
	switch (message) {
		case WM_ERASEBKGND: return 1;
		case WM_PAINT: {
			PAINTSTRUCT ps;
			paintHeader(BeginPaint(header, &ps));
			EndPaint(header, &ps);
			return 0;
		}
		case WM_PRINTCLIENT: paintHeader((HDC)wParam); return 0;
		case HDM_LAYOUT: {
			const LRESULT result = DefSubclassProc(header, message, wParam, lParam);
			const HDLAYOUT *layout = (const HDLAYOUT *)lParam;
			const int height = nativeWindow_toPixels(table.window, HEADER_HEIGHT);
			layout->prc->top = height;
			layout->pwpos->cy = height;
			return result;
		}
		case HDM_SETITEMW: { // from resizing a column, which moves the ones after it
			const LRESULT result = DefSubclassProc(header, message, wParam, lParam);
			InvalidateRect(header, NULL, FALSE);
			InvalidateRect(table.list, NULL, FALSE);
			return result;
		}
		default: return DefSubclassProc(header, message, wParam, lParam);
	}
}

bool playerTable_handleNotify(const NMHDR *notification, LRESULT *result) {
	if (notification->hwndFrom != table.list || table.list == NULL) {
		return false;
	}
	switch (notification->code) {
		case LVN_GETDISPINFOW: { // for screen readers, and for fitting a column to its text
			const LVITEMW *item = &((const NMLVDISPINFOW *)notification)->item;
			const Player *player = getPlayer(item->iItem);
			if (item->mask & LVIF_TEXT && item->cchTextMax > 0) {
				char text[CELL_LENGTH] = "";
				if (player != NULL) {
					formatCell(player, (Column)item->iSubItem, text);
				}
				if (MultiByteToWideChar(CP_UTF8, 0, text, -1, item->pszText, item->cchTextMax) == 0) {
					item->pszText[item->cchTextMax - 1] = L'\0';
				}
			}
			break;
		}
		case LVN_ODFINDITEMW: *result = -1; break;
		case LVN_COLUMNCLICK: {
			const Column column = (Column)((const NMLISTVIEW *)notification)->iSubItem;
			if (columns[column].isSortable) {
				sortBy(column);
			}
			break;
		}
		case LVN_ITEMACTIVATE: {
			const Player *player = getPlayer(((const NMITEMACTIVATE *)notification)->iItem);
			if (player != NULL) {
				ui_createPlayerInfoWindow(player);
			}
			break;
		}
		default: return false;
	}
	return true;
}

// Set-up

/** Sizes the columns and rows for the window's scale. */
static void applyScale(void) {
	const UINT previous = table.dpi;
	table.dpi = table.window->dpi;
	for (Column i = 0; i < COLUMN_COUNT; ++i) {
		const LRESULT width = SendMessageW(table.list, LVM_GETCOLUMNWIDTH, i, 0);
		SendMessageW(table.list, LVM_SETCOLUMNWIDTH, i, MulDiv((int)width, (int)table.dpi, (int)previous));
	}
	// Rows are a pixel taller than their picture, so an empty one sets their height
	HIMAGELIST image = ImageList_Create(1, nativeWindow_toPixels(table.window, ROW_HEIGHT) - 1, ILC_COLOR, 1, 0);
	HIMAGELIST old = (HIMAGELIST)SendMessageW(table.list, LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM)image);
	if (old != NULL) {
		ImageList_Destroy(old);
	}
}

void playerTable_create(const NativeWindow *window, const WORD id) {
	const INITCOMMONCONTROLSEX controls = {.dwSize = sizeof(controls), .dwICC = ICC_LISTVIEW_CLASSES};
	InitCommonControlsEx(&controls);
	table.window = window;
	table.dpi = 96;
	table.list = CreateWindowW(
		WC_LISTVIEWW,
		L"Players",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPCHILDREN | LVS_REPORT | LVS_OWNERDATA | LVS_SINGLESEL |
			LVS_SHOWSELALWAYS,
		0,
		0,
		0,
		0,
		window->handle,
		(HMENU)(UINT_PTR)id,
		GetModuleHandleW(NULL),
		NULL);
	table.header = (HWND)SendMessageW(table.list, LVM_GETHEADER, 0, 0);
	SendMessageW(table.list, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT);
	SendMessageW(table.list, LVM_SETTOOLTIPS, 0, 0); // its own, for text that doesn't fit
	SetWindowSubclass(table.list, handleListMessage, 0, 0);
	SetWindowSubclass(table.header, handleHeaderMessage, 0, 0);
	for (Column i = 0; i < COLUMN_COUNT; ++i) {
		wchar_t title[32];
		MultiByteToWideChar(CP_UTF8, 0, columns[i].title, -1, title, ARRAYSIZE(title));
		const LVCOLUMNW column = {.mask = LVCF_TEXT | LVCF_WIDTH, .cx = (int)columns[i].width, .pszText = title};
		SendMessageW(table.list, LVM_INSERTCOLUMNW, i, (LPARAM)&column);
	}
	applyScale();

	Tips tips;
	tips_create(&tips, window);
	table.tooltip = tips.tooltip;
	wchar_t empty[] = L"";
	TOOLINFOW tool = {.cbSize = sizeof(tool), .uFlags = TTF_SUBCLASS, .hwnd = table.list, .lpszText = empty};
	SendMessageW(table.tooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool);

	table.sorts[0] = (Sort){COLUMN_RATING, true};
	table.sortCount = 1;
	gameContext.searchResults = sharedPointer_new(NULL);
	playerTable_refresh();
}

void playerTable_destroy(void) {
	vector_free(table.rows);
	memset(&table, 0, sizeof(table));
	table.hoveredRow = -1;
}

void playerTable_place(const Box box) {
	if (table.dpi != table.window->dpi) {
		applyScale();
	}
	nativeWindow_placeControl(table.window, table.list, box);
}

void playerTable_refresh(void) {
	nativeWindow_applyScrollBarTheme(table.list);
}

void playerTable_clear(void) {
	if (vector_length(gameContext.searchResults->data) > 0) {
		sharedPointer_unref(gameContext.searchResults);
		gameContext.searchResults = sharedPointer_new(NULL);
	}
	playerTable_populate();
}

void playerTable_populate(void) {
	if (table.list == NULL) { // the window has closed, but a cache run has only just finished
		return;
	}
#ifdef DEBUG
	const int64_t timeStart = platform_getMicroseconds();
#endif

	const uint32_t *playerIds = gameContext.searchResults->data;
	const size_t playerCount = vector_length(playerIds);
	vector_free(table.rows);
	vector_reserve(table.rows, playerCount);
	for (size_t i = 0; i < playerCount; ++i) {
		// Defensive: results taken before a cache swap can outrun the current buffer.
		if (playerIds[i] < gameContext.playerCount) {
			vector_push(table.rows, playerIds[i]);
		}
	}
	// Each sort keeps the order of the one before it among equals
	for (uint8_t i = table.sortCount; i > 0; --i) {
		sortRows(table.sorts[i - 1]);
	}

	LVITEMW item = {.stateMask = LVIS_SELECTED | LVIS_FOCUSED};
	SendMessageW(table.list, LVM_SETITEMSTATE, (WPARAM)-1, (LPARAM)&item);
	SendMessageW(table.list, LVM_SETITEMCOUNT, vector_length(table.rows), 0);
	SendMessageW(table.list, LVM_ENSUREVISIBLE, 0, FALSE); // back to the top
	InvalidateRect(table.list, NULL, FALSE);
	playerSearch_showResults();

	LOG_DEBUG("Rendered %zu players in %" PRId64 " microseconds", playerCount, platform_getMicroseconds() - timeStart);
}
