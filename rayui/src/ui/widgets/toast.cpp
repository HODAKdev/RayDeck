#include "ui/widgets/toast.h"
#include "core/storage.h"
#include "ui/widgets/small_keyboard.h"
#include "ui/widgets/avatars.h"
#include "ui/draw/ui.h"
#include "ui/layout.h"
#include "ui/draw/menu_icons.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string>

static const float kRight = SCREEN_W - 60.0f, kHeight = 44.0f;     // Ends where the clock does, in the middle of its row
static const float kIconR = 16.0f, kSide = 6.0f, kGap = 8.0f, kEnd = 18.0f;
static const float kMaxW = 560.0f, kMaxWDetails = 300.0f;           // Not over the tabs on the left, those of the game details end further right
static const int   kSize = 19;

// Shows a notification for some seconds, written like printf. When they are off in the settings, only errors
// are shown.
void ShowToast(App& app, int icon, float seconds, const char* format, ...)
{
    if (app.settings.noToasts && icon != TOAST_ERROR) return;

    va_list args;
    va_start(args, format);
    vsnprintf(app.toastText, sizeof(app.toastText), format, args);
    va_end(args);
    app.toastIcon = icon;
    app.toastTimer = seconds;
}

static float gShown = 0.0f;             // 0 = only the clock, 1 = only the notification; one fades out, then the other in
// How visible the clock is, it gives way to the notification.
float ToastClockAlpha() { return fmaxf(1.0f - 2.0f * gShown, 0.0f); }

// Draws the notification over the screen, every frame.
void DrawToast(const App& app, const Frame& f)
{
    static float width = 0.0f;
    const bool   on = app.toastTimer > 0.0f;
    if (!on && gShown <= 0.0f) return;
    gShown = fminf(fmaxf(gShown + (on ? f.dt : -f.dt) / 0.4f, 0.0f), 1.0f);

    // A new text while it is there only changes what is in it
    const float       maxW = app.screen == SCREEN_DETAILS ? kMaxWDetails : kMaxW;
    const std::string text = UiCutText(app.toastText, kSize, (int)(maxW - kSide - 2.0f * kIconR - kGap - kEnd));
    const float       w = roundf(kSide + 2.0f * kIconR + kGap + UiMeasure(text.c_str(), kSize) + kEnd);
    width = gShown < 0.5f ? w : width + (w - width) * (1.0f - expf(-f.dt * 18.0f));

    float a = fmaxf(2.0f * gShown - 1.0f, 0.0f);
    a = a * a * (3.0f - 2.0f * a);
    if (a <= 0.0f) return;

    // Comes from a bit higher while it fades in, like the keyboard from a bit lower
    const Rectangle r = { kRight - width, TOPBAR_CY - kHeight / 2.0f - roundf((1.0f - a) * 10.0f), width, kHeight };
    const Color     tint = FocusRingTint();
    SetFocusRingTint(SmallKeysColor());
    // Like a row of the settings that is not selected: no line around it. In the color of the keyboard. Settings > Appearance > Transparency
    // The corners: Settings > Appearance > Top bar > Notification corners
    const float corners[] = { 0.1f * SettingsRowH(), POPUP_RADIUS, 18.0f, kHeight / 2.0f };
    const float radius = corners[app.settings.toastCorners];
    BlurScreen(GetBlur(app.settings));
    DrawBlur(r, radius, a);
    DrawBoxBase(r, radius, a);
    DrawFocusBox(r, radius, MENU_BOX_CLEAR, 0.0f, a);

    const Vector2 c = { r.x + kSide + kIconR, r.y + kHeight / 2.0f };
    const Color   ink = UiTextInk();
    if (app.toastIcon == TOAST_PROFILE && app.activeProfile >= 0)
    {
        const Profile& p = app.profiles[app.activeProfile];
        DrawAvatarEx(c, kIconR - 1.0f, p.color, p.name, p.avatarStyle, p.avatarSeed, a);
    }
    else if (app.toastIcon == TOAST_STAR)     DrawStarShape(c, 10.0f, Fade(Color{ 255, 200, 40, 255 }, a));
    else if (app.toastIcon == TOAST_STAR_OFF) DrawStarShape(c, 10.0f, Fade(ink, 0.45f * a));
    else DrawMenuIcon(app.toastIcon == TOAST_ERROR ? MI_INFO : app.toastIcon < 0 ? MI_PROFILE : app.toastIcon, c, 22.0f, Fade(ink, a));
    UiTextMiddle(text.c_str(), (int)roundf(c.x + kIconR + kGap), c.y, kSize, Fade(ink, a));
    SetFocusRingTint(tint);
}
