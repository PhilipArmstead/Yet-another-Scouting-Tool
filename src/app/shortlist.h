// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdint.h>


/** Unique IDs of every player on the human's shortlists, sorted and de-duplicated. A vector; free with vector_free. */
uint32_t *shortlist_readPlayerUids(void);
