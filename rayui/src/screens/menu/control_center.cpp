// Control center: a row of icons at the bottom that slides in over the screen (ESC in the main menu and on "Who's playing?",
// Guide or F1 also in the game details, not in the settings). An icon opens its window above it (quick_panel.cpp).
// Settings > Appearance > Control center > Control center turns it off: then the icons of the top bar open the same windows, like before.
//
// A new icon: its item in StatusItem (ui/widgets/topbar.h), here in CenterItems, ItemName and DrawItemIcon, its rows in quick_panel.cpp
#include "screens/screens.h"
#include "audio/sound.h"
#include "core/storage.h"
#include "ui/widgets/avatars.h"
#include "ui/draw/menu_icons.h"
#include "ui/widgets/topbar.h"
#include "ui/draw/ui.h"
#include "ui/language.h"
#include "util/timeutil.h"

#include <math.h>

static const int kMaxItems = STATUS_COUNT + 1;

// Is the control center turned on in the settings? When it is off, the top bar has its icons instead.
bool ControlCenterOn(const App& app) { return !app.settings.noControlCenter; }
// Color of the shadow behind the control center: black, or a dark shade of the game or background with Shadow
// color on.
Color ControlCenterShade(const App& app)
{
    if (!app.settings.centerShadeColor) return BLACK;
    // The focus has the color of the game only in these two, on the profile select it is white: there the color of the background
    const bool game = app.screen == SCREEN_MENU || app.screen == SCREEN_DETAILS;
    if (!game && app.settings.blackBack) return BLACK;      // No color over the black background
    return ColorLerp(BLACK, game ? FocusRingTint() : BrightColor(app.background.top), CENTER_SHADE_COLOR);
}

// The shown icons, left to right. Nobody logged in: no profile; a desktop PC: no battery
static int CenterItems(const App& app, double time, int* items)
{
    int  n = 0, percent = 0;
    bool charging = false;
    if (app.activeProfile >= 0) items[n++] = STATUS_PROFILE;
    items[n++] = STATUS_SOUND;
    items[n++] = STATUS_WIFI;
    if (TopBarBattery(time, percent, charging)) items[n++] = STATUS_BATTERY;
    items[n++] = STATUS_POWER;
    return n;
}

// Circle of an icon; the whole row is centered on the screen
static Rectangle CenterRect(int index, int count)
{
    const float w = count * CENTER_ICON_SIZE + (count - 1) * CENTER_ICON_GAP;
    return Rectangle{ roundf((SCREEN_W - w) / 2.0f) + index * (CENTER_ICON_SIZE + CENTER_ICON_GAP), CENTER_ICON_TOP, CENTER_ICON_SIZE, CENTER_ICON_SIZE };
}

// Place of an icon in the row, 0 when it is not there any more.
static int IndexOf(int item, const int* items, int count)
{
    for (int i = 0; i < count; i++) if (items[i] == item) return i;
    return 0;                                   // Not there any more (battery, profile): the first one
}

// Middle of an icon on the x axis, so the small menu can open right above it.
float ControlCenterItemX(const App& app, double time, int item)
{
    int       items[kMaxItems];
    const int count = CenterItems(app, time, items);
    Rectangle r = CenterRect(IndexOf(item, items, count), count);
    return r.x + r.width / 2.0f;
}

// Opens the control center without any of its menus.
void OpenControlCenter(App& app)
{
    app.centerOpen = true;
    app.quickOpen = false;
    app.statusFocus = -1;
    PlayUiSound(SND_OPEN);
}

// Closes the control center together with the menu above it.
void CloseControlCenter(App& app)
{
    app.centerOpen = false;
    app.quickOpen = false;
    app.powerConfirm = -1;
}

// Screens where Guide / F1 opens it: not in the settings and their pages, while a text is typed or a game runs
static bool CanOpenHere(int screen)
{
    return screen == SCREEN_MENU || screen == SCREEN_PROFILES || screen == SCREEN_DETAILS;
}

// Input and fading of the control center, every frame before the screen behind it. true = it took the input,
// the screen gets none.
bool UpdateControlCenter(App& app, const Frame& f)
{
    if (!ControlCenterOn(app))
    {
        app.centerOpen = false;
        app.centerAnim = 0.0f;
        return false;
    }
    const float k = 1.0f - expf(-f.dt * 14.0f);
    app.centerAnim += ((app.centerOpen ? 1.0f : 0.0f) - app.centerAnim) * k;
    app.quickAnim += ((app.quickOpen ? 1.0f : 0.0f) - app.quickAnim) * k;

    const bool gamepad = IsGamepadAvailable(0);
    const bool guide = IsKeyPressed(KEY_F1) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE));
    if (!app.centerOpen)
    {
        if (app.searchOpen) return false;       // Typing in the search
        if (guide && CanOpenHere(app.screen)) { OpenControlCenter(app); return true; }
        // With the mouse: a click on the clock
        if (MouseClicked() && (app.screen == SCREEN_MENU || app.screen == SCREEN_PROFILES) && TopBarClockAt(f.mouse)) { OpenControlCenter(app); return true; }
        return false;
    }

    int       items[kMaxItems];
    const int count = CenterItems(app, f.time, items);
    int       sel = IndexOf(app.centerItem, items, count);
    int       hover = -1;
    for (int i = 0; i < count; i++) if (CheckCollisionPointRec(f.mouse, CenterRect(i, count))) hover = i;
    if (guide)
    {
        CloseControlCenter(app);
        PlayUiSound(SND_CLOSE);
        return true;
    }

    // ----- A window is open: it gets the input, only a click on another icon goes there -----
    if (app.quickOpen)
    {
        if (hover >= 0 && MouseClicked() && items[hover] != app.quickItem)
        {
            app.centerItem = items[hover];
            OpenQuickPanel(app, app.centerItem);
        }
        else UpdateQuickPanel(app, f);
        return true;
    }

    // ----- The icons -----
    const int old = sel;
    if (NavLeft() && sel > 0)           sel--;
    if (NavRight() && sel < count - 1)  sel++;
    if (hover >= 0 && (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f || MouseClicked())) sel = hover;
    app.centerItem = items[sel];
    if (sel != old) PlayUiSound(SND_MOVE);

    const bool open = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_UP) || (hover >= 0 && MouseClicked()) ||
        (gamepad && (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP)));
    const bool close = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) || (hover < 0 && MouseClicked()) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
    if (open) OpenQuickPanel(app, app.centerItem);
    else if (close)
    {
        CloseControlCenter(app);
        PlayUiSound(SND_CLOSE);
    }
    return true;
}

// Name shown at the selected icon.
static const char* ItemName(const App& app, double time, int item)
{
    switch (item)
    {
    case STATUS_PROFILE: return app.profiles[app.activeProfile].name;
    case STATUS_SOUND:   return Tr("Volume");
    case STATUS_WIFI:    return TopBarNetwork(time) == NET_WIRED ? "Ethernet" : "Wi-Fi";
    case STATUS_BATTERY: return Tr("Battery");
    default:             return Tr("Power");
    }
}

// The icons show the state too: the speaker its volume (X = sounds off), the Wi-Fi its signal (X = not connected), the battery its charge (red when low)
static void DrawItemIcon(const App& app, double time, int item, Vector2 c, Color ink, float a)
{
    const float size = CENTER_ICON_SIZE * 0.56f;
    switch (item)
    {
    case STATUS_SOUND:
        DrawSoundIcon(app.settings, c, 18.0f, Fade(ink, a));
        break;
    case STATUS_WIFI:
    {
        const NetState net = TopBarNetwork(time);
        if (net == NET_WIRED) DrawMenuIcon(MI_WIRED, c, size, Fade(ink, a));
        else DrawTopBarWifi(time, c, 20.0f, Fade(ink, a));
        break;
    }
    case STATUS_BATTERY:
    {
        int percent = 0; bool charging = false;
        TopBarBattery(time, percent, charging);
        DrawMenuIcon(MI_BATTERY_0 + BatteryLevel(percent), c, size, Fade(percent <= 20 && !charging ? Color{ 235, 70, 70, 255 } : ink, a));
        break;
    }
    default:
        DrawMenuIcon(MI_SHUTDOWN, c, size, Fade(ink, a));
    }
}

// Darkens the screen and draws the shadow at the bottom. "a" = how much of it is visible, 0 .. 1.
void DrawCenterShade(const App& app, float a)
{
    // The screen behind gets darker (Settings > Appearance > Control center > Dim background), the bottom gets a shadow
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, GetPopupDim(app.settings) / 100.0f * a));
    // (Settings > Appearance > Control center > Shadow color, Shadow strength; 100 % = the screen does not show between the icons)
    const Color shadow = ControlCenterShade(app);
    const float shade = GetCenterShade(app.settings) / 100.0f * a;
    // Full from "bottom" down, above it fades out (Shadow height: 0 % = just above the icons, 100 % = the whole screen)
    const int bottom = (int)roundf((CENTER_ICON_TOP - 40.0f) * (1.0f - app.settings.shadeHeight / 10.0f));
    DrawRectangleGradientV(0, bottom - 260, SCREEN_W, 260, Fade(shadow, 0.0f), Fade(shadow, shade));
    DrawRectangle(0, bottom, SCREEN_W, SCREEN_H - bottom, Fade(shadow, shade));
}

// Draws the row of round icons, the date and the menu above the selected icon. Call it after the screen.
void DrawControlCenter(const App& app, const Frame& f)
{
    if (!ControlCenterOn(app)) return;
    const float a = app.centerAnim * app.centerAnim * (3.0f - 2.0f * app.centerAnim);      // Soft start and stop
    if (a <= 0.002f) return;

    DrawCenterShade(app, a);
    BlurScreen(GetBlur(app.settings));     // For the circles and the menu above them

    int         items[kMaxItems];
    const int   count = CenterItems(app, f.time, items);
    const int   sel = IndexOf(app.centerItem, items, count);
    const float slide = roundf((1.0f - a) * 32.0f);          // Comes up from the bottom
    static float focusAnim[kMaxItems] = { 0 };               // One per item
    for (int i = 0; i < count; i++)
    {
        const int   item = items[i];
        const float focus = ButtonFocus(focusAnim[item], i == sel, f.dt);
        Rectangle   r = CenterRect(i, count);
        r.y += slide;
        const float   radius = r.width / 2.0f;
        const Vector2 c = { r.x + radius, r.y + radius };
        if (item == STATUS_PROFILE)
        {
            if (a > 0.5f) DrawProfileAvatar(c, radius, app.profiles[app.activeProfile]);     // It cannot be see-through: it appears with the slide
            DrawButtonRing(r, radius, focus * a);
        }
        else
        {
            DrawBlur(r, radius, a);
            DrawSoftRoundedRect(r, radius, Fade(ControlCenterShade(app), (1.0f - GetTransparency(app.settings) / 100.0f) * a));
            DrawButtonShape(r, radius, focus, a);
            DrawItemIcon(app, f.time, item, c, ButtonFillInk(focus), a);
        }
        // Its name above it, not while a window is there (Settings > Appearance > Control center > Keep the name: always, the window is higher)
        const float nameA = focus * a * (app.settings.menuKeepsName ? 1.0f : 1.0f - app.quickAnim);
        if (nameA < 0.01f) continue;
        const char* name = ItemName(app, f.time, item);
        UiTextMiddle(name, (int)roundf(c.x - UiMeasure(name, 18) / 2.0f), r.y - CENTER_NAME_GAP, 18, Fade(UiTextInk(), nameA));
    }
    // What day it is: on the right, level with the icons and with the right end of the clock. The battery percentage is there too, unless it is
    // next to the clock (Settings > Appearance > Control center > Date and battery); only these two screens have one
    const bool clock = app.screen == SCREEN_MENU || app.screen == SCREEN_PROFILES;
    if (!app.settings.hideDate)
        DrawDateBlock(app, f.time, SCREEN_W - 60.0f, CENTER_ICON_TOP + CENTER_ICON_SIZE / 2.0f + slide, Fade(UiTextInk(), a), Fade(UiTextInkSmall(), 0.7f * a),
            !app.settings.batteryOnTop || !clock);

    DrawBottomHints("[<][>] Move    [ENTER] Open    [ESC] Close", a * (1.0f - app.quickAnim));
    DrawQuickPanel(app, f);
}
