// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "interest.h"
#include "app/entities.h"
#include "app/helpers/vector.h"

#include <stdlib.h>


/*
 * This follows the game's own calculation, with reasons in the order it adds them up. The knowledge base's notes on player
 * interest say where each number came from.
 *
 * shortcut: covers the main reasons only, add unhappiness, continental football and going home if they explain mismatches
 */

#define CONTINENT_AFRICA 1
#define CONTINENT_EUROPE 3
#define CONTINENT_SOUTH_AMERICA 6
#define REGION_BRITISH_ISLES 14

#define CONTRACT_TYPE_AMATEUR 2
#define CONTRACT_TYPE_YOUTH 3
#define CONTRACT_TYPE_NON_CONTRACT 4

#define MAX_CLUB_REPUTATION_SCORE 27000

// shortcut: assumes typical staff (1-20), read the assistant manager's own attributes if he's much better or worse
#define JUDGING_ABILITY 12
#define JUDGING_POTENTIAL 10

static inline int32_t minimum(const int32_t a, const int32_t b) {
	return a < b ? a : b;
}

static inline int32_t maximum(const int32_t a, const int32_t b) {
	return a > b ? a : b;
}

static inline int32_t scale(const int32_t value, const double factor) {
	return (int32_t)((double)value * factor);
}

static inline int32_t daysBetween(const Date from, const Date to) {
	return 365 * (to.year - from.year) + to.days - from.days;
}

static inline int32_t getReputation(const Club *club) {
	return club && club->reputation ? club->reputation : 1500;
}

static inline bool isTransferListed(const Player *player) {
	return player->contractFlags & (CONTRACT_FLAG_TRANSFER_LISTED | CONTRACT_FLAG_LISTED_BY_REQUEST);
}

static inline bool isUnemployed(const Player *player) {
	return player->clubIndex < 0;
}

static inline bool isGoalkeeper(const Player *player) {
	return player->positions[POSITION_CODE_GK] >= 15;
}

static inline int32_t getLoyalty(const Player *player) {
	return player->attributes[ATTR_LOY] / 5;
}

/** A youngster who isn't for sale; the game won't let him weigh up some parts of an offer. */
static inline bool isUnavailableYoungster(const Player *player, const uint8_t maximumAge) {
	return !isUnemployed(player) && !isTransferListed(player) &&
				 !(player->contractFlags & CONTRACT_FLAG_AVAILABLE) &&
				 (player->contractType == CONTRACT_TYPE_YOUTH || player->age <= maximumAge);
}

static int32_t getContractDaysLeft(const Player *player, const Date today) {
	if (player->isRollingContract) {
		return 365;
	}
	if (player->contractEnd.year <= 1900) {
		return 0;
	}
	return daysBetween(today, player->contractEnd);
}

uint8_t interest_getStatus(const Player *player) {
	static const uint8_t shownStatuses[] = {10, 9, 8, 7, 7, 7, 6, 6, 5, 4, 4, 4, 3, 2, 8, 7, 7, 7, 7, 7, 5, 1};
	const uint8_t shown = player->shownStatus >= 1 && player->shownStatus <= sizeof(shownStatuses)
													? shownStatuses[player->shownStatus - 1]
													: 0;

	const int8_t playingTime = player->playingTime;
	const bool isProspect = player->age <= 21;
	uint8_t actual;
	if (playingTime >= 85) {
		actual = player->shownStatus == 1 ? 10 : 9;
	} else if (playingTime >= 60) {
		actual = 8;
	} else if (
		((player->shownStatus & 0xFC) == 0x10 && player->cupPlayingTime >= 0) ||
		(playingTime >= 30 && player->positions[POSITION_CODE_GK] < 18)) {
		actual = 7;
	} else if (playingTime >= 10) {
		actual = isProspect ? 4 : 6;
	} else if (isProspect) {
		actual = 3;
	} else {
		actual = playingTime >= -10 ? 5 : 1;
	}

	return shown > actual ? shown : actual;
}

/** How good a player has to be for this status at the club. */
static int32_t getStatusBar(const Club *club, const uint8_t status) {
	// shortcut: uses the figure the game last stored however old it is, rebuild it from the squad if other clubs' go stale
	const int32_t strength = club->squadStrength > 0 ? club->squadStrength : minimum(25000, 4 * getReputation(club));
	switch (status) {
		case 10: return scale(strength, 1.1);
		case 8: return scale(strength, 0.96);
		case 7: return minimum(33000, scale(strength, 0.92));
		case 6: return minimum(30000, scale(strength, 0.8));
		case 5: return minimum(30000, scale(strength, 0.75));
		default: return strength;
	}
}

static bool looksTooGoodFor(const Player *player, const Club *club) {
	return 220 * player->perceivedPotential > scale(getStatusBar(club, 9), getReputation(club) >= 8000 ? 1.2 : 1.1);
}

/** Whether his ability earns him this status (5 or above) at the club. */
static bool isGoodEnough(const Player *player, const Club *club, uint8_t status) {
	if (player->contractType == CONTRACT_TYPE_YOUTH) {
		return false;
	}
	if (player->age < 22) {
		status = (uint8_t)maximum(status, 7); // Anything between a prospect and a squad player counts as a prospect
	}
	if (status == 7 && club->divisionReputation < 110) {
		status = 8;
	}
	return 220 * player->ca >= getStatusBar(club, status);
}

static int32_t scoreClubReputation(const Offer *offer, const uint8_t currentStatus) {
	const Player *player = offer->player;
	if (offer->from == NULL) {
		return 0;
	}

	const int32_t yours = minimum(MAX_CLUB_REPUTATION_SCORE, 3 * getReputation(offer->to));
	int32_t his = minimum(MAX_CLUB_REPUTATION_SCORE, 3 * getReputation(offer->from));
	if (isUnemployed(player)) {
		const int32_t days = daysBetween(player->joined, offer->today);
		if (!player->appearances || days >= 90) {
			return 0;
		}
		if (220 * player->ca < getStatusBar(offer->from, 7)) {
			his = minimum(his, scale(yours, 1.2));
		}
		his = scale(his, days < 30 ? 0.9 : 0.8);
	} else if (currentStatus <= 6 && currentStatus != 4) {
		his = scale(his, 0.8);
	}

	int32_t score = 0;
	if (!offer->isLoan) {
		score = yours - his;
		if (score <= -4001) {
			score *= 5;
		} else if (score <= -3001) {
			score *= 4;
		} else if (score <= -2001) {
			score *= 3;
		} else if (score <= -1001) {
			score *= 2;
		}
	}

	int32_t ownReputation = yours - minimum(MAX_CLUB_REPUTATION_SCORE, 3 * player->worldReputation);
	if (ownReputation <= -1001) {
		ownReputation *= offer->isLoan ? 4 : 2;
	}
	score += minimum(0, ownReputation);
	const bool isPrized = !offer->isLoan && isUnavailableYoungster(player, 19) && looksTooGoodFor(player, offer->to);
	return score < 0 && isPrized ? 5 * score : score;
}

static int32_t scoreLeagueReputation(const Offer *offer) {
	const Player *player = offer->player;
	const Club *from = offer->from;
	const Club *to = offer->to;
	if (player->hasClubPlan || player->hasNationPlan) {
		return 0;
	}
	if (from == NULL || !from->divisionReputation || !to->divisionReputation) {
		return 0;
	}
	if (isUnemployed(player)
				? 220 * player->ca < getStatusBar(from, 7)
				: !isGoodEnough(player, from, getContractDaysLeft(player, offer->today) <= 200 ? 7 : 5)) {
		return 0;
	}

	const int32_t new = scale(to->divisionReputation, to->divisionLevel > 0 ? 0.8 : 1);
	const int32_t old = scale(from->divisionReputation, from->divisionLevel > 0 ? 0.8 : 1);
	const int32_t difference = new - old;
	int32_t score = 100 * difference;
	if (offer->isLoan) {
		if (difference <= 100) {
			return 0;
		}
	} else if (!isUnemployed(player)) {
		if (new > 1.75 * old) {
			score *= 5;
		} else if (new > 1.1 * old) {
			score *= 3;
		} else if (!isTransferListed(player)) {
			if (old > 1.75 * new) {
				score *= 6;
			} else if (old > 1.1 * new) {
				score *= 4;
			}
		}
	}

	if (
		difference < 0 &&
		getReputation(from) > getReputation(to) &&
		daysBetween(player->joined, offer->today) <= 500) {
		score = scale(score, 1.5);
	}
	return score;
}

static inline int32_t getAttribute(const Player *player, const uint8_t attribute) {
	return maximum(1, minimum(20, (player->attributes[attribute] + 2) / 5));
}

/** What the club's staff make of his CA: they favour the qualities their playing style needs. */
static int32_t judgeAbility(const Offer *offer) {
	static const uint8_t styles[][5] = {
		{ATTR_PAS, ATTR_CMP, ATTR_FIR, ATTR_TEC},
		{ATTR_WOR, ATTR_PAC, ATTR_STR, ATTR_STA, ATTR_AGG},
		{ATTR_TEA, ATTR_DEC, ATTR_VER, ATTR_CNT},
		{ATTR_STR, ATTR_JUM, ATTR_HEA, ATTR_BRA},
	};
	const Player *player = offer->player;
	const int32_t ca = player->ca;
	int32_t divisor = 1;
	if (ca <= 60) {
		divisor = 5;
	} else if (ca <= 80) {
		divisor = 4;
	} else if (ca <= 100) {
		divisor = 3;
	} else if (ca <= 130) {
		divisor = 2;
	}
	const int32_t doubt = (20 - JUDGING_ABILITY) / divisor;

	int32_t bias = 0;
	const int8_t style = offer->managedClub->latestStyle;
	if (style >= 0) {
		const int32_t standard = getReputation(offer->to) / 100;
		int32_t fit = -50;
		if (standard < 50) {
			fit = -(maximum(35, minimum(45, standard)) + 5);
		} else if (standard > 50) {
			fit = -(maximum(55, minimum(65, standard)) - 5);
		}
		for (uint8_t i = 0; i < (style == 1 ? 5 : 4); ++i) {
			fit += getAttribute(player, styles[style][i]);
		}
		bias = maximum(-3, minimum(3, fit / 2));
		if (bias < 0 && player->age <= 23 && player->perceivedPotential > ca) {
			bias = maximum(bias, minimum(10, (player->perceivedPotential - ca) / 5) - 10);
		} else if (bias > 0 && isGoalkeeper(player)) {
			bias /= 3;
		}
	}

	static const uint8_t reliability[] = {ATTR_DET, ATTR_CON, ATTR_NAT, ATTR_IMP};
	int32_t rating = 220 * (ca + maximum(-doubt, minimum(doubt, bias)));
	for (uint8_t i = 0; i < sizeof(reliability); ++i) {
		const int32_t value = getAttribute(player, reliability[i]);
		if (value >= 15) {
			rating += scale(rating, 0.003 * (value - 14));
		} else if (value <= 5) {
			rating -= scale(rating, 0.003 * (6 - value));
		}
	}
	return maximum(1, (rating + 109) / 220);
}

static int32_t judgePotential(const Player *player) {
	if (player->isLateBloomer) {
		return minimum(player->pa, player->ca + player->ca / 20);
	}
	const int32_t insight = player->age <= 15 ? minimum(7, JUDGING_POTENTIAL) : JUDGING_POTENTIAL;
	return (insight * player->pa + (20 - insight) * player->perceivedPotential) / 20;
}

static int32_t getAbilityRating(const Offer *offer, const uint8_t offered) {
	const Player *player = offer->player;
	int32_t rating = judgeAbility(offer);
	if (!offer->isLoan && !isUnemployed(player) && player->age < 26) {
		rating += (judgePotential(player) - rating) / 4;
	}
	rating *= 220;
	const bool isFormIgnored = (offer->isLoan && player->age < 23) ||
														 (!isUnemployed(player) && isTransferListed(player) && offered <= 7);
	if (!isFormIgnored) {
		const int32_t change = scale(rating / 4, player->form);
		rating += change > 0 && player->age >= 30 ? change / 2 : change;
	}

	if (isGoalkeeper(player)) {
		return minimum(37000, rating < 30000 ? rating : scale(rating, 0.98));
	}
	if (player->age <= 23 && player->appearances <= 10 && player->baseValue <= 7500000) {
		rating = scale(rating, 0.9);
	}
	return minimum(!isUnemployed(player) && isTransferListed(player) ? 36000 : 38000, rating);
}

static int32_t scoreAbility(const Offer *offer, const uint8_t offered) {
	const Player *player = offer->player;
	const Club *to = offer->to;
	const int32_t reputation = getReputation(to);
	const bool isEmployed = !isUnemployed(player);

	if (!offer->isLoan && isUnavailableYoungster(player, 17)) {
		return 0;
	}
	if (player->age >= 30 && player->worldReputation >= 6250 && to->divisionLevel > 0) {
		return -50000;
	}

	// shortcut: skips the boosts particular nations and the Premier League add, needed once you manage a top-flight club
	int32_t bar = maximum(8500, getStatusBar(to, 9));
	const int32_t rating = getAbilityRating(offer, offered);
	if (
		!offer->isLoan && offer->managedClub->benefactorType == 2 && to->divisionLevel > 0 &&
		(offer->from == NULL || to->divisionLevel - offer->from->divisionLevel <= 1)) {
		bar = scale(bar, 1.05);
	}

	if (!isEmployed) {
		const int32_t daysUnemployed = daysBetween(player->joined, offer->today);
		if (daysUnemployed >= 60 && daysUnemployed <= 499) {
			bar = scale(bar, isGoalkeeper(player) && rating >= 30000 ? 1.2 : 1.1);
		}
	} else if (player->contractFlags & CONTRACT_FLAG_LISTED_BY_REQUEST) {
		if (!offer->isLoan && player->worldReputation < 0.95 * reputation) {
			bar = scale(bar, isGoalkeeper(player) ? 1.12 : 1.08);
		}
	} else {
		const int32_t daysLeft = getContractDaysLeft(player, offer->today);
		if (daysLeft < 400 && player->currentReputation < reputation) {
			bar = scale(bar, daysLeft < 200 ? 1.08 : 1.06);
		} else if (player->worldReputation > 1.1 * reputation) {
			bar = scale(bar, 0.95);
		}
	}

	int32_t score = bar - rating;
	if (offer->isLoan) {
		score *= score < 0 ? 10 : 4;
	} else if (!isEmployed) {
		score *= score > 0 && player->askingValue >= 60000 ? 15 : 4;
	} else {
		score *= reputation < getReputation(offer->from) ? 8 : 4;
	}

	if (score < 0 && isEmployed && player->age >= 24 && player->clubLiking == 0) {
		const double ratio = (double)player->currentReputation / reputation;
		if (ratio > 1.4) {
			score *= 20;
		} else if (ratio > 1.3) {
			score *= 10;
		} else if (ratio > 1.2) {
			score *= 5;
		} else if (ratio > 0.9) {
			score *= 2;
		}
	}
	return score > 0 && player->isRetiring ? score / 10 : score;
}

static int32_t scoreStatus(const Offer *offer, const uint8_t offered) {
	const Player *player = offer->player;
	const Club *from = offer->from;
	const Club *to = offer->to;
	const int32_t reputation = getReputation(to);
	if (!offer->isLoan && isUnavailableYoungster(player, 17)) {
		return 0;
	}
	if (offered == 1 || (offered == 5 && player->age < 22)) {
		return INTEREST_REFUSES;
	}

	int32_t current;
	int32_t goodwill = 5 * (reputation - player->currentReputation);
	if (isUnemployed(player)) {
		current = player->age >= 22 ? 7 : 3;
	} else {
		current = interest_getStatus(player);
		if (current == 1 && isTransferListed(player)) {
			current = isGoodEnough(player, to, 6) ? 6 : 5;
		}
		if (current == 4 || (current == 6 && isGoalkeeper(player))) {
			current = 7; // Prospects want to be squad players
		}
		if (offered <= 6 && current <= 4 && !(player->contractFlags & CONTRACT_FLAG_AVAILABLE)) {
			const double factor = getLoyalty(player) / 100.0 + 1.1 +
														(from && from->divisionAddress == to->divisionAddress ? 0.3 : 0);
			const int32_t drop = (int32_t)(reputation - getReputation(from) * factor);
			if (drop < 0) {
				return 8 * drop;
			}
		}
		if (goodwill < 0 && from) {
			if (to->divisionLevel >= 2 && from->divisionLevel == 0) {
				goodwill *= 5;
			}
			goodwill += 10 * minimum(0, reputation - getReputation(from));
		}
	}
	if (offer->isLoan && player->age >= 21) {
		current = maximum(6, current);
	}

	int32_t difference = offered - current;
	if (difference < 0 && offered == 6) {
		--difference;
	}
	int32_t score = difference * player->currentReputation;
	if (difference == 0) {
		return 0;
	}
	if (difference > 0) {
		return maximum(0, score + goodwill);
	}
	if (
		offered <= 6 &&
		(player->worldReputation >= 4000 || (isGoalkeeper(player) && player->worldReputation >= 2250))) {
		if (player->currentReputation > 0.85 * reputation) {
			score *= isGoalkeeper(player) ? 30 : 10;
		} else if (player->currentReputation > 0.7 * reputation) {
			score *= 5;
		}
	}
	return minimum(0, score - goodwill);
}

/** Youngsters like a loan to a club that plays the way their own does. */
static int32_t scoreStyle(const Offer *offer) {
	const Player *player = offer->player;
	const bool isMatch = offer->isLoan && offer->from && player->age <= 23 &&
											 offer->to->playingStyle >= 0 && offer->to->playingStyle == offer->from->playingStyle;
	return isMatch ? 2 * player->currentReputation : 0;
}

/** How much he'd like to join a team on course for the title, if it's no more than a division away. */
static int32_t scoreTitleRace(const Offer *offer) {
	// shortcut: only counts first place, the game also likes other promotion places and dislikes relegation places
	const Player *player = offer->player;
	const Club *from = offer->from;
	const Club *to = offer->to;
	if (offer->isLoan || !offer->managedClub->isTitleLikely) {
		return 0;
	}
	if (from && abs(from->divisionLevel - to->divisionLevel) > (from->nationIndex == to->nationIndex)) {
		return 0;
	}
	if (isUnemployed(player)) {
		return 2 * player->currentReputation;
	}
	return player->currentReputation * (interest_getStatus(player) == 4 ? 1 : 2 * maximum(1, to->divisionLevel));
}

static int32_t scoreTransferListed(const Offer *offer) {
	const Player *player = offer->player;
	const Club *from = offer->from;
	const Club *to = offer->to;
	if (isUnemployed(player) || !isTransferListed(player)) {
		return 0;
	}

	int32_t score = player->currentReputation;
	const int32_t levelsDown = from ? to->divisionLevel - from->divisionLevel : 0;
	const bool isBigStepDown = levelsDown > 1 || (levelsDown == 1 && from->nationIndex != to->nationIndex);
	if (!isBigStepDown && player->worldReputation < 6000) {
		score *= 2;
		if (player->contractFlags & CONTRACT_FLAG_LISTED_BY_REQUEST) {
			score = scale(score, 1.25);
		}
		if (daysBetween(player->listed, offer->today) >= 30) {
			score = scale(score, 1.25);
		}
	}
	if (isGoalkeeper(player)) {
		score = scale(score, 2.5);
	}

	const int32_t reputation = getReputation(to);
	const int32_t tooGood = player->currentReputation - reputation +
													4 * maximum(0, player->worldReputation - reputation);
	return maximum(0, score - maximum(0, 2 * tooGood));
}

static int32_t scoreLoanListed(const Offer *offer) {
	const Player *player = offer->player;
	const Club *from = offer->from;
	if (!offer->isLoan || from == NULL || !(player->contractFlags & CONTRACT_FLAG_LOAN_LISTED)) {
		return 0;
	}

	const bool isSameNation = offer->to->nationIndex == from->nationIndex ||
														offer->to->nationIndex == player->nationality[0];
	const int32_t tooGood = maximum(
		0,
		(isSameNation ? 2 : 20) * (player->currentReputation - getReputation(offer->to)));
	const int32_t score = maximum(0, player->currentReputation - tooGood);
	const bool isStale = isTransferListed(player) && player->worldReputation < 6000 &&
											 daysBetween(player->listed, offer->today) >= 30;
	return isStale ? 2 * score : score;
}

static int32_t scoreJustJoined(const Offer *offer, const uint8_t offered) {
	const Player *player = offer->player;
	if (
		isUnemployed(player) || isTransferListed(player) || player->contractType == CONTRACT_TYPE_YOUTH ||
		(offer->isLoan && interest_getStatus(player) < 5)) {
		return 0;
	}

	const int32_t daysLeft = getContractDaysLeft(player, offer->today);
	int32_t days = daysBetween(player->joined, offer->today);
	if (days >= 61 && (player->contractType == CONTRACT_TYPE_NON_CONTRACT || daysLeft < 300)) {
		return 0;
	}

	int32_t window = 250;
	const int32_t daysSinceSigning = daysBetween(player->contractStart, offer->today);
	const bool hasSignedAgain = !offer->isLoan && daysSinceSigning < days && daysLeft >= 300;
	if (hasSignedAgain) {
		window = 100;
		days = daysSinceSigning;
	}
	if (days >= window) {
		return 0;
	}

	const int32_t score = (window - days + 1) * getLoyalty(player) * (11 - offered) *
												(player->contractType == CONTRACT_TYPE_AMATEUR ? 1000 : 100);
	return hasSignedAgain && player->age <= 23 ? -score / 2 : -score;
}

/** The region rules that still apply when the club's manager is human. */
static bool isRegionBlocked(const Nation *nation, const Offer *offer) {
	const uint8_t from = nation->continentId;
	const uint8_t to = offer->toNation->continentId;
	// shortcut: skips the rules particular nations have for others, needed for clubs in Africa, Asia or Israel
	return (to == CONTINENT_SOUTH_AMERICA && from != CONTINENT_SOUTH_AMERICA && from != CONTINENT_AFRICA) ||
				 (from == CONTINENT_EUROPE && to != CONTINENT_EUROPE && offer->to->divisionLevel > 1) ||
				 (!isUnemployed(offer->player) && offer->fromNation &&
					offer->fromNation->regionId != REGION_BRITISH_ISLES &&
					offer->toNation->regionId == REGION_BRITISH_ISLES && offer->to->divisionLevel > 3);
}

static int32_t scoreRegion(const Offer *offer) {
	const Player *player = offer->player;
	const Nation *home = offer->nation;
	const Nation *to = offer->toNation;
	if (home == NULL || to == NULL || player->hasClubPlan || player->hasNationPlan) {
		return 0;
	}
	if (offer->from && offer->from->nationIndex == offer->to->nationIndex) {
		return 0;
	}

	const Nation *residence = !isUnemployed(player) && offer->fromNation ? offer->fromNation : home;
	const bool isNewContinent = home->continentId != to->continentId && residence->continentId != to->continentId;
	if (isUnemployed(player) && !isNewContinent && player->worldReputation >= 5000 &&
			daysBetween(player->joined, offer->today) >= 30) {
		return 0;
	}
	if (!isRegionBlocked(home, offer) || !isRegionBlocked(residence, offer)) {
		return 0;
	}

	const int32_t score = player->worldReputation - 20000;
	if (!isUnemployed(player) && isTransferListed(player)) {
		return score;
	}
	return (isNewContinent ? 5 * score : score) / 2;
}

static bool isRefusedOutright(const Offer *offer) {
	const Player *player = offer->player;
	const ManagedClub *managedClub = offer->managedClub;
	for (size_t i = 0; i < vector_length(managedClub->dislikedPeople); ++i) {
		if (managedClub->dislikedPeople[i] == player->personAddress) {
			return true;
		}
	}
	for (size_t i = 0; offer->from && i < vector_length(managedClub->fierceRivals); ++i) {
		if (managedClub->fierceRivals[i] == offer->from->address) {
			return true;
		}
	}
	if (!offer->isLoan && isUnavailableYoungster(player, 17) && looksTooGoodFor(player, offer->to)) {
		return true;
	}
	if (player->clubLiking <= -50 && !player->hasClubPlan && !player->hasNationPlan) {
		return true;
	}

	// He won't go back to a club he left within the last 150 days
	return player->careerPlanScore == 0 && player->previousClubIndex == managedClub->clubIndex &&
				 daysBetween(player->joined, offer->today) <= 150;
}

int32_t interest_getScore(const Offer *offer, const uint8_t status) {
	const Player *player = offer->player;
	if (isRefusedOutright(offer)) {
		return INTEREST_REFUSES;
	}

	const int32_t statusScore = scoreStatus(offer, status);
	int32_t score = scoreAbility(offer, status) +
									scoreLeagueReputation(offer) +
									scoreClubReputation(offer, interest_getStatus(player)) +
									(player->isRetiring ? statusScore / 3 : statusScore) +
									scoreTitleRace(offer) +
									scoreStyle(offer) +
									scoreJustJoined(offer, status) +
									scoreTransferListed(offer) +
									scoreLoanListed(offer) +
									scoreRegion(offer);
	if (!isUnemployed(player) || player->hasClubPlan || daysBetween(player->joined, offer->today) >= 30) {
		score += player->careerPlanScore;
	}
	if (player->clubLiking >= 50 && !player->hasClubPlan && !player->hasNationPlan) {
		score += 5 * player->clubLiking * (getLoyalty(player) + 10);
	}
	return maximum(INTEREST_REFUSES, score);
}

InterestLevel interest_getLevel(const Player *player, const bool isLoan) {
	int32_t score = isLoan ? player->loanInterest : player->transferInterest;
	if (score == INTEREST_NONE) {
		return INTEREST_LEVEL_NONE;
	}
	if (isLoan) {
		score *= 2; // Every limit is half as far from zero for loans
	}
	// shortcut: ignores his agent, who can move the refusal line by a few thousand, read the agent if that matters
	if (score <= -6000 - 150 * (20 - getAttribute(player, ATTR_TEM))) {
		return INTEREST_LEVEL_REFUSES;
	}
	if (score < 6000) {
		return INTEREST_LEVEL_WILL_TALK;
	}
	if (score < 11000) {
		return INTEREST_LEVEL_INTERESTED;
	}
	return score < 31000 ? INTEREST_LEVEL_VERY_INTERESTED : INTEREST_LEVEL_EXTREMELY_INTERESTED;
}

const char *interest_getLevelName(const InterestLevel level) {
	static const char *const names[] = {
		"",
		"Won't talk",
		"Will talk",
		"Interested",
		"Very interested",
		"Extremely interested",
	};
	return names[level];
}

void interest_update(Player *players, const uint64_t playerCount) {
	const ManagedClub *managedClub = &gameContext.managedClub;
	const Club *to = entities_getClub(managedClub->clubIndex);
	const Date today = {.days = gameContext.currentDate.days, .year = gameContext.currentDate.year};

	for (uint64_t i = 0; i < playerCount; ++i) {
		Player *player = &players[i];
		player->transferInterest = INTEREST_NONE;
		player->loanInterest = INTEREST_NONE;
		if (to == NULL || !player->uid || player->clubIndex == managedClub->clubIndex) {
			continue;
		}

		const Club *from = entities_getClub(
			isUnemployed(player) ? player->previousClubIndex : player->clubIndex);
		Offer offer = {
			.player = player,
			.nation = entities_getNation(player->nationality[0]),
			.from = from,
			.fromNation = from ? entities_getNation(from->nationIndex) : NULL,
			.to = to,
			.toNation = entities_getNation(to->nationIndex),
			.managedClub = managedClub,
			.today = today,
		};

		// Offer what he has now, unless the game refuses that outright from everybody
		uint8_t status = isUnemployed(player) ? (player->age >= 22 ? 7 : 3) : interest_getStatus(player);
		if (status == 1 || (status == 5 && player->age < 22)) {
			status = 6;
		}
		player->transferInterest = interest_getScore(&offer, status);
		if (!isUnemployed(player)) {
			offer.isLoan = true;
			player->loanInterest = interest_getScore(&offer, status);
		}
	}
}
