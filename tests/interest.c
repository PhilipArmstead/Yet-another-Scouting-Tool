// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/helpers/interest.h"
#include "app/helpers/vector.h"
#include "app/types.h"

#include <stdio.h>

GameContext gameContext;

// Not assert(), which Release builds compile out
#define CHECK_SCORE(actual, expected)                                                       \
	do {                                                                                      \
		const int32_t score = (actual);                                                         \
		if (score != (expected)) {                                                              \
			fprintf(stderr, "line %d: %s is %d, not %d\n", __LINE__, #actual, score, (expected)); \
			++failures;                                                                           \
		}                                                                                       \
	} while (0)

static const Date today = {.days = 100, .year = 2027};

// A 17-year-old squad player, so his ability doesn't count towards a transfer and only what a test sets does
static Player makePlayer(void) {
	Player player = {
		.uid = 1,
		.personAddress = 0x1000,
		.clubIndex = 1,
		.previousClubIndex = -1,
		.age = 17,
		.ca = 100,
		.pa = 100,
		.contractType = 1,
		.appearances = 50,
		.shownStatus = 4,
		.playingTime = 50,
		.currentReputation = 1000,
		.worldReputation = 1000,
		.joined = {.days = 1, .year = 2024},
		.contractStart = {.days = 1, .year = 2024},
		.contractEnd = {.days = 180, .year = 2030},
	};
	player.attributes[ATTR_LOY] = 50;
	player.attributes[ATTR_DET] = player.attributes[ATTR_CON] = 50;
	player.attributes[ATTR_NAT] = player.attributes[ATTR_IMP] = 50;
	return player;
}

static Club makeClub(const uint64_t address, const uint16_t reputation, const uint16_t divisionReputation) {
	return (Club){
		.address = address,
		.reputation = reputation,
		.divisionReputation = divisionReputation,
		.divisionAddress = divisionReputation,
		.squadStrength = 22000,
		.playingStyle = -1,
	};
}

static int32_t getScore(
	const Player *player,
	const Club *from,
	const Club *to,
	const ManagedClub *managedClub,
	const bool isLoan) {
	const Nation england = {.continentId = 3, .regionId = 14};
	const Offer offer = {
		.player = player,
		.nation = &england,
		.from = from,
		.fromNation = &england,
		.to = to,
		.toNation = &england,
		.managedClub = managedClub,
		.today = today,
		.isLoan = isLoan,
	};
	return interest_getScore(&offer, interest_getStatus(player));
}

int main(void) {
	int failures = 0;
	ManagedClub managedClub = {.clubIndex = 0, .latestStyle = -1};

	// Club reputation: Blackburn to Chelsea and back
	const Club blackburn = makeClub(1, 5260, 0);
	const Club chelsea = makeClub(2, 8437, 0);
	Player player = makePlayer();
	CHECK_SCORE(getScore(&player, &blackburn, &chelsea, &managedClub, false), 9531);
	CHECK_SCORE(getScore(&player, &chelsea, &blackburn, &managedClub, false), -47655);

	// His own reputation counts against a smaller club, and twice as much for a loan
	player.worldReputation = 6000;
	const Club derby = makeClub(3, 5260, 0);
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), -4440);
	player.age = 22;
	player.ca = 95; // Exactly as good as the squad, after the 5% off for being better known than the club
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, true), -8880);

	// League reputation
	const Club laLiga = makeClub(4, 5260, 161);
	const Club premierLeague = makeClub(5, 5260, 185);
	Club championship = makeClub(6, 5260, 135);
	championship.divisionLevel = 1;
	player = makePlayer();
	CHECK_SCORE(getScore(&player, &laLiga, &premierLeague, &managedClub, false), 7200);
	CHECK_SCORE(getScore(&player, &premierLeague, &laLiga, &managedClub, false), -9600);
	CHECK_SCORE(getScore(&player, &championship, &premierLeague, &managedClub, false), 23100);
	player.ca = 50; // Not good enough for his own club, so the league doesn't matter to him
	CHECK_SCORE(getScore(&player, &championship, &premierLeague, &managedClub, false), 0);

	// Ability: 10 CA better than the squad, doubled for a player as well known as the club
	player = makePlayer();
	player.age = 27;
	player.ca = 110;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), 4 * (22000 - 24200));
	player.currentReputation = 5260;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), 4 * 2 * (22000 - 24200));

	// Recent form moves his ability by up to an eighth, but only half as far upwards from the age of 30
	player.currentReputation = 1000;
	player.form = 0.5f;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), 4 * (22000 - 24200 - 3025));
	player.age = 30;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), 4 * (22000 - 24200 - 1512));
	player.form = -0.5f;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), 4 * (22000 - 24200 + 3025));
	player.isRetiring = true;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), 4 * (22000 - 24200 + 3025) / 10);

	// Staff take off up to 3 CA (2 at this level) if he doesn't suit the playing style
	player = makePlayer();
	player.age = 27;
	player.ca = 98;
	managedClub.latestStyle = 0;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), 4 * (22000 - 220 * 96));
	managedClub.latestStyle = -1;
	player.ca = 100;

	// A youngster likes a loan to a club that plays like his own
	player.age = 23;
	Club similar = blackburn;
	Club parent = derby;
	similar.playingStyle = parent.playingStyle = 1;
	CHECK_SCORE(getScore(&player, &parent, &similar, &managedClub, true) -
								getScore(&player, &derby, &blackburn, &managedClub, true),
							2 * 1000);
	player.age = 27;

	// Title race: twice his reputation for each level down, but not from two divisions away
	managedClub.isTitleLikely = true;
	Club leagueTwo = makeClub(7, 5260, 0);
	Club leagueOne = makeClub(8, 5260, 0);
	leagueTwo.divisionLevel = 3;
	leagueOne.divisionLevel = 2;
	CHECK_SCORE(getScore(&player, &leagueOne, &leagueTwo, &managedClub, false), 6 * 1000);
	CHECK_SCORE(getScore(&player, &leagueOne, &leagueTwo, &managedClub, true), 0);
	leagueOne.divisionLevel = 1;
	CHECK_SCORE(getScore(&player, &leagueOne, &leagueTwo, &managedClub, false), 0);
	managedClub.isTitleLikely = false;

	// A youngster who looks better than the squad won't leave unless he's for sale
	player = makePlayer();
	player.perceivedPotential = 111;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), INTEREST_REFUSES);
	player.perceivedPotential = 110;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), 0);

	// Just joined: 240 days ago, with loyalty 10, for the playing time he has now
	player = makePlayer();
	player.joined = player.contractStart = (Date){.days = 225, .year = 2026};
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), -(250 - 240 + 1) * 10 * 4 * 100);

	// Transfer listed: his reputation doubled, and a quarter more after 30 days. Ability counts too once he's listed
	player = makePlayer();
	player.ca = 106;
	player.contractFlags = CONTRACT_FLAG_TRANSFER_LISTED;
	player.listed = (Date){.days = 90, .year = 2027};
	const int32_t recentlyListed = getScore(&player, &derby, &blackburn, &managedClub, false);
	player.listed.days = 70;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false) - recentlyListed, 500);

	// Refusals
	player = makePlayer();
	player.clubLiking = -50;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), INTEREST_REFUSES);
	player.clubLiking = 100;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), 5 * 100 * 20);
	player = makePlayer();
	player.hasClubPlan = true;
	player.careerPlanScore = -120000;
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), INTEREST_REFUSES);
	player = makePlayer();
	vector_push(managedClub.fierceRivals, derby.address);
	CHECK_SCORE(getScore(&player, &derby, &blackburn, &managedClub, false), INTEREST_REFUSES);
	CHECK_SCORE(getScore(&player, &chelsea, &chelsea, &managedClub, false), 0);
	vector_push(managedClub.dislikedPeople, player.personAddress);
	CHECK_SCORE(getScore(&player, &chelsea, &chelsea, &managedClub, false), INTEREST_REFUSES);
	vector_free(managedClub.fierceRivals);
	vector_free(managedClub.dislikedPeople);

	// Levels: at Temperament 20 he refuses at -6000, at 1 he refuses at -8850, and loans need half of everything
	player = makePlayer();
	player.attributes[ATTR_TEM] = 100;
	const struct {
		int32_t score;
		InterestLevel level;
	} levels[] = {
		{INTEREST_NONE, INTEREST_LEVEL_NONE},
		{INTEREST_REFUSES, INTEREST_LEVEL_REFUSES},
		{-6000, INTEREST_LEVEL_REFUSES},
		{-5998, INTEREST_LEVEL_WILL_TALK},
		{5998, INTEREST_LEVEL_WILL_TALK},
		{6000, INTEREST_LEVEL_INTERESTED},
		{11000, INTEREST_LEVEL_VERY_INTERESTED},
		{31000, INTEREST_LEVEL_EXTREMELY_INTERESTED},
	};
	for (size_t i = 0; i < sizeof(levels) / sizeof(levels[0]); ++i) {
		player.transferInterest = levels[i].score;
		player.loanInterest = levels[i].score == INTEREST_NONE ? INTEREST_NONE : levels[i].score / 2;
		CHECK_SCORE((int32_t)interest_getLevel(&player, false), (int32_t)levels[i].level);
		CHECK_SCORE((int32_t)interest_getLevel(&player, true), (int32_t)levels[i].level);
	}
	player.attributes[ATTR_TEM] = 5;
	player.transferInterest = -8849;
	CHECK_SCORE((int32_t)interest_getLevel(&player, false), INTEREST_LEVEL_WILL_TALK);
	player.transferInterest = -8850;
	CHECK_SCORE((int32_t)interest_getLevel(&player, false), INTEREST_LEVEL_REFUSES);

	// Nobody is scored without a club, and the user's own players never are
	Club clubs[] = {chelsea, blackburn};
	Player players[] = {makePlayer(), makePlayer(), makePlayer()};
	players[1].clubIndex = 0;
	players[2].clubIndex = -1;
	gameContext.clubs = clubs;
	gameContext.clubCount = 2;
	gameContext.currentDate = (DateTime){.days = today.days, .year = today.year};
	gameContext.managedClub.clubIndex = -1;
	interest_update(players, 3);
	CHECK_SCORE(players[0].transferInterest, INTEREST_NONE);
	gameContext.managedClub.clubIndex = 0;
	interest_update(players, 3);
	CHECK_SCORE(players[0].transferInterest, 9531);
	CHECK_SCORE(players[1].transferInterest, INTEREST_NONE);
	CHECK_SCORE(players[2].transferInterest == INTEREST_NONE, 0);
	CHECK_SCORE(players[2].loanInterest, INTEREST_NONE);

	return failures != 0;
}
