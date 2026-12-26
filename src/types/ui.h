// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "types/gtk-widgets.h"

typedef struct {
	GtkEntryBuffer *minAge;
	GtkEntryBuffer *maxAge;
	GtkEntryBuffer *minCA;
	GtkEntryBuffer *maxCA;
	GtkEntryBuffer *minPA;
	GtkEntryBuffer *maxPA;
	GtkEntryBuffer *minRating;
	GtkEntryBuffer *maxRating;
} FilterBuffer;
