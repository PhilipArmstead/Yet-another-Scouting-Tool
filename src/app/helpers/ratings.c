// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ratings.h"

#include "types/position.h"

#include <math.h>


int positionGroupToIndices(const PositionGrouped p, int outIndices[5]) {
	/* returns number of indices filled in outIndices (max 5) */
	int n = 0;
	switch (p) {
		case POSITION_GROUPED_GK: outIndices[n++] = POSITION_CODE_GK;
			break;
		case POSITION_GROUPED_FB: outIndices[n++] = POSITION_CODE_DL;
			outIndices[n++] = POSITION_CODE_DR;
			break;
		case POSITION_GROUPED_CB: outIndices[n++] = POSITION_CODE_DC;
			break;
		case POSITION_GROUPED_WB: outIndices[n++] = POSITION_CODE_WBL;
			outIndices[n++] = POSITION_CODE_WBR;
			break;
		case POSITION_GROUPED_DM: outIndices[n++] = POSITION_CODE_DM;
			break;
		case POSITION_GROUPED_MC: outIndices[n++] = POSITION_CODE_MC;
			break;
		case POSITION_GROUPED_W: outIndices[n++] = POSITION_CODE_ML;
			outIndices[n++] = POSITION_CODE_MR;
			outIndices[n++] = POSITION_CODE_AML;
			outIndices[n++] = POSITION_CODE_AMR;
			break;
		case POSITION_GROUPED_AM: outIndices[n++] = POSITION_CODE_AMC;
			break;
		default: outIndices[n++] = POSITION_CODE_ST;
			break;
	}
	return n;
}

/** Ratings are computed per grouped role, so several position codes share one entry. */
PositionGrouped positionCodeToGroup(const PositionCode position) {
	static const PositionGrouped groups[POSITION_CODE_COUNT] = {
		[POSITION_CODE_GK] = POSITION_GROUPED_GK,
		[POSITION_CODE_SW] = POSITION_GROUPED_CB,
		[POSITION_CODE_DL] = POSITION_GROUPED_FB,
		[POSITION_CODE_DC] = POSITION_GROUPED_CB,
		[POSITION_CODE_DR] = POSITION_GROUPED_FB,
		[POSITION_CODE_DM] = POSITION_GROUPED_DM,
		[POSITION_CODE_ML] = POSITION_GROUPED_W,
		[POSITION_CODE_MC] = POSITION_GROUPED_MC,
		[POSITION_CODE_MR] = POSITION_GROUPED_W,
		[POSITION_CODE_AML] = POSITION_GROUPED_W,
		[POSITION_CODE_AMC] = POSITION_GROUPED_AM,
		[POSITION_CODE_AMR] = POSITION_GROUPED_W,
		[POSITION_CODE_ST] = POSITION_GROUPED_ST,
		[POSITION_CODE_WBL] = POSITION_GROUPED_WB,
		[POSITION_CODE_WBR] = POSITION_GROUPED_WB,
	};

	return groups[position];
}

/**
 * Returns the player's rating for the grouped role that owns `position`, or 0 when they have none.
 * `player->ratings` is sorted value-descending, so the first entry matching the role is the real
 * one and any zeroed trailing entries are never reached first.
 */
float getRatingForPosition(const Player *player, const PositionCode position) {
	const PositionGrouped group = positionCodeToGroup(position);
	for (PositionGrouped i = 0; i < POSITION_GROUPED_COUNT; ++i) {
		if (player->ratings[i].position == group) {
			return player->ratings[i].value;
		}
	}

	return 0.f;
}

/**
 * Expected change in the team's goal difference per match with this player as an Advanced Forward
 * (attack), against a player with 10 in every attribute. The weights were measured in FM24's match
 * engine, per point on the 1-20 scale; attributes are stored as 1-100. Formula v4: in a good player
 * (positive score), acceleration, pace and Jumping Reach pay more, in proportion to the score.
 * Returns -INFINITY for players who can't play up front, which sorts them below every forward.
 */
float getAdvancedForwardScore(const Player *player) {
	static const struct {
		float weight;
		uint8_t attribute;
	} weights[] = {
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

	if (player->positions[POSITION_CODE_ST] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return -INFINITY;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = 0.00138f * ((float)(left < right ? left : right) / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(weights) / sizeof(*weights); ++i) {
		score += weights[i].weight * ((float)attributes[weights[i].attribute] / 5.f - 10.f);
	}

	// Jumping Reach below 10 costs nothing more; above it, Heading pays more too
	const float leap = (float)(attributes[ATTR_JUM] > 50 ? attributes[ATTR_JUM] : 50) / 5.f - 10.f;
	score += leap * (0.02132f + 0.00141f * ((float)attributes[ATTR_HEA] / 5.f - 10.f));
	if (score <= 0.f) {
		return score;
	}

	const float speed = 0.02325f * ((float)attributes[ATTR_ACC] / 5.f - 10.f)
		+ 0.01721f * ((float)attributes[ATTR_PAC] / 5.f - 10.f) + 0.02132f * leap;
	return score + 0.191f * speed * score;
}

/**
 * Expected change in the team's goal difference per match with this player as a Defensive Midfielder
 * (support), against a player with 10 in every attribute. Measured in FM24's match engine like the
 * Advanced Forward, per point on the 1-20 scale; linear, as real DMs showed no bend at the top.
 * Returns -INFINITY for players who can't play there, which sorts them below every midfielder.
 */
float getDefensiveMidfielderScore(const Player *player) {
	static const struct {
		float weight;
		uint8_t attribute;
	} weights[] = {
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

	if (player->positions[POSITION_CODE_DM] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return -INFINITY;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = 0.00088f * ((float)(left < right ? left : right) / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(weights) / sizeof(*weights); ++i) {
		score += weights[i].weight * ((float)attributes[weights[i].attribute] / 5.f - 10.f);
	}

	// Jumping Reach below 10 costs nothing more
	const float leap = (float)(attributes[ATTR_JUM] > 50 ? attributes[ATTR_JUM] : 50) / 5.f - 10.f;
	return score + 0.00787f * leap;
}

/**
 * Expected change in the team's goal difference per match with this player as a Sweeper Keeper
 * (defend), against a keeper with 10 in every attribute. Measured in FM24's match engine like the
 * Advanced Forward, per point on the 1-20 scale; linear. Attributes not listed did nothing measurable.
 * Returns -INFINITY for players who can't play in goal, which sorts them below every keeper.
 */
float getSweeperKeeperScore(const Player *player) {
	static const struct {
		float weight;
		uint8_t attribute;
	} weights[] = {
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

	if (player->positions[POSITION_CODE_GK] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return -INFINITY;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = 0.00021f * ((float)(left < right ? left : right) / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(weights) / sizeof(*weights); ++i) {
		score += weights[i].weight * ((float)attributes[weights[i].attribute] / 5.f - 10.f);
	}

	return score;
}

/**
 * Expected change in the team's goal difference per match with this player as a Ball Playing Defender
 * (defend) who goes up for corners, against a player with 10 in every attribute. Measured in FM24's
 * match engine like the Advanced Forward, per point on the 1-20 scale. For a centre-back who stays
 * back, Jumping Reach and Heading are worth less than half of this; the order hardly changes.
 * Returns -INFINITY for players who can't play there, which sorts them below every centre-back.
 */
float getBallPlayingDefenderScore(const Player *player) {
	static const struct {
		float weight;
		uint8_t attribute;
	} weights[] = {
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
		{ 0.00159f, ATTR_HEA },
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

	if (player->positions[POSITION_CODE_DC] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return -INFINITY;
	}

	const uint8_t *attributes = player->attributes;
	const uint8_t left = attributes[ATTR_LEF];
	const uint8_t right = attributes[ATTR_RIG];
	float score = -0.00033f * ((float)(left < right ? left : right) / 5.f - 10.f);
	for (size_t i = 0; i < sizeof(weights) / sizeof(*weights); ++i) {
		score += weights[i].weight * ((float)attributes[weights[i].attribute] / 5.f - 10.f);
	}

	// Jumping Reach below 10 costs nothing more; above it, Heading pays more too
	const float leap = (float)(attributes[ATTR_JUM] > 50 ? attributes[ATTR_JUM] : 50) / 5.f - 10.f;
	return score + leap * (0.02688f + 0.00165f * ((float)attributes[ATTR_HEA] / 5.f - 10.f));
}

/**
 * Expected change in the team's goal difference per match with this player as a Full-Back (attack), on either
 * side, against a player with 10 in every attribute. Measured in FM24's match engine like the Ball Playing
 * Defender, per point on the 1-20 scale, without the small negative weights (with them, real right-backs came
 * out about 0.07 too low). Returns -INFINITY for players who can't play at right- or left-back.
 */
float getFullBackScore(const Player *player) {
	static const struct {
		float weight;
		uint8_t attribute;
	} weights[] = {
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

	if (player->positions[POSITION_CODE_DR] < MINIMUM_POSITIONAL_PROFICIENCY
		&& player->positions[POSITION_CODE_DL] < MINIMUM_POSITIONAL_PROFICIENCY) {
		return -INFINITY;
	}

	const uint8_t *attributes = player->attributes;
	float score = 0.f;
	for (size_t i = 0; i < sizeof(weights) / sizeof(*weights); ++i) {
		score += weights[i].weight * ((float)attributes[weights[i].attribute] / 5.f - 10.f);
	}

	// Jumping Reach below 10 costs nothing more
	return score + 0.01185f * ((float)(attributes[ATTR_JUM] > 50 ? attributes[ATTR_JUM] : 50) / 5.f - 10.f);
}
