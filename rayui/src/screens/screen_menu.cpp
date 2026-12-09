#include "screens/screens.h"
#include "ui/layout.h"
#include "stores/library.h"
#include "platform/platform.h"
#include "audio/sound.h"
#include "util/timeutil.h"
#include "ui/ui.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>

// Names of the menu tabs (order = GameFilter)
static const char* kMenuTabs[FILTER_COUNT] = { "All Games", "Favorites", "Installed" };

// Clickable area of a tab name in the top bar
static Rectangle GetMenuTabRect(int tab)
{
    float x = 290.0f;
    for (int t = 0; t < tab; t++) x += UiMeasure(kMenuTabs[t], 22) + 36.0f;
    return Rectangle{ x, 40.0f, (float)UiMeasure(kMenuTabs[tab], 22), 42.0f };
}

void UpdateMenuScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    // Power menu: fades in / out; while it is open it gets all the input
    app.powerAnim += ((app.powerOpen ? 1.0f : 0.0f) - app.powerAnim) * (1.0f - expf(-f.dt * 14.0f));
    if (app.powerOpen)
    {
        UpdatePowerMenu(app, f);
        return;
    }

    // Navigation
    bool left = IsKeyPressed(KEY_LEFT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    bool right = IsKeyPressed(KEY_RIGHT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT));

    // Mouse wheel scrolls through the games too
    float wheel = GetMouseWheelMove();
    if (wheel > 0.0f) left = true;
    if (wheel < 0.0f) right = true;

    // Icons in the top bar (power, settings): UP focuses the settings gear, LEFT / RIGHT
    // move between the icons, DOWN goes back to the tiles.
    // Moving the mouse focuses an icon only while the mouse is over it.
    bool up = IsKeyPressed(KEY_UP) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP));
    bool down = IsKeyPressed(KEY_DOWN) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN));
    bool gearHover = CheckCollisionPointCircle(f.mouse, GetGearCenter(), GEAR_RADIUS + 8.0f);
    bool powerHover = CheckCollisionPointCircle(f.mouse, GetPowerCenter(), POWER_RADIUS + 8.0f);
    if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f)
        app.topFocus = gearHover ? TOP_GEAR : powerHover ? TOP_POWER : TOP_NONE;

    int oldFocus = app.topFocus;
    if (app.topFocus == TOP_NONE)
    {
        if (up) app.topFocus = TOP_GEAR;
        else if (left && app.selected > 0)                   { app.selected--; PlayUiSound(SND_MOVE); }
        else if (right && app.selected < f.visibleCount - 1) { app.selected++; PlayUiSound(SND_MOVE); }
    }
    else
    {
        if (down)                                  app.topFocus = TOP_NONE;
        else if (left && app.topFocus == TOP_GEAR)  app.topFocus = TOP_POWER;
        else if (right && app.topFocus == TOP_POWER) app.topFocus = TOP_GEAR;
    }
    if (app.topFocus != oldFocus && !(f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f)) PlayUiSound(SND_MOVE);

    // Launch button (keyboard / gamepad A)
    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));

    // Mouse click: select the clicked tile, or open it if it is already selected
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        for (int slot = 0; slot < f.visibleCount; slot++)
        {
            if (CheckCollisionPointRec(f.mouse, GetTileRect(slot, app.scroll)))
            {
                app.topFocus = TOP_NONE;
                if (slot == app.selected) confirm = true;
                else { app.selected = slot; PlayUiSound(SND_MOVE); }
                break;
            }
        }
    }

    // Open the settings: click on the gear, ENTER on the focused gear, S key or gamepad Start
    bool openSettings = (app.topFocus == TOP_GEAR && confirm) || (gearHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
        IsKeyPressed(KEY_S) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT));

    // Toggle favorite
    bool favKey = IsKeyPressed(KEY_F) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP));
    if (favKey && f.visibleCount > 0)
    {
        Game* g = &app.games[f.visible[app.selected]];
        g->favorite = !g->favorite;
        snprintf(app.toastText, sizeof(app.toastText), "%s %s", g->title,
            g->favorite ? "added to favorites" : "removed from favorites");
        app.toastTimer = 2.0f;
        PlayUiSound(SND_TOGGLE);
        AppSaveActive(app);
    }

    // Switch tab: All Games / Favorites / Installed.
    // TAB = next, SHIFT+TAB = previous, gamepad RB / LB, or a click on the tab name.
    int newFilter = app.filter;
    if (IsKeyPressed(KEY_TAB))
    {
        bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        newFilter = (app.filter + (shift ? FILTER_COUNT - 1 : 1)) % FILTER_COUNT;
    }
    if (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) newFilter = (app.filter + 1) % FILTER_COUNT;
    if (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1))  newFilter = (app.filter + FILTER_COUNT - 1) % FILTER_COUNT;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        for (int t = 0; t < FILTER_COUNT; t++)
            if (CheckCollisionPointRec(f.mouse, GetMenuTabRect(t))) newFilter = t;
    }
    if (newFilter != app.filter)
    {
        app.filter = newFilter;
        app.selected = 0;
        app.scroll = 0.0f;
        PlayUiSound(SND_TAB);
    }

    // Cycle color theme
    if (IsKeyPressed(KEY_T))
    {
        app.themeIndex = (app.themeIndex + 1) % app.themeCount;
        snprintf(app.toastText, sizeof(app.toastText), "Theme: %s", app.themes[app.themeIndex].name);
        app.toastTimer = 1.5f;
        PlayUiSound(SND_TOGGLE);
        AppSaveActive(app);
    }

    // Switch profile (saves the data of the current one first)
    if (IsKeyPressed(KEY_P) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_LEFT)))
    {
        PlayUiSound(SND_BACK);
        AppSaveActive(app);
        app.profileSel = app.activeProfile;
        app.screen = SCREEN_PROFILES;
        app.fade = 1.0f;
    }
    // Open the settings screen
    else if (openSettings)
    {
        PlayUiSound(SND_SELECT);
        app.settingsSel = 0;
        app.settingsScroll = 0.0f;
        app.screen = SCREEN_SETTINGS;
        app.fade = 1.0f;
    }
    // Open the details screen of the selected game (the game is started from there)
    else if (confirm && app.topFocus == TOP_NONE && f.visibleCount > 0)
    {
        PlayUiSound(SND_SELECT);
        app.currentGame = f.visible[app.selected];
        app.detailButton = 0;                   // Start with the PLAY button highlighted
        app.screen = SCREEN_DETAILS;
        app.fade = 1.0f;
    }

    // Power menu: power icon (click or ENTER when focused), ESC or the gamepad Guide button
    else if ((app.topFocus == TOP_POWER && confirm) || (powerHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
        IsKeyPressed(KEY_ESCAPE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE)))
    {
        OpenPowerMenu(app);
    }
}

// ------------------------------------------------------------------------------------
// Battery indicator in the top bar (next to the settings gear)
// ------------------------------------------------------------------------------------

struct BatteryInfo { bool present; int percent; bool charging; };

// Reads the battery state at most once per 5 seconds (the value changes slowly)
static BatteryInfo GetBattery(double time)
{
    static BatteryInfo info = { false, 0, false };
    static double      lastRead = -100.0;
    if (time - lastRead >= 5.0 || time < lastRead)
    {
        lastRead = time;
        info.present = GetBatteryStatus(info.percent, info.charging);
    }
    return info;
}

// Draws "85%" + a battery icon whose right edge is at "right". Returns the left edge.
static int DrawBattery(const BatteryInfo& b, int right, int centerY)
{
    const int bodyW = 32, bodyH = 16, nubW = 3, nubH = 8;
    int   bodyX = right - nubW - bodyW;
    int   bodyY = centerY - bodyH / 2;
    bool  low = (b.percent <= 20 && !b.charging);
    Color fillCol = low ? Color{ 235, 70, 70, 255 } : b.charging ? Color{ 90, 220, 120, 255 } : WHITE;

    // Outline + positive terminal
    DrawRectangleRoundedLinesEx(Rectangle{ (float)bodyX, (float)bodyY, (float)bodyW, (float)bodyH }, 0.3f, 6, 2.0f, WHITE);
    DrawRectangle(bodyX + bodyW, centerY - nubH / 2, nubW, nubH, WHITE);

    // Charge level
    int innerW = (int)((bodyW - 6) * b.percent / 100.0f + 0.5f);
    if (innerW > 0) DrawRectangle(bodyX + 3, bodyY + 3, innerW, bodyH - 6, fillCol);

    // Lightning bolt while charging
    if (b.charging)
    {
        float cx = bodyX + bodyW / 2.0f, cy = (float)centerY;
        Color dark = Color{ 20, 20, 30, 255 };
        DrawTriangle(Vector2{ cx + 2, cy - 7 }, Vector2{ cx - 5, cy + 1 }, Vector2{ cx + 1, cy + 1 }, dark);
        DrawTriangle(Vector2{ cx - 1, cy - 1 }, Vector2{ cx - 2, cy + 7 }, Vector2{ cx + 5, cy - 1 }, dark);
    }

    // Percentage text on the left of the icon
    char text[8];
    snprintf(text, sizeof(text), "%d%%", b.percent);
    int textW = UiMeasure(text, 18);
    int textX = bodyX - 8 - textW;
    UiText(text, textX, centerY - 9, 18, low ? fillCol : Fade(WHITE, 0.85f));
    return textX;
}

void DrawMenuScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);

    // ----- Top bar --------------------------------------------------------
    UiText("PLAYMENU", 60, 35, 34, WHITE);

    // Category tabs, with an underline below the active one
    for (int t = 0; t < FILTER_COUNT; t++)
    {
        Rectangle tr = GetMenuTabRect(t);
        bool      active = (t == app.filter);
        UiText(kMenuTabs[t], (int)tr.x, 45, 22, active ? WHITE : Fade(WHITE, 0.45f));
        if (active) DrawRectangle((int)tr.x, 78, (int)tr.width, 3, WHITE);
    }

    // Small "syncing" note while a store library is being downloaded (under the tabs)
    if (LibraryAnySyncing(app))
        UiText("Syncing library...", (int)GetMenuTabRect(0).x, 84, 14, Fade(WHITE, 0.5f + 0.3f * sinf((float)f.time * 4.0f)));

    // Power icon + settings gear (far right of the top bar), with a pulsing highlight when focused
    {
        float   iconPulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
        Vector2 gc = GetGearCenter();
        Vector2 pc = GetPowerCenter();
        if (app.topFocus == TOP_GEAR)
        {
            DrawCircle((int)gc.x, (int)gc.y, GEAR_RADIUS + 10.0f, Fade(WHITE, 0.12f + 0.1f * iconPulse));
            DrawRing(gc, GEAR_RADIUS + 9.0f, GEAR_RADIUS + 12.0f, 0.0f, 360.0f, 48, WHITE);
        }
        if (app.topFocus == TOP_POWER)
        {
            DrawCircle((int)pc.x, (int)pc.y, POWER_RADIUS + 10.0f, Fade(WHITE, 0.12f + 0.1f * iconPulse));
            DrawRing(pc, POWER_RADIUS + 9.0f, POWER_RADIUS + 12.0f, 0.0f, 360.0f, 48, WHITE);
        }
        DrawGear(gc, GEAR_RADIUS, WHITE);
        DrawPowerIcon(pc, POWER_RADIUS, WHITE);
    }

    // Battery (laptops only), between the clock and the power icon
    int iconsLeft = (int)(GetPowerCenter().x - POWER_RADIUS);
    int clockRight = iconsLeft - 30;
    BatteryInfo battery = GetBattery(f.time);
    if (battery.present)
        clockRight = DrawBattery(battery, iconsLeft - 26, (int)GetGearCenter().y) - 28;

    // Clock (real system time) in the format chosen in the settings
    struct tm tmInfo = GetLocalTime();
    const char* clockText = FormatClock(&tmInfo, app.settings.use24h);
    int clockX = clockRight - UiMeasure(clockText, 30);
    UiText(clockText, clockX, 34, 30, WHITE);

    // Optional date under the clock
    if (app.settings.showDate)
    {
        const char* dateText = FormatDate(&tmInfo);
        UiText(dateText, clockRight - UiMeasure(dateText, 16), 70, 16, Fade(WHITE, 0.6f));
    }

    // Active profile: name + colored avatar
    const Profile* activeP = &app.profiles[app.activeProfile];
    int nameX = clockX - 40 - UiMeasure(activeP->name, 22);
    UiText(activeP->name, nameX, 45, 22, Fade(WHITE, 0.8f));
    DrawCircle(nameX - 30, 57, 16, activeP->color);
    {
        char letter[2] = { (char)toupper((unsigned char)activeP->name[0]), '\0' };
        UiText(letter, nameX - 30 - UiMeasure(letter, 20) / 2, 46, 20, WHITE);
    }

    DrawLine(60, 100, SCREEN_W - 60, 100, Fade(WHITE, 0.3f));

    // ----- Empty state ----------------------------------------------------
    if (f.visibleCount == 0)
    {
        if (app.filter == FILTER_FAVORITES)
        {
            DrawTextCentered("No favorites yet", SCREEN_W / 2, 300, 36, WHITE);
            DrawTextCentered("Press F on a game to add it, or TAB to switch the list.",
                SCREEN_W / 2, 350, 20, Fade(WHITE, 0.6f));
        }
        else if (app.filter == FILTER_INSTALLED)
        {
            DrawTextCentered("No installed games", SCREEN_W / 2, 300, 36, WHITE);
            DrawTextCentered("Games installed in Steam show up here. Press TAB to switch the list.",
                SCREEN_W / 2, 350, 20, Fade(WHITE, 0.6f));
        }
        else if (LibraryAnySyncing(app))
        {
            float angle = (float)f.time * 360.0f;
            DrawRing(Vector2{ SCREEN_W / 2.0f, 260 }, 22, 30, angle, angle + 110, 32, WHITE);
            DrawTextCentered("Loading your game library...", SCREEN_W / 2, 310, 32, WHITE);
        }
        else
        {
            bool anyConnected = false;
            for (int s = 0; s < StoreCount(); s++) anyConnected |= app.stores[s].account.connected;

            DrawTextCentered("No games yet", SCREEN_W / 2, 300, 36, WHITE);
            DrawTextCentered(anyConnected ? "The connected store has no games on this account."
                                          : "Connect your Steam account in Settings (S) to see your games here.",
                SCREEN_W / 2, 350, 20, Fade(WHITE, 0.6f));
        }
    }

    // ----- Tile row -------------------------------------------------------
    for (int slot = 0; slot < f.visibleCount; slot++)
    {
        float distance = fabsf(slot - app.scroll);
        if (distance > 4.5f) continue;                  // Off-screen, skip drawing

        const Game* g = &app.games[f.visible[slot]];
        Rectangle   r = GetTileRect(slot, app.scroll);
        float    focus = fmaxf(0.0f, 1.0f - distance);  // 1 = selected, 0 = far away
        float    alpha = 0.55f + 0.45f * focus;

        // Drop shadow
        DrawRectangleRec(Rectangle{ r.x + 8, r.y + 14, r.width, r.height }, Fade(BLACK, 0.35f));

        if (g->coverState == COVER_READY)
        {
            // Store cover image
            DrawCoverImage(g->cover, r, g->color, alpha);
        }
        else
        {
            // Tile body: vertical gradient from light to dark version of the color
            DrawRectangleGradientV((int)r.x, (int)r.y, (int)r.width, (int)r.height,
                Fade(ColorBrightness(g->color, 0.25f), alpha),
                Fade(ColorBrightness(g->color, -0.25f), alpha));

            // Big first letter as a stand-in for a cover image
            char letter[2] = { g->title[0], '\0' };
            int  letterSize = (int)(r.width * 0.5f);
            int  letterWidth = UiMeasure(letter, letterSize);
            UiText(letter, (int)(r.x + (r.width - letterWidth) / 2.0f),
                (int)(r.y + r.height * 0.3f), letterSize, Fade(WHITE, alpha));

            // Genre label in the bottom-left corner of the tile
            UiText(g->genre, (int)r.x + 12, (int)(r.y + r.height - 28), 16, Fade(WHITE, 0.7f * alpha));
        }

        // Store games that are not installed are a bit darker
        if (g->store >= 0 && !g->installed)
            DrawRectangleRec(r, Fade(BLACK, 0.3f * alpha));

        // Favorite star in the top-right corner
        if (g->favorite)
            DrawStarShape(Vector2{ r.x + r.width - 24, r.y + 24 }, 13.0f, Color{ 255, 200, 40, 255 });

        // Highlight for the selected tile
        if (distance < 0.5f)
        {
            float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);

            // Soft pulsing glow made from several expanding outlines
            for (int ring = 1; ring <= 4; ring++)
            {
                Rectangle glow = { r.x - ring * 3.0f, r.y - ring * 3.0f,
                                   r.width + ring * 6.0f, r.height + ring * 6.0f };
                DrawRectangleLinesEx(glow, 2, Fade(WHITE, (0.28f - ring * 0.06f) * (0.5f + pulse * 0.5f)));
            }

            // Solid white frame
            DrawRectangleLinesEx(r, 4, WHITE);

            // Game title below the tile
            int titleSize = UiFitSize(g->title, 32, SCREEN_W - 120, 18);
            DrawTextCentered(g->title, (int)(r.x + r.width / 2.0f), (int)(r.y + r.height + 22), titleSize, WHITE);
        }
    }

    // ----- Info panel for the selected game ---------------------------------
    if (f.visibleCount > 0)
    {
        const Game* g = &app.games[f.visible[app.selected]];

        // Description
        DrawTextCentered(g->description, SCREEN_W / 2, 568, 22, Fade(WHITE, 0.85f));

        // Play time (right aligned to the center) and rating (left aligned from the center)
        const char* playText = TextFormat("Play time: %s", FormatPlaytime(g->playSeconds));
        if (g->rating > 0)
        {
            UiText(playText, SCREEN_W / 2 - 40 - UiMeasure(playText, 20), 608, 20, Fade(WHITE, 0.7f));
            UiText("Rating:", SCREEN_W / 2 + 40, 608, 20, Fade(WHITE, 0.7f));
            DrawRating(g->rating, SCREEN_W / 2.0f + 40.0f + UiMeasure("Rating:", 20) + 10.0f, 618.0f);
        }
        else DrawTextCentered(playText, SCREEN_W / 2, 608, 20, Fade(WHITE, 0.7f));     // Stores have no rating

        // Page indicator: dots for small libraries, "12 / 340" for big ones
        if (f.visibleCount <= 30)
        {
            for (int slot = 0; slot < f.visibleCount; slot++)
            {
                float dotX = SCREEN_W / 2.0f + (slot - (f.visibleCount - 1) / 2.0f) * 22.0f;
                bool  active = (slot == app.selected);
                DrawCircle((int)dotX, 655, active ? 6.0f : 4.0f, Fade(WHITE, active ? 1.0f : 0.35f));
            }
        }
        else DrawTextCentered(TextFormat("%d / %d", app.selected + 1, f.visibleCount), SCREEN_W / 2, 645, 18, Fade(WHITE, 0.6f));
    }

    // ----- Controls hint ----------------------------------------------------
    DrawTextCentered("[<][>] Select  [ENTER] Open  [F] Favorite  [TAB] Filter  [T] Theme  [P] Profile  [S] Settings  [ESC] Power",
        SCREEN_W / 2, SCREEN_H - 36, 18, Fade(WHITE, 0.55f));

    // ----- Power menu (dims everything above) + toast notification ------------
    DrawPowerMenu(app, f);
    DrawToast(app.toastText, app.toastTimer);
}
