// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Reads players out of made-up game memory, which is this process's own.

#include "app/player.h"
#include "app/constants.h"
#include "app/types.h"
#include "core/logger.h"
#include "platform/platform.h"

#include <stdio.h>
#include <string.h>

#define CLUB_ROW_ID 7055

GameContext gameContext = {0};

static int failures = 0;
static uint8_t playerMemory[0x800];
static uint8_t team[0x100];
static uint8_t club[0x100];
static uint8_t contract[CONTRACT_SIZE];

#define CHECK(condition)                                      \
	do {                                                        \
		if (!(condition)) {                                       \
			fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
			++failures;                                             \
		}                                                         \
	} while (0)

// Null pointers, and offsets from them, read as zeroes
bool readFromMemory(void *handle, const uintptr_t address, const size_t length, uint8_t *bytes) {
	(void)handle;
	if (address < 0x10000) {
		memset(bytes, 0, length);
		return false;
	}
	memcpy(bytes, (const void *)address, length);
	return true;
}

uint8_t readByte(void *handle, const uintptr_t address) {
	uint8_t byte;
	readFromMemory(handle, address, 1, &byte);
	return byte;
}

void logger_output(const LogLevel level, const char *message, ...) {
	(void)level;
	(void)message;
}

static void put32(uint8_t *at, const uint32_t value) {
	memcpy(at, &value, sizeof(value));
}

static void putPointer(uint8_t *at, const void *target) {
	memcpy(at, &target, sizeof(target));
}

static Player readPlayer(void) {
	const uint64_t playerAddress = (uint64_t)(uintptr_t)playerMemory;
	return getPlayer(NULL, true, getPersonAddressFromPlayerAddress(NULL, playerAddress), playerAddress);
}

int main(void) {
	uint8_t *person = playerMemory - PLAYER_OFFSET_FROM_PERSON;
	uint8_t *staffPerson = playerMemory - STAFF_OFFSET_FROM_PERSON;
	put32(club + CLUB_OFFSET_ROW_ID, CLUB_ROW_ID);
	putPointer(team + TEAM_OFFSET_CLUB, club);
	putPointer(contract + CONTRACTS_OFFSET_TEAM, team);

	// A youth candidate: in the intake team, with neither a random ID nor a contract
	put32(person + PERSON_OFFSET_UNIQUE_ID, 42);
	putPointer(playerMemory + PLAYER_OFFSET_TEAM, team);
	Player player = readPlayer();
	CHECK(player.uid == 42);
	CHECK(player.clubIndex == CLUB_ROW_ID);
	CHECK(player.trainingClubIndex == CLUB_ROW_ID);

	// A free agent
	put32(person + PERSON_OFFSET_RANDOM_ID, 42);
	putPointer(playerMemory + PLAYER_OFFSET_TEAM, NULL);
	player = readPlayer();
	CHECK(player.uid == 42);
	CHECK(player.clubIndex == -1);
	CHECK(player.trainingClubIndex == -1);

	// Under contract
	putPointer(person + PERSON_OFFSET_CONTRACTS, contract);
	CHECK(readPlayer().clubIndex == CLUB_ROW_ID);

	// Also a member of staff, whose person is further on
	memset(playerMemory, 0, sizeof(playerMemory));
	put32(person + PERSON_OFFSET_UNIQUE_ID, 1);
	put32(person + PERSON_OFFSET_RANDOM_ID, 0x60A0806);
	put32(staffPerson + PERSON_OFFSET_UNIQUE_ID, 43);
	CHECK(readPlayer().uid == 43);

	return failures;
}
