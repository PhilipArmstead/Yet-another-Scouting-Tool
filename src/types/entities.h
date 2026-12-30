// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/constants.h"

#include <stdbool.h>
#include <stdint.h>


// Longest club name: Club de Fútbol Lobos de la Benemérita Universidad Autónoma de Puebla, 71 chars
// Longest club short name: Persatuan Sepakbola Indonesia Karawang, 38 chars
#define CLUB_LONG_NAME_LENGTH 72
#define CLUB_SHORT_NAME_LENGTH 40

typedef struct {
	char name[CLUB_LONG_NAME_LENGTH];
	char shortName[CLUB_SHORT_NAME_LENGTH];
	uint64_t address;
	uint8_t teamType;
	uint8_t trainingFacilities; // 1-20, or 0 if unread
	uint8_t nationTier;					// 1 = major footballing nation
	uint8_t nationIndex;				// 0xFF if unread
	int8_t divisionLevel;				// 0 = top division
	int8_t playingStyle;				// its usual one lately, 0-3; -1 if unknown
	uint16_t reputation;				// the first team's, or 0 if unread
	uint16_t leagueReputation;
	uint16_t divisionReputation; // next season's division once it's known, otherwise the current one
	int32_t squadStrength;			 // or 0 if unread
	uint64_t divisionAddress;
} Club;

// "Saint Vincent and the Grenadines" is the longest at 32 bytes
#define MAX_NATION_STRING_LENGTH 32

typedef struct {
	char name[MAX_NATION_STRING_LENGTH];
	char code[4];
	uint8_t continentId;
	uint8_t regionId;
} Nation;

typedef enum CareerPlanTarget {
	CAREER_PLAN_CLUB = 0,
	CAREER_PLAN_COMPETITION,
	CAREER_PLAN_NATION,
	CAREER_PLAN_CONTINENT,
	CAREER_PLAN_COUNT,
} CareerPlanTarget;

/** The club the user manages. Only written while no cache workers are running. */
typedef struct {
	int64_t clubIndex; // -1 if the user has no club
	struct {
		uint64_t address;
		uint32_t uid;
	} targets[CAREER_PLAN_COUNT]; // what a career plan can name that would mean joining this club
	uint64_t *fierceRivals;				// vector of club addresses
	uint64_t *dislikedPeople;			// vector of person addresses
	float averageRating;					// every player's average match rating in the whole game
	uint16_t divisionReputation;
	uint8_t benefactorType;
	int8_t latestStyle; // of its latest tactic, which decides what its staff look for; 0-3, or -1 if unknown
	bool isTitleLikely; // it's on course to win its division
} ManagedClub;

// TODO: note I only tested players, not all people
// Longest person forename: Kenji Syed Rusydi Al-Asyraf, 27 chars
// Longest person surname: Conceição Benevenuto Malaquias, 32 chars
// Longest person common name: Yamanalage Lakshitha Jayathunga, 31 chars
#define PERSON_FORENAME_LENGTH 32
#define PERSON_SURNAME_LENGTH 32
#define PERSON_COMMON_NAME_LENGTH 32

typedef enum Role {
	ROLE_SWEEPER_KEEPER = 0,
	ROLE_FULL_BACK,
	ROLE_BALL_PLAYING_DEFENDER,
	ROLE_DEFENSIVE_MIDFIELDER,
	ROLE_ATTACKING_MIDFIELDER,
	ROLE_INSIDE_FORWARD,
	ROLE_ADVANCED_FORWARD,
	ROLE_COUNT,
} Role;

typedef struct {
	float value; // CANNOT_PLAY_ROLE if the player can't play it
	Role role;
} Rating;

typedef struct {
	uint16_t days;
	uint16_t year;
	uint8_t time;
} DateTime;

#define MONTH_NAME_LENGTH 12

typedef struct {
	char month[MONTH_NAME_LENGTH];
	char timeString[6];
	uint16_t year;
	uint16_t day;
	uint8_t time;
} DayMonthYearTime;

typedef struct {
	uint16_t days;
	uint16_t year;
} Date;

/** Tells one career from another. Every save of the same career has the same one. */
typedef struct {
	uint32_t id;			// 0 if unknown
	uint32_t created; // the real date and time it was started, packed the way the game does
} Career;

/**
 * Injury names are read straight out of the game and repeat across thousands of players, so they
 * are interned once and referenced by index. Index 0 is the empty string, i.e. "no name".
 */
typedef struct {
	DateTime date;
	uint16_t duration;
	uint16_t nameIndex;
	uint8_t treatmentMask;
} Injury;

typedef struct {
	uint8_t attributes[ATTRIBUTE_COUNT];
	Rating ratings[ROLE_COUNT]; // best first
	char forename[PERSON_FORENAME_LENGTH + 1];
	char surname[PERSON_SURNAME_LENGTH + 1];
	char commonName[PERSON_COMMON_NAME_LENGTH + 1];
	uint8_t nationality[4];
	Injury injury;
	int64_t clubIndex;				 // -1 means unemployed
	int64_t trainingClubIndex; // the loan club for players on loan, otherwise the same as clubIndex
	int64_t previousClubIndex; // -1 means none
	uint64_t personAddress;
	uint64_t playerAddress;
	uint32_t rowId;
	uint32_t rid;
	uint32_t uid;
	uint32_t guideValue;
	uint32_t annualWage;
	int32_t baseValue;
	int32_t askingValue;
	int32_t transferInterest; // in joining the user's club; INTEREST_NONE if it doesn't apply
	int32_t loanInterest;
	float form;							 // how far his recent match ratings are above or below normal, -0.5 to 0.5
	int32_t careerPlanScore; // what his career plans add to his interest in the user's club
	Date dateOfBirth;
	Date joined; // or left his last club, if he's unemployed
	Date contractStart;
	Date contractEnd;
	Date listed;
	uint16_t sharpness;
	int16_t fatigue;
	uint16_t condition;
	uint16_t homeReputation;
	uint16_t currentReputation;
	uint16_t worldReputation;
	uint16_t appearances; // only read for unemployed players and those aged 23 or under
	uint8_t selectedRatingIndex;
	uint8_t positions[15];
	uint8_t age;
	uint8_t ca;
	uint8_t pa;
	uint8_t perceivedPotential;
	uint8_t height;
	uint8_t weight;
	uint8_t morale;
	uint8_t abilityCapTier;
	uint8_t contractType;
	uint8_t contractFlags;
	uint8_t shownStatus; // 1 = star player
	int8_t playingTime;	 // -100 to 100
	int8_t cupPlayingTime;
	int8_t clubLiking;	// of the user's club, negative for dislikes
	bool hasClubPlan;		// for the user's club
	bool hasNationPlan; // to play in its nation
	bool isRollingContract;
	bool isLateBloomer;
	bool isRetiring;
	bool canDevelopQuickly;
	bool isHotProspect;
} Player;

#define GAME_STATUS_STRING_BUFFER_SIZE 32

typedef struct {
	const Player *player;
	float rating;
} BestElevenRow;
