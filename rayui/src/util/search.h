#pragma once

// Search in the titles of the games. Big and small letters, accents and signs do not matter:
// "yokus" finds "Yoku's Island Express", "pokemon" finds "Pokémon", "xcom2" finds "XCOM 2"
#define SEARCH_TEXT_MAX 160

// Prepares a text for TitleMatches: small letters without accents, one space between the words, no signs
void SearchText(const char* text, char* out, int outSize);

// true when every word of "query" (from SearchText) is somewhere in the title
bool TitleMatches(const char* title, const char* query);
