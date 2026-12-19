// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/types.h"
#include "app/helpers/development.h"

#include <math.h>
#include <stdio.h>

// Not assert(), which Release builds compile out
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (0)

GameContext gameContext;

static Player makePlayer(const uint8_t age, const uint8_t ca, const uint8_t pa, const uint8_t tier) {
	Player player = { .age = age, .ca = ca, .pa = pa, .abilityCapTier = tier, .clubIndex = 0, .uid = 3 };
	player.attributes[ATTR_AMB] = 60;
	player.attributes[ATTR_DET] = 60;
	player.attributes[ATTR_PRO] = 60;
	return player;
}

int main(void) {
	int failures = 0;
	Club club = { .trainingFacilities = 16 };
	gameContext.clubs = &club;
	gameContext.clubCount = 1;

	// Caps
	static const uint8_t ceilings[] = { 166, 116, 124, 141, 157, 166 };
	for (uint8_t tier = 0; tier <= 5; ++tier) {
		const Player player = makePlayer(17, 60, 166, tier);
		CHECK(getAbilityCeiling(&player) == ceilings[tier]);
	}
	Player player = makePlayer(17, 60, 100, 1);
	CHECK(getAbilityCeiling(&player) == 70);
	player = makePlayer(25, 130, 166, 1);
	CHECK(getAbilityCeiling(&player) == 130);
	CHECK(getPotentialChance(&player) == 1.f);
	player = makePlayer(17, 60, 100, 5);
	player.attributes[ATTR_AMB] = 10;
	CHECK(getAbilityCeiling(&player) == 80);
	player = makePlayer(17, 90, 180, 1);
	player.attributes[ATTR_PRO] = 75;
	CHECK(getAbilityCeiling(&player) == 126);
	club.trainingFacilities = 17;
	CHECK(getAbilityCeiling(&player) == 180);

	// Chances
	player = makePlayer(33, 120, 150, 5);
	CHECK(getPotentialChance(&player) == 0.f);
	const Player young = makePlayer(17, 110, 160, 5);
	const Player older = makePlayer(22, 110, 160, 5);
	Player late = older;
	late.isLateBloomer = true;
	CHECK(getPotentialChance(&young) > getPotentialChance(&older));
	CHECK(getPotentialChance(&late) > getPotentialChance(&older));
	Player freeAgent = older;
	freeAgent.clubIndex = -1;
	CHECK(getPotentialChance(&freeAgent) < getPotentialChance(&older));

	Player dedicated = older;
	dedicated.attributes[ATTR_PRO] = 90;
	CHECK(getPotentialChance(&dedicated) > getPotentialChance(&older));
	// Worked by hand: 42 CA needed, 13 years left, 3 years under 20, facilities 17, Professionalism 12
	CHECK(fabsf(getPotentialChance(&young) - 0.357f) < 0.001f);

	return failures != 0;
}
