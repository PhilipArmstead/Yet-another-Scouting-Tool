// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/helpers/icons.h"
#include "app/maths.h"

#include <windows.h>


/**
 * Direct2D drawing shared by the native windows. Every position and size is in device-independent
 * pixels (96 to the inch), and every string is UTF-8.
 */

typedef uint32_t Colour; // 0xRRGGBBAA

typedef struct {
	float left;
	float top;
	float right;
	float bottom;
} Box;

typedef enum {
	TEXT_BODY,
	TEXT_BODY_SEMI_BOLD,
	TEXT_BODY_STRONG,
	TEXT_TOGGLE,
	TEXT_NAME,
	TEXT_LABEL,
	TEXT_LEAD,
	TEXT_SECTION,
	TEXT_CAPTION, // spaced out, for headings in capitals
	TEXT_VITAL,
	TEXT_HEADING,
	TEXT_SUBTITLE,
	TEXT_FIGURE,
	TEXT_TITLE,
	TEXT_STYLE_COUNT,
} TextStyle;

typedef enum {
	ALIGN_LEFT,
	ALIGN_CENTRE,
	ALIGN_RIGHT,
} TextAlign;

// The name EDIT is drawn by GDI, which only knows the title's weight as a family of its own
#define TITLE_FONT_FAMILY L"Segoe UI Black"
#define TITLE_FONT_SIZE 26.67f

typedef struct {
	Colour page;
	Colour topbar;
	Colour sidebar;
	Colour border;
	Colour entry;
	Colour button;
	Colour buttonHover;
	Colour chip;
	Colour dim;
	Colour muted;
	Colour card;
	Colour cardBorder;
	Colour header;
	Colour columnHeading;
	Colour rowBorder;
	Colour rowHover;
	Colour rowAlternate;
	Colour highlight;
	Colour control;
	Colour controlBorder;
	Colour controlDivider;
	Colour focus;
	Colour emphasis;
	Colour link;
	Colour text;
	Colour title;
	Colour label;
	Colour separator;
	Colour attribute;
	Colour attributeHigh;
	Colour attributeMid;
	Colour panel;
	Colour rule;
	Colour currentAbility;
	Colour potentialAbility;
	Colour role;
	Colour roleSelected;
	Colour learnerFill;
	Colour learnerBorder;
	Colour learnerText;
	Colour prospectFill;
	Colour prospectBorder;
	Colour prospectText;
} Palette;

const Palette *canvas_getPalette(void);
Colour canvas_toColour(RGB rgb);
COLORREF canvas_toColorRef(Colour colour);

bool canvas_begin(HDC dc, const RECT *client, UINT dpi, Colour background);
void canvas_end(void);

// The rest draw between canvas_begin() and canvas_end(), and do nothing outside them.
void canvas_offset(float x, float y);
void canvas_fillBox(Box box, float radius, Colour colour);
void canvas_strokeBox(Box box, float radius, Colour colour);
void canvas_strokeCircle(float x, float y, float radius, float thickness, Colour colour);
void canvas_drawText(TextStyle style, const char *text, Box box, TextAlign align, Colour colour);
void canvas_drawIcon(IconId id, float x, float y, Colour colour);
void canvas_strokeIcon(IconId id, float x, float y, float thickness, Colour colour);
void canvas_drawFlag(const char *nationCode, float x, float y, float size);

float canvas_measureText(TextStyle style, const char *text);
