// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/types.h"


/**
 * The players the user has starred, and a monthly record of how each one develops. Each career has a file of its
 * own in the app's folder. Only for the main thread.
 */

/** Loads the career's favourites, unless they already are. There are none, and none can be added, without a career. */
void favourites_open(Career career);

bool favourites_contains(uint32_t uid);

/** Adds the player, with a first snapshot, or removes him. @returns false if that couldn't be saved */
bool favourites_toggle(const Player *player);

/**
 * Saves a snapshot of every favourite whose last one is at least a month old, and forgets the players who were
 * removed six months ago. Call it when the players have just been cached.
 */
void favourites_update(void);
