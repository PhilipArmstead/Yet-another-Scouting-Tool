// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/types.h"
#include "types/search.h"

/** Takes the filters from the window's controls, and blanks those that make no sense. */
void playerSearch_readFilters(void);
/** Shows how many results there are and which filters they are for. */
void playerSearch_showResults(void);
/** Offers the clubs that match what has been typed. */
void playerSearch_showClubs(const ClubMatch *matches, uint64_t count);
