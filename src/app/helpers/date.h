// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/types.h"


const char *date_getOrdinal(uint16_t day);
DayMonthYearTime date_prettify(DateTime dateTime);

/** @returns less than 0, 0 or more than 0, as `a` is before, the same as or after `b` */
int date_compare(Date a, Date b);

/** The same day some months later, or that month's last day if it's shorter. */
Date date_addMonths(Date date, uint8_t months);
