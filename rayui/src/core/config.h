#pragma once

// ====================================================================================
// RayDeck configuration. Switches (1 / 0) come first, then sizes, then files.
// ====================================================================================

// ------------------------------------------------------------------------------------
// Window
// ------------------------------------------------------------------------------------
#define WINDOW_NAME     "RayDeck"
#define SCREEN_W        1280    // Virtual resolution the whole UI is designed for
#define SCREEN_H        720
#define SHOW_FPS        0       // 1 = small FPS counter in the top-left corner (debug), 0 = hidden
#define DISABLE_MOUSE   1       // 1 = the mouse does nothing (no hover, clicks or wheel), 0 = mouse works

// ------------------------------------------------------------------------------------
// Startup screen
// ------------------------------------------------------------------------------------
#define STARTUP_SCREEN  1       // 1 = "RayDeck" title before the profile select, 0 = start straight in the profile select
#define STARTUP_SHADER  0       // 1 = shader animation (orbiting dots) behind the RayDeck title, 0 = only the title (no GPU load)
#define STARTUP_LOGO    1       // 1 = pixel logo left of the RayDeck title, 0 = only the title, exactly as before
#define STARTUP_LOGO_PATH "data/logo/raydeck_stack.png"

// ------------------------------------------------------------------------------------
// Look switches (main menu, top bar)
// ------------------------------------------------------------------------------------
#define MENU_STYLE      1       // Main menu: 0 = classic (big covers in the middle, screen_menu.cpp),
                                // 1 = console style (small covers on top, game art + Play below, screen_menu_hero.cpp)
#define TOPBAR_ICONS    0       // Top bar: 1 = power + settings icons on the right (focusable with the arrows),
                                // 0 = no icons (ESC = power menu, S = settings), the clock is on the right
#define TOPBAR_LINE     0       // Top bar: 1 = thin line under it (menu, game details), 0 = no line
#define TAB_UNDERLINE   0       // Menu tabs: 1 = line under the active tab, 0 = no line (the active tab is just white)
#define TAB_BOLD        0       // Menu tabs: 1 = the active tab is also bold (faked: drawn twice), 0 = normal weight
#define BATTERY_SQUARE  1       // Battery icon: 1 = square, thicker frame (sharp corners), 0 = old slim rounded one

// ------------------------------------------------------------------------------------
// Controls
// ------------------------------------------------------------------------------------
#define NAV_REPEAT_DELAY 0.4f   // Held arrow (games, settings, menus): seconds before it starts repeating
#define NAV_REPEAT_RATE  0.09f  // ...then one step per this many seconds (twice as fast after 2 s)

// ------------------------------------------------------------------------------------
// Main menu and game details
// ------------------------------------------------------------------------------------
#define TILE_W          180.0f  // Base width of a (not selected) tile
#define TILE_H          270.0f  // Base height: portrait 2:3, same as the 600x900 store covers
#define TILE_GAP        30.0f   // Gap between neighbouring tiles
#define TILE_ZOOM       0.35f   // How much the selected tile is enlarged (35%)
#define TILE_CENTER_Y   320.0f  // Vertical center of the tile row

#if MENU_STYLE == 1
#define COVER_LOAD_RANGE 12     // Covers within this many tiles of the selection are loaded (small tiles: more on screen)
#define COVER_KEEP_RANGE 16     // Covers further away than this are unloaded from the GPU
#else
#define COVER_LOAD_RANGE 6      // Covers within this many tiles of the selection are loaded
#define COVER_KEEP_RANGE 10     // Covers further away than this are unloaded from the GPU
#endif
#define BG_PRELOAD_RANGE 2      // Background art prepared for this many games left/right of the selection

#define TOPBAR_CY       57.0f   // Vertical middle of the top bar row (tabs, avatar, icons)
#define GEAR_RADIUS     14.0f   // Size of the settings gear in the top bar
#define POWER_RADIUS    12.0f   // Size of the power icon (left of the gear)
#define POWER_ITEM_COUNT 5      // Power menu: Switch profile, Sleep, Restart, Shut down, Close launcher
#define DETAIL_BUTTONS  3       // Buttons on the details screen: PLAY, Favorite, Back

// ------------------------------------------------------------------------------------
// Background
// ------------------------------------------------------------------------------------
#define THEME_COUNT     4       // Number of color themes
#define PARTICLE_COUNT  160     // Background particles (rain uses all, snow 110, bubbles 70)
#define COLOR_CYCLE_SECONDS 90.0f   // "Animated colors": seconds for one trip around the color wheel

// ------------------------------------------------------------------------------------
// Profiles and text input
// ------------------------------------------------------------------------------------
#define MAX_PROFILES    6       // Maximum number of profiles on this console
#define PROFILE_RADIUS  70.0f   // Avatar radius on the profile screen
#define NAME_MAX_LEN    12      // Maximum length of a profile name
#define PIN_LENGTH      4       // Number of digits in a PIN
#define KB_ROWS         5       // Rows of the on-screen keyboard
#define TEXT_INPUT_MAX  128     // Longest text the on-screen keyboard can edit

// ------------------------------------------------------------------------------------
// Settings screen (and the scrolling licenses list)
// ------------------------------------------------------------------------------------
#define SETTINGS_BASE_COUNT 13  // Fixed options: time, date, battery percent, theme, animated colors, background, particles,
                                // parallax, screen saver, sounds, volume, resolution, hold to repeat
                                // (followed by one row per game store, then the profile and about rows)
#define SETTINGS_SECTIONS   8   // Top bar (clock, date, battery), Appearance, Sound, Display, Controls, Accounts,
                                // Profile (name, picture, delete), About
#define SCREEN_SAVER_OPTIONS 7  // Off, 1, 2, 5, 10, 15, 30 minutes (kScreenSaverMinutes)

#define SETTINGS_LIST_TOP    128.0f // Visible area of the settings list and the licenses (they scroll):
                                    // below the line under the title ...
#define SETTINGS_LIST_BOTTOM 628.0f // ... and above the dark strip with the hints at the bottom
#define SECTION_TITLE_Y 14.0f   // Section titles (settings) and license titles are drawn this far below their line top
#define SCROLLBAR_X     (SCREEN_W / 2.0f + 380.0f + 20.0f)     // Scroll bar: 20 px right of the settings / licenses column
#define SCROLLBAR_TOP   (SETTINGS_LIST_TOP + SECTION_TITLE_Y)   // Starts level with the first title
#define SCROLL_FADE     40.0f   // Scrolling lists fade out over this many px before the ends of the scroll bar

// ------------------------------------------------------------------------------------
// Hint bar at the bottom ([ESC] Back...): keyboard keys, or Xbox buttons after a gamepad
// button was pressed
// ------------------------------------------------------------------------------------
#define HINT_KEYBOARD_ICONS_DIR "data/icons/inputs/Keyboard & Mouse/Double"   // 128 px icons
#define HINT_XBOX_ICONS_DIR     "data/icons/inputs/Xbox Series/Double"
#define HINT_ICONS_OUTLINE 0    // 0 = filled white icons, 1 = outlined icons
#define HINT_ICONS_FORCE   0    // Debug: 0 = by the device used last, 1 = always keyboard, 2 = always Xbox

// ------------------------------------------------------------------------------------
// Font
// ------------------------------------------------------------------------------------
#define FONT_PATH       "data/fonts/GoogleSans.ttf"   // Put the .ttf file next to your project
#define FONT_LOAD_SIZE  128     // Size the glyphs are rendered at (big = sharp when scaled down)
#define FONT_SPACING    1.0f    // Extra spacing between letters

// ------------------------------------------------------------------------------------
// Sounds
// ------------------------------------------------------------------------------------
#define SOUNDS_DIR      "data/sounds/"
#define SOUND_PACK      "minimal"       // Folder in SOUNDS_DIR with the UI sounds

// ------------------------------------------------------------------------------------
// Game stores (Steam, Epic...)
// ------------------------------------------------------------------------------------
#define MAX_STORES          4       // Maximum number of registered stores
#define STORE_MAX_FIELDS    4       // Maximum number of login fields of a store
#define STORES_DIR          "data/stores"   // Store logins + cached game lists per profile
#define COVERS_DIR          "cache/covers"  // Downloaded cover + background images (next to the .exe)
#define OLD_COVERS_DIR      "data/covers"   // Former location, moved into COVERS_DIR on start

// ------------------------------------------------------------------------------------
// Save files (the "data" folder must exist next to the executable)
// ------------------------------------------------------------------------------------
#define PROFILES_FILE   "data/profiles.dat"
#define AVATARS_DIR     "data/avatars"      // Downloaded profile pictures (DiceBear PNGs)
#define SETTINGS_FILE   "data/settings.dat" // Console-wide settings
#define LICENSES_FILE   "data/licenses.txt" // Shown on Settings > About > Licenses
#define SAVE_MAGIC      0x47535453u         // Identifies our profiles file
#define SAVE_VERSION    1                   // Increase when the Profile struct changes
#define SETTINGS_MAGIC  0x53545447u         // Identifies the settings file
#define GAME_COUNT      8                   // Size of the old demo-game arrays in Profile (save file layout)
