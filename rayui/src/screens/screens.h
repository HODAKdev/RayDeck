#pragma once

#include "core/app.h"
#include "ui/widgets/keyboard.h"
#include "stores/library/library.h"

// Each screen has an Update (input + logic) and a Draw function.
// Draw is called inside BeginMode2D() with the virtual SCREEN_W x SCREEN_H coordinates.

// "Who's playing?"                                  (screen_profiles.cpp)
void UpdateProfilesScreen(App& app, const Frame& f);
void DrawProfilesScreen(const App& app, const Frame& f);

// Renaming a profile + "PIN or no PIN?"              (screen_new_profile.cpp)
void UpdateRenameScreen(App& app, const Frame& f);     // Rename the logged in profile (from the settings)
void DrawRenameScreen(const App& app, const Frame& f);
void OpenRenameProfile(App& app);

// Creating, changing and renaming a profile share one layout (UI px). On the left the picture with the name, on the right the
// colors and pictures, or the keyboard in their place. The picture starts where the keyboard does and the name ends where it ends
#define PROFILE_X       60.0f           // Left edge: title, left column
#define PROFILE_RIGHT_X 448.0f          // Right column: as wide as the keyboard (772), so it ends 60 px before the right edge, like the hints and the top bar
#define PROFILE_RIGHT_W 772.0f
#define PROFILE_TITLE_Y 80.0f           // Middle of the title
#define NAME_AVATAR     Vector2{ 210.0f, 328.0f }
#define NAME_AVATAR_R   88.0f
#define NAME_BOX        Rectangle{ PROFILE_X, 454.0f, 300.0f, 48.0f }
#define NAME_KEYS       Vector2{ PROFILE_RIGHT_X, 240.0f }
void DrawProfileTitle(const char* title);
TextInputResult UpdateNameInput(App& app, const Frame& f, Vector2 keysAt = NAME_KEYS);      // Typing the name, with the arrow in the corner (the same as CANCEL)
void DrawNameInput(const App& app, const Frame& f, float open); // The text box and the keyboard, "open" as in TextInputDraw
void NameInputHints(const App& app);

// Search in the main menu: small keyboard over it   (screen_search.cpp)
void OpenSearch(App& app);
void EndSearch(App& app);                               // Back to the tab it was started from
void UpdateSearch(App& app, const Frame& f);            // While App::searchOpen: gets all the input
void DrawSearch(const App& app, const Frame& f);

void UpdateNewPinAskScreen(App& app, const Frame& f);
void DrawNewPinAskScreen(const App& app, const Frame& f);
void UpdateNewAvatarScreen(App& app, const Frame& f);   // Color or generated picture (screen_new_avatar.cpp)
void OpenNewProfile(App& app);                          // New profile: starts with typing its name
void OpenChangeAvatar(App& app);                        // Same screen from the settings: new picture for the logged in profile
void DrawNewAvatarScreen(const App& app, const Frame& f);

// PIN pad                                           (screen_pin.cpp)
void UpdatePinScreen(App& app, const Frame& f);
void DrawPinScreen(const App& app, const Frame& f);

// Settings                                          (screen_settings.cpp)
void UpdateSettingsScreen(App& app, const Frame& f);
void DrawSettingsScreen(const App& app, const Frame& f);
bool UpdateBackButton(const Frame& f, bool& up, bool& down, bool atTop, bool atLeft = false);          // Arrow in the top left corner of the settings, system info, licenses and game details, true = go back (the arrow, ESC or B).
                                                // UP at the top of the list selects it, DOWN goes back to the list: then up / down are used up.
                                                // The same with LEFT ("atLeft" = nothing else is on that side) and RIGHT: the caller skips its own keys when the arrow was selected before
bool BackSelected(void);                        // The arrow is highlighted instead of a row
void SelectBack(void);
void UnselectBack(void);                        // The mouse went to a row
const char* BackHints(const char* hints);       // Hints for the bottom: "hints", or those of the highlighted arrow
void DrawBackButton(void);
void DrawCloseButton(float alpha);              // The same button as an X, over a picture. UpdateBackButton is for both
Vector2 BackButtonCenter(void);

// Main menu with the tile row                       (screen_menu.cpp)
void UpdateMenuScreen(App& app, const Frame& f);
void DrawMenuScreen(const App& app, const Frame& f);

// Power menu over the main menu (power_menu.cpp)
void OpenSettings(App& app);            // From the main menu (key S, or the window of the avatar)
void OpenPowerMenu(App& app);
void UpdatePowerMenu(App& app, const Frame& f);
void DrawPowerMenu(const App& app, const Frame& f);
// The same items in the window of the avatar (quick_panel.cpp), item = 0 .. POWER_ITEM_COUNT - 1
const char* PowerItemLabel(const App& app, int item);     // Its name, or the question while it waits for the second press
void PressPowerItem(App& app, int item);
void UpdatePowerConfirm(App& app, float dt);              // Every frame: forgets the first press after a while

// Quick panel: small window under its icon with the rows of one top bar item: sound (volume, on / off),
// network, battery or date and time (quick_panel.cpp).
// "statusItem": StatusItem that was pressed.
void OpenQuickPanel(App& app, int statusItem);
void UpdateQuickPanel(App& app, const Frame& f);
void DrawQuickPanel(const App& app, const Frame& f);
void DrawQuickPanelDim(const App& app);         // Darkens the screen behind it: call before the top bar icons, they stay bright
void DrawMenuBox(const App& app, Rectangle r, float focus, float alpha);     // One box of such a menu, for menus of other screens

// Control center: row of icons at the bottom over the screen, with the same windows above them (control_center.cpp)
bool  ControlCenterOn(const App& app);                      // Settings > Appearance > Control center > Control center
void  OpenControlCenter(App& app);
void  CloseControlCenter(App& app);
bool  UpdateControlCenter(App& app, const Frame& f);        // Every frame before the screen, true = it took the input
void  DrawControlCenter(const App& app, const Frame& f);    // After the screen
float ControlCenterItemX(const App& app, double time, int item);     // Middle of an icon
Color ControlCenterShade(const App& app);    // Color of its shadow, also under its boxes and circles when they are solid (Settings > Appearance > Transparency)
void  DrawCenterShade(const App& app, float a);                // The dimming and the shadow behind it, also behind the keyboard of the search

// Game details                                      (screen_details.cpp)
void UpdateDetailsScreen(App& app, const Frame& f);
void DrawDetailsScreen(const App& app, const Frame& f);

// Store login (Steam...) opened from the settings   (screen_store_login.cpp)
void UpdateStoreLoginScreen(App& app, const Frame& f);
void DrawStoreLoginScreen(const App& app, const Frame& f);
void OpenStoreLogin(App& app, int store);
// Called by the library when a login attempt has finished
void StoreLoginResult(App& app, int store, bool ok, const char* error, int errorField);

// Licenses of the used libraries and assets, read from data/licenses.txt   (screen_licenses.cpp)
void UpdateLicensesScreen(App& app, const Frame& f);
void DrawLicensesScreen(const App& app, const Frame& f);
void OpenLicensesScreen(App& app);

// Hardware and software info, settings style   (screen_sysinfo.cpp)
void UpdateSysInfoScreen(App& app, const Frame& f);
void DrawSysInfoScreen(const App& app, const Frame& f);
void OpenSysInfoScreen(App& app);

// Folders and files of the computer, settings style   (screen_files.cpp)
void UpdateFilesScreen(App& app, const Frame& f);
void DrawFilesScreen(const App& app, const Frame& f);
void OpenFilesScreen(App& app);

// Loading + running "game"                          (screen_game.cpp)
void UpdateLoadingScreen(App& app, const Frame& f);
void DrawLoadingScreen(const App& app, const Frame& f);
void UpdatePlayingScreen(App& app, const Frame& f);
void DrawPlayingScreen(const App& app, const Frame& f);

// Screen saver: black screen with the particles after some idle time   (screen_saver.cpp)
// Not a normal screen: it lies over the current one, which stays as it was.
extern const int kScreenSaverMinutes[SCREEN_SAVER_OPTIONS];   // 0 = off
bool UpdateScreenSaver(App& app, const Frame& f);   // true = the saver is shown (the screen gets no input)
void DrawScreenSaver(const App& app, const Frame& f);

// Startup animation over everything when the launcher starts   (screen_startup.cpp)
bool UpdateStartup(const Frame& f);     // true = still running (the screen gets no input)
void DrawStartup(const Frame& f);
