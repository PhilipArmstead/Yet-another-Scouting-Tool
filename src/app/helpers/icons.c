// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "icons.h"

#include <stdbool.h>


#define HEART_SIZE 16
#define FACE_SIZE 32
#define SHOE_WIDTH 18
#define SHOE_HEIGHT 32

typedef enum {
	GLYPH_HEART,
	GLYPH_FACE,
	GLYPH_SHOE,
	GLYPH_CHEVRON,
	GLYPH_CHECK,
	GLYPH_CLOSE,
	GLYPH_SEARCH,
	GLYPH_SORT_ASCENDING,
	GLYPH_SORT_DESCENDING,
	GLYPH_COUNT
} Glyph;

static const char *const glyphPaths[GLYPH_COUNT] = {
	[GLYPH_HEART] =
		"M7 3c-1.535 0-3.078.5-4.25 1.7-2.343 2.4-2.279 6.1 0 8.5L12 23l9.25-9.8c2.279-2.4 2.343-6.1 0-8.5-2.343-2.3-6.157-2.3-8.5 0l-.75.8-.75-.8C10.078 3.5 8.536 3 7 3",
	[GLYPH_FACE] =
		"M28 51.906c13.055 0 23.906-10.828 23.906-23.906 0-13.055-10.875-23.906-23.93-23.906C14.899 4.094 4.095 14.945 4.095 28c0 13.078 10.828 23.906 23.906 23.906m-7.336-26.133c-1.406 0-2.578-1.242-2.578-3.023 0-1.758 1.172-3 2.578-3 1.43 0 2.625 1.242 2.625 3 0 1.781-1.195 3.023-2.625 3.023m14.11 0c-1.43 0-2.602-1.242-2.602-3.023 0-1.758 1.172-3 2.601-3 1.407 0 2.602 1.242 2.602 3 0 1.781-1.195 3.023-2.602 3.023m-7.102 13.805c-5.86 0-9.492-4.148-9.492-5.695 0-.328.21-.446.468-.258 1.688 1.36 4.758 2.906 9.024 2.906s7.242-1.476 9-2.93c.258-.187.492-.046.492.282 0 1.547-3.656 5.695-9.492 5.695",
	[GLYPH_SHOE] =
		"M47.016 37.062c-2.01 0-3.972.188-5.906.452-.718 3.144-1.971 7.934.263 11.32 2.406 3.647 8.395 3.647 11.106.445 1.832-2.165 1.902-7.582 1.766-11.565-2.354-.396-4.761-.652-7.229-.652M45.46.002c-6.205-.22-9.052 14.307-7.592 18.321.717 1.969 2.455 5.842 3.283 9.563.687 3.076.545 6.098.319 7.77 1.82-.226 3.661-.381 5.545-.381 2.44 0 4.815.249 7.151.628-.048-1.009-.094-1.832-.094-2.324 0-3.212 1.588-8.719 2.192-11.388C57.942 14.748 51.663.221 45.46.002",
	[GLYPH_CHEVRON] = "M0 1.4L1.4 0 5 3.6 8.6 0 10 1.4 5 6.4",
	[GLYPH_CHECK] = "M0 4.2L1.4 2.8 3.8 5.2 8.6.4 10 1.8 3.8 8",
	[GLYPH_CLOSE] = "M0 .9L.9 0 5 4.1 9.1 0 10 .9 5.9 5 10 9.1 9.1 10 5 5.9.9 10 0 9.1 4.1 5",
	[GLYPH_SEARCH] =
		"M6.5 0C10.1 0 13 2.9 13 6.5S10.1 13 6.5 13 0 10.1 0 6.5 2.9 0 6.5 0M6.5 2C9 2 11 4 11 6.5S9 11 6.5 11 2 9 2 6.5 4 2 6.5 2M10.3 11.8L11.8 10.3 15.6 14.1 14.1 15.6",
	[GLYPH_SORT_ASCENDING] = "M4 0L8 8 0 8",
	[GLYPH_SORT_DESCENDING] = "M0 0L8 0 4 8",
};

typedef struct {
	uint8_t glyph;
	// The shoe outline is authored as the right foot, so the left is drawn flipped
	bool mirrored;
	// The face's eyes and mouth are inner subpaths, so they have to punch through rather than fill
	bool isEvenOdd;
	int16_t width;
	int16_t height;
} Icon;

static const Icon icons[ICON_COUNT] = {
	[ICON_HEART] = {GLYPH_HEART, false, false, HEART_SIZE, HEART_SIZE},
	[ICON_FACE] = {GLYPH_FACE, false, true, FACE_SIZE, FACE_SIZE},
	[ICON_SHOE_LEFT] = {GLYPH_SHOE, true, false, SHOE_WIDTH, SHOE_HEIGHT},
	[ICON_SHOE_RIGHT] = {GLYPH_SHOE, false, false, SHOE_WIDTH, SHOE_HEIGHT},
	[ICON_CHEVRON] = {GLYPH_CHEVRON, false, false, 10, 6},
	[ICON_CHECK] = {GLYPH_CHECK, false, false, 10, 8},
	[ICON_CLOSE] = {GLYPH_CLOSE, false, false, 10, 10},
	[ICON_SEARCH] = {GLYPH_SEARCH, false, true, 15, 15},
	[ICON_SORT_ASCENDING] = {GLYPH_SORT_ASCENDING, false, false, 8, 8},
	[ICON_SORT_DESCENDING] = {GLYPH_SORT_DESCENDING, false, false, 8, 8},
};

IconShape icons_getShape(const IconId id) {
	const Icon *icon = &icons[id];
	return (IconShape){
		.path = glyphPaths[icon->glyph],
		.mirrored = icon->mirrored,
		.isEvenOdd = icon->isEvenOdd,
		.width = icon->width,
		.height = icon->height,
	};
}
