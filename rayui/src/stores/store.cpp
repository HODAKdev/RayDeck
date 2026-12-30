#include "stores/store.h"
#include <ctype.h>
#include <string.h>

// List of the stores shown in the settings. To change how a store logs in, swap its
// implementation here (e.g. Steam e-mail + password instead of the API key).
static GameStore* RegisteredStores(int index)
{
    static GameStore* stores[] = {
        CreateSteamApiStore(),
        CreateEpicStore(),
    };
    static const int count = (int)(sizeof(stores) / sizeof(stores[0]));
    return (index >= 0 && index < count) ? stores[index] : nullptr;
}

// How many stores the app knows.
int StoreCount(void)
{
    int n = 0;
    while (RegisteredStores(n) != nullptr && n < MAX_STORES) n++;
    return n;
}

// A store by its number. New ones are added to the list in RegisteredStores.
GameStore* GetStore(int index)
{
    return RegisteredStores(index);
}

// HTML / Markdown of a store to one line of text: tags and marks (# * _ `) out, the common
// entities decoded, no double spaces
std::string StorePlainText(const std::string& html)
{
    static const char* entities[][2] = { { "&quot;", "\"" }, { "&amp;", "&" }, { "&#39;", "'" }, { "&apos;", "'" },
                                         { "&lt;", "<" }, { "&gt;", ">" }, { "&nbsp;", " " } };
    std::string out;
    bool tag = false;
    for (size_t i = 0; i < html.size(); i++)
    {
        char c = html[i];
        if (c == '<') { tag = true; continue; }
        if (c == '>' && tag) { tag = false; c = ' '; }
        else if (tag) continue;
        else if (c == '&')
        {
            bool done = false;
            for (auto& e : entities)
                if (html.compare(i, strlen(e[0]), e[0]) == 0) { out += e[1]; i += strlen(e[0]) - 1; done = true; break; }
            if (done) continue;
        }
        if (c == '#' || c == '*' || c == '_' || c == '`') continue;    // Markdown marks
        if (c == '!' && i + 1 < html.size() && html[i + 1] == '[') continue;   // Markdown picture: ![text](url)
        if (c == '[') continue;                                         // Markdown link: [text](url) -> text
        if (c == ']')
        {
            if (i + 1 < html.size() && html[i + 1] == '(')
            {
                size_t close = html.find(')', i + 1);
                if (close != std::string::npos) i = close;
            }
            continue;
        }
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
        out += c;
    }
    // Special hyphens that the UI font does not have: a normal "-"
    for (const char* h : { "\xE2\x80\x90", "\xE2\x80\x91" })
        for (size_t p; (p = out.find(h)) != std::string::npos; ) out.replace(p, 3, "-");
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// Makes a text safe for a web address: "XCOM 2" is "XCOM%202".
std::string UrlEncode(const std::string& s)
{
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s)
    {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += (char)c;
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}
