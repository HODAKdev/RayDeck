// Steam library through the official Steam Web API (SteamID + Web API key).
// No password is needed; the profile's "Game details" must be public.

#include "stores/store.h"
#include "platform/platform.h"

#include "json/json.hpp"

#include <algorithm>
#include <ctype.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <stdlib.h>
#include <string.h>

namespace fs = std::filesystem;

namespace {

using Json = nlohmann::json;

// Safe reading of the store answers: the library throws an exception (or worse) when a value is
// missing or has another type, these give null / the default instead
const Json& At(const Json& j, const char* key)
{
    static const Json null;
    auto it = j.find(key);              // end() also when j is not an object
    return it != j.end() ? *it : null;
}

// Text from the answer of the server, "def" when it is missing or something else.
std::string Str(const Json& j, const char* key, const char* def = "")
{
    const Json& v = At(j, key);
    return v.is_string() ? v.get<std::string>() : std::string(def);
}

// Number from the answer of the server, also when it is sent as a text. 0 = missing.
double Num(const Json& j, const char* key)
{
    const Json& v = At(j, key);
    if (v.is_string()) return atof(v.get_ref<const std::string&>().c_str());
    return v.is_number() ? v.get<double>() : 0.0;
}

// Text without spaces at both ends.
std::string Trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

// Reads a whole file, false = it is missing or empty.
bool ReadFile(const fs::path& path, std::vector<unsigned char>& data)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    data.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return !data.empty();
}

// GET + JSON parse. Returns the HTTP status (0 = network error, -1 = not JSON).
int GetJson(const std::string& url, Json& json)
{
    std::vector<unsigned char> body;
    int status = 0;
    if (!HttpGet(url, body, status)) return 0;
    if (status != 200) return status;
    json = Json::parse(body, nullptr, false);        // No exceptions: "discarded" when it is not JSON
    if (json.is_discarded()) return -1;
    return 200;
}

const char* kApi = "https://api.steampowered.com";

class SteamApiStore : public GameStore
{
public:
    const char* Id() const override { return "steam"; }
    const char* Name() const override { return "Steam"; }
    int         FieldCount() const override { return 2; }

    const StoreField& Field(int index) const override
    {
        static const StoreField fields[2] = {
            { "Steam ID or profile name", "SteamID64, custom profile name or profile link (CTRL+V pastes)", 80, false, false },
            { "Steam Web API key",        "Create one at steamcommunity.com/dev/apikey (CTRL+V pastes)",     40, false, true  },
        };
        return fields[index];
    }

    // ------------------------------------------------------------------------------
    StoreLibraryResult FetchLibrary(const StoreAccount& account) override
    {
        StoreLibraryResult res;
        std::string key = Trim(account.values[1]);
        for (char& c : key) c = (char)toupper((unsigned char)c);

        if (key.empty()) { res.error = "Enter your Steam Web API key"; res.errorField = 1; return res; }

        std::string steamId;
        if (!ResolveSteamId(Trim(account.values[0]), key, steamId, res)) return res;

        // --- Owned games ---
        Json json;
        int status = GetJson(std::string(kApi) + "/IPlayerService/GetOwnedGames/v1/?key=" + UrlEncode(key) +
            "&steamid=" + steamId + "&include_appinfo=1&include_played_free_games=1&format=json", json);
        if (!CheckStatus(status, res)) return res;

        const Json& response = At(json, "response");
        const Json& games = At(response, "games");
        if (games.is_null())
        {
            if (response.contains("game_count")) { res.ok = true; }     // Really 0 games
            else
            {
                res.error = "Game list is private. Steam > Profile > Privacy: set Game details to Public";
                res.errorField = 0;
                return res;
            }
        }

        std::set<std::string> installed = FindInstalledGames();

        if (games.is_array())
        {
            for (const Json& g : games)
            {
                StoreGameInfo info;
                info.id = std::to_string((long long)Num(g, "appid"));
                info.title = Str(g, "name");
                info.playSeconds = (float)(Num(g, "playtime_forever") * 60.0);
                info.lastPlayed = (long long)Num(g, "rtime_last_played");
                info.installed = installed.count(info.id) > 0;
                if (info.title.empty()) info.title = "App " + info.id;
                res.games.push_back(info);
            }
        }

        // --- Account name (optional) ---
        res.displayName = steamId;
        Json players;
        if (GetJson(std::string(kApi) + "/ISteamUser/GetPlayerSummaries/v2/?key=" + UrlEncode(key) + "&steamids=" + steamId, players) == 200)
        {
            const Json& list = At(At(players, "response"), "players");
            if (list.is_array() && !list.empty())
            {
                std::string name = Str(list[0], "personaname");
                if (!name.empty()) res.displayName = name;
            }
        }

        res.ok = true;
        return res;
    }

    // ------------------------------------------------------------------------------
    // Portrait cover from the Steam CDN. Note: "library_600x900_2x.jpg" is the real
    // 600x900 image, "library_600x900.jpg" is only 300x450 (used as a fallback).
    // Then the local Steam cache, and finally the wide header image (460x215).
    FetchResult FetchCover(const std::string& id, std::vector<unsigned char>& image) override
    {
        bool netError = false;
        for (const char* file : { "/library_600x900_2x.jpg", "/library_600x900.jpg" })
            if (DownloadFromCdn(id, file, image, netError)) return FETCH_OK;

        if (FindLocalCover(id, "library_600x900.jpg", image)) return FETCH_OK;
        if (FindLocalCover(id, "header.jpg", image)) return FETCH_OK;
        if (DownloadFromCdn(id, "/header.jpg", image, netError)) return FETCH_OK;

        return netError ? FETCH_ERROR : FETCH_NOT_FOUND;
    }

    // ------------------------------------------------------------------------------
    // Wide tile: the 616x353 store capsule (about 16:9, with the logo), then the 460x215 header
    FetchResult FetchWideCover(const std::string& id, std::vector<unsigned char>& image) override
    {
        bool netError = false;
        if (DownloadFromCdn(id, "/capsule_616x353.jpg", image, netError)) return FETCH_OK;
        if (FindLocalCover(id, "header.jpg", image)) return FETCH_OK;
        if (DownloadFromCdn(id, "/header.jpg", image, netError)) return FETCH_OK;
        return netError ? FETCH_ERROR : FETCH_NOT_FOUND;
    }

    // ------------------------------------------------------------------------------
    // Short description from the store page (plain text: tags removed, entities decoded)
    FetchResult FetchSummary(const std::string& id, std::string& text) override
    {
        Json json;
        int status = GetJson("https://store.steampowered.com/api/appdetails?appids=" + id + "&filters=basic&l=english", json);
        if (status == 0 || status == 429 || status >= 500) return FETCH_ERROR;
        const Json& data = At(At(json, id.c_str()), "data");
        if (data.is_null()) return status == 200 ? FETCH_NOT_FOUND : FETCH_ERROR;
        text = StorePlainText(Str(data, "short_description"));
        return text.empty() ? FETCH_NOT_FOUND : FETCH_OK;
    }

    // ------------------------------------------------------------------------------
    // Background: the "library hero" art (3840x1240, no logo or text) that Steam shows
    // behind a game's page, then the 1x hero (1920x620), then the 16:9 store page background.
    FetchResult FetchBackground(const std::string& id, std::vector<unsigned char>& image) override
    {
        bool netError = false;
        for (const char* file : { "/library_hero_2x.jpg", "/library_hero.jpg", "/page_bg_generated_v6b.jpg" })
            if (DownloadFromCdn(id, file, image, netError)) return FETCH_OK;

        if (FindLocalCover(id, "library_hero.jpg", image)) return FETCH_OK;
        return netError ? FETCH_ERROR : FETCH_NOT_FOUND;
    }

    void Launch(const std::string& gameId) override { OpenUrl("steam://rungameid/" + gameId); }
    void Install(const std::string& gameId) override { OpenUrl("steam://install/" + gameId); }

private:
    std::once_flag pathOnce;
    std::string    steamPath;

    const std::string& SteamPath()
    {
        std::call_once(pathOnce, [this]() { steamPath = GetSteamInstallPath(); });
        return steamPath;
    }

    static bool CheckStatus(int status, StoreLibraryResult& res)
    {
        if (status == 200) return true;
        if (status == 401 || status == 403) { res.error = "Steam rejected the API key"; res.errorField = 1; }
        else if (status == 0) res.error = "Cannot reach Steam. Check the internet connection";
        else if (status == -1) res.error = "Steam sent an invalid answer, try again later";
        else res.error = "Steam returned error " + std::to_string(status);
        return false;
    }

    // Accepts a SteamID64, a custom profile name, or a steamcommunity.com profile link
    bool ResolveSteamId(std::string input, const std::string& key, std::string& steamId, StoreLibraryResult& res)
    {
        while (!input.empty() && input.back() == '/') input.pop_back();
        if (input.empty()) { res.error = "Enter your Steam ID or profile name"; res.errorField = 0; return false; }

        size_t pos;
        if ((pos = input.find("/profiles/")) != std::string::npos) input = input.substr(pos + 10);
        else if ((pos = input.find("/id/")) != std::string::npos) input = input.substr(pos + 4);
        if ((pos = input.find('/')) != std::string::npos) input = input.substr(0, pos);

        bool digits = input.size() == 17;
        for (char c : input) if (!isdigit((unsigned char)c)) digits = false;
        if (digits) { steamId = input; return true; }

        Json json;
        int status = GetJson(std::string(kApi) + "/ISteamUser/ResolveVanityURL/v1/?key=" + UrlEncode(key) +
            "&vanityurl=" + UrlEncode(input), json);
        if (!CheckStatus(status, res)) return false;

        const Json& r = At(json, "response");
        if ((int)Num(r, "success") == 1) { steamId = Str(r, "steamid"); return !steamId.empty(); }

        res.error = "Steam profile \"" + input + "\" was not found";
        res.errorField = 0;
        return false;
    }

    // App ids of the games installed in any Steam library folder
    std::set<std::string> FindInstalledGames()
    {
        std::set<std::string> ids;
        if (SteamPath().empty()) return ids;

        std::vector<fs::path> libraries = { fs::u8path(SteamPath()) };

        // libraryfolders.vdf lists the other library folders as  "path"  "D:\\SteamLibrary"
        std::ifstream vdf(fs::u8path(SteamPath()) / "steamapps" / "libraryfolders.vdf");
        std::string line;
        while (std::getline(vdf, line))
        {
            size_t k = line.find("\"path\"");
            if (k == std::string::npos) continue;
            size_t a = line.find('"', k + 6);
            size_t b = (a == std::string::npos) ? a : line.find('"', a + 1);     // Paths never contain quotes
            if (a == std::string::npos || b == std::string::npos) continue;

            std::string p, raw = line.substr(a + 1, b - a - 1);
            for (size_t i = 0; i < raw.size(); i++)
            {
                if (raw[i] == '\\' && i + 1 < raw.size() && raw[i + 1] == '\\') i++;
                p += raw[i];
            }
            libraries.push_back(fs::u8path(p));
        }

        for (const fs::path& lib : libraries)
        {
            std::error_code ec;
            for (fs::directory_iterator it(lib / "steamapps", ec), end; !ec && it != end; it.increment(ec))
            {
                std::string name = it->path().filename().string();
                if (name.rfind("appmanifest_", 0) == 0 && name.size() > 16 && name.substr(name.size() - 4) == ".acf")
                    ids.insert(name.substr(12, name.size() - 16));
            }
        }
        return ids;
    }

    // Steam keeps the images of played games in appcache/librarycache
    bool FindLocalCover(const std::string& id, const char* file, std::vector<unsigned char>& image)
    {
        if (SteamPath().empty()) return false;
        fs::path cache = fs::u8path(SteamPath()) / "appcache" / "librarycache";

        // New layout: librarycache/<appid>/<file> or librarycache/<appid>/<hash>/<file>
        fs::path dir = cache / id;
        if (ReadFile(dir / file, image)) return true;

        std::error_code ec;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_directory(ec) && ReadFile(it->path() / file, image)) return true;

        // Old layout: librarycache/<appid>_<file>
        return ReadFile(cache / (id + "_" + file), image);
    }

    // Tries the Steam CDN mirrors. "netError" is set if a server could not be reached.
    static bool DownloadFromCdn(const std::string& id, const char* file, std::vector<unsigned char>& image, bool& netError)
    {
        static const char* cdn[] = {
            "https://shared.cloudflare.steamstatic.com/store_item_assets/steam/apps/",
            "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/",
        };
        for (const char* base : cdn)
        {
            int status = 0;
            if (!HttpGet(std::string(base) + id + file, image, status)) { netError = true; continue; }
            if (status == 200 && image.size() > 1000) return true;
            if (status == 404) return false;        // Same answer on the other mirror
            if (status >= 500) netError = true;
        }
        return false;
    }
};

} // namespace

// The one and only Steam store of the app.
GameStore* CreateSteamApiStore(void)
{
    static SteamApiStore store;
    return &store;
}

// Only the letters and digits, small: "XCOM(R) 2" = "xcom2"
static std::string PlainTitle(const std::string& s)
{
    std::string out;
    for (unsigned char c : s) if (c < 128 && isalnum(c)) out += (char)tolower(c);
    return out;
}

// Start of the ending at the end of the title that only names the edition ("Nioh: The Complete Edition" -> 4),
// the length of the title when it has none. Remasters, remakes and years are other releases: never cut off
static size_t EditionStart(const std::string& title)
{
    static const char* const kEditions[] = { "definitive edition", "complete edition", "ultimate edition", "enhanced edition", "directors cut",
        "game of the year edition", "goty edition", "game of the year", "goty", "gold edition", "deluxe edition", "premium edition",
        "standard edition", "special edition", "celebration edition", "20 year celebration", "test branch" };
    struct Word { std::string text; size_t start; };
    std::vector<Word> words;
    bool inWord = false;
    for (size_t i = 0; i < title.size(); i++)
    {
        unsigned char c = (unsigned char)title[i];
        if (c >= 128 || c == '\'') continue;                    // (R), (TM), "Director's"
        if (!isalnum(c)) { inWord = false; continue; }
        if (!inWord) words.push_back({ "", i });
        words.back().text += (char)tolower(c);
        inWord = true;
    }
    for (const char* e : kEditions)
    {
        size_t      count = 1 + (size_t)std::count(e, e + strlen(e), ' ');
        std::string end;
        if (words.size() <= count) continue;                    // Something has to be left
        size_t first = words.size() - count;
        for (size_t i = first; i < words.size(); i++) end += (i > first ? " " : "") + words[i].text;
        if (end != e) continue;
        if (first > 1 && words[first - 1].text == "the") first--;
        return words[first].start;
    }
    return title.size();
}

// Name of a company without the words that every store writes in its own way: "KOEI TECMO GAMES CO., LTD." = " koei tecmo "
static std::string PlainCompany(const std::string& s)
{
    static const std::set<std::string> kSkip = { "inc", "ltd", "llc", "co", "corp", "gmbh", "sa", "ab", "srl", "the",
        "studio", "studios", "game", "games", "entertainment", "interactive", "software" };
    std::string out = " ", word;
    for (size_t i = 0; i <= s.size(); i++)
    {
        unsigned char c = i < s.size() ? (unsigned char)s[i] : ' ';
        if (c >= 128 || c == '\'' || c == '.') continue;
        if (isalnum(c)) { word += (char)tolower(c); continue; }
        if (!word.empty() && !kSkip.count(word)) out += word + " ";
        word.clear();
    }
    return out;
}

// One of the developers on Steam is the one the other store names ("Arkane Studios" / "Arkane Studios, Bethesda")
static bool SameDeveloper(const Json& steamList, const std::string& developer)
{
    const std::string other = PlainCompany(developer);
    if (steamList.is_array())
        for (const Json& d : steamList)
        {
            const std::string name = PlainCompany(Str(d, "name"));
            if (name.size() > 3 && other.size() > 3 &&
                (other.find(name) != std::string::npos || name.find(other) != std::string::npos)) return true;
        }
    return false;
}

// Search of the Steam client: up to 50 games, with their developers
static bool SteamSuggestions(const std::string& term, Json& answer)
{
    const Json query = { { "query_name", "RayDeck" }, { "search_term", term }, { "max_results", 50 },
        { "context", { { "language", "english" }, { "country_code", "US" } } },
        { "filters", { { "type_filters", { { "include_games", true } } } } },
        { "data_request", { { "include_basic_info", true } } } };
    return GetJson("https://api.steampowered.com/IStoreQueryService/SearchSuggestions/v1?input_json=" + UrlEncode(query.dump()), answer) == 200;
}

// The game of another store on Steam. Rather none than a wrong one (a sequel, a remake, a soundtrack):
//   1. exactly the same title, or
//   2. the same title without the edition ("Dishonored - Definitive Edition" = "Dishonored"), but only when
//      the developer is the same too and just one game is left
FetchResult SteamFindGame(GameStore* store, const std::string& gameId, const std::string& title, std::string& id)
{
    if (strcmp(store->Id(), "steam") == 0) { id = gameId; return FETCH_OK; }

    std::string term;
    for (unsigned char c : title) if (c < 128) term += (char)c;       // Without (R) and (TM): the search does not find them
    const std::string wanted = PlainTitle(term);
    if (wanted.empty()) return FETCH_NOT_FOUND;
    std::string base = term.substr(0, EditionStart(term));
    while (!base.empty() && !isalnum((unsigned char)base.back())) base.pop_back();     // "Dishonored - ": the search finds nothing with it
    const std::string wantedBase = PlainTitle(base);

    Json json;
    if (GetJson("https://store.steampowered.com/api/storesearch/?l=english&cc=US&term=" + UrlEncode(term), json) != 200) return FETCH_ERROR;
    const Json& found = At(json, "items");
    if (found.is_array())
        for (const Json& item : found)
            if (Str(item, "type") == "app" && PlainTitle(Str(item, "name")) == wanted)
            {
                id = std::to_string((long long)Num(item, "id"));
                return FETCH_OK;
            }

    // That search gives only 10 results and misses short titles ("Pine" among "Silver Pines", "Pine Hearts"...):
    // the bigger one is asked too, then once more without the edition
    std::map<std::string, bool> others;     // Same title without the edition: app id -> same developer
    std::string                 developer;
    const bool                  developerKnown = store->Developer(gameId, developer);
    for (int pass = 0; pass < (wantedBase != wanted ? 2 : 1); pass++)
    {
        Json more;
        if (!SteamSuggestions(pass == 0 ? term : base, more)) return FETCH_ERROR;
        const Json& items = At(At(more, "response"), "store_items");
        if (!items.is_array()) continue;
        for (const Json& item : items)
        {
            const std::string name = Str(item, "name"), app = std::to_string((long long)Num(item, "id"));
            if (PlainTitle(name) == wanted) { id = app; return FETCH_OK; }
            if (PlainTitle(name.substr(0, EditionStart(name))) == wantedBase)
                others[app] = SameDeveloper(At(At(item, "basic_info"), "developers"), developer);
        }
    }
    if (others.empty()) return FETCH_NOT_FOUND;
    if (!developerKnown) return FETCH_ERROR;            // Asked again when the store was read
    int same = 0;
    for (const auto& o : others) if (o.second) { id = o.first; same++; }
    if (same != 1) id.clear();
    return same == 1 ? FETCH_OK : FETCH_NOT_FOUND;
}

// Short description of a game by its Steam number, also for games of other stores.
FetchResult SteamSummary(const std::string& id, std::string& text)
{
    return CreateSteamApiStore()->FetchSummary(id, text);
}

// Addresses of the screenshots of a game: small and full size.
FetchResult SteamScreenshots(const std::string& id, std::vector<std::pair<std::string, std::string>>& shots)
{
    Json json;
    int status = GetJson("https://store.steampowered.com/api/appdetails?appids=" + id + "&filters=screenshots&l=english", json);
    if (status != 200) return FETCH_ERROR;
    const Json& list = At(At(At(json, id.c_str()), "data"), "screenshots");
    if (list.is_array())
        for (const Json& s : list)
        {
            std::string small = Str(s, "path_thumbnail"), full = Str(s, "path_full");
            if (!small.empty() && !full.empty()) shots.push_back({ small, full });
        }
    return shots.empty() ? FETCH_NOT_FOUND : FETCH_OK;
}

// Names of all Steam tags by their id, asked for once per start (only the loader thread of shots.cpp comes here)
static const std::unordered_map<int, std::string>& SteamTagNames(void)
{
    static std::unordered_map<int, std::string> names;
    Json json;
    if (names.empty() && GetJson("https://api.steampowered.com/IStoreService/GetTagList/v1?language=english", json) == 200)
    {
        const Json& tags = At(At(json, "response"), "tags");
        if (tags.is_array()) for (const Json& t : tags) names[(int)Num(t, "tagid")] = Str(t, "name");
    }
    return names;
}

// Up to two company names, "A, B". Steam also lists who made the Mac / Linux version: left out
static std::string CompanyNames(const Json& list)
{
    std::string out;
    int         count = 0;
    if (list.is_array())
        for (const Json& c : list)
        {
            std::string name = StorePlainText(Str(c, "name"));
            if (name.empty() || name.find("(Mac") != std::string::npos || name.find("(Linux") != std::string::npos) continue;
            if (count++ == 2) break;
            out += (out.empty() ? "" : ", ") + name;
        }
    return out;
}

// Reviews, makers, release and tags of a game from Steam.
FetchResult SteamGameInfo(const std::string& id, SteamInfo& info)
{
    const std::string input = "{\"ids\":[{\"appid\":" + id + "}],\"context\":{\"language\":\"english\",\"country_code\":\"US\"},"
        "\"data_request\":{\"include_reviews\":true,\"include_tag_count\":10,"
        "\"include_basic_info\":true,\"include_release\":true}}";
    Json json;
    int status = GetJson("https://api.steampowered.com/IStoreBrowseService/GetItems/v1?input_json=" + UrlEncode(input), json);
    if (status != 200) return FETCH_ERROR;
    const Json& items = At(At(json, "response"), "store_items");
    if (!items.is_array() || items.empty()) return FETCH_NOT_FOUND;
    const Json& sum = At(At(items[0], "reviews"), "summary_filtered");
    info.appId = id;
    info.label = Str(sum, "review_score_label");
    info.percent = (int)Num(sum, "percent_positive");
    info.count = (int)Num(sum, "review_count");

    const Json& basic = At(items[0], "basic_info");
    info.developer = CompanyNames(At(basic, "developers"));
    info.publisher = CompanyNames(At(basic, "publishers"));
    const Json& release = At(items[0], "release");
    __time64_t  date = (__time64_t)Num(release, "original_release_date");       // Older than on Steam
    if (date <= 0) date = (__time64_t)Num(release, "steam_release_date");
    tm when = {};
    if (date > 0 && _gmtime64_s(&when, &date) == 0) info.year = when.tm_year + 1900;

    // Tags, the most typical ones for the game first
    const Json& ids = At(items[0], "tagids");
    if (ids.is_array() && !ids.empty())
    {
        const auto& names = SteamTagNames();
        if (names.empty()) return FETCH_ERROR;
        for (const Json& t : ids)
        {
            auto it = t.is_number() ? names.find(t.get<int>()) : names.end();
            if (it != names.end() && !it->second.empty()) info.tags.push_back(it->second);
        }
    }
    return !info.Empty() ? FETCH_OK : FETCH_NOT_FOUND;
}

// Only the characters the UI font has (see main.cpp): emojis and other alphabets are left out and counted
static std::string FontText(const std::string& s, int& dropped)
{
    std::string out;
    for (size_t i = 0; i < s.size(); )
    {
        unsigned char c = (unsigned char)s[i];
        size_t len = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        if (i + len > s.size()) break;
        unsigned int cp = len == 1 ? c : c & (0xFF >> (len + 1));
        for (size_t k = 1; k < len; k++) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);

        if (cp == '\n' || cp == '\r' || cp == '\t' || cp == 0xA0) cp = ' ';
        if (cp == 0x2010 || cp == 0x2011) cp = '-';
        bool known = (cp >= 32 && cp <= 126) || (cp > 160 && cp <= 383) || cp == 0x2013 || cp == 0x2014 || cp == 0x2018 ||
            cp == 0x2019 || cp == 0x201C || cp == 0x201D || cp == 0x2022 || cp == 0x2026 || cp == 0x2122;
        if (!known) dropped++;
        else if (cp < 128) { if (cp != ' ' || (!out.empty() && out.back() != ' ')) out += (char)cp; }
        else out += s.substr(i, len);
        i += len;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// "<strong>Memory:</strong> 4 GB RAM<br>..." -> { "Memory", "4 GB RAM" }, into the minimum or the recommended column
static void ReadRequirements(const std::string& html, bool recommended, std::vector<GameRequirement>& rows)
{
    int dropped = 0;
    for (size_t pos = html.find("<strong>"); pos != std::string::npos; )
    {
        size_t close = html.find("</strong>", pos);
        if (close == std::string::npos) break;
        size_t next = html.find("<strong>", close);
        std::string label = FontText(StorePlainText(html.substr(pos + 8, close - pos - 8)), dropped);
        std::string value = FontText(StorePlainText(html.substr(close + 9, next == std::string::npos ? next : next - close - 9)), dropped);
        pos = next;
        while (!label.empty() && (label.back() == ':' || label.back() == ' ')) label.pop_back();
        if (label == "Minimum" || label == "Recommended") label = "General";    // Text right after the heading
        if (label.empty() || value.empty()) continue;

        GameRequirement* row = nullptr;
        for (GameRequirement& r : rows) if (r.label == label) row = &r;
        if (!row) { rows.push_back(GameRequirement{ label, "", "" }); row = &rows.back(); }
        std::string& cell = recommended ? row->recommended : row->minimum;
        cell += (cell.empty() ? "" : " ") + value;
    }
}

// Minimum and recommended requirements of a game, one row for each part of the computer.
FetchResult SteamRequirements(const std::string& id, std::vector<GameRequirement>& rows)
{
    Json json;
    int status = GetJson("https://store.steampowered.com/api/appdetails?appids=" + id + "&filters=basic&l=english", json);
    if (status != 200) return FETCH_ERROR;
    const Json& pc = At(At(At(json, id.c_str()), "data"), "pc_requirements");
    ReadRequirements(Str(pc, "minimum"), false, rows);
    ReadRequirements(Str(pc, "recommended"), true, rows);
    return rows.empty() ? FETCH_NOT_FOUND : FETCH_OK;
}

// Text of a player without the BBCode marks ("[b]", "[url=...]"); hidden spoilers stay hidden.
// "" = nothing worth showing (ASCII art, only emojis, another alphabet)
static std::string ReviewText(const std::string& raw)
{
    static const char* const kMarks[] = { "b", "i", "u", "h1", "h2", "h3", "list", "olist", "*", "url", "strike", "quote",
                                          "table", "tr", "td", "th", "hr", "code", "noparse", "img", "spoiler" };
    std::string s;
    for (size_t i = 0; i < raw.size(); i++)
    {
        size_t close = raw[i] == '[' ? raw.find(']', i) : std::string::npos;
        if (close != std::string::npos)
        {
            size_t a = i + 1;
            if (raw[a] == '/') a++;
            std::string name = raw.substr(a, raw.find_first_of("]= ", a) - a);
            bool mark = false;
            for (const char* m : kMarks) if (name == m) mark = true;
            if (mark)
            {
                size_t end = (name == "spoiler" && raw[i + 1] != '/') ? raw.find("[/spoiler]", close) : std::string::npos;
                s += (end != std::string::npos) ? " (spoiler) " : " ";
                i = (end != std::string::npos) ? end + 9 : close;
                continue;
            }
        }
        s += raw[i];
    }
    int dropped = 0;
    std::string text = FontText(s, dropped);
    size_t word = 0;
    for (char c : text) { word = (c == ' ') ? 0 : word + 1; if (word > 40) return ""; }     // Links, drawings
    return (text.size() < 15 || dropped * 5 > (int)text.size()) ? "" : text;
}

// What players wrote about the game, 20 reviews in English.
FetchResult SteamPlayerReviews(const std::string& id, std::vector<PlayerReview>& reviews)
{
    Json json;
    int status = GetJson("https://api.steampowered.com/IUserReviewsService/GetAppReviews/v1?appid=" + id +
        "&language=english&filter=all&num_per_page=20", json);
    if (status != 200) return FETCH_ERROR;
    const Json& list = At(At(json, "response"), "reviews");
    if (list.is_array())
        for (const Json& r : list)
        {
            PlayerReview p;
            p.text = ReviewText(Str(r, "review"));
            if (p.text.empty()) continue;
            const Json& up = At(r, "voted_up");
            p.positive = up.is_boolean() && up.get<bool>();
            p.minutes = (int)Num(At(r, "author"), "playtime_at_review");
            p.helpful = (int)Num(r, "votes_up");
            __time64_t date = (__time64_t)Num(r, "timestamp_created");
            tm when = {};
            char buf[32] = "";
            if (date > 0 && _gmtime64_s(&when, &date) == 0) strftime(buf, sizeof(buf), "%d %b %Y", &when);
            p.date = buf[0] == '0' ? buf + 1 : buf;
            reviews.push_back(p);
            if (reviews.size() == 10) break;
        }
    return reviews.empty() ? FETCH_NOT_FOUND : FETCH_OK;
}
