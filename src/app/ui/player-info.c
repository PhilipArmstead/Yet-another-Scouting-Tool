// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/entities.h"
#include "app/helpers/formatter.h"
#include "app/helpers/icons.h"
#include "app/helpers/ratings.h"
#include "app/maths.h"
#include "app/player.h"
#include "app/ui.h"
#include "app/ui/canvas.h"
#include "app/ui/native-window.h"
#include "app/ui/tips.h"
#include "core/logger.h"

#include <commctrl.h>
#include <stdio.h>
#include <windows.h>
#include <windowsx.h>


#define PADDING 24.f
#define MIN_CONTENT_WIDTH 498.f
#define COLUMN_COUNT 3
#define COLUMN_GAP 24.f
#define NAME_HEIGHT 36.f
#define FLAG_SIZE 16.f
#define PILL_HEIGHT 24.f
#define PANEL_HEIGHT 82.f
#define HEADING_HEIGHT 14.f
#define ROW_HEIGHT 23.f
#define ROLE_VALUE_GAP 12.f
#define ROLE_HEIGHT 28.f

typedef struct {
	const char *name;
	uint8_t attribute;
} AttributeRow;

static const AttributeRow hiddenRows[] = {
	{"Adaptability", ATTR_ADA},
	{"Ambition", ATTR_AMB},
	{"Consistency", ATTR_CON},
	{"Controversy", ATTR_CNY},
	{"Dirtiness", ATTR_DIR},
	{"Important Matches", ATTR_IMP},
	{"Loyalty", ATTR_LOY},
	{"Pressure", ATTR_PRE},
	{"Professionalism", ATTR_PRO},
	{"Sportsmanship", ATTR_SPO},
	{"Temperament", ATTR_TEM},
	{"Versatility", ATTR_VER},
};

static const AttributeRow technicalRows[] = {
	{"Corners", ATTR_COR},
	{"Crossing", ATTR_CRO},
	{"Dribbling", ATTR_DRI},
	{"Finishing", ATTR_FIN},
	{"First Touch", ATTR_FIR},
	{"Free Kicks", ATTR_FRE},
	{"Heading", ATTR_HEA},
	{"Long Shots", ATTR_LON},
	{"Long Throws", ATTR_LTH},
	{"Marking", ATTR_MAR},
	{"Passing", ATTR_PAS},
	{"Penalty Taking", ATTR_PEN},
	{"Tackling", ATTR_TCK},
	{"Technique", ATTR_TEC},
};

static const AttributeRow goalkeeperRows[] = {
	{"Aerial Reach", ATTR_AER},
	{"Command of Area", ATTR_CMD},
	{"Communication", ATTR_COM},
	{"Eccentricity", ATTR_ECC},
	{"First Touch", ATTR_FIR},
	{"Handling", ATTR_HAN},
	{"Kicking", ATTR_KIC},
	{"One on Ones", ATTR_ONE},
	{"Passing", ATTR_PAS},
	{"Tendency to punch", ATTR_TTP},
	{"Reflexes", ATTR_REF},
	{"Tendency to Rush Out", ATTR_TRO},
	{"Throwing", ATTR_THR},
};

static const AttributeRow mentalRows[] = {
	{"Aggression", ATTR_AGG},
	{"Anticipation", ATTR_ANT},
	{"Bravery", ATTR_BRA},
	{"Composure", ATTR_CMP},
	{"Concentration", ATTR_CNT},
	{"Decisions", ATTR_DEC},
	{"Determination", ATTR_DET},
	{"Flair", ATTR_FLA},
	{"Leadership", ATTR_LDR},
	{"Off the Ball", ATTR_OTB},
	{"Positioning", ATTR_POS},
	{"Teamwork", ATTR_TEA},
	{"Vision", ATTR_VIS},
	{"Work Rate", ATTR_WOR},
};

static const AttributeRow physicalRows[] = {
	{"Acceleration", ATTR_ACC},
	{"Agility", ATTR_AGI},
	{"Balance", ATTR_BAL},
	{"Injury Proneness", ATTR_INJ},
	{"Jumping Reach", ATTR_JUM},
	{"Natural Fitness", ATTR_NAT},
	{"Pace", ATTR_PAC},
	{"Stamina", ATTR_STA},
	{"Strength", ATTR_STR},
};

static const char *const roleNames[ROLE_COUNT] = {
	[ROLE_SWEEPER_KEEPER] = "Sweeper Keeper (defend)",
	[ROLE_FULL_BACK] = "Full-Back (attack)",
	[ROLE_BALL_PLAYING_DEFENDER] = "Ball Playing Defender (defend)",
	[ROLE_DEFENSIVE_MIDFIELDER] = "Defensive Midfielder (support)",
	[ROLE_ATTACKING_MIDFIELDER] = "Attacking Midfielder (attack)",
	[ROLE_INSIDE_FORWARD] = "Inside Forward (attack)",
	[ROLE_ADVANCED_FORWARD] = "Advanced Forward",
};

/** Owned by the window: created with it, and freed when it is destroyed. */
typedef struct {
	NativeWindow window;
	PlayerSnapshot *snapshot;
	HWND nameEdit; // read-only, so that the name can be selected and copied
	HFONT nameFont;
	Tips tips;
	Role selectedRole; // ROLE_COUNT until one is clicked, for the best
	Box firstRole;		 // where the last draw put it
} PlayerInfo;

static void getName(const Player *player, char *out, const size_t size) {
	if (player->commonName[0] == '\0') {
		snprintf(out, size, "%s %s", player->forename, player->surname);
	} else {
		snprintf(out, size, "%s", player->commonName);
	}
}

static const char *getClubName(const Player *player) {
	if (player->clubIndex == -1) {
		return "Free agent";
	}
	const Club *club = entities_getClub(player->clubIndex);
	return club != NULL ? club->name : "";
}

/** Draws text from `x` on and returns where it ends. */
static float drawRun(const TextStyle style, const char *text, const float x, const float y, const Colour colour) {
	const float right = x + canvas_measureText(style, text);
	canvas_drawText(style, text, (Box){x, y, right, y + 20.f}, ALIGN_LEFT, colour);
	return right;
}

static float drawPill(
	const char *text,
	const float right,
	const float y,
	const Colour fill,
	const Colour border,
	const Colour colour) {
	const Box box = {right - canvas_measureText(TEXT_BODY_STRONG, text) - 18.f, y, right, y + PILL_HEIGHT};
	canvas_fillBox(box, PILL_HEIGHT * .5f, fill);
	canvas_strokeBox(box, PILL_HEIGHT * .5f, border);
	canvas_drawText(TEXT_BODY_STRONG, text, box, ALIGN_CENTRE, colour);
	return box.bottom + 4.f;
}

#define FAST_LEARNER_TEXT "🧠 Fast Learner"
#define HOT_PROSPECT_TEXT "🔥 Hot Prospect"

/** @returns how wide the name, flags and vitals are */
static float drawHeader(PlayerInfo *info, const Player *player, const float right) {
	const Palette *palette = canvas_getPalette();
	const float top = PADDING;

	// The name itself is an EDIT
	char name[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
	getName(player, name, sizeof(name));
	float x = PADDING + canvas_measureText(TEXT_TITLE, name) + 12.f;
	for (uint8_t i = 0; i < 4 && player->nationality[i] != 0xFF; ++i) {
		const Nation *nation = entities_getNation(player->nationality[i]);
		if (nation == NULL) {
			continue;
		}
		const float y = top + 12.f;
		canvas_drawFlag(nation->code, x, y, FLAG_SIZE);
		tips_add(&info->tips, (Box){x, y, x + FLAG_SIZE, y + FLAG_SIZE}, "%s", nation->name);
		x += FLAG_SIZE + 4.f;
	}
	const float nameRight = x;

	char vitals[3][16];
	snprintf(vitals[0], sizeof(vitals[0]), "%d yrs", player->age);
	snprintf(vitals[1], sizeof(vitals[1]), "%d cm", player->height);
	snprintf(vitals[2], sizeof(vitals[2]), "%d kg", player->weight);
	const float vitalsTop = top + NAME_HEIGHT + 4.f;
	x = drawRun(TEXT_HEADING, getClubName(player), PADDING, vitalsTop, palette->text);
	for (uint8_t i = 0; i < 3; ++i) {
		x = drawRun(TEXT_BODY, "•", x + 6.f, vitalsTop, palette->separator);
		x = drawRun(TEXT_VITAL, vitals[i], x + 6.f, vitalsTop, palette->text);
	}

	float y = top;
	if (player->canDevelopQuickly) {
		y = drawPill(
			FAST_LEARNER_TEXT,
			right,
			y,
			palette->learnerFill,
			palette->learnerBorder,
			palette->learnerText);
	}
	if (player->isHotProspect) {
		drawPill(
			HOT_PROSPECT_TEXT,
			right,
			y,
			palette->prospectFill,
			palette->prospectBorder,
			palette->prospectText);
	}

	return fmaxf(nameRight, x) - PADDING;
}

/** @param inverted - for metrics like fatigue, where 0 is the healthy end of the scale */
static void drawPercentage(
	const char *name,
	const float basisPoints,
	const bool inverted,
	const float right,
	const float y) {
	const float percentage = fminf(fabsf(basisPoints / 100.f), 100.f);
	const uint8_t quality = (uint8_t)(percentage * 1.2f);
	char value[8];
	snprintf(value, sizeof(value), "%.0f%%", (double)percentage);
	canvas_drawText(
		TEXT_BODY,
		name,
		(Box){right - 110.f, y, right - 40.f, y + 17.f},
		ALIGN_RIGHT,
		canvas_getPalette()->label);
	canvas_drawText(
		TEXT_CAPTION,
		value,
		(Box){right - 40.f, y, right, y + 17.f},
		ALIGN_RIGHT,
		canvas_toColour(formatter_qualityColour(inverted ? 120 - quality : quality)));
}

static void drawQualityIcon(
	PlayerInfo *info,
	const IconId id,
	const uint8_t quality,
	const float x,
	const float y,
	const char *name,
	const uint8_t value) {
	const IconShape shape = icons_getShape(id);
	canvas_drawIcon(id, x, y, canvas_toColour(formatter_qualityColour(quality)));
	tips_add(&info->tips, (Box){x, y, x + shape.width, y + shape.height}, "%s: %d", name, value);
}

static void drawPanel(PlayerInfo *info, const Player *player, const float right, const float y) {
	const Palette *palette = canvas_getPalette();
	canvas_fillBox((Box){PADDING, y, right, y + PANEL_HEIGHT}, 8.f, palette->panel);

	static const char *const headings[] = {"CA", "PA", "Footedness", "Morale"};
	const float left = PADDING + 18.f;
	const float columnWidth = (right - 18.f - 110.f - 12.f - left) / 4.f;
	for (uint8_t i = 0; i < 4; ++i) {
		const Box box = {left + columnWidth * i, y + 14.f, left + columnWidth * (i + 1), y + 30.f};
		canvas_drawText(TEXT_CAPTION, headings[i], box, ALIGN_CENTRE, palette->text);
	}

	char ability[4];
	snprintf(ability, sizeof(ability), "%d", player->ca);
	const Box ca = {left, y + 30.f, left + columnWidth, y + 70.f};
	canvas_drawText(TEXT_FIGURE, ability, ca, ALIGN_CENTRE, palette->currentAbility);
	snprintf(ability, sizeof(ability), "%d", player->pa);
	const Box pa = {ca.right, ca.top, ca.right + columnWidth, ca.bottom};
	canvas_drawText(TEXT_FIGURE, ability, pa, ALIGN_CENTRE, palette->potentialAbility);

	const float iconTop = y + 34.f;
	const float shoeGap = 4.f;
	const float shoeWidth = icons_getShape(ICON_SHOE_LEFT).width;
	const float feetCentre = left + columnWidth * 2.5f;
	const uint8_t leftFoot = player->attributes[ATTR_LEF];
	const uint8_t rightFoot = player->attributes[ATTR_RIG];
	drawQualityIcon(
		info,
		ICON_SHOE_LEFT,
		icons_footQuantise(leftFoot),
		feetCentre - shoeWidth - shoeGap * .5f,
		iconTop,
		"Left foot",
		leftFoot / 5);
	drawQualityIcon(
		info,
		ICON_SHOE_RIGHT,
		icons_footQuantise(rightFoot),
		feetCentre + shoeGap * .5f,
		iconTop,
		"Right foot",
		rightFoot / 5);
	drawQualityIcon(
		info,
		ICON_FACE,
		icons_moraleQuantise(player->morale),
		left + columnWidth * 3.5f - icons_getShape(ICON_FACE).width * .5f,
		iconTop,
		"Morale",
		player->morale);

	drawPercentage("Condition:", player->condition, false, right - 18.f, y + 16.f);
	drawPercentage("Sharpness:", player->sharpness, false, right - 18.f, y + 33.f);
	drawPercentage("Fatigue:", player->fatigue, true, right - 18.f, y + 50.f);
}

/** @returns the y below the heading's rule, where its rows start */
static float drawSectionHeading(const char *name, const float left, const float right, const float y) {
	const Palette *palette = canvas_getPalette();
	canvas_drawText(TEXT_CAPTION, name, (Box){left, y, right, y + HEADING_HEIGHT}, ALIGN_LEFT, palette->text);
	const float ruleTop = y + HEADING_HEIGHT + 6.f;
	canvas_fillBox((Box){left, ruleTop, right, ruleTop + 2.f}, 0.f, palette->rule);
	return ruleTop + 14.f;
}

/** The attributes are highlighted by how much they matter in the selected role. */
typedef struct {
	float weights[ATTRIBUTE_COUNT];
	float max;
} Highlights;

static void drawAttribute(
	const Player *player,
	const Highlights *highlights,
	const AttributeRow *row,
	const float left,
	const float right,
	const float y) {
	const Palette *palette = canvas_getPalette();
	const Box box = {left, y, right, y + ROW_HEIGHT};
	const float weight = highlights->weights[row->attribute];
	if (weight > highlights->max * .5f) {
		canvas_fillBox(box, 0.f, palette->attributeHigh);
	} else if (weight > highlights->max * .15f) {
		canvas_fillBox(box, 0.f, palette->attributeMid);
	}

	char value[4];
	snprintf(value, sizeof(value), "%d", convertTo20Scale(player->attributes[row->attribute]));
	const Box inner = {left + 4.f, y, right - 4.f, y + ROW_HEIGHT};
	canvas_drawText(TEXT_BODY, row->name, inner, ALIGN_LEFT, palette->attribute);
	canvas_drawText(TEXT_BODY_STRONG, value, inner, ALIGN_RIGHT, palette->attribute);
}

static float drawAttributeColumn(
	const Player *player,
	const Highlights *highlights,
	const char *name,
	const AttributeRow *rows,
	const uint8_t count,
	const float left,
	const float right,
	const float top) {
	float y = drawSectionHeading(name, left, right, top);
	for (uint8_t i = 0; i < count; ++i) {
		drawAttribute(player, highlights, &rows[i], left + 2.f, right - 2.f, y);
		y += ROW_HEIGHT + 4.f;
	}
	return y;
}

/** @returns the index in the player's ratings of the selected role, or of the best if they can't play that */
static uint8_t getSelectedRating(const PlayerInfo *info) {
	const Rating *ratings = info->snapshot->players[0].ratings;
	for (uint8_t i = 0; i < ROLE_COUNT && ratings[i].value != CANNOT_PLAY_ROLE; ++i) {
		if (ratings[i].role == info->selectedRole) {
			return i;
		}
	}
	return 0;
}

static float drawRoles(PlayerInfo *info, const Player *player, const float left, const float right, const float top) {
	const Palette *palette = canvas_getPalette();
	float y = drawSectionHeading("TOP ROLES", left, right, top) - 4.f;
	info->firstRole = (Box){left - 4.f, y - 4.f, right + 4.f, y - 4.f + ROLE_HEIGHT};
	const uint8_t selected = getSelectedRating(info);
	for (uint8_t i = 0; i < ROLE_COUNT && player->ratings[i].value != CANNOT_PLAY_ROLE; ++i) {
		char value[FORMATTER_RATING_PLAIN_SIZE];
		formatter_formatRatingPlain(player->ratings[i].value, value);
		const Box box = {left, y, right, y + 20.f};
		if (i == selected) {
			canvas_fillBox((Box){left - 4.f, y - 2.f, right + 4.f, y + 22.f}, 0.f, palette->roleSelected);
		}
		canvas_drawText(TEXT_HEADING, roleNames[player->ratings[i].role], box, ALIGN_LEFT, palette->text);
		canvas_drawText(TEXT_HEADING, value, box, ALIGN_RIGHT, palette->role);
		tips_add(
			&info->tips,
			box,
			"Expected change in the team's goal difference per match, against a player with 10 in every attribute");
		y += ROLE_HEIGHT;
	}
	return y;
}

/** The three columns are as wide as each other, so the longest role name sets the width of them all. */
static float measureColumn(const Player *player) {
	float width = (MIN_CONTENT_WIDTH - COLUMN_GAP * (COLUMN_COUNT - 1)) / COLUMN_COUNT;
	for (uint8_t i = 0; i < ROLE_COUNT && player->ratings[i].value != CANNOT_PLAY_ROLE; ++i) {
		char value[FORMATTER_RATING_PLAIN_SIZE];
		formatter_formatRatingPlain(player->ratings[i].value, value);
		width = fmaxf(
			width,
			canvas_measureText(TEXT_HEADING, roleNames[player->ratings[i].role]) + ROLE_VALUE_GAP +
				canvas_measureText(TEXT_HEADING, value));
	}
	return width;
}

/** Draws everything but the name, and records where the tooltips go. */
static void draw(NativeWindow *window, const float width) {
	PlayerInfo *info = (PlayerInfo *)window;
	const Player *player = &info->snapshot->players[0];
	const float right = width - PADDING;
	info->tips.count = 0;

	const float headerWidth = drawHeader(info, player, right);
	const float pillWidth = fmaxf(
		player->canDevelopQuickly ? canvas_measureText(TEXT_BODY_STRONG, FAST_LEARNER_TEXT) + 18.f : 0.f,
		player->isHotProspect ? canvas_measureText(TEXT_BODY_STRONG, HOT_PROSPECT_TEXT) + 18.f : 0.f);
	const float columnsWidth = measureColumn(player) * COLUMN_COUNT + COLUMN_GAP * (COLUMN_COUNT - 1);
	window->contentWidth = fmaxf(columnsWidth, headerWidth + 16.f + pillWidth) + PADDING * 2.f;

	float y = PADDING + NAME_HEIGHT + 4.f + 20.f + 14.f;
	drawPanel(info, player, right, y);
	y += PANEL_HEIGHT + 17.f;

	Highlights highlights = {0};
	const Rating *selected = &player->ratings[getSelectedRating(info)];
	if (selected->value != CANNOT_PLAY_ROLE) {
		for (uint8_t i = 0; i < ATTRIBUTE_COUNT; ++i) {
			highlights.weights[i] = getRoleWeight(selected->role, i);
			highlights.max = fmaxf(highlights.max, highlights.weights[i]);
		}
	}

	y = drawSectionHeading("HIDDEN", PADDING, right, y);
	const float hiddenWidth = (right - PADDING) / 3.f;
	for (size_t i = 0; i < ARRAYSIZE(hiddenRows); ++i) {
		const float left = PADDING + hiddenWidth * (float)(i % 3);
		drawAttribute(player, &highlights, &hiddenRows[i], left + 3.f, left + hiddenWidth - 3.f, y);
		if (i % 3 == 2) {
			y += ROW_HEIGHT + 6.f;
		}
	}
	y += 14.f;

	const float columnWidth = (right - PADDING - COLUMN_GAP * (COLUMN_COUNT - 1)) / COLUMN_COUNT;
	const bool isGoalkeeper = player->positions[0] >= 12;
	float left = PADDING;
	const float firstBottom = drawAttributeColumn(
		player,
		&highlights,
		isGoalkeeper ? "GOALKEEPER" : "TECHNICAL",
		isGoalkeeper ? goalkeeperRows : technicalRows,
		isGoalkeeper ? ARRAYSIZE(goalkeeperRows) : ARRAYSIZE(technicalRows),
		left,
		left + columnWidth,
		y);
	left += columnWidth + COLUMN_GAP;
	const float secondBottom = drawAttributeColumn(
		player,
		&highlights,
		"MENTAL",
		mentalRows,
		ARRAYSIZE(mentalRows),
		left,
		left + columnWidth,
		y);
	left += columnWidth + COLUMN_GAP;
	const float physicalBottom = drawAttributeColumn(
		player,
		&highlights,
		"PHYSICAL",
		physicalRows,
		ARRAYSIZE(physicalRows),
		left,
		left + columnWidth,
		y);
	const float thirdBottom = drawRoles(info, player, left, left + columnWidth, physicalBottom + 14.f);

	window->contentHeight = fmaxf(fmaxf(firstBottom, secondBottom), thirdBottom) + PADDING - 4.f;
}

static void arrange(NativeWindow *window) {
	const PlayerInfo *info = (const PlayerInfo *)window;
	char name[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
	getName(&info->snapshot->players[0], name, sizeof(name));
	MoveWindow(
		info->nameEdit,
		nativeWindow_toPixels(window, PADDING),
		nativeWindow_toPixels(window, PADDING - window->scroll),
		nativeWindow_toPixels(window, canvas_measureText(TEXT_TITLE, name) + 8.f),
		nativeWindow_toPixels(window, NAME_HEIGHT),
		TRUE);
	tips_place(&info->tips, window);
}

static void applyFont(PlayerInfo *info) {
	HFONT previous = info->nameFont;
	info->nameFont = nativeWindow_createFont(&info->window, TITLE_FONT_FAMILY, TITLE_FONT_SIZE, FW_BLACK);
	SendMessageW(info->nameEdit, WM_SETFONT, (WPARAM)info->nameFont, FALSE);
	SendMessageW(info->nameEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
	if (previous != NULL) {
		DeleteObject(previous);
	}
}

static void selectRole(PlayerInfo *info, const int x, const int y) {
	const NativeWindow *window = &info->window;
	const Rating *ratings = info->snapshot->players[0].ratings;
	const float left = nativeWindow_toDips(window, x);
	const float top = nativeWindow_toDips(window, y) + window->scroll;
	Box box = info->firstRole;
	for (uint8_t i = 0; i < ROLE_COUNT && ratings[i].value != CANNOT_PLAY_ROLE; ++i) {
		if (left >= box.left && left < box.right && top >= box.top && top < box.bottom) {
			info->selectedRole = ratings[i].role;
			InvalidateRect(window->handle, NULL, FALSE);
			return;
		}
		box.top += ROLE_HEIGHT;
		box.bottom += ROLE_HEIGHT;
	}
}

static bool handleMessage(
	NativeWindow *window,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	LRESULT *result) {
	switch (message) {
		case WM_CTLCOLORSTATIC: { // the name; read-only edits count as static
			const Palette *palette = canvas_getPalette();
			*result = nativeWindow_colourEdit((HDC)wParam, palette->title, palette->card);
			return true;
		}
		case WM_LBUTTONDOWN:
			selectRole((PlayerInfo *)window, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
			return false; // the window still has to take the focus
		case WM_DPICHANGED:
			window->dpi = LOWORD(wParam);
			applyFont((PlayerInfo *)window);
			return false; // the window still has to be resized
		default: return false;
	}
}

static LRESULT CALLBACK handleNameMessage(
	HWND edit,
	const UINT message,
	const WPARAM wParam,
	const LPARAM lParam,
	const UINT_PTR id,
	const DWORD_PTR data) {
	(void)id;
	(void)data;
	if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
		// Home and End move around the name
		const bool isForName = wParam == VK_HOME || wParam == VK_END;
		if (!isForName && nativeWindow_handleKey(GetParent(edit), wParam)) {
			return 0;
		}
	}
	return DefSubclassProc(edit, message, wParam, lParam);
}

static void destroy(NativeWindow *window) {
	PlayerInfo *info = (PlayerInfo *)window;
	if (info->nameFont != NULL) {
		DeleteObject(info->nameFont);
	}
	playerSnapshot_free(info->snapshot);
	free(info);
}

static const NativeWindowType playerInfoType = {
	.draw = draw,
	.arrange = arrange,
	.handleMessage = handleMessage,
	.destroy = destroy,
};

static void updateName(const PlayerInfo *info) {
	char name[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
	getName(&info->snapshot->players[0], name, sizeof(name));
	wchar_t wideName[ARRAYSIZE(name)];
	wchar_t shownName[ARRAYSIZE(name)];
	MultiByteToWideChar(CP_UTF8, 0, name, -1, wideName, ARRAYSIZE(wideName));
	GetWindowTextW(info->nameEdit, shownName, ARRAYSIZE(shownName));
	if (wcscmp(wideName, shownName) != 0) { // setting it drops the user's selection
		SetWindowTextW(info->nameEdit, wideName);
	}
}

/**
 * The window outlives whatever it was opened from — a row pointing into gameContext.players, or a
 * stack temporary from the "show current player" lookup — so it keeps its own copy, which the cache
 * re-matches to the live player by uid on every publish.
 */
void ui_createPlayerInfoWindow(const Player *player) {
	if (player == NULL) {
		return;
	}

	PlayerInfo *info = calloc(1, sizeof(PlayerInfo));
	if (info == NULL) {
		LOG_ERROR("Failed to allocate a player info window");
		return;
	}
	info->selectedRole = ROLE_COUNT;
	info->snapshot = playerSnapshot_createOne(player);
	if (info->snapshot == NULL || !nativeWindow_create(&info->window, &playerInfoType)) {
		destroy(&info->window);
		return;
	}

	info->nameEdit = CreateWindowW(
		L"EDIT",
		L"",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_READONLY | ES_AUTOHSCROLL,
		0,
		0,
		0,
		0,
		info->window.handle,
		NULL,
		GetModuleHandleW(NULL),
		NULL);
	SetWindowSubclass(info->nameEdit, handleNameMessage, 0, 0);
	tips_create(&info->tips, &info->window);
	applyFont(info);
	updateName(info);
	nativeWindow_open(&info->window, WINDOW_PLAYER_INFO);
}

void ui_rebindPlayerInfoWindow(const WindowContext context, const PlayerLookup *lookup) {
	const PlayerInfo *info = context.data;
	playerSnapshot_refresh(info->snapshot, lookup);
	ui_renderPlayerInfoWindow(context);
}

void ui_renderPlayerInfoWindow(const WindowContext context) {
	updateName(context.data);
	nativeWindow_refresh(context.data);
}
