// Worker threads of the library, see library_parts.h
#include "stores/library/library_parts.h"
#include "stores/library/art_colors.h"
#include "platform/platform.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <thread>

namespace fs = std::filesystem;

namespace library {

std::thread                                 gBgThread;      // Downloads background art
std::mutex                                  gBgMutex;
std::condition_variable                     gBgCv;
std::deque<std::pair<int, std::string>>     gBgJobs;        // (store, game id), newest at the back

std::mutex         gEventMutex;
std::vector<Event> gEvents;

std::atomic<bool>        gQuit{ false };
std::atomic<bool>        gWideTiles{ false };        // Covers are the 16:9 tile art (settings: Game tiles)
std::atomic<int>         gStoreGen[MAX_STORES];     // Changes when a store result becomes outdated
std::vector<std::thread> gJobs;                     // Sync threads (main thread only)

std::thread             gDecodeThread;              // Background art (big, slow)
std::thread             gCoverThreads[2];           // Covers, so they never wait for the background art
std::mutex              gDecodeMutex;
std::condition_variable gDecodeCv;
std::deque<DecodeJob>   gDecodeJobs;                // Background art
std::deque<DecodeJob>   gCoverJobs;                 // Covers, the closest to the selection first
int                     gGamesGen = 0;              // Changes when app.games is rebuilt

// A thread hands over its result here, LibraryPoll on the main thread takes it.
void PushEvent(Event&& e)
{
    std::lock_guard<std::mutex> lock(gEventMutex);
    gEvents.push_back(std::move(e));
}

// ------------------------------------------------------------------------------------
// Worker threads
// ------------------------------------------------------------------------------------

// Logs in / downloads the library, then downloads the missing covers
void SyncJob(int s, int gen, StoreAccount account, bool login)
{
    GameStore* store = GetStore(s);
    StoreLibraryResult res = store->FetchLibrary(account);
    bool wide = gWideTiles;         // Kind of covers this sync downloads

    // Covers that are not in the cache yet, most played games first
    std::vector<StoreGameInfo> order = res.games;
    std::sort(order.begin(), order.end(), [](const StoreGameInfo& a, const StoreGameInfo& b) { return a.playSeconds > b.playSeconds; });
    std::vector<std::string> ids;
    if (res.ok)
        for (const StoreGameInfo& g : order)
            if (!PathExists(CoverPath(s, g.id, wide)) && !PathExists(MissingPath(s, g.id, wide))) ids.push_back(g.id);

    Event e;
    e.type = Event::LIBRARY;
    e.store = s;
    e.gen = gen;
    e.login = login;
    e.account = account;
    e.result = std::move(res);
    PushEvent(std::move(e));

    if (ids.empty()) return;

    std::atomic<size_t> next{ 0 };
    auto worker = [&]()
        {
            std::vector<unsigned char> image;
            while (!gQuit && gStoreGen[s] == gen)
            {
                size_t i = next++;
                if (i >= ids.size()) break;

                image.clear();
                FetchResult r = wide ? store->FetchWideCover(ids[i], image) : store->FetchCover(ids[i], image);
                if (r == FETCH_OK)             WriteFileSafe(CoverPath(s, ids[i], wide), image);
                else if (r == FETCH_NOT_FOUND) WriteFileSafe(MissingPath(s, ids[i], wide), std::vector<unsigned char>());
                // FETCH_ERROR: nothing is written, the next sync tries again

                Event c;
                c.type = Event::COVER;
                c.store = s;
                c.gen = gen;
                c.gameId = ids[i];
                PushEvent(std::move(c));
            }
        };

    std::thread helpers[3];
    for (std::thread& t : helpers) t = std::thread(worker);
    worker();
    for (std::thread& t : helpers) t.join();
}

// Decodes the picture files of one queue to RGBA pixels (the GPU upload happens on the main thread)
void DecodeWorker(std::deque<DecodeJob>* jobs)
{
    for (;;)
    {
        DecodeJob job;
        {
            std::unique_lock<std::mutex> lock(gDecodeMutex);
            gDecodeCv.wait(lock, [jobs]() { return gQuit || !jobs->empty(); });
            if (gQuit) return;
            job = jobs->front();
            jobs->pop_front();
        }

        Event e;
        e.type = job.background ? Event::BG_DECODED : Event::DECODED;
        e.gen = job.gen;
        e.index = job.index;
        e.store = job.store;
        e.gameId = job.gameId;

        // Background art: use the ready-made 16:9 copy (QOI decodes many times faster
        // than the original JPG and needs no cropping)
        if (job.background && LoadPreparedBackground(BgPreparedPath(job.store, job.gameId), e.rgba, e.width, e.height))
        {
            e.artGrid = ComputeArtGrid(e.rgba, e.width, e.height);
            PushEvent(std::move(e));
            continue;
        }

        std::ifstream f(fs::u8path(job.path), std::ios::binary);
        std::vector<unsigned char> file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (!file.empty() && DecodeImageRGBA(file, e.rgba, e.width, e.height))
        {
            if (job.background)
            {
                CropTo16x9(e.rgba, e.width, e.height);
                SavePreparedBackground(BgPreparedPath(job.store, job.gameId), e.rgba, e.width, e.height);
                e.artGrid = ComputeArtGrid(e.rgba, e.width, e.height);
            }
            else
            {
                e.accentTop = ComputeAccent(e.rgba, e.width, 0, e.height / 2);
                e.accentBottom = ComputeAccent(e.rgba, e.width, e.height / 2, e.height);
                e.accentFocus = ComputeFocusColor(e.rgba, e.width, e.height);
            }
        }
        else e.width = e.height = 0;

        PushEvent(std::move(e));
    }
}

// Downloads background art, newest request first (the game the user stopped on)
void BackgroundWorker()
{
    for (;;)
    {
        std::pair<int, std::string> job;
        {
            std::unique_lock<std::mutex> lock(gBgMutex);
            gBgCv.wait(lock, []() { return gQuit || !gBgJobs.empty(); });
            if (gQuit) return;
            job = gBgJobs.back();
            gBgJobs.pop_back();
        }

        std::vector<unsigned char> image;
        FetchResult r = GetStore(job.first)->FetchBackground(job.second, image);
        if (r == FETCH_OK)             WriteFileSafe(BgPath(job.first, job.second), image);
        else if (r == FETCH_NOT_FOUND) WriteFileSafe(BgMissingPath(job.first, job.second), std::vector<unsigned char>());

        Event e;
        e.type = Event::BG_FILE;
        e.store = job.first;
        e.gameId = job.second;
        PushEvent(std::move(e));
    }
}

// Starts a thread that reads the games of a store. "gen" is the number of the request: older answers are
// ignored.
void StartSync(App& app, int s, const StoreAccount& account, bool login)
{
    int gen = ++gStoreGen[s];
    app.stores[s].syncing = true;
    gJobs.emplace_back(SyncJob, s, gen, account, login);
}

// Starts the threads for the covers and backgrounds.
void StartWorkers()
{
    gQuit = false;
    gDecodeThread = std::thread(DecodeWorker, &gDecodeJobs);
    for (std::thread& t : gCoverThreads) t = std::thread(DecodeWorker, &gCoverJobs);
    gBgThread = std::thread(BackgroundWorker);
}

// Tells the threads to end and waits for them.
void StopWorkers()
{
    gQuit = true;
    for (int s = 0; s < MAX_STORES; s++) gStoreGen[s]++;
    gDecodeCv.notify_all();
    gBgCv.notify_all();
    if (gDecodeThread.joinable()) gDecodeThread.join();
    for (std::thread& t : gCoverThreads) if (t.joinable()) t.join();
    if (gBgThread.joinable()) gBgThread.join();
    for (std::thread& t : gJobs) if (t.joinable()) t.join();
    gJobs.clear();
}

} // namespace library
