// Console-style main menu (MENU_STYLE 1): a row of small covers under the top bar, the art of
// the selected game fills the screen, and below it the title, a Play button and info cards.
// Started as a copy of screen_menu.cpp (the classic menu, MENU_STYLE 0), which is kept as it was.

#include "screens/screens.h"
#include "ui/layout.h"
#include "stores/library.h"
#include "platform/platform.h"
#include "audio/sound.h"
#include "util/timeutil.h"
#include "ui/ui.h"
#include "ui/avatars.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>

#if MENU_STYLE == 1

// Names of the menu tabs (order = GameFilter)
static const char* kMenuTabs[FILTER_COUNT] = { "All Games", "Favorites", "Installed" };

// Cover row: small portrait tiles (2:3 like the store covers), the selected one is bigger and
// always sits on the left margin; the row slides left as the selection moves right
const float kRowX     = 60.0f;      // Left edge of the selected tile
const float kRowY     = 102.0f;     // Top of the small tiles
const float kTileW    = 92.0f;
const float kTileH    = 138.0f;
const float kTileZoom = 0.3f;       // Selected tile: 30 % bigger
const float kTileGap  = 14.0f;

// Under the art: title, info line, buttons and cards
const float kTitleY   = 408.0f;     // Middle of the game title
const float kInfoY    = 456.0f;     // Middle of the info line
const float kButtonY  = 486.0f;     // Top of the Play / "..." buttons
const float kButtonH  = 52.0f;
const float kPlayW    = 220.0f;
const float kCardY    = 566.0f;     // Top of the info cards
const float kCardH    = 86.0f;
const float kCardW    = 206.0f;
const float kCardGap  = 14.0f;
const int   kButtons  = 2;          // Play, "..." (details)

// Clickable area of a tab name in the top bar
static Rectangle GetMenuTabRect(int tab)
{
    float x = 60.0f;                // Left margin
    for (int t = 0; t < tab; t++) x += UiMeasure(kMenuTabs[t], 22) + 36.0f;
    return Rectangle{ x, 40.0f, (float)UiMeasure(kMenuTabs[tab], 22), 42.0f };
}

// Tile of a slot in the cover row; "scroll" is the animated selection (app.scroll)
static Rectangle HeroTileRect(int slot, float scroll)
{
    float d     = slot - scroll;                        // 0 = selected, 1 = next one...
    float focus = fmaxf(0.0f, 1.0f - fabsf(d));         // 1 = selected
    float zoom  = 1.0f + kTileZoom * focus;
    float extra = kTileW * kTileZoom;                   // The bigger selected tile pushes the next ones right
    float x = kRowX + d * (kTileW + kTileGap) + extra * fminf(fmaxf(d, 0.0f), 1.0f);
    return Rectangle{ x, kRowY - 4.0f * focus, kTileW * zoom, kTileH * zoom };
}

static Rectangle HeroButtonRect(int b)
{
    if (b == 0) return Rectangle{ kRowX, kButtonY, kPlayW, kButtonH };
    return Rectangle{ kRowX + kPlayW + 16.0f, kButtonY, kButtonH, kButtonH };      // Round "..." button
}

static Rectangle HeroCardRect(int c) { return Rectangle{ kRowX + c * (kCardW + kCardGap), kCardY, kCardW, kCardH }; }

// Play the game: a store game is started by its store's client, a demo game shows the fake loading screen
static void PlayGame(App& app, int gameIndex)
{
    Game* g = &app.games[gameIndex];
    app.currentGame = gameIndex;
    if (g->store >= 0)
    {
        GameStore* store = GetStore(g->store);
        if (g->installed)
        {
            PlayUiSound(SND_LAUNCH);
            store->Launch(g->storeId);
            snprintf(app.toastText, sizeof(app.toastText), "Starting %s in %s", g->title, store->Name());
        }
        else
        {
            PlayUiSound(SND_ERROR);
            snprintf(app.toastText, sizeof(app.toastText), "%s is not installed", g->title);
        }
        app.toastTimer = 2.5f;
    }
    else
    {
        PlayUiSound(SND_LAUNCH);
        app.loadProgress = 0.0f;
        app.screen = SCREEN_LOADING;
        app.fade = 1.0f;
    }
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
    app.topFocus = TOP_NONE;        // No top bar icons in this menu (ESC = power, S = settings)
    if (f.visibleCount == 0) app.menuRow = 0;

    // Navigation: LEFT / RIGHT move in the focused row, UP / DOWN switch between the cover
    // row and the buttons
    bool left = NavLeft();            // Held arrows repeat
    bool right = NavRight();
    bool up = IsKeyPressed(KEY_UP) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP));
    bool down = IsKeyPressed(KEY_DOWN) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN));

    // Mouse wheel scrolls through the games (always the cover row)
    float wheel = MouseWheel();
    if (wheel != 0.0f && app.menuRow != 0) app.menuRow = 0;
    if (wheel > 0.0f) left = true;
    if (wheel < 0.0f) right = true;

    if (app.menuRow == 0)
    {
        if (down && f.visibleCount > 0)                      { app.menuRow = 1; app.menuButton = 0; PlayUiSound(SND_MOVE); }
        else if (left && app.selected > 0)                   { app.selected--; PlayUiSound(SND_MOVE); }
        else if (right && app.selected < f.visibleCount - 1) { app.selected++; PlayUiSound(SND_MOVE); }
    }
    else
    {
        if (up)                                              { app.menuRow = 0; PlayUiSound(SND_MOVE); }
        else if (left && app.menuButton > 0)                 { app.menuButton--; PlayUiSound(SND_MOVE); }
        else if (right && app.menuButton < kButtons - 1)     { app.menuButton++; PlayUiSound(SND_MOVE); }
    }

    // ENTER / gamepad A presses the focused thing (on the cover row: Play)
    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));

    // Mouse: a click on a cover selects it (on the selected one: Play), buttons highlight on hover
    bool mouseMoved = (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f);
    for (int b = 0; b < kButtons && f.visibleCount > 0; b++)
    {
        if (!CheckCollisionPointRec(f.mouse, HeroButtonRect(b))) continue;
        if (mouseMoved) { app.menuRow = 1; app.menuButton = b; }
        if (MouseClicked()) { app.menuRow = 1; app.menuButton = b; confirm = true; }
    }
    if (MouseClicked())
    {
        for (int slot = 0; slot < f.visibleCount; slot++)
        {
            if (fabsf(slot - app.scroll) > 14.0f) continue;
            if (CheckCollisionPointRec(f.mouse, HeroTileRect(slot, app.scroll)))
            {
                app.menuRow = 0;
                if (slot == app.selected) confirm = true;
                else { app.selected = slot; PlayUiSound(SND_MOVE); }
                break;
            }
        }
    }

    // Open the settings: S key or gamepad Start
    bool openSettings = IsKeyPressed(KEY_S) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT));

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
        app.menuRow = 0;
        PlayUiSound(SND_TAB);
    }

    // Switch profile: logs out (saves first), a locked profile needs its PIN again
    if (IsKeyPressed(KEY_P) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_LEFT)))
    {
        PlayUiSound(SND_BACK);
        AppLogout(app);
        return;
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
    // "..." button: the details screen of the game (favorite, back)
    else if (confirm && app.menuRow == 1 && app.menuButton == 1 && f.visibleCount > 0)
    {
        PlayUiSound(SND_SELECT);
        app.currentGame = f.visible[app.selected];
        app.detailButton = 0;
        app.screen = SCREEN_DETAILS;
        app.fade = 1.0f;
    }
    // Play: ENTER on the cover row or on the Play button
    else if (confirm && f.visibleCount > 0)
    {
        PlayGame(app, f.visible[app.selected]);
    }
    // Power menu: ESC or the gamepad Guide button (B / BACKSPACE on the buttons goes up first)
    else if (app.menuRow == 1 && (IsKeyPressed(KEY_BACKSPACE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))))
    {
        app.menuRow = 0;
        PlayUiSound(SND_BACK);
    }
    else if (IsKeyPressed(KEY_ESCAPE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE)))
    {
        OpenPowerMenu(app);
    }
}

// ------------------------------------------------------------------------------------
// Battery indicator in the top bar (same as in the classic menu)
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
#if BATTERY_SQUARE
    // Square icon on whole pixels: 2 px frame, sharp corners, nub on the right
    const int bodyW = 30, bodyH = 15, nubW = 3, nubH = 7, line = 2, gap = 2;
    int   bodyX = right - nubW - bodyW;
    int   bodyY = (int)roundf(centerY - bodyH / 2.0f);
    bool  low = (b.percent <= 20 && !b.charging);
    // Charging used to be green, Color{ 90, 220, 120, 255 }; now it is white like the rest
    Color fillCol = low ? Color{ 235, 70, 70, 255 } : WHITE;
    Color frame = WHITE;

    DrawRectangle(bodyX, bodyY, bodyW, line, frame);                        // top
    DrawRectangle(bodyX, bodyY + bodyH - line, bodyW, line, frame);         // bottom
    DrawRectangle(bodyX, bodyY + line, line, bodyH - 2 * line, frame);      // left
    DrawRectangle(bodyX + bodyW - line, bodyY + line, line, bodyH - 2 * line, frame); // right
    DrawRectangle(bodyX + bodyW, bodyY + (bodyH - nubH) / 2, nubW, nubH, frame);       // nub

    int inset = line + gap;
    int innerW = (int)roundf((bodyW - 2 * inset) * b.percent / 100.0f);
    if (b.percent > 0 && innerW < 2) innerW = 2;
    if (innerW > 0)
        DrawRectangle(bodyX + inset, bodyY + inset, innerW, bodyH - 2 * inset, fillCol);

    float textRight = bodyX - 8.0f;
    if (b.charging)
    {
        float cx = bodyX - 10.0f, cy = (float)bodyY + bodyH / 2.0f;
        DrawTriangle(Vector2{ cx + 2.0f, cy - 8 }, Vector2{ cx - 5, cy + 1 }, Vector2{ cx + 0.5f, cy + 1 }, fillCol);
        DrawTriangle(Vector2{ cx - 0.5f, cy - 1 }, Vector2{ cx - 2.0f, cy + 8 }, Vector2{ cx + 5, cy - 1 }, fillCol);
        textRight = cx - 9.0f;
    }
    if (!showPercent) return b.charging ? bodyX - 15 : bodyX;

    char text[8];
    snprintf(text, sizeof(text), "%d%%", b.percent);
    int textX = (int)textRight - UiMeasure(text, 17);
    UiTextMiddle(text, textX, centerY, 17, low ? fillCol : Fade(WHITE, 0.8f));
    return textX;
#else
    const float bodyW = 26.0f, bodyH = 13.0f, nubW = 2.5f, nubH = 5.0f, line = 1.5f, gap = 1.5f;
    float bodyX = right - nubW - bodyW;
    float bodyY = centerY - bodyH / 2.0f;
    bool  low = (b.percent <= 20 && !b.charging);
    // Charging used to be green, Color{ 90, 220, 120, 255 }; now it is white like the rest
    Color fillCol = low ? Color{ 235, 70, 70, 255 } : WHITE;
    Color frame = Fade(WHITE, 0.85f);

    DrawRectangleRoundedLinesEx(Rectangle{ bodyX, bodyY, bodyW, bodyH }, 0.35f, 8, line, frame);
    DrawRectangleRounded(Rectangle{ bodyX + bodyW + 0.5f, centerY - nubH / 2.0f, nubW, nubH }, 0.6f, 4, frame);

    float inset = line + gap;
    float innerW = (bodyW - 2.0f * inset) * b.percent / 100.0f;
    if (innerW >= 1.0f)
        DrawRectangleRounded(Rectangle{ bodyX + inset, bodyY + inset, innerW, bodyH - 2.0f * inset }, 0.3f, 4, fillCol);

    float textRight = bodyX - 7.0f;
    if (b.charging)
    {
        float cx = bodyX - 9.0f, cy = centerY;
        DrawTriangle(Vector2{ cx + 1.5f, cy - 7 }, Vector2{ cx - 4, cy + 1 }, Vector2{ cx + 0.5f, cy + 1 }, fillCol);
        DrawTriangle(Vector2{ cx - 0.5f, cy - 1 }, Vector2{ cx - 1.5f, cy + 7 }, Vector2{ cx + 4, cy - 1 }, fillCol);
        textRight = cx - 8.0f;
    }
    if (!showPercent) return (int)(b.charging ? bodyX - 13.0f : bodyX);

    char text[8];
    snprintf(text, sizeof(text), "%d%%", b.percent);
    int textX = (int)textRight - UiMeasure(text, 17);
    UiTextMiddle(text, textX, centerY, 17, low ? fillCol : Fade(WHITE, 0.8f));
    return textX;
#endif
}

// One info card: small label on top, big value, dim line under it
static void DrawInfoCard(Rectangle r, const char* label, const char* value, const char* sub)
{
    DrawRectangleRounded(r, 0.16f, 8, Fade(BLACK, 0.45f));
    DrawRectangleRoundedLinesEx(r, 0.16f, 8, 1.0f, Fade(WHITE, 0.14f));
    UiText(label, (int)r.x + 16, (int)r.y + 12, 15, Fade(WHITE, 0.65f));
    int valueSize = UiFitSize(value, 26, (int)r.width - 32, 16);
    UiText(value, (int)r.x + 16, (int)r.y + 32, valueSize, WHITE);
    UiText(sub, (int)r.x + 16, (int)r.y + 62, 14, Fade(WHITE, 0.55f));
}

// Small "play" triangle (pointing right) centered at c
static void DrawPlayIcon(Vector2 c, float s, Color col)
{
    DrawTriangle(Vector2{ c.x - s * 0.4f, c.y - s * 0.5f }, Vector2{ c.x - s * 0.4f, c.y + s * 0.5f },
        Vector2{ c.x + s * 0.5f, c.y }, col);
}

void DrawMenuScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);

    // Darker on the left and at the top, so the text and the cover row stay readable over the art
    DrawRectangleGradientH(0, 0, 820, SCREEN_H, Fade(BLACK, 0.6f), Fade(BLACK, 0.0f));
    DrawRectangleGradientV(0, 0, SCREEN_W, 320, Fade(BLACK, 0.45f), Fade(BLACK, 0.0f));

    // ----- Top bar --------------------------------------------------------

    // Category tabs: the active one is white, the others dimmed
    for (int t = 0; t < FILTER_COUNT; t++)
    {
        Rectangle tr = GetMenuTabRect(t);
        bool      active = (t == app.filter);
        if (active && TAB_BOLD) UiTextMiddleBold(kMenuTabs[t], (int)tr.x, TOPBAR_CY, 22, WHITE);
        else UiTextMiddle(kMenuTabs[t], (int)tr.x, TOPBAR_CY, 22, active ? WHITE : Fade(WHITE, 0.45f));
#if TAB_UNDERLINE
        if (active) DrawRectangle((int)tr.x, 78, (int)tr.width, 3, WHITE);
#endif
    }

    // Small "syncing" note while a store library is being downloaded (next to the tabs)
    if (LibraryAnySyncing(app))
    {
        Rectangle last = GetMenuTabRect(FILTER_COUNT - 1);
        UiTextMiddle("Syncing library...", (int)(last.x + last.width + 36), TOPBAR_CY, 14,
            Fade(WHITE, 0.5f + 0.3f * sinf((float)f.time * 4.0f)));
    }

    // Clock block width: the wider of the clock and the date, and at least a full time
    struct tm tmInfo = GetLocalTime();
    const char* clockText = FormatClock(&tmInfo, app.settings.use24h);
    int blockW = UiMeasure(clockText, 28);
    int fullW  = UiMeasure(app.settings.use24h ? "00:00" : "00:00 PM", 28);
    if (fullW > blockW) blockW = fullW;
    if (app.settings.showDate)
    {
        int dateW = UiMeasure(FormatDate(&tmInfo), 16);
        if (dateW > blockW) blockW = dateW;
    }

    // Clock far right (on the margin), the battery left of it, then the profile
    BatteryInfo battery = GetBattery(f.time);
    int clockRight = SCREEN_W - 60;
    int nameRight = clockRight - blockW - 36;
    if (battery.present)
        nameRight = DrawBattery(battery, clockRight - blockW - 26, TOPBAR_CY, !app.settings.hideBatteryPercent) - 36;

    int clockX = clockRight - UiMeasure(clockText, 28);
    UiTextMiddle(clockText, clockX, app.settings.showDate ? TOPBAR_CY - 11.0f : TOPBAR_CY, 28, WHITE);
    if (app.settings.showDate)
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
            DrawTextCentered("Games installed in Steam or Epic Games show up here. Press TAB to switch the list.",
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
                                          : "Connect Steam or Epic Games in Settings (S) to see your games here.",
                SCREEN_W / 2, 350, 20, Fade(WHITE, 0.6f));
        }
    }

    // ----- Cover row ------------------------------------------------------
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
    bool  rowFocused = (app.menuRow == 0);
    for (int slot = 0; slot < f.visibleCount; slot++)
    {
        float d = slot - app.scroll;
        if (d < -2.0f || d > 13.0f) continue;           // Off-screen

        const Game* g = &app.games[f.visible[slot]];
        Rectangle   r = HeroTileRect(slot, app.scroll);
        if (r.x > SCREEN_W || r.x + r.width < 0.0f) continue;
        float focus = fmaxf(0.0f, 1.0f - fabsf(d));
        float alpha = (d < -0.5f) ? 0.5f : 0.8f + 0.2f * focus;       // Games left of the selection are dimmed

        DrawRectangleRec(Rectangle{ r.x + 4, r.y + 8, r.width, r.height }, Fade(BLACK, 0.35f * alpha));
        if (g->coverState == COVER_READY) DrawCoverImage(g->cover, r, g->color, alpha);
        else
        {
            DrawRectangleGradientV((int)r.x, (int)r.y, (int)r.width, (int)r.height,
                Fade(ColorBrightness(g->color, 0.25f), alpha), Fade(ColorBrightness(g->color, -0.25f), alpha));
            char letter[2] = { g->title[0], '\0' };
            int  letterSize = (int)(r.width * 0.5f);
            UiText(letter, (int)(r.x + (r.width - UiMeasure(letter, letterSize)) / 2.0f),
                (int)(r.y + r.height * 0.3f), letterSize, Fade(WHITE, alpha));
        }

        // Store games that are not installed are a bit darker
        if (g->store >= 0 && !g->installed) DrawRectangleRec(r, Fade(BLACK, 0.3f * alpha));

        // Favorite star in the top-right corner
        if (g->favorite)
            DrawStarShape(Vector2{ r.x + r.width - 14, r.y + 14 }, 8.0f + 2.0f * focus, Color{ 255, 200, 40, 255 });

        // Selected tile: white frame (+ pulsing glow while the row has the focus)
        if (fabsf(d) < 0.5f)
        {
            if (rowFocused)
            {
                for (int ring = 1; ring <= 3; ring++)
                {
                    Rectangle glow = { r.x - ring * 3.0f, r.y - ring * 3.0f, r.width + ring * 6.0f, r.height + ring * 6.0f };
                    DrawRectangleLinesEx(glow, 2, Fade(WHITE, (0.24f - ring * 0.06f) * (0.5f + pulse * 0.5f)));
                }
                DrawRectangleLinesEx(r, 3, WHITE);
            }
            else DrawRectangleLinesEx(r, 2, Fade(WHITE, 0.5f));
        }
    }

    // Title of the selected game next to its tile, under the small covers
    if (f.visibleCount > 0)
    {
        const Game* g = &app.games[f.visible[app.selected]];
        float x = kRowX + kTileW * (1.0f + kTileZoom) + kTileGap;
        int   size = UiFitSize(g->title, 24, (int)(SCREEN_W - 60 - x), 16);
        UiTextMiddle(g->title, (int)x, kRowY + kTileH + 22.0f, size, Fade(WHITE, rowFocused ? 1.0f : 0.7f));
    }

    // ----- Selected game: title, info, buttons, cards -------------------------
    if (f.visibleCount > 0)
    {
        const Game* g = &app.games[f.visible[app.selected]];

        // Big title
        int titleSize = UiFitSize(g->title, 52, 760, 28);
        UiTextMiddle(g->title, (int)kRowX, kTitleY, titleSize, WHITE);

        // Info line (Steam: install state + last played), else the genre
        const char* info = g->description[0] ? g->description : g->genre;
        UiTextMiddle(info, (int)kRowX, kInfoY, 19, Fade(WHITE, 0.8f));

        // Buttons: Play and "..." (details)
        bool playable = !(g->store >= 0 && !g->installed);
        for (int b = 0; b < kButtons; b++)
        {
            Rectangle br = HeroButtonRect(b);
            bool      sel = (app.menuRow == 1 && app.menuButton == b);
            float     round = (b == 0) ? 0.3f : 1.0f;
            if (sel)
                DrawRectangleRounded(Rectangle{ br.x - 5, br.y - 5, br.width + 10, br.height + 10 }, round, 12,
                    Fade(WHITE, 0.15f + 0.15f * pulse));
            DrawRectangleRounded(br, round, 12, sel ? WHITE : Fade(WHITE, 0.16f));
            Color ink = sel ? Color{ 20, 20, 40, 255 } : WHITE;

            if (b == 0)
            {
                const char* label = playable ? "Play" : "Not installed";
                int textW = UiMeasure(label, 22);
                float iconW = playable ? 26.0f : 0.0f;
                float x = br.x + (br.width - textW - iconW) / 2.0f;
                if (playable) DrawPlayIcon(Vector2{ x + 7.0f, br.y + br.height / 2.0f }, 16.0f, ink);
                UiTextMiddle(label, (int)(x + iconW), br.y + br.height / 2.0f, 22, ink);
            }
            else
            {
                for (int i = -1; i <= 1; i++)
                    DrawCircleV(Vector2{ br.x + br.width / 2.0f + i * 9.0f, br.y + br.height / 2.0f }, 2.6f, ink);
            }
        }

        // Info cards
        const char* storeName = (g->store >= 0) ? GetStore(g->store)->Name() : "Demo game";
        DrawInfoCard(HeroCardRect(0), "Your time", FormatPlaytime(g->playSeconds), "Played on this profile");
        DrawInfoCard(HeroCardRect(1), "Status", g->installed || g->store < 0 ? "Installed" : "Not installed",
            TextFormat("Library: %s", storeName));
        DrawInfoCard(HeroCardRect(2), "Favorite", g->favorite ? "Yes" : "No", "F to change");
        DrawInfoCard(HeroCardRect(3), kMenuTabs[app.filter], TextFormat("%d / %d", app.selected + 1, f.visibleCount),
            "Games in this list");
        if (g->favorite)
        {
            Rectangle c = HeroCardRect(2);
            DrawStarShape(Vector2{ c.x + 16 + UiMeasure("Yes", 26) + 18.0f, c.y + 46 }, 10.0f, Color{ 255, 200, 40, 255 });
        }
    }

    // ----- Controls hint ----------------------------------------------------
    DrawBottomHints(app.menuRow == 0
        ? "[<][>] Select  [v] Buttons  [ENTER] Play  [F|button_y] Favorite  [TAB|rb] Filter  [P|view] Profile  [S|menu] Settings  [ESC|guide] Power"
        : "[<][>] Move  [^] Games  [ENTER] Select  [F|button_y] Favorite  [S|menu] Settings  [ESC|guide] Power");

    // ----- Power menu (dims everything above) + toast notification ------------
    DrawPowerMenu(app, f);
    DrawToast(app.toastText, app.toastTimer);
}

#endif // MENU_STYLE == 1
