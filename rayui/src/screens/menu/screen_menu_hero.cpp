// Console-style main menu (MENU_STYLE 1): a row of small covers under the top bar, the art of
// the selected game fills the screen, and below it the title, a Play button and info cards.
// Started as a copy of screen_menu.cpp (the classic menu, MENU_STYLE 0), which is kept as it was.

#include "screens/screens.h"
#include "core/storage.h"
#include "ui/layout.h"
#include "stores/library/library.h"
#include "platform/platform.h"
#include "audio/sound.h"
#include "util/timeutil.h"
#include "ui/widgets/toast.h"
#include "ui/draw/ui.h"
#include "ui/language.h"
#include "ui/draw/menu_icons.h"
#include "ui/widgets/avatars.h"
#include "ui/widgets/topbar.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#if MENU_STYLE == 1

// Names of the menu tabs (order = GameFilter)
static const char* kMenuTabs[MENU_TAB_COUNT] = { "All Games", "Favorites", "Installed", "Search" };

// The search behind them: only a magnifying glass, with the searched text while the found games are shown
static float kSearchIcon = 24.0f;           // Grid of the icon: its strokes (19.5 / 24 of it) are as high as the icons on the right, set every frame
const float kSearchGap  = 20.0f;            // Icon - text: room for the focus circle and its ring
static char gSearch[SEARCH_MAX_LEN + 1] = "";

// Cover row: small portrait tiles (2:3 like the store covers), the selected one is bigger and
// always sits on the left margin; the row slides left as the selection moves right
const float kRowX     = 60.0f;      // Left edge of the selected tile
const float kRowY     = HERO_TILES_TOP;     // Top of the small tiles (below the name of a focused top bar icon)
// Moved down to the place of the info cards when they are hidden (settings: Info cards), see SetTileShape
static float kTitleY  = 408.0f;     // Middle of the game title
static float kInfoY   = 456.0f;     // Middle of the info line
static float kButtonY = 486.0f;     // Top of the Play / "..." buttons
// Tile size: portrait 2:3 (92x138) or wide 16:9 (196x110, settings: Game tiles); set every frame
static float kTileW   = 92.0f;
static float kTileH   = 138.0f;
// Sizes of the tiles and the places that depend on them, by the setting Game tiles. Runs before every update
// and drawing.
static void  SetTileShape(const App& app)
{
    snprintf(gSearch, sizeof(gSearch), "%s", app.search);       // For the width of its tab
    kSearchIcon = TopBarIconHeight(app) * 24.0f / 19.5f;
    kTileW = app.settings.wideTiles ? 196.0f : 92.0f;
    kTileH = app.settings.wideTiles ? 110.0f : 138.0f;
    // No info cards: the buttons start level with the circles of the control center (486 + 114 = CENTER_ICON_TOP)
    float down = app.settings.hideInfoCards ? 114.0f : 0.0f;
    kTitleY = 408.0f + down;
    kInfoY = 456.0f + down;
    kButtonY = 486.0f + down;
}
const float kTileZoom = 0.3f;       // Selected tile: 30 % bigger
const float kTileGap  = 14.0f;

// Under the art: title, info line, buttons and cards
const float kButtonH  = CENTER_ICON_SIZE;     // As high as the circles of the control center, which open in the same place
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
    for (int t = 0; t < tab; t++) x += UiMeasure(Tr(kMenuTabs[t]), 22) + 36.0f;
    if (tab == FILTER_SEARCH) return Rectangle{ x, 40.0f, kSearchIcon + (gSearch[0] ? kSearchGap + UiMeasure(gSearch, 22) : 0.0f), 42.0f };
    return Rectangle{ x, 40.0f, (float)UiMeasure(Tr(kMenuTabs[tab]), 22), 42.0f };
}

// Left and right edge of what is drawn there: the letters, or the strokes of the icon
static void GetMenuTabInk(int tab, float* left, float* right)
{
    Rectangle r = GetMenuTabRect(tab);
    const bool icon = tab == FILTER_SEARCH;
    *left = r.x + (icon ? kSearchIcon * 2.5f / 24.0f : UiInkLeft(Tr(kMenuTabs[tab]), 22));
    *right = r.x + r.width - (icon && !gSearch[0] ? kSearchIcon * 2.0f / 24.0f : 0.0f);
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

// Place of the buttons under the title: 0 = the wide Play / Install, 1 = the round "...".
static Rectangle HeroButtonRect(int b)
{
    if (b == 0) return Rectangle{ kRowX, kButtonY, kPlayW, kButtonH };
    return Rectangle{ kRowX + kPlayW + 16.0f, kButtonY, kButtonH, kButtonH };      // Round "..." button
}

// Place of the info card number "c".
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
            ShowToast(app, MI_GAMEPAD, 2.5f, Tr("Starting %s in %s"), g->title, store->Name());
        }
        else
        {
            PlayUiSound(SND_SELECT);
            store->Install(g->storeId);           // Opens the install in the store app
            ShowToast(app, MI_BAG, 2.5f, Tr("Installing %s in %s"), g->title, store->Name());
        }
    }
    else
    {
        PlayUiSound(SND_LAUNCH);
        app.loadProgress = 0.0f;
        app.screen = SCREEN_LOADING;
        app.fade = 1.0f;
    }
}

// Shows another tab's list (All Games / Favorites / Installed), back where it was last time
static void SwitchFilter(App& app, int newFilter)
{
    if (newFilter == app.filter) return;
    if (app.filter == FILTER_SEARCH) app.search[0] = '\0';      // Another tab ends the search
    app.filterSelected[app.filter] = app.selected;     // Remembered for when this tab comes back
    app.filter = newFilter;
    app.selected = app.filterSelected[newFilter];      // Kept in the list by main.cpp if it got shorter
    app.scroll = (float)app.selected;                  // Jumps there, no long slide
    app.menuRow = 0;
    PlayUiSound(SND_TAB);
}

// Focus box of a category tab: its visible letters + 9 px on each side (like the clock), as tall
// as the top bar highlights, centered on the row
static Rectangle TabFocusRect(int t)
{
    float inkL, inkR;
    GetMenuTabInk(t, &inkL, &inkR);
    float x0 = roundf(inkL - 9.0f), x1 = roundf(inkR + 9.0f), top = roundf(TOPBAR_CY - 18.0f);
    return Rectangle{ x0, top, x1 - x0, 36.0f };
}

// Input of the main menu: tabs, row of games, buttons, "..." menu and the windows that can be open over it.
void UpdateMenuScreen(App& app, const Frame& f)
{
    SetTileShape(app);
    bool gamepad = IsGamepadAvailable(0);

    // Power menu / quick panel: fade in / out; while one is open it gets all the input
    app.powerAnim += ((app.powerOpen ? 1.0f : 0.0f) - app.powerAnim) * (1.0f - expf(-f.dt * 14.0f));
    if (!ControlCenterOn(app)) app.quickAnim += ((app.quickOpen ? 1.0f : 0.0f) - app.quickAnim) * (1.0f - expf(-f.dt * 14.0f));
    if (app.powerOpen)
    {
        UpdatePowerMenu(app, f);
        return;
    }
    static int  lastStatus = -1, lastTab = 0, lastTabFilter = -1, lastProfile = -1;
    static bool quickByEsc = false;         // The window of the avatar was opened with ESC / Guide: closing it goes back there
    if (app.quickOpen)
    {
        UpdateQuickPanel(app, f);
        if (!app.quickOpen && quickByEsc) app.statusFocus = -1;
        if (app.activeProfile < 0) lastProfile = -1;        // Switch profile: the next login starts at the shown tab
        return;
    }
    quickByEsc = false;
    app.searchAnim += ((app.searchOpen ? 1.0f : 0.0f) - app.searchAnim) * (1.0f - expf(-f.dt * 14.0f));
    if (app.searchOpen)
    {
        UpdateSearch(app, f);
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

    // UP from the covers goes back to where the top row was left: this top bar item (-1 = the tabs), or this
    // tab, also when it was only focused. Another profile, or a list changed meanwhile (TAB): the shown tab
    if (lastProfile != app.activeProfile) { lastProfile = app.activeProfile; lastStatus = -1; lastTabFilter = -1; }
    if (app.tabFocus < 0 && app.statusFocus < 0 && app.menuRow == 0 && up && lastStatus >= 0 && StatusItemShown(lastStatus))
    {
        app.statusFocus = lastStatus;
        PlayUiSound(SND_MOVE);
        return;
    }

    // ----- Category tabs: UP from the covers focuses the shown one; LEFT / RIGHT move along the
    // top row (past the last tab to the profile), ENTER / click shows that list, DOWN / ESC back -----
    {
        int  oldTab = app.tabFocus;
        bool moved = (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f);
        int  hoverTab = -1;
        for (int t = 0; t < MENU_TAB_COUNT; t++)
            if (CheckCollisionPointRec(f.mouse, TabFocusRect(t))) hoverTab = t;
        bool toStatus = false;                              // RIGHT from the last tab
        if (hoverTab >= 0 && (moved || MouseClicked())) { app.tabFocus = hoverTab; app.statusFocus = -1; }
        else if (app.tabFocus >= 0 && StatusItemAt(f.mouse) >= 0 && moved) app.tabFocus = -1;   // The mouse on a top bar item
        else if (app.tabFocus >= 0 && MouseClicked()) app.tabFocus = -1;            // A click somewhere else
        else if (app.tabFocus < 0 && app.statusFocus < 0 && app.menuRow == 0 && up)
            app.tabFocus = (lastTabFilter == app.filter) ? lastTab : app.filter;
        else if (app.tabFocus >= 0)
        {
            if (left && app.tabFocus > 0) app.tabFocus--;
            else if (right && app.tabFocus < MENU_TAB_COUNT - 1) app.tabFocus++;
            else if (right)                                     // On to the top bar items
                for (int i = 0; i < STATUS_COUNT; i++) if (StatusItemShown(i)) { app.statusFocus = i; app.tabFocus = -1; toStatus = true; break; }
            if (down) app.tabFocus = -1;
        }
        if (app.tabFocus != oldTab && app.tabFocus >= 0) PlayUiSound(SND_MOVE);

        if (app.tabFocus >= 0)
        {
            lastStatus = -1;
            lastTab = app.tabFocus;
            bool open = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) || (hoverTab >= 0 && MouseClicked());
            bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
                (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
            if (open && app.tabFocus == FILTER_SEARCH) OpenSearch(app);
            else if (open) SwitchFilter(app, app.tabFocus);
            else if (back) { app.tabFocus = -1; PlayUiSound(SND_BACK); }
            lastTabFilter = app.filter;
            return;
        }
        if (toStatus) { PlayUiSound(SND_MOVE); return; }    // On the profile now: the same RIGHT must not move it again
        if (oldTab >= 0 && app.statusFocus < 0 && StatusItemAt(f.mouse) < 0) return;   // Just came down from the tabs: this DOWN / click is used up
    }

    // ----- Top bar items (profile, sound, Wi-Fi, battery): RIGHT from the last tab -----
    // ENTER / click opens the quick panel of the item, DOWN / ESC goes back to the covers
    {
        int  oldFocus = app.statusFocus;
        bool moved = (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f);
        if (app.statusFocus >= 0 && !StatusItemShown(app.statusFocus))   // Battery gone: the item left of it
        {
            int i = app.statusFocus - 1;
            while (i >= 0 && !StatusItemShown(i)) i--;
            app.statusFocus = i;
        }
        int hover = StatusItemAt(f.mouse);
        if (hover >= 0 && (moved || MouseClicked())) app.statusFocus = hover;
        else if (app.statusFocus >= 0 && MouseClicked()) app.statusFocus = -1;        // A click somewhere else
        else if (app.statusFocus >= 0)
        {
            int first = 0;
            while (first < STATUS_COUNT && !StatusItemShown(first)) first++;
            if (left && app.statusFocus == first) { app.statusFocus = -1; app.tabFocus = MENU_TAB_COUNT - 1; PlayUiSound(SND_MOVE); return; }   // Back to the tabs
            if (left)
                for (int i = app.statusFocus - 1; i >= 0; i--) if (StatusItemShown(i)) { app.statusFocus = i; break; }
            if (right)
                for (int i = app.statusFocus + 1; i < STATUS_COUNT; i++) if (StatusItemShown(i)) { app.statusFocus = i; break; }
            if (down) app.statusFocus = -1;
        }
        if (app.statusFocus != oldFocus) PlayUiSound(SND_MOVE);

        if (app.statusFocus >= 0)
        {
            lastStatus = app.statusFocus;
            bool open = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) || (hover >= 0 && MouseClicked());
            bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
                (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
            if (open && app.statusFocus == STATUS_PROFILE && !POWER_IN_PROFILE)     // The avatar: switch profile (like P)
            {
                app.statusFocus = -1;
                lastProfile = -1;                   // The next login starts at the shown tab
                PlayUiSound(SND_LOGOUT);
                AppLogout(app);
            }
            else if (open) OpenQuickPanel(app, app.statusFocus);
            else if (back) { app.statusFocus = -1; PlayUiSound(SND_BACK); }
            return;
        }
        if (oldFocus >= 0) return;          // Just came down from the top bar: this DOWN / click is used up
    }

    static int buttonGame = -1;         // Game whose button was focused last
    if (app.menuRow == 0)
    {
        if (down && f.visibleCount > 0)
        {
            // Back to the button focused last ("..." too), another game starts at Play / Install
            int game = f.visible[app.selected];
            if (game != buttonGame) app.menuButton = 0;
            buttonGame = game;
            app.menuRow = 1;
            PlayUiSound(SND_MOVE);
        }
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

    // Open the settings: gamepad Start (keyboard: the menu of the profile in the control center)
    bool openSettings = gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT);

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
    const int tab = app.filter == FILTER_SEARCH ? app.searchFrom : app.filter;       // From the search: next to the tab before it
    if (IsKeyPressed(KEY_TAB))
    {
        bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        newFilter = (tab + (shift ? FILTER_COUNT - 1 : 1)) % FILTER_COUNT;
    }
    if (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) newFilter = (tab + 1) % FILTER_COUNT;
    if (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1))  newFilter = (tab + FILTER_COUNT - 1) % FILTER_COUNT;
    if (MouseClicked())
    {
        for (int t = 0; t < FILTER_COUNT; t++)
            if (CheckCollisionPointRec(f.mouse, GetMenuTabRect(t))) newFilter = t;
    }
    SwitchFilter(app, newFilter);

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
    // "..." button: the details screen of the game (favorite, back)
    else if (confirm && app.menuRow == 1 && app.menuButton == 1 && f.visibleCount > 0)
    {
        PlayUiSound(SND_PAGE);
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
    // Found games: ESC / B on the buttons goes up, on the covers it ends the search
    else if (app.filter == FILTER_SEARCH && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))))
    {
        if (app.menuRow == 1) app.menuRow = 0;
        else EndSearch(app);
        PlayUiSound(SND_BACK);
    }
    // Power menu: ESC or the gamepad Guide button (B / BACKSPACE on the buttons goes up first)
    else if (app.menuRow == 1 && (IsKeyPressed(KEY_BACKSPACE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))))
    {
        app.menuRow = 0;
        PlayUiSound(SND_BACK);
    }
    else if (IsKeyPressed(KEY_ESCAPE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE)))
    {
        if (ControlCenterOn(app)) OpenControlCenter(app);
        else if (POWER_IN_PROFILE)          // The window of the avatar
        {
            app.statusFocus = STATUS_PROFILE;
            quickByEsc = true;
            OpenQuickPanel(app, STATUS_PROFILE);
        }
        else OpenPowerMenu(app);
    }
}

// One info card: small label on top, big value, dim line under it
static void DrawInfoCard(Rectangle r, const char* label, const char* value, const char* sub, float alpha)
{
    DrawRectangleRounded(r, 0.16f, 8, Fade(BLACK, 0.45f * alpha));
    DrawRectangleRoundedLinesEx(r, 0.16f, 8, 1.0f, Fade(WHITE, 0.14f * alpha));
    UiText(label, (int)r.x + 16, (int)r.y + 12, 15, Fade(UiTextInk(), 0.65f * alpha));
    int valueSize = UiFitSize(value, 26, (int)r.width - 32, 16);
    UiText(value, (int)r.x + 16, (int)r.y + 32, valueSize, Fade(UiTextInk(), alpha));
    UiText(sub, (int)r.x + 16, (int)r.y + 62, UiFitSize(sub, 14, (int)r.width - 28, 10), Fade(UiTextInk(), 0.55f * alpha));
}

// Draws the main menu from the back to the front: art of the game, tabs, tiles, title, buttons and open menus.
void DrawMenuScreen(const App& app, const Frame& f)
{
    SetTileShape(app);
    DrawGameBackground(app, f);

    // Darker on the left and at the top, so the text and the cover row stay readable over the art
    DrawRectangleGradientH(0, 0, 820, SCREEN_H, Fade(BLACK, 0.6f), Fade(BLACK, 0.0f));
    DrawRectangleGradientV(0, 0, SCREEN_W, 320, Fade(BLACK, 0.45f), Fade(BLACK, 0.0f));
    // The keyboard of the search has the shadow of the control center, but under the tabs and covers: the typed text and the found games stay bright
    if (!app.settings.noKeysShade && app.searchAnim > 0.002f) DrawCenterShade(app, app.searchAnim * app.searchAnim * (3.0f - 2.0f * app.searchAnim));

    // ----- Top bar --------------------------------------------------------

    // Focused tab (TAB_FOCUS_STYLE 1): the line under its letters fades out on the tab that is left
    // and fades in under the new one, in place (each tab has its own fade)
    if (TAB_FOCUS_STYLE == 1)
    {
        static float lineA[FILTER_COUNT] = { 0 };
        float k = 1.0f - expf(-f.dt * 18.0f);
        float y = roundf(TOPBAR_CY + UiCapHeight(22) / 2.0f + 12.0f);     // 12 px below the letters
        float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
        for (int t = 0; t < FILTER_COUNT; t++)          // Not the search: it has the circle of the top bar icons
        {
            lineA[t] += ((t == app.tabFocus ? 1.0f : 0.0f) - lineA[t]) * k;
            if (lineA[t] < 0.01f) continue;
            float l, r;
            GetMenuTabInk(t, &l, &r);
            DrawTabLine(roundf(l), roundf(r), y, GetTabLineThick(app.settings), Fade(app.settings.whiteTabLine ? WHITE : FocusRingTint(), (0.6f + 0.4f * pulse) * lineA[t]));
        }
    }

    // Category tabs: the active one is white, the others dimmed
    for (int t = 0; t < MENU_TAB_COUNT; t++)
    {
        Rectangle tr = GetMenuTabRect(t);
        bool      active = app.searchOpen ? t == FILTER_SEARCH : t == app.filter;
        bool      focused = (t == app.tabFocus);              // UP from the covers: the top bar focus look
        Color     col = active ? UiTextInk() : Fade(UiTextInk(), 0.45f);
        if (t == FILTER_SEARCH)
        {
            static float anim = 0.0f;
            // The middle of the letters as they are drawn (UiTextMiddle rounds them to whole pixels), so the icon is level with them
            const float mid = roundf(TOPBAR_CY - UiCapMiddle(22)) + UiCapMiddle(22);
            DrawTopBarButton(MI_SEARCH, Vector2{ roundf(tr.x + kSearchIcon / 2.0f), mid }, Tr(kMenuTabs[t]), focused, anim, &app, col, kSearchIcon);
            const int textX = (int)(tr.x + kSearchIcon + kSearchGap);
            if (gSearch[0]) UiTextMiddle(gSearch, textX, TOPBAR_CY, 22, col);
            if (app.searchOpen)
            {
                if (!gSearch[0]) UiTextMiddle(Tr("Name of the game"), textX + 6, TOPBAR_CY, 22, Fade(UiTextInk(), 0.35f));
                if (((int)(f.time * 2.0)) % 2 == 0)             // Cursor
                    DrawRectangleRec(Rectangle{ (float)textX + (gSearch[0] ? UiMeasure(gSearch, 22) + 4 : 0), roundf(mid - 12.0f), 2.0f, 24.0f }, UiTextInk());
            }
            continue;
        }
        if (focused && TAB_FOCUS_STYLE == 0)
        {
            DrawTopBarFocusBox(TabFocusRect(t));
            col = ButtonInk(1.0f);
        }
        else if (focused) col = UiTextInk();                        // TAB_FOCUS_STYLE 1: the line is drawn above (fading)
        if (active && TAB_BOLD) UiTextMiddleBold(Tr(kMenuTabs[t]), (int)tr.x, TOPBAR_CY, 22, col);
        else UiTextMiddle(Tr(kMenuTabs[t]), (int)tr.x, TOPBAR_CY, 22, col);
#if TAB_UNDERLINE
        if (active) DrawRectangle((int)tr.x, 78, (int)tr.width, 3, WHITE);
#endif
    }

    // Small "syncing" note while a store library is being downloaded (next to the tabs)
    if (SYNC_NOTE == 2 || (SYNC_NOTE == 1 && LibraryAnySyncing(app)))
    {
        Rectangle last = GetMenuTabRect(MENU_TAB_COUNT - 1);
        UiTextMiddle(Tr("Syncing library..."), (int)(last.x + last.width + 36), TOPBAR_CY, 14,
            Fade(UiTextInk(), 0.5f + 0.3f * sinf((float)f.time * 4.0f)));
    }

    // ----- Empty state ----------------------------------------------------
    if (f.visibleCount == 0)
    {
        if (app.filter == FILTER_SEARCH)
        {
            const Rectangle tile = HeroTileRect(0, 0.0f);       // In the place of the selected game, in its middle
            UiTextMiddle(Tr("No game found"), (int)tile.x, tile.y + tile.height / 2.0f, 28, Fade(UiTextInk(), 0.7f));
        }
        else if (app.filter == FILTER_FAVORITES)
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

    // ----- Cover row ------------------------------------------------------
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
    bool  rowFocused = (app.menuRow == 0 && app.statusFocus < 0 && app.tabFocus < 0 && !app.centerOpen);
    static float ringAnim = 0.0f;                       // The ring fades when the row gets / loses the focus
    ringAnim += ((rowFocused ? 1.0f : 0.0f) - ringAnim) * (1.0f - expf(-f.dt * 18.0f));
    for (int slot = 0; slot < f.visibleCount; slot++)
    {
        float d = slot - app.scroll;
        if (d < -2.0f || d > 13.0f) continue;           // Off-screen

        const Game* g = &app.games[f.visible[slot]];
        Rectangle   r = HeroTileRect(slot, app.scroll);
        if (r.x > SCREEN_W || r.x + r.width < 0.0f) continue;
        float focus = fmaxf(0.0f, 1.0f - fabsf(d));
        float alpha = (d < -0.5f) ? 0.5f : 0.8f + 0.2f * focus;       // Games left of the selection are dimmed

        // Shadow: the same offset right and down. It fades where the focus ring is, only a thin strip would stick out of it
        float ring = TILE_FOCUS_RING ? ringAnim * fmaxf(0.0f, 1.0f - 2.0f * fabsf(d)) : 0.0f;
        if (TILE_SHADOW)
            DrawSoftRoundedRect(Rectangle{ r.x + 6, r.y + 6, r.width, r.height }, TILE_RADIUS, Fade(BLACK, 0.35f * alpha * (1.0f - ring)));
        // Black under the art: "alpha" only makes the tile darker, the background does not shine through
        if (TILE_OPAQUE) DrawSoftRoundedGradient(r, TILE_RADIUS, BLACK, BLACK);
        // No cover (yet): a quiet dark tile, with the title when it has to be downloaded or does not exist;
        // the loaded cover fades in over it
        const bool ready = g->coverState == COVER_READY;
        if (!ready || g->coverFade < 1.0f)
        {
            const bool loading = ready || g->coverState == COVER_ON_DISK || g->coverState == COVER_DECODING;
            DrawCoverPlaceholder(r, TILE_RADIUS, loading ? NULL : g->title, 15, alpha);
        }
        if (ready) DrawCoverImage(g->cover, r, g->color, alpha * g->coverFade, TILE_RADIUS);

        // Store games that are not installed are a bit darker
        if (g->store >= 0 && !g->installed) DrawSoftRoundedGradient(r, TILE_RADIUS, Fade(BLACK, 0.3f * alpha), Fade(BLACK, 0.3f * alpha));

        // Favorite star in the top-right corner: its top point and its right point the same
        // distance from the tile edges (the right points reach 0.951 of the radius)
        if (g->favorite)
        {
            float starR = 8.0f + 2.0f * focus, margin = 8.0f + 2.0f * focus;
            DrawStarShape(Vector2{ r.x + r.width - margin - starR * 0.951f, r.y + margin + starR }, starR, Color{ 255, 200, 40, 255 });
        }

        // Selected tile: the focus ring of the buttons, only while the row has the focus (the tile is bigger anyway)
        if (fabsf(d) < 0.5f)
        {
            if (TILE_FOCUS_RING)
            {
                DrawFocusRing(r, TILE_RADIUS, ring, (!TILE_FOCUS_COLOR || app.settings.whiteTileRing) ? WHITE : g->hasAccent ? g->accentFocus : BLANK);     // Fades while the row slides
            }
            else if (rowFocused)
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

    // Title of the selected game next to its tile, under the small covers. A bit below the middle of the space there (14.5), it looked stuck to the covers
    if (f.visibleCount > 0)
    {
        const Game* g = &app.games[f.visible[app.selected]];
        float x = kRowX + kTileW * (1.0f + kTileZoom) + kTileGap;
        int   size = UiFitSize(g->title, 24, (int)(SCREEN_W - 60 - x), 16);
        UiTextMiddle(UiCutText(g->title, size, (int)(SCREEN_W - 60 - x)).c_str(), (int)x, kRowY + kTileH + 18.0f, size, Fade(UiTextInk(), rowFocused ? 1.0f : 0.7f));
    }

    // ----- Selected game: title, info, buttons, cards -------------------------
    // They fade out while the control center or the keyboard of the search is open: these are in the same place
    const float over = fmaxf(app.centerAnim, app.searchAnim);
    const float show = 1.0f - over * over * (3.0f - 2.0f * over);
    if (f.visibleCount > 0 && show > 0.002f)
    {
        const Game* g = &app.games[f.visible[app.selected]];

        // Big title
        int titleSize = UiFitSize(g->title, 52, 760, 28);
        // Description from the store, wrapped to the width of the info cards (up to 3 lines, the
        // title moves up for the extra ones). Too long: whole sentences only, as many as fit.
        // Until it is there (or when the store has none): the install state + last played.
        const char* summary = LibraryGameSummary(*g);
        const std::string state = g->store >= 0 ? LibraryGameState(*g) : g->description;
        const char* info = summary ? summary : !state.empty() ? state.c_str() : g->genre;
        const int   maxW = (int)(4 * kCardW + 3 * kCardGap), kMaxLines = 3;
        const float lineH = 26.0f;

        char lines[kMaxLines][256];
        int  count = UiWrapSentences(info, 19, maxW, lines, kMaxLines);
        float lift = (count > 1 ? count - 1 : 0) * lineH;  // The last line stays where the one line was
        UiTextMiddle(UiCutText(g->title, titleSize, SCREEN_W - 60 - (int)kRowX).c_str(), (int)kRowX, kTitleY - lift, titleSize, Fade(UiTextInk(), show));
        for (int i = 0; i < count; i++)
            UiTextMiddle(lines[i], (int)kRowX, kInfoY - lift + i * lineH, 19, Fade(UiTextInkSmall(), 0.8f * show));

        // Buttons: Play and "..." (details)
        bool playable = !(g->store >= 0 && !g->installed);
        BlurScreen(GetBlur(app.settings));     // For the buttons
        for (int b = 0; b < kButtons; b++)
        {
            Rectangle br = HeroButtonRect(b);
            bool      sel = (app.menuRow == 1 && app.menuButton == b && !app.centerOpen);
            // Corner radius 8 or fully round (BUTTON_PILL; the "..." button always)
            float     radius = (b == 0 && !BUTTON_PILL) ? 8.0f : br.height / 2.0f;
            static float focusAnim[kButtons] = { 0 };
            float     focus = ButtonFocus(focusAnim[b], sel, f.dt);
            DrawBlur(br, radius, show);
            DrawButtonShape(br, radius, focus, show);
            Color     ink = Fade(ButtonFillInk(focus), show);

            if (b == 0)
            {
                // HERO_PLAY_ICON 1: a soft "play" triangle (14 x 16) + 10 px before "Play"; 0: only the text
                // "Play Game". The visible letters (and the triangle) are centered as one group on whole pixels.
                const char* label = Tr(!playable ? "Install" : HERO_PLAY_ICON ? "Play" : "Play Game");
                const float triW = 14.0f, triH = 16.0f, gap = 10.0f;
                const int size = UiFitSize(label, BUTTON_TEXT, (int)br.width - 64, 14);
                float inkL = UiInkLeft(label, size), inkW = UiMeasure(label, size) - inkL;
                float lead = (playable && HERO_PLAY_ICON) ? triW + gap : 0.0f;
                float x = roundf(br.x + (br.width - lead - inkW) / 2.0f), midY = br.y + br.height / 2.0f;
                if (lead > 0.0f) DrawPlayTriangle(Rectangle{ x, roundf(midY - triH / 2.0f), triW, triH }, ink);
                UiTextMiddle(label, (int)roundf(x + lead - inkL), midY, size, ink);
            }
            else
            {
                for (int i = -1; i <= 1; i++)
                    DrawSmoothDot(Vector2{ br.x + br.width / 2.0f + i * 9.0f, br.y + br.height / 2.0f }, 2.6f, ink);
            }
        }

        // Info cards (hidden in the settings: the title and buttons sit lower instead)
        const char* storeName = (g->store >= 0) ? GetStore(g->store)->Name() : Tr("Demo game");
        if (!app.settings.hideInfoCards)
        {
            DrawInfoCard(HeroCardRect(0), Tr("Your time"), FormatPlaytime(g->playSeconds), Tr("Played on this profile"), show);
            DrawInfoCard(HeroCardRect(1), Tr("Status"), g->installed || g->store < 0 ? Tr("Installed") : Tr("Not installed"),
                TextFormat(Tr("Library: %s"), storeName), show);
            DrawInfoCard(HeroCardRect(2), Tr("Favorite"), g->favorite ? Tr("Yes") : Tr("No"), Tr("F to change"), show);
            DrawInfoCard(HeroCardRect(3), Tr(kMenuTabs[app.filter]), TextFormat("%d / %d", app.selected + 1, f.visibleCount),
                Tr("Games in this list"), show);
            if (g->favorite)
            {
                Rectangle c = HeroCardRect(2);
                DrawStarShape(Vector2{ c.x + 16 + UiMeasure(Tr("Yes"), 26) + 18.0f, c.y + 46 }, 10.0f, Fade(Color{ 255, 200, 40, 255 }, show));
            }
        }
    }

    // ----- Controls hint ----------------------------------------------------
    if (app.searchOpen)
        DrawBottomHints(app.searchKeys.pad ? "[ARROWS] Move    [ENTER] Press key    [BACKSPACE|button_x] Delete    [TAB|rb] Complete    [ESC] End search"
                                      : "[Type] Text    [ENTER] OK    [BACKSPACE|button_x] Delete    [TAB|rb] Complete    [ESC] End search");
    else if (app.tabFocus == FILTER_SEARCH)
        DrawBottomHints("[<][>] Select    [ENTER] Search    [ESC] Back", 1.0f - app.quickAnim);
    else if (app.tabFocus >= 0)
        DrawBottomHints("[<][>] Select    [ENTER] Show    [ESC] Back", 1.0f - app.quickAnim);
    else if (app.statusFocus >= 0)
        DrawBottomHints(app.statusFocus == STATUS_PROFILE && !POWER_IN_PROFILE ? "[<][>] Select    [ENTER] Switch profile    [ESC] Back"
                                                          : "[<][>] Select    [ENTER] Open    [ESC] Back", 1.0f - app.quickAnim);
    else if (app.filter == FILTER_SEARCH)
        DrawBottomHints(app.menuRow == 0 ? "[<][>] Select    [v] Buttons    [ENTER] Play    [F|button_y] Favorite    [ESC] End search"
                                         : "[<][>] Move    [^] Games    [ENTER] Select    [F|button_y] Favorite    [ESC] Back", 1.0f - app.quickAnim);
    else
    {
        const bool center = ControlCenterOn(app);
        DrawBottomHints(app.menuRow == 0
            ? center ? "[<][>] Select  [v] Buttons  [ENTER] Play  [F|button_y] Favorite  [TAB|rb] Filter  [|view] Profile  [|menu] Settings  [ESC|guide] Control center"
                     : "[<][>] Select  [v] Buttons  [ENTER] Play  [F|button_y] Favorite  [TAB|rb] Filter  [|view] Profile  [|menu] Settings  [ESC|guide] Power"
            : center ? "[<][>] Move  [^] Games  [ENTER] Select  [F|button_y] Favorite  [|menu] Settings  [ESC|guide] Control center"
                     : "[<][>] Move  [^] Games  [ENTER] Select  [F|button_y] Favorite  [|menu] Settings  [ESC|guide] Power", 1.0f - app.quickAnim);
    }

    // ----- Quick panel (under the top bar icon), power menu (dims everything above), toast -----
    // Before it the avatar, sound, Wi-Fi, battery and clock on the right (ui/widgets/topbar.cpp, the same as on the profile
    // select; UP from the covers focuses them): over the dimmed menu, so they stay bright
    DrawSearch(app, f);
    if (!ControlCenterOn(app)) DrawQuickPanelDim(app);
    BeginUiFade(ToastClockAlpha());         // A notification is in its place
    DrawTopBarStatus(app, f, app.statusFocus, &app.profiles[app.activeProfile]);
    EndUiFade();
    if (!ControlCenterOn(app)) DrawQuickPanel(app, f);      // The control center draws it itself
    DrawPowerMenu(app, f);
}

#endif // MENU_STYLE == 1
