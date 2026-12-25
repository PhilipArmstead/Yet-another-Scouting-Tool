// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "types/entities.h"
#include "types/position.h"


void getSortedRoleRatings(Player *player);
float getRatingForPosition(const Player *player, PositionCode position);
float getCornerTargetBonus(const Player *player);
float getPenaltyTakerScore(const Player *player);
float getRoleWeight(Role role, uint8_t attribute);
