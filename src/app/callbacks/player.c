// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "player.h"
#include "app/player.h"
#include "app/mocks.h"
#include "app/ui.h"
#include "app/helpers/ratings.h"
#include "core/logger.h"


extern ProcessContext processContext;

static void showPlayerById(uint64_t uniqueId);

BUILDER_CALLBACK void callbacks_onShowCurrentPlayer(void) {
#ifndef MOCKS_MODE
	if (processContext.handle == NULL) {
		LOG_ERROR("Process handle is NULL, cannot read current player");
		return;
	}
#endif

	const uint64_t uniqueId = getCurrentPersonUniqueId(&processContext);
	showPlayerById(uniqueId);
}

static void showPlayerById(const uint64_t uniqueId) {
	if (uniqueId == 0) {
		LOG_INFO("Unique ID not found.");
		return;
	}

	LOG_INFO("Searching for Player Unique ID: %" PRIu64, uniqueId);

#ifdef PLAYER_BY_ID
	Player player = PLAYER_BY_ID;
	getSortedRoleRatings(&player);
#else
	const Player player = getPlayerById(&processContext, uniqueId);
#endif

	if (player.personAddress == 0) {
		LOG_ERROR("Player with Unique ID %" PRIu64 " not found", uniqueId);
		return;
	}

	LOG_DEBUG(
		"Found %s %s at address 0x%016" PRIx64 ", 0x%016" PRIx64,
		player.forename,
		player.surname,
		player.personAddress,
		player.playerAddress
	);

	ui_createPlayerInfoWindow(&player);
}
