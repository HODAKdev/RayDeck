#pragma once

#include <set>
#include <string>
#include <vector>

#include "core/types.h"
#include "stores/store.h"

// Icons of the top bar that can be focused with the arrows / gamepad
enum TopFocus { TOP_NONE, TOP_POWER, TOP_GEAR };

// Tabs of the main menu (which games are shown)
enum GameFilter { FILTER_ALL, FILTER_FAVORITES, FILTER_INSTALLED, FILTER_COUNT,
    FILTER_SEARCH = FILTER_COUNT,           // Behind the tabs: the games found by the search (App::search), never saved
    MENU_TAB_COUNT };

// State of one game store (Steam, Epic...) for the logged in profile
struct StoreState
{
    StoreAccount          account;          // Login (account.connected = linked to this profile)
    std::vector<Game>     games;            // Owned games (cached on disk, refreshed in the background)
    std::set<std::string> favorites;        // Ids of the favorite games
    bool                  syncing = false;  // Library download running
    bool                  connecting = false;   // First login attempt running
    char                  error[128] = "";  // Last sync error (shown in the settings)
};

// ------------------------------------------------------------------------------------
// The whole launcher state
// ------------------------------------------------------------------------------------
struct App
{
    // --- Data --------------------------------------------------------------------------
    std::vector<Game> games;                // Games shown in the menu (from the connected stores)
    Theme       themes[THEME_COUNT];
    int         themeCount = THEME_COUNT;
    int         themeIndex = 0;

    // Background actually drawn: slides smoothly towards the colors of the selected
    // game's cover (menu, details) or the color theme (other screens)
    Theme       background;
    Vector3     bgTop = { 0 }, bgBottom = { 0 };    // Animated colors (floats for a smooth fade)
    float       colorPhase = 0.0f;          // Hue shift in degrees of the "Animated colors" setting

    Profile     profiles[MAX_PROFILES];
    int         profileCount = 0;

    Settings    settings;      // Console-wide settings (time format, show date)
    Particle    particles[PARTICLE_COUNT];

    StoreState  stores[MAX_STORES];         // Index = store index (see store.h)

    // --- State -------------------------------------------------------------------------
    ScreenState screen = SCREEN_PROFILES;       // Start with "Who's playing?"
    int         selected = 0;        // Index in the *visible* list
    float       scroll = 0.0f;     // Smoothly animated version of "selected"
    int         filter = FILTER_ALL;        // Tab of the menu: All Games / Favorites / Installed
    int         filterSelected[MENU_TAB_COUNT] = {};  // Selection of every tab, so switching back returns to it
    char        search[SEARCH_MAX_LEN + 1] = "";    // Searched text while FILTER_SEARCH is shown
    int         searchFrom = FILTER_ALL;    // Tab the search was started from (it comes back)
    bool        searchOpen = false;         // The small keyboard is there (screen_search.cpp)
    float       searchAnim = 0.0f;          // 0 = hidden, 1 = fully in
    SmallKeys   searchKeys;
    int         currentGame = -1;       // Index in the games array of the running game
    float       loadProgress = 0.0f;     // 0..1
    float       sessionTime = 0.0f;     // Seconds since the game was started
    float       fade = 1.0f;     // Black overlay used for screen transitions
    char        toastText[160] = "";      // Short notification message
    float       toastTimer = 0.0f;       // > 0: it is shown (ShowToast in ui/widgets/toast.h)
    int         toastIcon = 0;
    bool        running = true;
    int         detailButton = 0;        // Highlighted button on the details screen

    int         activeProfile = -1;      // Logged in profile (-1 = nobody yet)
    int         profileSel = 0;          // Highlighted tile on the profile screen
    float       profileAnim[MAX_PROFILES + 1] = { 0 };  // 0..1 zoom animation per tile

    PinMode     pinMode = PIN_UNLOCK;    // What the PIN screen is used for
    int         pinTarget = -1;          // Profile that is being unlocked
    char        pinText[PIN_LENGTH + 1] = "";           // Digits typed so far
    char        pinFirst[PIN_LENGTH + 1] = "";          // First PIN while creating a profile
    int         pinLen = 0;
    int         pinKey = 4;              // Highlighted key on the PIN pad (4 = digit "5")
    float       pinShake = 0.0f;         // 1..0, shakes the dots after a wrong PIN
    char        pinMessage[96] = "";

    TextInput   input;                   // On-screen keyboard text (new profile name, store login)
    bool        settingsOpen = false;    // Settings: false = list of the sections, true = the options of settingsSection
    int         settingsSection = 0;     // Highlighted or open section
    int         settingsSel = 0;         // Highlighted option of the open section (0 = its first row)
    float       settingsScroll = 0.0f;   // First visible settings row (animated, for long lists)
    int         topFocus = TOP_NONE;     // Focused icon of the top bar (power / settings), TOP_NONE = tiles
    int         menuRow = 0;             // Console-style menu (MENU_STYLE 1): 0 = cover row, 1 = buttons under the title
    int         menuButton = 0;          // Console-style menu: 0 = Play, 1 = "..." (game details)

    // Power menu (shut down, restart, sleep, switch profile, close)
    bool        powerOpen = false;
    int         powerSel = 0;            // Highlighted item
    float       powerAnim = 0.0f;        // 0 = hidden, 1 = fully shown (fade + zoom)
    int         powerConfirm = -1;       // Item waiting for a second press (restart / shut down)
    float       powerConfirmTimer = 0.0f;

    // Quick panel (sound, network, battery, time): small window under its icon (quick_panel.cpp)
    int         statusFocus = -1;        // Focused top bar item on "Who's playing?" (StatusItem), -1 = the tiles
    int         tabFocus = -1;           // Main menu: focused category tab (FILTER_*), -1 = none
    bool        quickOpen = false;
    int         quickItem = 0;           // Which item opened it (StatusItem): its own rows
    int         quickSel = 0;            // Highlighted row (index in the rows of that item)
    float       quickAnim = 0.0f;        // 0 = hidden, 1 = fully in

    // Control center: the row of icons at the bottom, its windows are the quick panel (control_center.cpp)
    bool        centerOpen = false;
    int         centerItem = 0;          // Highlighted icon (StatusItem), stays for the next time
    float       centerAnim = 0.0f;       // 0 = hidden, 1 = fully in

    int         choiceSel = 0;           // Highlighted button on the "PIN or no PIN" screen

    // Profile being created: its look, chosen on SCREEN_NEW_AVATAR
    int         newColor = 0;            // Palette index of the colored circle
    char        newStyle[24] = "";       // DiceBear style of the picture, "" = colored circle
    char        newSeed[16] = "";
    int         avatarRow = 0;           // Avatar screen: 0 = colors, 1 = pictures
    int         avatarCol = 0;
    char        avatarSeed[16] = "";     // Seed of the pictures offered (new one = new pictures)
    bool        nameFocus = false;       // Avatar screen: a button under the pictures has the focus, not the colors and pictures
    int         lookButton = 0;          // ... which one: 0 = "Rename", 1 = "New pictures"
    bool        nameOpen = false;        // Its keyboard is open (the colors and pictures are hidden)
    float       nameAnim = 0.0f;         // 0 = closed, 1 = open
    char        nameBefore[NAME_MAX_LEN + 1] = "";  // Name to go back to with ESC, "" = the profile has none yet
    bool        avatarEdit = false;      // Avatar screen opened from the settings (change the picture of the logged in profile)

    int          loginStore = 0;         // Store being connected on SCREEN_STORE_LOGIN
    int          loginStep = 0;          // Login field being typed
    StoreAccount loginAccount;           // Values typed so far
    int          disconnectStore = -1;   // Store waiting for the second press to disconnect
    float        disconnectTimer = 0.0f;
    float        deleteProfileTimer = 0.0f;  // > 0: waiting for the second press to delete the profile
};

// Per-frame values shared by the update and draw code of every screen
struct Frame
{
    float            dt;
    double           time;
    Vector2          mouse;             // Mouse position in virtual UI coordinates
    Vector2          mouseMove;
    std::vector<int> visible;           // Indices of the games shown with the current filter
    int              visibleCount;
};

// true when the game is shown in the current menu tab
bool GameInFilter(const App& app, const Game& g);

// Loads the game library, themes, profiles, settings and particles
void AppInit(App& app);

// Logs a profile in: loads its data and shows the menu
void AppLogin(App& app, int idx);

// Stores the data of the active profile and writes everything to disk
void AppSaveActive(App& app);

// Creates the new profile (name in input.text, "pin" = NULL for no PIN) and logs it in
void AppCreateProfile(App& app, const char* pin);

// Deletes the logged in profile with its store logins and goes to "Who's playing?"
void AppDeleteActiveProfile(App& app);

// Renames the logged in profile to input.text; "pin" = its PIN (needed to keep the PIN working), NULL if it has none
void AppRenameActiveProfile(App& app, const char* pin);

// Saves and logs out the active profile, then shows "Who's playing?" (a locked profile
// needs its PIN again)
void AppLogout(App& app);

// Moves the background colors towards the selected game's cover colors (call once per frame)
void AppUpdateBackground(App& app, const Frame& f);

// The screen has just changed and is still (almost) black: the background, its colors and the color of the focus
// change at once now, unseen, instead of fading behind the new screen
inline bool ScreenIsBlack(const App& app) { return app.fade > 0.85f; }
