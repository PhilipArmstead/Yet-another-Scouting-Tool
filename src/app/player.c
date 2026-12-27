// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "player.h"
#include "app/constants.h"
#include "app/helpers/game.h"
#include "app/helpers/ratings.h"
#include "app/helpers/vector.h"
#include "app/injury-names.h"
#include "app/maths.h"
#include "app/mocks.h"
#include "core/logger.h"
#include "platform/platform.h"

#include <math.h>


extern GameContext gameContext;

static bool isPlayerAlsoStaff(void *handle, uint64_t playerAddress);
static bool isPersonAlsoStaff(void *handle, uint64_t personAddress);
static bool isPlayerValid(void *handle, uint64_t personAddress);
static bool isPersonValid(void *handle, uint64_t personAddress);
static uint64_t getPlayerAddressFromPersonAddress(void *handle, uint64_t personAddress);
static inline void getPersonName(void *handle, uint8_t pointer[8], char str[PERSON_COMMON_NAME_LENGTH]);
static inline void getPersonForename(void *handle, uint64_t attributeBase, char str[PERSON_COMMON_NAME_LENGTH]);
static inline void getPersonSurname(void *handle, uint64_t attributeBase, char str[PERSON_COMMON_NAME_LENGTH]);
static inline void getPersonCommonName(void *handle, uint64_t attributeBase, char str[PERSON_COMMON_NAME_LENGTH]);
static int64_t getClubIndexFromTeam(void *handle, uint64_t teamAddress);
static uint64_t getPersonAddressFromUid(const ProcessContext *processContext, uint64_t uid);
static Date parseDate(uint8_t bytes[4]);
static float readForm(void *handle, uint64_t playerAddress);
static void readContract(void *handle, uint64_t contractAddress, Player *player);
static void readCareerPlans(void *handle, uint64_t personAddress, uint64_t contractAddress, Player *player);

// Assumes valid ProcessContext
uint64_t getCurrentPersonUniqueId(const ProcessContext *processContext) {
#ifndef PLAYER_BY_ID
	uint8_t bytes[8];
	void *handle = processContext->handle;
	readFromMemory(handle, processContext->moduleBaseAddress + CURRENT_SCREEN_PERSON_ID_PTR_BASE, 8, bytes);
	readFromMemory(handle, hexBytesToInt(bytes, 8) + CURRENT_SCREEN_PERSON_ID_PTR_BASE_OFFSET_1, 8, bytes);
	readFromMemory(
		handle,
		hexBytesToInt(bytes, 8) + CURRENT_SCREEN_PERSON_ID_PTR_BASE_OFFSET_2 + PERSON_OFFSET_UNIQUE_ID,
		8,
		bytes);
	return hexBytesToInt(bytes, 8);
#else
	const Player player = PLAYER_BY_ID;
	return player.uid;
#endif
}

// Assumes valid ProcessContext
Player getPlayerById(const ProcessContext *processContext, const uint64_t uniqueId) {
	const uint64_t personAddress = getPersonAddressFromUid(processContext, uniqueId);
	if (personAddress && isPlayerValid(processContext->handle, personAddress)) {
		return getPlayer(processContext->handle, false, personAddress, 0);
	}

	LOG_ERROR("Could not find player by ID %" PRIu64, uniqueId);

	return (Player){0};
}

static uint64_t getPlayerAddressFromPersonAddress(void *handle, const uint64_t personAddress) {
	const int64_t offset = isPersonAlsoStaff(handle, personAddress)
													 ? STAFF_OFFSET_FROM_PERSON
													 : PLAYER_OFFSET_FROM_PERSON;

	return personAddress + (uint64_t)offset;
}

uint64_t getPersonAddressFromPlayerAddress(void *handle, const uint64_t playerAddress) {
	const int64_t offset = isPlayerAlsoStaff(handle, playerAddress)
													 ? STAFF_OFFSET_FROM_PERSON
													 : PLAYER_OFFSET_FROM_PERSON;

	return playerAddress - (uint64_t)offset;
}

Player getPlayer(
	void *handle,
	const bool skipIsValidCheck,
	const uint64_t personAddress,
	uint64_t playerAddress) {
#ifndef PLAYER_BY_ID
	if (!skipIsValidCheck && !isPlayerValid(handle, personAddress)) {
		return (Player){0};
	}

	if (playerAddress == 0) {
		playerAddress = getPlayerAddressFromPersonAddress(handle, personAddress);
	}

	uint8_t bytes[8];
	readFromMemory(handle, personAddress + PERSON_OFFSET_UNIQUE_ID, 4, bytes);
	const uint32_t uid = (uint32_t)hexBytesToInt(bytes, 4);
	if (!uid) {
		return (Player){0};
	}

	uint8_t ability[3];
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_ABILITY, 3, ability);

	readFromMemory(handle, personAddress + PERSON_OFFSET_ROW_ID, 4, bytes);
	const uint32_t rowId = (uint32_t)hexBytesToInt(bytes, 4);
	readFromMemory(handle, personAddress + PERSON_OFFSET_RANDOM_ID, 4, bytes);
	const uint32_t rid = (uint32_t)hexBytesToInt(bytes, 4);

	readFromMemory(handle, personAddress + PERSON_OFFSET_DOB, 4, bytes);

	Player player = {
		.personAddress = personAddress,
		.playerAddress = playerAddress,
		.dateOfBirth = {
			.days = (uint16_t)hexBytesToInt(bytes, 2),
			.year = (uint16_t)hexBytesToInt(bytes + 2, 2)},
		.ca = ability[ABILITY_CA],
		.pa = ability[ABILITY_PA],
		.rid = rid,
		.uid = uid,
		.rowId = rowId,
		.nationality = {0xFF, 0xFF, 0xFF, 0xFF}};
	player.age = player_getAge(player.dateOfBirth);
	getPersonForename(handle, personAddress, player.forename);
	getPersonSurname(handle, personAddress, player.surname);
	getPersonCommonName(handle, personAddress, player.commonName);

	readFromMemory(handle, playerAddress + PLAYER_OFFSET_HAPPINESS, 1, bytes);
	player.morale = (uint8_t)hexBytesToInt(bytes, 1);
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_ABILITY_CAP_TIER, 1, bytes);
	player.abilityCapTier = bytes[0];
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_DEVELOPMENT_FLAGS, 1, bytes);
	player.isLateBloomer = bytes[0] & 0x40;
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_PERCEIVED_POTENTIAL, 1, bytes);
	player.perceivedPotential = bytes[0];
	readFromMemory(handle, personAddress + PERSON_OFFSET_FLAGS, 1, bytes);
	player.isRetiring = bytes[0] & 0x01;
	player.form = readForm(handle, playerAddress);
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_WEIGHT, 2, bytes);
	player.weight = (uint8_t)hexBytesToInt(bytes, 2);
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_HEIGHT, 2, bytes);
	player.height = (uint8_t)hexBytesToInt(bytes, 2);

	readFromMemory(handle, playerAddress + PLAYER_OFFSET_INJURY_POINTER, 8, bytes);
	const uint64_t injuryAddress = hexBytesToInt(bytes, 8);
	if (injuryAddress) {
		readFromMemory(handle, injuryAddress, 8, bytes);
		const uint64_t injuryStartAddress = hexBytesToInt(bytes, 8);
		if (injuryStartAddress) {
			readFromMemory(handle, injuryStartAddress, 8, bytes);
			const uint64_t injuryInstanceAddress = hexBytesToInt(bytes, 8);
			readFromMemory(handle, injuryInstanceAddress + 0x20, 2, bytes);
			player.injury.date = game_parseDateTime(bytes);
			readFromMemory(handle, injuryInstanceAddress + 0x28, 2, bytes);
			player.injury.duration = (uint16_t)hexBytesToInt(bytes, 2);
			readFromMemory(handle, injuryInstanceAddress + 0x30, 1, bytes);
			player.injury.treatmentMask = (uint8_t)hexBytesToInt(bytes, 1);
			readFromMemory(handle, injuryInstanceAddress + 0x08, 8, bytes);
			readFromMemory(handle, hexBytesToInt(bytes, 8) + 0x18, 8, bytes);
			const uint64_t injuryNameAddress = hexBytesToInt(bytes, 8);
			readFromMemory(handle, injuryNameAddress, 4, bytes);
			const uint8_t length = (uint8_t)hexBytesToInt(bytes, 4);
			char name[256];
			readFromMemory(handle, injuryNameAddress + 0x04, length, (uint8_t *)name);
			player.injury.nameIndex = injuryNames_intern(name, length);
		}
	}

	readFromMemory(
		handle,
		personAddress + PERSON_OFFSET_PERSONALITY,
		PERSONALITY_COUNT,
		player.attributes + TRUE_ATTRIBUTE_COUNT);
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_ATTRIBUTES, TRUE_ATTRIBUTE_COUNT, player.attributes);
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_POSITIONS, 15, player.positions);

	player.clubIndex = -1;
	readFromMemory(handle, personAddress + PERSON_OFFSET_CONTRACTS, 8, bytes);
	const uint64_t contractAddress = hexBytesToInt(bytes, 8);
	if (contractAddress) {
		readContract(handle, contractAddress, &player);
	}
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_TEAM, 8, bytes);
	const uint64_t teamAddress = hexBytesToInt(bytes, 8);
	player.trainingClubIndex = teamAddress ? getClubIndexFromTeam(handle, teamAddress) : player.clubIndex;
	// Youth candidates are in their club's intake team, but have no contract until they're signed
	if (!contractAddress) {
		player.clubIndex = player.trainingClubIndex;
	}

	uint8_t history[PERSON_OFFSET_DATE_JOINED + 4 - PERSON_OFFSET_PREVIOUS_CLUB];
	readFromMemory(handle, personAddress + PERSON_OFFSET_PREVIOUS_CLUB, sizeof(history), history);
	player.joined = parseDate(history + PERSON_OFFSET_DATE_JOINED - PERSON_OFFSET_PREVIOUS_CLUB);
	player.previousClubIndex = -1;
	const uint64_t previousClubAddress = hexBytesToInt(history, 8);
	if (previousClubAddress) {
		readFromMemory(handle, previousClubAddress + CLUB_OFFSET_ROW_ID, 4, bytes);
		player.previousClubIndex = (int64_t)hexBytesToInt(bytes, 4);
	}
	if (player.age <= 23 || player.clubIndex < 0) {
		readFromMemory(handle, playerAddress + PLAYER_OFFSET_CAREER_TOTALS, 8, bytes);
		const uint64_t careerTotalsAddress = hexBytesToInt(bytes, 8);
		if (careerTotalsAddress) {
			readFromMemory(handle, careerTotalsAddress + CAREER_TOTALS_OFFSET_APPEARANCES, 2, bytes);
			player.appearances = (uint16_t)hexBytesToInt(bytes, 2);
		}
	}

	// Normalise personality
	for (uint8_t i = TRUE_ATTRIBUTE_COUNT; i < ATTRIBUTE_COUNT; ++i) {
		player.attributes[i] *= 5;
	}
	getSortedRoleRatings(&player);

	// Sharpness, fatigue, condition
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_SHARPNESS, 6, bytes);
	player.sharpness = (uint16_t)hexBytesToInt(bytes, 2);
	player.fatigue = (int16_t)hexBytesToInt(bytes + 2, 2);
	player.condition = (uint16_t)hexBytesToInt(bytes + 4, 2);

	// Nationality
	readFromMemory(handle, personAddress + PERSON_OFFSET_NATIONALITY, 8, bytes);
	const uint64_t country = hexBytesToInt(bytes, 8);
	readFromMemory(handle, country + NATION_OFFSET_ROW_ID, 4, bytes);
	player.nationality[0] = (uint8_t)hexBytesToInt(bytes, 4);

	uint8_t nationalityIndex = 1;
	readFromMemory(handle, personAddress + PERSON_OFFSET_RELATIONSHIPS, 8, bytes);
	const uint64_t relationships = hexBytesToInt(bytes, 8);
	readFromMemory(handle, relationships, 8, bytes);
	uint64_t relationshipStart = hexBytesToInt(bytes, 8);
	readFromMemory(handle, relationships + 0x08, 8, bytes);
	const uint64_t relationshipEnd = hexBytesToInt(bytes, 8);
	const uint64_t managedClubAddress = gameContext.managedClub.targets[CAREER_PLAN_CLUB].address;
	bool isLikingKnown = false;
	while (relationshipStart < relationshipEnd) {
		uint8_t block[32 * RELATIONSHIP_STRIDE];
		const uint64_t remaining = relationshipEnd - relationshipStart;
		const size_t length = remaining < sizeof(block) ? (size_t)remaining : sizeof(block);
		if (!readFromMemory(handle, relationshipStart, length, block)) {
			break;
		}
		for (size_t i = 0; i + RELATIONSHIP_STRIDE <= length; i += RELATIONSHIP_STRIDE) {
			const uint8_t *entry = block + i;
			const uint16_t type = (uint16_t)hexBytesToInt(entry + RELATIONSHIP_OFFSET_TYPE, 2);
			const uint64_t target = hexBytesToInt(entry + RELATIONSHIP_OFFSET_TARGET_ADDRESS, 8);
			if (type == 0x0908 && nationalityIndex < 4) {
				readFromMemory(handle, target + NATION_OFFSET_ROW_ID, 4, bytes);
				player.nationality[nationalityIndex] = (uint8_t)hexBytesToInt(bytes, 4);

				nationalityIndex++;
			} else if ((type == 0x0301 || type == 0x0401) && target == managedClubAddress && !isLikingKnown) {
				const int8_t liking = (int8_t)entry[RELATIONSHIP_OFFSET_INFO];
				player.clubLiking = type == 0x0301 ? liking : (int8_t)-liking;
				isLikingKnown = true;
			}
		}
		relationshipStart += length;
	}
	readCareerPlans(handle, personAddress, contractAddress, &player);

	// Reputation
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_HOME_REPUTATION, 6, bytes);
	player.homeReputation = (uint16_t)hexBytesToInt(bytes, 2);
	player.currentReputation = (uint16_t)hexBytesToInt(bytes + 2, 2);
	player.worldReputation = (uint16_t)hexBytesToInt(bytes + 4, 2);

	// Value
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_GUIDE_VALUE, 4, bytes);
	player.guideValue = (uint32_t)hexBytesToInt(bytes, 4);

	readFromMemory(handle, playerAddress + PLAYER_OFFSET_BASE_VALUE, 8, bytes);
	player.baseValue = (int32_t)hexBytesToInt(bytes, 4);
	player.askingValue = (int32_t)hexBytesToInt(bytes + 4, 4);

	// Extra
	player.canDevelopQuickly = player.age <= 23 &&
														 player.attributes[ATTR_INJ] < 70 &&
														 player.attributes[ATTR_AMB] > 10 &&
														 player.attributes[ATTR_PRO] > 10 &&
														 player.attributes[ATTR_DET] > 50;
	if (player.age >= 15 && player.age <= 19) {
		player.isHotProspect = player.ca >= 80 + 5 * (player.age - 15);
	} else if (player.age <= 23) {
		player.isHotProspect = player.ca >= 140;
	} else {
		player.isHotProspect = false;
	}
#else
	(void)handle;
	(void)skipIsValidCheck;
	(void)personAddress;
	(void)playerAddress;
	const Player player = PLAYER_BY_ID;
#endif

	return player;
}

static Date parseDate(uint8_t bytes[4]) {
	const DateTime dateTime = game_parseDateTime(bytes);
	return (Date){.days = dateTime.days, .year = dateTime.year};
}

/** The game's own reading of his last matches, each adjusted for how strong the opposition was. */
static float readForm(void *handle, const uint64_t playerAddress) {
	uint8_t bytes[2 * RECENT_MATCHES_COUNT];
	readFromMemory(handle, playerAddress + PLAYER_OFFSET_RECENT_MATCHES, 8, bytes);
	const uint64_t matches = hexBytesToInt(bytes, 8);
	const ManagedClub *managedClub = &gameContext.managedClub;
	if (
		!matches || managedClub->averageRating <= 0 ||
		!readFromMemory(handle, matches + RECENT_MATCHES_OFFSET_RATINGS, sizeof(bytes), bytes)) {
		return 0;
	}

	const int year = gameContext.currentDate.year % 10;
	const int clubLevel = managedClub->divisionReputation >= 20 ? managedClub->divisionReputation / 10 : 1;
	int found = 0;
	int counted = 0;
	int total = 0;
	for (uint8_t i = 0; i < RECENT_MATCHES_COUNT; ++i) {
		const uint16_t match = (uint16_t)hexBytesToInt(bytes + 2 * i, 2);
		const int rating = match & 0x7F;
		const int level = match >> 7 & 0x1F;
		// The game compares with last year this way too, so it forgets last year's matches in years ending in 0
		if (!rating || (match >> 12 != year && match >> 12 != year - 1)) {
			continue;
		}
		++found;
		if (level >= 2) {
			const int difference = level - clubLevel;
			total += rating + (difference >= -4 ? difference / 2 : difference);
			++counted;
		}
	}
	if (found < 5 || !counted) {
		return 0;
	}

	float form = (float)total / 10.0f / (float)counted;
	if (counted <= 9) {
		form = fmaxf(form, (float)(10 - counted) / 10.0f + 6.3f);
	}
	const float difference = form - managedClub->averageRating;
	if (difference >= 0.2f) {
		return fminf(difference - 0.2f, 0.5f);
	}
	return difference <= -0.2f ? fmaxf(difference, -0.5f) : 0;
}

static void readContract(void *handle, const uint64_t contractAddress, Player *player) {
	uint8_t contract[CONTRACT_SIZE];
	readFromMemory(handle, contractAddress, sizeof(contract), contract);
	player->clubIndex = getClubIndexFromTeam(handle, hexBytesToInt(contract + CONTRACTS_OFFSET_TEAM, 8));
	player->playingTime = (int8_t)contract[CONTRACTS_OFFSET_PLAYING_TIME];
	player->cupPlayingTime = (int8_t)contract[CONTRACTS_OFFSET_CUP_PLAYING_TIME];
	player->contractType = contract[CONTRACTS_OFFSET_CONTRACT_TYPE];
	player->contractFlags = contract[CONTRACTS_OFFSET_TRANSFER_STATUS];
	player->shownStatus = contract[CONTRACTS_OFFSET_SHOWN_STATUS];
	player->isRollingContract = contract[CONTRACTS_OFFSET_FLAGS] & 0x08;
	player->contractStart = parseDate(contract + CONTRACTS_OFFSET_START_DATE);
	player->contractEnd = parseDate(contract + CONTRACTS_OFFSET_END_DATE);
	player->listed = parseDate(contract + CONTRACTS_OFFSET_LISTED_DATE);
}

/** Whether his club already plays in this competition, nation or continent. Rarely needed, so read on demand. */
static bool isAlreadyThere(
	void *handle,
	const uint64_t contractAddress,
	const CareerPlanTarget kind,
	const uint64_t target) {
	uint8_t bytes[8];
	if (!contractAddress || kind == CAREER_PLAN_CLUB) {
		return false;
	}
	readFromMemory(handle, contractAddress + CONTRACTS_OFFSET_TEAM, 8, bytes);
	const uint64_t team = hexBytesToInt(bytes, 8);
	if (kind == CAREER_PLAN_COMPETITION) {
		readFromMemory(handle, team + TEAM_OFFSET_CURRENT_LEAGUE, 8, bytes);
		return hexBytesToInt(bytes, 8) == target;
	}
	readFromMemory(handle, team + TEAM_OFFSET_CLUB, 8, bytes);
	readFromMemory(handle, hexBytesToInt(bytes, 8) + CLUB_OFFSET_NATION, 8, bytes);
	if (kind == CAREER_PLAN_CONTINENT) {
		readFromMemory(handle, hexBytesToInt(bytes, 8) + NATION_OFFSET_CONTINENT, 8, bytes);
	}
	return hexBytesToInt(bytes, 8) == target;
}

/** The game stops at the first plan that covers the user's club. */
static void readCareerPlans(
	void *handle,
	const uint64_t personAddress,
	const uint64_t contractAddress,
	Player *player) {
	const ManagedClub *managedClub = &gameContext.managedClub;
	uint8_t bytes[16];
	readFromMemory(handle, personAddress + PERSON_OFFSET_CAREER_PLANS, 8, bytes);
	const uint64_t plans = hexBytesToInt(bytes, 8);
	if (!plans || managedClub->clubIndex < 0) {
		return;
	}

	readFromMemory(handle, plans, 16, bytes);
	uint64_t next = hexBytesToInt(bytes, 8);
	const uint64_t end = hexBytesToInt(bytes + 8, 8);
	bool isScored = false;
	for (; next < end; next += 8) {
		uint8_t plan[CAREER_PLAN_SIZE];
		if (!readFromMemory(handle, next, 8, bytes) || !readFromMemory(
																										 handle,
																										 hexBytesToInt(bytes, 8),
																										 sizeof(plan),
																										 plan)) {
			return;
		}

		CareerPlanTarget kind;
		int32_t score;
		switch (plan[CAREER_PLAN_OFFSET_TYPE]) {
			case 3:
				kind = CAREER_PLAN_CLUB;
				score = 30000;
				break;
			case 25:
				kind = CAREER_PLAN_COMPETITION;
				score = 15000;
				break;
			case 10:
				kind = CAREER_PLAN_NATION;
				score = 7500;
				break;
			case 5:
				kind = CAREER_PLAN_CONTINENT;
				score = 3750;
				break;
			default: continue;
		}
		const uint64_t target = managedClub->targets[kind].address;
		const bool isMatch = plan[CAREER_PLAN_OFFSET_TARGET_KIND] == 2
													 ? hexBytesToInt(plan + CAREER_PLAN_OFFSET_TARGET, 8) == target
													 : (uint32_t)hexBytesToInt(plan + CAREER_PLAN_OFFSET_TARGET, 4) == managedClub->targets[kind].uid;
		if (!target || !isMatch) {
			continue;
		}

		const uint8_t verdict = plan[CAREER_PLAN_OFFSET_VERDICT];
		player->hasClubPlan |= kind == CAREER_PLAN_CLUB;
		player->hasNationPlan |= kind == CAREER_PLAN_NATION && verdict == 1;
		if (
			isScored || plan[CAREER_PLAN_OFFSET_WHEN] != 1 ||
			(verdict != 1 && verdict != 2 && verdict != 7) ||
			isAlreadyThere(handle, contractAddress, kind, target)) {
			continue;
		}
		player->careerPlanScore = verdict == 1 ? score : -120000;
		isScored = true;
	}
}

static bool isPlayerAlsoStaff(void *handle, const uint64_t playerAddress) {
	uint8_t bytes[8];
	readFromMemory(handle, playerAddress - (uint64_t)PLAYER_OFFSET_FROM_PERSON + 0x0C, 8, bytes);
	const uint32_t uid = (uint32_t)hexBytesToInt(bytes, 4);
	const uint32_t rid = (uint32_t)hexBytesToInt(bytes + 4, 4);
	// Players the game has only just generated have no random ID yet
	return rid != 0 && rid != uid;
}

static bool isPersonAlsoStaff(void *handle, const uint64_t personAddress) {
	uint8_t bytes[4];
	readFromMemory(handle, personAddress + (uint64_t)PLAYER_OFFSET_FROM_PERSON + 0x08, 4, bytes);
	return hexBytesToInt(bytes, 4) == 0;
}

static bool isPlayerValid(void *handle, const uint64_t personAddress) {
#ifndef MOCKS_MODE
	const uint64_t playerAddress = personAddress + (uint64_t)PLAYER_OFFSET_FROM_PERSON;
	for (uint8_t i = 0; i < 5; ++i) {
		const uint8_t attribute = readByte(handle, playerAddress + PLAYER_OFFSET_HIDDEN_ATTRIBUTES + i);
		if (!attribute || attribute > 100) {
			return false;
		}
	}

	return isPersonValid(handle, personAddress);
#else
	(void)handle;
	(void)personAddress;
	return true;
#endif
}

static bool isPersonValid(void *handle, const uint64_t personAddress) {
#ifndef MOCKS_MODE
	for (uint8_t i = 0; i < 8; ++i) {
		const uint8_t attribute = readByte(handle, personAddress + PERSON_OFFSET_PERSONALITY + i);
		if (!attribute || attribute > 20) {
			return false;
		}
	}
#else
	(void)handle;
	(void)personAddress;
#endif

	return true;
}

static inline void getPersonName(void *handle, uint8_t pointer[8], char str[PERSON_COMMON_NAME_LENGTH]) {
	uint64_t a = hexBytesToInt(pointer, 8);
	if (!a) {
		str[0] = '\0';
		return;
	}
	readFromMemory(handle, a, 8, pointer);
	a = hexBytesToInt(pointer, 8);
	readFromMemory(handle, a + 4, PERSON_COMMON_NAME_LENGTH, (uint8_t *)str);
}

static inline void getPersonForename(void *handle, const uint64_t attributeBase, char str[PERSON_COMMON_NAME_LENGTH]) {
	uint8_t pointer[8];
	readFromMemory(handle, attributeBase + PERSON_OFFSET_FORENAME, sizeof(pointer), pointer);
	getPersonName(handle, pointer, str);
}

static inline void getPersonSurname(void *handle, const uint64_t attributeBase, char str[PERSON_COMMON_NAME_LENGTH]) {
	uint8_t pointer[8];
	readFromMemory(handle, attributeBase + PERSON_OFFSET_SURNAME, sizeof(pointer), pointer);
	getPersonName(handle, pointer, str);
}

static inline void getPersonCommonName(
	void *handle,
	const uint64_t attributeBase,
	char str[PERSON_COMMON_NAME_LENGTH]) {
	uint8_t pointer[8];
	readFromMemory(handle, attributeBase + PERSON_OFFSET_COMMON_NAME, sizeof(pointer), pointer);
	getPersonName(handle, pointer, str);
}

uint8_t player_getAge(const Date dateOfBirth) {
	uint8_t age = (uint8_t)(gameContext.currentDate.year - dateOfBirth.year);
	if (gameContext.currentDate.days < dateOfBirth.days) {
		--age;
	}

	return age;
}

static int64_t getClubIndexFromTeam(void *handle, const uint64_t teamAddress) {
	uint8_t pointer[8];
	readFromMemory(handle, teamAddress + TEAM_OFFSET_CLUB, 8, pointer);
	const uint64_t clubAddress = hexBytesToInt(pointer, 8);
	readFromMemory(handle, clubAddress + CLUB_OFFSET_ROW_ID, 4, pointer);
	return (int64_t)hexBytesToInt(pointer, 4);
}

static uint64_t getPersonAddressFromUid(const ProcessContext *processContext, const uint64_t uid) {
#ifndef PLAYER_BY_ID
	// Iterate over all players to find one with the matching UID
	uint8_t bytes[8];
	readFromMemory(processContext->handle, processContext->moduleBaseAddress + PLAYER_COUNT_PTR_BASE, 4, bytes);
	const uint32_t playerCount = (uint32_t)hexBytesToInt(bytes, 4);
	if (playerCount < 1 || playerCount > 500000) {
		LOG_ERROR("Unexpected number of players in database: %d", playerCount);
		return 0;
	}

	readFromMemory(
		processContext->handle,
		processContext->moduleBaseAddress + PLAYER_LIST_PTR_BASE,
		8,
		bytes);
	const uint64_t allPlayers = hexBytesToInt(bytes, 8);

	for (uint32_t i = 0; i < playerCount; ++i) {
		readFromMemory(processContext->handle, allPlayers + PLAYER_LIST_STRIDE * i, 8, bytes);
		const uint64_t playerAddress = hexBytesToInt(bytes, 8);
		const uint64_t personAddress = playerAddress - (uint64_t)PLAYER_OFFSET_FROM_PERSON;

		readFromMemory(processContext->handle, personAddress + (uint64_t)PERSON_OFFSET_UNIQUE_ID, 8, bytes);
		const uint64_t foundPlayerId = hexBytesToInt(bytes, 8);
		if (foundPlayerId == uid) {
			return personAddress;
		}
	}

	return 0;
#else
	return 0x5E18008;
#endif
}
