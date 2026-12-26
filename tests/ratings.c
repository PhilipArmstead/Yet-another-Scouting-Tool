// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/helpers/ratings.h"
#include "app/types.h"

#include <stdio.h>
#include <string.h>

// Not assert(), which Release builds compile out
#define CHECK(condition)                                      \
	do {                                                        \
		if (!(condition)) {                                       \
			fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
			++failures;                                             \
		}                                                         \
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
	CHECK(getRatingForPosition(&player, POSITION_CODE_DR) != CANNOT_PLAY_ROLE);

	// Positions without a role yet
	CHECK(getRatingForPosition(&player, POSITION_CODE_MC) == CANNOT_PLAY_ROLE);
	CHECK(getRatingForPosition(&player, POSITION_CODE_WBL) == CANNOT_PLAY_ROLE);

	CHECK(getRoleWeight(ROLE_BALL_PLAYING_DEFENDER, ATTR_PAC) > getRoleWeight(ROLE_BALL_PLAYING_DEFENDER, ATTR_JUM));
	CHECK(getRoleWeight(ROLE_INSIDE_FORWARD, ATTR_PAC) > getRoleWeight(ROLE_INSIDE_FORWARD, ATTR_JUM));

	// Ball Playing Defender who stays back, and the corner bonus: together 0.34782600, the score of
	// fm-24-match-harness tools/player_score.py ROLES["DC"] on the same attributes
	memset(player.attributes, 50, sizeof(player.attributes));
	memset(player.positions, 1, sizeof(player.positions));
	CHECK(getCornerTargetBonus(&player) == 0.f);
	player.positions[POSITION_CODE_DC] = 15;
	player.attributes[ATTR_LEF] = 42;
	player.attributes[ATTR_RIG] = 90;
	player.attributes[ATTR_JUM] = 88;
	player.attributes[ATTR_HEA] = 77;
	player.attributes[ATTR_PAC] = 61;
	player.attributes[ATTR_ACC] = 58;
	player.attributes[ATTR_STR] = 74;
	getSortedRoleRatings(&player);
	const float stayingBack = getRatingForPosition(&player, POSITION_CODE_DC);
	CHECK(stayingBack > 0.14664f && stayingBack < 0.14666f);
	const float cornerTarget = getCornerTargetBonus(&player);
	CHECK(cornerTarget > 0.20117f && cornerTarget < 0.20119f);
	player.attributes[ATTR_JUM] = 31; // below 10, only Heading's own small part is left
	CHECK(getCornerTargetBonus(&player) > 0.00053f && getCornerTargetBonus(&player) < 0.00055f);

	// Inside Forward against fm-24-match-harness tools/player_score.py ROLES["IF"] on the same attributes: 0.26500377
	memset(player.attributes, 50, sizeof(player.attributes));
	memset(player.positions, 1, sizeof(player.positions));
	player.positions[POSITION_CODE_AML] = 15;
	player.attributes[ATTR_PAC] = 83;
	player.attributes[ATTR_ACC] = 77;
	player.attributes[ATTR_STA] = 68;
	player.attributes[ATTR_JUM] = 31;
	player.attributes[ATTR_LEF] = 90;
	player.attributes[ATTR_RIG] = 42;
	player.attributes[ATTR_DRI] = 72;
	player.attributes[ATTR_FIN] = 58;
	player.attributes[ATTR_PRE] = 64;
	player.attributes[ATTR_SPO] = 21;
	getSortedRoleRatings(&player);
	const float insideForward = getRatingForPosition(&player, POSITION_CODE_AMR);
	CHECK(insideForward > 0.265f && insideForward < 0.26501f);

	// Jumping Reach pays more above 10: 18 instead of 6.2 on the same attributes is 0.44492557
	player.attributes[ATTR_JUM] = 90;
	getSortedRoleRatings(&player);
	const float tallInsideForward = getRatingForPosition(&player, POSITION_CODE_AML);
	CHECK(tallInsideForward > 0.44492f && tallInsideForward < 0.44493f);
	player.attributes[ATTR_JUM] = 31;

	// Attacking Midfielder against tools/player_score.py ROLES["AM"] on the same attributes: 0.18772829
	CHECK(getRatingForPosition(&player, POSITION_CODE_AMC) == CANNOT_PLAY_ROLE);
	player.positions[POSITION_CODE_AMC] = 15;
	getSortedRoleRatings(&player);
	const float attackingMidfielder = getRatingForPosition(&player, POSITION_CODE_AMC);
	CHECK(attackingMidfielder > 0.18772f && attackingMidfielder < 0.18774f);
	CHECK(getRoleWeight(ROLE_ATTACKING_MIDFIELDER, ATTR_PAC) > getRoleWeight(ROLE_ATTACKING_MIDFIELDER, ATTR_JUM));

	// Penalty taker against tools/player_score.py PEN: Penalty Taking 13 and Pressure 16 beat 16 and 7
	player.attributes[ATTR_PEN] = 65;
	player.attributes[ATTR_PRE] = 80;
	const float nervesOfSteel = getPenaltyTakerScore(&player);
	CHECK(nervesOfSteel > 14.089f && nervesOfSteel < 14.09f);
	player.attributes[ATTR_PEN] = 80;
	player.attributes[ATTR_PRE] = 35;
	CHECK(getPenaltyTakerScore(&player) > 12.732f && getPenaltyTakerScore(&player) < 12.733f);

	return failures != 0;
}
