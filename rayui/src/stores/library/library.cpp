// Library of the active profile: stores, list of the games, covers. Its other files: see library_parts.h
#include "stores/library/library_parts.h"
#include "ui/language.h"
#include "util/timeutil.h"
#include "screens/screens.h"
#include "ui/draw/ui.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace fs = std::filesystem;

namespace library {

// ------------------------------------------------------------------------------------
// Games list
// ------------------------------------------------------------------------------------
Game MakeStoreGame(int s, const StoreGameInfo& info)
{
    Game g;
    memset(&g, 0, sizeof(g));

    snprintf(g.title, sizeof(g.title), "%s", info.title.c_str());
    snprintf(g.genre, sizeof(g.genre), "%s", GetStore(s)->Name());
    snprintf(g.storeId, sizeof(g.storeId), "%s", info.id.c_str());

    g.lastPlayed = (long long)info.lastPlayed;

    unsigned int h = 0;
    for (char c : info.id) h = h * 31u + (unsigned char)c;
    g.color = PaletteColor((int)(h % 8));

    g.playSeconds = info.playSeconds;
    g.rating = 0;
    g.store = s;
    g.installed = info.installed;
    g.coverState = COVER_PENDING;
    return g;
}

// Frees the pictures of all covers from the graphics memory. They stay on the disk and load again when needed.
void UnloadCovers(App& app)
{
    for (Game& g : app.games)
    {
        if (g.coverState == COVER_READY) UnloadTexture(g.cover);
        if (g.coverState == COVER_READY || g.coverState == COVER_DECODING) g.coverState = COVER_ON_DISK;
        g.cover = Texture2D{ 0 };
    }
}

// Text that belongs to only one game, to find it again after the list has changed.
std::string GameKey(const App& app, int index)
{
    if (index < 0 || index >= (int)app.games.size()) return "";
    const Game& g = app.games[index];
    return std::to_string(g.store) + ":" + g.storeId + ":" + g.title;
}

// Place of a game in the list by its GameKey, -1 = it is gone.
int FindGame(const App& app, const std::string& key)
{
    if (key.empty()) return -1;
    for (int i = 0; i < (int)app.games.size(); i++)
        if (GameKey(app, i) == key) return i;
    return -1;
}

// Does the game belong to the open tab?
bool PassesFilter(const App& app, const Game& g) { return GameInFilter(app, g); }

// Builds app.games from the connected stores (empty when no store is connected).
// Covers that are already on the GPU are kept for the games that stay in the list,
// so a library refresh does not make the tiles blink.
void RebuildGames(App& app)
{
    // Remember the selected and the opened game
    std::string currentKey = GameKey(app, app.currentGame);
    std::string selectedKey;
    for (int i = 0, slot = 0; i < (int)app.games.size(); i++)
    {
        if (!PassesFilter(app, app.games[i])) continue;
        if (slot++ == app.selected) { selectedKey = GameKey(app, i); break; }
    }

    // Loaded covers, by store game
    std::map<std::string, const Game*> loaded;
    for (const Game& g : app.games)
        if (g.coverState == COVER_READY) loaded[std::to_string(g.store) + ":" + g.storeId] = &g;

    gGamesGen++;        // Pending decodes refer to the old indexes
    {
        std::lock_guard<std::mutex> lock(gDecodeMutex);
        gCoverJobs.clear();
    }

    std::vector<Game> list;
    for (int s = 0; s < StoreCount(); s++)
    {
        const StoreState& st = app.stores[s];
        if (!st.account.connected) continue;

        for (const Game& src : st.games)
        {
            Game g = src;
            g.favorite = st.favorites.count(g.storeId) > 0;
            g.cover = Texture2D{ 0 };

            auto it = loaded.find(std::to_string(s) + ":" + g.storeId);
            if (it != loaded.end())
            {
                g.cover = it->second->cover;            // Same texture, no reload
                g.coverState = COVER_READY;
                g.coverFade = it->second->coverFade;
                g.hasAccent = it->second->hasAccent;
                g.accentTop = it->second->accentTop;
                g.accentBottom = it->second->accentBottom;
                g.accentFocus = it->second->accentFocus;
                loaded.erase(it);
            }
            else if (PathExists(CoverPath(s, g.storeId)))  g.coverState = COVER_ON_DISK;
            else if (PathExists(MissingPath(s, g.storeId))) g.coverState = COVER_MISSING;
            else                                            g.coverState = COVER_PENDING;
            list.push_back(g);
        }
    }

    // Covers of games that are gone
    for (auto& kv : loaded) UnloadTexture(kv.second->cover);

    // Most played first, then by name
    std::stable_sort(list.begin(), list.end(), [](const Game& a, const Game& b)
        {
            if (a.playSeconds != b.playSeconds) return a.playSeconds > b.playSeconds;
            return strcmp(a.title, b.title) < 0;
        });
    app.games.swap(list);

    // Find the remembered games again
    app.currentGame = FindGame(app, currentKey);
    if (app.currentGame < 0 && (app.screen == SCREEN_DETAILS || app.screen == SCREEN_LOADING || app.screen == SCREEN_PLAYING))
    {
        app.screen = SCREEN_MENU;
        app.fade = 1.0f;
    }

    int sel = FindGame(app, selectedKey);
    if (sel >= 0)
    {
        int slot = 0;
        for (int i = 0; i < sel; i++) if (PassesFilter(app, app.games[i])) slot++;
        if (slot != app.selected) { app.selected = slot; app.scroll = (float)slot; }
    }
}

} // namespace library

using namespace library;

// Prepares the folders for the data and starts the worker threads.
void LibraryInit(void)
{
    std::error_code ec;
    fs::create_directories(STORES_DIR, ec);

    // The image cache lives next to the .exe, so it is found no matter which folder
    // the launcher is started from
    gCoversDir = std::string(GetApplicationDirectory()) + COVERS_DIR;
    fs::create_directories(gCoversDir, ec);

    // Move images downloaded by older versions (data/covers) so nothing is downloaded again
    if (fs::is_directory(OLD_COVERS_DIR, ec))
    {
        for (const fs::directory_entry& entry : fs::directory_iterator(OLD_COVERS_DIR, ec))
        {
            fs::path target = fs::path(gCoversDir) / entry.path().filename();
            std::error_code mv;
            if (!fs::exists(target, mv)) fs::rename(entry.path(), target, mv);
            if (mv)     // Different drive: copy, then delete
            {
                fs::copy_file(entry.path(), target, fs::copy_options::skip_existing, mv);
                if (!mv) fs::remove(entry.path(), mv);
            }
            else if (fs::exists(target, mv)) fs::remove(entry.path(), mv);
        }
        fs::remove(OLD_COVERS_DIR, ec);     // Only succeeds when empty
    }

    StartWorkers();
}

// Stops the threads and frees the pictures, before CloseWindow.
void LibraryShutdown(App& app)
{
    StopWorkers();
    CloseGameInfo();                // Portrait cover + description downloads
    UnloadCovers(app);

    UnloadBackdrops();
}

// Loads the games of the profile that has just logged in from the disk, then asks the stores for news.
void LibraryLoadProfile(App& app)
{
    gWideTiles = app.settings.wideTiles;
    for (int s = 0; s < StoreCount(); s++)
    {
        gStoreGen[s]++;                     // Drop results that belong to the previous profile
        app.stores[s] = StoreState();
        LoadStoreFile(app, s);
    }

    RebuildGames(app);

    for (int s = 0; s < StoreCount(); s++) LibraryRefresh(app, s);
}

// Takes the games of the profile away after it logs out. The files stay.
void LibraryUnloadProfile(App& app)
{
    for (int s = 0; s < StoreCount(); s++)
    {
        gStoreGen[s]++;                     // Drop results that are still on the way
        app.stores[s] = StoreState();
    }
    RebuildGames(app);                      // No games until the next login
}

// Writes the logins, favorites and games of the profile to the disk.
void LibrarySaveProfile(App& app)
{
    if (app.activeProfile < 0) return;

    for (int s = 0; s < StoreCount(); s++)
    {
        StoreState& st = app.stores[s];
        if (st.account.connected)
        {
            st.favorites.clear();
            for (const Game& g : app.games)
                if (g.store == s && g.favorite) st.favorites.insert(g.storeId);
        }
        SaveStoreFile(app, s);
    }
}

// Renames the profile and its files, because they are named after it.
void LibraryRenameProfile(App& app, const char* newName)
{
    if (app.activeProfile < 0) return;

    std::string oldPaths[MAX_STORES];
    for (int s = 0; s < StoreCount(); s++) oldPaths[s] = StoreFilePath(app, s);

    Profile& p = app.profiles[app.activeProfile];
    snprintf(p.name, sizeof(p.name), "%s", newName);

    // Same file name when only the case changed (the key is the lower-case name)
    std::error_code ec;
    for (int s = 0; s < StoreCount(); s++)
    {
        std::string newPath = StoreFilePath(app, s);
        if (newPath != oldPaths[s] && PathExists(oldPaths[s]))
            fs::rename(fs::u8path(oldPaths[s]), fs::u8path(newPath), ec);
    }
    LibrarySaveProfile(app);        // Writes the files again under the new name (also if a move failed)
}

// Starts logging in to a store with what was typed. The answer comes in LibraryPoll.
void LibraryConnect(App& app, int s, const StoreAccount& account)
{
    StoreState& st = app.stores[s];
    st.connecting = true;
    st.error[0] = '\0';
    StartSync(app, s, account, true);
}

// Stops waiting for a login. An answer that comes later is thrown away.
void LibraryCancelConnect(App& app, int s)
{
    gStoreGen[s]++;
    app.stores[s].connecting = false;
    app.stores[s].syncing = false;
}

// Logs out of a store: its file is deleted and its games go away.
void LibraryDisconnect(App& app, int s)
{
    gStoreGen[s]++;
    app.stores[s] = StoreState();
    SaveStoreFile(app, s);              // Not connected: removes the file
    RebuildGames(app);
}

// Text under the title: "Installed", and when it was played last.
std::string LibraryGameState(const Game& g)
{
    std::string state = Tr(g.installed ? "Installed" : "Not installed");
    if (g.lastPlayed <= 0) return state;
    time_t t = (time_t)g.lastPlayed;
    struct tm tmv;
#ifdef _MSC_VER
    localtime_s(&tmv, &t);
#else
    tmv = *localtime(&t);
#endif
    return state + "  -  " + TextFormat(Tr("Last played %s"), FormatDay(&tmv));
}

// Changes between portrait covers and wide pictures. The other kind is downloaded when it is missing.
void LibrarySetWideTiles(App& app, bool wide)
{
    if (gWideTiles == wide) return;
    gWideTiles = wide;
    UnloadCovers(app);              // The other kind is loaded from its own files
    RebuildGames(app);              // Cached / missing / to download, for the new kind
    for (int s = 0; s < StoreCount(); s++) LibraryRefresh(app, s);     // Downloads the missing ones
}

// Asks a store for the list of games again, in the background.
void LibraryRefresh(App& app, int s)
{
    StoreState& st = app.stores[s];
    if (!st.account.connected || st.syncing) return;
    st.error[0] = '\0';
    StartSync(app, s, st.account, false);
}

// Is any store being read right now?
bool LibraryAnySyncing(const App& app)
{
    for (int s = 0; s < StoreCount(); s++)
        if (app.stores[s].syncing) return true;
    return false;
}

// Takes over what the threads have finished: lists of games, logins and covers. Every frame, on the main
// thread.
void LibraryPoll(App& app)
{
    std::vector<Event> events;
    {
        std::lock_guard<std::mutex> lock(gEventMutex);
        events.swap(gEvents);
    }

    bool rebuild = false;

    for (Event& e : events)
    {
        if (e.type == Event::LIBRARY)
        {
            if (e.gen != gStoreGen[e.store]) continue;      // Outdated (cancelled, other profile...)

            StoreState& st = app.stores[e.store];
            st.syncing = false;
            st.connecting = false;

            if (e.result.ok)
            {
                st.account = e.account;
                if (e.result.newValues)
                    for (int i = 0; i < STORE_MAX_FIELDS; i++) st.account.values[i] = e.result.values[i];
                st.account.connected = true;
                st.account.displayName = e.result.displayName;
                st.error[0] = '\0';

                st.games.clear();
                for (const StoreGameInfo& info : e.result.games) st.games.push_back(MakeStoreGame(e.store, info));
                rebuild = true;

                if (e.login) StoreLoginResult(app, e.store, true, "", -1);
            }
            else if (e.login) StoreLoginResult(app, e.store, false, e.result.error.c_str(), e.result.errorField);
            else snprintf(st.error, sizeof(st.error), "%s", e.result.error.c_str());
        }
        else if (e.type == Event::COVER)
        {
            if (e.gen != gStoreGen[e.store]) continue;

            for (Game& g : app.games)
            {
                if (g.store != e.store || g.coverState != COVER_PENDING || e.gameId != g.storeId) continue;
                g.coverState = PathExists(CoverPath(e.store, e.gameId)) ? COVER_ON_DISK : COVER_MISSING;
                break;
            }
        }
        else if (e.type == Event::BG_FILE)
            BackdropDownloaded(e);
        else if (e.type == Event::BG_DECODED)
            BackdropDecoded(e);
        else    // DECODED
        {
            if (e.gen != gGamesGen || e.index < 0 || e.index >= (int)app.games.size()) continue;

            Game& g = app.games[e.index];
            if (g.coverState != COVER_DECODING) continue;

            if (e.width > 0)
            {
                Image img = { e.rgba.data(), e.width, e.height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
                g.cover = LoadTextureFromImage(img);
                GenTextureMipmaps(&g.cover);                                // Sharp when drawn smaller
                SetTextureFilter(g.cover, TEXTURE_FILTER_TRILINEAR);
                g.coverState = COVER_READY;
                g.coverFade = 0.0f;
                g.hasAccent = true;
                g.accentTop = e.accentTop;
                g.accentBottom = e.accentBottom;
                g.accentFocus = e.accentFocus;
            }
            else g.coverState = COVER_MISSING;
        }
    }

    if (rebuild)
    {
        RebuildGames(app);
        LibrarySaveProfile(app);
    }
}

// Loads the covers around the selected game and frees the far ones, so that a large library does not fill the
// memory.
void LibraryUpdateCovers(App& app, const Frame& f)
{
    if (app.games.empty()) return;

    std::vector<int> slotOf(app.games.size(), -1);
    for (int slot = 0; slot < f.visibleCount; slot++) slotOf[f.visible[slot]] = slot;

    int  center = (int)lroundf(app.scroll);
    bool details = (app.screen == SCREEN_DETAILS) && app.currentGame >= 0 && app.currentGame < (int)app.games.size();

    std::vector<std::pair<int, int>> wanted;     // (distance, game index)
    std::vector<int> distance(app.games.size());
    for (int i = 0; i < (int)app.games.size(); i++)
    {
        Game& g = app.games[i];
        int   dist = (slotOf[i] >= 0) ? abs(slotOf[i] - center) : 1000000;
        if (details && i == app.currentGame) dist = 0;
        distance[i] = dist;
        if (g.coverState == COVER_READY) g.coverFade = fminf(g.coverFade + f.dt * 6.0f, 1.0f);

        if (g.coverState == COVER_ON_DISK && dist <= COVER_LOAD_RANGE) wanted.push_back(std::make_pair(dist, i));
        // Games of the other tabs keep their covers, so they are there at once when the tab is opened again
        else if (g.coverState == COVER_READY && slotOf[i] >= 0 && dist > COVER_KEEP_RANGE)
        {
            UnloadTexture(g.cover);
            g.cover = Texture2D{ 0 };
            g.coverState = COVER_ON_DISK;
        }
    }

    {
        std::lock_guard<std::mutex> lock(gDecodeMutex);
        if (wanted.empty() && gCoverJobs.empty()) return;

        // The selection moved on: covers that are far away now are not decoded, they would only hold up the others
        for (auto it = gCoverJobs.begin(); it != gCoverJobs.end();)
        {
            it->distance = distance[it->index];
            if (it->distance <= COVER_KEEP_RANGE) { ++it; continue; }
            app.games[it->index].coverState = COVER_ON_DISK;
            it = gCoverJobs.erase(it);
        }
        for (const std::pair<int, int>& w : wanted)
        {
            Game& g = app.games[w.second];
            g.coverState = COVER_DECODING;
            DecodeJob job{ gGamesGen, w.second, CoverPath(g.store, g.storeId) };
            job.distance = w.first;
            gCoverJobs.push_back(job);
        }
        std::stable_sort(gCoverJobs.begin(), gCoverJobs.end(), [](const DecodeJob& a, const DecodeJob& b) { return a.distance < b.distance; });
    }
    gDecodeCv.notify_all();
}
