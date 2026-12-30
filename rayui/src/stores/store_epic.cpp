// Epic Games library. Epic has no public API key like Steam, so the login works like the
// open-source launchers (Legendary, Heroic, Playnite): the user signs in on the Epic web
// page, which shows a one-time "authorizationCode"; that code is exchanged for a refresh
// token, which is saved (encrypted) instead of the code and renewed with every sync.
//
//   Game id in RayDeck = Epic "app name" (used by the launcher URL, the install manifests
//   and the play time service). Titles and images come from the catalog and are cached
//   in cache/covers/epic_catalog.txt, so only new games are looked up.

#include "stores/store.h"
#include "platform/platform.h"

#include "json/json.hpp"

#include <atomic>
#include <ctype.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <stdlib.h>
#include <thread>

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

// Client of the Epic Games Launcher (the same public id the open-source launchers use)
const char* kBasicAuth   = "Basic MzRhMDJjZjhmNDQxNGUyOWIxNTkyMTg3NmRhMzZmOWE6ZGFhZmJjY2M3Mzc3NDUwMzlkZmZlNTNkOTRmYzc2Y2Y=";
const char* kUserAgent   = "User-Agent: UELauncher/11.0.1-14907503+++Portal+Release-Live Windows/10.0.19041.1.256.64bit";
const char* kTokenUrl    = "https://account-public-service-prod03.ol.epicgames.com/account/api/oauth/token";
const char* kLibraryUrl  = "https://library-service.live.use1a.on.epicgames.com/library/api/public/items?includeMetadata=true";
const char* kPlaytimeUrl = "https://library-service.live.use1a.on.epicgames.com/library/api/public/playtime/account/";
const char* kCatalogUrl  = "https://catalog-public-service-prod06.ol.epicgames.com/catalog/api/shared/namespace/";
const char* kLoginPage   = "https://www.epicgames.com/id/login?redirectUrl=https%3A%2F%2Fwww.epicgames.com%2Fid%2Fapi%2Fredirect%3FclientId%3D34a02cf8f4414e29b15921876da36f9a%26responseType%3Dcode";

// Text without spaces at both ends.
std::string Trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

// The one-time code is 32 hex characters. Accepts the bare code, or the whole JSON /
// link copied from the page (the code is found in it).
bool FindAuthCode(const std::string& text, std::string& code)
{
    size_t key = text.find("authorizationCode");
    size_t from = (key != std::string::npos) ? key : 0;
    for (size_t i = from; i + 32 <= text.size(); i++)
    {
        size_t n = 0;
        while (i + n < text.size() && isxdigit((unsigned char)text[i + n])) n++;
        if (n == 32 && (i == 0 || !isalnum((unsigned char)text[i - 1]))) { code = text.substr(i, 32); return true; }
        if (n > 0) i += n - 1;
    }
    return false;
}

// HTTP + JSON. Returns the HTTP status (0 = network error, -1 = not JSON)
int RequestJson(const char* method, const std::string& url, const std::string& headers, const std::string& body, Json& json)
{
    std::vector<unsigned char> resp;
    int status = 0;
    if (!HttpRequest(method, url, headers, body, resp, status)) return 0;
    json = Json::parse(resp, nullptr, false);        // No exceptions: "discarded" when it is not JSON
    if (json.is_discarded()) return status == 200 ? -1 : status;
    return status;
}

// What the catalog says about one game
struct CatalogInfo
{
    std::string title;
    std::string tallUrl;    // Portrait cover
    std::string wideUrl;    // 16:9 art for the background
    std::string description; // Short text about the game (one line, no tabs)
    std::string developer;
    bool        developerKnown = false;     // Looked up with the developer (older cache lines are looked up again)
    bool        described = false; // Looked up with the description (older cache lines are looked up again)
    bool        game = true;  // false = DLC, add-on, engine asset... (not listed)
};

class EpicStore : public GameStore
{
public:
    const char* Id() const override { return "epic"; }
    const char* Name() const override { return "Epic Games"; }
    int         FieldCount() const override { return 1; }
    const char* LoginUrl() const override { return kLoginPage; }

    const StoreField& Field(int index) const override
    {
        static const StoreField fields[1] = {
            { "Epic authorization code",
              "Sign in on the page that opened, copy the authorizationCode and paste it here (CTRL+V)", 128, false, true },
        };
        (void)index;
        return fields[0];
    }

    // ------------------------------------------------------------------------------
    StoreLibraryResult FetchLibrary(const StoreAccount& account) override
    {
        StoreLibraryResult res;
        std::string value = Trim(account.values[0]);
        if (value.empty()) { res.error = "Paste the authorization code from the Epic page"; res.errorField = 0; return res; }

        // --- Log in: a typed one-time code, or the saved refresh token ---
        std::string code, body;
        bool typedCode = FindAuthCode(value, code) && value.size() < 200;
        if (typedCode) body = "grant_type=authorization_code&code=" + code + "&token_type=eg1";
        else           body = "grant_type=refresh_token&refresh_token=" + UrlEncode(value) + "&token_type=eg1";

        Json token;
        int status = RequestJson("POST", kTokenUrl,
            std::string("Authorization: ") + kBasicAuth + "\r\nContent-Type: application/x-www-form-urlencoded\r\n" + kUserAgent,
            body, token);
        if (status == 0) { res.error = "Cannot reach Epic Games. Check the internet connection"; return res; }
        if (status != 200 || Str(token, "access_token").empty())
        {
            res.errorField = 0;
            res.error = typedCode ? "Epic did not accept the code. It works only once and only for a few minutes, get a new one"
                                  : "The Epic login has expired. Disconnect Epic in Settings and connect it again";
            return res;
        }

        std::string auth = "Authorization: bearer " + Str(token, "access_token") + "\r\n" + kUserAgent;
        std::string accountId = Str(token, "account_id");
        res.displayName = Str(token, "displayName", "Epic account");
        res.newValues = true;
        res.values[0] = Str(token, "refresh_token");          // Saved instead of the one-time code

        // --- Owned items (paged) ---
        struct Owned { std::string ns, catalogId, appName; };
        std::vector<Owned> owned;
        std::string cursor;
        for (int page = 0; page < 100; page++)
        {
            Json lib;
            std::string url = kLibraryUrl;
            if (!cursor.empty()) url += "&cursor=" + UrlEncode(cursor);
            status = RequestJson("GET", url, auth, "", lib);
            if (status != 200) { res.error = "Epic library error " + std::to_string(status) + ", try again later"; return res; }

            const Json& records = At(lib, "records");
            if (records.is_array())
                for (const Json& r : records)
                {
                    Owned o{ Str(r, "namespace"), Str(r, "catalogItemId"), Str(r, "appName") };
                    // "ue" = Unreal Engine marketplace assets, not games
                    if (o.ns.empty() || o.catalogId.empty() || o.appName.empty() || o.ns == "ue") continue;
                    if (Str(r, "sandboxType") == "PRIVATE") continue;
                    owned.push_back(o);
                }

            cursor = Str(At(lib, "responseMetadata"), "nextCursor");
            if (cursor.empty()) break;
        }

        // --- Titles + images: cached, the unknown ones looked up in the catalog (in parallel) ---
        LoadCatalogCache();
        std::vector<size_t> unknown;
        {
            std::lock_guard<std::mutex> lock(mutex);
            for (size_t i = 0; i < owned.size(); i++)
            {
                auto it = catalog.find(owned[i].appName);
                if (it == catalog.end() || !it->second.described || !it->second.developerKnown) unknown.push_back(i);
            }
        }
        if (!unknown.empty())
        {
            std::atomic<size_t> next{ 0 };
            auto worker = [&]()
                {
                    for (;;)
                    {
                        size_t k = next++;
                        if (k >= unknown.size()) break;
                        const Owned& o = owned[unknown[k]];
                        CatalogInfo info;
                        if (!LookUp(o.ns, o.catalogId, auth, info)) continue;      // Network error: tried again next sync
                        std::lock_guard<std::mutex> lock(mutex);
                        catalog[o.appName] = info;
                    }
                };
            std::thread helpers[5];
            for (std::thread& t : helpers) t = std::thread(worker);
            worker();
            for (std::thread& t : helpers) t.join();
            SaveCatalogCache();
        }

        // --- Play time (seconds per app name) + installed games ---
        std::map<std::string, double> playtime;
        Json times;
        if (!accountId.empty() && RequestJson("GET", kPlaytimeUrl + accountId + "/all", auth, "", times) == 200 &&
            times.is_array())
            for (const Json& t : times) playtime[Str(t, "artifactId")] += Num(t, "totalTime");

        std::set<std::string> installed = FindInstalledGames();

        std::set<std::string> seen;
        std::lock_guard<std::mutex> lock(mutex);
        for (const Owned& o : owned)
        {
            if (!seen.insert(o.appName).second) continue;
            auto it = catalog.find(o.appName);
            if (it != catalog.end() && !it->second.game) continue;      // DLC / add-on

            StoreGameInfo g;
            g.id = o.appName;
            g.title = (it != catalog.end() && !it->second.title.empty()) ? it->second.title : o.appName;
            g.playSeconds = (float)playtime[o.appName];
            g.installed = installed.count(o.appName) > 0;
            res.games.push_back(g);
        }

        res.ok = true;
        return res;
    }

    // ------------------------------------------------------------------------------
    // Portrait cover (Epic: 3:4, usually 1200x1600, asked for at 600x800)
    FetchResult FetchCover(const std::string& id, std::vector<unsigned char>& image) override
    {
        return Download(id, false, image);
    }

    // 16:9 art (usually 2560x1440, asked for at 1920x1080)
    FetchResult FetchBackground(const std::string& id, std::vector<unsigned char>& image) override
    {
        return Download(id, true, image);
    }

    // Short description from the catalog (looked up with the library)
    FetchResult FetchSummary(const std::string& id, std::string& text) override
    {
        LoadCatalogCache();
        std::lock_guard<std::mutex> lock(mutex);
        auto it = catalog.find(id);
        if (it == catalog.end() || !it->second.described) return FETCH_ERROR;     // Not looked up yet: asked again later
        text = it->second.description;
        return text.empty() ? FETCH_NOT_FOUND : FETCH_OK;
    }

    // Who made it, from the catalog too
    bool Developer(const std::string& id, std::string& name) override
    {
        LoadCatalogCache();
        std::lock_guard<std::mutex> lock(mutex);
        auto it = catalog.find(id);
        if (it == catalog.end() || !it->second.developerKnown) return false;
        name = it->second.developer;
        return true;
    }

    // Wide tile: the same 16:9 art (with the logo), asked for at 640x360
    FetchResult FetchWideCover(const std::string& id, std::vector<unsigned char>& image) override
    {
        return Download(id, true, image, "w=640&h=360&resize=1");
    }

    void Launch(const std::string& id) override  { OpenUrl("com.epicgames.launcher://apps/" + UrlEncode(id) + "?action=launch&silent=true"); }
    void Install(const std::string& id) override { OpenUrl("com.epicgames.launcher://apps/" + UrlEncode(id) + "?action=install"); }

private:
    std::mutex                         mutex;
    std::map<std::string, CatalogInfo> catalog;     // By app name
    bool                               cacheLoaded = false;

    // 3 = with the developers, 2 = with the descriptions, 1 = the first one. Older ones are only read
    static std::string CachePath(int version = 3)
    {
        return std::string(COVERS_DIR) + "/epic_catalog" + (version > 1 ? std::to_string(version) : "") + ".txt";
    }

    static bool SameText(const std::string& a, const std::string& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); i++)
            if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
        return true;
    }

    // One catalog lookup. Returns false on a network error.
    static bool LookUp(const std::string& ns, const std::string& catalogId, const std::string& auth, CatalogInfo& info)
    {
        Json json;
        int status = RequestJson("GET", std::string(kCatalogUrl) + UrlEncode(ns) + "/bulk/items?id=" + UrlEncode(catalogId) +
            "&includeDLCDetails=true&includeMainGameDetails=true&country=US&locale=en-US", auth, "", json);
        if (status != 200) return false;            // Asked again next sync; meanwhile listed under its app name
        if (!json.is_object() || json.empty()) { info.game = false; info.described = info.developerKnown = true; return true; }   // Not in the catalog

        auto found = json.find(catalogId);
        const Json& item = found != json.end() ? *found : *json.begin();
        info.title = Str(item, "title");
        // "description" is often only the title again: then the start of "longDescription"
        info.description = StorePlainText(Str(item, "description"));
        if (info.description.size() < 20 || SameText(info.description, info.title))
        {
            info.description = StorePlainText(Str(item, "longDescription"));
            if (SameText(info.description, info.title)) info.description.clear();
            if (info.description.size() > 400)          // A few lines in the menu: whole sentences up to 400 characters
            {
                size_t dot = info.description.rfind(". ", 400);
                info.description.resize(dot != std::string::npos && dot > 60 ? dot + 1 : 400);
            }
        }
        info.described = true;
        info.developer = StorePlainText(Str(item, "developer"));
        info.developerKnown = true;
        if (item.contains("mainGameItem")) info.game = false;               // DLC of another game

        const Json& cats = At(item, "categories");
        if (cats.is_array())
            for (const Json& c : cats)
            {
                std::string path = Str(c, "path");
                if (path == "addons" || path.rfind("addons/", 0) == 0 || path == "digitalextras") info.game = false;
            }

        // Best image of each shape
        const Json& images = At(item, "keyImages");
        if (images.is_array())
        {
            static const char* tall[] = { "DieselGameBoxTall", "OfferImageTall", "Thumbnail" };
            static const char* wide[] = { "DieselGameBox", "OfferImageWide", "DieselGameBoxWide" };
            for (const char* type : tall)
                for (const Json& im : images)
                    if (info.tallUrl.empty() && Str(im, "type") == type && Num(im, "height") >= Num(im, "width")) info.tallUrl = Str(im, "url");
            for (const char* type : wide)
                for (const Json& im : images)
                    if (info.wideUrl.empty() && Str(im, "type") == type && Num(im, "width") > Num(im, "height")) info.wideUrl = Str(im, "url");
        }
        return true;
    }

    FetchResult Download(const std::string& id, bool wide, std::vector<unsigned char>& image, const char* size = nullptr)
    {
        LoadCatalogCache();
        std::string url;
        {
            std::lock_guard<std::mutex> lock(mutex);
            auto it = catalog.find(id);
            if (it == catalog.end()) return FETCH_ERROR;                // Not looked up yet: next sync
            url = wide ? it->second.wideUrl : it->second.tallUrl;
        }
        if (url.empty()) return FETCH_NOT_FOUND;

        // The Epic image CDN can scale down: smaller files, faster loading
        int status = 0;
        std::string sized = url + (url.find('?') == std::string::npos ? "?" : "&") +
            (size ? size : wide ? "w=1920&h=1080&resize=1" : "w=600&h=800&resize=1");
        if (HttpGet(sized, image, status) && status == 200 && image.size() > 1000) return FETCH_OK;
        if (!HttpGet(url, image, status)) return FETCH_ERROR;
        if (status == 200 && image.size() > 1000) return FETCH_OK;
        return (status == 404 || status == 403) ? FETCH_NOT_FOUND : FETCH_ERROR;
    }

    // Cache file: app name \t game (1/0) \t tall url \t wide url \t title \t description \t developer
    void LoadCatalogCache()
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (cacheLoaded) return;
        cacheLoaded = true;

        // An older file still gives the titles and pictures right away; its games are looked up
        // again with the next sync
        int           version = 3;
        std::ifstream f(fs::u8path(CachePath()));
        while (!f && version > 1) { f.clear(); f.open(fs::u8path(CachePath(--version))); }
        std::string line;
        while (std::getline(f, line))
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t a = line.find('\t'), b = line.find('\t', a + 1), c = line.find('\t', b + 1), d = line.find('\t', c + 1);
            if (a == std::string::npos || b == std::string::npos || c == std::string::npos || d == std::string::npos) continue;
            CatalogInfo info;
            info.game = line.substr(a + 1, b - a - 1) == "1";
            info.tallUrl = line.substr(b + 1, c - b - 1);
            info.wideUrl = line.substr(c + 1, d - c - 1);
            size_t e = line.find('\t', d + 1);              // Description at the end (newer files)
            info.title = line.substr(d + 1, e == std::string::npos ? std::string::npos : e - d - 1);
            if (e != std::string::npos && version > 1)
            {
                size_t g = line.find('\t', e + 1);          // Developer behind it (newest file)
                info.description = line.substr(e + 1, g == std::string::npos ? std::string::npos : g - e - 1);
                info.described = true;
                if (g != std::string::npos) { info.developer = line.substr(g + 1); info.developerKnown = true; }
            }
            catalog[line.substr(0, a)] = info;
        }
    }

    void SaveCatalogCache()
    {
        std::lock_guard<std::mutex> lock(mutex);
        std::error_code ec;
        fs::create_directories(fs::u8path(COVERS_DIR), ec);
        std::ofstream f(fs::u8path(CachePath()), std::ios::trunc);
        for (const auto& kv : catalog)
        {
            f << kv.first << "\t" << (kv.second.game ? 1 : 0) << "\t" << kv.second.tallUrl << "\t"
              << kv.second.wideUrl << "\t" << kv.second.title << "\t" << kv.second.description;
            if (kv.second.developerKnown) f << "\t" << kv.second.developer;
            f << "\n";
        }
    }

    // App names of the games installed by the Epic Games Launcher (its *.item manifests)
    static std::set<std::string> FindInstalledGames()
    {
        std::set<std::string> names;
        std::string programData = "C:\\ProgramData";
#ifdef _MSC_VER
        char* env = nullptr;
        size_t len = 0;
        if (_dupenv_s(&env, &len, "ProgramData") == 0 && env) { programData = env; free(env); }
#else
        if (const char* env = getenv("ProgramData")) programData = env;
#endif
        fs::path dir = fs::u8path(programData) / "Epic" / "EpicGamesLauncher" / "Data" / "Manifests";

        std::error_code ec;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        {
            if (it->path().extension() != ".item") continue;
            std::ifstream f(it->path(), std::ios::binary);
            std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            Json json = Json::parse(text, nullptr, false);
            if (json.is_discarded()) continue;
            if (At(json, "bIsIncompleteInstall") == true) continue;
            std::string name = Str(json, "AppName");
            if (!name.empty()) names.insert(name);
        }
        return names;
    }
};

} // namespace

// The one and only Epic store of the app.
GameStore* CreateEpicStore(void)
{
    static EpicStore store;
    return &store;
}
