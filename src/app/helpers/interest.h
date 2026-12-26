// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "types/entities.h"


// Stored for the user's own players, and for loans of players without a club. Never show it.
#define INTEREST_NONE INT32_MIN
// The lowest real score: the player won't discuss it
#define INTEREST_REFUSES (-100000)

typedef enum InterestLevel {
	INTEREST_LEVEL_NONE = 0, // it doesn't apply
	INTEREST_LEVEL_REFUSES,
	INTEREST_LEVEL_WILL_TALK,
	INTEREST_LEVEL_INTERESTED,
	INTEREST_LEVEL_VERY_INTERESTED,
	INTEREST_LEVEL_EXTREMELY_INTERESTED,
} InterestLevel;

typedef struct {
	const Player *player;
	const Nation *nation; // the player's
	const Club *from;			// his last club if he's unemployed; may be NULL
	const Nation *fromNation;
	const Club *to;
	const Nation *toNation;
	const ManagedClub *managedClub; // `to` again, as the game stores it
	Date today;
	bool isLoan;
} Offer;

/** The playing time he has now, on the game's scale from 1 (surplus) to 10 (star player). */
uint8_t interest_getStatus(const Player *player);

/** How keen the player is on the offer, using the game's own formula. `status` is the playing time offered. */
int32_t interest_getScore(const Offer *offer, uint8_t status);

/** What his score means, by the limits the game's own player search uses. */
InterestLevel interest_getLevel(const Player *player, bool isLoan);

/** The level's name, or an empty string if it doesn't apply. */
const char *interest_getLevelName(InterestLevel level);

/** Fills in transferInterest and loanInterest for every player. Needs the clubs, nations and managed club. */
void interest_update(Player *players, uint64_t playerCount);
