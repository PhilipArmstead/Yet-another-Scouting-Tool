// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/types.h"
#include "app/helpers/ratings.h"

#include <stdio.h>
#include <string.h>

// Not assert(), which Release builds compile out
#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
			++failures; \
		} \
	} while (0)

int main(void) {
	int failures = 0;

	// Nobody can play a role without 15 in its position
	Player player = {0};
	memset(player.attributes, 50, sizeof(player.attributes));
	memset(player.positions, 14, sizeof(player.positions));
	getSortedRoleRatings(&player);
	for (int i = 0; i < ROLE_COUNT; ++i) {
		CHECK(player.ratings[i].value == CANNOT_PLAY_ROLE);
	}

	// A bad score still beats a role the player can't play
	memset(player.attributes, 25, sizeof(player.attributes));
	player.positions[POSITION_CODE_DC] = 15;
	getSortedRoleRatings(&player);
	CHECK(player.ratings[0].role == ROLE_BALL_PLAYING_DEFENDER);
	CHECK(player.ratings[0].value < 0.f && player.ratings[0].value > -MAX_RATING_VALUE);
	CHECK(player.ratings[1].value == CANNOT_PLAY_ROLE);
	CHECK(getRatingForPosition(&player, POSITION_CODE_DC) == player.ratings[0].value);
	CHECK(getRatingForPosition(&player, POSITION_CODE_ST) == CANNOT_PLAY_ROLE);

	// Either side is enough, every role is kept once, and the best comes first
	memset(player.attributes, 80, sizeof(player.attributes));
	memset(player.positions, 20, sizeof(player.positions));
	player.positions[POSITION_CODE_DL] = 1;
	player.positions[POSITION_CODE_AMR] = 1;
	getSortedRoleRatings(&player);
	int seen = 0;
	for (int i = 0; i < ROLE_COUNT; ++i) {
		seen |= 1 << player.ratings[i].role;
		CHECK(player.ratings[i].value != CANNOT_PLAY_ROLE);
		CHECK(i == 0 || player.ratings[i - 1].value >= player.ratings[i].value);
	}
	CHECK(seen == (1 << ROLE_COUNT) - 1);
	CHECK(getRatingForPosition(&player, POSITION_CODE_DR) == getRatingForRole(&player, ROLE_FULL_BACK));

	// Positions without a role yet
	CHECK(getRatingForPosition(&player, POSITION_CODE_MC) == CANNOT_PLAY_ROLE);
	CHECK(getRatingForPosition(&player, POSITION_CODE_WBL) == CANNOT_PLAY_ROLE);

	CHECK(getRoleWeight(ROLE_BALL_PLAYING_DEFENDER, ATTR_JUM) > getRoleWeight(ROLE_BALL_PLAYING_DEFENDER, ATTR_PAC));
	CHECK(getRoleWeight(ROLE_INSIDE_FORWARD, ATTR_PAC) == 0.f);

	return failures != 0;
}
