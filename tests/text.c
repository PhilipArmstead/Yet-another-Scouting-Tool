// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/helpers/text.h"

#include <stdio.h>
#include <string.h>

typedef struct {
	const char *query;
	const char *name;
	bool isMatch;
} Case;

int main(void) {
	static const Case cases[] = {
		{"man", "Manchester United", true},
		{"UNI", "Manchester United", true},
		{"united man", "Manchester United", true},
		{"chester", "Manchester United", false},
		{"man city", "Manchester United", false},
		{"1899", "TSG 1899 Hoffenheim", true},
		{"albion", "Brighton & Hove-Albion", true},
		{" - ", "Arsenal", true},
		{"arsenal", "", false},
		// Plain letters find accented ones, but accented ones only themselves
		{"futbol", "Real Madrid Club de Fútbol", true},
		{"FÚT", "Real Madrid Club de Fútbol", true},
		{"fút", "Futbol Club", false},
		{"koln", "1. FC Köln", true},
		{"besiktas", "Beşiktaş", true},
		{"istanbul", "İstanbul Başakşehir", true},
		{"brondby", "Brøndby IF", true},
		{"lodz", "ŁKS Łódź", true},
		{"thor", "Þór Akureyri", true},
		{"aek", "Æk", true},
		{"grosse", "Große", true},
		{"cote", "Co\xCC\x82te d'Ivoire", true}, // the accent as a character of its own
		{"côte", "Co\xCC\x82te d'Ivoire", true},
		{"динамо", "ФК Динамо", true},
	};

	int failures = 0;
	wchar_t query[TEXT_FOLD_LENGTH];
	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
		text_foldQuery(cases[i].query, query);
		if (text_matches(query, cases[i].name) != cases[i].isMatch) {
			fprintf(stderr, "\"%s\" in \"%s\" should be %d\n", cases[i].query, cases[i].name, cases[i].isMatch);
			++failures;
		}
	}

	// Too long to fold, but no reason to crash
	char longName[TEXT_FOLD_LENGTH * 4];
	memset(longName, 'a', sizeof(longName) - 1);
	longName[sizeof(longName) - 1] = '\0';
	text_foldQuery(longName, query);
	(void)text_matches(query, longName);
	memcpy(longName, "é", 2);
	text_foldQuery(longName, query);
	(void)text_matches(query, longName);

	return failures;
}
