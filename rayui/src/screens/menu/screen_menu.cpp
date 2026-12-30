#include "screens/screens.h"
#include "ui/layout.h"
#include "stores/library/library.h"
#include "platform/platform.h"
#include "audio/sound.h"
#include "util/timeutil.h"
#include "ui/widgets/toast.h"
#include "ui/draw/ui.h"
#include "ui/language.h"
#include "ui/widgets/avatars.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>

// Classic main menu (MENU_STYLE 0). The console-style one is in screen_menu_hero.cpp.
#if MENU_STYLE == 0

// Names of the menu tabs (order = GameFilter)
static const char* kMenuTabs[FILTER_COUNT] = { "All Games", "Favorites", "Installed" };

// Clickable area of a tab name in the top bar
static Rectangle GetMenuTabRect(int tab)
{
    float x = 60.0f;                // Left margin (same as the line under the top bar)
    for (int t = 0; t < tab; t++) x += UiMeasure(Tr(kMenuTabs[t]), 22) + 36.0f;
    return Rectangle{ x, 40.0f, (float)UiMeasure(Tr(kMenuTabs[tab]), 22), 42.0f };
}

// Input of the older main menu with the tiles in the middle. MENU_STYLE in config.h chooses which of the two
// menus is used.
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
    bool left = NavLeft();            // Held arrows repeat
    bool right = NavRight();

    // Mouse wheel scrolls through the games too
    float wheel = MouseWheel();
    if (wheel > 0.0f) left = true;
    if (wheel < 0.0f) right = true;

    // Icons in the top bar (power, settings): UP focuses the settings gear, LEFT / RIGHT
    // move between the icons, DOWN goes back to the tiles.
    // Moving the mouse focuses an icon only while the mouse is over it.
    bool up = IsKeyPressed(KEY_UP) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP));
    bool down = IsKeyPressed(KEY_DOWN) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN));
#if TOPBAR_ICONS
    bool gearHover = CheckCollisionPointCircle(f.mouse, GetGearCenter(), 22.0f);
    bool powerHover = CheckCollisionPointCircle(f.mouse, GetPowerCenter(), 22.0f);
    if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f)
        app.topFocus = gearHover ? TOP_GEAR : powerHover ? TOP_POWER : TOP_NONE;
#else
    // Icons are not drawn: nothing to hover or focus (ESC / S still work)
    bool gearHover = false, powerHover = false;
    up = false;
    app.topFocus = TOP_NONE;
#endif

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
    if (MouseClicked())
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

    // Open the settings: click on the gear, ENTER on the focused gear or gamepad Start
    bool openSettings = (app.topFocus == TOP_GEAR && confirm) || (gearHover && MouseClicked()) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT));

    // Toggle favorite
    bool favKey = IsKeyPressed(KEY_F) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP));
    if (favKey && f.visibleCount > 0)
    {
        Game* g = &app.games[f.visible[app.selected]];
        g->favorite = !g->favorite;
        ShowToast(app, g->favorite ? TOAST_STAR : TOAST_STAR_OFF, 2.0f, Tr(g->favorite ? "%s added to favorites" : "%s removed from favorites"), g->title);
        PlayUiSound(g->favorite ? SND_FAVORITE : SND_OFF);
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
    if (MouseClicked())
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

    // Switch profile (gamepad View; keyboard: the menu of the profile): logs out (saves first), a locked profile needs its PIN again
    if (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_LEFT))
    {
        PlayUiSound(SND_LOGOUT);
        AppLogout(app);
        return;
    }
    // Open the settings screen
    else if (openSettings)
    {
        OpenSettings(app);
    }
    // Open the details screen of the selected game (the game is started from there)
    else if (confirm && app.topFocus == TOP_NONE && f.visibleCount > 0)
    {
        PlayUiSound(SND_PAGE);
        app.currentGame = f.visible[app.selected];
        app.detailButton = 0;                   // Start with the PLAY button highlighted
        app.screen = SCREEN_DETAILS;
        app.fade = 1.0f;
    }

    // Power menu: power icon (click or ENTER when focused), ESC or the gamepad Guide button
    else if ((app.topFocus == TOP_POWER && confirm) || (powerHover && MouseClicked()) ||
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

// Draws "85%" (unless hidden in the settings) + a slim battery icon whose right edge is at "right". Returns the left edge.
static int DrawBattery(const BatteryInfo& b, int right, float centerY, bool showPercent)
{
    const float bodyW = 26.0f, bodyH = 13.0f, nubW = 2.5f, nubH = 5.0f, line = 1.5f, gap = 1.5f;
    float bodyX = right - nubW - bodyW;
    float bodyY = centerY - bodyH / 2.0f;
    bool  low = (b.percent <= 20 && !b.charging);
    // Charging used to be green, Color{ 90, 220, 120, 255 }; now it is white like the rest
    Color fillCol = low ? Color{ 235, 70, 70, 255 } : WHITE;
    Color frame = Fade(WHITE, 0.85f);

    // Thin outline + positive terminal
    DrawRectangleRoundedLinesEx(Rectangle{ bodyX, bodyY, bodyW, bodyH }, 0.35f, 8, line, frame);
    DrawRectangleRounded(Rectangle{ bodyX + bodyW + 0.5f, centerY - nubH / 2.0f, nubW, nubH }, 0.6f, 4, frame);

    // Charge level, inset from the outline
    float inset = line + gap;
    float innerW = (bodyW - 2.0f * inset) * b.percent / 100.0f;
    if (innerW >= 1.0f)
        DrawRectangleRounded(Rectangle{ bodyX + inset, bodyY + inset, innerW, bodyH - 2.0f * inset }, 0.3f, 4, fillCol);

    // Small lightning bolt left of the icon while charging
    float textRight = bodyX - 7.0f;
    if (b.charging)
    {
        float cx = bodyX - 9.0f, cy = centerY;
        DrawTriangle(Vector2{ cx + 1.5f, cy - 7 }, Vector2{ cx - 4, cy + 1 }, Vector2{ cx + 0.5f, cy + 1 }, fillCol);
        DrawTriangle(Vector2{ cx - 0.5f, cy - 1 }, Vector2{ cx - 1.5f, cy + 7 }, Vector2{ cx + 4, cy - 1 }, fillCol);
        textRight = cx - 8.0f;
    }
    if (!showPercent) return (int)(b.charging ? bodyX - 13.0f : bodyX);   // Settings: icon only, no "85%" (left edge of the bolt or the icon)

    // Percentage text on the left
    char text[8];
    snprintf(text, sizeof(text), "%d%%", b.percent);
    int textX = (int)textRight - UiMeasure(text, 17);
    UiTextMiddle(text, textX, centerY, 17, low ? fillCol : Fade(WHITE, 0.8f));
    return textX;
}

// Draws the older main menu: tabs, top bar and the row of tiles.
void DrawMenuScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);

    // ----- Top bar --------------------------------------------------------

    // Category tabs: the active one is white, the others dimmed
    // (+ bold when TAB_BOLD is 1, + an underline when TAB_UNDERLINE is 1)
    for (int t = 0; t < FILTER_COUNT; t++)
    {
        Rectangle tr = GetMenuTabRect(t);
        bool      active = (t == app.filter);
        if (active && TAB_BOLD) UiTextMiddleBold(Tr(kMenuTabs[t]), (int)tr.x, TOPBAR_CY, 22, WHITE);
        else UiTextMiddle(Tr(kMenuTabs[t]), (int)tr.x, TOPBAR_CY, 22, active ? WHITE : Fade(WHITE, 0.45f));
#if TAB_UNDERLINE
        if (active) DrawRectangle((int)tr.x, 78, (int)tr.width, 3, WHITE);
#endif
    }

    // Small "syncing" note while a store library is being downloaded (under the tabs)
    if (SYNC_NOTE == 2 || (SYNC_NOTE == 1 && LibraryAnySyncing(app)))
        UiText(Tr("Syncing library..."), (int)GetMenuTabRect(0).x, 84, 14, Fade(WHITE, 0.5f + 0.3f * sinf((float)f.time * 4.0f)));

#if TOPBAR_ICONS
    // Power icon + settings gear (far right of the top bar), with a pulsing highlight when focused
    {
        float   iconPulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
        Vector2 gc = GetGearCenter();
        Vector2 pc = GetPowerCenter();
        // Focus: rounded square of the same size around either icon
        if (app.topFocus == TOP_GEAR || app.topFocus == TOP_POWER)
        {
            Vector2   c = (app.topFocus == TOP_GEAR) ? gc : pc;
            const float half = 21.0f;
            Rectangle box = { c.x - half, c.y - half, half * 2.0f, half * 2.0f };
            DrawRectangleRounded(box, 0.35f, 8, Fade(WHITE, 0.12f + 0.1f * iconPulse));
            DrawRectangleRoundedLinesEx(box, 0.35f, 8, 2.0f, WHITE);
        }
        DrawGear(gc, GEAR_RADIUS, WHITE);
        DrawPowerIcon(pc, POWER_RADIUS, WHITE);
    }
#endif

    // Clock text and the width of the whole clock block: the wider of the clock and the date,
    // and at least the width of a full time ("00:00" / "00:00 PM"), so nothing left of it
    // jumps as the time changes
    struct tm tmInfo = GetLocalTime();
    const char* clockText = FormatClock(&tmInfo, app.settings.use24h);
    int blockW = UiMeasure(clockText, 28);
    int fullW  = UiMeasure(app.settings.use24h ? "00:00" : "00:00 PM", 28);
    if (fullW > blockW) blockW = fullW;
    if (TOPBAR_DATE && app.settings.showDate)
    {
        int dateW = UiMeasure(FormatDate(&tmInfo), 16);
        if (dateW > blockW) blockW = dateW;
    }

    // Battery (laptops only)
    BatteryInfo battery = GetBattery(f.time);
    bool showPercent = TOPBAR_PERCENT && !app.settings.hideBatteryPercent;
#if TOPBAR_ICONS
    // Icons far right, then the battery, then the clock
    int iconsLeft = (int)(GetPowerCenter().x - POWER_RADIUS);
    int clockRight = iconsLeft - 28;
    if (battery.present)
        clockRight = DrawBattery(battery, iconsLeft - 24, TOPBAR_CY, showPercent) - 26;
    int nameRight = clockRight - blockW - 36;
#else
    // Clock far right (on the margin), the battery left of it, then the profile
    int clockRight = SCREEN_W - 60;
    int nameRight = clockRight - blockW - 36;
    if (battery.present)
        nameRight = DrawBattery(battery, clockRight - blockW - 26, TOPBAR_CY, showPercent) - 36;
#endif

    // Clock (real system time) in the format chosen in the settings: centered on the
    // top bar row, moved up a little when the date is shown below it
    int clockX = clockRight - UiMeasure(clockText, 28);
    UiTextMiddle(clockText, clockX, (TOPBAR_DATE && app.settings.showDate) ? TOPBAR_CY - 11.0f : TOPBAR_CY, 28, WHITE);

    // Optional date under the clock
    if (TOPBAR_DATE && app.settings.showDate)
    {
        const char* dateText = FormatDate(&tmInfo);
        UiText(dateText, clockRight - UiMeasure(dateText, 16), 63, 16, Fade(WHITE, 0.6f));
    }

    // Active profile: name + colored avatar
    const Profile* activeP = &app.profiles[app.activeProfile];
    int nameX = nameRight - UiMeasure(activeP->name, 22);
    UiTextMiddle(activeP->name, nameX, TOPBAR_CY, 22, Fade(WHITE, 0.8f));
    if (AvatarTexture(activeP->avatarStyle, activeP->avatarSeed) != NULL)
        DrawProfileAvatar(Vector2{ (float)(nameX - 30), TOPBAR_CY }, 16.0f, *activeP);
    else
    {
        DrawCircle(nameX - 30, (int)TOPBAR_CY, 16, activeP->color);
        char letter[2] = { (char)toupper((unsigned char)activeP->name[0]), '\0' };
        UiTextMiddle(letter, nameX - 30 - UiMeasure(letter, 20) / 2, TOPBAR_CY, 20, WHITE);
    }

#if TOPBAR_LINE
    DrawLine(60, 100, SCREEN_W - 60, 100, Fade(WHITE, 0.3f));   // Line under the top bar
#endif

    // ----- Empty state ----------------------------------------------------
    if (f.visibleCount == 0)
    {
        if (app.filter == FILTER_FAVORITES)
        {
            DrawTextCentered(Tr("No favorites yet"), SCREEN_W / 2, 306, 28, WHITE);
            DrawTextCentered(Tr("Press F on a game to add it, or TAB to switch the list."),
                SCREEN_W / 2, 346, 17, Fade(WHITE, 0.6f));
        }
        else if (app.filter == FILTER_INSTALLED)
        {
            DrawTextCentered(Tr("No installed games"), SCREEN_W / 2, 306, 28, WHITE);
            DrawTextCentered(Tr("Games installed in Steam or Epic Games show up here. Press TAB to switch the list."),
                SCREEN_W / 2, 346, 17, Fade(WHITE, 0.6f));
        }
        else if (LibraryAnySyncing(app))
        {
            float angle = (float)f.time * 360.0f;
            DrawRing(Vector2{ SCREEN_W / 2.0f, 260 }, 22, 30, angle, angle + 110, 32, WHITE);
            DrawTextCentered(Tr("Loading your game library..."), SCREEN_W / 2, 310, 28, WHITE);
        }
        else
        {
            bool anyConnected = false;
            for (int s = 0; s < StoreCount(); s++) anyConnected |= app.stores[s].account.connected;

            DrawTextCentered(Tr("No games yet"), SCREEN_W / 2, 306, 28, WHITE);
            DrawTextCentered(anyConnected ? Tr("The connected store has no games on this account.")
                                          : Tr("Connect Steam or Epic Games in Settings to see your games here."),
                SCREEN_W / 2, 346, 17, Fade(WHITE, 0.6f));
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
        const char* playText = TextFormat(Tr("Play time: %s"), FormatPlaytime(g->playSeconds));
        if (g->rating > 0)
        {
            UiText(playText, SCREEN_W / 2 - 40 - UiMeasure(playText, 20), 608, 20, Fade(WHITE, 0.7f));
            UiText(Tr("Rating:"), SCREEN_W / 2 + 40, 608, 20, Fade(WHITE, 0.7f));
            DrawRating(g->rating, SCREEN_W / 2.0f + 40.0f + UiMeasure(Tr("Rating:"), 20) + 10.0f, 618.0f);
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
    DrawBottomHints("[<][>] Select  [ENTER] Open  [F|button_y] Favorite  [TAB|rb] Filter  [|view] Profile  [|menu] Settings  [ESC|guide] Power");

    // ----- Power menu (dims everything above) + toast notification ------------
    DrawPowerMenu(app, f);
}

#endif // MENU_STYLE == 0
