// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "text.h"

#include <windows.h>


static void append(wchar_t *out, size_t *length, const wchar_t character) {
	if (*length < TEXT_FOLD_LENGTH - 1) {
		out[(*length)++] = character;
	}
}

// The plain spelling of the letters that aren't a plain letter plus an accent, or NULL
static const wchar_t *getPlainSpelling(const wchar_t character) {
	switch (character) {
		case L'æ': return L"ae";
		case L'ð':
		case L'đ': return L"d";
		case L'ħ': return L"h";
		case L'ı': return L"i";
		case L'ł': return L"l";
		case L'ŋ': return L"n";
		case L'ø': return L"o";
		case L'œ': return L"oe";
		case L'þ': return L"th";
		case L'ŧ': return L"t";
		default: return NULL;
	}
}

/**
 * Writes the text's words in lower case with single spaces between them.
 *
 * @param isPlain - whether to take the accents off
 * @returns whether the text was plain ASCII, which has none
 */
static bool fold(const char *text, const bool isPlain, wchar_t out[TEXT_FOLD_LENGTH]) {
	size_t length = 0;
	const char *cursor = text;
	for (; *cursor > 0; ++cursor) { // nearly every name ends here
		const char c = *cursor;
		if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
			append(out, &length, (wchar_t)c);
		} else if (c >= 'A' && c <= 'Z') {
			append(out, &length, (wchar_t)(c - 'A' + 'a'));
		} else if (length > 0 && out[length - 1] != L' ') {
			append(out, &length, L' ');
		}
	}
	out[length] = L'\0';
	if (*cursor == '\0') {
		return true;
	}

	out[0] = L'\0';
	wchar_t wide[TEXT_FOLD_LENGTH];
	wchar_t normal[TEXT_FOLD_LENGTH];
	WORD types[TEXT_FOLD_LENGTH];
	if (MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, TEXT_FOLD_LENGTH) == 0) {
		return false;
	}
	const int count = NormalizeString(
		isPlain ? NormalizationKD : NormalizationKC,
		wide,
		-1,
		normal,
		TEXT_FOLD_LENGTH);
	if (
		count <= 0 ||
		LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, normal, count, wide, count, NULL, NULL, 0) == 0 ||
		!GetStringTypeW(CT_CTYPE1, wide, count, types)) {
		return false;
	}

	length = 0;
	for (int i = 0; i < count - 1; ++i) {
		const wchar_t c = wide[i];
		const bool isAccent = c >= 0x300 && c <= 0x36F;
		const wchar_t *spelling = c == L'ß' ? L"ss" : (isPlain ? getPlainSpelling(c) : NULL);
		if (spelling != NULL) {
			for (; *spelling != L'\0'; ++spelling) {
				append(out, &length, *spelling);
			}
		} else if (isAccent) {
			if (!isPlain) {
				append(out, &length, c);
			}
		} else if (types[i] & (C1_ALPHA | C1_DIGIT)) {
			append(out, &length, c);
		} else if (length > 0 && out[length - 1] != L' ') {
			append(out, &length, L' ');
		}
	}
	out[length] = L'\0';
	return false;
}

static bool hasWordStartingWith(const wchar_t *words, const wchar_t *start, const size_t length) {
	while (words != NULL) {
		if (wcsncmp(words, start, length) == 0) {
			return true;
		}
		words = wcschr(words, L' ');
		if (words != NULL) {
			++words;
		}
	}
	return false;
}

void text_foldQuery(const char *query, wchar_t out[TEXT_FOLD_LENGTH]) {
	(void)fold(query, false, out);
}

bool text_matches(const wchar_t *foldedQuery, const char *name) {
	wchar_t words[TEXT_FOLD_LENGTH];
	wchar_t plainWords[TEXT_FOLD_LENGTH];
	bool hasPlainWords = fold(name, false, words); // ASCII words have no other spelling
	const bool isAscii = hasPlainWords;

	while (*foldedQuery != L'\0') {
		const size_t length = wcscspn(foldedQuery, L" ");
		if (!hasWordStartingWith(words, foldedQuery, length)) {
			if (!hasPlainWords) {
				(void)fold(name, true, plainWords);
				hasPlainWords = true;
			}
			if (isAscii || !hasWordStartingWith(plainWords, foldedQuery, length)) {
				return false;
			}
		}
		foldedQuery += length;
		foldedQuery += *foldedQuery == L' ';
	}
	return true;
}
