// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <wchar.h>

#define TEXT_FOLD_LENGTH 256

/**
 * Finds names by the start of their words: "man u" finds "Manchester United". Case never matters, and
 * plain letters find accented ones, though not the other way around.
 *
 * The query is folded once and then matched against any number of names.
 */
void text_foldQuery(const char *query, wchar_t out[TEXT_FOLD_LENGTH]);
bool text_matches(const wchar_t *foldedQuery, const char *name);
