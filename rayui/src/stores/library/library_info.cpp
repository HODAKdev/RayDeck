// Portrait cover for the details and the short description, see library_parts.h
#include "stores/library/library_parts.h"
#include "platform/platform.h"

#include <ctype.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string.h>
#include <thread>

namespace fs = std::filesystem;

using namespace library;

// ------------------------------------------------------------------------------------
// Portrait cover for the details screen while the menu shows the wide 16:9 tile art
// ------------------------------------------------------------------------------------
std::string       gPortraitKey;             // "store:id" of the game below
Texture2D         gPortraitTex = { 0 };
bool              gPortraitReady = false;
bool              gPortraitAsked = false;   // Download started for gPortraitKey (once per game)
std::thread       gPortraitThread;
std::atomic<bool> gPortraitBusy{ false };

// Portrait cover for the game details, also when the menu has wide pictures. false = not there yet.
bool LibraryPortraitCover(const Game& g, Texture2D& tex)
{
    if (!gWideTiles || g.store < 0)
    {
        if (g.coverState != COVER_READY) return false;
        tex = g.cover;
        return true;
    }

    std::string key = BgKey(g.store, g.storeId);
    if (key != gPortraitKey)
    {
        if (gPortraitReady) UnloadTexture(gPortraitTex);
        gPortraitReady = false;
        gPortraitAsked = false;
        gPortraitKey = key;
    }
    if (gPortraitReady) { tex = gPortraitTex; return true; }

    // Cached: decoded right here (one 600x900 image, only when the details open)
    std::string path = CoverPath(g.store, g.storeId, false);
    if (!gPortraitBusy && PathExists(path))
    {
        std::ifstream f(fs::u8path(path), std::ios::binary);
        std::vector<unsigned char> file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        std::vector<unsigned char> rgba;
        int w = 0, h = 0;
        if (!file.empty() && DecodeImageRGBA(file, rgba, w, h))
        {
            Image img = { rgba.data(), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
            gPortraitTex = LoadTextureFromImage(img);
            GenTextureMipmaps(&gPortraitTex);
            SetTextureFilter(gPortraitTex, TEXTURE_FILTER_TRILINEAR);
            gPortraitReady = true;
            tex = gPortraitTex;
            return true;
        }
        gPortraitAsked = true;      // Broken file: show the tile art instead
        return false;
    }

    // Not downloaded yet: fetched in the background, shown as soon as it is there
    if (!gPortraitAsked && !gPortraitBusy && !PathExists(MissingPath(g.store, g.storeId, false)))
    {
        gPortraitAsked = true;
        if (gPortraitThread.joinable()) gPortraitThread.join();
        gPortraitBusy = true;
        int s = g.store;
        std::string id = g.storeId;
        gPortraitThread = std::thread([s, id]()
            {
                std::vector<unsigned char> image;
                FetchResult r = GetStore(s)->FetchCover(id, image);
                if (r == FETCH_OK)             WriteFileSafe(CoverPath(s, id, false), image);
                else if (r == FETCH_NOT_FOUND) WriteFileSafe(MissingPath(s, id, false), std::vector<unsigned char>());
                gPortraitBusy = false;
            });
    }
    return false;
}

// ------------------------------------------------------------------------------------
// Short description of the selected game (menu line under the title), cached as text
// ------------------------------------------------------------------------------------
std::map<std::string, std::string> gSummaries;          // "store:id" -> text ("" = the store has none)
std::set<std::string>              gSummaryAsked;       // Download started once per game and run
std::string                        gSummaryWanted;      // Game asked for last, and since when
double                             gSummaryWantedSince = 0.0;
std::thread                        gSummaryThread;
std::atomic<bool>                  gSummaryBusy{ false };
std::atomic<bool>                  gSummaryFailed{ false };   // Last download failed (offline, Epic not looked up yet)
std::string                        gSummaryLastKey;           // Game of the last download
double                             gSummaryRetryAt = 0.0;     // No new download before (after a failure)

// File with the short description of a game.
std::string SummaryPath(int store, const std::string& id)
{
    return gCoversDir + "/" + GetStore(store)->Id() + "_" + id + ".about2.txt";      // "2": the first files have no texts found on Steam
}

// Are two texts the same without regard to capital letters?
static bool SameTextNoCase(const std::string& a, const std::string& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
    return true;
}

// Short description of a game, NULL = none or not here yet. It is downloaded once and then kept on the disk.
const char* LibraryGameSummary(const Game& g)
{
    if (g.store < 0) return nullptr;
    std::string key = BgKey(g.store, g.storeId);
    auto it = gSummaries.find(key);
    if (it != gSummaries.end()) return it->second.empty() ? nullptr : it->second.c_str();

    // Cached: read here (a few hundred bytes)
    std::string path = SummaryPath(g.store, g.storeId);
    if (!gSummaryBusy && PathExists(path))
    {
        std::ifstream f(fs::u8path(path), std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        f.close();
        if (text.size() > 1 && !SameTextNoCase(text, g.title))
        {
            auto& slot = gSummaries[key];
            slot = text == "none" ? "" : text;    // "none" = the stores have none
            return slot.empty() ? nullptr : slot.c_str();
        }
        std::error_code ec;                     // Empty (an older, worse search) or only the title again (older Epic lookups): asked again
        fs::remove(fs::u8path(path), ec);
    }

    // A failed game may be asked again, after a pause
    if (!gSummaryBusy && gSummaryFailed)
    {
        gSummaryFailed = false;
        gSummaryAsked.erase(gSummaryLastKey);
        gSummaryRetryAt = GetTime() + 10.0;
    }

    // Downloaded once the selection stays on the game for a moment (fast scrolling asks nothing)
    if (key != gSummaryWanted) { gSummaryWanted = key; gSummaryWantedSince = GetTime(); }
    if (GetTime() < gSummaryRetryAt || GetTime() - gSummaryWantedSince < 0.3 || gSummaryBusy || gSummaryAsked.count(key)) return nullptr;

    gSummaryAsked.insert(key);
    gSummaryLastKey = key;
    if (gSummaryThread.joinable()) gSummaryThread.join();
    gSummaryBusy = true;
    int s = g.store;
    std::string id = g.storeId;
    std::string title = g.title;
    gSummaryThread = std::thread([s, id, title]()
        {
            std::string text;
            FetchResult r = GetStore(s)->FetchSummary(id, text);
            if (r == FETCH_OK && SameTextNoCase(text, title)) { text.clear(); r = FETCH_NOT_FOUND; }   // Says nothing new
            if (r == FETCH_NOT_FOUND && strcmp(GetStore(s)->Id(), "steam") != 0)
            {
                std::string app;                                // Epic has no text: the same game on Steam
                r = SteamFindGame(GetStore(s), id, title, app);
                if (r == FETCH_OK) r = SteamSummary(app, text);
            }
            if (r == FETCH_NOT_FOUND || text.empty()) text = "none";
            if (r == FETCH_OK || r == FETCH_NOT_FOUND)          // FETCH_ERROR: asked again at the next start
                WriteFileSafe(SummaryPath(s, id), std::vector<unsigned char>(text.begin(), text.end()));
            else gSummaryFailed = true;
            gSummaryBusy = false;
        });
    return nullptr;
}

// Is it known already whether the game has a description?
bool LibrarySummaryKnown(const Game& g)
{
    return g.store < 0 || gSummaries.count(BgKey(g.store, g.storeId)) > 0;
}

// A std::thread that is still joinable when the program ends stops it with an error
void library::CloseGameInfo()
{
    if (gPortraitThread.joinable()) gPortraitThread.join();
    if (gSummaryThread.joinable()) gSummaryThread.join();
    if (gPortraitReady) { UnloadTexture(gPortraitTex); gPortraitReady = false; gPortraitKey.clear(); }
}
