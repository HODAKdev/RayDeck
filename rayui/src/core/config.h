#pragma once

// ====================================================================================
// RayDeck configuration. Switches (1 / 0) come first, then sizes, then files.
// ====================================================================================





// ------------------------------------------------------------------------------------
// Window
// ------------------------------------------------------------------------------------
#define WINDOW_NAME             "RayDeck"
#define APP_VERSION             "0.1.0"  // Version of the launcher (System info)
#define SCREEN_W                1280     // Virtual resolution the whole UI is designed for
#define SCREEN_H                720
#define SHOW_FPS                0        // 1 = small FPS counter in the top-left corner (debug), 0 = hidden
#define DISABLE_MOUSE           1        // 1 = the mouse does nothing (no hover, clicks or wheel), 0 = mouse works





// ------------------------------------------------------------------------------------
// Startup screen
// ------------------------------------------------------------------------------------
#define STARTUP_SCREEN          0       // 1 = "RayDeck" title before the profile select, 0 = start straight in the profile select
#define STARTUP_SHADER          0       // 1 = shader animation (orbiting dots) behind the RayDeck title, 0 = only the title (no GPU load)
#define STARTUP_LOGO            1       // 1 = pixel logo left of the RayDeck title, 0 = only the title, exactly as before
#define STARTUP_LOGO_PATH       "data/logo/raydeck_stack.png"





// ------------------------------------------------------------------------------------
// Look switches (main menu, top bar)
// ------------------------------------------------------------------------------------
#define MENU_STYLE              1       // Main menu: 0 = classic (big covers in the middle, screen_menu.cpp),
                                        // 1 = console style (small covers on top, game art + Play below, screen_menu_hero.cpp)
#define TOPBAR_ICONS            0       // Top bar: 1 = power + settings icons on the right (focusable with the arrows),
                                        // 0 = no icons (ESC = power menu, S = settings), the clock is on the right
#define TOPBAR_LINE             0       // Top bar: 1 = thin line under it (menu, game details), 0 = no line
#define TOPBAR_DATE             0       // Top bar: 1 = date under the clock (on / off in Settings > Appearance > Top bar > Show date),
                                        // 0 = no date and no "Show date" row, the clock and battery are one line
#define TOPBAR_PERCENT          0       // Top bar: 1 = "85%" next to the battery (on / off in Settings > Appearance > Top bar > Battery percentage),
                                        // 0 = only the battery icon and no "Battery percentage" row
#define TAB_UNDERLINE           0       // Menu tabs: 1 = line under the active tab, 0 = no line (the active tab is just white)
#define TAB_BOLD                0       // Menu tabs: 1 = the active tab is also bold (faked: drawn twice), 0 = normal weight
#define TAB_FOCUS_STYLE         1       // Focused menu tab (UP from the covers): 0 = white box + ring like the top bar icons,
                                        // 1 = the text white + a soft pulsing line under its letters
#define TOPBAR_STATUS_ICONS     1       // Top bar: 1 = sound and Wi-Fi icons left of the battery, 0 = only the battery
#define BATTERY_ICON_PATH       "data/icons/ui/battery.png"    // Top bar icons (white PNG, any size: the empty border is cut off)
#define BATTERY_0_ICON_PATH     "data/icons/ui/battery_0.png"  // Battery by charge: 0-10 %
#define BATTERY_1_ICON_PATH     "data/icons/ui/battery_1.png"  // 11-35 %
#define BATTERY_2_ICON_PATH     "data/icons/ui/battery_2.png"  // 36-60 %
#define BATTERY_3_ICON_PATH     "data/icons/ui/battery_3.png"  // 61-85 %
#define BATTERY_4_ICON_PATH     "data/icons/ui/battery_4.png"  // 86-100 %
#define WIFI_ICON_PATH          "data/icons/ui/wifi.png"
#define WIFI_2_ICON_PATH        "data/icons/ui/wifi_2.png"     // Wi-Fi signal 50-74 %
#define WIFI_1_ICON_PATH        "data/icons/ui/wifi_1.png"     // 25-49 %
#define WIFI_0_ICON_PATH        "data/icons/ui/wifi_0.png"     // Less
#define WIFI_OFF_ICON_PATH      "data/icons/ui/wifi_x.png"     // No network
#define SOUND_ICON_PATH         "data/icons/ui/volume.png"
#define SOUND_LOW_ICON_PATH     "data/icons/ui/volume_1.png"   // Volume 10-40 %
#define SOUND_ZERO_ICON_PATH    "data/icons/ui/volume_0.png"   // Volume 0
#define SOUND_MUTED_ICON_PATH   "data/icons/ui/volume_x.png"   // Sounds off
#define PNG_ICON_SIZE           1.12f   // Wi-Fi and sound icon height, as a part of the clock digit height
#define PNG_BATTERY_SIZE        0.97f   // Battery icon height, the same way (lower than the others, it is wide)
#define TOPBAR_ICON_MIN         70.0f   // All of them can be made smaller or bigger in the settings (Developer > Top bar icons): % from ...
#define TOPBAR_ICON_MAX         120.0f  // ... to ...
#define TOPBAR_ICON_STEP        5.0f    // ... and one step of the slider
#define TOPBAR_SLOT_GAP         10.0f   // Space between the highlights of the sound, Wi-Fi, battery and clock (UI px); every
                                        // icon is centered in a 36 px slot (the size of its highlight square)
#define TOPBAR_AVATAR_BG        2       // Its background: 2 = the color of the game (like the icons), 1 = the pastel one of the picture, 0 = none (black hair is lost on a dark menu)
#define TOPBAR_AVATAR_SIZE      36.0f   // Profile picture in the top bar (UI px, even number); 36 = as big as the white circle of the icons, so all focus rings are the same
#define TOPBAR_DISC_SIZE        36.0f   // Settings > Appearance > Top bar > Icon background: size of the circles under the icons and of the profile picture (UI px, even number)
#define TOPBAR_DISC_ICONS       0.9f    // ... and how much smaller the icons in them are than without the circles
#define TOPBAR_SELECT_STYLE     2       // Top bar highlight: 0 = white pill with dark ink + glow, 1 = see-through light square,
                                        // 2 = white circle with dark ink + a thin ring around it
#define TOPBAR_SELECT_LABEL     1       // 1 = name of the focused top bar item under it ("Volume", "Wi-Fi", ...)
#define TOPBAR_SLIDE            1       // 1 = the white circle fades out / in in place between the top bar icons (style 2), 0 = it jumps
#define HERO_TILES_TOP          108.0f  // Main menu: top of the small game tiles; the windows of the top bar icons start on the same line.
                                        // A multiple of 4, so it is a whole pixel in 1600x900 (x 1.25) and 1920x1080 (x 1.5) too
#define POPUP_DIM               35      // Darkness over the screen while a window of a top bar icon is open, 0 (none) .. 100 % (black), until it is
                                        // changed in the settings ("Dim background"); the icons stay bright
#define POPUP_DIM_STEP          5       // One step of that slider in %
#define POPUP_ALIGN_RIGHT       1       // Windows of the top bar icons: 1 = all end level with the clock, 0 = centered under their icon (when they fit)
#define POPUP_COLOR             0.35f   // Small windows (top bar icons, control center, "..." menu): how much of the color of the game, 0 = dark gray .. 1 = full
#define POPUP_ALPHA             0.88f   // ... and how solid they are, 1 = the screen does not show through
#define TRANSPARENCY            50      // How much shows through the boxes (rows, menus, keyboard, notifications), 0 (solid) .. 100 %, until it is changed in the settings
#define TRANSPARENCY_STEP       10      // One step of that slider in %
#define BLUR_MAX                15.0f   // End of the slider in Settings > Appearance > Blur: how soft the screen behind the rows, menus and notifications is, in UI px (at most 15)
#define MENU_BOX_CLEAR          0.12f   // Boxes in the menus of the control center: how much white or color of the game is in the see-through ones ...
#define MENU_BOX_DARK           0.08f   // ... and in the dark ones (Settings > Appearance > Control center > Menu style)
#define MENU_LIGHT_STEP         4.0f    // ... Color strength adds to it, in %: one step of the slider ...
#define MENU_LIGHT_MAX          40.0f   // ... and its end, at most 14 steps
#define POPUP_RADIUS            14.0f   // Their round corners (without the line); the rows inside follow them
#define POPUP_LINE              1       // 1 = thin line between the state (charge, connection, date) and the rows below it, 0 = none
#define WIFI_SIMULATED          1       // Wi-Fi window: 1 = also on / off, disconnect and other networks. They only pretend: the names are made up and Windows stays connected (platform_win.cpp)
#define POPUP_LINE_THICK        1.6f    // Thickness of these lines: 1.6 = 2 whole pixels at 1600x900 (x 1.25)
#define POPUP_BORDER            1.6f    // Thickness of the line around the small windows (top bar icons, "..." menu), the same as the lines inside.
                                        // The top bar ones can be changed in the settings ("Window border"): 1 .. POPUP_BORDER_MAX
#define POPUP_BORDER_MAX        2.0f
#define POPUP_BORDER_STEP       0.2f    // One step of that slider
#define HERO_PLAY_ICON          0       // Main menu Play button: 1 = triangle + "Play", 0 = only the text "Play Game"
#define BUTTON_PILL             1       // Play / Install button (main menu, game details): 1 = fully round ends, 0 = small round corners
#define BUTTON_FOCUS_RING       1       // Focused buttons, rows and keys: 1 = the thin ring (fades in / out), 0 = wide soft glow
#define POWER_GLASS             0       // Power menu, selected item: 1 = glass card with a sweeping light, 0 = the same focus look as everywhere
#define TILE_FOCUS_RING         1       // Selected game tile (main menu), profile (profile select) and screenshot (game details): 1 = only the same ring as the buttons, 0 = white frame + wide glow
#define TILE_FOCUS_COLOR        1       // Ring of the selected game tile (main menu): 1 = the most striking color of its picture, 0 = white
#define SETTINGS_COLOR          1       // Settings, system info and licenses: 1 = texts, rows and switches in the color of the background, 0 = white
#define FOCUS_GAME_COLOR        1       // Main menu and game details: 1 = the focus ring of the buttons and the top bar has the color of the game too, 0 = white
#define BUTTON_GAME_COLOR       1       // Main menu and game details, also without the focus: 1 = buttons and labels have a background in the color of the game, 0 = white
#define UI_GAME_COLOR           0.6f    // The same for all the text, the icons, tabs and clock: how much they take the color (0 = white .. 1 = fully)
#define UI_GAME_COLOR_SMALL     0.3f    // ... and the small text (description, info lines, tags, requirements, reviews): lighter, so it stays easy to read
#define TEXT_BLEND_LIMIT        16.0f   // Settings > Menu texts > Auto: white texts from this value up (how much the color of the game blends in with the art
                                        // behind the title and description, 0 .. about 40): lower = white for more games
#define TILE_RADIUS             6.0f    // Round corners of the game tiles in the main menu (px), 0 = sharp
#define TILE_SHADOW             0       // 1 = the game tiles, the profiles and the cover in the game details have a shadow (it fades on the focused one), 0 = no shadow
#define TILE_OPAQUE             1       // 1 = the background does not shine through the game tiles, 0 = they are a bit see-through
#define COVER_BLUR_FILL         1       // Cover of another shape than its place: 1 = blurred copy of it behind, 0 = the color of the game
#define DETAILS_COVER_OWN_SHAPE 1       // Game details, cover that is not 2:3: 1 = shown in its own shape, level with the title, 0 = in the 2:3 place (see above)
#define DETAILS_COVER_FRAME     0       // 1 = white frame around the cover in the game details, 0 = no frame (a frame means "selected")
#define FOCUS_WHITE             0       // Focused buttons, rows and keys: 0 = see-through, a bit lighter, the ring right on the edge;
                                        // 1 = white with dark text, the ring 2 px out
#define TOPBAR_FOCUS_WHITE      1       // Focused top bar icon: 1 = white circle with a dark icon, 0 = faint see-through circle with a white icon
#define FOCUS_RING_GAP          2.0f    // The thin ring around focused pictures (games, avatars, screenshots) and top bar icons: distance from it in px ...
#define FOCUS_RING_THICK        2.0f    // ... and its thickness, a whole number (Settings > Appearance > Focus thickness)
#define TAB_LINE_THICK          2.0f    // Line under the focused tab (Settings > Appearance > Tab line thickness), the same px and steps as the ring
#define FOCUS_RING_MAX          4.0f    // Both go up to this one, no more than 4: the file has room for 4 of them
#define FOCUS_RING_TIME         5.0f    // Passing light (Settings > Focus style): seconds from one light to the next ...
#define FOCUS_RING_PASS         3.5f    // ... and how long it takes to pass (the rest is a pause)
#define DETAILS_SHADE_FULL      1       // Game details: 1 = the whole art is equally dark, 0 = only behind the text (fades in behind the cover)
#define DETAILS_SHADE           0.6f    // Game details: darkness behind the text over the art (0 = off .. 1 = black)
#define TOPBAR_CLOCK_SELECT     0       // 1 = the clock can be focused / clicked too (opens the date and time panel)
#define TOPBAR_DEBUG_HIGHLIGHT  0       // 1 = all top bar items highlighted at once (to check the spacing), 0 = normal
#define TOPBAR_GAP_LIVE         0       // 1 = the gap before the clock is from its first visible digit (icons move with the time),
                                        // 0 = fixed place with room for the widest time

// ------------------------------------------------------------------------------------
// Controls
// ------------------------------------------------------------------------------------
#define NAV_REPEAT_DELAY        0.4f    // Held arrow (games, settings, menus): seconds before it starts repeating
#define NAV_REPEAT_RATE         0.09f   // ...then one step per this many seconds (twice as fast after 2 s)

// ------------------------------------------------------------------------------------
// Main menu and game details
// ------------------------------------------------------------------------------------
#define TILE_W                  180.0f  // Base width of a (not selected) tile
#define TILE_H                  270.0f  // Base height: portrait 2:3, same as the 600x900 store covers
#define TILE_GAP                30.0f   // Gap between neighbouring tiles
#define TILE_ZOOM               0.35f   // How much the selected tile is enlarged (35%)
#define TILE_CENTER_Y           320.0f  // Vertical center of the tile row

#if MENU_STYLE == 1
#define COVER_LOAD_RANGE        20      // Covers within this many tiles of the selection are loaded (small tiles: more on screen)
#define COVER_KEEP_RANGE        28      // Covers further away than this are unloaded from the GPU
#else
#define COVER_LOAD_RANGE        6       // Covers within this many tiles of the selection are loaded
#define COVER_KEEP_RANGE        10      // Covers further away than this are unloaded from the GPU
#endif
#define BG_PRELOAD_RANGE        2       // Background art prepared for this many games left/right of the selection

#define TOPBAR_CY               57.0f   // Vertical middle of the top bar row (tabs, avatar, icons)
#define GEAR_RADIUS             14.0f   // Size of the settings gear in the top bar
#define POWER_RADIUS            12.0f   // Size of the power icon (left of the gear)
#define POWER_IN_PROFILE        1       // 1 = the avatar in the top bar (and ESC) opens a small window with the power items, on "Who's playing?" a power icon in its place,
                                        // 0 = the avatar logs out, ESC opens the big power menu
#define BUTTON_TEXT             20      // Text of "Play Game", "Install" and the buttons like them, which are as high as the circles of the control center (UI px)
#define CENTER_ICON_SIZE        48.0f   // Control center (screens/menu/control_center.cpp): circles of its icons (UI px, a multiple of 4 = whole pixels in 1600x900) ...
#define CENTER_ICON_GAP         24.0f   // ... the space between them ...
#define CENTER_ICON_TOP         600.0f  // ... and their top
#define MENU_BOX_W              248.0f  // Buttons of the menus of the control center and of the actions in Settings > Files, always the same: width (the list of the files
                                        // gets the rest of the screen; the menus with sliders are MENU_BOX_WIDER wider) ...
#define MENU_BOX_WIDER          40.0f
#define MENU_BOX_H              CENTER_ICON_SIZE    // ... height, like the circles ...
#define MENU_BOX_GAP            8.0f    // ... and the space between them. Sizes that do not fit on the screen are a build error with the reason
#define CENTER_NAME_GAP         23.6f   // Name of the selected icon: from its middle down to the top of the circle. In the middle between the window above and the focus ring
#define CENTER_BATTERY_GAP      16.0f   // Battery percentage next to the clock (Settings > Appearance > Control center > Date and battery): space before the time ...
#define CENTER_BATTERY_SIZE     18      // ... and size of the text, smaller than the clock (28) and on its middle line
#define CENTER_SHADE_STEP       10.0f   // Shadow at the bottom behind the icons (Settings > Appearance > Control center > Shadow strength): one step of the slider in %
#define CENTER_SHADE_COLOR      0.2f    // ... in the color of the game: how much of it is mixed into black
#define CENTER_PANEL_GAP        20.0f   // Space between the icons and the window above them ...
#define CENTER_PANEL_NAME_GAP   44.0f    // ... and when the name stays there (Settings > Appearance > Control center > Keep the name): it is in the middle
#define POWER_ITEM_COUNT        5       // Power menu: Switch profile, Sleep, Restart, Shut down, Close launcher
#define DETAIL_BUTTONS          3       // Buttons on the details screen: PLAY, Favorite, "..." (more)

// ------------------------------------------------------------------------------------
// Background
// ------------------------------------------------------------------------------------
#define THEME_COUNT             4       // Number of color themes
#define PARTICLE_COUNT          160     // Background particles (rain uses all, snow 110, bubbles 70)
#define COLOR_CYCLE_SECONDS     90.0f   // "Animated colors": seconds for one trip around the color wheel

// ------------------------------------------------------------------------------------
// Profiles and text input
// ------------------------------------------------------------------------------------
#define MAX_PROFILES            6       // Maximum number of profiles on this console
#define PROFILE_RADIUS          70.0f   // Avatar radius on the profile screen
#define NAME_MAX_LEN            12      // Maximum length of a profile name
#define PIN_LENGTH              4       // Number of digits in a PIN
#define SEARCH_MAX_LEN          24      // Longest text of the search in the main menu (it is shown next to the tabs)
#define TEXT_INPUT_MAX          128     // Longest text the on-screen keyboard can edit

// ------------------------------------------------------------------------------------
// Settings screen (and the scrolling licenses list)
// ------------------------------------------------------------------------------------
#define SETTINGS_ICONS          1       // 1 = an icon in front of every row of the settings, 0 = only texts
#define SETTINGS_SHADE          0.35f   // How much darker the background is on the settings and system info (0..1)
#define SETTINGS_ROW_PAD        20.0f   // Empty space at both ends of the rows in px: the widest icon starts there and the values, arrows and switches end there
#define SCREEN_SAVER_OPTIONS    7       // Off, 1, 2, 5, 10, 15, 30 minutes (kScreenSaverMinutes)

#define SETTINGS_ROW_H          56.0f   // Height of the rows in px (settings, system info) when it is not changed in the settings: 8 rows fit under a title
#define SETTINGS_ROW_H_MAX      66.0f   // The largest one: 7 rows just fit, longer lists scroll
#define SETTINGS_ROW_H_MIN      52.0f   // The smallest one ...
#define SETTINGS_ROW_H_STEP     2.0f    // ... and one step of the slider (Settings > Developer > Row height)
#define SETTINGS_LIST_TOP       76.0f   // Visible area of the settings list and the licenses (they scroll):
                                        // below the title of the screen ...
#define SETTINGS_LIST_BOTTOM    654.0f  // ... and above the hints at the bottom: 7 whole rows under a section title
#define SECTION_TITLE_Y         14.0f   // Section titles (settings) and license titles are drawn this far below their line top
#define SECTION_HEADER_H        44.0f   // Height of a section title line (settings, system info); the title of the section on top stays there while its rows scroll
#define ROW_FADE                20.0f   // The rows fade out over this many px when they get under that title ...
#define ROW_FADE_BOTTOM         10.0f   // ... and when they get below SETTINGS_LIST_BOTTOM. The list always stops with a whole row under the title
#define SCROLLBAR_X             (SCREEN_W / 2.0f + 380.0f + 20.0f)     // Scroll bar: 20 px right of the settings / licenses column
#define SCROLLBAR_TOP           (SETTINGS_LIST_TOP + SECTION_TITLE_Y)  // Licenses: starts level with the first title (the lists of rows: DrawListScrollBar)
#define SCROLL_FADE             40.0f   // Scrolling lists fade out over this many px before the ends of the scroll bar

// ------------------------------------------------------------------------------------
// Hint bar at the bottom ([ESC] Back...): keyboard keys, or Xbox buttons after a gamepad
// button was pressed
// ------------------------------------------------------------------------------------
#define HINT_KEYBOARD_ICONS_DIR "data/icons/inputs/Keyboard & Mouse/Double"  // 128 px icons
#define HINT_XBOX_ICONS_DIR     "data/icons/inputs/Xbox Series/Double"
#define HINT_ICONS_OUTLINE      0       // 0 = filled white icons, 1 = outlined icons
#define HINT_ICONS_FORCE        0       // Debug: 0 = by the device used last, 1 = always keyboard, 2 = always Xbox
#define SYNC_NOTE               0       // "Syncing library..." next to the tabs of the main menu: 0 = never, 1 = while a store library is being downloaded, 2 = always (debug)

// ------------------------------------------------------------------------------------
// Font
// ------------------------------------------------------------------------------------
#define FONT_PATH               "data/fonts/GoogleSans.ttf"  // Put the .ttf file next to your project
#define FONT_LOAD_SIZE          128     // Size the glyphs are rendered at (big = sharp when scaled down)
#define FONT_SPACING            1.0f    // Extra spacing between letters

// ------------------------------------------------------------------------------------
// Sounds
// ------------------------------------------------------------------------------------
#define SOUNDS_DIR              "data/sounds/"
#define SOUND_PACK              "aura"  // Folder in SOUNDS_DIR with the UI sounds until another one is chosen in the settings ("Sound pack" lists every folder there)
#define SOUND_VOICES            6       // How many times one sound can play at once: a held arrow repeats faster than the sound ends, and cutting it off crackles
#define LANGUAGES_DIR           "data/languages"  // Every .txt file there is a language that can be chosen in the settings (ui/language.h)

// ------------------------------------------------------------------------------------
// Game stores (Steam, Epic...)
// ------------------------------------------------------------------------------------
#define MAX_STORES              4               // Maximum number of registered stores
#define STORE_MAX_FIELDS        4               // Maximum number of login fields of a store
#define STORES_DIR              "data/stores"   // Store logins + cached game lists per profile
#define COVERS_DIR              "cache/covers"  // Downloaded cover + background images (next to the .exe)
#define OLD_COVERS_DIR          "data/covers"   // Former location, moved into COVERS_DIR on start

#define FILES_PREVIEW           0       // Settings > Files: 1 = small pictures of images and videos in the panel, 0 = only the icon

// ------------------------------------------------------------------------------------
// Save files (the "data" folder must exist next to the executable)
// ------------------------------------------------------------------------------------
#define PROFILES_FILE           "data/profiles.dat"
#define AVATARS_DIR             "data/avatars"       // Downloaded profile pictures (DiceBear PNGs)
#define SETTINGS_FILE           "data/settings.dat"  // Console-wide settings
#define LICENSES_FILE           "data/licenses.txt"  // Shown on Settings > About > Licenses
#define SAVE_MAGIC              0x47535453u          // Identifies our profiles file
#define SAVE_VERSION            1                    // Increase when the Profile struct changes
#define SETTINGS_MAGIC          0x53545447u          // Identifies the settings file
#define GAME_COUNT              8                    // Size of the old demo-game arrays in Profile (save file layout)
