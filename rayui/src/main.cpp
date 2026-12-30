/*******************************************************************************************
*
*   PS4-style game launcher menu (raylib)
*
*   Features:
*     - "Who's playing?" profile screen at startup with a "+" tile to create a profile
*     - Profile creation: on-screen keyboard for the name, optional PIN (entered twice)
*     - Optional PIN per profile, entered on an on-screen numeric pad
*     - Per-profile data (favorites, play time, theme) saved to data/profiles.dat
*     - 16:9 window in fixed sizes (Settings > Resolution), the UI scales with it,
*       F11 toggles fullscreen
*     - Horizontal tile row with smooth scrolling and zoom on the selected tile
*     - Pulsing glow around the selected tile
*     - Animated particle background with switchable color themes
*     - Live clock, profile name and category tabs in the top bar
*     - Favorites system (star icon on tile) with an "All / Favorites" filter
*     - Info panel: genre, description, play time and rating
*     - Game details screen (cover, genre, description, play time, rating)
*       with PLAY / Favorite / Back buttons
*     - Fake game launch from the details screen: loading screen with progress bar,
*       then a demo "game" screen
*     - Play time is tracked while a game is running
*     - Keyboard, mouse (click + wheel) and gamepad support
*     - Toast notifications and fade transitions between screens
*     - Custom TrueType font (data/fonts/GoogleSans.ttf)
*     - Steam account per profile (Settings > Steam account): SteamID / profile name +
*       Web API key typed on the same on-screen keyboard. The owned games are shown
*       with 600x900 covers on portrait tiles (no store = "No games yet"). Installed games start
*       through the Steam client. Other stores (Epic...) plug in through store.h.
*
*   Controls:
*     Profile screen:
*       LEFT / RIGHT  or  D-Pad / mouse hover   Choose a profile (or the "+" tile)
*       ENTER / SPACE or  gamepad A / click     Select
*       ESC                                     Back (or quit if nobody is logged in)
*     Name screen (new profile):
*       ARROWS or D-Pad                         Move over the on-screen keyboard
*       ENTER or gamepad A / click              Press the highlighted key (use the OK key to finish)
*       Type on the real keyboard               Write the name directly; then ENTER = OK
*       BACKSPACE                               Delete a letter
*       DELETE                                  Clear the whole name
*       SHIFT key: tap = next letter capital, tap again = CAPS until SPACE, tap again = off
*       ESC or gamepad B                        Cancel
*     PIN screen:
*       0-9 / BACKSPACE                         Type / delete a digit
*       ARROWS or D-Pad                         Move over the on-screen keypad
*       ENTER / SPACE or  gamepad A / click     Press the highlighted key
*       ESC or gamepad B                        Back
*     Menu:
*       LEFT / RIGHT  or  D-Pad / mouse wheel   Select a game
*       ENTER / SPACE or  gamepad A / click     Open the details of the selected game
*       F             or  gamepad Y             Toggle favorite
*       TAB / SHIFT+TAB  or  gamepad RB / LB       Switch tab: All Games / Favorites / Installed
*       T                                       Cycle through color themes
*       P             or  gamepad Select        Switch profile
*       S             or  gamepad Start         Open the settings
*       UP                                      Focus the settings gear in the top bar (ENTER opens it, DOWN goes back)
*     Settings screen:
*       UP / DOWN                               Choose an option (time format, show date, theme, Steam account)
*       ENTER / SPACE / LEFT / RIGHT / click    Change the option (24-hour <-> 12-hour AM/PM, On <-> Off, theme)
*                                               Steam account: connect, or press twice to disconnect
*     Store login screen:
*       Same keys as the name screen, CTRL+V pastes. ENTER/OK = next field, ESC = previous field
*       ESC / BACKSPACE or gamepad B            Back to the menu
*       F11                                     Toggle fullscreen (works on every screen)
*       ESC / power icon  or  gamepad Guide     Power menu: switch profile, sleep, restart, shut down, close
*     Details screen:
*       LEFT / RIGHT  or  D-Pad / mouse hover   Choose a button (PLAY / Favorite / ... / Back)
*       UP / DOWN     or  D-Pad                 Page tabs / screenshots or text / buttons (ENTER: screenshot full screen)
*       TAB           or  gamepad RB / LB       Page: Overview / Requirements / Reviews
*       ENTER / SPACE or  gamepad A / click     Press the chosen button
*       ESC / BACKSPACE or gamepad B            Back to the menu
*
********************************************************************************************/

// Source layout (src/ is the include root, e.g. #include "core/app.h"):
//   main.cpp                     window, main loop, screen dispatch
//   core/      config.h          constants (screen size, limits, file paths, font)
//              types.h           data types (Game, Theme, Profile, Settings, TextInput, ScreenState, ...)
//              app.h/.cpp        App state struct + login / save / create profile
//              log.h/.cpp        console log (spdlog)
//              storage.h/.cpp    settings and profiles saving/loading, PIN hashing
//   ui/        layout.h/.cpp     positions/rectangles of tiles, buttons and keys
//              language.h/.cpp   translations (data/languages)
//              display.h/.cpp    window size, fullscreen
//     draw/    ui.h              font, drawing helpers and input for all screens. Its files:
//              ui_text.cpp       font, measuring, wrapping     ui_shapes.cpp      stars, icons, round rectangles
//              ui_look.cpp       focus ring, buttons, rows     ui_controls.cpp    switch, slider, scroll bar
//              ui_background.cpp gradient, particles           ui_input.cpp       mouse, held arrows
//              ui.cpp            avatars, covers, toast        menu_icons.h       shapes of the icons
//     widgets/ topbar.h/.cpp     top bar: avatar, sound, Wi-Fi, battery, clock
//              rows.h/.cpp       rows of the settings, one call per row (Toggle, Slider, Select, ...)
//              hints.cpp         button hints at the bottom
//              toast.h/.cpp      notifications in the place of the clock
//              keyboard.h/.cpp   text box for the profile name and store login
//              small_keyboard.*  small full keyboard (search and the text boxes)
//              avatars.h/.cpp    pictures of the profiles
//   screens/   screens.h         Update/Draw functions of every screen
//              screen_*.cpp      start, game details, running game, screen saver
//     menu/    main menu, search, control center, windows of the top bar, power menu
//     profile/ "Who's playing?", new profile, picture, PIN
//     settings/ settings, store login, system info, licenses
//   stores/    store.h/.cpp      game store interface (Steam, Epic) + list of the stores
//              store_*.cpp       one file per store
//              shots.h/.cpp      screenshots for the game details
//              pc_check.h/.cpp   compares the requirements of a game with this computer
//     library/ library.h/.cpp    store logins per profile, list of the games, covers
//              library_*.cpp     its parts: files, worker threads, background art, game info (see library_parts.h)
//              art_colors.h/.cpp colors taken from the pictures
//   audio/     sound.h/.cpp      UI sounds (data/sounds/<pack>)
//   platform/  platform.h        OS services: HTTP, image decoding, encryption, battery, URLs
//              platform_win.cpp  Windows implementation of platform.h
//   util/      timeutil.h/.cpp   clock, date and play time formatting

#include "raylib.h"
#include "core/app.h"
#include "core/log.h"
#include "stores/library/library.h"
#include "stores/shots.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "screens/screens.h"
#include "ui/layout.h"
#include "ui/draw/ui.h"
#include "ui/widgets/toast.h"
#include "ui/language.h"
#include "ui/widgets/avatars.h"
#include "ui/display.h"
#include "core/storage.h"

#include <math.h>
#include <set>
#include <vector>

// ------------------------------------------------------------------------------------
// Main program
// ------------------------------------------------------------------------------------
// Fills f.visible with the indexes of the games shown in the menu (depends on the filter)
// and keeps the selection inside the list (e.g. after removing a favorite)
static void BuildVisibleList(App& app, Frame& f)
{
    f.visible.clear();
    f.visible.reserve(app.games.size());
    for (int i = 0; i < (int)app.games.size(); i++)
    {
        if (GameInFilter(app, app.games[i])) f.visible.push_back(i);
    }
    f.visibleCount = (int)f.visible.size();

    if (app.selected >= f.visibleCount) app.selected = (f.visibleCount > 0) ? f.visibleCount - 1 : 0;
}

// The whole program: start, then the loop that runs once per frame (update of the open screen, then drawing
// it), then the end. A new screen has to be added to both "switch" lists in the loop.
int main(void)
{
    // --- Log: every message of raylib goes through spdlog, the level name is colored ------
    LogInit("%H:%M:%S  %^%-8l%$  %v");      // Style: 22:05:01  info      TEXTURE: ...
    LogSetColor(LOG_DEBUG,   LOGC_CYAN);
    LogSetColor(LOG_INFO,    LOGC_GREEN);
    LogSetColor(LOG_WARNING, LOGC_YELLOW);
    LogSetColor(LOG_ERROR,   LOGC_RED);
    LogSetColor(LOG_FATAL,   LOGC_PURPLE);
    SetTraceLogCallback(LogRaylib);
    TraceLog(LOG_INFO, "%s %s", WINDOW_NAME, APP_VERSION);

    // Window flags (must be set BEFORE the window is created):
    //  - 4x MSAA antialiasing
    //  - Hidden until the saved size is applied (no small window flashing first)
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIDDEN);     // Not resizable: the size comes from Settings > Resolution / F11 (always 16:9)

    InitWindow(SCREEN_W, SCREEN_H, WINDOW_NAME);
    SetExitKey(KEY_NULL);           // Disable the default "ESC closes the window" behaviour
    SetDarkTitleBar(GetWindowHandle());   // Black title bar instead of the white one
#if SHOW_FPS
    // Debug: graphics card name for the FPS corner, e.g. "NVIDIA GeForce RTX 3060 (GPU)"
    std::string gpuText = GetGpuName() + (IsIntegratedGpu(GetGpuName()) ? "  (iGPU)" : "  (GPU)");
#endif
    HideCursor();

    // --- Load the UI font (must happen after InitWindow) ---------------------------
    // ASCII + Latin-1 + Latin Extended-A (accents in game names, Slovak letters)
    // + a few symbols used in store titles (dashes, quotes, TM).
    // If the file is missing, raylib prints a warning and falls back to its default font.
    LanguageScan();
    std::set<int> letters;              // Also those of the languages in data/languages (Greek, Cyrillic, ...)
    for (int c : LanguageCodepoints()) if (c >= 32) letters.insert(c);
    for (int c = 32; c <= 126; c++)  letters.insert(c);
    for (int c = 160; c <= 383; c++) letters.insert(c);
    const int symbols[] = { 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x2122 };
    for (int c : symbols) letters.insert(c);
    std::vector<int> codepoints(letters.begin(), letters.end());
    gFont = LoadUiFont(FONT_PATH, FONT_LOAD_SIZE, codepoints.data(), (int)codepoints.size());

    // --- Games, themes, profiles, settings and particles -------------------------------
    App app;
    AppInit(app);
    ApplyDisplay(app.settings);   // Saved window size / fullscreen
    ApplyFrameRate(app.settings);
    LibraryInit();
    SoundInit();             // UI sounds from data/sounds/<pack> (missing files stay silent)
    BeginDrawing();          // A black picture first, so the window does not flash white when it appears
    ClearBackground(BLACK);
    EndDrawing();
    ClearWindowState(FLAG_WINDOW_HIDDEN);   // Show the window, already in its final size

    // ================================================================================
    // Main loop
    // ================================================================================
    while (app.running && !WindowShouldClose())
    {
        Frame f;
        f.dt = GetFrameTime();
        f.time = GetTime();

        // Fullscreen toggle (works on every screen): fullscreen <-> the last window size
        if (IsKeyPressed(KEY_F11))
        {
            static unsigned char lastWindowed = 0;
            if (app.settings.resolution == RESOLUTION_FULLSCREEN) app.settings.resolution = lastWindowed;
            else { lastWindowed = app.settings.resolution; app.settings.resolution = RESOLUTION_FULLSCREEN; }
            SaveSettings(&app.settings);
            ApplyDisplay(app.settings);
        }

        // --- Window scaling: the UI is designed for SCREEN_W x SCREEN_H and is scaled
        //     to fit the window while keeping the aspect ratio (black bars if needed) ---
        float winW = (float)GetScreenWidth();
        float winH = (float)GetScreenHeight();
        float viewScale = fminf(winW / SCREEN_W, winH / SCREEN_H);
        Camera2D cam = { Vector2{ (winW - SCREEN_W * viewScale) / 2.0f, (winH - SCREEN_H * viewScale) / 2.0f },
                         Vector2{ 0.0f, 0.0f }, 0.0f, viewScale };

        // Mouse position converted to the virtual UI coordinates
#if DISABLE_MOUSE
        // Mouse switched off: far outside the screen and never moving, so nothing is hovered
        f.mouse = Vector2{ -10000.0f, -10000.0f };
        f.mouseMove = Vector2{ 0.0f, 0.0f };
#else
        f.mouse = GetScreenToWorld2D(GetMousePosition(), cam);
        f.mouseMove = GetMouseDelta();
#endif

        // --- Results from the store threads (new library, downloaded covers) ---------
        SoundApplySettings(&app.settings);
        ApplyFrameRate(app.settings);
        LibraryPoll(app);

        // --- Build the list of visible games (depends on the filter) -----------------
        BuildVisibleList(app, f);

        // --- Update background particles ---------------------------------------------
        bool startupShown = UpdateStartup(f);            // Particle intro when the launcher starts
        bool saverShown = UpdateScreenSaver(app, f);     // Black screen after the idle time
        UpdateParticles(app.particles, app.settings.particleStyle, f.dt);
        AvatarsUpdate();         // Finished profile picture downloads
        UpdateInputDevice();     // Keyboard or gamepad icons in the hints
        SetParallaxEnabled(!app.settings.noParallax);
        SetLanguage(app.settings.language);
        SetNavRepeatEnabled(!app.settings.noNavRepeat);
        SetBottomHintsVisible(!app.settings.hideHints, !app.settings.noHintStrip, f.dt);
        SetFocusRingPulse(app.settings.focusPulse);
        SetFocusRingThick(GetRingThick(app.settings));
        SetButtonStyle(app.settings.buttonStyle);
        SetSettingsRowH(GetSettingsRowH(app.settings));

        // --- Update timers -------------------------------------------------------------
        // Start of the program: the first frames are long (pictures still load), they would eat the whole
        // fade. The screen stays black until 3 smooth frames in a row (1 second at most), then it fades in.
        static int   smoothFrames = 0;
        static float startWait = 0.0f;
        if (smoothFrames < 3 && startWait < 1.0f)
        {
            smoothFrames = (f.dt > 0.0f && f.dt < 0.03f) ? smoothFrames + 1 : 0;
            startWait += fminf(f.dt, 0.1f);
            app.fade = 1.0f;
        }
        // One long frame (a screen that loads something) takes only a small step
        else if (app.fade > 0.0f) app.fade = fmaxf(app.fade - fminf(f.dt, 1.0f / 30.0f) * 3.0f, 0.0f);
        if (app.toastTimer > 0.0f) { app.toastTimer -= f.dt;   if (app.toastTimer < 0.0f) app.toastTimer = 0.0f; }
        if (app.pinShake > 0.0f) { app.pinShake -= f.dt * 2.0f; if (app.pinShake < 0.0f)  app.pinShake = 0.0f; }
        if (app.disconnectTimer > 0.0f) { app.disconnectTimer -= f.dt; if (app.disconnectTimer < 0.0f) app.disconnectTimer = 0.0f; }
        if (app.deleteProfileTimer > 0.0f) { app.deleteProfileTimer -= f.dt; if (app.deleteProfileTimer < 0.0f) app.deleteProfileTimer = 0.0f; }

        // Smooth scrolling: the animated position chases the selected index
        // Parallax: the particles follow the tile row sideways (one tile = TILE_W + TILE_GAP px)
        float oldScroll = app.scroll;
        app.scroll += (app.selected - app.scroll) * (1.0f - expf(-10.0f * f.dt));     // Never past the target, even in a very long frame
        if (app.screen == SCREEN_MENU) ParticlesParallax((app.scroll - oldScroll) * (TILE_W + TILE_GAP), 0.0f);

        // Load the covers near the selection, free the far ones
        LibraryUpdateCovers(app, f);

        // Background colors follow the selected game (smooth fade)
        AppUpdateBackground(app, f);
        SetRowLook(1.0f - GetTransparency(app.settings) / 100.0f, app.settings.clearRows, app.settings.whiteRows, app.background.top, app.background.bottom);
        SetPanelStyle(app.settings.panelStyle);
        LibraryUpdateBackdrop(app, f);

        // ================================================================================
        // Input + logic, depends on the current screen (none while the screen saver is on)
        // ================================================================================
        if (!saverShown && !startupShown && !UpdateControlCenter(app, f))     // The open control center gets the input instead of the screen
        switch (app.screen)
        {
        case SCREEN_PROFILES:    UpdateProfilesScreen(app, f);   break;
        case SCREEN_NEW_AVATAR:  UpdateNewAvatarScreen(app, f);  break;
        case SCREEN_NEW_PINASK:  UpdateNewPinAskScreen(app, f);  break;
        case SCREEN_PIN:         UpdatePinScreen(app, f);        break;
        case SCREEN_SETTINGS:    UpdateSettingsScreen(app, f);   break;
        case SCREEN_MENU:        UpdateMenuScreen(app, f);       break;
        case SCREEN_DETAILS:     UpdateDetailsScreen(app, f);    break;
        case SCREEN_LOADING:     UpdateLoadingScreen(app, f);    break;
        case SCREEN_PLAYING:     UpdatePlayingScreen(app, f);    break;
        case SCREEN_STORE_LOGIN: UpdateStoreLoginScreen(app, f); break;
        case SCREEN_LICENSES:    UpdateLicensesScreen(app, f);   break;
        case SCREEN_SYSINFO:     UpdateSysInfoScreen(app, f);    break;
        case SCREEN_FILES:       UpdateFilesScreen(app, f);      break;
        case SCREEN_RENAME:      UpdateRenameScreen(app, f);     break;
        }

        // The update may have replaced the games (other profile logged in, library synced,
        // filter changed): rebuild the list, so the drawing never uses old indexes
        BuildVisibleList(app, f);

        // ================================================================================
        // Drawing (everything is drawn in virtual coordinates and scaled by the camera)
        // ================================================================================
        BeginDrawing();
        ClearBackground(BLACK);         // Also the color of the black bars around the UI

        BeginMode2D(cam);

        SetBottomHintsFade(1.0f - app.centerAnim);
        switch (app.screen)
        {
        case SCREEN_PROFILES:    DrawProfilesScreen(app, f);   break;
        case SCREEN_NEW_AVATAR:  DrawNewAvatarScreen(app, f);  break;
        case SCREEN_NEW_PINASK:  DrawNewPinAskScreen(app, f);  break;
        case SCREEN_PIN:         DrawPinScreen(app, f);        break;
        case SCREEN_SETTINGS:    DrawSettingsScreen(app, f);   break;
        case SCREEN_MENU:        DrawMenuScreen(app, f);       break;
        case SCREEN_DETAILS:     DrawDetailsScreen(app, f);    break;
        case SCREEN_LOADING:     DrawLoadingScreen(app, f);    break;
        case SCREEN_PLAYING:     DrawPlayingScreen(app, f);    break;
        case SCREEN_STORE_LOGIN: DrawStoreLoginScreen(app, f); break;
        case SCREEN_LICENSES:    DrawLicensesScreen(app, f);   break;
        case SCREEN_SYSINFO:     DrawSysInfoScreen(app, f);    break;
        case SCREEN_FILES:       DrawFilesScreen(app, f);      break;
        case SCREEN_RENAME:      DrawRenameScreen(app, f);     break;
        }

        SetBottomHintsFade(1.0f);
        DrawControlCenter(app, f);
        if (app.screen != SCREEN_LOADING && app.screen != SCREEN_PLAYING) DrawToast(app, f);

        // Black overlay used for fade-in transitions between screens
        if (app.fade > 0.0f) DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, app.fade));

        DrawScreenSaver(app, f);        // Over everything, when idle long enough
        DrawStartup(f);                 // Intro over everything (only at startup)

        EndMode2D();

#if SHOW_FPS
        // Debug: frames per second in the top-left corner of the window (not scaled with the UI)
        {
            char fps[16];
            snprintf(fps, sizeof(fps), "%d FPS", GetFPS());
            UiText(fps, 6, 4, 14, Fade(WHITE, 0.6f));
            UiText(gpuText.c_str(), 6, 20, 12, Fade(WHITE, 0.45f));
        }
#endif
        EndDrawing();
    }

    AppSaveActive(app);     // Make sure the data of the active profile is saved on exit
    LibraryShutdown(app);   // Stop the store threads and free the cover textures
    UnloadFont(gFont);      // Free the font texture before closing the window
    ShotsShutdown();        // Game screenshots
    AvatarsShutdown();      // Wait for picture downloads, free their textures
    SoundShutdown();
    CloseWindow();
    return 0;
}
