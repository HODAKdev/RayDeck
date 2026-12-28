#pragma once

// ------------------------------------------------------------------------------------
// Languages of the launcher. The texts in the code are English; every file in data/languages is one more
// language with lines like
//
//     Row height | Vyska riadkov
//
// A missing line stays English, so a file can be finished step by step. How to add one: data/languages/_template.txt
// ------------------------------------------------------------------------------------

#include <string>
#include <vector>

void LanguageScan(void);                    // Reads all files, once at the start (before the font is loaded)
std::vector<int> LanguageCodepoints(void);  // All letters used in the files, for the font

int         LanguageCount(void);            // With English, which is always the first one
int         LanguageIndex(void);            // The one in use
const char* LanguageName(int index);        // As it calls itself: "Slovak" in Slovak
const char* LanguageId(int index);          // Saved in the settings: name of its file, "" = English
void        SetLanguage(const char* id);    // Every frame; an unknown one = English

// The text in the chosen language, or the same text when it is not translated. The result stays valid all the time.
// Texts with %s or %d: only a translation with the same ones in the same order is used
const char* Tr(const char* english);
std::string TrUpper(const char* english);   // For titles: IN CAPITALS, also accented, Greek and Cyrillic letters
