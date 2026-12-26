// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/player-snapshot.h"
#include "app/types.h"


/** @returns whether the main window opened */
bool ui_init(void);
void ui_updateGameVersion(void);
void ui_updateInGameDate(void);
void ui_updateMyClubButton(void);

bool ui_createPlayerSearchWindow(void);
void ui_renderPlayerSearchWindow(void);
void ui_createPlayerInfoWindow(const Player *player);
void ui_renderPlayerInfoWindow(WindowContext context);
void ui_rebindPlayerInfoWindow(WindowContext context, const PlayerLookup *lookup);
void ui_createBestElevenWindow(void);
void ui_renderBestElevenWindow(WindowContext context);
void ui_rebindBestElevenWindow(WindowContext context, const PlayerLookup *lookup);
void ui_createSquadDepthWindow(void);
void ui_renderSquadDepthWindow(WindowContext context);
void ui_rebindSquadDepthWindow(WindowContext context, const PlayerLookup *lookup);
void ui_refreshAllWindows(void);
void ui_rebindPlayerWindows(void);
void ui_rerenderPlayerWindows(void);

void ui_setCurrentStatus(const char *status);
