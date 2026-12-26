// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "manager.h"
#include "app/constants.h"
#include "app/entities.h"
#include "app/maths.h"
#include "app/mocks.h"
#include "app/helpers/game.h"
#include "app/helpers/vector.h"
#include "core/logger.h"
#include "platform/platform.h"


extern GameContext gameContext;
extern ProcessContext processContext;

uint64_t manager_readPointer(const uint64_t address) {
	uint8_t bytes[8];
	if (!readFromMemory(processContext.handle, address, 8, bytes)) {
		return 0;
	}
	return hexBytesToInt(bytes, 8);
}

uint64_t manager_getAddress(void) {
	const uint64_t client = manager_readPointer(processContext.moduleBaseAddress + CLIENT_PTR_BASE);
	const uint64_t clientHuman = client ? manager_readPointer(client + CLIENT_OFFSET_CLIENT_HUMAN) : 0;
	if (!clientHuman) {
		return 0;
	}

	uint8_t bytes[4];
	readFromMemory(processContext.handle, clientHuman + CLIENT_HUMAN_OFFSET_PERSON_ROW_ID, 4, bytes);
	const uint64_t rowId = hexBytesToInt(bytes, 4);

	const uint64_t peopleList = manager_readPointer(processContext.moduleBaseAddress + PEOPLE_LIST_PTR_BASE);
	const uint64_t peopleVector = peopleList ? manager_readPointer(peopleList + PEOPLE_LIST_PTR_OFFSET_1) : 0;
	if (!peopleVector) {
		return 0;
	}
	const uint64_t peopleStart = manager_readPointer(peopleVector + PEOPLE_LIST_PTR_OFFSET_2);
	const uint64_t peopleEnd = manager_readPointer(peopleVector + PEOPLE_LIST_PTR_OFFSET_3);
	if (rowId >= (peopleEnd - peopleStart) / 8) {
		return 0;
	}

	const uint64_t person = manager_readPointer(peopleStart + rowId * 8);
	return person ? person + (uint64_t)HUMAN_OFFSET_FROM_PERSON : 0;
}

#define RECENT_TACTICS_COUNT 15

/** The most common style in the team's last `limit` tactics, or failing that its manager's favourite. */
static int8_t readStyle(const uint64_t team, const uint8_t limit) {
	void *handle = processContext.handle;
	const uint64_t teamDetails = manager_readPointer(team + TEAM_OFFSET_DETAILS);
	const uint64_t tactics = teamDetails ? manager_readPointer(teamDetails + TEAM_DETAILS_OFFSET_TACTICS) : 0;
	const uint64_t start = tactics ? manager_readPointer(tactics) : 0;
	const uint64_t end = start ? manager_readPointer(tactics + 0x08) : 0;
	uint8_t style = 0xFF;
	uint8_t counts[0xFF] = {0};
	uint8_t highest = 0;
	for (uint8_t i = 1; i <= limit && start + 8 * i <= end; ++i) {
		const uint64_t tactic = manager_readPointer(end - 8 * i);
		uint8_t bytes[TACTIC_OFFSET_MATCH_TYPE - TACTIC_OFFSET_STYLE + 1];
		if (!tactic || !readFromMemory(handle, tactic + TACTIC_OFFSET_STYLE, sizeof(bytes), bytes)) {
			continue;
		}
		const uint8_t matchType = bytes[TACTIC_OFFSET_MATCH_TYPE - TACTIC_OFFSET_STYLE];
		const bool isIgnored = matchType == 9 || matchType == 13 || matchType == 24 || matchType == 104;
		if (bytes[0] < 0xFF && !(limit > 1 && isIgnored) && ++counts[bytes[0]] > highest) {
			style = bytes[0];
			highest = counts[style];
		}
	}
	if (style == 0xFF) {
		const uint64_t manager = manager_readPointer(team + TEAM_OFFSET_MANAGER);
		style = manager ? readByte(handle, manager + MANAGER_OFFSET_STYLE) : 0xFF;
	}
	static const int8_t styles[] = {0, 1, 0, 0, 1, 3, 2, 3, 2, 2};
	return style < sizeof(styles) ? styles[style] : -1;
}

int8_t manager_readPlayingStyle(const uint64_t team) {
	return readStyle(team, RECENT_TACTICS_COUNT);
}

#if !defined(MOCKS_MODE) && !defined(PLAYER_BY_ID)

/** Whether at least a third of the season has gone and the game expects the club to finish first. */
static bool readIsTitleLikely(const uint64_t league, const uint64_t teamDetails) {
	void *handle = processContext.handle;
	const uint64_t season = league ? manager_readPointer(league + COMPETITION_OFFSET_SEASON) : 0;
	uint8_t bytes[8];
	if (!season || !teamDetails || !readFromMemory(handle, season + SEASON_OFFSET_START_DATE, 8, bytes)) {
		return false;
	}
	const DateTime today = gameContext.currentDate;
	const DateTime start = game_parseDateTime(bytes);
	const DateTime end = game_parseDateTime(bytes + 4);
	const int length = 365 * (end.year - start.year) + end.days - start.days;
	if (365 * (today.year - start.year) + today.days - start.days < length / 3) {
		return false;
	}

	uint64_t standing = manager_readPointer(teamDetails + TEAM_DETAILS_OFFSET_STANDINGS);
	const uint64_t standingsEnd = manager_readPointer(teamDetails + TEAM_DETAILS_OFFSET_STANDINGS + 0x08);
	for (; standing && standing < standingsEnd; standing += STANDINGS_STRIDE) {
		if (manager_readPointer(standing) == league) {
			const uint64_t row = manager_readPointer(standing + 0x08);
			return row && readByte(handle, row + STANDINGS_ROW_OFFSET_PREDICTED_FINISH) == 0;
		}
	}
	return false;
}

/** The team the human is contracted to, or 0 if there isn't one. */
static uint64_t readTeam(void) {
	const uint64_t human = manager_getAddress();
	const uint64_t person = human - (uint64_t)HUMAN_OFFSET_FROM_PERSON;
	const uint64_t contract = human ? manager_readPointer(person + PERSON_OFFSET_CONTRACTS) : 0;
	return contract ? manager_readPointer(contract + CONTRACTS_OFFSET_TEAM) : 0;
}
#endif

int64_t manager_getClubIndex(void) {
#if !defined(MOCKS_MODE) && !defined(PLAYER_BY_ID)
	if (processContext.handle == NULL || gameContext.clubCount == 0) {
		return -1;
	}

	const uint64_t team = readTeam();
	const uint64_t address = team ? manager_readPointer(team + TEAM_OFFSET_CLUB) : 0;
	if (!address) {
		return -1;
	}

	uint8_t bytes[4];
	readFromMemory(processContext.handle, address + CLUB_OFFSET_ROW_ID, 4, bytes);
	const int64_t clubIndex = (int64_t)hexBytesToInt(bytes, 4);
	const Club *club = entities_getClub(clubIndex);
	// Anything that isn't in the club list, such as a national side, has a row ID from some other list
	return club != NULL && club->address == address ? clubIndex : -1;
#else
	return -1;
#endif
}

void manager_readClub(ManagedClub *managedClub) {
	vector_free(managedClub->fierceRivals);
	vector_free(managedClub->dislikedPeople);
	*managedClub = (ManagedClub){.clubIndex = -1};

#if !defined(MOCKS_MODE) && !defined(PLAYER_BY_ID)
	const uint64_t team = readTeam();
	const uint64_t club = team ? manager_readPointer(team + TEAM_OFFSET_CLUB) : 0;
	if (!club) {
		LOG_INFO("The human manager has no club, so nobody's interest in joining can be estimated");
		return;
	}

	void *handle = processContext.handle;
	uint8_t bytes[4];
	readFromMemory(handle, club + CLUB_OFFSET_ROW_ID, 4, bytes);
	managedClub->clubIndex = (int64_t)hexBytesToInt(bytes, 4);

	const uint64_t nation = manager_readPointer(club + CLUB_OFFSET_NATION);
	managedClub->targets[CAREER_PLAN_CLUB].address = club;
	managedClub->targets[CAREER_PLAN_COMPETITION].address = manager_readPointer(team + TEAM_OFFSET_CURRENT_LEAGUE);
	managedClub->targets[CAREER_PLAN_NATION].address = nation;
	managedClub->targets[CAREER_PLAN_CONTINENT].address =
		nation ? manager_readPointer(nation + NATION_OFFSET_CONTINENT) : 0;
	for (uint8_t i = 0; i < CAREER_PLAN_COUNT; ++i) {
		if (managedClub->targets[i].address) {
			// The unique ID is at the same offset in all four
			readFromMemory(handle, managedClub->targets[i].address + CLUB_OFFSET_UNIQUE_ID, 4, bytes);
			managedClub->targets[i].uid = (uint32_t)hexBytesToInt(bytes, 4);
		}
	}

	const uint64_t league = managedClub->targets[CAREER_PLAN_COMPETITION].address;
	const uint64_t teamDetails = manager_readPointer(team + TEAM_OFFSET_DETAILS);
	managedClub->latestStyle = readStyle(team, 1);
	managedClub->isTitleLikely = readIsTitleLikely(league, teamDetails);
	if (league) {
		readFromMemory(handle, league + COMPETITION_OFFSET_REPUTATION, 2, bytes);
		managedClub->divisionReputation = (uint16_t)hexBytesToInt(bytes, 2);
	}
	const uint64_t average = manager_readPointer(processContext.moduleBaseAddress + AVERAGE_RATING_PTR_BASE);
	if (average) {
		uint8_t totals[8];
		readFromMemory(handle, average + AVERAGE_RATING_OFFSET_TOTAL, 8, totals);
		const uint64_t count = hexBytesToInt(totals + 4, 4);
		managedClub->averageRating = count > 500 ? (float)hexBytesToInt(totals, 4) / (float)count : 6.8f;
	}

	const uint64_t benefactor = manager_readPointer(club + CLUB_OFFSET_FINANCES);
	if (benefactor) {
		managedClub->benefactorType = readByte(handle, benefactor + BENEFACTOR_OFFSET_TYPE);
	}

	const uint64_t relationshipEnd = manager_readPointer(club + CLUB_OFFSET_RELATIONSHIPS + 0x08);
	uint64_t relationship = manager_readPointer(club + CLUB_OFFSET_RELATIONSHIPS);
	for (; relationship && relationship < relationshipEnd; relationship += RELATIONSHIP_STRIDE) {
		uint8_t entry[RELATIONSHIP_STRIDE];
		if (!readFromMemory(handle, relationship, sizeof(entry), entry)) {
			break;
		}
		const uint64_t target = hexBytesToInt(entry + RELATIONSHIP_OFFSET_TARGET_ADDRESS, 8);
		const uint8_t kind = entry[RELATIONSHIP_OFFSET_TYPE];
		const uint8_t type = entry[RELATIONSHIP_OFFSET_SUBTYPE];
		const int8_t value = (int8_t)entry[RELATIONSHIP_OFFSET_INFO];
		if (kind == 1 || kind == 2) {
			if ((type == CLUB_RELATIONSHIP_RIVAL_1 || type == CLUB_RELATIONSHIP_RIVAL_2) && value > 100) {
				vector_push(managedClub->fierceRivals, target);
			}
		} else if (
			(type == CLUB_RELATIONSHIP_LIKES_PERSON && value <= -50) ||
			(type == CLUB_RELATIONSHIP_DISLIKES_PERSON && value >= 50)
		) {
			vector_push(managedClub->dislikedPeople, target);
		}
	}
#endif
}
