#pragma once

// ------------------------------------------------------------------------------------
// Notification: a small box in the place of the clock, so it covers no games and no tabs. The clock fades out before it fades in.
// It looks like the selected row of the small menus, in the color of the small keyboard.
// ------------------------------------------------------------------------------------

#include "core/app.h"

// What is in its circle: an icon (MenuIcon) or one of these
enum ToastIcon { TOAST_PROFILE = -1, TOAST_STAR = -2, TOAST_STAR_OFF = -3,       // Picture of the logged in profile; added to / removed from favorites
    TOAST_ERROR = -4 };             // Shown also when the notifications are off (Settings > Appearance > Top bar > Notifications)

// Shows a text for some seconds (like printf). Give it the translated text: Tr("...")
void ShowToast(App& app, int icon, float seconds, const char* format, ...);

float ToastClockAlpha();            // How visible the clock is now (0..1)

// Every frame, over the screen
void DrawToast(const App& app, const Frame& f);
