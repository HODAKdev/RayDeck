#pragma once

#include "raylib.h"
#include "core/config.h"

// ------------------------------------------------------------------------------------
// Types
// ------------------------------------------------------------------------------------

// Where the cover image of a store game is
typedef enum {
    COVER_NONE,         // Demo game: no cover, the colored tile is drawn
    COVER_PENDING,      // Not downloaded yet
    COVER_ON_DISK,      // In the cover cache, not loaded to the GPU
    COVER_DECODING,     // Being decoded on the worker thread
    COVER_READY,        // Texture loaded
    COVER_MISSING       // The store has no image for this game
} CoverState;

// One game in the library
typedef struct {
    char        title[128];
    char        genre[48];
    char        description[160];   // Demo games; for the store ones see LibraryGameState
    Color       color;          // Used instead of a cover image
    float       playSeconds;    // Total play time in seconds (of the active profile)
    int         rating;         // 1..5 stars, 0 = unknown (store games)
    bool        favorite;       // Favorite flag (of the active profile)

    // Store games only
    int         store;          // -1 = demo game, otherwise index of the store (see store.h)
    long long   lastPlayed;     // Seconds since 1970, 0 = not known
    char        storeId[64];    // Id of the game in its store (Steam: appid, Epic: app name)
    bool        installed;
    CoverState  coverState;
    Texture2D   cover;          // Valid when coverState == COVER_READY
    float       coverFade;      // 0 = just loaded .. 1 = fully shown over the placeholder
    bool        hasAccent;      // Colors taken from the cover (kept when the texture is unloaded)
    Color       accentTop;      // Main color of the upper half of the cover
    Color       accentBottom;   // Main color of the lower half of the cover
    Color       accentFocus;    // Most striking color, bright enough for the focus ring (white = grey cover)
} Game;

// Small full keyboard over a screen (ui/widgets/small_keyboard.h)
struct SmallKeys {
    int  row = 1, col = 1;      // Highlighted key, starts on Q
    bool pad = true;            // false = typing on the real keyboard: no highlight, ENTER is OK
    bool shift = false;         // For the next character
    bool caps = false;          // Capital letters until it is pressed again
    bool autoCaps = false;      // Names: capital letter at the start and after a space (SHIFT makes it small)
    bool capital = false;       // The next letter is such a capital
    bool anyLetter = false;     // Names of files: the real keyboard can also write letters like č or ä
};

// Text being edited in a text box with the small keyboard (ui/widgets/keyboard.h: profile name, store login)
struct TextInput {
    char      text[TEXT_INPUT_MAX + 1] = "";
    int       len = 0;
    int       maxLen = 0;
    bool      masked = false;       // Show **** instead of the text (passwords)
    char      message[96] = "";     // Error shown under the text box
    SmallKeys keys;
};

// Background color theme (vertical gradient)
typedef struct {
    Color       top;
    Color       bottom;
    const char* name;
} Theme;

// Background particle (bubble, raindrop or snowflake, see ParticleStyle)
typedef struct {
    Vector2 pos;
    float   speed;              // Pixels per second
    float   size;               // Radius (bubble, snowflake) or length (raindrop)
    float   alpha;              // Transparency
} Particle;

// Look of the background particles (Settings > Appearance > Particles)
typedef enum {
    PARTICLES_BUBBLES,          // Floating up (the original look)
    PARTICLES_RAIN,
    PARTICLES_SNOW,
    PARTICLES_OFF,
    PARTICLE_STYLE_COUNT
} ParticleStyle;

// Light in the background (Settings > Appearance > Background effect)
typedef enum {
    BACK_NONE,
    BACK_BEAM,                  // Warm light from the top left corner over the colors and the art
    BACK_RIBBONS,               // Ribbons of colored light instead of them, not in the main menu and details while these show the art of the game
    BACK_WATER,                 // Like the beam, but many swaying rays as under water
    BACK_EFFECT_COUNT           // Now 4: all that fit into 2 bits in Settings
} BackEffect;

// Color of the light beam and of the rays under water (Settings > Appearance > Light color)
typedef enum {
    LIGHT_AUTO,                 // Its own one; on the black background that of the theme
    LIGHT_THEME,
    LIGHT_WHITE,
    LIGHT_COLOR_COUNT           // At most 4 (2 bits in Settings)
} LightColor;

// One user profile with its own data
typedef struct {
    char         name[24];
    Color        color;                     // Avatar color
    unsigned int pinHash;                   // 0 = no PIN, otherwise hash of the PIN
    bool         favorite[GAME_COUNT];      // Unused (former demo games), kept so old save files still load
    float        playSeconds[GAME_COUNT];   // Unused (former demo games), kept so old save files still load
    int          themeIndex;                // Preferred color theme
    char         avatarStyle[24];           // DiceBear style of the profile picture, "" = colored circle
    char         avatarSeed[16];            // Seed of the picture (same seed = same picture)
    int          lastFilter;                // Menu tab open when the profile was last used (GameFilter)
    int          lastSelected[3];           // Selected game slot in each tab (All Games, Favorites, Installed)
} Profile;

// Header of the save file (used to detect old or corrupted files)
typedef struct {
    unsigned int magic;
    int          version;
    int          count;         // Number of profiles stored in the file
    int          structSize;
} SaveHeader;

// The focused button (Settings > Appearance > Selected button)
typedef enum {
    BUTTON_OUTLINE,             // See-through with a line around it
    BUTTON_COLOR,               // Full, in the color of the game
    BUTTON_WHITE,               // Full and white with dark text, like the icons of the top bar
    BUTTON_WHITE_GRAY           // ... and the other buttons are gray, not in the color of the game
} ButtonStyle;

// The box of the small keyboard (Settings > Appearance > Keyboard style)
typedef enum {
    PANEL_ROW,                  // Like the rows of the settings: see-through, small round corners, no line
    PANEL_GLASS,                // More see-through, round, with a thin light line
    PANEL_DARK,                 // Dark window with a line, like those of the control center
    PANEL_BOXES,                // No box around: every key is one on its own, like the menus of the control center
    PANEL_STYLE_COUNT           // At most 4 (2 bits in Settings)
} PanelStyle;

// How many pictures per second are drawn (Settings > Display > Frame rate)
typedef enum {
    FRAME_VSYNC,                // As many as the monitor shows
    FRAME_60,
    FRAME_UNLOCKED,             // As many as the graphics card can (60 while another window is used)
    FRAME_RATE_COUNT
} FrameRateMode;

// Console-wide settings (shared by all profiles)
typedef struct {
    unsigned int magic;         // Identifies a valid settings file
    bool         use24h;        // true = 24-hour clock, false = 12-hour clock with AM/PM
    bool         showDate;      // Show the date under the clock
    bool         plainBackground; // true = only the color gradient, false = art of the selected game
    bool         muted;         // UI sounds off
    unsigned char volume : 4;     // UI sound volume 0..10 (10 = full)
    unsigned char menuLight : 4;  // How much color is added to the boxes of the menus: steps above 0 % + 1, 0 = not set, 0 % (GetMenuLight). One byte with volume
    bool         animatedColors; // Background colors slowly drift through the hues
    unsigned char particleStyle; // ParticleStyle: bubbles, rain, snow, off
    unsigned char screenSaver : 4;  // Index into kScreenSaverMinutes (0 = off): black screen after that idle time
    unsigned char shadeHeight : 4;  // Control center, how far up its shadow goes: 0 = only behind the icons .. 10 = the whole screen. One byte with screenSaver
    unsigned char resolution;   // Window size index, RESOLUTION_FULLSCREEN = fullscreen (ui/display.h)
    bool         noParallax;    // true = the particles do not follow the scrolling (Parallax off)
    bool         hideBatteryPercent; // true = only the battery icon in the top bar, without "85%"
    bool         noNavRepeat;   // true = a held arrow moves only one step (no auto-repeat)
    bool         wideTiles;     // true = 16:9 game tiles in the main menu (wide store art), false = portrait covers
    bool         hideInfoCards; // Main menu: no cards (your time, status, favorite, count) under the buttons
    unsigned char lastProfile;  // Profile used last: highlighted on "Who's playing?" at the next start
    bool         hideHints;     // true = no button hints at the bottom of the screens (and no dark strip behind them)
    bool         focusPulse;    // Ring around the focused thing: true = the whole ring pulses, false = a light passes over it
    unsigned char noPopupDim : 1; // Older on / off switch of popupDim, only read while that is not set: 1 = 0 %
    unsigned char whiteKeys : 1;  // Small keyboard: 1 = white, 0 = in the color of the game or background
    unsigned char noToasts : 1;   // 1 = no notifications, only errors (ui/widgets/toast.h)
    unsigned char panelStyle : 2; // PanelStyle: look of the small keyboard
    unsigned char toastCorners : 2;   // Round corners of the notifications: 0 = small, like the rows of the settings .. 3 = fully round
    unsigned char windowMenus : 1;    // Menus of the control center and top bar icons: 1 = a window with a line around it, 0 = a box per row. One byte
                                  // with noPopupDim (now full), so the file keeps its length
    bool         coloredTexts;  // Texts in the settings: true = in the color of the background, false = white
    bool         whiteMenuTexts; // true = white texts in the main menu and game details, false = in the color of the game
    unsigned char popupDim;     // How dark the screen gets behind the windows of the top bar icons: % + 1, 0 = not set (GetPopupDim)
    char         soundPack[16]; // Folder of the UI sounds in data/sounds, empty = SOUND_PACK
    char         language[15];  // Name of the file in data/languages without .txt, empty = English. These 15 bytes and the next one were the unused end of soundPack
    unsigned char centerShade : 4;      // Control center, shadow at the bottom: steps above 0 % + 1, 0 = not set, 100 % (GetCenterShade)
    unsigned char ringThick : 2;        // Thickness of the ring around the focused thing: 0 = not set, FOCUS_RING_THICK (GetRingThick)
    unsigned char whiteTabLine : 1;     // Line under the focused tab (main menu, game details): 1 = white, 0 = in the color of the game
    unsigned char centerShadeColor : 1; // ... 1 = in a dark shade of the color of the game, 0 = black
    unsigned char popupBorder : 3;  // Line around the windows of the top bar icons: steps above 1 px + 1, 0 = not set, POPUP_BORDER (GetPopupBorder)
    unsigned char batteryOnTop : 1;    // Control center, battery percentage: 1 = always next to the clock, 0 = in front of the date at the bottom
    unsigned char whiteRows : 1;       // Rows of the settings: 1 = white (gray, see-through), 0 = in the color of the background
    unsigned char buttonStyle : 2;     // ButtonStyle: look of the focused buttons (Play, "...")
    unsigned char noControlCenter : 1; // 1 = no control center at the bottom, the icons of the top bar open their windows. One byte with popupBorder,
                                       // so the file keeps its length
    unsigned char frameRate : 2;      // FrameRateMode: V-Sync, 60 FPS, unlocked
    unsigned char darkMenus : 1;      // Menus from boxes (windowMenus 0): 1 = the boxes are dark, 0 = see-through. One byte with frameRate (now full)
    unsigned char noKeysShade : 1;    // 1 = no shadow and dimming of the control center behind the keyboard of the search
    unsigned char menuKeepsName : 1;  // Control center: 1 = the name above the icon stays while its menu is open, the menu is higher
    unsigned char whiteMenus : 1;     // Color of these menus: 0 = of the game, 1 = white
    unsigned char menuCorners : 2;    // Round corners of their boxes: 0 = small, like the rows of the settings .. 3 = fully round, like the icons
    bool         autoMenuTexts; // true = the color of the game, white where it would blend in with the art (then whiteMenuTexts is not used)
    bool         noHintStrip;   // true = no dark strip behind the button hints
    unsigned char settingsRow;  // Height of the rows of the settings: steps above SETTINGS_ROW_H_MIN + 1, 0 = not set, SETTINGS_ROW_H (GetSettingsRowH)
    unsigned char transparency; // How much shows through the rows, menus, keyboard and notifications: steps + 1, 0 = not set, TRANSPARENCY (GetTransparency).
                                // It was a switch: 1 = solid, so older files keep their look
    unsigned char clearRows : 1; // 1 = only the highlighted row of the settings has a background (Row background off)
    unsigned char lightColor : 2; // LightColor: of the beam and the rays under water. One byte with clearRows
    unsigned char lightOverArt : 1; // 1 = this light also over the art of the game
    unsigned char blur : 4;         // How soft it is what shows through the rows, menus and notifications, in UI px: 0 (off) .. BLUR_MAX (GetBlur).
                                    // One byte with clearRows (now full)
    bool         whiteTopBar;   // true = the icons and the clock of the top bar are always white, false = in the color of the game
    bool         topBarDiscs;   // true = a circle in the color of the game under every icon of the top bar, false = only a white one under the focused icon
    unsigned char reserved : 1;  // Used by the branch golden-dust-intro (tightRings), so both can read the same file
    unsigned char backEffect : 2; // BackEffect: light in the background of the screens. One byte with reserved
    unsigned char blackBack : 1;  // 1 = black instead of the background colors
    unsigned char effectDim : 4;  // How much weaker the backEffect is: steps of 10 % below 100 % (GetEffectStrength). The byte is now full
    unsigned char topBarIcons : 4;   // Size of the top bar icons: steps above TOPBAR_ICON_MIN + 1, 0 = not set, 100 % (GetTopBarIconSize)
    unsigned char hideDate : 1;      // Control center: 1 = no day, date and battery percentage anywhere (then batteryOnTop is not used)
    unsigned char tabLineThick : 2;  // Thickness of the line under the focused tab: 0 = not set, TAB_LINE_THICK (GetTabLineThick)
    unsigned char whiteTileRing : 1; // Ring of the selected game in the main menu and of the pictures in its details: 1 = always white, 0 = in the color of the game. One byte with
                                     // topBarIcons, so the file keeps its length and older versions can still read it
} Settings;

// Which screen is currently shown
typedef enum {
    SCREEN_PROFILES,    // "Who's playing?"
    SCREEN_NEW_AVATAR,  // Creating a profile: its name (small keyboard) and a color or a generated picture
    SCREEN_NEW_PINASK,  // Creating a profile: set a PIN or not
    SCREEN_PIN,         // PIN pad (unlock a profile / choose a PIN)
    SCREEN_MENU,
    SCREEN_SETTINGS,    // Settings list (time format, date, theme)
    SCREEN_DETAILS,     // Info about the selected game + PLAY button
    SCREEN_LOADING,
    SCREEN_PLAYING,
    SCREEN_STORE_LOGIN, // Connecting a game store (Steam...) from the settings
    SCREEN_LICENSES,    // Licenses of the libraries and assets (from the settings)
    SCREEN_SYSINFO,     // Hardware / software of the computer (from the settings)
    SCREEN_RENAME,      // New name for the logged in profile (from the settings)
    SCREEN_FILES        // Folders and files of the computer (from the settings)
} ScreenState;

// What the PIN screen is currently used for
typedef enum {
    PIN_UNLOCK,         // Unlock an existing profile
    PIN_SET,            // Creating a profile: choose a PIN
    PIN_CONFIRM,        // Creating a profile: repeat the PIN
    PIN_RENAME          // Renaming a profile with a PIN: the PIN is needed again (it is tied to the name)
} PinMode;
