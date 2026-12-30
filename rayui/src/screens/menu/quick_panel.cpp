// Quick panel: a small menu (a box per row, or one window: Settings > Appearance > Control center > Menu style) under an item of the top bar (main menu and "Who's playing?"),
// the look of the "..." menu in the game details. Each item has its own:
//   profile - switch profile, sleep, restart, shut down, close launcher (main menu, power_menu.cpp)
//   sound   - volume slider, sounds on / off
//   Wi-Fi   - connection state, on / off, disconnect, other networks (pretended for now, WIFI_SIMULATED),
//             opens the Windows network settings
//   battery - charge and state, power mode, battery saver, charge limit (these three only work
//             on Linux for now), opens the Windows battery settings
//   clock   - date, opens the Windows date and time settings
#include "screens/screens.h"
#include "core/storage.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "util/timeutil.h"
#include "ui/widgets/topbar.h"
#include "ui/draw/menu_icons.h"
#include "ui/draw/ui.h"
#include "ui/draw/ui_parts.h"
#include "ui/language.h"
#include "ui/layout.h"

#include <math.h>
#include <string.h>
#include <stdio.h>

enum QuickRow { QR_VOLUME, QR_SOUNDS, QR_NETWORK, QR_BATTERY, QR_POWER_MODE, QR_BATTERY_SAVER, QR_CHARGE_LIMIT, QR_DATETIME,
    QR_SETTINGS, QR_WIFI_ON, QR_DISCONNECT, QR_NET,                      // QR_NET + index in gNets
    QR_POWER = QR_NET + 4, QR_COUNT = QR_POWER + POWER_ITEM_COUNT };     // QR_POWER + item of the power menu
static const int kMaxNets = QR_POWER - QR_NET;
static const int kMaxRows = 3 + kMaxNets > POWER_ITEM_COUNT + 1 ? 3 + kMaxNets : POWER_ITEM_COUNT + 1;

// Wi-Fi window: the connection and the other networks, read once per frame (ReadWifi)
static NetState                 gNet = NET_NONE;
static std::string              gNetName;
static std::vector<WifiNetwork> gNets;
// Reads the network now and the list of the others for the Wi-Fi menu, at most kMaxNets of them.
static void ReadWifi(double time)
{
    gNet = TopBarNetwork(time, &gNetName);
    gNets.clear();
    if (WIFI_SIMULATED && gNet != NET_WIRED) gNets = GetWifiNetworks(gNetName);
    if ((int)gNets.size() > kMaxNets) gNets.resize(kMaxNets);
}

static const char* kPowerProfileNames[POWER_PROFILE_COUNT] = { "Power saver", "Balanced", "Performance" };

static const float kPad = 8.0f;             // Window edge to the rows
static const float kTextX = 16.0f;          // Row edge to its text
static const float kRowGap = 4.0f;
static const float kLineGap = POPUP_LINE ? 8.0f : 0.0f;     // Line below the texts to the first row
static const float kMarginRight = 60.0f;    // The window never goes closer to the right edge of the screen

// Boxes: no window around the rows. The state (network, volume, charge, date) is in the first row
static bool  gBoxes = true;
static bool  gDark = false;                 // ... dark ones, or see-through like the circles
static Color gBase = BLACK;                 // Under the see-through ones when nothing may show through them: the color of the shadow around
static float gLight = MENU_BOX_CLEAR;                // How much white or color of the game is in them (Settings > Appearance > Control center > Color strength)
static constexpr float kBoxGap = MENU_BOX_GAP, kBoxH = MENU_BOX_H;
static_assert(MENU_BOX_H >= 40.0f, "MENU_BOX_H: two lines of text do not fit");
static_assert((1 + kMaxNets) * (MENU_BOX_H + MENU_BOX_GAP) <= CENTER_ICON_TOP - CENTER_PANEL_NAME_GAP, "MENU_BOX_H / MENU_BOX_GAP: the Wi-Fi menu is higher than the screen");
static float gRadius = 0.0f;                // Corners of the boxes (Settings > Appearance > Control center > Menu corners)

static int   gLineSel = 0;                  // The button of that line UP goes back to

static bool  gCenter = false;       // In the control center: above its icon, and the power items are under their own icon
static float gCenterX = 0.0f;       // Middle of that icon
static float gCenterGap = CENTER_PANEL_GAP;     // Space between them, the name of the icon can be there
static bool gLoggedIn = true;       // Nobody logged in: only the power items under the power icon

// Boxes, Wi-Fi: the first line is made of three buttons next to each other: the Wi-Fi itself (a square, filled = on), the connection
// (ENTER disconnects) and the network settings (a square). LEFT / RIGHT move between them
static const int kLineButtons = 3;
// Does this menu have the line with a switch and buttons? Only the Wi-Fi menu, and only when it can be changed.
static bool HasLine(int item) { return item == STATUS_WIFI && gBoxes && WIFI_SIMULATED && gNet != NET_WIRED; }

// Boxes: a row that can be turned on and off has no switch, but a square with its icon in front of it (filled = on). ENTER flips it
static bool HasSquare(int row) { return gBoxes && (row == QR_VOLUME || row == QR_BATTERY_SAVER || row == QR_CHARGE_LIMIT); }

// Rows of the window of a top bar item
static int PanelRows(int item, int* rows)
{
    switch (item)
    {
    case STATUS_POWER:          // Control center: everything but "Switch profile"
        for (int i = 1; i < POWER_ITEM_COUNT; i++) rows[i - 1] = QR_POWER + i;
        return POWER_ITEM_COUNT - 1;
    case STATUS_PROFILE:
        if (gCenter) { rows[0] = QR_POWER; rows[1] = QR_SETTINGS; return 2; }
        if (!gLoggedIn)         // Without "Switch profile" and the settings
        {
            for (int i = 1; i < POWER_ITEM_COUNT; i++) rows[i - 1] = QR_POWER + i;
            return POWER_ITEM_COUNT - 1;
        }
        rows[0] = QR_POWER; rows[1] = QR_SETTINGS;      // Switch profile, settings, then the rest of the power menu
        for (int i = 1; i < POWER_ITEM_COUNT; i++) rows[i + 1] = QR_POWER + i;
        return POWER_ITEM_COUNT + 1;
    case STATUS_SOUND:   rows[0] = QR_VOLUME; rows[1] = QR_SOUNDS; return gBoxes ? 1 : 2;     // Boxes: the square of the volume turns the sounds off
    case STATUS_WIFI:
    {
        int n = 0;
        if (WIFI_SIMULATED && gNet != NET_WIRED)
        {
            rows[n++] = QR_WIFI_ON;
            if (HasLine(item))
            {
                rows[n++] = QR_DISCONNECT;      // The connection, also while there is none
                rows[n++] = QR_NETWORK;
                for (int i = 0; i < (int)gNets.size(); i++) rows[n++] = QR_NET + i;
                return n;
            }
            if (gNet == NET_WIFI) rows[n++] = QR_DISCONNECT;
            for (int i = 0; i < (int)gNets.size(); i++) rows[n++] = QR_NET + i;
        }
        rows[n++] = QR_NETWORK;
        return n;
    }
    case STATUS_BATTERY:
        if (gBoxes) { rows[0] = QR_BATTERY; rows[1] = QR_POWER_MODE; rows[2] = QR_BATTERY_SAVER; rows[3] = QR_CHARGE_LIMIT; return 4; }
        rows[0] = QR_POWER_MODE; rows[1] = QR_BATTERY_SAVER; rows[2] = QR_CHARGE_LIMIT; rows[3] = QR_BATTERY;
        return 4;
    default:             rows[0] = QR_DATETIME; return 1;
    }
}

// Rows that open something else instead of changing a value.
static bool IsLink(int row) { return row == QR_NETWORK || row == QR_BATTERY || row == QR_DATETIME; }

// The texts above the rows (volume, state of the connection, charge, date); the name of the profile is already under the avatar
static float HeaderH(int item)
{
    return gBoxes || item == STATUS_PROFILE || item == STATUS_POWER ? 0.0f : (item == STATUS_CLOCK ? 40.0f : 52.0f) + kLineGap;
}

static float gBorder = POPUP_BORDER;       // Line around the window (settings)
static const float kRowH = 40.0f;
static const float kIcon = 21.0f;           // As big as the icons of the settings (rows of SETTINGS_ROW_H)
static const float kWifiH = 16.0f;          // The Wi-Fi icon of the control center, as high as the others look
static const float kIconMid = 9.0f;         // Left edge of the texts to its middle
static const float kIconText = 31.0f;       // ... and to the text behind it
static const float kBoxIconText = 23.0f;    // Boxes: middle of the icon to the text behind it
static const int   kFont = 18;
static const float kToggle = 0.84f;         // Size of the switches, 1 = the largest of the settings
// Boxes without an icon: their text starts where the round corner ends
static float BoxTextX() { return fmaxf(14.0f, gRadius); }
static float SliderW() { return gBoxes ? MENU_BOX_W + MENU_BOX_WIDER - kBoxH - kBoxGap - 70.0f - BoxTextX() : 120.0f; }     // Volume slider, at the right end of its row (boxes: only the number is next to it)

// Wi-Fi window: a line before and after the other networks
static bool LineBefore(const int* rows, int i)
{
    if (!POPUP_LINE || gBoxes || i == 0) return false;
    bool net = rows[i] >= QR_NET && rows[i] < QR_POWER, before = rows[i - 1] >= QR_NET && rows[i - 1] < QR_POWER;
    return net != before;
}

// Boxes: the first row with the state in two lines
static bool IsStateRow(int item, int i) { return gBoxes && i == 0 && item != STATUS_SOUND && item != STATUS_PROFILE && item != STATUS_POWER && !HasLine(item); }
// Height of one row: separate boxes are higher than rows inside one window.
static float RowH() { return gBoxes ? kBoxH : kRowH; }

// index: a row, -1 = the whole window
static Rectangle PopupRect(int item, int index)
{
    int   rows[kMaxRows];
    int   count = PanelRows(item, rows);
    const float pad = gBoxes ? 0.0f : kPad, gap = gBoxes ? kBoxGap : kRowGap;
    float w = (item == STATUS_BATTERY || (gBoxes && item == STATUS_SOUND) ? MENU_BOX_W + MENU_BOX_WIDER : MENU_BOX_W) + 2.0f * pad;
    float h = 2.0f * pad + HeaderH(item) - gap;
    float top[kMaxRows];                    // Of every row, from the top of the window
    for (int i = 0; i < count; i++)
    {
        if (LineBefore(rows, i)) h += kLineGap;
        top[i] = h - pad + gap;
        if (!HasLine(item) || i == 0 || i >= kLineButtons) h += RowH() + gap;
        else top[i] = top[0];
    }

    float x = SCREEN_W - kMarginRight - gBorder - w;
    float y = HERO_TILES_TOP + gBorder;    // Its border starts level with the game tiles, below the name of the icon
    if (gCenter)
    {
        x = roundf(gCenterX - w / 2.0f);
        y = roundf(CENTER_ICON_TOP - gCenterGap - h);
    }
    else if (!POPUP_ALIGN_RIGHT)
    {
        Rectangle icon = StatusItemRect(item);
        x = roundf(fminf(icon.x + icon.width / 2.0f - w / 2.0f, x));
    }
    if (index < 0) return Rectangle{ x, y, w, h };

    Rectangle r = { x + pad, y + top[index], w - 2.0f * pad, RowH() };
    if (HasLine(item) && index < kLineButtons)
    {
        const float side = r.height, all = r.width;
        r.width = index == 1 ? all - 2.0f * (side + gap) : side;
        r.x += index == 0 ? 0.0f : index == 1 ? side + gap : all - side;
    }
    return r;
}

static void DrawBox(Rectangle r, float focus, float a);

// Look of the boxes from the settings
static void SetBoxLook(const App& app)
{
    const float corners[] = { 0.1f * SettingsRowH(), POPUP_RADIUS, 18.0f, kBoxH / 2.0f };       // Like the notifications
    gRadius = corners[app.settings.menuCorners];
    gDark = app.settings.darkMenus;
    gBase = Fade(ControlCenterShade(app), 1.0f - GetTransparency(app.settings) / 100.0f);        // Before the menu gets its own color
    gLight = (gDark ? MENU_BOX_DARK : MENU_BOX_CLEAR) + GetMenuLight(app.settings) / 100.0f;
}

// Draws one box in the look of these menus, so menus of other screens (Files) are the same.
void DrawMenuBox(const App& app, Rectangle r, float focus, float alpha)
{
    SetBoxLook(app);
    const Color tint = FocusRingTint();
    if (app.settings.whiteMenus) SetFocusRingTint(WHITE);
    DrawBox(r, focus, alpha);
    SetFocusRingTint(tint);
}

// Every frame, before anything asks for the rows or their place
static void SetPanelPlace(const App& app, double time)
{
    gLoggedIn = app.activeProfile >= 0;
    gBoxes = !app.settings.windowMenus;
    gBorder = gBoxes ? 0.0f : GetPopupBorder(app.settings);
    gCenter = ControlCenterOn(app);
    SetBoxLook(app);
    gCenterGap = app.settings.menuKeepsName ? CENTER_PANEL_NAME_GAP : CENTER_PANEL_GAP;
    if (gCenter) gCenterX = ControlCenterItemX(app, time, app.quickItem);
}

// Opens the small menu of an icon: sound, Wi-Fi, battery, power...
void OpenQuickPanel(App& app, int statusItem)
{
    app.quickOpen = true;
    app.quickItem = (statusItem >= 0 && statusItem <= STATUS_POWER) ? statusItem : STATUS_SOUND;
    app.quickSel = 0;
    gLineSel = 0;
    app.powerConfirm = -1;
    PlayUiSound(SND_OPEN);
}

// After every change of a value: saves the settings and plays a sound that already has the new volume.
static void SettingChanged(App& app, UiSound sound, float pitch = 1.0f)
{
    SaveSettings(&app.settings);
    SoundApplySettings(&app.settings);      // So the click below already uses the new volume
    PlayUiSound(sound, pitch);
}

// A switch: LEFT = off, RIGHT = on, ENTER / click flips it. False = it is already on that side
static bool SwitchMoves(bool on, int dir, bool arrow) { return !arrow || (dir > 0) != on; }

// ENTER / click (dir = +1) or LEFT / RIGHT (dir = -1 / +1, "arrow" = true) on a row
static void ChangeRow(App& app, int row, int dir, bool arrow)
{
    if (row >= QR_POWER)
    {
        if (!arrow) PressPowerItem(app, row - QR_POWER);
        return;
    }
    if (row >= QR_NET)
    {
        if (arrow || row - QR_NET >= (int)gNets.size()) return;
        ConnectWifi(gNets[row - QR_NET].name);
        app.quickSel = 0;                       // The rows change: a second press must not hit another network
        PlayUiSound(SND_CONNECT);
        return;
    }
    switch (row)
    {
    case QR_VOLUME:     // 0..10; ENTER wraps around from 10 to 0
    {
        int v = app.settings.volume + dir;
        if (v > 10) v = arrow ? 10 : 0;
        if (v < 0) v = 0;
        if (v == app.settings.volume) return;
        app.settings.volume = (unsigned char)v;
        SettingChanged(app, SND_SLIDER, SliderPitch(v / 10.0f));
        break;
    }
    case QR_SOUNDS:
        if (!SwitchMoves(!app.settings.muted, dir, arrow)) return;
        app.settings.muted = !app.settings.muted;
        SettingChanged(app, SND_ON);
        break;

    case QR_SETTINGS:       // The settings of the launcher
        if (arrow) return;
        CloseControlCenter(app);        // Closes the window too
        app.quickAnim = app.centerAnim = 0.0f;
        app.statusFocus = -1;
        OpenSettings(app);
        break;

    // Windows decides about these: open its settings page
    case QR_WIFI_ON:
        if (!SwitchMoves(GetWifiOn(), dir, arrow)) return;
        SetWifiOn(!GetWifiOn());
        PlayUiSound(GetWifiOn() ? SND_ON : SND_OFF);
        break;
    case QR_DISCONNECT:
        if (arrow) return;
        if (gNet != NET_WIFI)                   // Boxes: nothing to disconnect, the button does the same as the square
        {
            ChangeRow(app, QR_WIFI_ON, +1, false);
            return;
        }
        DisconnectWifi();
        app.quickSel = 0;
        PlayUiSound(SND_DISCONNECT);
        break;
    case QR_NETWORK:
        if (arrow) return;
        PlayUiSound(SND_SELECT);
        OpenUrl(TopBarNetwork(0.0) == NET_WIRED ? "ms-settings:network-ethernet" : "ms-settings:network-wifi");
        break;
    case QR_BATTERY:
        if (arrow) return;
        PlayUiSound(SND_SELECT);
        OpenUrl("ms-settings:batterysaver");
        break;
    case QR_POWER_MODE:     // Saver / Balanced / Performance; ENTER goes around
    {
        int p = GetPowerProfile() + dir;
        if (p >= POWER_PROFILE_COUNT) p = arrow ? POWER_PROFILE_COUNT - 1 : 0;
        if (p < 0) p = 0;
        if (p == GetPowerProfile()) return;
        SetPowerProfile(p);
        PlayUiSound(SND_TOGGLE);
        break;
    }
    case QR_BATTERY_SAVER:
        if (!SwitchMoves(GetBatterySaver(), dir, arrow)) return;
        SetBatterySaver(!GetBatterySaver());
        PlayUiSound(GetBatterySaver() ? SND_ON : SND_OFF);
        break;
    case QR_CHARGE_LIMIT:   // 80 % (keeps the battery healthy) or 100 %
        if (!SwitchMoves(GetChargeLimit() < 100, dir, arrow)) return;
        SetChargeLimit(GetChargeLimit() == 100 ? 80 : 100);
        PlayUiSound(GetChargeLimit() < 100 ? SND_ON : SND_OFF);
        break;
    case QR_DATETIME:
        if (arrow) return;
        PlayUiSound(SND_SELECT);
        OpenUrl("ms-settings:dateandtime");
        break;
    }
}

// Input of the open menu: moving between the rows, changing values, closing.
void UpdateQuickPanel(App& app, const Frame& f)
{
    SetPanelPlace(app, f.time);
    bool gamepad = IsGamepadAvailable(0);
    int  rows[kMaxRows];
    if (app.quickItem == STATUS_WIFI) ReadWifi(f.time);
    int  count = PanelRows(app.quickItem, rows);
    UpdatePowerConfirm(app, f.dt);
    if (app.quickSel >= count) app.quickSel = count - 1;

    // Up / down between the rows (held arrows repeat)
    bool up = NavUp(), down = NavDown();
    bool left = NavLeft(), right = NavRight();
    int  oldSel = app.quickSel;
    if (HasLine(app.quickItem) && app.quickSel < kLineButtons)
    {
        if (left && app.quickSel > 0)                 app.quickSel--;
        if (right && app.quickSel < kLineButtons - 1) app.quickSel++;
        gLineSel = app.quickSel;
        if (down && count > kLineButtons) app.quickSel = kLineButtons;
        left = right = false;
    }
    else
    {
        if (up && HasLine(app.quickItem) && app.quickSel == kLineButtons) app.quickSel = gLineSel;
        else if (up && app.quickSel > 0) app.quickSel--;
        if (down && app.quickSel < count - 1) app.quickSel++;
    }

    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    bool close = IsKeyPressed(KEY_ESCAPE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
    if (app.quickItem == STATUS_PROFILE && gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE)) close = true;    // Guide opened it

    // Mouse: hover highlights a row, a click presses it; a click next to the window closes it
    if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f || MouseClicked())
    {
        bool onRow = false;
        for (int i = 0; i < count; i++)
            if (CheckCollisionPointRec(f.mouse, PopupRect(app.quickItem, i)))
            {
                app.quickSel = i;
                onRow = true;
                if (MouseClicked()) confirm = true;
                Rectangle r = PopupRect(app.quickItem, i);
                const float sliderX = r.x + r.width - kTextX - SliderW();
                if (rows[i] == QR_VOLUME && f.mouse.x > r.x + r.height) confirm = false;           // Only the square turns the sounds off
                if (rows[i] == QR_VOLUME && MouseClicked() && f.mouse.x >= sliderX - 10.0f)        // A click on the slider sets it
                {
                    int v = (int)roundf((f.mouse.x - sliderX) / SliderW() * 10.0f);
                    app.settings.volume = (unsigned char)(v < 0 ? 0 : v > 10 ? 10 : v);
                    SettingChanged(app, SND_SLIDER, SliderPitch(app.settings.volume / 10.0f));
                    return;
                }
            }
        if (!onRow && MouseClicked() && !CheckCollisionPointRec(f.mouse, PopupRect(app.quickItem, -1))) close = true;
    }
    if (app.quickSel != oldSel)
    {
        app.powerConfirm = -1;                  // Moving away cancels the question
        PlayUiSound(SND_MOVE);
    }

    if (close)
    {
        app.quickOpen = false;
        app.powerConfirm = -1;
        PlayUiSound(SND_CLOSE);
        return;
    }
    int row = rows[app.quickSel];
    if (row == QR_VOLUME && confirm)            // The slider moves only with the arrows
    {
        if (HasSquare(row)) row = QR_SOUNDS;
        else                confirm = false;
    }
    if (confirm)     ChangeRow(app, row, +1, false);
    else if (left)   ChangeRow(app, row, -1, true);
    else if (right)  ChangeRow(app, row, +1, true);
}

static float PanelAlpha(const App& app) { return app.quickAnim * app.quickAnim * (3.0f - 2.0f * app.quickAnim); }     // Soft start and stop

// Darkens the screen behind the menu. Call it before the icons of the top bar, so that they stay bright.
void DrawQuickPanelDim(const App& app)
{
    float a = GetPopupDim(app.settings) / 100.0f * PanelAlpha(app);
    if (a > 0.002f) DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, a));
}

// Thin line between parts of the window, "y" = its middle. On whole pixels of the real window, so its edges are sharp
static void DrawPanelLine(float x, float y, float w, float alpha)
{
    const float scale = fminf((float)GetScreenWidth() / SCREEN_W, (float)GetScreenHeight() / SCREEN_H);
    const float offY = (GetScreenHeight() - SCREEN_H * scale) / 2.0f;
    const float thick = fmaxf(1.0f, roundf(POPUP_LINE_THICK * scale));
    const float top = roundf(offY + y * scale - thick / 2.0f);
    DrawRectangleRec(Rectangle{ x, (top - offY) / scale, w, thick / scale }, UiFill(0.2f * alpha));
}

// A box of the menu
static void DrawBox(Rectangle r, float focus, float a)
{
    if (gDark) DrawPopupWindow(r, a, 0.0f, gRadius);
    else
    {
        DrawBlur(r, gRadius, a);
        DrawSoftRoundedRect(r, gRadius, Fade(gBase, gBase.a / 255.0f * a));
    }
    DrawFocusBox(r, gRadius, gLight, focus, a);
}

// The square of something that can be turned on and off, filled with the color of the focus while it is on
static void DrawSquare(const App& app, const Frame& f, Rectangle r, int row, int icon, bool on, float focus, float a)
{
    static float  anim[QR_COUNT] = { 0 };       // 0 = off .. 1 = on
    const float   radius = gRadius;
    const Vector2 mid = { r.x + r.width / 2.0f, r.y + r.height / 2.0f };
    const Color   c = FocusRingTint();
    const bool    light = 0.299f * c.r + 0.587f * c.g + 0.114f * c.b > 130.0f;
    float& filled = anim[row];
    filled += ((on ? 1.0f : 0.0f) - filled) * (1.0f - expf(-f.dt * 14.0f));

    DrawBox(r, 0.0f, a);
    DrawSoftRoundedRect(r, radius, Fade(c, filled * a));
    DrawFocusRing(r, radius, focus * a);        // Outside: on the edge it would not be seen on the same color
    const Color ink = Fade(MixColor(UiTextInk(), light ? UiInkDark() : WHITE, filled), a);
    if (icon == MI_WIFI)        DrawTopBarWifi(f.time, mid, kWifiH, ink);        // All as big as the icons of the rows
    else if (icon == MI_VOLUME) DrawSoundIcon(app.settings, mid, 15.0f, ink);
    else                        DrawMenuIcon(icon, mid, kIcon, ink);
}

// A name and the small text under it, both together in the middle of the row
static void DrawTwoLines(const char* title, int size, const char* sub, float x, float mid, int w, Color ink, Color small)
{
    UiTextMiddle(UiCutText(title, size, w).c_str(), (int)x, mid - 8.0f, size, ink);
    UiTextMiddle(sub, (int)x, mid + 9.0f, UiFitSize(sub, 14, w, 11), small);
}

// A box with a name and the state under it.
static void DrawNameBox(Rectangle r, const char* title, const char* sub, float focus, float a)
{
    const float x = r.x + BoxTextX(), mid = r.y + r.height / 2.0f;
    const int   w = (int)(r.x + r.width - 14.0f - x);
    DrawBox(r, focus, a);
    const int size = UiFitSize(title, kFont, w, 14);        // Smaller in a longer language, then cut
    DrawTwoLines(title, size, sub, x, mid, w, Fade(ButtonInk(focus), a), Fade(ButtonInk(focus), 0.7f * a));
}

// Draws the open menu with its rows. What the rows are comes from PanelRows.
void DrawQuickPanel(const App& app, const Frame& f)
{
    const float a = PanelAlpha(app);
    if (a <= 0.002f) return;
    const int item = app.quickItem;
    SetPanelPlace(app, f.time);
    if (!gCenter) BlurScreen(gBoxes && !gDark ? GetBlur(app.settings) : 0.0f);       // The control center has already done it
    int   rows[kMaxRows];
    if (item == STATUS_WIFI) ReadWifi(f.time);
    int   count = PanelRows(item, rows);

    const Color tint = FocusRingTint();     // Everything in the menu has this color (Settings > Appearance > Control center > Menu color)
    if (app.settings.whiteMenus) SetFocusRingTint(WHITE);
    const float drop = roundf((1.0f - a) * (gCenter ? 10.0f : -10.0f));     // Comes down (control center: up) a little while it fades in
    Rectangle all = PopupRect(item, -1);
    all.y += drop;
    if (!gBoxes) DrawPopupWindow(all, a, gBorder);

    // ----- State above the rows -----
    char title[64] = "";
    char state[128] = "";
    const char* sub = "";
    if (item == STATUS_SOUND)
    {
        snprintf(title, sizeof(title), "%d%%", app.settings.volume * 10);
        sub = app.settings.muted ? Tr("Sounds are off") : Tr("Volume of the launcher");
    }
    else if (item == STATUS_WIFI)
    {
        // Name of the network, "Wi-Fi" when Windows does not tell it
        if (gNet == NET_WIFI && !gNetName.empty()) snprintf(title, sizeof(title), "%s", UiCutText(gNetName.c_str(), 22, (int)(all.width - 2.0f * (kPad + kTextX) - kIconText)).c_str());
        else snprintf(title, sizeof(title), "%s", gNet == NET_WIRED ? "Ethernet" : "Wi-Fi");
        sub = gNet == NET_WIFI ? (WIFI_SIMULATED && WifiConnecting() ? Tr("Connecting...") : Tr("Connected")) : gNet == NET_WIRED ? Tr("Connected with a cable")
            : WIFI_SIMULATED && !GetWifiOn() ? Tr("Turned off") : Tr("Not connected");
    }
    else if (item == STATUS_BATTERY)
    {
        int percent = 0; bool charging = false;
        TopBarBattery(f.time, percent, charging);
        snprintf(title, sizeof(title), "%d%%", percent);
        bool filling = false;
        int  minutes = TopBarBatteryMinutes(f.time, filling);
        if (minutes > 0) snprintf(state, sizeof(state), filling ? Tr("Charging, full in about %s") : percent <= 20 ? Tr("Low, about %s left") : Tr("On battery, about %s left"),
            FormatPlaytime(minutes * 60.0f));
        else snprintf(state, sizeof(state), "%s", charging ? (percent >= 100 ? Tr("Fully charged") : filling ? Tr("Charging") : Tr("Plugged in")) : percent <= 20 ? Tr("Low, plug in the charger") : Tr("On battery"));
        sub = state;
    }
    else if (item == STATUS_CLOCK)
    {
        struct tm tmInfo = GetLocalTime();
        snprintf(title, sizeof(title), "%s", FormatDate(&tmInfo));
    }
    int textX = (int)(all.x + kPad + kTextX);
    if (gBoxes) {}                      // In the first row
    else if (item == STATUS_SOUND)           // Speaker, with an X when the sounds are off
    {
        DrawSoundIcon(app.settings, Vector2{ textX + kIconMid, all.y + kPad + 24.0f }, 15.0f, Fade(UiTextInk(), a));
        textX += (int)kIconText;
    }
    else if (item == STATUS_WIFI)       // Icon of the connection next to the title, dim without one; the texts line up with the row below
    {
        const bool on = gNet == NET_WIRED || (gNet == NET_WIFI && !(WIFI_SIMULATED && WifiConnecting()));
        const Vector2 mid = { textX + kIconMid, all.y + kPad + 24.0f };
        const Color   c = Fade(UiTextInk(), (on ? 1.0f : 0.4f) * a);
        if (gNet == NET_WIRED) DrawMenuIcon(MI_WIRED, mid, kIcon, c);
        else                   DrawTopBarWifi(f.time, mid, kWifiH, c);
        textX += (int)kIconText;
    }
    else if (item == STATUS_BATTERY)    // Battery filled by its charge, red when low
    {
        int percent = 0; bool charging = false;
        TopBarBattery(f.time, percent, charging);
        const Color   c = Fade(percent <= 20 && !charging ? Color{ 235, 70, 70, 255 } : UiTextInk(), a);
        DrawMenuIcon(MI_BATTERY_0 + BatteryLevel(percent), Vector2{ textX + kIconMid, all.y + kPad + 24.0f }, kIcon, c);
        textX += (int)kIconText;
    }
    if (!gBoxes && title[0]) UiTextMiddle(title, textX, all.y + kPad + (item == STATUS_CLOCK ? 20.0f : 15.0f), 22, Fade(UiTextInk(), a));
    if (!gBoxes && sub[0])   UiTextMiddle(sub, textX, all.y + kPad + 36.0f, UiFitSize(sub, 15, (int)(all.x + all.width - kPad) - textX, 12), Fade(UiTextInkSmall(), 0.7f * a));

    if (POPUP_LINE && HeaderH(item) > 0.0f)     // As wide as the content of the rows
        DrawPanelLine(all.x + kPad + kTextX, all.y + kPad + HeaderH(item) - kLineGap + POPUP_LINE_THICK / 2.0f, all.width - 2.0f * (kPad + kTextX), a);

    // ----- Rows -----
    static float focusAnim[QR_COUNT] = { 0 };
    for (int i = 0; i < count; i++)
    {
        const int  row = rows[i];
        const bool sel = (i == app.quickSel);
        Rectangle  r = PopupRect(item, i);
        r.y += drop;
        if (LineBefore(rows, i))                // In the middle of the gap between the two rows
            DrawPanelLine(r.x + kTextX, r.y - (kRowGap + kLineGap) / 2.0f, r.width - 2.0f * kTextX, a);
        const float focus = ButtonFocus(focusAnim[row], sel, f.dt);
        if (HasLine(item) && i < kLineButtons)
        {
            if (row == QR_WIFI_ON)         DrawSquare(app, f, r, row, MI_WIFI, GetWifiOn(), focus, a);
            else if (row == QR_DISCONNECT) DrawNameBox(r, title, sel && gNet == NET_WIFI ? Tr("Disconnect") : sub, focus, a);
            else
            {
                DrawNameBox(r, "", "", focus, a);
                DrawMenuIcon(MI_GEAR, Vector2{ r.x + r.width / 2.0f, r.y + r.height / 2.0f }, kIcon, Fade(ButtonInk(focus), a));
            }
            continue;
        }
        if (HasSquare(row))
        {
            const bool on = row == QR_VOLUME ? !app.settings.muted : row == QR_BATTERY_SAVER ? GetBatterySaver() : GetChargeLimit() < 100;
            const Rectangle square = { r.x, r.y, r.height, r.height };
            const Rectangle box = { r.x + r.height + kBoxGap, r.y, r.width - r.height - kBoxGap, r.height };
            DrawSquare(app, f, square, row, row == QR_VOLUME ? MI_VOLUME : row == QR_BATTERY_SAVER ? MI_LEAF : MI_BOLT, on, 0.0f, a);
            if (row == QR_VOLUME)       // The speaker says what it is: only the number and the slider
            {
                const float right = box.x + box.width - kTextX, mid = box.y + box.height / 2.0f;
                DrawNameBox(box, "", "", focus, a);
                UiTextMiddle(title, (int)(box.x + BoxTextX()), mid, kFont, Fade(ButtonInk(focus), a));
                DrawSlider(right - SliderW(), right, mid, app.settings.volume / 10.0f, false, a, row, ButtonInk(focus));
            }
            else DrawNameBox(box, row == QR_BATTERY_SAVER ? Tr("Battery saver") : Tr("Stop charging at 80%"), on ? Tr("Turned on") : Tr("Turned off"), focus, a);
            continue;
        }
        if (gBoxes)     // Like the notifications, a bit lighter
        {
            DrawBox(r, focus, a);
        }
        else DrawFocusBox(r, POPUP_RADIUS - kPad, 0.0f, focus, a);        // Same middle of the corners as the window: an even gap
        const bool  asking = row >= QR_POWER && row - QR_POWER == app.powerConfirm;     // Restart / shut down: the question in red
        const Color ink = Fade(asking ? (FOCUS_WHITE ? Color{ 220, 50, 50, 255 } : Color{ 255, 120, 110, 255 }) : ButtonInk(focus), a);
        const float left = r.x + kTextX, right = r.x + r.width - kTextX, mid = r.y + r.height / 2.0f;
        // DrawToggle and DrawSelector keep 30 px from the right end of their row, here it is kTextX
        const Rectangle control = { r.x, r.y, r.width + 30.0f - kTextX, r.height };

        // Icon in front of the name, in the color of the texts, like in the settings
        int icon = -1;
        switch (row)
        {
        case QR_VOLUME:        icon = MI_SLIDERS; break;
        case QR_SOUNDS:        icon = MI_NOTE; break;
        case QR_POWER_MODE:    icon = MI_GAUGE; break;
        case QR_BATTERY_SAVER: icon = MI_LEAF; break;
        case QR_CHARGE_LIMIT:  icon = MI_BOLT; break;
        case QR_WIFI_ON:       icon = MI_SHUTDOWN; break;
        case QR_DISCONNECT:    icon = MI_CLOSE; break;
        case QR_SETTINGS:
        case QR_NETWORK:
        case QR_BATTERY:       icon = MI_GEAR; break;
        default:
            if (row >= QR_POWER)    icon = MI_PROFILE + row - QR_POWER;
            else if (row >= QR_NET) icon = MI_WIFI;
        }
        const bool state = IsStateRow(item, i);
        if (state)      // The icon of the state instead of the one of the setting
        {
            if (item == STATUS_WIFI)      icon = gNet == NET_WIRED ? MI_WIRED : MI_WIFI;
            else if (item == STATUS_CLOCK) icon = MI_CALENDAR;
            else
            {
                int percent = 0; bool charging = false;
                TopBarBattery(f.time, percent, charging);
                icon = MI_BATTERY_0 + BatteryLevel(percent);
            }
        }
        float textLeft = left;
        if (icon >= 0)
        {
            const bool  off = state && item == STATUS_WIFI && gNet == NET_WIFI && WIFI_SIMULATED && WifiConnecting();
            const Color c = off ? Fade(UiTextInk(), 0.4f * a) : asking || FOCUS_WHITE ? ink : Fade(UiTextInk(), a);
            const Vector2 place = { gBoxes ? r.x + r.height / 2.0f : left + kIconMid, mid };       // Boxes: exactly under the icons in the circles
            if (icon != MI_WIFI) DrawMenuIcon(icon, place, kIcon, c);
            else if (state)      DrawTopBarWifi(f.time, place, kWifiH, c);
            else                 DrawWifiIcon(NET_WIFI, gNets[row - QR_NET].signal, place, kWifiH, c);
            textLeft = gBoxes ? r.x + r.height / 2.0f + kBoxIconText : left + kIconText;
        }

        const char* label = "";
        const char* small = "";         // Boxes: under the name
        std::string netName;
        switch (row)
        {
        case QR_SETTINGS:
            label = Tr("Settings");
            break;
        case QR_VOLUME:
            label = Tr("Volume");
            DrawSlider(right - SliderW(), right, mid, app.settings.volume / 10.0f, false, a, row, UiTextInk());
            break;
        case QR_SOUNDS:
            label = Tr("Sounds");
            DrawToggle(control, !app.settings.muted, sel, a, 200 + row, UiTextInk(), kToggle);
            break;
        case QR_POWER_MODE:
            label = Tr("Power mode");
            if (gBoxes) small = Tr(kPowerProfileNames[GetPowerProfile()]);      // Next to the name there is no room for the long ones
            DrawSelector(control, gBoxes ? "" : Tr(kPowerProfileNames[GetPowerProfile()]), GetPowerProfile(), POWER_PROFILE_COUNT, sel, a, 200 + row, (float)kFont);
            break;
        case QR_BATTERY_SAVER:
            label = Tr("Battery saver");
            DrawToggle(control, GetBatterySaver(), sel, a, 200 + row, UiTextInk(), kToggle);
            break;
        case QR_CHARGE_LIMIT:
            label = Tr("Stop charging at 80%");
            DrawToggle(control, GetChargeLimit() < 100, sel, a, 200 + row, UiTextInk(), kToggle);
            break;
        case QR_WIFI_ON:
            label = "Wi-Fi";
            DrawToggle(control, GetWifiOn(), sel, a, 200 + row, UiTextInk(), kToggle);
            break;
        case QR_DISCONNECT: label = Tr("Disconnect"); break;
        case QR_NETWORK:  label = Tr("Network settings"); break;
        case QR_BATTERY:  label = Tr("Battery settings"); break;
        case QR_DATETIME: label = Tr("Date and time settings"); break;
        default:
            if (row >= QR_POWER) { label = PowerItemLabel(app, row - QR_POWER); break; }
            netName = UiCutText(gNets[row - QR_NET].name.c_str(), kFont, (int)(right - 24.0f - textLeft));
            label = netName.c_str();
            if (gBoxes) small = gNets[row - QR_NET].locked ? Tr("Secured") : Tr("Open network");
            if (gNets[row - QR_NET].locked) DrawMenuIcon(MI_LOCK, Vector2{ gBoxes ? r.x + r.width - r.height / 2.0f : right - 7.0f, mid }, 18.0f, Fade(FOCUS_WHITE ? ink : UiTextInk(), a));     // Needs a password
        }
        // Smaller when a longer language would run into the control on the right
        float mode = 0.0f;              // The longest one, so the size of the name does not change with the choice
        if (row == QR_POWER_MODE && !gBoxes)
            for (const char* name : kPowerProfileNames) mode = fmaxf(mode, (float)UiMeasure(Tr(name), kFont));
        const float room = row == QR_VOLUME ? SliderW() + 10.0f : row == QR_POWER_MODE ? mode + 56.0f
            : row == QR_SOUNDS || row == QR_BATTERY_SAVER || row == QR_CHARGE_LIMIT || row == QR_WIFI_ON ? 50.0f : IsLink(row) ? 18.0f : 0.0f;
        const int size = row >= QR_NET && row < QR_POWER ? kFont : UiFitSize(label, kFont, (int)(right - room - textLeft), 13);
        if (state)      // Two lines: the name with the state under it
        {
            const char* second = item == STATUS_CLOCK ? label : sub;
            DrawTwoLines(title, kFont, second, textLeft, mid, (int)(right - room - textLeft), ink, Fade(UiTextInkSmall(), 0.7f * a));
        }
        else if (small[0]) DrawTwoLines(label, size, small, textLeft, mid, (int)(right - room - textLeft), ink, Fade(UiTextInkSmall(), 0.7f * a));
        else if (label[0]) UiTextMiddle(label, (int)textLeft, mid, size, ink);
        if (IsLink(row)) DrawSelector(control, "", 0, -1, sel, a, 200 + row, (float)kFont);     // Only the arrow ">"
    }

    SetFocusRingTint(tint);

    const int row = rows[app.quickSel < count ? app.quickSel : 0];
    DrawBottomHints(row == QR_VOLUME && gBoxes ? "[<][>] Volume    [ENTER] On / off    [ESC] Close"
        : count == 1 ? "[ENTER] Open    [ESC] Close"
        : row == QR_VOLUME     ? "[^][v] Move    [<][>] Volume    [ESC] Close"
        : row == QR_POWER_MODE ? "[^][v] Move    [<][>] Change    [ESC] Close"
        : HasLine(item) && app.quickSel < kLineButtons ? (row == QR_NETWORK ? "[^][v][<][>] Move    [ENTER] Open    [ESC] Close"
            : row == QR_DISCONNECT && gNet == NET_WIFI ? "[^][v][<][>] Move    [ENTER] Disconnect    [ESC] Close" : "[^][v][<][>] Move    [ENTER] On / off    [ESC] Close")
        : row >= QR_NET && row < QR_POWER ? "[^][v] Move    [ENTER] Connect    [ESC] Close"
        : row >= QR_POWER || row == QR_SETTINGS || row == QR_DISCONNECT ? "[^][v] Move    [ENTER] Select    [ESC] Close"
        : IsLink(row)          ? "[^][v] Move    [ENTER] Open    [ESC] Close"
                               : "[^][v] Move    [ENTER] On / off    [ESC] Close", a);
}
