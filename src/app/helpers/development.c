// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "development.h"

#include "app/entities.h"
#include "types/position.h"

#include <math.h>

// For players without a club, or before the clubs are cached
#define DEFAULT_TRAINING_FACILITIES 5
// The game ages keepers two years later
#define GOALKEEPER_EXTRA_YEARS 2

static uint8_t getTrainingFacilities(const Player *player) {
	const Club *club = entities_getClub(player->clubIndex);
	return club != NULL && club->trainingFacilities > 0 ? club->trainingFacilities : DEFAULT_TRAINING_FACILITIES;
}

/**
 * The highest CA the player can grow to: his PA, unless the game caps him at a share of it. A cap never
 * lowers CA, so a player already above his is held where he is.
 */
uint8_t getAbilityCeiling(const Player *player) {
	// Indexed by tier; 0 hasn't been rolled yet and 5 has no cap
	static const float tierCaps[] = { 1.f, 0.7f, 0.75f, 0.85f, 0.95f, 1.f };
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

/**
 * Estimated chance (0-1) of the player's CA getting within 5% of his ceiling before he stops growing, given
 * average coaching, his club's training facilities, and moderate playing time once he's too old for the
 * match experience the game credits to youngsters. A probit fitted to simulated careers of 220 players (20 each)
 * run through FM24's own development routine. Ambition and Determination added nothing to the fit.
 */
float getPotentialChance(const Player *player) {
	const uint8_t ceiling = getAbilityCeiling(player);
	const float needed = 0.95f * (float)ceiling - (float)player->ca;
	if (needed <= 0.f) {
		return 1.f;
	}

	// The game starts and ends a late bloomer's growth later
	const int lateYears = player->isLateBloomer ? (int)(player->uid % 4) + 1 : 0;
	const bool isGoalkeeper = player->positions[POSITION_CODE_GK] >= MINIMUM_POSITIONAL_PROFICIENCY;
	const int lastAge = 30 + lateYears / 2 + (isGoalkeeper ? GOALKEEPER_EXTRA_YEARS : 0);

	const int daysSinceBirthday = (gameContext.currentDate.days - player->dateOfBirth.days + 365) % 365;
	const float age = (float)player->age + (float)daysSinceBirthday / 365.f;
	const float yearsLeft = (float)lastAge - age;
	if (yearsLeft <= 0.f) {
		return 0.f;
	}

	const float score = -2.532f
		- 0.5585f * sqrtf(needed)
		+ 0.790f * logf(yearsLeft)
		+ 0.3805f * fmaxf(20.f + (float)lateYears - age, 0.f)
		// A capped player is aiming below his PA, and the game sometimes lifts the cap for a month
		+ 0.0420f * (float)(player->pa > ceiling ? player->pa - ceiling : 0)
		+ 0.0796f * (float)getTrainingFacilities(player)
		+ 0.1054f * (float)(player->attributes[ATTR_PRO] / 5);
	return 0.5f * erfcf(-score / 1.41421356f);
}
