#include "stores/shots.h"
#include "stores/pc_check.h"
#include "stores/store.h"
#include "core/config.h"
#include "platform/platform.h"

#include "raylib.h"

#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace {

typedef std::vector<std::pair<std::string, std::string>> Links;    // Small, full picture

struct Picture          // Decoded by the worker, turned into a texture on the main thread
{
    int  gen = 0, index = 0;
    bool full = false;
    int  w = 0, h = 0;
    std::vector<unsigned char> rgba;
};

// --- Shared with the worker (gMutex) ---
std::mutex              gMutex;
std::condition_variable gWake;
bool                    gQuit = false;
int                     gGen = 0;               // +1 with every game: results of older ones are dropped
int                     gStore = -1;            // Wanted game, -1 = none
std::string             gId, gTitle;
bool                    gInstalled = false;
int                     gWantFull = -1;
int                     gCount = 0;             // Links found for the current game
SteamInfo             gInfo;                 // Empty = none, or not known yet
bool                    gInfoKnown = false;    // Steam (or the cache) answered, also when it has nothing
GameTexts               gTexts;                // Loaded when one of their pages opens
bool                    gWantTexts = false;
std::vector<Picture>    gDone;

// --- Main thread only ---
std::thread gThread;
std::string gDir, gKey;
Texture2D   gThumbs[SHOTS_MAX] = { 0 };
Texture2D   gFull = { 0 };
int         gFullIndex = -1, gFullAsked = -1;

// Reads a whole file, false = it is not there.
bool ReadAll(const std::string& path, std::vector<unsigned char>& data)
{
    std::ifstream f(fs::u8path(path), std::ios::binary);
    if (!f) return false;
    data.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

// Writes a whole file, under another name first so that there is never half of it.
void WriteAll(const std::string& path, const std::vector<unsigned char>& data)
{
    std::string tmp = path + ".tmp";                // Only one worker writes here
    {
        std::ofstream f(fs::u8path(tmp), std::ios::binary);
        if (!f) return;
        if (!data.empty()) f.write((const char*)data.data(), (std::streamsize)data.size());
    }
    std::error_code ec;
    fs::rename(fs::u8path(tmp), fs::u8path(path), ec);
    if (ec) fs::remove(fs::u8path(tmp), ec);
}

// Links of the game: from the cache file ("small TAB full" per line, "none" = has none, empty = an older, worse search: asked again) or from Steam
Links LoadLinks(const std::string& base, int store, const std::string& id, const std::string& title)
{
    Links links;
    std::vector<unsigned char> data;
    if (ReadAll(base + "list", data) && data.size() > 1)
    {
        std::string text(data.begin(), data.end());
        for (size_t pos = 0; pos < text.size(); )
        {
            size_t end = text.find('\n', pos), tab = text.find('\t', pos);
            if (end == std::string::npos) end = text.size();
            if (tab != std::string::npos && tab < end) links.push_back({ text.substr(pos, tab - pos), text.substr(tab + 1, end - tab - 1) });
            pos = end + 1;
        }
    }
    else
    {
        std::string app;
        FetchResult r = SteamFindGame(GetStore(store), id, title, app);
        if (r == FETCH_OK) r = SteamScreenshots(app, links);
        if (r == FETCH_ERROR) return Links();       // Offline: asked again when the details open the next time
        std::string text;
        for (const auto& l : links) text += l.first + "\t" + l.second + "\n";
        if (text.empty()) text = "none";
        WriteAll(base + "list", std::vector<unsigned char>(text.begin(), text.end()));
    }
    if (links.size() > SHOTS_MAX) links.resize(SHOTS_MAX);
    return links;
}

// Reviews, year, makers and tags: the cache file (separated by TABs: label, percent, count, year, developer,
// publisher, app id, then the tags; "none" = none, empty = an older search) is asked for again after a week, because the numbers change. Offline: the old one stays
SteamInfo LoadInfo(const std::string& base, int store, const std::string& id, const std::string& title)
{
    SteamInfo info;
    const std::string path = base + "about2";
    std::vector<unsigned char> data;
    bool cached = ReadAll(path, data) && data.size() > 1;
    if (cached)
    {
        std::string text(data.begin(), data.end());
        std::vector<std::string> parts;
        for (size_t pos = 0; pos <= text.size() && !text.empty(); )
        {
            size_t end = text.find('\t', pos);
            if (end == std::string::npos) end = text.size();
            parts.push_back(text.substr(pos, end - pos));
            pos = end + 1;
        }
        if (parts.size() >= 7)
        {
            info.label = parts[0];
            info.percent = atoi(parts[1].c_str());
            info.count = atoi(parts[2].c_str());
            info.year = atoi(parts[3].c_str());
            info.developer = parts[4];
            info.publisher = parts[5];
            info.appId = parts[6];
            info.tags.assign(parts.begin() + 7, parts.end());
        }
        std::error_code ec;
        auto written = fs::last_write_time(fs::u8path(path), ec);
        if (!ec && fs::file_time_type::clock::now() - written < std::chrono::hours(24 * 7)) return info;
    }

    SteamInfo fresh;
    std::string app;
    FetchResult r = SteamFindGame(GetStore(store), id, title, app);
    if (r == FETCH_OK) r = SteamGameInfo(app, fresh);
    if (r == FETCH_ERROR) return info;
    if (r == FETCH_NOT_FOUND) fresh = SteamInfo();
    std::string text;
    if (r == FETCH_OK) text = fresh.label + "\t" + std::to_string(fresh.percent) + "\t" + std::to_string(fresh.count) + "\t" +
        std::to_string(fresh.year) + "\t" + fresh.developer + "\t" + fresh.publisher + "\t" + fresh.appId;
    for (const std::string& tag : fresh.tags) text += "\t" + tag;
    if (text.empty()) text = "none";
    WriteAll(path, std::vector<unsigned char>(text.begin(), text.end()));
    return fresh;
}

// Cuts a text into parts at every "sep".
std::vector<std::string> Split(const std::string& s, char sep)
{
    std::vector<std::string> parts;
    for (size_t pos = 0; pos <= s.size(); )
    {
        size_t end = s.find(sep, pos);
        if (end == std::string::npos) end = s.size();
        parts.push_back(s.substr(pos, end - pos));
        pos = end + 1;
    }
    return parts;
}

// Cached text file, "fresh" = younger than a week
bool ReadText(const std::string& path, std::string& text, bool& fresh)
{
    std::vector<unsigned char> data;
    if (!ReadAll(path, data)) return false;
    text.assign(data.begin(), data.end());
    std::error_code ec;
    auto written = fs::last_write_time(fs::u8path(path), ec);
    fresh = !ec && fs::file_time_type::clock::now() - written < std::chrono::hours(24 * 7);
    return true;
}

// Requirements and player reviews: one line each in the cache files, asked for again after a week
GameTexts LoadTexts(const std::string& base, const std::string& appId, bool installed)
{
    GameTexts t;
    t.state = TEXTS_READY;
    if (appId.empty()) return t;                    // Not on Steam
    bool        fresh = false;
    std::string text;

    bool cached = ReadText(base + "hardware", text, fresh);
    if (!cached || !fresh)
    {
        std::vector<GameRequirement> rows;
        FetchResult r = SteamRequirements(appId, rows);
        if (r != FETCH_ERROR)
        {
            text.clear();
            for (const GameRequirement& q : rows) text += q.label + "\t" + q.minimum + "\t" + q.recommended + "\n";
            WriteAll(base + "hardware", std::vector<unsigned char>(text.begin(), text.end()));
        }
        else if (!cached) t.requirementsFailed = true;
    }
    for (const std::string& line : Split(text, '\n'))
    {
        std::vector<std::string> p = Split(line, '\t');
        if (p.size() == 3) t.requirements.push_back(GameRequirement{ p[0], p[1], p[2] });
    }
    if (!t.requirements.empty()) CheckRequirements(t.requirements, GetPcSpecs(), installed);

    text.clear();
    fresh = false;
    cached = ReadText(base + "players", text, fresh);
    if (!cached || !fresh)
    {
        std::vector<PlayerReview> list;
        FetchResult r = SteamPlayerReviews(appId, list);
        if (r != FETCH_ERROR)
        {
            text.clear();
            for (const PlayerReview& p : list)
                text += std::string(p.positive ? "1" : "0") + "\t" + std::to_string(p.minutes) + "\t" + std::to_string(p.helpful) +
                    "\t" + p.date + "\t" + p.text + "\n";
            WriteAll(base + "players", std::vector<unsigned char>(text.begin(), text.end()));
        }
        else if (!cached) t.reviewsFailed = true;
    }
    for (const std::string& line : Split(text, '\n'))
    {
        std::vector<std::string> p = Split(line, '\t');
        if (p.size() != 5) continue;
        PlayerReview v;
        v.positive = p[0] == "1";
        v.minutes = atoi(p[1].c_str());
        v.helpful = atoi(p[2].c_str());
        v.date = p[3];
        v.text = p[4];
        t.reviews.push_back(v);
    }
    return t;
}

// One picture from the cache or the internet, decoded
bool LoadPicture(const std::string& base, const Links& links, Picture& pic)
{
    std::string path = base + std::to_string(pic.index) + (pic.full ? ".full.img" : ".img");
    std::vector<unsigned char> file;
    if (ReadAll(path, file) && DecodeImageRGBA(file, pic.rgba, pic.w, pic.h)) return true;

    int status = 0;
    const auto& l = links[pic.index];
    if (!HttpGet(pic.full ? l.second : l.first, file, status)) return false;
    if (status == 404 || status == 403)             // Old links: the list is loaded again the next time
    {
        std::error_code ec;
        fs::remove(fs::u8path(base + "list"), ec);
    }
    if (status != 200 || !DecodeImageRGBA(file, pic.rgba, pic.w, pic.h)) return false;
    WriteAll(path, file);
    return true;
}

// The thread behind this file: finds the game on Steam and downloads its pictures and texts. It sleeps until it
// gets something to do.
void Worker(std::string dir)
{
    int         gen = 0, nextThumb = 0;
    std::string base, appId;
    Links       links;
    std::unique_lock<std::mutex> lock(gMutex);
    for (;;)
    {
        gWake.wait(lock, [&]() { return gQuit || gen != gGen || nextThumb < (int)links.size() || gWantFull >= 0 || gWantTexts; });
        if (gQuit) return;

        if (gen != gGen)                            // Another game: its links first
        {
            gen = gGen;
            nextThumb = 0;
            links.clear();
            if (gStore < 0) { gWantFull = -1; gWantTexts = false; continue; }
            int         store = gStore;
            std::string id = gId, title = gTitle;
            base = dir + "/" + GetStore(store)->Id() + "_" + id + ".shot_";
            lock.unlock();
            SteamInfo info = LoadInfo(base, store, id, title);      // Text first, then the pictures
            lock.lock();
            if (gen != gGen) continue;
            gInfo = info;
            gInfoKnown = true;
            appId = strcmp(GetStore(store)->Id(), "steam") == 0 ? id : info.appId;
            lock.unlock();
            Links found = LoadLinks(base, store, id, title);
            lock.lock();
            if (gen == gGen) { links = found; gCount = (int)links.size(); }
            continue;
        }

        if (gWantTexts)
        {
            gWantTexts = false;
            bool installed = gInstalled;
            lock.unlock();
            GameTexts texts = LoadTexts(base, appId, installed);
            lock.lock();
            if (gen == gGen) gTexts = texts;
            continue;
        }

        // The full picture the player waits for goes before the small ones
        Picture pic;
        pic.gen = gen;
        pic.full = gWantFull >= 0;
        pic.index = pic.full ? gWantFull : nextThumb++;
        gWantFull = -1;
        if (pic.index >= (int)links.size()) continue;
        lock.unlock();
        bool ok = LoadPicture(base, links, pic);
        lock.lock();
        if (ok && gen == gGen) gDone.push_back(std::move(pic));
    }
}

// Frees the pictures from the graphics memory.
void FreeTextures(void)
{
    for (Texture2D& t : gThumbs) { if (t.id != 0) UnloadTexture(t); t = Texture2D{ 0 }; }
    if (gFull.id != 0) UnloadTexture(gFull);
    gFull = Texture2D{ 0 };
    gFullIndex = gFullAsked = -1;
}

// Gives the thread another game. Results for the one before are thrown away.
void Request(int store, const std::string& id, const std::string& title, bool installed)
{
    {
        std::lock_guard<std::mutex> lock(gMutex);
        gGen++;
        gStore = store;
        gId = id;
        gTitle = title;
        gInstalled = installed;
        gWantFull = -1;
        gCount = 0;
        gInfo = SteamInfo();
        gInfoKnown = store < 0;             // Demo games have nothing to wait for
        gTexts = GameTexts();
        gWantTexts = false;
        gDone.clear();
    }
    gWake.notify_one();
    FreeTextures();
}

} // namespace

// Game of the open details, every frame. true = it is another one than before.
bool ShotsSelect(const Game& g)
{
    std::string key = g.store < 0 ? "demo" : std::to_string(g.store) + ":" + g.storeId;
    bool        changed = key != gKey;
    if (changed)
    {
        gKey = key;
        if (!gThread.joinable())
        {
            gDir = std::string(GetApplicationDirectory()) + COVERS_DIR;
            gThread = std::thread(Worker, gDir);
        }
        Request(g.store, g.storeId, g.title, g.installed);
    }

    // Finished pictures become textures
    std::vector<Picture> done;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        done.swap(gDone);
    }
    for (Picture& p : done)
    {
        Texture2D& t = p.full ? gFull : gThumbs[p.index];
        if (t.id != 0) UnloadTexture(t);
        Image img = { p.rgba.data(), p.w, p.h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        t = LoadTextureFromImage(img);
        GenTextureMipmaps(&t);
        SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
        if (p.full) gFullIndex = p.index;
    }
    return changed;
}

// After the details are closed: frees the pictures and stops the downloads.
void ShotsClear(void)
{
    if (gKey.empty()) return;
    gKey.clear();
    Request(-1, "", "", false);
}

// Ends the thread, before CloseWindow.
void ShotsShutdown(void)
{
    {
        std::lock_guard<std::mutex> lock(gMutex);
        gQuit = true;
    }
    gWake.notify_all();
    if (gThread.joinable()) gThread.join();
    FreeTextures();
}

// How many pictures the game has, 0 also when it is not known yet.
int ShotsCount(void)
{
    std::lock_guard<std::mutex> lock(gMutex);
    return gCount;
}

// Reviews, makers and tags of the game. false = none or not known yet.
bool ShotsInfo(SteamInfo& info)
{
    std::lock_guard<std::mutex> lock(gMutex);
    info = gInfo;
    return !gInfo.Empty();
}

// Has the answer come already, even when there is nothing in it?
bool ShotsInfoKnown(void)
{
    std::lock_guard<std::mutex> lock(gMutex);
    return gInfoKnown;
}

// Requirements and reviews of players. The first call starts the download, ask again until it is TEXTS_READY.
TextsState ShotsTexts(GameTexts& texts)
{
    TextsState state;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        if (gTexts.state == TEXTS_READY) { texts = gTexts; return TEXTS_READY; }
        if (gTexts.state == TEXTS_LOADING) return TEXTS_LOADING;
        state = gTexts.state = TEXTS_LOADING;
        gWantTexts = true;
    }
    gWake.notify_one();
    return state;
}

// Small picture number "index", false = still loading.
bool ShotThumb(int index, Texture2D& tex)
{
    if (index < 0 || index >= SHOTS_MAX || gThumbs[index].id == 0) return false;
    tex = gThumbs[index];
    return true;
}

// Asks for the picture in full size. Only one is kept at a time.
void ShotWantFull(int index)
{
    if (index == gFullIndex || index == gFullAsked) return;
    gFullAsked = index;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        gWantFull = index;
    }
    gWake.notify_one();
}

// Picture in full size, false = not here yet, draw the small one.
bool ShotFull(int index, Texture2D& tex)
{
    if (index != gFullIndex || gFull.id == 0) return false;
    tex = gFull;
    return true;
}
