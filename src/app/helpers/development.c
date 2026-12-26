// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "development.h"

#include "app/entities.h"
#include "types/position.h"

#include <stddef.h>

#include <math.h>

// For players without a club, or before the clubs are cached
#define DEFAULT_TRAINING_FACILITIES 5
// The game ages keepers two years later
#define GOALKEEPER_EXTRA_YEARS 2

enum ContractType {
	CONTRACT_FULL_TIME = 1,
	CONTRACT_YOUTH = 3
};

static uint8_t getTrainingFacilities(const Player *player) {
	const Club *club = entities_getClub(player->trainingClubIndex);
	return club != NULL && club->trainingFacilities > 0 ? club->trainingFacilities : DEFAULT_TRAINING_FACILITIES;
}

/**
 * The highest CA the player can grow to: his PA, unless the game caps him at a share of it. A cap never
 * lowers CA, so a player already above his is held where he is.
 */
uint8_t getAbilityCeiling(const Player *player) {
	// Indexed by tier; 0 hasn't been rolled yet and 5 has no cap
	static const float tierCaps[] = {1.f, 0.7f, 0.75f, 0.85f, 0.95f, 1.f};
	const int ambition = player->attributes[ATTR_AMB] / 5;
	const int professionalism = player->attributes[ATTR_PRO] / 5;

	// These players break through their cap every month
	if (player->pa >= 180 && professionalism >= 15 && getTrainingFacilities(player) >= 17) {
		return player->pa;
	}

	float cap = player->abilityCapTier < sizeof(tierCaps) / sizeof(*tierCaps) ? tierCaps[player->abilityCapTier] : 1.f;
	const int lowest = ambition < professionalism ? ambition : professionalism;
	if (lowest <= 3) {
		const float personalityCap = ambition <= 1 && professionalism <= 1 ? 0.6f : 0.6f + 0.1f * (float)lowest;
		cap = fminf(cap, personalityCap);
	}

	// The nudge stops an exact product such as 0.7 * 100 from truncating to one less
	const uint8_t ceiling = (uint8_t)(cap * (float)player->pa + 0.001f);
	return ceiling > player->ca ? ceiling : player->ca;
}

static bool isGoalkeeper(const Player *player) {
	return player->positions[POSITION_CODE_GK] >= MINIMUM_POSITIONAL_PROFICIENCY;
}

/**
 * The CA that growth stops at because of his club's and league's reputation, worked out the way the game does.
 * Unlike the cap in getAbilityCeiling(), a transfer changes it.
 * shortcut: the game uses some B and youth teams' own reputation, read it once the conditions are known
 */
static int getReputationCeiling(const Player *player) {
	const Club *club = entities_getClub(player->trainingClubIndex);
	if (club == NULL || club->reputation == 0) {
		return player->pa;
	}

	const int facilities = getTrainingFacilities(player);
	const bool isLesserNation = club->nationTier >= 3;
	int divisor = 105;
	if (!isLesserNation && (isGoalkeeper(player) || club->reputation >= 6000)) {
		divisor = 80;
	} else if (isLesserNation && facilities < 15) {
		divisor = 115;
	}

	const int bonus = (club->reputation / 2 + 25 * club->leagueReputation) / divisor;
	int ceiling = player->pa / 2 + (bonus > 10 ? bonus : 10);
	if (isLesserNation && facilities < 15 && ceiling > facilities + 110) {
		ceiling = facilities + 110;
	}

	// Part-time, amateur and non-contract players are held lower still
	if (player->contractType != CONTRACT_FULL_TIME && player->contractType != CONTRACT_YOUTH) {
		const int professionalism = player->attributes[ATTR_PRO] / 5;
		const int allowance = professionalism >= 15 ? 50 : professionalism >= 8 ? 30
																																						: 15;
		const int half = ceiling / 2;
		ceiling = half + (half < allowance ? half : allowance);
	}

	return ceiling < player->pa ? ceiling : player->pa;
}

/**
 * Estimated chance (0-1) of the player's CA getting within 5% of his ceiling before he stops growing, if he stays
 * at his club, keeps playing as much as he does now, and has average coaching. A probit fitted to simulated careers
 * of 416 players (20 each) run through FM24's own development routine. Ambition and Determination added nothing.
 */
float getPotentialChance(const Player *player) {
	const uint8_t ceiling = getAbilityCeiling(player);
	const float target = 0.95f * (float)ceiling;
	const float needed = target - (float)player->ca;
	if (needed <= 0.f) {
		return 1.f;
	}

	// The game starts and ends a late bloomer's growth later
	const int lateYears = player->isLateBloomer ? (int)(player->uid % 4) + 1 : 0;
	const int lastAge = 30 + lateYears / 2 + (isGoalkeeper(player) ? GOALKEEPER_EXTRA_YEARS : 0);

	const int daysSinceBirthday = (gameContext.currentDate.days - player->dateOfBirth.days + 365) % 365;
	const float age = (float)player->age + (float)daysSinceBirthday / 365.f;
	const float yearsLeft = (float)lastAge - age;
	if (yearsLeft <= 0.f) {
		return 0.f;
	}

	// How far short of the target his club's reputation stops him; more than 30 makes no difference
	const float shortfall = fminf(fmaxf(target - (float)getReputationCeiling(player), 0.f), 30.f);
	// Playing time starts to matter at 18 and counts fully from 21. The game never treats a keeper's as below 20.
	const float playingTime = (float)(isGoalkeeper(player) && player->playingTime < 20 ? 20 : player->playingTime) / 100.f;
	const float playingTimeShare = fminf(fmaxf((age - (float)lateYears - 18.f) / 3.f, 0.f), 1.f);

	const float score = -2.4249f - 0.4838f * sqrtf(needed) - 0.5242f * sqrtf(shortfall) + 0.9700f * logf(yearsLeft) + 0.1784f * fmaxf(20.f + (float)lateYears - age, 0.f) + 0.6746f * playingTimeShare * playingTime
											// A capped player is aiming below his PA, and the game sometimes lifts the cap for a month
											+ 0.0370f * (float)(player->pa > ceiling ? player->pa - ceiling : 0) + 0.0421f * (float)getTrainingFacilities(player) + 0.1317f * (float)(player->attributes[ATTR_PRO] / 5);
	return 0.5f * erfcf(-score / 1.41421356f);
}
