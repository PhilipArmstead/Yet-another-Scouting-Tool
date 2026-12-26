// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/types.h"


uint64_t manager_readPointer(uint64_t address);

/** The human manager's object, or 0 if there isn't one. */
uint64_t manager_getAddress(void);

/** The style a team has used most in its last 15 matches, from 0 to 3, or -1 if it can't tell. */
int8_t manager_readPlayingStyle(uint64_t team);

/** Finds the club the human manages, replacing whatever `managedClub` held. Its clubIndex is -1 if there is none. */
void manager_readClub(ManagedClub *managedClub);

/** Reads live which cached club the human manages now, or -1 if there is none. */
int64_t manager_getClubIndex(void);
