// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/entities.h"
#include "app/helpers/formatter.h"
#include "app/helpers/icons.h"
#include "app/helpers/ratings.h"
#include "app/helpers/vector.h"
#include "app/maths.h"
#include "app/player.h"
#include "app/ui.h"
#include "app/ui/canvas.h"
#include "core/logger.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <windows.h>


#define WINDOW_CLASS L"YastPlayerInfo"
#define WINDOW_STYLE (WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VSCROLL)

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
#define LINE_SCROLL 40.f
#define MAX_TIPS (4 + 3 + ROLE_COUNT)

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

typedef struct {
	Box box;
	char text[112];
} Tip;

/** Owned by the window: created with it, and freed when it is destroyed. */
typedef struct {
	PlayerSnapshot *snapshot;
	HWND window;
	HWND nameEdit; // read-only, so that the name can be selected and copied
	HWND tooltip;
	HFONT nameFont;
	UINT dpi;
	Tip tips[MAX_TIPS];
	uint8_t tipCount;
	float contentWidth;	 // the narrowest the content fits in, without the padding
	float contentHeight; // with the padding
	float scroll;
} PlayerInfo;

static int toPixels(const PlayerInfo *info, const float dips) {
	return (int)lroundf(dips * (float)info->dpi / 96.f);
}

static float toDips(const PlayerInfo *info, const int pixels) {
	return (float)pixels * 96.f / (float)info->dpi;
}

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

__attribute__((format(printf, 3, 4))) static void addTip(PlayerInfo *info, const Box box, const char *format, ...) {
	if (info->tipCount == MAX_TIPS) {
		return;
	}
	Tip *tip = &info->tips[info->tipCount++];
	tip->box = box;
	va_list args;
	va_start(args, format);
	vsnprintf(tip->text, sizeof(tip->text), format, args);
	va_end(args);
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
		addTip(info, (Box){x, y, x + FLAG_SIZE, y + FLAG_SIZE}, "%s", nation->name);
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
	addTip(info, (Box){x, y, x + shape.width, y + shape.height}, "%s: %d", name, value);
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

/** The attributes are highlighted by how much they matter in the player's best role. */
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

static float drawRoles(PlayerInfo *info, const Player *player, const float left, const float right, const float top) {
	const Palette *palette = canvas_getPalette();
	float y = drawSectionHeading("TOP ROLES", left, right, top) - 4.f;
	for (uint8_t i = 0; i < ROLE_COUNT && player->ratings[i].value != CANNOT_PLAY_ROLE; ++i) {
		char value[FORMATTER_RATING_PLAIN_SIZE];
		formatter_formatRatingPlain(player->ratings[i].value, value);
		const Box box = {left, y, right, y + 20.f};
		canvas_drawText(TEXT_HEADING, roleNames[player->ratings[i].role], box, ALIGN_LEFT, palette->text);
		canvas_drawText(TEXT_HEADING, value, box, ALIGN_RIGHT, palette->role);
		addTip(
			info,
			box,
			"Expected change in the team's goal difference per match, against a player with 10 in every attribute");
		y += 28.f;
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

/**
 * Draws everything but the name for a window `width` wide, and records the size of the content and
 * where its tooltips go. Outside canvas_begin() it only does the recording.
 */
static void drawContent(PlayerInfo *info, const float width) {
	const Player *player = &info->snapshot->players[0];
	const float right = width - PADDING;
	info->tipCount = 0;

	const float headerWidth = drawHeader(info, player, right);
	const float pillWidth = fmaxf(
		player->canDevelopQuickly ? canvas_measureText(TEXT_BODY_STRONG, FAST_LEARNER_TEXT) + 18.f : 0.f,
		player->isHotProspect ? canvas_measureText(TEXT_BODY_STRONG, HOT_PROSPECT_TEXT) + 18.f : 0.f);
	const float columnsWidth = measureColumn(player) * COLUMN_COUNT + COLUMN_GAP * (COLUMN_COUNT - 1);
	info->contentWidth = fmaxf(columnsWidth, headerWidth + 16.f + pillWidth);

	float y = PADDING + NAME_HEIGHT + 4.f + 20.f + 14.f;
	drawPanel(info, player, right, y);
	y += PANEL_HEIGHT + 17.f;

	Highlights highlights = {0};
	if (player->ratings[0].value != CANNOT_PLAY_ROLE) {
		for (uint8_t i = 0; i < ATTRIBUTE_COUNT; ++i) {
			highlights.weights[i] = getRoleWeight(player->ratings[0].role, i);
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

	info->contentHeight = fmaxf(fmaxf(firstBottom, secondBottom), thirdBottom) + PADDING - 4.f;
}

static void paint(PlayerInfo *info, HDC dc) {
	RECT client;
	GetClientRect(info->window, &client);
	if (!canvas_begin(dc, &client, info->dpi, canvas_getPalette()->background)) {
		return;
	}
	canvas_offset(-info->scroll);
	drawContent(info, toDips(info, client.right));
	canvas_end();
}

static void placeTips(const PlayerInfo *info) {
	// Windows keeps the text of each tip but wants its box moved whenever the content is
	for (uint8_t i = 0; i < MAX_TIPS; ++i) {
		TOOLINFOW tool = {.cbSize = sizeof(tool), .hwnd = info->window, .uId = i};
		SendMessageW(info->tooltip, TTM_DELTOOLW, 0, (LPARAM)&tool);
		if (i >= info->tipCount) {
			continue;
		}
		wchar_t text[ARRAYSIZE(info->tips[i].text)];
		MultiByteToWideChar(CP_UTF8, 0, info->tips[i].text, -1, text, ARRAYSIZE(text));
		const Box *box = &info->tips[i].box;
		tool.uFlags = TTF_SUBCLASS;
		tool.lpszText = text;
		tool.rect = (RECT){
			.left = toPixels(info, box->left),
			.top = toPixels(info, box->top - info->scroll),
			.right = toPixels(info, box->right),
			.bottom = toPixels(info, box->bottom - info->scroll),
		};
		SendMessageW(info->tooltip, TTM_ADDTOOLW, 0, (LPARAM)&tool);
	}
}

/** Fits the scroll bar, the name and the tooltips to the window's size, and redraws it. */
static void arrange(PlayerInfo *info) {
	RECT client;
	GetClientRect(info->window, &client);
	drawContent(info, toDips(info, client.right));

	const float viewHeight = toDips(info, client.bottom);
	info->scroll = fmaxf(0.f, fminf(info->scroll, info->contentHeight - viewHeight));
	const SCROLLINFO scroll = {
		.cbSize = sizeof(scroll),
		.fMask = SIF_RANGE | SIF_PAGE | SIF_POS,
		.nMax = toPixels(info, info->contentHeight) - 1,
		.nPage = (UINT)client.bottom,
		.nPos = toPixels(info, info->scroll),
	};
	// Showing or hiding the bar changes the client area, which comes back here through WM_SIZE
	SetScrollInfo(info->window, SB_VERT, &scroll, TRUE);

	char name[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
	getName(&info->snapshot->players[0], name, sizeof(name));
	MoveWindow(
		info->nameEdit,
		toPixels(info, PADDING),
		toPixels(info, PADDING - info->scroll),
		toPixels(info, canvas_measureText(TEXT_TITLE, name) + 8.f),
		toPixels(info, NAME_HEIGHT),
		TRUE);
	placeTips(info);
	InvalidateRect(info->window, NULL, FALSE);
}

static void scrollTo(PlayerInfo *info, const float scroll) {
	info->scroll = scroll;
	arrange(info);
}

static void onScrollBar(PlayerInfo *info, const WORD request) {
	SCROLLINFO scroll = {.cbSize = sizeof(scroll), .fMask = SIF_ALL};
	GetScrollInfo(info->window, SB_VERT, &scroll);
	const float page = toDips(info, (int)scroll.nPage);
	switch (request) {
		case SB_LINEUP: scrollTo(info, info->scroll - LINE_SCROLL); break;
		case SB_LINEDOWN: scrollTo(info, info->scroll + LINE_SCROLL); break;
		case SB_PAGEUP: scrollTo(info, info->scroll - page); break;
		case SB_PAGEDOWN: scrollTo(info, info->scroll + page); break;
		case SB_THUMBTRACK: scrollTo(info, toDips(info, scroll.nTrackPos)); break;
		case SB_TOP: scrollTo(info, 0.f); break;
		case SB_BOTTOM: scrollTo(info, info->contentHeight); break;
		default: break;
	}
}

static SIZE getFrameSize(const PlayerInfo *info) {
	RECT frame = {0};
	AdjustWindowRectExForDpi(&frame, WINDOW_STYLE & ~(DWORD)WS_VSCROLL, FALSE, 0, info->dpi);
	return (SIZE){.cx = frame.right - frame.left, .cy = frame.bottom - frame.top};
}

/** Sizes the window to its content, or to the screen with a scroll bar if that is shorter. */
static void fitToContent(PlayerInfo *info) {
	drawContent(info, MIN_CONTENT_WIDTH);
	const SIZE frame = getFrameSize(info);
	int width = toPixels(info, info->contentWidth + PADDING * 2.f) + frame.cx;
	int height = toPixels(info, info->contentHeight) + frame.cy;

	MONITORINFO monitor = {.cbSize = sizeof(monitor)};
	GetMonitorInfoW(MonitorFromWindow(info->window, MONITOR_DEFAULTTONEAREST), &monitor);
	const RECT *work = &monitor.rcWork;
	if (height > work->bottom - work->top) {
		height = work->bottom - work->top;
		width += GetSystemMetricsForDpi(SM_CXVSCROLL, info->dpi);
	}

	// Windows cascades new windows without knowing how tall they will be
	RECT window;
	GetWindowRect(info->window, &window);
	const int x = max(work->left, min(window.left, work->right - width));
	const int y = max(work->top, min(window.top, work->bottom - height));
	SetWindowPos(info->window, NULL, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

static void applyFont(PlayerInfo *info) {
	HFONT previous = info->nameFont;
	info->nameFont = CreateFontW(
		-toPixels(info, TITLE_FONT_SIZE),
		0,
		0,
		0,
		FW_BLACK,
		FALSE,
		FALSE,
		FALSE,
		DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS,
		CLEARTYPE_QUALITY,
		VARIABLE_PITCH | FF_SWISS,
		TITLE_FONT_FAMILY);
	SendMessageW(info->nameEdit, WM_SETFONT, (WPARAM)info->nameFont, FALSE);
	SendMessageW(info->nameEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
	if (previous != NULL) {
		DeleteObject(previous);
	}
}

static void applyTheme(const PlayerInfo *info) {
	// The documented attribute, then the number it had before Windows 10 2004
	const BOOL isDark = gameContext.options.darkMode;
	if (FAILED(DwmSetWindowAttribute(info->window, 20, &isDark, sizeof(isDark)))) {
		(void)DwmSetWindowAttribute(info->window, 19, &isDark, sizeof(isDark));
	}
}

/** @returns whether the key was one of the shortcuts every window has */
static bool handleShortcut(HWND window, const WPARAM key) {
	if (key == VK_F4 && GetKeyState(VK_MENU) < 0) {
		g_application_quit(G_APPLICATION(gameContext.app));
		return true;
	}
	if ((key == 'W' || key == VK_F4) && GetKeyState(VK_CONTROL) < 0) {
		PostMessageW(window, WM_CLOSE, 0, 0);
		return true;
	}
	return false;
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
	if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && handleShortcut(GetParent(edit), wParam)) {
		return 0;
	}
	return DefSubclassProc(edit, message, wParam, lParam);
}

static void destroy(PlayerInfo *info) {
	for (uint64_t i = 0; i < vector_length(gameContext.windows); ++i) {
		if (gameContext.windows[i].data == info) {
			WindowContext out;
			vector_splice(gameContext.windows, i, &out);
			break;
		}
	}
	DeleteObject(info->nameFont);
	playerSnapshot_free(info->snapshot);
	free(info);
}

static LRESULT CALLBACK handleMessage(HWND window, const UINT message, const WPARAM wParam, const LPARAM lParam) {
	PlayerInfo *info = (PlayerInfo *)GetWindowLongPtrW(window, GWLP_USERDATA);
	if (info == NULL) { // still being created
		return DefWindowProcW(window, message, wParam, lParam);
	}

	switch (message) {
		case WM_ERASEBKGND: return 1; // paint() covers everything
		case WM_PAINT: {
			PAINTSTRUCT ps;
			paint(info, BeginPaint(window, &ps));
			EndPaint(window, &ps);
			return 0;
		}
		case WM_PRINTCLIENT: paint(info, (HDC)wParam); return 0;
		case WM_CTLCOLORSTATIC: { // the name; read-only edits count as static
			const Palette *palette = canvas_getPalette();
			SetTextColor((HDC)wParam, canvas_toColorRef(palette->title));
			SetBkColor((HDC)wParam, canvas_toColorRef(palette->background));
			SetDCBrushColor((HDC)wParam, canvas_toColorRef(palette->background));
			return (LRESULT)GetStockObject(DC_BRUSH);
		}
		case WM_SIZE:
			if (wParam != SIZE_MINIMIZED) {
				arrange(info);
			}
			return 0;
		case WM_GETMINMAXINFO: {
			const SIZE frame = getFrameSize(info);
			POINT *smallest = &((MINMAXINFO *)lParam)->ptMinTrackSize;
			smallest->x = toPixels(info, info->contentWidth + PADDING * 2.f) + frame.cx;
			smallest->y = toPixels(info, 200.f) + frame.cy;
			return 0;
		}
		case WM_DPICHANGED: {
			const RECT *place = (const RECT *)lParam;
			info->dpi = LOWORD(wParam);
			applyFont(info);
			SetWindowPos(
				window,
				NULL,
				place->left,
				place->top,
				place->right - place->left,
				place->bottom - place->top,
				SWP_NOZORDER | SWP_NOACTIVATE);
			arrange(info);
			return 0;
		}
		case WM_VSCROLL: onScrollBar(info, LOWORD(wParam)); return 0;
		case WM_MOUSEWHEEL:
			scrollTo(info, info->scroll - (float)GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA * LINE_SCROLL * 2.f);
			return 0;
		case WM_LBUTTONDOWN: SetFocus(window); return 0; // hides the name's selection
		case WM_KEYDOWN:
			switch (wParam) {
				case VK_UP: onScrollBar(info, SB_LINEUP); return 0;
				case VK_DOWN: onScrollBar(info, SB_LINEDOWN); return 0;
				case VK_PRIOR: onScrollBar(info, SB_PAGEUP); return 0;
				case VK_NEXT: onScrollBar(info, SB_PAGEDOWN); return 0;
				case VK_HOME: onScrollBar(info, SB_TOP); return 0;
				case VK_END: onScrollBar(info, SB_BOTTOM); return 0;
				case VK_TAB: SetFocus(info->nameEdit); return 0;
				default: break;
			}
			// fall through
		case WM_SYSKEYDOWN:
			if (handleShortcut(window, wParam)) {
				return 0;
			}
			break;
		case WM_NCDESTROY:
			SetWindowLongPtrW(window, GWLP_USERDATA, 0);
			destroy(info);
			break;
		default: break;
	}
	return DefWindowProcW(window, message, wParam, lParam);
}

static bool registerWindowClass(void) {
	static bool isRegistered = false;
	if (!isRegistered) {
		const INITCOMMONCONTROLSEX controls = {.dwSize = sizeof(controls), .dwICC = ICC_BAR_CLASSES};
		InitCommonControlsEx(&controls);
		const WNDCLASSW windowClass = {
			.style = CS_HREDRAW | CS_VREDRAW,
			.lpfnWndProc = handleMessage,
			.hInstance = GetModuleHandleW(NULL),
			.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1)),
			.hCursor = LoadCursorW(NULL, IDC_ARROW),
			.lpszClassName = WINDOW_CLASS,
		};
		isRegistered = RegisterClassW(&windowClass) != 0;
	}
	return isRegistered;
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

	PlayerSnapshot *snapshot = playerSnapshot_createOne(player);
	PlayerInfo *info = calloc(1, sizeof(PlayerInfo));
	HINSTANCE instance = GetModuleHandleW(NULL);
	HWND window = snapshot != NULL && info != NULL && registerWindowClass()
									? CreateWindowW(
											WINDOW_CLASS,
											L"Yet another Scouting Tool",
											WINDOW_STYLE,
											CW_USEDEFAULT,
											CW_USEDEFAULT,
											CW_USEDEFAULT,
											CW_USEDEFAULT,
											NULL,
											NULL,
											instance,
											NULL)
									: NULL;
	if (window == NULL) {
		LOG_ERROR("Could not open a player info window (%lu)", GetLastError());
		playerSnapshot_free(snapshot);
		free(info);
		return;
	}

	info->snapshot = snapshot;
	info->window = window;
	info->dpi = GetDpiForWindow(window);
	info->nameEdit = CreateWindowW(
		L"EDIT",
		L"",
		WS_CHILD | WS_VISIBLE | ES_READONLY | ES_AUTOHSCROLL,
		0,
		0,
		0,
		0,
		window,
		NULL,
		instance,
		NULL);
	SetWindowSubclass(info->nameEdit, handleNameMessage, 0, 0);
	info->tooltip = CreateWindowExW(
		WS_EX_TOPMOST,
		TOOLTIPS_CLASSW,
		NULL,
		WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		window,
		NULL,
		instance,
		NULL);
	SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)info);
	applyFont(info);

	const WindowContext context = {.type = WINDOW_PLAYER_INFO, .data = info};
	vector_push(gameContext.windows, context);
	fitToContent(info);
	ui_renderPlayerInfoWindow(context);
	ShowWindow(window, SW_SHOWNORMAL);
	SetForegroundWindow(window);
}

void ui_rebindPlayerInfoWindow(const WindowContext context, const PlayerLookup *lookup) {
	const PlayerInfo *info = context.data;
	playerSnapshot_refresh(info->snapshot, lookup);
	ui_renderPlayerInfoWindow(context);
}

void ui_renderPlayerInfoWindow(const WindowContext context) {
	PlayerInfo *info = context.data;

	char name[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
	getName(&info->snapshot->players[0], name, sizeof(name));
	wchar_t wideName[ARRAYSIZE(name)];
	wchar_t shownName[ARRAYSIZE(name)];
	MultiByteToWideChar(CP_UTF8, 0, name, -1, wideName, ARRAYSIZE(wideName));
	GetWindowTextW(info->nameEdit, shownName, ARRAYSIZE(shownName));
	if (wcscmp(wideName, shownName) != 0) { // setting it drops the user's selection
		SetWindowTextW(info->nameEdit, wideName);
	}

	applyTheme(info);
	arrange(info);

	// New data can need more room, such as a longer club or role name
	RECT client;
	GetClientRect(info->window, &client);
	if (toDips(info, client.right) + 1.f < info->contentWidth + PADDING * 2.f) {
		fitToContent(info);
	}
	InvalidateRect(info->nameEdit, NULL, TRUE);
}
