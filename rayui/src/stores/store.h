#pragma once

// ------------------------------------------------------------------------------------
// Game stores (Steam, later Epic...)
//
// Every store works the same way for the launcher:
//   - it says which login fields it needs (FieldCount / Field), the launcher asks for
//     them one after another with the on-screen keyboard and stores them per profile
//   - FetchLibrary() checks the login and returns the owned games
//   - FetchCover() returns the cover image (portrait 600x900 if the store has one)
//   - Launch() / Install() hand the game over to the store's own client
//
// To change how a store logs in (e.g. Steam e-mail + password instead of the API key),
// write another GameStore class with different fields and register it in store.cpp.
// Nothing else in the launcher has to change.
// ------------------------------------------------------------------------------------

#include <string>
#include <vector>

#include "core/config.h"

// One value the user has to type in to connect a store
struct StoreField
{
    const char* label;      // Shown above the keyboard, e.g. "Steam Web API key"
    const char* help;       // Short hint under the text box
    int         maxLen;     // Maximum number of characters
    bool        masked;     // Draw as **** while typing (passwords)
    bool        secret;     // Store encrypted on disk (passwords, keys, tokens)
};

// Login data of one store for one profile
struct StoreAccount
{
    bool        connected = false;
    std::string values[STORE_MAX_FIELDS];   // One per StoreField
    std::string displayName;                // Account name shown in the settings
};

// One owned game as reported by a store
struct StoreGameInfo
{
    std::string id;                 // Store specific id (Steam: appid)
    std::string title;
    float       playSeconds = 0.0f;
    long long   lastPlayed = 0;     // Unix time, 0 = never
    bool        installed = false;
};

// Result of FetchCover() / FetchBackground()
enum FetchResult
{
    FETCH_OK,           // Image returned
    FETCH_NOT_FOUND,    // The store has no such image for this game (remembered, not asked again)
    FETCH_ERROR         // Network problem (tried again next time)
};

// Result of FetchLibrary()
struct StoreLibraryResult
{
    bool                       ok = false;
    std::string                error;           // Message for the user if !ok
    int                        errorField = -1; // Field that is wrong (-1 = general error)
    std::string                displayName;     // Account name
    std::vector<StoreGameInfo> games;

    // Login values to save instead of the typed ones (e.g. Epic: the one-time code is
    // swapped for a refresh token, and every refresh gives a new token)
    bool                       newValues = false;
    std::string                values[STORE_MAX_FIELDS];
};

class GameStore
{
public:
    virtual ~GameStore() {}

    virtual const char*       Id() const = 0;               // "steam" (used in file names)
    virtual const char*       Name() const = 0;             // "Steam"
    virtual int               FieldCount() const = 0;
    virtual const StoreField& Field(int index) const = 0;

    // Web page opened in the browser when the login starts (nullptr = none)
    virtual const char*       LoginUrl() const { return nullptr; }

    // --- Called on worker threads ---------------------------------------------------
    virtual StoreLibraryResult FetchLibrary(const StoreAccount& account) = 0;

    // Portrait cover for the tiles (ideally 600x900)
    virtual FetchResult FetchCover(const std::string& gameId, std::vector<unsigned char>& imageFile) = 0;

    // Wide 16:9 tile art with the game logo (ideally 616x353 or bigger), for the "Wide 16:9" game tiles.
    // Stores without it can keep this default: the tile shows the plain color and the title letter.
    virtual FetchResult FetchWideCover(const std::string& gameId, std::vector<unsigned char>& imageFile)
    {
        (void)gameId; (void)imageFile;
        return FETCH_NOT_FOUND;
    }

    // Short description of the game (one line of plain text), shown under its title in the menu.
    // Stores without it can keep this default: the install status is shown instead.
    virtual FetchResult FetchSummary(const std::string& gameId, std::string& text)
    {
        (void)gameId; (void)text;
        return FETCH_NOT_FOUND;
    }

    // Who made the game ("" = the store does not say). false = not known yet, asked again later
    virtual bool Developer(const std::string& gameId, std::string& name)
    {
        (void)gameId; (void)name;
        return true;
    }

    // Wide art for the screen background (any size, it is cropped to 16:9).
    // Stores without such images can keep this default: the plain colors are used.
    virtual FetchResult FetchBackground(const std::string& gameId, std::vector<unsigned char>& imageFile)
    {
        (void)gameId; (void)imageFile;
        return FETCH_NOT_FOUND;
    }

    // --- Called on the main thread --------------------------------------------------
    virtual void Launch(const std::string& gameId) = 0;
    virtual void Install(const std::string& gameId) = 0;
};

// Registered stores (see store.cpp)
// HTML / Markdown text of a store to one line of plain text (tags and marks out, entities decoded)
std::string StorePlainText(const std::string& html);

// Text for a link: "XCOM 2" -> "XCOM%202"
std::string UrlEncode(const std::string& s);

// App id on Steam of a game from any store (Epic has no texts for many games). FETCH_NOT_FOUND = not there, or not sure
FetchResult SteamFindGame(GameStore* store, const std::string& gameId, const std::string& title, std::string& id);
// Short description of a game on Steam
FetchResult SteamSummary(const std::string& id, std::string& text);
// Screenshots of a game on Steam: links of the small (600x338) and full (1920x1080) picture
FetchResult SteamScreenshots(const std::string& id, std::vector<std::pair<std::string, std::string>>& shots);

// What Steam knows about a game: reviews of the players, year, makers and tags
struct SteamInfo
{
    std::string label;          // "Very Positive"
    int         percent = 0;    // Positive ones
    int         count = 0;      // All reviews, 0 = no reviews
    int         year = 0;       // Released, 0 = not known
    std::string developer, publisher;
    std::string appId;          // On Steam
    std::vector<std::string> tags;      // "Strategy", "Turn-Based" ...

    bool Empty() const { return count == 0 && year == 0 && developer.empty() && publisher.empty() && tags.empty(); }
};
FetchResult SteamGameInfo(const std::string& id, SteamInfo& info);

// One line of the hardware requirements: "Memory", "4 GB RAM", "8 GB RAM" (a column can be empty)
enum HwMatch { HW_UNKNOWN, HW_OK, HW_CLOSE, HW_LOW };       // Does this computer have it? Unknown = cannot be compared, no mark
struct GameRequirement
{
    std::string label, minimum, recommended;
    HwMatch     minimumMatch = HW_UNKNOWN, recommendedMatch = HW_UNKNOWN;       // Filled in by pc_check.cpp
};

// What one player wrote (English, the most helpful ones first)
struct PlayerReview
{
    bool        positive = false;
    int         minutes = 0;        // Played when it was written
    int         helpful = 0;        // Players who found it helpful
    std::string date, text;         // "7 Dec 2026", plain text
};
FetchResult SteamRequirements(const std::string& id, std::vector<GameRequirement>& rows);
FetchResult SteamPlayerReviews(const std::string& id, std::vector<PlayerReview>& reviews);

int        StoreCount(void);
GameStore* GetStore(int index);

// Store implementations
GameStore* CreateSteamApiStore(void);       // store_steam.cpp
GameStore* CreateEpicStore(void);           // store_epic.cpp
