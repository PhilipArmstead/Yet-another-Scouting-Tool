// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/maths.h"

#include <stdbool.h>


// printNumber grows the string in place and printCurrency prefixes it, so callers of either must
// size for the result, not the input: 20 digits of uint64 (or 19 plus a sign), six separators,
// the two bytes of UTF-8 £, and the terminator.
#define FORMATTER_NUMBER_SIZE 32

// The write is bounded by this, but passing anything smaller is still a stack overflow.
#define FORMATTER_RATING_PLAIN_SIZE 16

void formatter_init(void);
void formatter_printNumber(char *outString);
void formatter_printCurrency(char *outString);
void formatter_formatRatingPlain(float rating, char *outString);
RGB formatter_qualityColour(uint8_t value);
RGB formatter_ratingColour(float rating);
