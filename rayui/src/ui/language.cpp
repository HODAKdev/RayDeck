#include "ui/language.h"
#include "core/config.h"
#include "core/types.h"

#include "raylib.h"

#include <algorithm>
#include <ctype.h>
#include <set>
#include <string.h>
#include <unordered_map>

namespace {

struct Language
{
    std::string id, name;
    std::unordered_map<std::string, std::string> texts;
};

std::vector<Language> gLanguages;       // Never changed after LanguageScan, so the pointers from Tr stay valid
int gLanguage = 0;

// Text without spaces at both ends.
std::string Trim(const std::string& s)
{
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// The %d, %s, %.1f ... of a text in their order. "80%" is only a percent sign
std::vector<std::string> Formats(const std::string& s)
{
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] != '%') continue;
        if (i + 1 < s.size() && s[i + 1] == '%') { i++; continue; }
        size_t end = s.find_first_not_of("-+#0123456789.", i + 1);
        if (end == std::string::npos || !isalpha((unsigned char)s[end])) continue;
        out.push_back(s.substr(i, end - i + 1));
        i = end;
    }
    return out;
}

// Reads one file with translations, lines "English | translation". A line with other %s or %d than the English
// text is left out.
bool ReadLanguage(const char* path, Language& lang)
{
    char* file = LoadFileText(path);
    if (file == NULL) return false;
    std::string all = file;
    UnloadFileText(file);
    if (all.compare(0, 3, "\xEF\xBB\xBF") == 0) all.erase(0, 3);        // Notepad can save it with this mark

    int number = 0;
    for (size_t pos = 0; pos < all.size(); )
    {
        size_t end = all.find('\n', pos);
        if (end == std::string::npos) end = all.size();
        const std::string line = Trim(all.substr(pos, end - pos));
        pos = end + 1;
        number++;
        if (line.empty() || line[0] == '#') continue;

        const size_t bar = line.find('|');
        if (bar == std::string::npos)
        {
            TraceLog(LOG_WARNING, "LANGUAGE: %s, line %d has no |", GetFileName(path), number);
            continue;
        }
        const std::string english = Trim(line.substr(0, bar)), text = Trim(line.substr(bar + 1));
        if (text.empty()) continue;                                     // Not translated yet
        if (english == "Language name") lang.name = text;
        else if (Formats(english) != Formats(text))                     // It would crash or show nonsense
            TraceLog(LOG_WARNING, "LANGUAGE: %s, line %d needs the same %% parts as the English text", GetFileName(path), number);
        else lang.texts[english] = text;
    }
    return true;
}

} // namespace

// Finds all the languages in data/languages. A new file there is a new language, no code is needed.
void LanguageScan(void)
{
    gLanguages.assign(1, Language{ "", "English", {} });
    gLanguage = 0;
    if (!DirectoryExists(LANGUAGES_DIR)) return;

    FilePathList list = LoadDirectoryFilesEx(LANGUAGES_DIR, ".txt", false);
    for (unsigned int i = 0; i < list.count; i++)
    {
        Language lang;
        lang.id = lang.name = GetFileNameWithoutExt(list.paths[i]);
        if (lang.id.empty() || lang.id[0] == '_') continue;             // The template
        if (lang.id.size() >= sizeof(Settings::language))
        {
            TraceLog(LOG_WARNING, "LANGUAGE: The file name %s is too long, %d letters at most", lang.id.c_str(), (int)sizeof(Settings::language) - 1);
            continue;
        }
        if (ReadLanguage(list.paths[i], lang)) gLanguages.push_back(lang);
    }
    UnloadDirectoryFiles(list);
    std::sort(gLanguages.begin() + 1, gLanguages.end(), [](const Language& a, const Language& b) { return a.id < b.id; });
}

// Capital form of a letter, also with accents, Greek and Cyrillic.
static int Upper(int c)
{
    if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7)) return c - 0x20;
    if (c == 0xFF) return 0x178;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return c % 2 == 0 ? c - 1 : c;     // Pairs that start with an odd number
    if (c == 0x131) return 'I';
    if (c >= 0x100 && c <= 0x177 && c != 0x138 && c != 0x149) return c & ~1;
    if (c == 0x3AC) return 0x386;                                                                     // Greek with accents
    if (c >= 0x3AD && c <= 0x3AF) return c - 0x25;
    if (c == 0x3CC) return 0x38C;
    if (c == 0x3CD || c == 0x3CE) return c - 0x3F;
    if (c == 0x3C2) return 0x3A3;
    if ((c >= 0x3B1 && c <= 0x3CB) || (c >= 0x430 && c <= 0x44F)) return c - 0x20;
    if (c >= 0x450 && c <= 0x45F) return c - 0x50;
    if (c >= 0x490 && c <= 0x4BF) return c & ~1;
    return c;
}

// All letters used in the translations, so that the font is loaded with them.
std::vector<int> LanguageCodepoints(void)
{
    std::set<int> found;
    auto add = [&found](const std::string& s)
    {
        for (int i = 0; i < (int)s.size(); )
        {
            int size = 1;
            found.insert(GetCodepointNext(s.c_str() + i, &size));
            i += size > 0 ? size : 1;
        }
    };
    for (const Language& lang : gLanguages)
    {
        add(lang.name);
        for (const auto& t : lang.texts) add(t.second);
    }
    // Capitals of the titles
    std::vector<int> all(found.begin(), found.end());
    for (int c : all) found.insert(Upper(c));
    return std::vector<int>(found.begin(), found.end());
}

// Number of the languages with English.
int LanguageCount(void) { return (int)gLanguages.size(); }
// Language that is used now, 0 = English.
int LanguageIndex(void) { return gLanguage; }
// Name of a language as it is shown in the settings.
const char* LanguageName(int index) { return index >= 0 && index < LanguageCount() ? gLanguages[index].name.c_str() : "English"; }
// Name of its file for saving, "" = English.
const char* LanguageId(int index) { return index >= 0 && index < LanguageCount() ? gLanguages[index].id.c_str() : ""; }

// Changes the language by the name of its file.
void SetLanguage(const char* id)
{
    if (gLanguage < LanguageCount() && gLanguages[gLanguage].id == id) return;
    gLanguage = 0;
    for (int i = 1; i < LanguageCount(); i++)
        if (gLanguages[i].id == id) gLanguage = i;
}

// Translates a text of the app. Without a translation the English one is shown, so new texts need a line in the
// files of the languages.
const char* Tr(const char* english)
{
    if (gLanguage == 0 || english == NULL) return english;
    const auto& texts = gLanguages[gLanguage].texts;
    auto it = texts.find(english);
    return it != texts.end() ? it->second.c_str() : english;
}

// Translates a text and makes it all capitals.
std::string TrUpper(const char* english)
{
    const std::string s = Tr(english);
    std::string out;
    for (int i = 0; i < (int)s.size(); )
    {
        int size = 1, bytes = 0;
        const int c = GetCodepointNext(s.c_str() + i, &size);
        const char* letter = CodepointToUTF8(Upper(c), &bytes);
        out.append(letter, bytes);
        i += size > 0 ? size : 1;
    }
    return out;
}
