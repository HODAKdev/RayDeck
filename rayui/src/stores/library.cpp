#include "stores/library.h"
#include "platform/platform.h"
#include "screens/screens.h"
#include "ui/ui.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <ctype.h>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <functional>
#include <math.h>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <set>
#include <thread>
#include <time.h>

namespace fs = std::filesystem;

namespace {

// Folder of the image cache: "<folder of the .exe>/cache/covers" (set in LibraryInit)
std::string gCoversDir = COVERS_DIR;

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

// Main color of rows y0..y1 of an RGBA image. Vivid pixels count much more than grey
// ones, so a mostly dark cover with a red logo gives red, not muddy brown.
Color ComputeAccent(const std::vector<unsigned char>& rgba, int w, int y0, int y1)
{
    double r = 0, g = 0, b = 0, total = 0;
    for (int y = y0; y < y1; y += 3)
    {
        const unsigned char* row = rgba.data() + (size_t)y * w * 4;
        for (int x = 0; x < w; x += 3)
        {
            const unsigned char* p = row + x * 4;
            int    mx = std::max(p[0], std::max(p[1], p[2]));
            int    mn = std::min(p[0], std::min(p[1], p[2]));
            double v = mx / 255.0;
            double s = (mx > 0) ? (double)(mx - mn) / mx : 0.0;
            double weight = 0.03 + s * s * v;      // Small base weight: grey covers stay grey
            r += p[0] * weight;
            g += p[1] * weight;
            b += p[2] * weight;
            total += weight;
        }
    }
    if (total <= 0.0) return Color{ 40, 40, 40, 255 };
    return Color{ (unsigned char)(r / total), (unsigned char)(g / total), (unsigned char)(b / total), 255 };
}

// Color of the focus ring: the hue that stands out most in the picture (not an average of all of them, that
// would be muddy), made bright enough to be seen on a dark background. White when the picture is almost grey.
Color ComputeFocusColor(const std::vector<unsigned char>& rgba, int w, int h)
{
    const int BINS = 24;                            // 15 degrees each
    double weight[BINS] = { 0 }, r[BINS] = { 0 }, g[BINS] = { 0 }, b[BINS] = { 0 };
    double total = 0, samples = 0;
    for (int y = 0; y < h; y += 3)
    {
        const unsigned char* row = rgba.data() + (size_t)y * w * 4;
        for (int x = 0; x < w; x += 3)
        {
            const unsigned char* p = row + x * 4;
            samples += 1.0;
            int mx = std::max(p[0], std::max(p[1], p[2])), mn = std::min(p[0], std::min(p[1], p[2]));
            if (mx - mn < 40) continue;             // Grey, or too dark to have a color
            double c = (mx - mn) / 255.0, k = c * c;
            int    bin = (int)(ColorToHSV(Color{ p[0], p[1], p[2], 255 }).x / 360.0f * BINS) % BINS;
            weight[bin] += k;
            r[bin] += p[0] * k;
            g[bin] += p[1] * k;
            b[bin] += p[2] * k;
            total += k;
        }
    }
    if (samples <= 0.0 || total / samples < 0.004) return WHITE;

    // The strongest hue together with its neighbors
    int    best = 0;
    double bestSum = -1.0;
    for (int i = 0; i < BINS; i++)
    {
        double sum = weight[(i + BINS - 1) % BINS] + weight[i] + weight[(i + 1) % BINS];
        if (sum > bestSum) { bestSum = sum; best = i; }
    }
    double cr = 0, cg = 0, cb = 0;
    for (int k = -1; k <= 1; k++)
    {
        int i = (best + k + BINS) % BINS;
        cr += r[i]; cg += g[i]; cb += b[i];
    }
    return BrightColor(Color{ (unsigned char)(cr / bestSum), (unsigned char)(cg / bestSum), (unsigned char)(cb / bestSum), 255 });
}

// The background art as a grid of average colors, one per 40 x 40 px of the 1280 x 720 screen
const int ART_GRID = 40, ART_GRID_W = SCREEN_W / ART_GRID, ART_GRID_H = SCREEN_H / ART_GRID;
std::vector<Color> ComputeArtGrid(const std::vector<unsigned char>& rgba, int w, int h)
{
    std::vector<Color> grid(ART_GRID_W * ART_GRID_H, BLACK);
    for (int cy = 0; cy < ART_GRID_H; cy++)
        for (int cx = 0; cx < ART_GRID_W; cx++)
        {
            unsigned int r = 0, g = 0, b = 0, count = 0;
            for (int y = cy * h / ART_GRID_H; y < (cy + 1) * h / ART_GRID_H; y += 4)
                for (int x = cx * w / ART_GRID_W; x < (cx + 1) * w / ART_GRID_W; x += 4)
                {
                    const unsigned char* p = rgba.data() + ((size_t)y * w + x) * 4;
                    r += p[0]; g += p[1]; b += p[2];
                    count++;
                }
            if (count > 0) grid[cy * ART_GRID_W + cx] = Color{ (unsigned char)(r / count), (unsigned char)(g / count), (unsigned char)(b / count), 255 };
        }
    return grid;
}

// Color in CIELAB, where distances are as big as the eye sees them: x = lightness 0..100, y / z = green-red / blue-yellow
Vector3 ToLab(Color c, float light = 1.0f)
{
    auto lin = [light](unsigned char v) { float f = v * light / 255.0f; return f <= 0.04045f ? f / 12.92f : powf((f + 0.055f) / 1.055f, 2.4f); };
    auto curve = [](float t) { return t > 0.008856f ? cbrtf(t) : 7.787f * t + 16.0f / 116.0f; };
    const float r = lin(c.r), g = lin(c.g), b = lin(c.b);
    const float x = curve((0.4124f * r + 0.3576f * g + 0.1805f * b) / 0.9505f);
    const float y = curve(0.2126f * r + 0.7152f * g + 0.0722f * b);
    const float z = curve((0.0193f * r + 0.1192f * g + 0.9505f * b) / 1.089f);
    return Vector3{ 116.0f * y - 16.0f, 500.0f * (x - y), 200.0f * (y - z) };
}

// Cuts the middle 16:9 part out of an image and scales it down to at most 1920x1080
// (bilinear), so every background fills the screen the same way.
void CropTo16x9(std::vector<unsigned char>& rgba, int& w, int& h)
{
    float cx = 0, cy = 0, cw = (float)w, ch = (float)h;
    if ((float)w / h > 16.0f / 9.0f) { cw = h * 16.0f / 9.0f; cx = (w - cw) / 2.0f; }
    else                             { ch = w * 9.0f / 16.0f; cy = (h - ch) / 2.0f; }

    int ow = (int)fminf(cw, 1920.0f);
    int oh = ow * 9 / 16;
    std::vector<unsigned char> out((size_t)ow * oh * 4);

    for (int y = 0; y < oh; y++)
    {
        float sy = cy + (y + 0.5f) * ch / oh - 0.5f;
        int   y0 = std::max(0, std::min(h - 1, (int)sy)), y1 = std::min(h - 1, y0 + 1);
        float fy = fminf(fmaxf(sy - y0, 0.0f), 1.0f);
        for (int x = 0; x < ow; x++)
        {
            float sx = cx + (x + 0.5f) * cw / ow - 0.5f;
            int   x0 = std::max(0, std::min(w - 1, (int)sx)), x1 = std::min(w - 1, x0 + 1);
            float fx = fminf(fmaxf(sx - x0, 0.0f), 1.0f);

            const unsigned char* a = &rgba[((size_t)y0 * w + x0) * 4];
            const unsigned char* b = &rgba[((size_t)y0 * w + x1) * 4];
            const unsigned char* c = &rgba[((size_t)y1 * w + x0) * 4];
            const unsigned char* d = &rgba[((size_t)y1 * w + x1) * 4];
            unsigned char*       o = &out[((size_t)y * ow + x) * 4];
            for (int k = 0; k < 4; k++)
            {
                float top = a[k] + (b[k] - a[k]) * fx;
                float bottom = c[k] + (d[k] - c[k]) * fx;
                o[k] = (unsigned char)(top + (bottom - top) * fy + 0.5f);
            }
        }
    }

    rgba.swap(out);
    w = ow;
    h = oh;
}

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

// ------------------------------------------------------------------------------------
// Background art of the selected game (main thread data)
// ------------------------------------------------------------------------------------
enum BackdropState { BG_NONE, BG_DOWNLOADING, BG_ON_DISK, BG_DECODING, BG_READY, BG_MISSING };

struct Backdrop
{
    int           store = 0;
    std::string   id;
    BackdropState state = BG_NONE;
    Texture2D     tex = { 0 };
    float         alpha = 0.0f;         // Cross-fade: 0 = invisible, 1 = fully shown
    double        lastUsed = 0.0;
    std::vector<Color> grid;            // ComputeArtGrid, kept when the texture is unloaded
};

// Darkness over the art: everywhere, and how much more it gets from the middle to the bottom of the screen
const float ART_DIM = 0.40f, ART_DIM_BOTTOM = 0.70f;

std::map<std::string, Backdrop> gBackdrops;     // Key: "store:id"
std::string                     gBgTarget;      // Backdrop that should be shown ("" = colors)
double                          gBgTargetSince = 0.0;

// Cross-fade state (see LibraryUpdateBackdrop)
const int       BG_RT_W = 1920, BG_RT_H = 1080;    // Snapshot resolution (sharp also in fullscreen)
bool            gRTReady = false;
RenderTexture2D gSnapRT, gSpareRT, gLayerRT;
float           gSnapAlpha = 0.0f;      // Frozen previous picture
std::string     gLayerKey;              // Art fading in ("" = colors only)
bool            gLayerDrawn = false;    // gLayerRT holds the art of gLayerKey
float           gLayerAlpha = 0.0f;

// Camera that maps the virtual 1280x720 screen onto a snapshot texture
Camera2D RtCamera()
{
    Camera2D cam = { 0 };
    cam.zoom = (float)BG_RT_W / SCREEN_W;
    return cam;
}

void DrawRenderTexture(const RenderTexture2D& rt, float alpha)
{
    if (alpha <= 0.0f) return;
    // Render textures are stored upside down: negative source height flips them
    DrawTexturePro(rt.texture, Rectangle{ 0, 0, (float)rt.texture.width, -(float)rt.texture.height },
        Rectangle{ 0, 0, (float)SCREEN_W, (float)SCREEN_H }, Vector2{ 0, 0 }, 0.0f, Fade(WHITE, alpha));
}

// Sets the alpha of the whole render texture back to fully opaque. Drawing semi-transparent
// things into it (the dark overlay, a half-faded image) lowers its alpha channel, and then the
// texture itself would be see-through when drawn - the old picture would shine through it
// and disappear with a jump at the end of the fade. Additive black changes no color, only alpha.
void SealAlpha()
{
    BeginBlendMode(BLEND_ADDITIVE);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, BLACK);
    EndBlendMode();
}

// How much the art hides the color gradient (0..1)
float ArtCover()
{
    if (!gRTReady) return 0.0f;
    return 1.0f - (1.0f - gSnapAlpha) * (1.0f - (gLayerDrawn ? gLayerAlpha : 0.0f));
}

// The art part of the background (drawn over the color gradient)
void DrawArtLayers(float alpha = 1.0f)
{
    if (!gRTReady) return;
    DrawRenderTexture(gSnapRT, gSnapAlpha * alpha);
    if (gLayerDrawn) DrawRenderTexture(gLayerRT, gLayerAlpha * alpha);
}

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

void PushEvent(Event&& e)
{
    std::lock_guard<std::mutex> lock(gEventMutex);
    gEvents.push_back(std::move(e));
}

// ------------------------------------------------------------------------------------
// Files
// ------------------------------------------------------------------------------------
// Cover files: portrait ("steam_123.img") or the 16:9 tile art ("steam_123.wide.img"), both stay cached
std::string CoverPath(int store, const std::string& id, bool wide)
{
    return gCoversDir + "/" + GetStore(store)->Id() + "_" + id + (wide ? ".wide.img" : ".img");
}
std::string CoverPath(int store, const std::string& id) { return CoverPath(store, id, gWideTiles); }

std::string MissingPath(int store, const std::string& id, bool wide)
{
    return gCoversDir + "/" + GetStore(store)->Id() + "_" + id + (wide ? ".wide.none" : ".none");
}
std::string MissingPath(int store, const std::string& id) { return MissingPath(store, id, gWideTiles); }

std::string BgPath(int store, const std::string& id)
{
    return gCoversDir + "/" + GetStore(store)->Id() + "_" + id + ".bg";
}

std::string BgMissingPath(int store, const std::string& id)
{
    return gCoversDir + "/" + GetStore(store)->Id() + "_" + id + ".bgnone";
}

bool PathExists(const std::string& path);

// Background art already cropped to 16:9 and scaled, stored as QOI (fast to load)
std::string BgPreparedPath(int store, const std::string& id)
{
    return gCoversDir + "/" + GetStore(store)->Id() + "_" + id + ".bg.qoi";
}

bool LoadPreparedBackground(const std::string& path, std::vector<unsigned char>& rgba, int& w, int& h)
{
    if (!PathExists(path)) return false;

    Image img = LoadImage(path.c_str());
    if (img.data == NULL) return false;
    if (img.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);

    w = img.width;
    h = img.height;
    rgba.assign((unsigned char*)img.data, (unsigned char*)img.data + (size_t)w * h * 4);
    UnloadImage(img);
    return w > 0 && h > 0;
}

void SavePreparedBackground(const std::string& path, std::vector<unsigned char>& rgba, int w, int h)
{
    // Written under a temporary name, so a half-written file is never loaded
    std::string tmp = path + ".tmp.qoi";
    Image img = { rgba.data(), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    if (ExportImage(img, tmp.c_str()))
    {
        std::error_code ec;
        fs::rename(fs::u8path(tmp), fs::u8path(path), ec);
        if (ec) fs::remove(fs::u8path(tmp), ec);
    }
}

std::string BgKey(int store, const std::string& id)
{
    return std::to_string(store) + ":" + id;
}

bool PathExists(const std::string& path)
{
    std::error_code ec;
    return fs::exists(fs::u8path(path), ec);
}

void WriteFileSafe(const std::string& path, const std::vector<unsigned char>& data)
{
    std::string tmp = path + ".tmp" + std::to_string(std::hash<std::thread::id>()(std::this_thread::get_id()));
    {
        std::ofstream f(fs::u8path(tmp), std::ios::binary);
        if (!f) return;
        if (!data.empty()) f.write((const char*)data.data(), (std::streamsize)data.size());
    }
    std::error_code ec;
    fs::rename(fs::u8path(tmp), fs::u8path(path), ec);
    if (ec) fs::remove(fs::u8path(tmp), ec);
}

// Per profile file name: hash of the lower-case profile name
std::string StoreFilePath(const App& app, int store)
{
    unsigned int h = 2166136261u;
    for (const char* c = app.profiles[app.activeProfile].name; *c; c++)
    {
        h ^= (unsigned char)tolower((unsigned char)*c);
        h *= 16777619u;
    }
    char key[16];
    snprintf(key, sizeof(key), "%08x", h);
    return std::string(STORES_DIR) + "/" + key + "_" + GetStore(store)->Id() + ".cfg";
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

void StartSync(App& app, int s, const StoreAccount& account, bool login)
{
    int gen = ++gStoreGen[s];
    app.stores[s].syncing = true;
    gJobs.emplace_back(SyncJob, s, gen, account, login);
}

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

    if (info.lastPlayed > 0)
    {
        static const char* months[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
        time_t t = (time_t)info.lastPlayed;
        struct tm tmv;
#ifdef _MSC_VER
        localtime_s(&tmv, &t);
#else
        tmv = *localtime(&t);
#endif
        snprintf(g.description, sizeof(g.description), "%s  -  Last played %d %s %d",
            info.installed ? "Installed" : "Not installed", tmv.tm_mday, months[tmv.tm_mon], tmv.tm_year + 1900);
    }
    else snprintf(g.description, sizeof(g.description), "%s", info.installed ? "Installed" : "Not installed");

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

void UnloadCovers(App& app)
{
    for (Game& g : app.games)
    {
        if (g.coverState == COVER_READY) UnloadTexture(g.cover);
        if (g.coverState == COVER_READY || g.coverState == COVER_DECODING) g.coverState = COVER_ON_DISK;
        g.cover = Texture2D{ 0 };
    }
}

std::string GameKey(const App& app, int index)
{
    if (index < 0 || index >= (int)app.games.size()) return "";
    const Game& g = app.games[index];
    return std::to_string(g.store) + ":" + g.storeId + ":" + g.title;
}

int FindGame(const App& app, const std::string& key)
{
    if (key.empty()) return -1;
    for (int i = 0; i < (int)app.games.size(); i++)
        if (GameKey(app, i) == key) return i;
    return -1;
}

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

// Reads the store login + cached library of the active profile
void LoadStoreFile(App& app, int s)
{
    StoreState& st = app.stores[s];
    std::ifstream f(fs::u8path(StoreFilePath(app, s)));
    if (!f) return;

    std::string line;
    while (std::getline(f, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq), value = line.substr(eq + 1);

        if (key == "connected") st.account.connected = (value == "1");
        else if (key == "name") st.account.displayName = value;
        else if (key == "fav") st.favorites.insert(value);
        else if ((key.rfind("field", 0) == 0 || key.rfind("secret", 0) == 0))
        {
            bool secret = key[0] == 's';
            int  i = atoi(key.c_str() + (secret ? 6 : 5));
            if (i < 0 || i >= STORE_MAX_FIELDS) continue;
            if (!secret) st.account.values[i] = value;
            else if (!UnprotectString(value, st.account.values[i])) st.account.connected = false;  // Other Windows user
        }
        else if (key == "game")
        {
            // id \t installed \t playSeconds \t lastPlayed \t title
            StoreGameInfo info;
            size_t a = value.find('\t'), b = value.find('\t', a + 1), c = value.find('\t', b + 1), d = value.find('\t', c + 1);
            if (a == std::string::npos || b == std::string::npos || c == std::string::npos || d == std::string::npos) continue;
            info.id = value.substr(0, a);
            info.installed = value.substr(a + 1, b - a - 1) == "1";
            info.playSeconds = (float)atof(value.substr(b + 1, c - b - 1).c_str());
            info.lastPlayed = atoll(value.substr(c + 1, d - c - 1).c_str());
            info.title = value.substr(d + 1);
            st.games.push_back(MakeStoreGame(s, info));
        }
    }
}

void SaveStoreFile(const App& app, int s)
{
    const StoreState& st = app.stores[s];
    std::string path = StoreFilePath(app, s);
    std::error_code ec;

    if (!st.account.connected) { fs::remove(fs::u8path(path), ec); return; }

    GameStore* store = GetStore(s);
    std::ofstream f(fs::u8path(path), std::ios::trunc);
    if (!f) return;

    f << "# GameStation " << store->Name() << " login of this profile\n";
    f << "connected=1\n";
    f << "name=" << st.account.displayName << "\n";
    for (int i = 0; i < store->FieldCount(); i++)
    {
        std::string hex;
        if (!store->Field(i).secret) f << "field" << i << "=" << st.account.values[i] << "\n";
        else if (ProtectString(st.account.values[i], hex)) f << "secret" << i << "=" << hex << "\n";
    }
    for (const std::string& id : st.favorites) f << "fav=" << id << "\n";
    for (const Game& g : st.games)
    {
        char play[32];
        snprintf(play, sizeof(play), "%.0f", g.playSeconds);
        // The last played date is part of the description; it is refreshed with every sync
        f << "game=" << g.storeId << "\t" << (g.installed ? 1 : 0) << "\t" << play << "\t0\t" << g.title << "\n";
    }
}

} // namespace

// ------------------------------------------------------------------------------------
// Public functions
// ------------------------------------------------------------------------------------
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

    gQuit = false;
    gDecodeThread = std::thread(DecodeWorker, &gDecodeJobs);
    for (std::thread& t : gCoverThreads) t = std::thread(DecodeWorker, &gCoverJobs);
    gBgThread = std::thread(BackgroundWorker);
}

void JoinLateThreads();

void LibraryShutdown(App& app)
{
    gQuit = true;
    for (int s = 0; s < MAX_STORES; s++) gStoreGen[s]++;
    gDecodeCv.notify_all();
    gBgCv.notify_all();
    if (gDecodeThread.joinable()) gDecodeThread.join();
    for (std::thread& t : gCoverThreads) if (t.joinable()) t.join();
    if (gBgThread.joinable()) gBgThread.join();
    JoinLateThreads();              // Portrait cover + description downloads (defined at the end)
    for (std::thread& t : gJobs) if (t.joinable()) t.join();
    gJobs.clear();
    UnloadCovers(app);

    for (auto& kv : gBackdrops)
        if (kv.second.state == BG_READY) UnloadTexture(kv.second.tex);
    gBackdrops.clear();

    if (gRTReady)
    {
        UnloadRenderTexture(gSnapRT);
        UnloadRenderTexture(gSpareRT);
        UnloadRenderTexture(gLayerRT);
        gRTReady = false;
    }
}

// ------------------------------------------------------------------------------------
// Background art
// ------------------------------------------------------------------------------------
void LibraryUpdateBackdrop(App& app, const Frame& f)
{
    // Which game's art should be shown: the selected one in the menu / details,
    // nothing on the other screens or when the plain colors are chosen in the settings
    std::string target;
    int         gi = -1;
    // Not on the power menu either: there only the colors stay behind the panel
    if (!app.settings.plainBackground && !app.powerOpen)
    {
        if (app.screen == SCREEN_MENU && f.visibleCount > 0) gi = f.visible[app.selected];
        else if (app.screen == SCREEN_DETAILS)               gi = app.currentGame;
    }
    if (gi >= 0 && gi < (int)app.games.size() && app.games[gi].store >= 0)
        target = BgKey(app.games[gi].store, app.games[gi].storeId);

    if (target != gBgTarget) { gBgTarget = target; gBgTargetSince = f.time; }

    // Starts loading the art of a game: from the cache, or downloads it first.
    // "now" = it is on screen right now, so it goes before everything else.
    auto request = [&](const Game& g, bool now) -> Backdrop&
    {
        Backdrop& b = gBackdrops[BgKey(g.store, g.storeId)];
        if (b.id.empty()) { b.store = g.store; b.id = g.storeId; }
        b.lastUsed = f.time;

        if (b.state == BG_NONE)
        {
            if (PathExists(BgPath(b.store, b.id)))             b.state = BG_ON_DISK;
            else if (PathExists(BgMissingPath(b.store, b.id))) b.state = BG_MISSING;
            else
            {
                b.state = BG_DOWNLOADING;
                {
                    std::lock_guard<std::mutex> lock(gBgMutex);
                    if (now) gBgJobs.push_back(std::make_pair(b.store, b.id));      // Taken first (LIFO)
                    else     gBgJobs.push_front(std::make_pair(b.store, b.id));
                }
                gBgCv.notify_one();
            }
        }
        if (b.state == BG_ON_DISK)
        {
            b.state = BG_DECODING;
            {
                std::lock_guard<std::mutex> lock(gDecodeMutex);
                DecodeJob job{ 0, -1, BgPath(b.store, b.id) };
                job.background = true;
                job.store = b.store;
                job.gameId = b.id;
                if (now) gDecodeJobs.push_front(job);
                else     gDecodeJobs.push_back(job);
            }
            gDecodeCv.notify_all();             // The cover threads wait on it too
        }
        return b;
    };

    Backdrop* active = nullptr;
    if (!target.empty())
    {
        // The selected game: right away when cached, otherwise after the selection stays
        // on it for a moment (fast scrolling does not download every game on the way)
        Backdrop& b = gBackdrops[target];
        bool cached = b.state != BG_NONE || PathExists(BgPath(app.games[gi].store, app.games[gi].storeId));
        if (cached || (f.time - gBgTargetSince) >= 0.15)
        {
            request(app.games[gi], true);

            // Prepare the neighbours in the menu too, so the next step is instant
            if (app.screen == SCREEN_MENU)
            {
                for (int d = 1; d <= BG_PRELOAD_RANGE; d++)
                    for (int side = -1; side <= 1; side += 2)
                    {
                        int v = app.selected + d * side;
                        if (v < 0 || v >= f.visibleCount) continue;
                        const Game& n = app.games[f.visible[v]];
                        if (n.store >= 0) request(n, false);
                    }
            }
        }
        if (b.state == BG_READY) active = &b;
    }

    // ----- Cross-fade ------------------------------------------------------------
    // What is on screen is: color gradient, then a frozen snapshot of the previous
    // background, then the new game's art fading in over it. When the selection changes
    // (even in the middle of a fade), the current picture is frozen into the snapshot
    // first, so a new fade always starts from exactly what is visible - no jumps.
    if (!gRTReady)
    {
        gSnapRT = LoadRenderTexture(BG_RT_W, BG_RT_H);
        gSpareRT = LoadRenderTexture(BG_RT_W, BG_RT_H);
        gLayerRT = LoadRenderTexture(BG_RT_W, BG_RT_H);
        SetTextureFilter(gSnapRT.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureFilter(gSpareRT.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureFilter(gLayerRT.texture, TEXTURE_FILTER_BILINEAR);
        gRTReady = true;
    }

    const bool atOnce = ScreenIsBlack(app);         // No fade behind a screen that just opened
    if (target != gLayerKey)
    {
        if (atOnce) gSnapAlpha = 0.0f;
        else if (gSnapAlpha > 0.0f || gLayerAlpha > 0.0f)
        {
            BeginTextureMode(gSpareRT);
            ClearBackground(BLACK);
            BeginMode2D(RtCamera());
            DrawBackgroundGradient(&app.background);
            DrawArtLayers();
            SealAlpha();
            EndMode2D();
            EndTextureMode();
            std::swap(gSnapRT, gSpareRT);
            gSnapAlpha = 1.0f;
        }
        gLayerKey = target;
        gLayerDrawn = false;
        gLayerAlpha = 0.0f;
    }

    // The new art is ready: draw it (darkened) once into its own texture
    if (active != nullptr && !gLayerDrawn)
    {
        BeginTextureMode(gLayerRT);
        ClearBackground(BLACK);
        BeginMode2D(RtCamera());
        DrawTexturePro(active->tex, Rectangle{ 0, 0, (float)active->tex.width, (float)active->tex.height },
            Rectangle{ 0, 0, (float)SCREEN_W, (float)SCREEN_H }, Vector2{ 0, 0 }, 0.0f, WHITE);

        // Darken the art so the tiles and texts stay readable (more at the top and bottom bars)
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, ART_DIM));
        DrawRectangleGradientV(0, 0, SCREEN_W, 160, Fade(BLACK, 0.45f), Fade(BLACK, 0.0f));
        DrawRectangleGradientV(0, SCREEN_H / 2, SCREEN_W, SCREEN_H / 2, Fade(BLACK, 0.0f), Fade(BLACK, ART_DIM_BOTTOM));
        SealAlpha();
        EndMode2D();
        EndTextureMode();
        gLayerDrawn = true;
    }

    float t = atOnce ? 1.0f : 1.0f - expf(-f.dt * 7.0f);
    if (gLayerDrawn)
    {
        gLayerAlpha += (1.0f - gLayerAlpha) * t;
        if (gLayerAlpha > 0.995f) { gLayerAlpha = 1.0f; gSnapAlpha = 0.0f; }   // Snapshot fully covered
    }
    else if (target.empty())
    {
        gSnapAlpha += (0.0f - gSnapAlpha) * t;      // Back to the plain colors
        if (gSnapAlpha < 0.005f) gSnapAlpha = 0.0f;
    }
    // else: the new art is still loading, the snapshot stays

    // Keep the shown image, its preloaded neighbours and a few recent ones on the GPU, free the rest
    std::vector<std::pair<double, Backdrop*>> ready;
    for (auto& kv : gBackdrops)
        if (kv.second.state == BG_READY && &kv.second != active)
            ready.push_back(std::make_pair(kv.second.lastUsed, &kv.second));
    std::sort(ready.begin(), ready.end(), [](const std::pair<double, Backdrop*>& a, const std::pair<double, Backdrop*>& b) { return a.first > b.first; });
    for (size_t i = BG_PRELOAD_RANGE * 2 + 3; i < ready.size(); i++)
    {
        UnloadTexture(ready[i].second->tex);
        ready[i].second->tex = Texture2D{ 0 };
        ready[i].second->state = BG_ON_DISK;
    }
}

bool LibraryColorBlends(const App& app, const Game& g, Color ink, bool before)
{
    if (app.settings.plainBackground || g.store < 0) return false;      // Only the dark gradient
    auto it = gBackdrops.find(BgKey(g.store, g.storeId));
    if (it == gBackdrops.end()) return before;
    const Backdrop& b = it->second;
    if (b.state == BG_MISSING) return false;
    if (b.grid.empty()) return before;                                  // Still loading

    // Behind the title and description: how strong the hue of the text is in the art, and how light the art is
    const int top = app.settings.hideInfoCards ? 480 : 360;             // They sit lower without the info cards
    const Vector3 text = ToLab(ink);
    const float   chroma = fmaxf(sqrtf(text.y * text.y + text.z * text.z), 1.0f);
    float sum = 0.0f;
    int   count = 0;
    for (int cy = top / ART_GRID; cy < (top + 160) / ART_GRID; cy++)
    {
        float down = fmaxf(0.0f, ((cy + 0.5f) * ART_GRID - SCREEN_H / 2.0f) / (SCREEN_H / 2.0f));
        float light = (1.0f - ART_DIM) * (1.0f - ART_DIM_BOTTOM * down);
        for (int cx = 40 / ART_GRID; cx < 960 / ART_GRID; cx++)
        {
            Vector3 art = ToLab(b.grid[cy * ART_GRID_W + cx], light);
            sum += fmaxf(0.0f, (art.y * text.y + art.z * text.z) / chroma) + 0.25f * art.x;
            count++;
        }
    }
    return sum / count >= TEXT_BLEND_LIMIT;
}

void DrawGameBackground(const App& app, const Frame& f)
{
    DrawBackgroundGradient(&app.background);
    DrawArtLayers();
    DrawParticles(app.particles, f.time, app.settings.particleStyle);
}

void DrawGameBackgroundOver(const App& app, const Frame& f, float alpha)
{
    if (alpha <= 0.0f) return;
    // The colors lie under the art: only as much of them as shows through it, or they would flash during the fade
    float cover = ArtCover();
    DrawBackgroundGradient(&app.background, alpha >= 1.0f ? 1.0f : alpha * (1.0f - cover) / (1.0f - alpha * cover));
    DrawArtLayers(alpha);
    DrawParticles(app.particles, f.time, app.settings.particleStyle, alpha);
}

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

void LibraryUnloadProfile(App& app)
{
    for (int s = 0; s < StoreCount(); s++)
    {
        gStoreGen[s]++;                     // Drop results that are still on the way
        app.stores[s] = StoreState();
    }
    RebuildGames(app);                      // No games until the next login
}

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

void LibraryConnect(App& app, int s, const StoreAccount& account)
{
    StoreState& st = app.stores[s];
    st.connecting = true;
    st.error[0] = '\0';
    StartSync(app, s, account, true);
}

void LibraryCancelConnect(App& app, int s)
{
    gStoreGen[s]++;
    app.stores[s].connecting = false;
    app.stores[s].syncing = false;
}

void LibraryDisconnect(App& app, int s)
{
    gStoreGen[s]++;
    app.stores[s] = StoreState();
    SaveStoreFile(app, s);              // Not connected: removes the file
    RebuildGames(app);
}

void LibrarySetWideTiles(App& app, bool wide)
{
    if (gWideTiles == wide) return;
    gWideTiles = wide;
    UnloadCovers(app);              // The other kind is loaded from its own files
    RebuildGames(app);              // Cached / missing / to download, for the new kind
    for (int s = 0; s < StoreCount(); s++) LibraryRefresh(app, s);     // Downloads the missing ones
}

void LibraryRefresh(App& app, int s)
{
    StoreState& st = app.stores[s];
    if (!st.account.connected || st.syncing) return;
    st.error[0] = '\0';
    StartSync(app, s, st.account, false);
}

bool LibraryAnySyncing(const App& app)
{
    for (int s = 0; s < StoreCount(); s++)
        if (app.stores[s].syncing) return true;
    return false;
}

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
        {
            auto it = gBackdrops.find(BgKey(e.store, e.gameId));
            if (it == gBackdrops.end() || it->second.state != BG_DOWNLOADING) continue;
            // Downloaded (or not available); the update decodes it if it is still wanted
            it->second.state = PathExists(BgPath(e.store, e.gameId)) ? BG_ON_DISK
                             : BG_MISSING;      // Not available, or offline (tried again after a restart)
        }
        else if (e.type == Event::BG_DECODED)
        {
            auto it = gBackdrops.find(BgKey(e.store, e.gameId));
            if (it == gBackdrops.end() || it->second.state != BG_DECODING) continue;

            Backdrop& b = it->second;
            if (e.width > 0)
            {
                Image img = { e.rgba.data(), e.width, e.height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
                b.tex = LoadTextureFromImage(img);
                GenTextureMipmaps(&b.tex);                                  // Smooth in small windows
                SetTextureFilter(b.tex, TEXTURE_FILTER_TRILINEAR);
                b.state = BG_READY;
                b.alpha = 0.0f;
                b.grid = std::move(e.artGrid);
            }
            else b.state = BG_MISSING;
        }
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

// ------------------------------------------------------------------------------------
// Portrait cover for the details screen while the menu shows the wide 16:9 tile art
// ------------------------------------------------------------------------------------
std::string       gPortraitKey;             // "store:id" of the game below
Texture2D         gPortraitTex = { 0 };
bool              gPortraitReady = false;
bool              gPortraitAsked = false;   // Download started for gPortraitKey (once per game)
std::thread       gPortraitThread;
std::atomic<bool> gPortraitBusy{ false };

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

std::string SummaryPath(int store, const std::string& id)
{
    return gCoversDir + "/" + GetStore(store)->Id() + "_" + id + ".about2.txt";      // "2": the first files have no texts found on Steam
}

static bool SameTextNoCase(const std::string& a, const std::string& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
    return true;
}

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

bool LibrarySummaryKnown(const Game& g)
{
    return g.store < 0 || gSummaries.count(BgKey(g.store, g.storeId)) > 0;
}

// A std::thread that is still joinable when the program ends stops it with an error
void JoinLateThreads()
{
    if (gPortraitThread.joinable()) gPortraitThread.join();
    if (gSummaryThread.joinable()) gSummaryThread.join();
    if (gPortraitReady) { UnloadTexture(gPortraitTex); gPortraitReady = false; gPortraitKey.clear(); }
}
