// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#define COBJMACROS
#define INITGUID

#include "canvas.h"
#include "core/logger.h"

#include <d2d1.h>
#include <dwrite_1.h>
#include <wchar.h>
#include <wincodec.h>


#define TEXT_MAX_LENGTH 256

extern GameContext gameContext;

typedef struct {
	float size;
	DWRITE_FONT_WEIGHT weight;
	float spacing;
} TextStyleSpec;

static const TextStyleSpec textStyles[TEXT_STYLE_COUNT] = {
	[TEXT_BODY] = {12.f, DWRITE_FONT_WEIGHT_NORMAL, 0.f},
	[TEXT_BODY_SEMI_BOLD] = {12.f, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0.f},
	[TEXT_BODY_STRONG] = {12.f, DWRITE_FONT_WEIGHT_BOLD, 0.f},
	[TEXT_TOGGLE] = {10.f, DWRITE_FONT_WEIGHT_BOLD, 0.f},
	[TEXT_NAME] = {13.2f, DWRITE_FONT_WEIGHT_NORMAL, 0.f},
	[TEXT_LABEL] = {13.2f, DWRITE_FONT_WEIGHT_BOLD, 0.f},
	[TEXT_LEAD] = {14.f, DWRITE_FONT_WEIGHT_NORMAL, 0.f},
	[TEXT_SECTION] = {11.f, DWRITE_FONT_WEIGHT_BOLD, 0.f},
	[TEXT_CAPTION] = {11.f, DWRITE_FONT_WEIGHT_BOLD, 1.f},
	[TEXT_VITAL] = {14.f, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0.f},
	[TEXT_HEADING] = {14.67f, DWRITE_FONT_WEIGHT_BOLD, 0.f},
	[TEXT_SUBTITLE] = {18.f, DWRITE_FONT_WEIGHT_BOLD, 0.f},
	[TEXT_FIGURE] = {28.f, DWRITE_FONT_WEIGHT_BOLD, 0.f},
	[TEXT_TITLE] = {TITLE_FONT_SIZE, DWRITE_FONT_WEIGHT_BLACK, 0.f},
};

static const Palette lightPalette = {
	.page = 0xffffffff,
	.topbar = 0xf6f8faff,
	.sidebar = 0xf6f8faff,
	.border = 0xd0d7deff,
	.entry = 0xeef1f5ff,
	.button = 0xeef1f5ff,
	.buttonHover = 0xe1e6ecff,
	.chip = 0xeaeef2ff,
	.dim = 0x4b535bff,
	.muted = 0x8b949eff,
	.card = 0xffffffff,
	.cardBorder = 0xc2cbd4ff,
	.header = 0xeaeef2ff,
	.columnHeading = 0x6a737dff,
	.rowBorder = 0xe7ebefff,
	.rowHover = 0xdde3eaff,
	.rowAlternate = 0xf6f8faff,
	.highlight = 0xeef1f5ff,
	.control = 0xffffffff,
	.controlBorder = 0xcdc7c2ff,
	.controlDivider = 0xe4e4e4ff,
	.focus = 0x80a5d3ff,
	.emphasis = 0x000000ff,
	.link = 0x0969daff,
	.text = 0x24292fff,
	.title = 0x1b1f24ff,
	.label = 0x57606aff,
	.separator = 0x6a737dff,
	.attribute = 0x24292fff,
	.attributeHigh = 0xd6eba8ff,
	.attributeMid = 0xf8e9afff,
	.panel = 0x0000000d,
	.rule = 0xb8860bff,
	.currentAbility = 0x1a6fa8ff,
	.potentialAbility = 0x1a7f4bff,
	.role = 0xa85c14ff,
	.roleSelected = 0xddebfbff,
	.learnerFill = 0xddebfbff,
	.learnerBorder = 0x3182ceff,
	.learnerText = 0x1a4971ff,
	.prospectFill = 0xfdeee1ff,
	.prospectBorder = 0xdd6b20ff,
	.prospectText = 0x8a4b16ff,
};

static const Palette darkPalette = {
	.page = 0x0f1216ff,
	.topbar = 0x14181dff,
	.sidebar = 0x10141aff,
	.border = 0x232a31ff,
	.entry = 0x1a2028ff,
	.button = 0x182233ff,
	.buttonHover = 0x202c40ff,
	.chip = 0x1c2530ff,
	.dim = 0x9aa4adff,
	.muted = 0x57606aff,
	.card = 0x1b2430ff,
	.cardBorder = 0x2a3542ff,
	.header = 0x0b0e11ff,
	.columnHeading = 0x6f7a83ff,
	.rowBorder = 0x171d24ff,
	.rowHover = 0x595959ff,
	.rowAlternate = 0x12171dff,
	.highlight = 0x232c38ff,
	.control = 0x1a2028ff,
	.controlBorder = 0x2a3542ff,
	.controlDivider = 0x2a3542ff,
	.focus = 0x4a90e2ff,
	.emphasis = 0xffffffff,
	.link = 0x4a90e2ff,
	.text = 0xc2c9d0ff,
	.title = 0xf2f2f2ff,
	.label = 0x8fa0b3ff,
	.separator = 0x7f8a93ff,
	.attribute = 0xd7dde5ff,
	.attributeHigh = 0x334009ff,
	.attributeMid = 0x443911ff,
	.panel = 0x00000040,
	.rule = 0xd9a441ff,
	.currentAbility = 0x66b5e5ff,
	.potentialAbility = 0x66cb93ff,
	.role = 0xe08a2cff,
	.roleSelected = 0x2b3a5cff,
	.learnerFill = 0x2b3a5cff,
	.learnerBorder = 0x3182ceff,
	.learnerText = 0x90cdf4ff,
	.prospectFill = 0x3d2112ff,
	.prospectBorder = 0xdd6b20ff,
	.prospectText = 0xfbd38dff,
};

static ID2D1Factory *factory;
static IDWriteFactory *writeFactory;
static IWICImagingFactory *imagingFactory;
static IDWriteTextFormat *formats[TEXT_STYLE_COUNT];
static ID2D1PathGeometry *iconPaths[ICON_COUNT];

// One target serves every window: each paint binds it to that window's device context.
static ID2D1DCRenderTarget *deviceTarget;
static ID2D1SolidColorBrush *brush;
static ID2D1RenderTarget *target; // deviceTarget while drawing, otherwise NULL
static float pixelsPerDip = 1.f;
static D2D1_SIZE_F viewSize;
static D2D1_POINT_2F viewOffset;

// Reading a flag out of its PNG is far slower than drawing it, so each is kept once it's been used
#define FLAG_SLOT_COUNT 512

typedef struct {
	uint64_t key; // its nation's code and its size
	ID2D1Bitmap *bitmap;
	D2D1_SIZE_F size;
} FlagSlot;

static FlagSlot flagSlots[FLAG_SLOT_COUNT];

const Palette *canvas_getPalette(void) {
	return gameContext.options.darkMode ? &darkPalette : &lightPalette;
}

Colour canvas_toColour(const RGB rgb) {
	return (Colour)lroundf(rgb.r * 255.f) << 24 | (Colour)lroundf(rgb.g * 255.f) << 16 |
				 (Colour)lroundf(rgb.b * 255.f) << 8 | 0xff;
}

COLORREF canvas_toColorRef(const Colour colour) {
	return RGB(colour >> 24, colour >> 16 & 0xff, colour >> 8 & 0xff);
}

static D2D1_COLOR_F toColorF(const Colour colour) {
	return (D2D1_COLOR_F){
		.r = (float)(colour >> 24) / 255.f,
		.g = (float)(colour >> 16 & 0xff) / 255.f,
		.b = (float)(colour >> 8 & 0xff) / 255.f,
		.a = (float)(colour & 0xff) / 255.f,
	};
}

static D2D1_RECT_F toRectF(const Box box) {
	return (D2D1_RECT_F){.left = box.left, .top = box.top, .right = box.right, .bottom = box.bottom};
}

static bool initFactories(void) {
	if (imagingFactory != NULL) {
		return true;
	}

	(void)CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	HRESULT result = S_OK;
	if (factory == NULL) {
		result = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &IID_ID2D1Factory, NULL, (void **)&factory);
	}
	if (SUCCEEDED(result) && writeFactory == NULL) {
		result = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory, (IUnknown **)&writeFactory);
	}
	for (uint8_t i = 0; i < TEXT_STYLE_COUNT && SUCCEEDED(result); ++i) {
		if (formats[i] != NULL) {
			continue;
		}
		result = IDWriteFactory_CreateTextFormat(
			writeFactory,
			L"Segoe UI",
			NULL,
			textStyles[i].weight,
			DWRITE_FONT_STYLE_NORMAL,
			DWRITE_FONT_STRETCH_NORMAL,
			textStyles[i].size,
			L"en-gb",
			&formats[i]);
		if (SUCCEEDED(result)) {
			const DWRITE_TRIMMING trimming = {.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER};
			IDWriteInlineObject *ellipsis = NULL;
			(void)IDWriteFactory_CreateEllipsisTrimmingSign(writeFactory, formats[i], &ellipsis);
			(void)IDWriteTextFormat_SetTrimming(formats[i], &trimming, ellipsis);
			if (ellipsis != NULL) {
				IDWriteInlineObject_Release(ellipsis);
			}
			(void)IDWriteTextFormat_SetWordWrapping(formats[i], DWRITE_WORD_WRAPPING_NO_WRAP);
			(void)IDWriteTextFormat_SetParagraphAlignment(formats[i], DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
		}
	}
	if (SUCCEEDED(result)) {
		result = CoCreateInstance(
			&CLSID_WICImagingFactory,
			NULL,
			CLSCTX_INPROC_SERVER,
			&IID_IWICImagingFactory,
			(void **)&imagingFactory);
	}
	if (FAILED(result)) {
		LOG_ERROR("Could not start Direct2D (0x%08lx)", (unsigned long)result);
		return false;
	}

	return true;
}

static void releaseTarget(void) {
	for (uint32_t i = 0; i < FLAG_SLOT_COUNT; ++i) {
		if (flagSlots[i].bitmap != NULL) {
			ID2D1Bitmap_Release(flagSlots[i].bitmap);
		}
	}
	memset(flagSlots, 0, sizeof(flagSlots));
	if (brush != NULL) {
		ID2D1SolidColorBrush_Release(brush);
		brush = NULL;
	}
	if (deviceTarget != NULL) {
		ID2D1DCRenderTarget_Release(deviceTarget);
		deviceTarget = NULL;
	}
}

static bool initTarget(void) {
	if (brush != NULL) {
		return true;
	}

	const D2D1_RENDER_TARGET_PROPERTIES properties = {
		.pixelFormat = {.format = DXGI_FORMAT_B8G8R8A8_UNORM, .alphaMode = D2D1_ALPHA_MODE_IGNORE},
	};
	HRESULT result = ID2D1Factory_CreateDCRenderTarget(factory, &properties, &deviceTarget);
	if (SUCCEEDED(result)) {
		const D2D1_COLOR_F black = {.a = 1.f};
		result = ID2D1DCRenderTarget_CreateSolidColorBrush(deviceTarget, &black, NULL, &brush);
	}
	if (FAILED(result)) {
		LOG_ERROR("Could not create a Direct2D target (0x%08lx)", (unsigned long)result);
		releaseTarget();
		return false;
	}

	return true;
}

bool canvas_begin(HDC dc, const RECT *client, const UINT dpi, const Colour background) {
	if (!initFactories() || !initTarget()) {
		return false;
	}

	const HRESULT result = ID2D1DCRenderTarget_BindDC(deviceTarget, dc, client);
	if (FAILED(result)) {
		LOG_ERROR("Could not draw to a window (0x%08lx)", (unsigned long)result);
		return false;
	}

	target = (ID2D1RenderTarget *)deviceTarget;
	pixelsPerDip = (float)dpi / 96.f;
	viewSize = (D2D1_SIZE_F){
		.width = (float)(client->right - client->left) / pixelsPerDip,
		.height = (float)(client->bottom - client->top) / pixelsPerDip,
	};
	ID2D1RenderTarget_SetDpi(target, (float)dpi, (float)dpi);
	ID2D1RenderTarget_BeginDraw(target);
	const D2D1_COLOR_F colour = toColorF(background);
	ID2D1RenderTarget_Clear(target, &colour);
	canvas_offset(0.f, 0.f);

	return true;
}

void canvas_end(void) {
	if (target == NULL) {
		return;
	}

	const HRESULT result = ID2D1RenderTarget_EndDraw(target, NULL, NULL);
	target = NULL;
	if (FAILED(result)) {
		// Usually a graphics driver restart; the next paint makes a new target
		LOG_WARN("Direct2D drawing failed (0x%08lx)", (unsigned long)result);
		releaseTarget();
	}
}

void canvas_offset(const float x, const float y) {
	if (target == NULL) {
		return;
	}
	viewOffset = (D2D1_POINT_2F){.x = x, .y = y};
	const D2D1_MATRIX_3X2_F transform = {._11 = 1.f, ._22 = 1.f, ._31 = x, ._32 = y};
	ID2D1RenderTarget_SetTransform(target, &transform);
}

static ID2D1Brush *getBrush(const Colour colour) {
	const D2D1_COLOR_F value = toColorF(colour);
	ID2D1SolidColorBrush_SetColor(brush, &value);
	return (ID2D1Brush *)brush;
}

void canvas_fillBox(const Box box, const float radius, const Colour colour) {
	if (target == NULL) {
		return;
	}
	const D2D1_ROUNDED_RECT rounded = {.rect = toRectF(box), .radiusX = radius, .radiusY = radius};
	ID2D1RenderTarget_FillRoundedRectangle(target, &rounded, getBrush(colour));
}

/** A border one DIP wide, just inside `box`. */
void canvas_strokeBox(const Box box, const float radius, const Colour colour) {
	if (target == NULL) {
		return;
	}
	const D2D1_ROUNDED_RECT rounded = {
		.rect = {.left = box.left + .5f, .top = box.top + .5f, .right = box.right - .5f, .bottom = box.bottom - .5f},
		.radiusX = radius,
		.radiusY = radius,
	};
	ID2D1RenderTarget_DrawRoundedRectangle(target, &rounded, getBrush(colour), 1.f, NULL);
}

void canvas_strokeCircle(const float x, const float y, const float radius, const float thickness, const Colour colour) {
	if (target == NULL) {
		return;
	}
	const D2D1_ELLIPSE circle = {.point = {.x = x, .y = y}, .radiusX = radius, .radiusY = radius};
	ID2D1RenderTarget_DrawEllipse(target, &circle, getBrush(colour), thickness, NULL);
}

static IDWriteTextLayout *createLayout(const TextStyle style, const char *text, const float width, const float height) {
	wchar_t wide[TEXT_MAX_LENGTH];
	const int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, TEXT_MAX_LENGTH);
	if (length <= 1 || !initFactories()) {
		return NULL;
	}

	const UINT32 count = (UINT32)length - 1;
	IDWriteTextLayout *layout = NULL;
	if (FAILED(IDWriteFactory_CreateTextLayout(writeFactory, wide, count, formats[style], width, height, &layout))) {
		return NULL;
	}

	IDWriteTextLayout1 *spaced = NULL;
	if (
		textStyles[style].spacing > 0.f &&
		SUCCEEDED(IDWriteTextLayout_QueryInterface(layout, &IID_IDWriteTextLayout1, (void **)&spaced))) {
		const DWRITE_TEXT_RANGE all = {.startPosition = 0, .length = count};
		(void)IDWriteTextLayout1_SetCharacterSpacing(spaced, 0.f, textStyles[style].spacing, 0.f, all);
		IDWriteTextLayout1_Release(spaced);
	}

	return layout;
}

void canvas_drawText(
	const TextStyle style,
	const char *text,
	const Box box,
	const TextAlign align,
	const Colour colour) {
	// Text is by far the slowest thing to draw, so what is scrolled out of sight is skipped
	if (
		target == NULL || box.bottom + viewOffset.y < 0.f || box.top + viewOffset.y > viewSize.height ||
		box.right + viewOffset.x < 0.f || box.left + viewOffset.x > viewSize.width) {
		return;
	}
	IDWriteTextLayout *layout = createLayout(style, text, box.right - box.left, box.bottom - box.top);
	if (layout == NULL) {
		return;
	}

	static const DWRITE_TEXT_ALIGNMENT alignments[] = {
		[ALIGN_LEFT] = DWRITE_TEXT_ALIGNMENT_LEADING,
		[ALIGN_CENTRE] = DWRITE_TEXT_ALIGNMENT_CENTER,
		[ALIGN_RIGHT] = DWRITE_TEXT_ALIGNMENT_TRAILING,
	};
	(void)IDWriteTextLayout_SetTextAlignment(layout, alignments[align]);
	const D2D1_POINT_2F origin = {.x = box.left, .y = box.top};
	ID2D1RenderTarget_DrawTextLayout(target, origin, layout, getBrush(colour), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
	IDWriteTextLayout_Release(layout);
}

float canvas_measureText(const TextStyle style, const char *text) {
	IDWriteTextLayout *layout = createLayout(style, text, 1e6f, 0.f);
	if (layout == NULL) {
		return 0.f;
	}

	DWRITE_TEXT_METRICS metrics = {0};
	(void)IDWriteTextLayout_GetMetrics(layout, &metrics);
	IDWriteTextLayout_Release(layout);

	return ceilf(metrics.widthIncludingTrailingWhitespace);
}

static float readNumber(const char **cursor) {
	while (**cursor == ' ' || **cursor == ',') {
		++*cursor;
	}
	// SVG packs numbers together, as in "1.5.5-3", and strtof stops where each one ends
	char *end;
	const float value = strtof(*cursor, &end);
	*cursor = end;
	return value;
}

/** Draws SVG path data into `sink`. Only knows the commands our icons use: M, L, C and S. */
static void addPath(ID2D1GeometrySink *sink, const char *path) {
	D2D1_POINT_2F at = {0};
	D2D1_POINT_2F control = {0}; // the last curve's second control point, which S reflects
	bool isOpen = false;
	char command = 'M';
	while (*path != '\0') {
		if ((*path >= 'A' && *path <= 'Z') || (*path >= 'a' && *path <= 'z')) {
			command = *path++;
		}
		const bool isRelative = command >= 'a';
		const char kind = isRelative ? (char)(command - 'a' + 'A') : command;
		const D2D1_POINT_2F previous = at;
		const D2D1_POINT_2F origin = isRelative ? at : (D2D1_POINT_2F){0};

		D2D1_POINT_2F points[3];
		const uint8_t count = kind == 'C' ? 3 : (kind == 'S' ? 2 : 1);
		for (uint8_t i = 0; i < count; ++i) {
			const char *start = path;
			points[i].x = origin.x + readNumber(&path);
			points[i].y = origin.y + readNumber(&path);
			if (path == start) {
				LOG_ERROR("Unreadable icon path at \"%.10s\"", path);
				path = "";
				break;
			}
		}
		at = points[count - 1];

		if (kind == 'M') {
			if (isOpen) {
				ID2D1GeometrySink_EndFigure(sink, D2D1_FIGURE_END_CLOSED);
			}
			ID2D1GeometrySink_BeginFigure(sink, at, D2D1_FIGURE_BEGIN_FILLED);
			isOpen = true;
			control = at;
		} else if (kind == 'L') {
			ID2D1GeometrySink_AddLine(sink, at);
			control = at;
		} else {
			D2D1_BEZIER_SEGMENT curve = {.point1 = points[0], .point2 = points[1], .point3 = at};
			if (kind == 'S') {
				curve.point1 = (D2D1_POINT_2F){.x = 2.f * previous.x - control.x, .y = 2.f * previous.y - control.y};
				curve.point2 = points[0];
			}
			ID2D1GeometrySink_AddBezier(sink, &curve);
			control = curve.point2;
		}
	}
	if (isOpen) {
		ID2D1GeometrySink_EndFigure(sink, D2D1_FIGURE_END_CLOSED);
	}
}

static ID2D1Geometry *getIconPath(const IconId id, const IconShape shape) {
	if (iconPaths[id] == NULL && SUCCEEDED(ID2D1Factory_CreatePathGeometry(factory, &iconPaths[id]))) {
		ID2D1GeometrySink *sink = NULL;
		if (SUCCEEDED(ID2D1PathGeometry_Open(iconPaths[id], &sink))) {
			ID2D1GeometrySink_SetFillMode(sink, shape.isEvenOdd ? D2D1_FILL_MODE_ALTERNATE : D2D1_FILL_MODE_WINDING);
			addPath(sink, shape.path);
			(void)ID2D1GeometrySink_Close(sink);
			ID2D1GeometrySink_Release(sink);
		}
	}

	return (ID2D1Geometry *)iconPaths[id];
}

/** @param thickness - of its outline, or 0 to fill it */
static void drawIcon(const IconId id, const float x, const float y, const float thickness, const Colour colour) {
	if (target == NULL) {
		return;
	}
	const IconShape shape = icons_getShape(id);
	ID2D1Geometry *path = getIconPath(id, shape);
	D2D1_RECT_F bounds;
	if (path == NULL || FAILED(ID2D1Geometry_GetBounds(path, NULL, &bounds))) {
		return;
	}

	// Fits the outline itself, not the box it was drawn in, and centres it
	const float width = bounds.right - bounds.left;
	const float height = bounds.bottom - bounds.top;
	const float scale = fminf((float)shape.width / width, (float)shape.height / height);
	const float scaleX = shape.mirrored ? -scale : scale;
	D2D1_MATRIX_3X2_F previous;
	ID2D1RenderTarget_GetTransform(target, &previous);
	const D2D1_MATRIX_3X2_F transform = {
		._11 = scaleX,
		._22 = scale,
		._31 = previous._31 + x + (float)shape.width * .5f - (bounds.left + width * .5f) * scaleX,
		._32 = previous._32 + y + (float)shape.height * .5f - (bounds.top + height * .5f) * scale,
	};
	ID2D1RenderTarget_SetTransform(target, &transform);
	if (thickness > 0.f) {
		ID2D1RenderTarget_DrawGeometry(target, path, getBrush(colour), thickness / scale, NULL);
	} else {
		ID2D1RenderTarget_FillGeometry(target, path, getBrush(colour), NULL);
	}
	ID2D1RenderTarget_SetTransform(target, &previous);
}

void canvas_drawIcon(const IconId id, const float x, const float y, const Colour colour) {
	drawIcon(id, x, y, 0.f, colour);
}

void canvas_strokeIcon(const IconId id, const float x, const float y, const float thickness, const Colour colour) {
	drawIcon(id, x, y, thickness, colour);
}

// Shrinks the flag to its final size in screen pixels, which looks far smoother than Direct2D's own scaling
static HRESULT loadFlag(IStream *stream, const float size, ID2D1Bitmap **outBitmap, D2D1_SIZE_F *outSize) {
	IWICBitmapDecoder *decoder = NULL;
	IWICBitmapFrameDecode *frame = NULL;
	IWICFormatConverter *converter = NULL;
	IWICBitmapScaler *scaler = NULL;
	HRESULT result = IWICImagingFactory_CreateDecoderFromStream(
		imagingFactory,
		stream,
		NULL,
		WICDecodeMetadataCacheOnDemand,
		&decoder);
	if (SUCCEEDED(result)) {
		result = IWICBitmapDecoder_GetFrame(decoder, 0, &frame);
	}
	if (SUCCEEDED(result)) {
		result = IWICImagingFactory_CreateFormatConverter(imagingFactory, &converter);
	}
	if (SUCCEEDED(result)) {
		result = IWICFormatConverter_Initialize(
			converter,
			(IWICBitmapSource *)frame,
			&GUID_WICPixelFormat32bppPBGRA,
			WICBitmapDitherTypeNone,
			NULL,
			0.,
			WICBitmapPaletteTypeCustom);
	}
	if (SUCCEEDED(result)) {
		result = IWICImagingFactory_CreateBitmapScaler(imagingFactory, &scaler);
	}
	UINT width = 0;
	UINT height = 0;
	if (SUCCEEDED(result)) {
		result = IWICBitmapFrameDecode_GetSize(frame, &width, &height);
	}
	if (SUCCEEDED(result)) {
		const float scale = size / (float)max(width, height);
		width = (UINT)max(lroundf((float)width * scale), 1);
		height = (UINT)max(lroundf((float)height * scale), 1);
		*outSize = (D2D1_SIZE_F){.width = (float)width / pixelsPerDip, .height = (float)height / pixelsPerDip};
		result = IWICBitmapScaler_Initialize(
			scaler,
			(IWICBitmapSource *)converter,
			width,
			height,
			WICBitmapInterpolationModeFant);
	}
	if (SUCCEEDED(result)) {
		const D2D1_BITMAP_PROPERTIES properties = {
			.pixelFormat = {.format = DXGI_FORMAT_B8G8R8A8_UNORM, .alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED},
			.dpiX = 96.f * pixelsPerDip,
			.dpiY = 96.f * pixelsPerDip,
		};
		result = ID2D1RenderTarget_CreateBitmapFromWicBitmap(target, (IWICBitmapSource *)scaler, &properties, outBitmap);
	}

	if (scaler != NULL) {
		IWICBitmapScaler_Release(scaler);
	}
	if (converter != NULL) {
		IWICFormatConverter_Release(converter);
	}
	if (frame != NULL) {
		IWICBitmapFrameDecode_Release(frame);
	}
	if (decoder != NULL) {
		IWICBitmapDecoder_Release(decoder);
	}
	return result;
}

// Fits the flag into a square and centres it.
// shortcut: decodes the flag on every paint, cache the bitmaps once the results table draws them by the hundred

static FlagSlot *getFlag(const char *nationCode, const float size) {
	const float pixels = roundf(size * pixelsPerDip);
	uint64_t key = (uint64_t)pixels;
	for (const char *letter = nationCode; *letter != '\0' && letter < nationCode + 6; ++letter) {
		key = key << 8 | (uint8_t)*letter;
	}
	FlagSlot *slot = &flagSlots[key * 0x9E3779B97F4A7C15u >> 55];
	if (slot->key == key) {
		return slot;
	}
	if (slot->bitmap != NULL) {
		ID2D1Bitmap_Release(slot->bitmap);
	}
	*slot = (FlagSlot){.key = key}; // which stays if there is no such flag

	wchar_t name[16];
	(void)swprintf(name, ARRAYSIZE(name), L"FLAG_%hs", nationCode);
	HRSRC resource = FindResourceW(NULL, name, (LPCWSTR)RT_RCDATA);
	HGLOBAL loaded = resource != NULL ? LoadResource(NULL, resource) : NULL;
	IWICStream *stream = NULL;
	if (loaded == NULL || FAILED(IWICImagingFactory_CreateStream(imagingFactory, &stream))) {
		return slot;
	}
	if (SUCCEEDED(IWICStream_InitializeFromMemory(stream, LockResource(loaded), SizeofResource(NULL, resource)))) {
		(void)loadFlag((IStream *)stream, pixels, &slot->bitmap, &slot->size);
	}
	IWICStream_Release(stream);
	return slot;
}

void canvas_drawFlag(const char *nationCode, const float x, const float y, const float size) {
	if (target == NULL) {
		return;
	}
	const FlagSlot *flag = getFlag(nationCode, size);
	if (flag->bitmap == NULL) {
		return;
	}
	// On whole screen pixels, or it blurs
	const float left = roundf((x + (size - flag->size.width) * .5f) * pixelsPerDip) / pixelsPerDip;
	const float top = roundf((y + (size - flag->size.height) * .5f) * pixelsPerDip) / pixelsPerDip;
	const D2D1_RECT_F place = {
		.left = left,
		.top = top,
		.right = left + flag->size.width,
		.bottom = top + flag->size.height,
	};
	ID2D1RenderTarget_DrawBitmap(target, flag->bitmap, &place, 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL);
}
