#pragma once

// ------------------------------------------------------------------------------------
// Shared by the files that make up library.h, not for the rest of the launcher:
//   library.cpp             profiles, list of the games, results of the threads, covers near the selection
//   library_files.cpp       names of the cached files, store login + library of a profile
//   library_workers.cpp     threads: sync, downloads, decoding of pictures
//   library_backdrop.cpp    background art of the selected game and its cross-fade
//   library_info.cpp        portrait cover for the details, short description
//   art_colors.cpp          colors taken from the pictures
// ------------------------------------------------------------------------------------

#include "stores/library/library.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace library {

// ------------------------------------------------------------------------------------
// Messages from the worker threads to the main thread
// ------------------------------------------------------------------------------------
struct Event
{
    enum Type { LIBRARY, COVER, DECODED, BG_FILE, BG_DECODED } type = LIBRARY;

    int store = 0;
    int gen = 0;                    // Store generation (LIBRARY, COVER) or games generation (DECODED)

    // LIBRARY
    bool               login = false;
    StoreAccount       account;
    StoreLibraryResult result;

    // COVER, BG_FILE, BG_DECODED
    std::string gameId;

    // DECODED
    int                        index = -1;
    std::vector<unsigned char> rgba;
    int                        width = 0, height = 0;
    Color                      accentTop = { 0 }, accentBottom = { 0 }, accentFocus = { 0 };
    std::vector<Color>         artGrid;     // BG_DECODED: ComputeArtGrid
};

struct DecodeJob
{
    int         gen;
    int         index;
    std::string path;
    bool        background = false;     // Background art (key = store:id) instead of a cover
    int         store = 0;
    std::string gameId;
    int         distance = 0;           // Covers: tiles from the selection, the closest one is decoded first
};

// ----- library_files.cpp -----
extern std::string gCoversDir;    // Folder of the image cache: "<folder of the .exe>/cache/covers" (set in LibraryInit)

// Files of a game in the cache. "Missing" = empty file: the store has no such picture, it is not asked again.
// Without "wide": the kind of covers used now (gWideTiles)
std::string CoverPath(int store, const std::string& id, bool wide);
std::string CoverPath(int store, const std::string& id);
std::string MissingPath(int store, const std::string& id, bool wide);
std::string MissingPath(int store, const std::string& id);
std::string BgPath(int store, const std::string& id);
std::string BgMissingPath(int store, const std::string& id);
std::string BgPreparedPath(int store, const std::string& id);
std::string BgKey(int store, const std::string& id);            // "store:id"

bool LoadPreparedBackground(const std::string& path, std::vector<unsigned char>& rgba, int& w, int& h);
void SavePreparedBackground(const std::string& path, std::vector<unsigned char>& rgba, int w, int h);
bool PathExists(const std::string& path);
void WriteFileSafe(const std::string& path, const std::vector<unsigned char>& data);    // Never leaves a half-written file

std::string StoreFilePath(const App& app, int store);           // Login + library of the active profile
void LoadStoreFile(App& app, int store);
void SaveStoreFile(const App& app, int store);

// ----- library_workers.cpp -----
extern std::mutex gBgMutex;
extern std::condition_variable gBgCv;
extern std::deque<std::pair<int, std::string>> gBgJobs;    // (store, game id), newest at the back
extern std::mutex gEventMutex;
extern std::vector<Event> gEvents;
extern std::atomic<bool> gQuit;
extern std::atomic<bool> gWideTiles;    // Covers are the 16:9 tile art (settings: Game tiles)
extern std::atomic<int> gStoreGen[MAX_STORES];    // Changes when a store result becomes outdated
extern std::mutex gDecodeMutex;
extern std::condition_variable gDecodeCv;
extern std::deque<DecodeJob> gDecodeJobs;    // Background art
extern std::deque<DecodeJob> gCoverJobs;    // Covers, the closest to the selection first
extern int gGamesGen;    // Changes when app.games is rebuilt

void StartWorkers();
void StopWorkers();                 // Waits for all of them
void StartSync(App& app, int store, const StoreAccount& account, bool login);

// ----- library.cpp -----
Game MakeStoreGame(int store, const StoreGameInfo& info);

// ----- library_backdrop.cpp -----
void BackdropDownloaded(const Event& e);
void BackdropDecoded(Event& e);
void UnloadBackdrops();

// ----- library_info.cpp -----
void CloseGameInfo();               // Waits for the downloads, unloads the portrait cover

} // namespace library
