#include "ui/widgets/avatars.h"
#include "ui/draw/ui.h"
#include "platform/platform.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <math.h>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// The ones that look good as a round profile picture. Licenses of the artists:
// https://www.dicebear.com/licenses (CC0, CC BY 4.0 or free for any use)
const char* const kAvatarStyles[AVATAR_STYLE_COUNT] =
    { "adventurer", "avataaars", "lorelei", "fun-emoji", "bottts", "pixel-art" };
const char* const kAvatarStyleNames[AVATAR_STYLE_COUNT] =
    { "Adventurer", "Avataaars", "Lorelei", "Emoji", "Robot", "Pixel art" };

namespace {

enum AvatarState { AV_NONE, AV_DOWNLOADING, AV_READY, AV_FAILED };

struct AvatarEntry
{
    AvatarState state = AV_NONE;
    Texture2D   tex = { 0 };
};

std::map<std::string, AvatarEntry> gAvatars;     // Main thread only
std::vector<std::thread>           gDownloads;

std::mutex                                 gDoneMutex;
std::vector<std::pair<std::string, bool>> gDone;   // Finished downloads: key, success

// Name of a generated picture: style and seed, for the memory and the file.
std::string Key(const char* style, const char* seed, bool clear = false) { return std::string(style) + "_" + seed + (clear ? "_clear" : ""); }
// File of a picture in the folder of the avatars.
std::string FilePath(const std::string& key) { return std::string(AVATARS_DIR) + "/" + key + ".png"; }

// Downloads one picture from DiceBear on its own thread. Only the random seed is sent, nothing about the user.
void DownloadWorker(std::string style, std::string seed, std::string key, bool clear)
{
    // Soft pastel backgrounds, picked by the seed
    std::string url = "https://api.dicebear.com/9.x/" + style + "/png?size=256&seed=" + seed +
                      (clear ? "&backgroundColor=transparent" : "&backgroundColor=b6e3f4,c0aede,d1d4f9,ffd5dc,ffdfbf");
    std::vector<unsigned char> body;
    int  status = 0;
    bool ok = HttpGet(url, body, status) && status == 200 && body.size() > 8;
    if (ok)
    {
        // Written under a temporary name first, so a half-written file is never loaded
        std::string path = FilePath(key), tmp = path + ".tmp";
        std::ofstream out(tmp, std::ios::binary);
        out.write((const char*)body.data(), (std::streamsize)body.size());
        out.close();
        std::error_code ec;
        std::filesystem::rename(tmp, path, ec);
        ok = !out.fail() && !ec;
    }
    std::lock_guard<std::mutex> lock(gDoneMutex);
    gDone.push_back({ key, ok });
}

// Loads the PNG and makes everything outside the circle transparent (soft 1 px edge),
// with mipmaps so it stays smooth when drawn small
bool LoadCircleTexture(const std::string& path, Texture2D& tex)
{
    Image img = LoadImage(path.c_str());
    if (img.data == NULL) return false;
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);

    unsigned char* px = (unsigned char*)img.data;
    float cx = img.width / 2.0f, cy = img.height / 2.0f, r = fminf(cx, cy);
    for (int y = 0; y < img.height; y++)
        for (int x = 0; x < img.width; x++)
        {
            float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
            float cover = fminf(fmaxf(r - d, 0.0f), 1.0f);
            unsigned char& a = px[(y * img.width + x) * 4 + 3];
            a = (unsigned char)(a * cover);
        }

    tex = LoadTextureFromImage(img);
    UnloadImage(img);
    if (tex.id == 0) return false;
    GenTextureMipmaps(&tex);
    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    return true;
}

} // namespace

// Takes over the finished downloads, every frame.
void AvatarsUpdate(void)
{
    std::vector<std::pair<std::string, bool>> done;
    {
        std::lock_guard<std::mutex> lock(gDoneMutex);
        done.swap(gDone);
    }
    // Downloaded: back to AV_NONE, so the next AvatarTexture() loads the file
    for (auto& d : done) gAvatars[d.first].state = d.second ? AV_NONE : AV_FAILED;
}

// Waits for the downloads and frees the pictures.
void AvatarsShutdown(void)
{
    for (std::thread& t : gDownloads) if (t.joinable()) t.join();
    gDownloads.clear();
    for (auto& a : gAvatars) if (a.second.state == AV_READY) UnloadTexture(a.second.tex);
    gAvatars.clear();
}

// Generated picture, NULL = not here yet (the first call starts its download).
const Texture2D* AvatarTexture(const char* style, const char* seed, bool clear)
{
    if (style == NULL || style[0] == '\0' || seed == NULL || seed[0] == '\0') return NULL;

    std::string  key = Key(style, seed, clear);
    AvatarEntry& e = gAvatars[key];
    if (e.state == AV_READY) return &e.tex;
    if (e.state != AV_NONE) return NULL;                 // Downloading or failed

    std::string path = FilePath(key);
    if (FileExists(path.c_str()))
    {
        e.state = LoadCircleTexture(path, e.tex) ? AV_READY : AV_FAILED;
        return e.state == AV_READY ? &e.tex : NULL;
    }

    std::error_code ec;
    std::filesystem::create_directories(AVATARS_DIR, ec);
    e.state = AV_DOWNLOADING;
    gDownloads.emplace_back(DownloadWorker, std::string(style), std::string(seed), key, clear);
    return NULL;
}

// Did its download fail?
bool AvatarFailed(const char* style, const char* seed)
{
    auto it = gAvatars.find(Key(style, seed));
    return it != gAvatars.end() && it->second.state == AV_FAILED;
}

// Random text that another picture is made from.
void MakeAvatarSeed(char* out, int size)
{
    static const char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    int len = size - 1 < 8 ? size - 1 : 8;
    for (int i = 0; i < len; i++) out[i] = chars[GetRandomValue(0, (int)sizeof(chars) - 2)];
    out[len] = '\0';
}

// Round avatar with its picture, or with a letter when there is none.
void DrawAvatarEx(Vector2 center, float radius, Color color, const char* name, const char* style, const char* seed, float alpha)
{
    const Texture2D* tex = AvatarTexture(style, seed);
    if (tex == NULL)
    {
        DrawAvatar(center, radius, color, name, alpha);
        return;
    }
    DrawTexturePro(*tex, Rectangle{ 0, 0, (float)tex->width, (float)tex->height },
        Rectangle{ center.x - radius, center.y - radius, radius * 2.0f, radius * 2.0f }, Vector2{ 0, 0 }, 0.0f, Fade(WHITE, alpha));
}

// Avatar of a profile.
void DrawProfileAvatar(Vector2 center, float radius, const Profile& p)
{
    DrawAvatarEx(center, radius, p.color, p.name, p.avatarStyle, p.avatarSeed);
}
