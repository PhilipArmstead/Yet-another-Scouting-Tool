// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/types.h"


/** Finds the nations whose name or code matches, in the order of their names. @returns how many */
uint64_t nationalitySearch_find(const char *searchValue, uint64_t indices[NATIONALITY_SEARCH_LIMIT]);
