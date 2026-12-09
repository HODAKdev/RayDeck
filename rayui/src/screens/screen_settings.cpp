#include "screens/screens.h"
#include "ui/layout.h"
#include "stores/library.h"
#include "audio/sound.h"
#include "core/storage.h"
#include "util/timeutil.h"
#include "ui/ui.h"

#include <math.h>
#include <stdio.h>

// Fixed options + one row per game store
static int SettingsCount(void)
{
    return SETTINGS_BASE_COUNT + StoreCount();
}

// 1 = row fully inside the visible list, fading to 0 while it scrolls out (top or bottom)
static float RowVisibility(int index, float scroll)
{
    float pos = index - scroll;                     // 0 = first visible slot
    float vis = fminf(pos + 1.0f, (float)SETTINGS_VISIBLE - pos);
    return fminf(fmaxf(vis, 0.0f), 1.0f);
}

// ENTER on a store row: connect, or (pressed twice) disconnect
static void PressStoreRow(App& app, int s)
{
    StoreState& st = app.stores[s];
    if (st.connecting) return;

    if (!st.account.connected)
    {
        OpenStoreLogin(app, s);
    }
    else if (app.disconnectStore == s && app.disconnectTimer > 0.0f)
    {
        LibraryDisconnect(app, s);
        app.disconnectTimer = 0.0f;
        snprintf(app.toastText, sizeof(app.toastText), "%s disconnected", GetStore(s)->Name());
        app.toastTimer = 2.0f;
    }
    else
    {
        app.disconnectStore = s;    // Ask for a second press first
        app.disconnectTimer = 3.0f;
    }
}

void UpdateSettingsScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);
    int  count = SettingsCount();

    // Move between the options
    bool up = IsKeyPressed(KEY_UP) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP));
    bool down = IsKeyPressed(KEY_DOWN) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN));
    int  oldSel = app.settingsSel;
    if (up && app.settingsSel > 0)          app.settingsSel--;
    if (down && app.settingsSel < count - 1) app.settingsSel++;

    // Change the highlighted option (the direction only matters for the theme)
    int dir = 0;
    if (IsKeyPressed(KEY_LEFT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT))) dir = -1;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) ||
            IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)))) dir = 1;

    // Mouse: hover highlights an option, click changes it (only fully visible rows)
    for (int i = 0; i < count; i++)
    {
        if (RowVisibility(i, app.settingsScroll) > 0.9f && CheckCollisionPointRec(f.mouse, GetSettingsRowRect(i, app.settingsScroll)))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) app.settingsSel = i;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { app.settingsSel = i; dir = 1; }
        }
    }
    if (app.settingsSel != oldSel) PlayUiSound(SND_MOVE);

    // Scroll so the highlighted row is visible (smoothly)
    float top = app.settingsScroll;
    int   maxTop = count > SETTINGS_VISIBLE ? count - SETTINGS_VISIBLE : 0;
    float target = fminf(fmaxf(roundf(top), (float)(app.settingsSel - SETTINGS_VISIBLE + 1)), (float)app.settingsSel);
    target = fminf(fmaxf(target, 0.0f), (float)maxTop);
    app.settingsScroll += (target - top) * (1.0f - expf(-f.dt * 14.0f));
    if (fabsf(target - app.settingsScroll) < 0.002f) app.settingsScroll = target;

    // Back to the menu
    bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
    if (back)
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_MENU;
        app.fade = 1.0f;
    }
    else if (dir != 0 && app.settingsSel >= SETTINGS_BASE_COUNT)
    {
        if (dir > 0)
        {
            PlayUiSound(SND_SELECT);
            PressStoreRow(app, app.settingsSel - SETTINGS_BASE_COUNT);
        }
    }
    else if (dir != 0)
    {
        switch (app.settingsSel)
        {
        case 0:     // Time format: 24-hour <-> 12-hour (AM/PM)
            app.settings.use24h = !app.settings.use24h;
            break;

        case 1:     // Show / hide the date under the clock
            app.settings.showDate = !app.settings.showDate;
            break;

        case 2:     // Color theme (saved in the profile)
            app.themeIndex = (app.themeIndex + dir + app.themeCount) % app.themeCount;
            AppSaveActive(app);
            break;

        case 3:     // Animated colors on / off
            app.settings.animatedColors = !app.settings.animatedColors;
            break;

        case 4:     // Background: game art <-> plain colors
            app.settings.plainBackground = !app.settings.plainBackground;
            break;

        case 5:     // UI sounds on / off
            app.settings.muted = !app.settings.muted;
            break;

        case 6:     // Volume 0..10 (ENTER wraps around from 10 to 0)
        {
            int v = app.settings.volume + dir;
            if (dir > 0 && v > 10) v = IsKeyPressed(KEY_RIGHT) ? 10 : 0;
            if (v < 0) v = 0;
            app.settings.volume = (unsigned char)v;
            break;
        }
        }
        SaveSettings(&app.settings);
        SoundApplySettings(&app.settings);     // So the click below already uses the new volume
        PlayUiSound(SND_TOGGLE);
    }
}

void DrawSettingsScreen(const App& app, const Frame& f)
{
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
    int   count = SettingsCount();

    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    // Header with a small gear
    UiText("SETTINGS", 60, 40, 28, Fade(WHITE, 0.8f));
    DrawGear(Vector2{ 60.0f + UiMeasure("SETTINGS", 28) + 36.0f, 56.0f }, 14.0f, Fade(WHITE, 0.8f));
    DrawLine(60, 100, SCREEN_W - 60, 100, Fade(WHITE, 0.3f));

    // Texts of the options (the time format row shows the current time as a preview)
    struct tm tmInfo = GetLocalTime();
    char nowText[48];
    snprintf(nowText, sizeof(nowText), "Now: %s", FormatClock(&tmInfo, app.settings.use24h));

    char themeValue[48];
    snprintf(themeValue, sizeof(themeValue), "<  %s  >", app.themes[app.themeIndex].name);

    for (int i = 0; i < count; i++)
    {
        float vis = RowVisibility(i, app.settingsScroll);     // Rows scrolling out fade away
        if (vis <= 0.0f) continue;

        Rectangle rr = GetSettingsRowRect(i, app.settingsScroll);
        bool      sel = (i == app.settingsSel);
        Color     mainColor = Fade(sel ? Color{ 20, 20, 40, 255 } : WHITE, vis);
        Color     dimColor = sel ? Fade(Color{ 70, 70, 100, 255 }, vis) : Fade(WHITE, 0.6f * vis);

        char label[64], sub[160], value[128];
        switch (i)
        {
        case 0:
            snprintf(label, sizeof(label), "Time format");
            snprintf(sub, sizeof(sub), "%s", nowText);
            snprintf(value, sizeof(value), "%s", app.settings.use24h ? "24-hour" : "12-hour (AM/PM)");
            break;
        case 1:
            snprintf(label, sizeof(label), "Show date");
            snprintf(sub, sizeof(sub), "Date under the clock in the top bar");
            snprintf(value, sizeof(value), "%s", app.settings.showDate ? "On" : "Off");
            break;
        case 2:
            snprintf(label, sizeof(label), "Color theme");
            snprintf(sub, sizeof(sub), "Background of the launcher");
            snprintf(value, sizeof(value), "%s", themeValue);
            break;
        case 3:
            snprintf(label, sizeof(label), "Animated colors");
            snprintf(sub, sizeof(sub), "Background colors slowly change over time");
            snprintf(value, sizeof(value), "%s", app.settings.animatedColors ? "On" : "Off");
            break;
        case 4:
            snprintf(label, sizeof(label), "Background");
            snprintf(sub, sizeof(sub), "Behind the menu and game details");
            snprintf(value, sizeof(value), "%s", app.settings.plainBackground ? "Colors only" : "Game art");
            break;
        case 5:
            snprintf(label, sizeof(label), "Sounds");
            snprintf(sub, sizeof(sub), "Clicks and effects of the launcher");
            snprintf(value, sizeof(value), "%s", app.settings.muted ? "Off" : "On");
            break;
        case 6:
            snprintf(label, sizeof(label), "Volume");
            snprintf(sub, sizeof(sub), "%s", app.settings.muted ? "Sounds are off" : "Loudness of the launcher sounds");
            snprintf(value, sizeof(value), "<  %d%%  >", app.settings.volume * 10);
            break;
        default:
        {
            int               s = i - SETTINGS_BASE_COUNT;
            const GameStore*  store = GetStore(s);
            const StoreState& st = app.stores[s];

            snprintf(label, sizeof(label), "%s account", store->Name());

            if (st.error[0] != '\0')     snprintf(sub, sizeof(sub), "%s", st.error);
            else if (st.syncing)         snprintf(sub, sizeof(sub), "Updating your %s library...", store->Name());
            else if (st.account.connected) snprintf(sub, sizeof(sub), "Your %s games and covers are in the menu", store->Name());
            else                         snprintf(sub, sizeof(sub), "Show your %s library and covers in the menu", store->Name());

            if (st.connecting)              snprintf(value, sizeof(value), "Connecting...");
            else if (!st.account.connected) snprintf(value, sizeof(value), "Connect  >");
            else if (app.disconnectStore == s && app.disconnectTimer > 0.0f) snprintf(value, sizeof(value), "Press again to disconnect");
            else snprintf(value, sizeof(value), "%s  -  %d games", st.account.displayName.c_str(), (int)st.games.size());
        } break;
        }

        // Pulsing glow behind the highlighted row
        if (sel)
            DrawRectangleRounded(Rectangle{ rr.x - 6, rr.y - 6, rr.width + 12, rr.height + 12 },
                0.2f, 8, Fade(WHITE, (0.15f + 0.15f * pulse) * vis));

        DrawRectangleRounded(rr, 0.2f, 8, Fade(WHITE, (sel ? 1.0f : 0.12f) * vis));

        UiText(label, (int)rr.x + 30, (int)rr.y + 12, 26, mainColor);
        UiText(sub, (int)rr.x + 30, (int)rr.y + 42, 16, dimColor);

        int valueW = UiMeasure(value, 24);
        UiText(value, (int)(rr.x + rr.width - 30 - valueW), (int)(rr.y + (rr.height - 24) / 2.0f), 24, mainColor);
    }

    // Small arrows when there are more rows above / below
    float maxTop = (float)(count > SETTINGS_VISIBLE ? count - SETTINGS_VISIBLE : 0);
    float cx = SCREEN_W / 2.0f;
    if (app.settingsScroll > 0.05f)
        DrawTriangle(Vector2{ cx, 104 }, Vector2{ cx - 10, 112 }, Vector2{ cx + 10, 112 }, Fade(WHITE, 0.6f));
    if (app.settingsScroll < maxTop - 0.05f)
        DrawTriangle(Vector2{ cx - 10, 662 }, Vector2{ cx, 670 }, Vector2{ cx + 10, 662 }, Fade(WHITE, 0.6f));

    DrawTextCentered("[^][v] Move    [ENTER] / [<][>] Change    [ESC] Back", SCREEN_W / 2, SCREEN_H - 36, 18, Fade(WHITE, 0.55f));

    DrawToast(app.toastText, app.toastTimer);
}
