#include "util/search.h"

#include "raylib.h"

#include <string.h>

// Letters U+00C0 .. U+017F without their accents ('*' = not a letter)
static const char kLatin1[] =
    "aaaaaaaceeeeiiiidnooooo*ouuuuyts"
    "aaaaaaaceeeeiiiidnooooo*ouuuuyty";
static const char kLatinA[] =
    "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkkllllllllll"
    "nnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
static_assert(sizeof(kLatin1) == 64 + 1, "one letter for each of U+00C0 .. U+00FF");
static_assert(sizeof(kLatinA) == 128 + 1, "one letter for each of U+0100 .. U+017F");

// Small letter or digit, everything else separates words.
static bool IsWordChar(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }

// Makes a text easy to compare: small letters, no accents, one space between words. Both the title and what was
// typed go through this.
void SearchText(const char* text, char* out, int outSize)
{
    int n = 0;
    while (*text && n < outSize - 1)
    {
        int size = 1, code = GetCodepointNext(text, &size);
        text += size > 0 ? size : 1;

        char c = ' ';
        if (code >= 'A' && code <= 'Z')         c = (char)(code - 'A' + 'a');
        else if (code < 128)                    c = (char)code;
        else if (code >= 0xC0 && code <= 0xFF)  c = kLatin1[code - 0xC0];
        else if (code >= 0x100 && code <= 0x17F) c = kLatinA[code - 0x100];

        // Apostrophes and marks like (R) and TM do not split a word
        if (code == '\'' || code == 0x2019 || code == 0x2018 || code == 0x2122 || code == 0xAE || code == 0xA9) continue;
        if (!IsWordChar(c))
        {
            if (n > 0 && out[n - 1] != ' ') out[n++] = ' ';
            continue;
        }
        out[n++] = c;
    }
    while (n > 0 && out[n - 1] == ' ') n--;
    out[n] = '\0';
}

// The query written without spaces ("xcom2"), or with other ones, at the start of a word of the title
static bool MatchesJoined(const char* title, const char* query)
{
    for (const char* start = title; *start; start++)
    {
        if (start != title && start[-1] != ' ') continue;
        const char* t = start;
        const char* q = query;
        while (*q)
        {
            if (*q == ' ') { q++; continue; }
            if (*t == ' ') { t++; continue; }
            if (*t != *q) break;                // Also the end of the title
            t++; q++;
        }
        if (*q == '\0') return true;
    }
    return false;
}

// Is every word of the search somewhere in the title? The order of the words does not matter.
bool TitleMatches(const char* title, const char* query)
{
    if (query[0] == '\0') return false;
    char text[SEARCH_TEXT_MAX];
    SearchText(title, text, sizeof(text));

    bool all = true;
    for (const char* q = query; *q && all; )
    {
        char word[SEARCH_TEXT_MAX];
        int  n = 0;
        while (*q && *q != ' ' && n < SEARCH_TEXT_MAX - 1) word[n++] = *q++;
        word[n] = '\0';
        while (*q == ' ') q++;
        all = strstr(text, word) != NULL;
    }
    return all || MatchesJoined(text, query);
}
