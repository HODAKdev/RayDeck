#pragma once

#include "core/app.h"
#include "stores/library.h"

// Each screen has an Update (input + logic) and a Draw function.
// Draw is called inside BeginMode2D() with the virtual SCREEN_W x SCREEN_H coordinates.

// "Who's playing?"                                  (screen_profiles.cpp)
void UpdateProfilesScreen(App& app, const Frame& f);
void DrawProfilesScreen(const App& app, const Frame& f);

// New profile: name keyboard + "PIN or no PIN?"     (screen_new_profile.cpp)
void UpdateNewNameScreen(App& app, const Frame& f);
void DrawNewNameScreen(const App& app, const Frame& f);
void UpdateNewPinAskScreen(App& app, const Frame& f);
void DrawNewPinAskScreen(const App& app, const Frame& f);

// PIN pad                                           (screen_pin.cpp)
void UpdatePinScreen(App& app, const Frame& f);
void DrawPinScreen(const App& app, const Frame& f);

// Settings                                          (screen_settings.cpp)
void UpdateSettingsScreen(App& app, const Frame& f);
void DrawSettingsScreen(const App& app, const Frame& f);

// Main menu with the tile row                       (screen_menu.cpp)
void UpdateMenuScreen(App& app, const Frame& f);
void DrawMenuScreen(const App& app, const Frame& f);

// Power menu over the main menu (power_menu.cpp)
void OpenPowerMenu(App& app);
void UpdatePowerMenu(App& app, const Frame& f);
void DrawPowerMenu(const App& app, const Frame& f);

// Game details                                      (screen_details.cpp)
void UpdateDetailsScreen(App& app, const Frame& f);
void DrawDetailsScreen(const App& app, const Frame& f);

// Store login (Steam...) opened from the settings   (screen_store_login.cpp)
void UpdateStoreLoginScreen(App& app, const Frame& f);
void DrawStoreLoginScreen(const App& app, const Frame& f);
void OpenStoreLogin(App& app, int store);

// Terminal for the system shell, opened from Settings > Advanced    (screen_terminal.cpp)
void UpdateTerminalScreen(App& app, const Frame& f);
void DrawTerminalScreen(const App& app, const Frame& f);
void OpenTerminal(App& app);
void TerminalShutdown(void);        // Stops the shell (call before closing the window)
// Called by the library when a login attempt has finished
void StoreLoginResult(App& app, int store, bool ok, const char* error, int errorField);

// Loading + running "game"                          (screen_game.cpp)
void UpdateLoadingScreen(App& app, const Frame& f);
void DrawLoadingScreen(const App& app, const Frame& f);
void UpdatePlayingScreen(App& app, const Frame& f);
void DrawPlayingScreen(const App& app, const Frame& f);
