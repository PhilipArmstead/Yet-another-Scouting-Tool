// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// For the tests of the native windows

#include "app/helpers/formatter.h"
#include "app/helpers/vector.h"
#include "app/ui/canvas.h"
#include "app/ui/native-window.h"

#include <stdio.h>
#include <windows.h>

GameContext gameContext = {0};

#define CHECK(condition)                                      \
	do {                                                        \
		if (!(condition)) {                                       \
			fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
			++failures;                                             \
		}                                                         \
	} while (0)

static int failures = 0;

typedef struct {
	int width;
	int height;
	uint32_t *pixels; // 0x00RRGGBB
	HBITMAP bitmap;
	HDC dc;
} Picture;

// WM_PRINT would draw the controls too, but offset by the window's frame
static void drawChildren(HWND window, HDC target) {
	for (HWND child = GetWindow(window, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
		if (!(GetWindowLongW(child, GWL_STYLE) & WS_VISIBLE)) {
			continue;
		}
		RECT place;
		RECT client;
		POINT corner = {0};
		GetClientRect(child, &client);
		MapWindowPoints(child, window, &corner, 1);
		SetRect(&place, corner.x, corner.y, corner.x + client.right, corner.y + client.bottom);
		HDC dc = CreateCompatibleDC(target);
		HBITMAP bitmap = CreateCompatibleBitmap(target, client.right, client.bottom);
		SelectObject(dc, bitmap);
		SendMessageW(child, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT | PRF_ERASEBKGND);
		drawChildren(child, dc);
		BitBlt(target, place.left, place.top, client.right, client.bottom, dc, 0, 0, SRCCOPY);
		DeleteDC(dc);
		DeleteObject(bitmap);
	}
}

// Draws the window as it would look on screen, wherever it is and whatever covers it
static Picture takePicture(HWND window) {
	RECT client;
	GetClientRect(window, &client);
	Picture picture = {.width = client.right, .height = client.bottom, .dc = CreateCompatibleDC(NULL)};
	const BITMAPINFO info = {
		.bmiHeader = {
			.biSize = sizeof(BITMAPINFOHEADER),
			.biWidth = picture.width,
			.biHeight = -picture.height,
			.biPlanes = 1,
			.biBitCount = 32,
		},
	};
	void *bits = NULL;
	picture.bitmap = CreateDIBSection(picture.dc, &info, DIB_RGB_COLORS, &bits, NULL, 0);
	picture.pixels = bits;
	SelectObject(picture.dc, picture.bitmap);
	SendMessageW(window, WM_PRINTCLIENT, (WPARAM)picture.dc, PRF_CLIENT);
	drawChildren(window, picture.dc);
	GdiFlush();
	return picture;
}

static void freePicture(const Picture *picture) {
	DeleteDC(picture->dc);
	DeleteObject(picture->bitmap);
}

static int countPixels(const Picture *picture, const Colour colour) {
	int count = 0;
	for (int i = 0; i < picture->width * picture->height; ++i) {
		count += (picture->pixels[i] & 0xffffff) == colour >> 8;
	}
	return count;
}

// Given a directory, the test leaves its pictures there to be looked at
static void savePicture(const Picture *picture, const char *directory, const char *name) {
	if (directory == NULL) {
		return;
	}
	char path[MAX_PATH];
	snprintf(path, sizeof(path), "%s/%s.bmp", directory, name);
	FILE *file = fopen(path, "wb");
	if (file == NULL) {
		return;
	}
	const DWORD size = (DWORD)(picture->width * picture->height) * 4;
	const BITMAPINFOHEADER info = {sizeof(info), picture->width, -picture->height, 1, 32, BI_RGB, size, 0, 0, 0, 0};
	const DWORD offset = sizeof(BITMAPFILEHEADER) + sizeof(info);
	const BITMAPFILEHEADER header = {.bfType = 0x4D42, .bfSize = offset + size, .bfOffBits = offset};
	fwrite(&header, sizeof(header), 1, file);
	fwrite(&info, sizeof(info), 1, file);
	fwrite(picture->pixels, size, 1, file);
	fclose(file);
}

static NativeWindow *getNewestWindow(void) {
	return gameContext.windows[vector_length(gameContext.windows) - 1].data;
}

static void setTheme(const bool isDark) {
	gameContext.options.darkMode = isDark;
	formatter_init();
}
