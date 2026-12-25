// Quick panel: slides in from the right over the screen (like the Windows 10 action center),
// opened from an item of the top bar on "Who's playing?". Each item has its own panel:
//   sound   - volume, sounds on / off
//   Wi-Fi   - connection state, opens the Windows network settings
//   battery - charge and state (opens the Windows battery settings), power mode, battery saver,
//             charge limit (these three only work on Linux for now)
//   clock   - big time and date, opens the Windows date and time settings
// The rows look like the settings rows.
#include "screens/screens.h"
#include "core/storage.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "util/timeutil.h"
#include "ui/topbar.h"
#include "ui/ui.h"

#include <math.h>
#include <string.h>
#include <stdio.h>

enum QuickRow { QR_VOLUME, QR_SOUNDS, QR_NETWORK, QR_BATTERY, QR_POWER_MODE, QR_BATTERY_SAVER, QR_CHARGE_LIMIT, QR_DATETIME };

static const char* kPowerProfileNames[POWER_PROFILE_COUNT] = { "Power saver", "Balanced", "Performance" };

static const float kPanelW = 460.0f;
static const float kRowX   = 24.0f;        // From the panel's left edge
static const float kRowH   = 66.0f;        // Same as the settings rows
static const float kRowGap = 12.0f;

static const char* kTitles[STATUS_COUNT] = { "PROFILE", "SOUND", "NETWORK", "BATTERY", "DATE AND TIME" };

// Rows of the panel of a top bar item
static int PanelRows(int item, int* rows)
{
    switch (item)
    {
    case STATUS_SOUND:   rows[0] = QR_VOLUME; rows[1] = QR_SOUNDS; return 2;
    case STATUS_WIFI:    rows[0] = QR_NETWORK;  return 1;
    case STATUS_BATTERY:
        rows[0] = QR_BATTERY; rows[1] = QR_POWER_MODE; rows[2] = QR_BATTERY_SAVER; rows[3] = QR_CHARGE_LIMIT;
        return 4;
    default:             rows[0] = QR_DATETIME; return 1;
    }
}

static float PanelX(float anim)
{
    float e = 1.0f - powf(1.0f - anim, 3.0f);      // Ease out: fast in, soft stop
    return SCREEN_W - kPanelW * e;
}

// The clock panel has the big time and date above its row
static Rectangle RowRect(int item, int index, float panelX)
{
    float top = (item == STATUS_CLOCK) ? 214.0f : 104.0f;
    return Rectangle{ panelX + kRowX, top + index * (kRowH + kRowGap), kPanelW - 2.0f * kRowX, kRowH };
}

void OpenQuickPanel(App& app, int statusItem)
{
    app.quickOpen = true;
    app.quickItem = (statusItem >= 0 && statusItem < STATUS_COUNT) ? statusItem : STATUS_SOUND;
    app.quickSel = 0;
    PlayUiSound(SND_SELECT);
}

static void SettingChanged(App& app)
{
    SaveSettings(&app.settings);
    SoundApplySettings(&app.settings);      // So the click below already uses the new volume
    PlayUiSound(SND_TOGGLE);
}

// ENTER / click (dir = +1) or LEFT / RIGHT (dir = -1 / +1, "arrow" = true) on a row
static void ChangeRow(App& app, int row, int dir, bool arrow)
{
    switch (row)
    {
    case QR_VOLUME:     // 0..10; ENTER wraps around from 10 to 0
    {
        int v = app.settings.volume + dir;
        if (v > 10) v = arrow ? 10 : 0;
        if (v < 0) v = 0;
        if (v == app.settings.volume) return;
        app.settings.volume = (unsigned char)v;
        SettingChanged(app);
        break;
    }
    case QR_SOUNDS:
        app.settings.muted = !app.settings.muted;
        SettingChanged(app);
        break;

    // Windows decides about these: open its settings page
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
        SetBatterySaver(!GetBatterySaver());
        PlayUiSound(SND_TOGGLE);
        break;
    case QR_CHARGE_LIMIT:   // 80 % (keeps the battery healthy) or 100 %
        SetChargeLimit(GetChargeLimit() == 100 ? 80 : 100);
        PlayUiSound(SND_TOGGLE);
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
    bool gamepad = IsGamepadAvailable(0);
    int  rows[4];
    int  count = PanelRows(app.quickItem, rows);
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

    // Mouse: hover highlights a row, a click presses it; a click next to the panel closes it
    float px = PanelX(app.quickAnim);
    if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f || MouseClicked())
    {
        bool onRow = false;
        for (int i = 0; i < count; i++)
            if (CheckCollisionPointRec(f.mouse, RowRect(app.quickItem, i, px)))
            {
                app.quickSel = i;
                onRow = true;
                if (MouseClicked()) confirm = true;
            }
        if (!onRow && MouseClicked() && f.mouse.x < px) close = true;
    }
    if (app.quickSel != oldSel) PlayUiSound(SND_MOVE);

    if (close)
    {
        app.quickOpen = false;
        PlayUiSound(SND_BACK);
        return;
    }
    int row = rows[app.quickSel];
    if (confirm)     ChangeRow(app, row, +1, false);
    else if (left)   ChangeRow(app, row, -1, true);
    else if (right)  ChangeRow(app, row, +1, true);
}

void DrawQuickPanel(const App& app, const Frame& f)
{
    float a = app.quickAnim;
    if (a <= 0.01f) return;
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
    float px = PanelX(a);
    int   rows[4];
    int   count = PanelRows(app.quickItem, rows);

    // The screen behind is dimmed, the panel is dark glass with a thin light edge
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.45f * a));
    DrawRectangleRec(Rectangle{ px, 0, kPanelW, (float)SCREEN_H }, Fade(Color{ 14, 12, 22, 255 }, 0.94f));
    DrawRectangleRec(Rectangle{ px, 0, 1, (float)SCREEN_H }, Fade(WHITE, 0.12f));

    // Title like the settings header; the clock panel also shows the big time and date
    UiText(kTitles[app.quickItem], (int)(px + kRowX + 6), 40, 28, Fade(WHITE, 0.8f));
    struct tm tmInfo = GetLocalTime();
    if (app.quickItem == STATUS_CLOCK)
    {
        UiText(FormatClock(&tmInfo, app.settings.use24h), (int)(px + kRowX + 4), 96, 64, WHITE);
        UiText(FormatDate(&tmInfo), (int)(px + kRowX + 6), 172, 20, Fade(WHITE, 0.6f));
    }

    int  percent = 0; bool charging = false;
    TopBarBattery(f.time, percent, charging);
    NetState net = TopBarNetwork(f.time);

    for (int i = 0; i < count; i++)
    {
        Rectangle rr = RowRect(app.quickItem, i, px);
        bool  sel = (i == app.quickSel);
        Color mainColor = sel && FOCUS_WHITE ? Color{ 20, 20, 40, 255 } : WHITE;
        Color dimColor = sel && FOCUS_WHITE ? Color{ 70, 70, 100, 255 } : Fade(WHITE, 0.6f);

        char label[32], sub[64], value[32];
        int  toggle = -1;                   // 0 / 1: an on / off switch instead of the value text
        int  choice = -1, choices = 0;      // Several choices: arrows + dots (DrawSelector)
        switch (rows[i])
        {
        case QR_VOLUME:
            snprintf(label, sizeof(label), "Volume");
            snprintf(sub, sizeof(sub), "%s", app.settings.muted ? "Sounds are off" : "Loudness of the launcher sounds");
            snprintf(value, sizeof(value), "%d%%", app.settings.volume * 10);
            choice = app.settings.volume; choices = 11;
            break;
        case QR_SOUNDS:
            snprintf(label, sizeof(label), "Sounds");
            snprintf(sub, sizeof(sub), "Clicks and music of the launcher");
            value[0] = 0; toggle = app.settings.muted ? 0 : 1;
            break;
        case QR_NETWORK:
            snprintf(label, sizeof(label), "%s", net == NET_WIRED ? "Ethernet" : "Wi-Fi");
            snprintf(sub, sizeof(sub), "%s", net == NET_WIFI ? "Connected" : net == NET_WIRED ? "Connected with a cable" : "Not connected");
            snprintf(value, sizeof(value), "Settings  >");
            break;
        case QR_BATTERY:
            snprintf(label, sizeof(label), "%d%%", percent);
            snprintf(sub, sizeof(sub), "%s", charging ? "Charging" : percent <= 20 ? "Low, plug in the charger" : "On battery");
            snprintf(value, sizeof(value), "Settings  >");
            break;
        case QR_POWER_MODE:
            snprintf(label, sizeof(label), "Power mode");
            snprintf(sub, sizeof(sub), "%s", "Speed or longer battery life");
            snprintf(value, sizeof(value), "%s", kPowerProfileNames[GetPowerProfile()]);
            choice = GetPowerProfile(); choices = POWER_PROFILE_COUNT;
            break;
        case QR_BATTERY_SAVER:
            snprintf(label, sizeof(label), "Battery saver");
            snprintf(sub, sizeof(sub), "%s", "Dimmer screen, less work in the back");
            value[0] = 0; toggle = GetBatterySaver() ? 1 : 0;
            break;
        case QR_CHARGE_LIMIT:
            snprintf(label, sizeof(label), "Charge limit");
            snprintf(sub, sizeof(sub), "%s", "80 % keeps the battery healthy longer");
            value[0] = 0; toggle = GetChargeLimit() < 100 ? 1 : 0;   // On = stop at 80 %
            break;
        default:
            snprintf(label, sizeof(label), "Date and time");
            snprintf(sub, sizeof(sub), "Time zone, clock and calendar");
            snprintf(value, sizeof(value), "Settings  >");
            break;
        }

        // Same look as the settings rows
        static float focusAnim[16] = { 0 };
        float focus = ButtonFocus(focusAnim[rows[i] % 16], sel, f.dt);
        if (FOCUS_WHITE) focus = sel ? 1.0f : 0.0f;             // The white row jumps with its text
        DrawFocusBox(rr, 0.1f * rr.height, 0.12f, focus, 1.0f);

        UiText(label, (int)rr.x + 30, (int)rr.y + 12, 26, mainColor);
        UiText(sub, (int)rr.x + 30, (int)rr.y + 42, 16, dimColor);
        // "...  >": a row that opens something; the ">" becomes the drawn arrow (DrawSelector, no dots)
        size_t valueLen = strlen(value);
        bool   link = valueLen >= 3 && strcmp(value + valueLen - 3, "  >") == 0;
        if (link) value[valueLen - 3] = 0;
        int valueW = UiMeasure(value, 24);
        if (choices > 0 || link) DrawSelector(rr, value, choice, link ? -1 : choices, sel, 1.0f, 200 + rows[i]);
        else
            UiText(value, (int)(rr.x + rr.width - 30 - valueW), (int)(rr.y + (rr.height - 24) / 2.0f), 24, mainColor);
        if (toggle >= 0) DrawToggle(rr, toggle == 1, sel, 1.0f, 200 + rows[i]);
    }

    DrawBottomHints(app.quickItem == STATUS_SOUND || app.quickItem == STATUS_BATTERY ? "[^][v] Move    [<][>] Change    [ENTER] Select    [ESC] Close"
                                                  : "[ENTER] Open    [ESC] Close", a);
}
