// Cached files of the library, see library_parts.h
#include "stores/library/library_parts.h"
#include "platform/platform.h"

#include <ctype.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <stdio.h>
#include <stdlib.h>
#include <thread>

namespace fs = std::filesystem;

namespace library {

// Folder of the image cache: "<folder of the .exe>/cache/covers" (set in LibraryInit)
std::string gCoversDir = COVERS_DIR;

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

} // namespace library
