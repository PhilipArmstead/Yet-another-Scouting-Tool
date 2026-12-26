// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ratings.h"

#include <stddef.h>


typedef struct {
	float weight;
	uint8_t attribute;
} RoleWeight;

// Jumping Reach is scored separately from the tables below, because it costs nothing more below 10
#define ADVANCED_FORWARD_JUMPING_REACH 0.02132f
#define DEFENSIVE_MIDFIELDER_JUMPING_REACH 0.00787f
#define BALL_PLAYING_DEFENDER_JUMPING_REACH 0.01182f
#define FULL_BACK_JUMPING_REACH 0.01185f
#define INSIDE_FORWARD_JUMPING_REACH 0.0184f
#define INSIDE_FORWARD_LOW_JUMPING_REACH 0.0086110f // below 10
#define INSIDE_FORWARD_WEAK_FOOT 0.0014587f
#define INSIDE_FORWARD_PACE_ACCELERATION 0.000123828f
#define ATTACKING_MIDFIELDER_JUMPING_REACH 0.0066372f
#define ATTACKING_MIDFIELDER_WEAK_FOOT 0.0010591f
#define ATTACKING_MIDFIELDER_PACE_ACCELERATION 0.000091048f

static const RoleWeight advancedForwardWeights[] = {
	{ 0.02325f, ATTR_ACC },
	{ 0.01721f, ATTR_PAC },
	{ 0.00716f, ATTR_STR },
	{ 0.00570f, ATTR_FIN },
	{ 0.00534f, ATTR_WOR },
	{ 0.00485f, ATTR_BAL },
	{ 0.00438f, ATTR_HEA },
	{ 0.00405f, ATTR_FIR },
	{ 0.00382f, ATTR_ANT },
	{ 0.00333f, ATTR_CNT },
	{ 0.00323f, ATTR_AGI },
	{ 0.00319f, ATTR_CON },
	{ 0.00268f, ATTR_DET },
	{ 0.00260f, ATTR_DRI },
	{ 0.00248f, ATTR_STA },
	{ 0.00208f, ATTR_TEC },
	{ 0.00203f, ATTR_CRO },
	{ 0.00189f, ATTR_POS },
	{ 0.00177f, ATTR_FLA },
	{ 0.00148f, ATTR_BRA },
	{ 0.00119f, ATTR_TCK },
	{ 0.00113f, ATTR_AGG },
	{ 0.00110f, ATTR_CMP },
	{ 0.00087f, ATTR_VIS },
	{ 0.00067f, ATTR_DIR },
	{ 0.00035f, ATTR_LON },
	{ 0.00024f, ATTR_TEA },
	{ -0.00014f, ATTR_PAS },
	{ -0.00087f, ATTR_MAR },
	{ -0.00101f, ATTR_OTB },
	{ -0.00173f, ATTR_DEC },
};

static const RoleWeight defensiveMidfielderWeights[] = {
	{ 0.01733f, ATTR_PAC },
	{ 0.01655f, ATTR_ACC },
	{ 0.00461f, ATTR_DRI },
	{ 0.00412f, ATTR_AGI },
	{ 0.00401f, ATTR_STA },
	{ 0.00352f, ATTR_LON },
	{ 0.00298f, ATTR_ANT },
	{ 0.00289f, ATTR_BAL },
	{ 0.00272f, ATTR_PAS },
	{ 0.00267f, ATTR_CON },
	{ 0.00262f, ATTR_CMP },
	{ 0.00259f, ATTR_WOR },
	{ 0.00256f, ATTR_CNT },
	{ 0.00142f, ATTR_STR },
	{ 0.00137f, ATTR_DEC },
	{ 0.00117f, ATTR_DET },
	{ 0.00095f, ATTR_FIR },
	{ 0.00076f, ATTR_NAT },
	{ 0.00049f, ATTR_TEA },
	{ 0.00046f, ATTR_POS },
	{ 0.00043f, ATTR_CRO },
	{ 0.00041f, ATTR_TCK },
	{ 0.00029f, ATTR_MAR },
	{ 0.00018f, ATTR_TEC },
	{ -0.00009f, ATTR_FIN },
	{ -0.00022f, ATTR_FLA },
	{ -0.00025f, ATTR_BRA },
	{ -0.00035f, ATTR_OTB },
	{ -0.00059f, ATTR_VIS },
	{ -0.00089f, ATTR_HEA },
	{ -0.00139f, ATTR_AGG },
	{ -0.00156f, ATTR_DIR },
};

static const RoleWeight sweeperKeeperWeights[] = {
	{ 0.03746f, ATTR_AGI },
	{ 0.03426f, ATTR_REF },
	{ 0.01233f, ATTR_ACC },
	{ 0.01075f, ATTR_AER },
	{ 0.00440f, ATTR_CNT },
	{ 0.00394f, ATTR_DET },
	{ 0.00346f, ATTR_PAC },
	{ 0.00305f, ATTR_HAN },
	{ 0.00251f, ATTR_CON },
	{ 0.00231f, ATTR_CMD },
	{ 0.00118f, ATTR_FIR },
	{ 0.00092f, ATTR_ANT },
	{ 0.00083f, ATTR_DEC },
	{ 0.00081f, ATTR_ONE },
	{ 0.00077f, ATTR_BRA },
	{ 0.00066f, ATTR_AGG },
	{ 0.00066f, ATTR_WOR },
	{ 0.00061f, ATTR_TEA },
	{ 0.00051f, ATTR_TEC },
	{ 0.00039f, ATTR_THR },
	{ 0.00030f, ATTR_PAS },
	{ 0.00016f, ATTR_CMP },
	{ 0.00014f, ATTR_KIC },
	{ 0.00014f, ATTR_COM },
	{ 0.00005f, ATTR_VIS },
};

static const RoleWeight ballPlayingDefenderWeights[] = {
	{ 0.01414f, ATTR_PAC },
	{ 0.01286f, ATTR_ACC },
	{ 0.00530f, ATTR_DRI },
	{ 0.00425f, ATTR_BAL },
	{ 0.00327f, ATTR_CNT },
	{ 0.00317f, ATTR_ANT },
	{ 0.00313f, ATTR_STR },
	{ 0.00253f, ATTR_WOR },
	{ 0.00232f, ATTR_AGI },
	{ 0.00205f, ATTR_CON },
	{ 0.00180f, ATTR_TCK },
	{ 0.00169f, ATTR_DET },
	{ 0.00149f, ATTR_HEA },
	{ 0.00132f, ATTR_PAS },
	{ 0.00131f, ATTR_POS },
	{ 0.00129f, ATTR_CMP },
	{ 0.00124f, ATTR_STA },
	{ 0.00113f, ATTR_AGG },
	{ 0.00090f, ATTR_FIR },
	{ 0.00073f, ATTR_BRA },
	{ 0.00068f, ATTR_VIS },
	{ 0.00047f, ATTR_DEC },
	{ 0.00023f, ATTR_TEC },
	{ 0.00019f, ATTR_MAR },
	{ 0.00004f, ATTR_CRO },
	{ -0.00008f, ATTR_LON },
	{ -0.00013f, ATTR_FIN },
	{ -0.00015f, ATTR_TEA },
	{ -0.00024f, ATTR_FLA },
	{ -0.00032f, ATTR_DIR },
	{ -0.00040f, ATTR_OTB },
};

static const RoleWeight fullBackWeights[] = {
	{ 0.03107f, ATTR_PAC },
	{ 0.02468f, ATTR_ACC },
	{ 0.00753f, ATTR_STA },
	{ 0.00685f, ATTR_DRI },
	{ 0.00596f, ATTR_AGI },
	{ 0.00461f, ATTR_DET },
	{ 0.00399f, ATTR_WOR },
	{ 0.00371f, ATTR_ANT },
	{ 0.00342f, ATTR_CNT },
	{ 0.00303f, ATTR_BAL },
	{ 0.00283f, ATTR_CON },
	{ 0.00252f, ATTR_STR },
	{ 0.00217f, ATTR_LON },
	{ 0.00215f, ATTR_FIN },
	{ 0.00192f, ATTR_HEA },
	{ 0.00182f, ATTR_DEC },
	{ 0.00154f, ATTR_CRO },
	{ 0.00140f, ATTR_MAR },
	{ 0.00122f, ATTR_FIR },
	{ 0.00117f, ATTR_POS },
	{ 0.00067f, ATTR_AGG },
	{ 0.00049f, ATTR_LTH },
	{ 0.00033f, ATTR_PAS },
	{ 0.00012f, ATTR_TCK },
	{ 0.00009f, ATTR_TEA },
};

// FM27's WM / W weights on straight lines, per point from 10 (see getInsideForwardScore)
static const RoleWeight insideForwardWeights[] = {
	{ 0.0199364f, ATTR_PAC },
	{ 0.0163132f, ATTR_ACC },
	{ 0.0092227f, ATTR_STA },
	{ 0.0068700f, ATTR_DRI },
	{ 0.0066818f, ATTR_ANT },
	{ 0.0055525f, ATTR_STR },
	{ 0.0052231f, ATTR_CNT },
	{ 0.0048937f, ATTR_FIN },
	{ 0.0035762f, ATTR_BAL },
	{ 0.0035762f, ATTR_LON },
	{ 0.0033409f, ATTR_PRE },
	{ 0.0025410f, ATTR_CON },
	{ 0.0022586f, ATTR_AGI },
	{ 0.0019292f, ATTR_WOR },
	{ 0.0015058f, ATTR_PRO },
	{ 0.0009882f, ATTR_VIS },
	{ 0.0007999f, ATTR_SPO },
};

// FM27's AM weights on straight lines, per point from 10 (see getAttackingMidfielderScore)
static const RoleWeight attackingMidfielderWeights[] = {
	{ 0.0136702f, ATTR_PAC },
	{ 0.0128229f, ATTR_ACC },
	{ 0.0064960f, ATTR_STA },
	{ 0.0046602f, ATTR_ANT },
	{ 0.0044130f, ATTR_DRI },
	{ 0.0043424f, ATTR_STR },
	{ 0.0035657f, ATTR_CNT },
	{ 0.0034951f, ATTR_FIN },
	{ 0.0026478f, ATTR_BAL },
	{ 0.0025419f, ATTR_LON },
	{ 0.0025066f, ATTR_PRE },
	{ 0.0021183f, ATTR_AGI },
	{ 0.0019064f, ATTR_CON },
	{ 0.0014828f, ATTR_WOR },
	{ 0.0011297f, ATTR_PRO },
	{ 0.0009885f, ATTR_VIS },
	{ 0.0006002f, ATTR_SPO },
};

/**
 * Expected change in the team's goal difference per match with this player as an Advanced Forward
 * (attack), against a player with 10 in every attribute. The weights were measured in FM24's match
 * engine, per point on the 1-20 scale; attributes are stored as 1-100. Formula v4: in a good player
 * (positive score), acceleration, pace and Jumping Reach pay more, in proportion to the score.
 * Returns CANNOT_PLAY_ROLE for players who can't play up front.
 */
static float getAdvancedForwardScore(const Player *player) {
	if (player->positions[POSITION_CODE_ST] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return CANNOT_PLAY_ROLE;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = 0.00138f * ((float)(left < right ? left : right) / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(advancedForwardWeights) / sizeof(*advancedForwardWeights); ++i) {
		score += advancedForwardWeights[i].weight * ((float)attributes[advancedForwardWeights[i].attribute] / 5.f - 10.f);
	}

	// Jumping Reach below 10 costs nothing more; above it, Heading pays more too
	const float leap = (float)(attributes[ATTR_JUM] > 50 ? attributes[ATTR_JUM] : 50) / 5.f - 10.f;
	score += leap * (ADVANCED_FORWARD_JUMPING_REACH + 0.00141f * ((float)attributes[ATTR_HEA] / 5.f - 10.f));
	if (score <= 0.f) {
		return score;
	}

	const float speed = 0.02325f * ((float)attributes[ATTR_ACC] / 5.f - 10.f)
		+ 0.01721f * ((float)attributes[ATTR_PAC] / 5.f - 10.f) + ADVANCED_FORWARD_JUMPING_REACH * leap;
	return score + 0.191f * speed * score;
}

/**
 * Expected change in the team's goal difference per match with this player as a Defensive Midfielder
 * (support), against a player with 10 in every attribute. Measured in FM24's match engine like the
 * Advanced Forward, per point on the 1-20 scale; linear, as real DMs showed no bend at the top.
 * Returns CANNOT_PLAY_ROLE for players who can't play there.
 */
static float getDefensiveMidfielderScore(const Player *player) {
	if (player->positions[POSITION_CODE_DM] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return CANNOT_PLAY_ROLE;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = 0.00088f * ((float)(left < right ? left : right) / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(defensiveMidfielderWeights) / sizeof(*defensiveMidfielderWeights); ++i) {
		score += defensiveMidfielderWeights[i].weight
			* ((float)attributes[defensiveMidfielderWeights[i].attribute] / 5.f - 10.f);
	}

	// Jumping Reach below 10 costs nothing more
	const float leap = (float)(attributes[ATTR_JUM] > 50 ? attributes[ATTR_JUM] : 50) / 5.f - 10.f;
	return score + DEFENSIVE_MIDFIELDER_JUMPING_REACH * leap;
}

/**
 * Expected change in the team's goal difference per match with this player as a Sweeper Keeper
 * (defend), against a keeper with 10 in every attribute. Measured in FM24's match engine like the
 * Advanced Forward, per point on the 1-20 scale; linear. Attributes not listed did nothing measurable.
 * Returns CANNOT_PLAY_ROLE for players who can't play in goal.
 */
static float getSweeperKeeperScore(const Player *player) {
	if (player->positions[POSITION_CODE_GK] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return CANNOT_PLAY_ROLE;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = 0.00021f * ((float)(left < right ? left : right) / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(sweeperKeeperWeights) / sizeof(*sweeperKeeperWeights); ++i) {
		score += sweeperKeeperWeights[i].weight * ((float)attributes[sweeperKeeperWeights[i].attribute] / 5.f - 10.f);
	}

	return score;
}

/**
 * Expected change in the team's goal difference per match with this player as a Ball Playing Defender
 * (defend) who stays back at corners, against a player with 10 in every attribute. Measured in FM24's
 * match engine like the Advanced Forward, per point on the 1-20 scale. One who is the main target at
 * corners is worth getCornerTargetBonus() more.
 * Returns CANNOT_PLAY_ROLE for players who can't play there.
 */
static float getBallPlayingDefenderScore(const Player *player) {
	if (player->positions[POSITION_CODE_DC] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return CANNOT_PLAY_ROLE;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = -0.00033f * ((float)(left < right ? left : right) / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(ballPlayingDefenderWeights) / sizeof(*ballPlayingDefenderWeights); ++i) {
		score += ballPlayingDefenderWeights[i].weight
			* ((float)attributes[ballPlayingDefenderWeights[i].attribute] / 5.f - 10.f);
	}

	// Jumping Reach below 10 costs nothing more
	const float leap = (float)(attributes[ATTR_JUM] > 50 ? attributes[ATTR_JUM] : 50) / 5.f - 10.f;
	return score
		+ leap * (BALL_PLAYING_DEFENDER_JUMPING_REACH - 0.00045f * ((float)attributes[ATTR_HEA] / 5.f - 10.f));
}

/**
 * Expected change in the team's goal difference per match with this player as a Full-Back (attack), on either
 * side, against a player with 10 in every attribute. Measured in FM24's match engine like the Ball Playing
 * Defender, per point on the 1-20 scale, without the small negative weights (with them, real right-backs came
 * out about 0.07 too low). Returns CANNOT_PLAY_ROLE for players who can't play at right- or left-back.
 */
static float getFullBackScore(const Player *player) {
	if (player->positions[POSITION_CODE_DR] < MINIMUM_POSITIONAL_PROFICIENCY
		&& player->positions[POSITION_CODE_DL] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return CANNOT_PLAY_ROLE;
	}

	const uint8_t *attributes = player->attributes;
	float score = 0.f;
	for (size_t i = 0; i < sizeof(fullBackWeights) / sizeof(*fullBackWeights); ++i) {
		score += fullBackWeights[i].weight * ((float)attributes[fullBackWeights[i].attribute] / 5.f - 10.f);
	}

	// Jumping Reach below 10 costs nothing more
	return score + FULL_BACK_JUMPING_REACH * ((float)(attributes[ATTR_JUM] > 50 ? attributes[ATTR_JUM] : 50) / 5.f - 10.f);
}

/**
 * Expected change in the team's goal difference per match with this player as an Inside Forward (attack), on either
 * wing, against a player with 10 in every attribute. These are FM27's weights on straight lines, (shown - 1) / 19,
 * with its 12.5 x pace x acceleration synergy, in goals per match by the scale of FM24 match-engine profiles: on 12
 * real inside forwards they beat a fit of our own. Written per point from 10, the synergy is a pace x acceleration
 * term plus a share in each table weight. Above 10, Jumping Reach is worth what we measured, about twice FM27's weight.
 * Returns CANNOT_PLAY_ROLE for players who can't play at AML or AMR.
 */
static float getInsideForwardScore(const Player *player) {
	if (player->positions[POSITION_CODE_AML] < MINIMUM_POSITIONAL_PROFICIENCY
		&& player->positions[POSITION_CODE_AMR] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return CANNOT_PLAY_ROLE;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = INSIDE_FORWARD_WEAK_FOOT * ((float)(left < right ? left : right) / 5.f - 10.f)
		+ (attributes[ATTR_JUM] > 50 ? INSIDE_FORWARD_JUMPING_REACH : INSIDE_FORWARD_LOW_JUMPING_REACH)
			* ((float)attributes[ATTR_JUM] / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(insideForwardWeights) / sizeof(*insideForwardWeights); ++i) {
		score += insideForwardWeights[i].weight * ((float)attributes[insideForwardWeights[i].attribute] / 5.f - 10.f);
	}

	return score + INSIDE_FORWARD_PACE_ACCELERATION * ((float)attributes[ATTR_PAC] / 5.f - 10.f)
		* ((float)attributes[ATTR_ACC] / 5.f - 10.f);
}

/**
 * Expected change in the team's goal difference per match with this player as an Attacking Midfielder (attack),
 * against a player with 10 in every attribute. Like the Inside Forward, these are FM27's weights on straight lines,
 * (shown - 1) / 19, with its 12.25 x pace x acceleration synergy, in goals per match by the scale of FM24 match-engine
 * profiles: on 24 real attacking midfielders they put every clear pair in order, better than a fit of our own.
 * Returns CANNOT_PLAY_ROLE for players who can't play at AMC.
 */
static float getAttackingMidfielderScore(const Player *player) {
	if (player->positions[POSITION_CODE_AMC] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return CANNOT_PLAY_ROLE;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = ATTACKING_MIDFIELDER_WEAK_FOOT * ((float)(left < right ? left : right) / 5.f - 10.f)
		+ ATTACKING_MIDFIELDER_JUMPING_REACH * ((float)attributes[ATTR_JUM] / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(attackingMidfielderWeights) / sizeof(*attackingMidfielderWeights); ++i) {
		score += attackingMidfielderWeights[i].weight
			* ((float)attributes[attackingMidfielderWeights[i].attribute] / 5.f - 10.f);
	}

	return score + ATTACKING_MIDFIELDER_PACE_ACCELERATION * ((float)attributes[ATTR_PAC] / 5.f - 10.f)
		* ((float)attributes[ATTR_ACC] / 5.f - 10.f);
}

/**
 * What the player adds to the team's goal difference per match as the main target at its own corners: the difference
 * between two centre-backs in the same role, measured in FM24's match engine, of whom one goes up. Jumping Reach counts
 * from 10 and Heading mostly together with it. It comes on top of the role scores, though the Full-Back's may already
 * count a small part of it. A later test found the same bonus for full-backs, defensive midfielders, inside forwards and
 * strikers, at about two thirds of this size.
 */
float getCornerTargetBonus(const Player *player) {
	const uint8_t *attributes = player->attributes;
	const float leap = (float)(attributes[ATTR_JUM] > 50 ? attributes[ATTR_JUM] : 50) / 5.f - 10.f;
	const float heading = (float)attributes[ATTR_HEA] / 5.f - 10.f;
	return 0.01506f * leap + 0.0001f * heading + 0.0021f * leap * heading;
}

/**
 * How good a penalty taker the player is, 1-20, for match penalties and shootouts alike: a weighted average of the only
 * two attributes that clearly mattered in FM24's match engine. On 14 real takers it put every clear pair in order.
 */
float getPenaltyTakerScore(const Player *player) {
	return (100.f * (float)player->attributes[ATTR_PEN] + 57.f * (float)player->attributes[ATTR_PRE]) / (157.f * 5.f);
}

/** Fills `player->ratings` best first. Roles the player can't play hold CANNOT_PLAY_ROLE, so they come last. */
void getSortedRoleRatings(Player *player) {
	static float (*const getScore[ROLE_COUNT])(const Player *) = {
		[ROLE_SWEEPER_KEEPER] = getSweeperKeeperScore,
		[ROLE_FULL_BACK] = getFullBackScore,
		[ROLE_BALL_PLAYING_DEFENDER] = getBallPlayingDefenderScore,
		[ROLE_DEFENSIVE_MIDFIELDER] = getDefensiveMidfielderScore,
		[ROLE_ATTACKING_MIDFIELDER] = getAttackingMidfielderScore,
		[ROLE_INSIDE_FORWARD] = getInsideForwardScore,
		[ROLE_ADVANCED_FORWARD] = getAdvancedForwardScore,
	};

	for (Role role = 0; role < ROLE_COUNT; ++role) {
		const float value = getScore[role](player);
		uint32_t i = role;
		while (i > 0 && player->ratings[i - 1].value < value) {
			player->ratings[i] = player->ratings[i - 1];
			--i;
		}
		player->ratings[i] = (Rating){ .value = value, .role = role };
	}
}

/** Returns CANNOT_PLAY_ROLE when the player can't play `role`. */
static float getRatingForRole(const Player *player, const Role role) {
	for (uint32_t i = 0; i < ROLE_COUNT; ++i) {
		if (player->ratings[i].role == role) {
			return player->ratings[i].value;
		}
	}

	return CANNOT_PLAY_ROLE;
}

/** Returns CANNOT_PLAY_ROLE when the player can't play the role for `position`, or it has no role yet. */
float getRatingForPosition(const Player *player, const PositionCode position) {
	static const Role roles[POSITION_CODE_COUNT] = {
		[POSITION_CODE_GK] = ROLE_SWEEPER_KEEPER,
		[POSITION_CODE_SW] = ROLE_BALL_PLAYING_DEFENDER,
		[POSITION_CODE_DL] = ROLE_FULL_BACK,
		[POSITION_CODE_DC] = ROLE_BALL_PLAYING_DEFENDER,
		[POSITION_CODE_DR] = ROLE_FULL_BACK,
		[POSITION_CODE_DM] = ROLE_DEFENSIVE_MIDFIELDER,
		[POSITION_CODE_ML] = ROLE_COUNT,
		[POSITION_CODE_MC] = ROLE_COUNT,
		[POSITION_CODE_MR] = ROLE_COUNT,
		[POSITION_CODE_AML] = ROLE_INSIDE_FORWARD,
		[POSITION_CODE_AMC] = ROLE_ATTACKING_MIDFIELDER,
		[POSITION_CODE_AMR] = ROLE_INSIDE_FORWARD,
		[POSITION_CODE_ST] = ROLE_ADVANCED_FORWARD,
		[POSITION_CODE_WBL] = ROLE_COUNT,
		[POSITION_CODE_WBR] = ROLE_COUNT,
	};

	return getRatingForRole(player, roles[position]);
}

/** How much a point of `attribute` is worth in `role`, or 0 when it isn't part of the score. */
float getRoleWeight(const Role role, const uint8_t attribute) {
	static const struct {
		const RoleWeight *weights;
		size_t count;
		float jumpingReach;
	} roles[ROLE_COUNT] = {
		[ROLE_SWEEPER_KEEPER] = {
			sweeperKeeperWeights,
			sizeof(sweeperKeeperWeights) / sizeof(*sweeperKeeperWeights),
			0.f,
		},
		[ROLE_FULL_BACK] = {
			fullBackWeights,
			sizeof(fullBackWeights) / sizeof(*fullBackWeights),
			FULL_BACK_JUMPING_REACH,
		},
		[ROLE_BALL_PLAYING_DEFENDER] = {
			ballPlayingDefenderWeights,
			sizeof(ballPlayingDefenderWeights) / sizeof(*ballPlayingDefenderWeights),
			BALL_PLAYING_DEFENDER_JUMPING_REACH,
		},
		[ROLE_ATTACKING_MIDFIELDER] = {
			attackingMidfielderWeights,
			sizeof(attackingMidfielderWeights) / sizeof(*attackingMidfielderWeights),
			ATTACKING_MIDFIELDER_JUMPING_REACH,
		},
		[ROLE_INSIDE_FORWARD] = {
			insideForwardWeights,
			sizeof(insideForwardWeights) / sizeof(*insideForwardWeights),
			INSIDE_FORWARD_JUMPING_REACH,
		},
		[ROLE_DEFENSIVE_MIDFIELDER] = {
			defensiveMidfielderWeights,
			sizeof(defensiveMidfielderWeights) / sizeof(*defensiveMidfielderWeights),
			DEFENSIVE_MIDFIELDER_JUMPING_REACH,
		},
		[ROLE_ADVANCED_FORWARD] = {
			advancedForwardWeights,
			sizeof(advancedForwardWeights) / sizeof(*advancedForwardWeights),
			ADVANCED_FORWARD_JUMPING_REACH,
		},
	};

	if (attribute == ATTR_JUM) {
		return roles[role].jumpingReach;
	}

	for (size_t i = 0; i < roles[role].count; ++i) {
		if (roles[role].weights[i].attribute == attribute) {
			return roles[role].weights[i].weight;
		}
	}

	return 0.f;
}
