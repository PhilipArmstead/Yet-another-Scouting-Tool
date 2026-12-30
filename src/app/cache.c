// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "cache.h"
#include "app/config.h"
#include "app/favourites.h"
#include "app/helpers/formatter.h"
#include "app/helpers/game.h"
#include "app/helpers/interest.h"
#include "app/helpers/ratings.h"
#include "app/injury-names.h"
#include "app/manager.h"
#include "app/maths.h"
#include "app/mocks.h"
#include "app/player-table.h"
#include "app/player.h"
#include "app/search-handler.h"
#include "core/logger.h"
#include "platform/platform.h"

#include <process.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

#include "ui.h"


extern ProcessContext processContext;
extern GameContext gameContext;

static HANDLE threads[THREAD_COUNT];
static atomic_bool cacheInProgress = false;
static uint8_t completedThreads = 0;

/**
 * Bumped on every run and every clear, and captured by each worker when it starts. A publish whose
 * generation no longer matches belongs to a cache run that has since been abandoned, so its buffer
 * is discarded instead of being swapped in.
 *
 * Only ever touched on the main thread, and only while no workers are running.
 */
static uint32_t cacheGeneration = 0;

/**
 * The club search runs on a detached thread that cannot be joined, so it can be halfway through
 * gameContext.clubs when the main thread decides to free it. Every swap and free of that buffer is
 * taken under this lock, and the search holds it for the length of its scan.
 */
static SRWLOCK clubsLock = SRWLOCK_INIT;

// Filled by the player workers and swapped into gameContext once the last of them finishes.
static Player *stagingPlayers = NULL;
static uint64_t stagingPlayerCount = 0;

static Career stagingCareer; // the one that was loaded when the run started

typedef struct {
	Nation *nations;
	uint64_t count;
	uint32_t generation;
} NationsPublish;

typedef struct {
	Club *clubs;
	uint64_t count;
	uint32_t generation;
} ClubsPublish;

static void onWorkerComplete(void *userData);
static void cachePlayers(uint8_t workerIndex);
static void cacheClubs(uint32_t generation);
static void cacheNations(uint32_t generation);

void cache_lockClubs(void) {
	AcquireSRWLockExclusive(&clubsLock);
}

void cache_unlockClubs(void) {
	ReleaseSRWLockExclusive(&clubsLock);
}

/**
 * The result table's rows point into the buffer we just replaced, so they are rebuilt here rather
 * than left to dereference freed memory on the next redraw. Open windows own copies of their
 * players and are refreshed separately, once the replacement buffer exists.
 */
static void invalidatePlayerTable(void) {
	// The table is built after the first cache_clear(), so there may be nothing to invalidate yet.
	if (gameContext.searchResults == NULL) {
		return;
	}

	if (gameContext.playerCount > 0 && gameContext.filterOptions.filterMask != 0) {
		searchHandler_doSearch(false);
	} else {
		playerTable_clear();
	}
}

/** @param arg - the generation in the high 32 bits, and the worker's index in the low ones */
static unsigned __stdcall threadFunction(void *arg) {
	const uint32_t generation = (uint32_t)((uintptr_t)arg >> 32);
	const uint8_t index = (uint8_t)(uintptr_t)arg;

	if (index == 0) {
		cacheNations(generation);
	} else if (index == 1) {
		cacheClubs(generation);
	} else {
		cachePlayers(index - NON_PLAYERS_THREAD_COUNT);
	}
	// Posted on every exit path, so cacheInProgress is always cleared once the run is over.
	platform_runOnMainThread(onWorkerComplete, (void *)(uintptr_t)generation);

	return 0;
}

// Swaps a finished buffer into gameContext, replacing whatever it held before.
static void publishNations(void *userData) {
	NationsPublish *publish = userData;

	if (publish->generation == cacheGeneration) {
		free(gameContext.nations);
		gameContext.nations = publish->nations;
		gameContext.nationCount = publish->count;
		ui_rerenderPlayerWindows();
	} else {
		LOG_DEBUG("Discarding nations from an abandoned cache run");
		free(publish->nations);
	}

	free(publish);
}

static void publishClubs(void *userData) {
	ClubsPublish *publish = userData;

	if (publish->generation == cacheGeneration) {
		cache_lockClubs();
		free(gameContext.clubs);
		gameContext.clubs = publish->clubs;
		gameContext.clubCount = publish->count;
		cache_unlockClubs();
		ui_rerenderPlayerWindows();
	} else {
		LOG_DEBUG("Discarding clubs from an abandoned cache run");
		free(publish->clubs);
	}

	free(publish);
}

/**
 * Abandons any in-flight cache run and drops the players, but leaves the clubs and nations in
 * place: they are lookup tables the UI reads constantly, and the re-cache that follows takes
 * seconds to land. Freeing them here left the club search scanning an empty list — and so showing
 * no popover — for most of the time the game was unpaused, since every in-game clock change forces
 * a re-cache. publishClubs/publishNations free whatever they replace, so nothing is leaked.
 *
 * Use cache_reset() when the buffers must actually go, i.e. when the process is gone.
 */
void cache_clear(void) {
	atomic_store(&cacheInProgress, false);

	for (uint8_t i = 0; i < THREAD_COUNT; i++) {
		if (threads[i] != NULL) {
			WaitForSingleObject(threads[i], INFINITE);
			CloseHandle(threads[i]);
			threads[i] = NULL;
		}
	}

	// Invalidates any publish already queued by a worker that finished before the join.
	++cacheGeneration;

	free(stagingPlayers);
	stagingPlayers = NULL;
	stagingPlayerCount = 0;

	const bool hadPlayers = gameContext.players != NULL;

	if (gameContext.players != NULL) {
		free(gameContext.players);
		gameContext.players = NULL;
		gameContext.playerCount = 0;
	}

	// Called every tick while disconnected, so only pay for the rebuild when something was dropped.
	// Open windows are left showing the players they already hold until a new cache arrives.
	if (hadPlayers) {
		invalidatePlayerTable();
	}
}

// Drops everything, including the club and nation lookup tables that cache_clear() deliberately
// keeps. The join inside cache_clear() covers the cache workers; the detached club search does not
// join, so the clubs swap is taken under its lock.
void cache_reset(void) {
	cache_clear();

	if (gameContext.clubs != NULL) {
		cache_lockClubs();
		free(gameContext.clubs);
		gameContext.clubs = NULL;
		gameContext.clubCount = 0;
		cache_unlockClubs();
	}
	if (gameContext.nations != NULL) {
		free(gameContext.nations);
		gameContext.nations = NULL;
		gameContext.nationCount = 0;
	}
}


static void cacheNations(const uint32_t generation) {
#ifdef DEBUG
	const int64_t timeStart = platform_getMicroseconds();
#endif

#ifndef MOCKS_MODE
	uint8_t bytes[8];
	readFromMemory(processContext.handle, processContext.moduleBaseAddress + NATION_LIST_PTR_BASE, 8, bytes);
	readFromMemory(processContext.handle, hexBytesToInt(bytes, 8) + NATION_LIST_PTR_BASE_OFFSET, 8, bytes);

	uint8_t nationStartBuffer[8];
	uint8_t nationEndBuffer[8];
	readFromMemory(processContext.handle, hexBytesToInt(bytes, 8) + NATION_LIST_START, 8, nationStartBuffer);
	readFromMemory(processContext.handle, hexBytesToInt(bytes, 8) + NATION_LIST_END, 8, nationEndBuffer);
	const uint64_t nationStart = hexBytesToInt(nationStartBuffer, 8);
	const uint64_t nationEnd = hexBytesToInt(nationEndBuffer, 8);
	const uint64_t nationCount = (nationEnd - nationStart) / NATION_LIST_STRIDE;
	Nation *nations = calloc(nationCount, sizeof(Nation));
	if (nations == NULL) {
		LOG_ERROR("Failed to allocate memory for %" PRIu64 " nations", nationCount);
		return;
	}

	for (uint64_t i = 0; i < nationCount; i++) {
		if (!atomic_load(&cacheInProgress)) {
			LOG_DEBUG("Ending nations cache early");
			free(nations);
			return;
		}

		uint8_t nationBuffer[8];
		readFromMemory(processContext.handle, nationStart + i * NATION_LIST_STRIDE, 8, nationBuffer);
		readFromMemory(processContext.handle, hexBytesToInt(nationBuffer, 8) + NATION_OFFSET_NAME, 8, bytes);
		const uint64_t nameAddress = hexBytesToInt(bytes, 8);
		if (!nameAddress) {
			LOG_WARN("Nation %" PRIu64 " has no name pointer", i);
			free(nations);
			return;
		}
		readFromMemory(
			processContext.handle,
			nameAddress + STRING_OFFSET_VALUE,
			MAX_NATION_STRING_LENGTH,
			(uint8_t *)nations[i].name);
		readFromMemory(processContext.handle, hexBytesToInt(nationBuffer, 8) + NATION_OFFSET_NAME_CODE, 8, bytes);
		readFromMemory(
			processContext.handle,
			hexBytesToInt(bytes, 8) + STRING_OFFSET_VALUE,
			4,
			(uint8_t *)nations[i].code);
		// Both unique IDs are small enough for a byte
		const uint64_t nationAddress = hexBytesToInt(nationBuffer, 8);
		const uint64_t continentAddress = manager_readPointer(nationAddress + NATION_OFFSET_CONTINENT);
		if (continentAddress) {
			nations[i].continentId = readByte(processContext.handle, continentAddress + CONTINENT_OFFSET_UNIQUE_ID);
		}
		const uint64_t regionAddress = manager_readPointer(nationAddress + NATION_OFFSET_REGION);
		if (regionAddress) {
			nations[i].regionId = readByte(processContext.handle, regionAddress + CONTINENT_OFFSET_UNIQUE_ID);
		}
	}
#else
	const uint64_t nationCount = 251;
	Nation *nations = calloc(nationCount, sizeof(Nation));
	if (nations == NULL) {
		LOG_ERROR("Failed to allocate memory for %" PRIu64 " nations", nationCount);
		return;
	}
	nations[189] = PLAYER_BY_ID_NATION_1;
	nations[170] = PLAYER_BY_ID_NATION_2;
#endif

	NationsPublish *publish = malloc(sizeof(NationsPublish));
	if (publish == NULL) {
		LOG_ERROR("Failed to allocate memory to publish the nations");
		free(nations);
		return;
	}
	publish->nations = nations;
	publish->count = nationCount;
	publish->generation = generation;
	platform_runOnMainThread(publishNations, publish);

	LOG_DEBUG(
		"Cached %" PRIu64 " nations in %" PRId64 " microseconds",
		nationCount,
		platform_getMicroseconds() - timeStart);
}

static void cacheClubs(const uint32_t generation) {
#ifdef DEBUG
	const int64_t timeStart = platform_getMicroseconds();
#endif

#ifndef MOCKS_MODE
	uint8_t bytes[8];
	readFromMemory(processContext.handle, processContext.moduleBaseAddress + CLUB_LIST_PTR_BASE, 8, bytes);
	readFromMemory(processContext.handle, hexBytesToInt(bytes, 8) + CLUB_LIST_PTR_BASE_OFFSET, 8, bytes);

	uint8_t clubStartBuffer[8];
	uint8_t clubEndBuffer[8];
	readFromMemory(processContext.handle, hexBytesToInt(bytes, 8) + CLUB_LIST_START, 8, clubStartBuffer);
	readFromMemory(processContext.handle, hexBytesToInt(bytes, 8) + CLUB_LIST_END, 8, clubEndBuffer);
	const uint64_t clubStart = hexBytesToInt(clubStartBuffer, 8);
	const uint64_t clubEnd = hexBytesToInt(clubEndBuffer, 8);
	const uint64_t clubCount = (clubEnd - clubStart) / CLUB_LIST_STRIDE;
	// calloc so clubs we fail to read stay blank instead of holding another club's name; the slot
	// is kept either way because a player's clubIndex is a row ID, i.e. a position in this list.
	Club *clubs = calloc(clubCount, sizeof(Club));
	if (clubs == NULL) {
		LOG_ERROR("Failed to allocate memory for %" PRIu64 " clubs", (unsigned long long)clubCount);
		return;
	}

	uint64_t missed = 0;
	uint8_t squadListBuffer[16];
	for (uint64_t i = 0; i < clubCount; i++) {
		if (!atomic_load(&cacheInProgress)) {
			LOG_DEBUG("Ending clubs cache early");
			free(clubs);
			return;
		}

		uint8_t clubBuffer[8];
		readFromMemory(processContext.handle, clubStart + i * CLUB_LIST_STRIDE, 8, clubBuffer);
		const uint64_t clubAddress = hexBytesToInt(clubBuffer, 8);
		clubs[i].address = clubAddress;
		clubs[i].nationIndex = 0xFF;
		readFromMemory(processContext.handle, clubAddress + CLUB_OFFSET_NAME, 8, bytes);
		uint64_t namePointer = (uint32_t)hexBytesToInt(bytes, 8);
		if (!namePointer || !readFromMemory(
													processContext.handle,
													hexBytesToInt(bytes, 8) + STRING_OFFSET_VALUE,
													CLUB_LONG_NAME_LENGTH,
													(uint8_t *)clubs[i].name)) {
			clubs[i].name[0] = '\0';
			missed++;
			continue;
		}

		readFromMemory(processContext.handle, clubAddress + CLUB_OFFSET_NAME_SHORT, 8, bytes);
		namePointer = (uint32_t)hexBytesToInt(bytes, 8);
		readFromMemory(
			processContext.handle,
			hexBytesToInt(bytes, 8) + STRING_OFFSET_VALUE,
			CLUB_SHORT_NAME_LENGTH,
			(uint8_t *)clubs[i].shortName);

		// shortcut: ignores facilities shared by an affiliate, read the affiliate list if feeder clubs matter
		readFromMemory(processContext.handle, clubAddress + CLUB_OFFSET_FACILITIES, 8, bytes);
		const uint64_t facilitiesAddress = hexBytesToInt(bytes, 8);
		if (facilitiesAddress) {
			readFromMemory(
				processContext.handle,
				facilitiesAddress + FACILITIES_OFFSET_TRAINING,
				1,
				&clubs[i].trainingFacilities);
			readFromMemory(processContext.handle, facilitiesAddress + FACILITIES_OFFSET_SQUAD_STRENGTH, 4, bytes);
			clubs[i].squadStrength = (int32_t)hexBytesToInt(bytes, 4);
		}

		readFromMemory(processContext.handle, clubAddress + CLUB_OFFSET_NATION, 8, bytes);
		const uint64_t nationAddress = hexBytesToInt(bytes, 8);
		if (nationAddress) {
			clubs[i].nationIndex = readByte(processContext.handle, nationAddress + NATION_OFFSET_ROW_ID);
			readFromMemory(processContext.handle, nationAddress + NATION_OFFSET_NATIONAL_TEAMS, 8, bytes);
			const uint64_t nationalTeamsAddress = hexBytesToInt(bytes, 8);
			if (nationalTeamsAddress) {
				readFromMemory(
					processContext.handle,
					nationalTeamsAddress + NATIONAL_TEAMS_OFFSET_TIER,
					1,
					&clubs[i].nationTier);
			}
		}

		readFromMemory(processContext.handle, clubAddress + CLUB_OFFSET_SQUAD_LIST_START, 16, squadListBuffer);
		const uint64_t squadListStart = hexBytesToInt(squadListBuffer, 8);
		if (squadListStart == hexBytesToInt(squadListBuffer + 8, 8)) {
			continue;
		}
		readFromMemory(processContext.handle, squadListStart, 8, bytes);
		const uint64_t firstTeamAddress = hexBytesToInt(bytes, 8);
		if (!firstTeamAddress) {
			continue;
		}
		readFromMemory(processContext.handle, firstTeamAddress + TEAM_OFFSET_REPUTATION, 2, bytes);
		clubs[i].reputation = (uint16_t)hexBytesToInt(bytes, 2);
		uint8_t leagueBuffer[16];
		readFromMemory(processContext.handle, firstTeamAddress + TEAM_OFFSET_CURRENT_LEAGUE, 16, leagueBuffer);
		const uint64_t leagueAddress = hexBytesToInt(leagueBuffer, 8);
		const uint64_t nextLeagueAddress = hexBytesToInt(leagueBuffer + 8, 8);
		const uint64_t divisionAddress = nextLeagueAddress ? nextLeagueAddress : leagueAddress;
		clubs[i].divisionAddress = leagueAddress;
		clubs[i].playingStyle = -1;
		if (leagueAddress) {
			clubs[i].playingStyle = manager_readPlayingStyle(firstTeamAddress);
			readFromMemory(processContext.handle, leagueAddress + COMPETITION_OFFSET_REPUTATION, 2, bytes);
			clubs[i].leagueReputation = (uint16_t)hexBytesToInt(bytes, 2);
		}
		if (divisionAddress) {
			readFromMemory(processContext.handle, divisionAddress + COMPETITION_OFFSET_REPUTATION, 2, bytes);
			clubs[i].divisionReputation = (uint16_t)hexBytesToInt(bytes, 2);
			clubs[i].divisionLevel = (int8_t)readByte(processContext.handle, divisionAddress + COMPETITION_OFFSET_LEVEL);
		}
	}

	const uint64_t cachedClubCount = clubCount;
	if (missed > 0) {
		LOG_WARN("Could not read a name for %" PRIu64 " of %" PRIu64 " clubs", missed, clubCount);
	}
#else
	const uint32_t clubCount = 36289;
	Club *clubs = calloc(clubCount, sizeof(Club));
	if (clubs == NULL) {
		LOG_ERROR("Failed to allocate memory for %" PRIu32 " clubs", clubCount);
		return;
	}
	clubs[1125] = PLAYER_BY_ID_CLUB;
	const uint64_t cachedClubCount = clubCount;
#endif

	ClubsPublish *publish = malloc(sizeof(ClubsPublish));
	if (publish == NULL) {
		LOG_ERROR("Failed to allocate memory to publish the clubs");
		free(clubs);
		return;
	}
	publish->clubs = clubs;
	publish->count = cachedClubCount;
	publish->generation = generation;
	platform_runOnMainThread(publishClubs, publish);

	LOG_DEBUG(
		"Cached %" PRIu64 " clubs in %" PRId64 " microseconds",
		cachedClubCount,
		platform_getMicroseconds() - timeStart);
}

static void cachePlayers(const uint8_t workerIndex) {
#ifdef DEBUG
	const int64_t timeStart = platform_getMicroseconds();
	uint64_t cached = 0;
#endif

#ifndef MOCKS_MODE
	const uint64_t start = stagingPlayerCount * workerIndex / PLAYERS_THREAD_COUNT;
	const uint64_t end = stagingPlayerCount * (workerIndex + 1) / PLAYERS_THREAD_COUNT;

	uint8_t bytes[8];
	readFromMemory(processContext.handle, processContext.moduleBaseAddress + PLAYER_LIST_PTR_BASE, 8, bytes);
	const uint64_t playerStart = hexBytesToInt(bytes, 8);
	for (uint64_t i = start; i < end; i++) {
		if (!atomic_load(&cacheInProgress)) {
			LOG_DEBUG("Ending players cache early");
			return;
		}

		readFromMemory(processContext.handle, playerStart + i * PLAYER_LIST_STRIDE, 8, bytes);
		const uint64_t playerAddress = hexBytesToInt(bytes, 8);
		const uint64_t personAddress = getPersonAddressFromPlayerAddress(processContext.handle, playerAddress);
		const Player player = getPlayer(processContext.handle, true, personAddress, playerAddress);
		if (!player.uid) {
			continue;
		}
		stagingPlayers[i] = player;
#ifdef DEBUG
		++cached;
#endif
	}
#else
	Player playerVini = PLAYER_VINI;
	playerVini.injury.nameIndex = injuryNames_intern(MOCK_INJURY_NAME, sizeof(MOCK_INJURY_NAME) - 1);
	Player playerJeff = PLAYER_JEFF;
	Player playerGk = PLAYER_GK;
	getSortedRoleRatings(&playerVini);
	getSortedRoleRatings(&playerJeff);
	getSortedRoleRatings(&playerGk);
	const uint64_t start = stagingPlayerCount * workerIndex / PLAYERS_THREAD_COUNT;
	const uint64_t end = stagingPlayerCount * (workerIndex + 1) / PLAYERS_THREAD_COUNT;
	for (uint64_t i = start; i < end; i++) {
#ifdef DEBUG
		++cached;
#endif
		if (i % 3 == 0) {
			memcpy(&stagingPlayers[i], &playerGk, sizeof(Player));
		} else {
			memcpy(&stagingPlayers[i], i & 1 ? &playerVini : &playerJeff, sizeof(Player));
		}
	}
#endif

	LOG_DEBUG("Cached %" PRIu64 " players in %" PRId64 " microseconds", cached, platform_getMicroseconds() - timeStart);
}

void cache_run(void) {
	if (atomic_load(&cacheInProgress)) {
		return;
	}

	// The workers compare what they read with the user's club
	manager_readClub(&gameContext.managedClub);
	stagingCareer = game_getCareer(&processContext);

	// Prepare player array for multithreaded writing
#ifndef MOCKS_MODE
	uint8_t bytes[8];
	readFromMemory(processContext.handle, processContext.moduleBaseAddress + PLAYER_LIST_PTR_BASE, 8, bytes);
	const uint64_t playerStart = hexBytesToInt(bytes, 8);
	readFromMemory(processContext.handle, processContext.moduleBaseAddress + PLAYER_LIST_PTR_BASE + 0x08, 8, bytes);
	const uint64_t playerEnd = hexBytesToInt(bytes, 8);
	const uint64_t playerCount = (playerEnd - playerStart) / 8;
#else
	const uint64_t playerCount = 900;
#endif

	// calloc so that slots the workers skip stay zeroed (uid == 0) and are
	// recognisable to compactPlayers().
	free(stagingPlayers);
	stagingPlayers = calloc(playerCount, sizeof(Player));
	if (stagingPlayers == NULL) {
		LOG_ERROR("Failed to allocate memory for %" PRIu64 " players", playerCount);
		stagingPlayerCount = 0;
		return;
	}
	stagingPlayerCount = playerCount;

	// Workers read the generation and the staging buffer, both of which are only ever written here
	// and in cache_clear(), which joins every worker first.
	++cacheGeneration;
	completedThreads = 0;
	atomic_store(&cacheInProgress, true);
	for (uint8_t i = 0; i < THREAD_COUNT; i++) {
		void *arg = (void *)((uintptr_t)cacheGeneration << 32 | i);
		if (threads[i] != NULL) {
			CloseHandle(threads[i]); // the previous run's, which has finished
		}
		threads[i] = (HANDLE)_beginthreadex(NULL, 0, threadFunction, arg, 0, NULL);
		if (threads[i] == NULL) {
			LOG_ERROR("Failed to create cache thread %d; doing its work on this one", i);
			threadFunction(arg);
		}
	}
}

static void onWorkerComplete(void *userData) {
	if ((uint32_t)(uintptr_t)userData != cacheGeneration) {
		LOG_DEBUG("Ignoring worker from an abandoned cache run");
		return;
	}

	// Clearing cacheInProgress any earlier tells the still-running workers to abandon their lists. The players
	// also wait for the clubs and nations, which are published before their workers complete, to score interest.
	if (++completedThreads < THREAD_COUNT) {
		return;
	}
	atomic_store(&cacheInProgress, false);

	interest_update(stagingPlayers, stagingPlayerCount);
	free(gameContext.players);
	gameContext.players = stagingPlayers;
	gameContext.playerCount = stagingPlayerCount;
	stagingPlayers = NULL;
	stagingPlayerCount = 0;

	char buffer[FORMATTER_NUMBER_SIZE];
	snprintf(buffer, sizeof(buffer), "%llu", gameContext.playerCount);
	formatter_printNumber(buffer);
	char bufferStatus[32];
	snprintf(bufferStatus, sizeof(bufferStatus), "%s players cached", buffer);
	ui_setCurrentStatus(bufferStatus);

	const Career career = game_getCareer(&processContext);
	favourites_open(career);
	// If another career was loaded during the run, these may be the previous one's players
	if (career.id == stagingCareer.id && career.created == stagingCareer.created) {
		favourites_update();
	}

	invalidatePlayerTable();
	ui_rebindPlayerWindows();
}
