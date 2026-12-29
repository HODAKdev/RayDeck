#pragma once

#include "core/app.h"
#include "platform/platform.h"

// Items on the right of the top bar, left to right
// STATUS_PROFILE: the avatar of the logged-in profile (main menu only), ENTER opens its window (switch profile, power).
// Nobody logged in ("Who's playing?"): a power icon in the same place, its window has only the power items
enum StatusItem { STATUS_PROFILE, STATUS_SOUND, STATUS_WIFI, STATUS_BATTERY, STATUS_CLOCK, STATUS_COUNT,
    STATUS_POWER = STATUS_COUNT };      // Only in the control center (screens/menu/control_center.cpp), the last one there

// Draws the sound, Wi-Fi and battery icons, the clock and the date on the right of the top bar.
// "focus" (StatusItem, -1 = none) gets the white highlight (profile select: up arrow).
// Returns the left edge of what was drawn (the main menu puts the profile left of it).
// "profile": its avatar is drawn left of the icons, in a slot like theirs (main menu)
int DrawTopBarStatus(const App& app, const Frame& f, int focus = -1, const Profile* profile = nullptr);

// "Monday" and under it "85% * 28 Dec 2026", ending at "right", "mid" = the middle of both lines (control center)
void DrawDateBlock(const App& app, double time, float right, float mid, Color ink, Color small, bool withBattery);

// The Wi-Fi icon of the top bar with its signal, "c" = its middle, "h" = its height. The control center has the same one
void DrawTopBarWifi(double time, Vector2 c, float h, Color col);
// The same icon for any network. "signal" in %, -1 = unknown (all the waves)
void DrawWifiIcon(NetState state, int signal, Vector2 c, float h, Color col);
// The speaker, "c" = its middle. Sounds off: X; volume 0: no waves; 10-40 %: one; more: two
void DrawSoundIcon(const Settings& s, Vector2 c, float h, Color col);

// An icon (MenuIcon) with the focus look of the top bar items: circle, dark icon, ring and its name under it. "c" = its middle, "anim" keeps the fade (one per button,
// 0 at the start), "idle" = the icon without the focus, "size" = grid of the icon (UI px). Settings: the back arrow, all white; with "app" (the search in the main menu) it follows the settings of the top bar
void DrawTopBarButton(int icon, Vector2 c, const char* name, bool focused, float& anim, const App* app = nullptr, Color idle = WHITE, float size = 24.0f, float alpha = 1.0f);

// Height of the sound and Wi-Fi icons in the top bar, with the setting Top bar icons (Settings > Developer): others can be as big as they are
float TopBarIconHeight(const App& app);

// From the last drawn frame: is the item there (no battery on a desktop PC), which one is under
// the mouse (-1 = none)
bool StatusItemShown(int item);
int  StatusItemAt(Vector2 p);
bool TopBarClockAt(Vector2 p);                  // With the control center there is only the clock (the functions above find nothing): a click on it opens the center
Rectangle StatusItemRect(int item);             // Its highlight (circle / box) on the screen

// The same state the top bar shows (read every few seconds): false = no battery
bool     TopBarBattery(double time, int& percent, bool& charging);
int      BatteryLevel(int percent);             // Bar of the battery icons: 0-10 / -35 / -60 / -85 / more % = 0 .. 4
// Minutes until the battery is empty, or full with the charger ("filling"). -1 = not known (yet)
int      TopBarBatteryMinutes(double time, bool& filling);
NetState TopBarNetwork(double time, std::string* name = nullptr);     // name: of the Wi-Fi network, empty = not known

// White rounded box + pulsing ring, the focus look of the top bar items (the main menu tabs use it too)
void DrawTopBarFocusBox(Rectangle hr);
