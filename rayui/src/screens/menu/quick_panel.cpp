// Quick panel: a small window under an item of the top bar (main menu and "Who's playing?"),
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
#include "ui/language.h"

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

static bool  gCenter = false;       // In the control center: above its icon, and the power items are under their own icon
static float gCenterX = 0.0f;       // Middle of that icon
static bool gLoggedIn = true;       // Nobody logged in: only the power items under the power icon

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
    case STATUS_SOUND:   rows[0] = QR_VOLUME; rows[1] = QR_SOUNDS; return 2;
    case STATUS_WIFI:
    {
        int n = 0;
        if (WIFI_SIMULATED && gNet != NET_WIRED)
        {
            rows[n++] = QR_WIFI_ON;
            if (gNet == NET_WIFI) rows[n++] = QR_DISCONNECT;
            for (int i = 0; i < (int)gNets.size(); i++) rows[n++] = QR_NET + i;
        }
        rows[n++] = QR_NETWORK;
        return n;
    }
    case STATUS_BATTERY:
        rows[0] = QR_POWER_MODE; rows[1] = QR_BATTERY_SAVER; rows[2] = QR_CHARGE_LIMIT; rows[3] = QR_BATTERY;
        return 4;
    default:             rows[0] = QR_DATETIME; return 1;
    }
}

static bool IsLink(int row) { return row == QR_NETWORK || row == QR_BATTERY || row == QR_DATETIME; }

// The texts above the rows (volume, state of the connection, charge, date); the name of the profile is already under the avatar
static float HeaderH(int item)
{
    return item == STATUS_PROFILE || item == STATUS_POWER ? 0.0f : (item == STATUS_CLOCK ? 40.0f : 52.0f) + kLineGap;
}

static float gBorder = POPUP_BORDER;       // Line around the window (settings)
static const float kRowH = 40.0f;
static const float kIcon = 21.0f;           // As big as the icons of the settings (rows of SETTINGS_ROW_H)
static const float kIconMid = 9.0f;         // Left edge of the texts to its middle
static const float kIconText = 31.0f;       // ... and to the text behind it
static const int   kFont = 18;
static const float kToggle = 0.84f;         // Size of the switches, 1 = the largest of the settings
static const float kSliderW = 120.0f;       // Volume slider, at the right end of its row

// Wi-Fi window: a line before and after the other networks
static bool LineBefore(const int* rows, int i)
{
    if (!POPUP_LINE || i == 0) return false;
    bool net = rows[i] >= QR_NET && rows[i] < QR_POWER, before = rows[i - 1] >= QR_NET && rows[i - 1] < QR_POWER;
    return net != before;
}

// index: a row, -1 = the whole window
static Rectangle PopupRect(int item, int index)
{
    int   rows[kMaxRows];
    int   count = PanelRows(item, rows);
    float w = item == STATUS_BATTERY ? 304.0f : 264.0f;
    float h = 2.0f * kPad + HeaderH(item) + (count - 1) * kRowGap;
    h += count * kRowH;
    for (int i = 0; i < count; i++) if (LineBefore(rows, i)) h += kLineGap;

    float x = SCREEN_W - kMarginRight - gBorder - w;
    float y = HERO_TILES_TOP + gBorder;    // Its border starts level with the game tiles, below the name of the icon
    if (gCenter)
    {
        x = roundf(gCenterX - w / 2.0f);
        y = roundf(CENTER_ICON_TOP - CENTER_PANEL_GAP - h);
    }
    else if (!POPUP_ALIGN_RIGHT)
    {
        Rectangle icon = StatusItemRect(item);
        x = roundf(fminf(icon.x + icon.width / 2.0f - w / 2.0f, x));
    }
    if (index < 0) return Rectangle{ x, y, w, h };

    float ry = y + kPad + HeaderH(item);
    ry += index * (kRowH + kRowGap);
    for (int i = 0; i <= index; i++) if (LineBefore(rows, i)) ry += kLineGap;
    return Rectangle{ x + kPad, ry, w - 2.0f * kPad, kRowH };
}

// Every frame, before anything asks for the rows or their place
static void SetPanelPlace(const App& app, double time)
{
    gLoggedIn = app.activeProfile >= 0;
    gBorder = GetPopupBorder(app.settings);
    gCenter = ControlCenterOn(app);
    if (gCenter) gCenterX = ControlCenterItemX(app, time, app.quickItem);
}

void OpenQuickPanel(App& app, int statusItem)
{
    app.quickOpen = true;
    app.quickItem = (statusItem >= 0 && statusItem <= STATUS_POWER) ? statusItem : STATUS_SOUND;
    app.quickSel = 0;
    app.powerConfirm = -1;
    PlayUiSound(SND_OPEN);
}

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
    if (up && app.quickSel > 0)           app.quickSel--;
    if (down && app.quickSel < count - 1) app.quickSel++;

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
                const float sliderX = r.x + r.width - kTextX - kSliderW;
                if (rows[i] == QR_VOLUME && MouseClicked() && f.mouse.x >= sliderX - 10.0f)        // A click on the slider sets it
                {
                    int v = (int)roundf((f.mouse.x - sliderX) / kSliderW * 10.0f);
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
    if (row == QR_VOLUME) confirm = false;     // The slider moves only with the arrows
    if (confirm)     ChangeRow(app, row, +1, false);
    else if (left)   ChangeRow(app, row, -1, true);
    else if (right)  ChangeRow(app, row, +1, true);
}

static float PanelAlpha(const App& app) { return app.quickAnim * app.quickAnim * (3.0f - 2.0f * app.quickAnim); }     // Soft start and stop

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

void DrawQuickPanel(const App& app, const Frame& f)
{
    const float a = PanelAlpha(app);
    if (a <= 0.002f) return;
    const int item = app.quickItem;
    SetPanelPlace(app, f.time);
    int   rows[kMaxRows];
    if (item == STATUS_WIFI) ReadWifi(f.time);
    int   count = PanelRows(item, rows);

    const float drop = roundf((1.0f - a) * (gCenter ? 10.0f : -10.0f));     // Comes down (control center: up) a little while it fades in
    Rectangle all = PopupRect(item, -1);
    all.y += drop;
    DrawPopupWindow(all, a, gBorder);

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
    if (item == STATUS_SOUND)           // Speaker, dim when the sounds are off
    {
        DrawMenuIcon(MI_VOLUME, Vector2{ textX + kIconMid, all.y + kPad + 24.0f }, kIcon, Fade(UiTextInk(), (app.settings.muted ? 0.4f : 1.0f) * a));
        textX += (int)kIconText;
    }
    else if (item == STATUS_WIFI)       // Icon of the connection next to the title, dim without one; the texts line up with the row below
    {
        const bool on = gNet == NET_WIRED || (gNet == NET_WIFI && !(WIFI_SIMULATED && WifiConnecting()));
        DrawMenuIcon(gNet == NET_WIRED ? MI_WIRED : MI_WIFI, Vector2{ textX + kIconMid, all.y + kPad + 24.0f }, kIcon,
            Fade(UiTextInk(), (on ? 1.0f : 0.4f) * a));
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
    if (title[0]) UiTextMiddle(title, textX, all.y + kPad + (item == STATUS_CLOCK ? 20.0f : 15.0f), 22, Fade(UiTextInk(), a));
    if (sub[0])   UiTextMiddle(sub, textX, all.y + kPad + 36.0f, UiFitSize(sub, 15, (int)(all.x + all.width - kPad) - textX, 12), Fade(UiTextInkSmall(), 0.7f * a));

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
        DrawFocusBox(r, POPUP_RADIUS - kPad, 0.0f, focus, a);        // Same middle of the corners as the window: an even gap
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
            else if (row >= QR_NET) icon = gNets[row - QR_NET].signal >= 60 ? MI_WIFI : gNets[row - QR_NET].signal >= 35 ? MI_WIFI_2 : MI_WIFI_1;
        }
        float textLeft = left;
        if (icon >= 0)
        {
            const Color c = asking || FOCUS_WHITE ? ink : Fade(UiTextInk(), a);
            if (icon == MI_WIFI_1 || icon == MI_WIFI_2)     // Weak signal: the missing waves stay, dim
                DrawMenuIcon(MI_WIFI, Vector2{ left + kIconMid, mid }, kIcon, Fade(c, 0.3f * a));
            DrawMenuIcon(icon, Vector2{ left + kIconMid, mid }, kIcon, c);
            textLeft += kIconText;
        }

        const char* label = "";
        std::string netName;
        switch (row)
        {
        case QR_SETTINGS:
            label = Tr("Settings");
            break;
        case QR_VOLUME:
            label = Tr("Volume");
            DrawSlider(right - kSliderW, right, mid, app.settings.volume / 10.0f, app.settings.muted, a, row, UiTextInk());
            break;
        case QR_SOUNDS:
            label = Tr("Sounds");
            DrawToggle(control, !app.settings.muted, sel, a, 200 + row, UiTextInk(), kToggle);
            break;
        case QR_POWER_MODE:
            label = Tr("Power mode");
            DrawSelector(control, Tr(kPowerProfileNames[GetPowerProfile()]), GetPowerProfile(), POWER_PROFILE_COUNT, sel, a, 200 + row, (float)kFont);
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
            if (gNets[row - QR_NET].locked) DrawMenuIcon(MI_LOCK, Vector2{ right - 7.0f, mid }, 18.0f, Fade(FOCUS_WHITE ? ink : UiTextInk(), 0.7f * a));     // Needs a password
        }
        // Smaller when a longer language would run into the control on the right
        const float room = row == QR_VOLUME ? kSliderW + 10.0f : row == QR_POWER_MODE ? UiMeasure(Tr(kPowerProfileNames[GetPowerProfile()]), kFont) + 56.0f
            : row == QR_SOUNDS || row == QR_BATTERY_SAVER || row == QR_CHARGE_LIMIT || row == QR_WIFI_ON ? 50.0f : IsLink(row) ? 18.0f : 0.0f;
        const int size = row >= QR_NET && row < QR_POWER ? kFont : UiFitSize(label, kFont, (int)(right - room - textLeft), 13);
        if (label[0]) UiTextMiddle(label, (int)textLeft, mid, size, ink);
        if (IsLink(row)) DrawSelector(control, "", 0, -1, sel, a, 200 + row, (float)kFont);     // Only the arrow ">"
    }

    const int row = rows[app.quickSel < count ? app.quickSel : 0];
    DrawBottomHints(count == 1 ? "[ENTER] Open    [ESC] Close"
        : row == QR_VOLUME     ? "[^][v] Move    [<][>] Volume    [ESC] Close"
        : row == QR_POWER_MODE ? "[^][v] Move    [<][>] Change    [ESC] Close"
        : row >= QR_NET && row < QR_POWER ? "[^][v] Move    [ENTER] Connect    [ESC] Close"
        : row >= QR_POWER || row == QR_SETTINGS || row == QR_DISCONNECT ? "[^][v] Move    [ENTER] Select    [ESC] Close"
        : IsLink(row)          ? "[^][v] Move    [ENTER] Open    [ESC] Close"
                               : "[^][v] Move    [ENTER] On / off    [ESC] Close", a);
}
