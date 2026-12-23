#include "screens/screens.h"
#include "screens/details_pages.h"
#include "ui/layout.h"
#include "stores/library.h"
#include "stores/shots.h"
#include "audio/sound.h"
#include "util/timeutil.h"
#include "ui/ui.h"

#include <math.h>
#include <stdio.h>
#include <string>

namespace {

const int   kTextX = 520;                               // Left edge of the right side
const float kTextW = SCREEN_W - 60.0f - kTextX;         // Up to the right margin (700 px)
const float kTabsY = TOPBAR_CY - 4.0f;                  // Middle of the page tabs: level with "GAME DETAILS"

// Screenshots: a row of 4 above the buttons, the row shifts when the selection goes past its end
const int   kShotsShown = 4;
const float kShotGap = 12.0f, kShotY = 422.0f;     // The row ends level with the cover (515)
const float kShotW = (kTextW - (kShotsShown - 1) * kShotGap) / kShotsShown;     // 166 px
const float kShotH = 93.0f;                             // 16:9

// Rows from the bottom: the buttons, the screenshots (or the text of the other pages), the page tabs
enum { ROW_BUTTONS, ROW_CONTENT, ROW_TABS };
const char* const kPages[PAGE_COUNT] = { "Overview", "Requirements", "Reviews" };

int   gPage = PAGE_OVERVIEW;    // Shown page, the tabs are in the header row
int   gRow = ROW_BUTTONS;
float gTabLine[PAGE_COUNT] = { 0 };     // Line under the focused tab, fades like in the main menu
int   gShot = 0;                // Selected screenshot
int   gFirst = 0;               // First one shown in the row
bool  gViewer = false;          // The selected one over the whole screen
float gViewAnim = 0.0f;         // 0..1 opening of the viewer
float gShotFade[SHOTS_MAX] = { 0 };     // Fade in of a loaded picture
float gInfoAnim = 0.0f;         // 0..1 the lines from Steam (makers, reviews, tags) fade in
float gTextAnim = 0.0f;         // 0..1 the description fades in, once it is known which lines are above it
float gTextMove = 0.0f;         // 0..1 it is under those lines (slides only when they came very late)
float gWaited = 0.0f;           // Seconds since the details opened

// "80823" -> "80,823"
std::string Thousands(int n)
{
    std::string s = std::to_string(n);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, ",");
    return s;
}

Rectangle TabRect(int t)
{
    float x = (float)kTextX;
    for (int i = 0; i < t; i++) x += UiMeasure(kPages[i], 22) + 36.0f;
    return Rectangle{ x, kTabsY - 18.0f, (float)UiMeasure(kPages[t], 22), 36.0f };
}

void OpenPage(int page)
{
    if (page == gPage) return;
    gPage = page;
    if (gRow == ROW_CONTENT) gRow = ROW_BUTTONS;
    DetailsPageOpen(page);
    PlayUiSound(SND_TAB);
}

Rectangle ShotRect(int i) { return Rectangle{ kTextX + (i - gFirst) * (kShotW + kShotGap), kShotY, kShotW, kShotH }; }

void KeepShotVisible(void)
{
    if (gShot < gFirst) gFirst = gShot;
    if (gShot > gFirst + kShotsShown - 1) gFirst = gShot - kShotsShown + 1;
}

} // namespace

void UpdateDetailsScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    if (ShotsSelect(app.games[app.currentGame]))            // Another game: from the start
    {
        gRow = ROW_BUTTONS;
        gPage = PAGE_OVERVIEW;
        gShot = gFirst = 0;
        for (float& a : gTabLine) a = 0.0f;
        DetailsPagesReset();
        gViewer = false;
        gViewAnim = 0.0f;
        gInfoAnim = 0.0f;
        gTextAnim = gTextMove = gWaited = 0.0f;
        for (float& a : gShotFade) a = 0.0f;
    }
    const int shots = ShotsCount();
    for (int i = 0; i < shots; i++)
    {
        Texture2D tex;
        if (ShotThumb(i, tex)) gShotFade[i] = fminf(gShotFade[i] + f.dt * 4.0f, 1.0f);
    }
    gViewAnim += ((gViewer ? 1.0f : 0.0f) - gViewAnim) * (1.0f - expf(-f.dt * 16.0f));
    SteamInfo info;
    if (ShotsInfo(info)) gInfoAnim += (1.0f - gInfoAnim) * (1.0f - expf(-f.dt * 10.0f));
    gWaited += f.dt;
    const bool known = ShotsInfoKnown();
    if (known && gTextAnim <= 0.0f) gTextMove = 1.0f;       // Not visible yet: right in its place
    if (known) gTextMove += (1.0f - gTextMove) * (1.0f - expf(-f.dt * 10.0f));
    if (known || gWaited > 2.0f) gTextAnim += (1.0f - gTextAnim) * (1.0f - expf(-f.dt * 10.0f));    // Slow internet: no longer than 2 s

    bool left = NavLeft();              // Held arrows repeat
    bool right = NavRight();
    bool up = IsKeyPressed(KEY_UP) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP));
    bool down = IsKeyPressed(KEY_DOWN) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN));
    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));

    // ----- Screenshot over the whole screen: LEFT / RIGHT = the next one, ENTER / ESC / click closes it -----
    if (gViewer)
    {
        int oldShot = gShot;
        if (left && gShot > 0)          gShot--;
        if (right && gShot < shots - 1) gShot++;
        if (gShot != oldShot) PlayUiSound(SND_MOVE);
        KeepShotVisible();
        ShotWantFull(gShot);
        if (back || confirm || MouseClicked()) { gViewer = false; PlayUiSound(SND_BACK); }
        return;
    }

    // ----- Pages: TAB / SHIFT+TAB, RB / LB, a click or LEFT / RIGHT on the tabs (store games only) -----
    const bool tabs = app.games[app.currentGame].store >= 0;
    if (tabs)
    {
        bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        bool next = (IsKeyPressed(KEY_TAB) && !shift) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1));
        bool prev = (IsKeyPressed(KEY_TAB) && shift) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1));
        if (next)      OpenPage((gPage + 1) % PAGE_COUNT);
        else if (prev) OpenPage((gPage + PAGE_COUNT - 1) % PAGE_COUNT);
        for (int t = 0; t < PAGE_COUNT; t++)
            if (MouseClicked() && CheckCollisionPointRec(f.mouse, TabRect(t))) OpenPage(t);
    }
    DetailsPageUpdate(gPage, f.dt);

    // ----- Move the highlight: UP / DOWN between the rows, a long text scrolls first -----
    const bool overview = (gPage == PAGE_OVERVIEW);
    const bool content = overview ? shots > 0 : DetailsPageCanScroll();
    int oldButton = app.detailButton, oldRow = gRow, oldShot = gShot;
    if (gRow == ROW_CONTENT && !overview)
    {
        if (up && DetailsPageAtTop())            gRow = ROW_TABS;
        else if (down && DetailsPageAtBottom())  gRow = ROW_BUTTONS;
        else if (NavUp())                        DetailsPageScroll(-69.0f);
        else if (NavDown())                      DetailsPageScroll(69.0f);
    }
    else if (up && gRow != ROW_TABS)      gRow = (gRow == ROW_BUTTONS && content) ? ROW_CONTENT : tabs ? ROW_TABS : gRow;
    else if (down && gRow != ROW_BUTTONS) gRow = (gRow == ROW_TABS && content) ? ROW_CONTENT : ROW_BUTTONS;
    if (!overview) DetailsPageScroll(-MouseWheel() * 60.0f);

    if (gRow == ROW_TABS && oldRow == ROW_TABS)
    {
        if (left && gPage > 0)                    OpenPage(gPage - 1);
        else if (right && gPage < PAGE_COUNT - 1) OpenPage(gPage + 1);
    }
    else if (overview && gRow == ROW_CONTENT && oldRow == ROW_CONTENT)
    {
        if (left && gShot > 0)          gShot--;
        if (right && gShot < shots - 1) gShot++;
        KeepShotVisible();
    }
    else if (gRow == ROW_BUTTONS && oldRow == ROW_BUTTONS)
    {
        if (left && app.detailButton > 0)                   app.detailButton--;
        if (right && app.detailButton < DETAIL_BUTTONS - 1)  app.detailButton++;
    }

    // Mouse: moving over a button / screenshot highlights it, clicking presses it
    bool moved = (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f);
    for (int b = 0; b < DETAIL_BUTTONS; b++)
    {
        if (CheckCollisionPointRec(f.mouse, GetDetailButtonRect(b)))
        {
            if (moved) { app.detailButton = b; gRow = ROW_BUTTONS; }
            if (MouseClicked()) { app.detailButton = b; gRow = ROW_BUTTONS; confirm = true; }
        }
    }
    for (int i = gFirst; overview && i < shots && i < gFirst + kShotsShown; i++)
    {
        if (CheckCollisionPointRec(f.mouse, ShotRect(i)))
        {
            if (moved) { gShot = i; gRow = ROW_CONTENT; }
            if (MouseClicked()) { gShot = i; gRow = ROW_CONTENT; confirm = true; }
        }
    }
    if (app.detailButton != oldButton || gRow != oldRow || gShot != oldShot) PlayUiSound(SND_MOVE);

    // Go back to the menu
    if (back)
    {
        PlayUiSound(SND_BACK);
        ShotsClear();
        app.screen = SCREEN_MENU;
        app.fade = 1.0f;
    }
    else if (confirm && gRow == ROW_CONTENT && gPage == PAGE_OVERVIEW)
    {
        PlayUiSound(SND_SELECT);
        gViewer = true;
        ShotWantFull(gShot);
    }
    else if (confirm && gRow == ROW_BUTTONS)
    {
        Game* g = &app.games[app.currentGame];

        switch (app.detailButton)
        {
        case 0:     // PLAY
            if (g->store >= 0)
            {
                // Store game: the store's own client starts it (installing comes later)
                GameStore* store = GetStore(g->store);
                if (g->installed)
                {
                    PlayUiSound(SND_LAUNCH);
                    store->Launch(g->storeId);
                    snprintf(app.toastText, sizeof(app.toastText), "Starting %s in %s", g->title, store->Name());
                }
                else
                {
                    PlayUiSound(SND_SELECT);
                    store->Install(g->storeId);           // Opens the install in the store app
                    snprintf(app.toastText, sizeof(app.toastText), "Installing %s in %s", g->title, store->Name());
                }
                app.toastTimer = 2.5f;
            }
            else
            {
                // Demo game: fake loading screen
                PlayUiSound(SND_LAUNCH);
                app.loadProgress = 0.0f;
                app.screen = SCREEN_LOADING;
                app.fade = 1.0f;
            }
            break;

        case 1:     // Toggle favorite (the button label updates automatically)
            g->favorite = !g->favorite;
            PlayUiSound(SND_TOGGLE);
            AppSaveActive(app);
            break;

        case 2:     // Back to the menu
            PlayUiSound(SND_BACK);
            ShotsClear();
            app.screen = SCREEN_MENU;
            app.fade = 1.0f;
            break;
        }
    }
}

// Page 1: facts, description and screenshots under the title
static void DrawOverview(const Game& game, float pulse)
{
    const Game* g = &game;
    const int   textX = kTextX;

    // One line: store / genre badge, install state (store games), play time, rating (demo games)
    const float rowY = 202.0f;
    int genreW = UiMeasure(g->genre, 20) + 30;
    DrawRectangleRounded(Rectangle{ (float)textX, rowY - 17.0f, (float)genreW, 34 }, 0.5f, 8, Fade(WHITE, 0.2f));
    UiTextMiddle(g->genre, textX + 15, rowY, 20, WHITE);
    int infoX = textX + genreW + 20;
    char line[256];
    if (g->store >= 0) snprintf(line, sizeof(line), "%s  -  Play time: %s", g->description, FormatPlaytime(g->playSeconds));
    else               snprintf(line, sizeof(line), "Play time: %s", FormatPlaytime(g->playSeconds));
    int lineSize = UiFitSize(line, 19, SCREEN_W - 60 - infoX, 14);
    UiTextMiddle(line, infoX, rowY, lineSize, Fade(WHITE, 0.9f));
    if (g->rating > 0) DrawRating(g->rating, infoX + UiMeasure(line, lineSize) + 24.0f, rowY);

    SteamInfo info;
    ShotsInfo(info);
    float y = 236.0f;                   // Row of the next line, the description comes under them

    // Year, developer and publisher
    std::string made = info.year > 0 ? std::to_string(info.year) : "";
    auto add = [&made](const std::string& part) { made += (made.empty() ? "" : "  -  ") + part; };
    if (!info.developer.empty() && info.developer == info.publisher) add("Developer and publisher: " + info.developer);
    else
    {
        if (!info.developer.empty()) add("Developer: " + info.developer);
        if (!info.publisher.empty()) add("Publisher: " + info.publisher);
    }
    if (!made.empty())
    {
        UiTextMiddle(made.c_str(), textX, y, UiFitSize(made.c_str(), 19, (int)kTextW, 13), Fade(WHITE, 0.9f * gInfoAnim));
        y += 28.0f;
    }

    // What the players on Steam think: the verdict in the Steam colors, share of positive ones, how many
    if (info.count > 0)
    {
        Color verdict = info.percent >= 70 ? Color{ 102, 192, 244, 255 } : info.percent >= 40 ? Color{ 214, 184, 120, 255 } : Color{ 224, 110, 80, 255 };
        UiTextMiddle(info.label.c_str(), textX, y, 20, Fade(verdict, gInfoAnim));
        std::string rest = std::to_string(info.percent) + "% of " + Thousands(info.count) + " Steam reviews are positive";
        UiTextMiddle(rest.c_str(), textX + UiMeasure(info.label.c_str(), 20) + 14, y, 19, Fade(WHITE, 0.9f * gInfoAnim));
        y += 32.0f;
    }

    // Tags of the game on Steam, as many as fit in one row
    if (!info.tags.empty())
    {
        float x = (float)textX;
        for (const std::string& tag : info.tags)
        {
            float w = UiMeasure(tag.c_str(), 16) + 24.0f;
            if (x + w > textX + kTextW) break;
            DrawSoftRoundedRect(Rectangle{ x, y - 13.0f, w, 26.0f }, 8.0f, Fade(WHITE, 0.16f * gInfoAnim));
            UiTextMiddle(tag.c_str(), (int)x + 12, y, 16, Fade(WHITE, 0.85f * gInfoAnim));
            x += w + 8.0f;
        }
        y += 38.0f;
    }

    // Description: longer texts end after a whole sentence
    const char* summary = g->store >= 0 ? LibraryGameSummary(*g) : g->description;
    if (summary)
    {
        float top = roundf(242.0f + (fmaxf(y, 242.0f) - 242.0f) * gTextMove);     // Makes room for the lines above
        char lines[3][256];
        int  count = UiWrapSentences(summary, 20, (int)kTextW, lines, 3);
        for (int i = 0; i < count; i++) UiTextMiddle(lines[i], textX, top + i * 26.0f, 20, Fade(WHITE, 0.9f * gTextAnim));
    }

    // ----- Screenshots ------------------------------------------------------
    const int shots = ShotsCount();
    for (int i = gFirst; i < shots && i < gFirst + kShotsShown; i++)
    {
        Rectangle r = ShotRect(i);
        bool      sel = (gRow == ROW_CONTENT && i == gShot);
        if (sel)
            DrawRectangleRec(Rectangle{ r.x - 7, r.y - 7, r.width + 14, r.height + 14 }, Fade(WHITE, 0.15f + 0.15f * pulse));
        DrawRectangleRec(r, Fade(BLACK, 0.45f));
        Texture2D tex;
        if (ShotThumb(i, tex)) DrawCoverImage(tex, r, BLACK, gShotFade[i]);
        if (sel) DrawRectangleLinesEx(Rectangle{ r.x - 3, r.y - 3, r.width + 6, r.height + 6 }, 3, WHITE);
    }
    if (shots > kShotsShown)            // More than the row shows: which one is selected
    {
        char counter[16];
        snprintf(counter, sizeof(counter), "%d / %d", gShot + 1, shots);
        UiTextMiddle(counter, SCREEN_W - 60 - UiMeasure(counter, 15), kShotY + kShotH + 18.0f, 15, Fade(WHITE, gRow == ROW_CONTENT ? 0.8f : 0.5f));
    }
}

void DrawDetailsScreen(const App& app, const Frame& f)
{
    const Game* g = &app.games[app.currentGame];
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
    const int shots = ShotsCount();

    // Same themed background as the menu, slightly darkened
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    // Darker behind the text (like the left side of the main menu): fades in behind the cover, full where the text starts
    DrawRectangleGradientH(240, 0, kTextX - 240, SCREEN_H, Fade(BLACK, 0.0f), Fade(BLACK, DETAILS_SHADE));
    DrawRectangle(kTextX, 0, SCREEN_W - kTextX, SCREEN_H, Fade(BLACK, DETAILS_SHADE));

    // Header
    UiText("GAME DETAILS", 60, 40, 28, Fade(WHITE, 0.8f));
    if (g->store >= 0)
        for (int t = 0; t < PAGE_COUNT; t++)
        {
            Rectangle r = TabRect(t);
            UiTextMiddle(kPages[t], (int)r.x, kTabsY, 22, t == gPage ? WHITE : Fade(WHITE, 0.45f));
            gTabLine[t] += ((gRow == ROW_TABS && t == gPage ? 1.0f : 0.0f) - gTabLine[t]) * (1.0f - expf(-f.dt * 18.0f));
            if (gTabLine[t] < 0.01f) continue;
            float x = roundf(r.x + UiInkLeft(kPages[t], 22));
            DrawSoftRoundedRect(Rectangle{ x, roundf(kTabsY + UiCapHeight(22) / 2.0f + 12.0f), roundf(r.x + r.width) - x, 3.0f }, 1.5f,
                Fade(WHITE, (0.6f + 0.4f * pulse) * gTabLine[t]));
        }
#if TOPBAR_LINE
    DrawLine(60, 100, SCREEN_W - 60, 100, Fade(WHITE, 0.3f));   // Line under the top bar
#endif

    // ----- Cover (left side) ------------------------------------------------
    Rectangle cover = { 150, 125, 260, 390 };       // Portrait 2:3, like the store covers
    DrawRectangleRec(Rectangle{ cover.x + 6, cover.y + 6, cover.width, cover.height }, Fade(BLACK, 0.35f));     // Like the tiles in the main menu

    Texture2D portrait;
    if (LibraryPortraitCover(*g, portrait))  DrawCoverImage(portrait, cover, g->color, 1.0f);
    else if (g->coverState == COVER_READY)  DrawCoverImage(g->cover, cover, g->color, 1.0f);    // Wide art while the portrait loads
    else
    {
        DrawRectangleGradientV((int)cover.x, (int)cover.y, (int)cover.width, (int)cover.height,
            ColorBrightness(g->color, 0.25f), ColorBrightness(g->color, -0.25f));

        char letter[2] = { g->title[0], '\0' };
        int  letterSize = 180;
        int  letterWidth = UiMeasure(letter, letterSize);
        UiText(letter, (int)(cover.x + (cover.width - letterWidth) / 2.0f),
            (int)(cover.y + 100), letterSize, WHITE);
    }

    DrawRectangleLinesEx(cover, 3, Fade(WHITE, 0.8f));
    if (g->favorite)
        DrawStarShape(Vector2{ cover.x + cover.width - 28, cover.y + 28 }, 15.0f, Color{ 255, 200, 40, 255 });

    // ----- Info (right side) ------------------------------------------------
    const int textX = kTextX;
    int titleSize = UiFitSize(g->title, 56, (int)kTextW, 28);     // Long titles get smaller
    UiTextMiddle(g->title, textX, 150.0f, titleSize, WHITE);

    if (gPage == PAGE_OVERVIEW) DrawOverview(*g, pulse);
    else DrawDetailsPage(gPage, gRow == ROW_CONTENT);

    // ----- Buttons ----------------------------------------------------------
    const char* playLabel = (g->store >= 0 && !g->installed) ? "Install" : "Play Game";
    const char* labels[DETAIL_BUTTONS] = { playLabel, g->favorite ? "Remove Favorite" : "Add Favorite", "Back" };

    for (int b = 0; b < DETAIL_BUTTONS; b++)
    {
        Rectangle br = GetDetailButtonRect(b);
        bool      sel = (gRow == ROW_BUTTONS && b == app.detailButton);     // Not while a screenshot is selected

        // Pulsing glow behind the highlighted button
        if (sel)
            DrawRectangleRounded(Rectangle{ br.x - 6, br.y - 6, br.width + 12, br.height + 12 },
                0.3f, 8, Fade(WHITE, 0.15f + 0.15f * pulse));

        DrawRectangleRounded(br, 0.3f, 8, sel ? WHITE : Fade(WHITE, 0.12f));
        DrawTextCentered(labels[b], (int)(br.x + br.width / 2.0f), (int)(br.y + (br.height - 22) / 2.0f),
            22, sel ? Color{ 20, 20, 40, 255 } : WHITE);
    }

    if (gViewAnim < 0.99f || !gViewer)
    {
        const char* hints = gRow == ROW_TABS ? "[<][>] Page    [v] Down    [ESC] Back"
            : gRow == ROW_CONTENT && gPage == PAGE_OVERVIEW ? "[<][>] Move    [ENTER] Show    [v] Buttons    [ESC] Back"
            : gRow == ROW_CONTENT ? "[^][v] Scroll    [TAB] Page    [ESC] Back"
            : g->store >= 0 ? "[<][>] Move    [TAB] Page    [ENTER] Select    [ESC] Back"
            : "[<][>] Move    [ENTER] Select    [ESC] Back";
        DrawBottomHints(hints, 1.0f - gViewAnim);
    }

    // ----- The selected screenshot over the whole screen ----------------------
    if (gViewAnim > 0.01f)
    {
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, gViewAnim));
        Texture2D tex;
        if (ShotFull(gShot, tex) || ShotThumb(gShot, tex))          // The small one until the full one is there
        {
            float     scale = fminf((float)SCREEN_W / tex.width, (float)SCREEN_H / tex.height) * (0.94f + 0.06f * gViewAnim);
            Rectangle r = { (SCREEN_W - tex.width * scale) / 2.0f, (SCREEN_H - tex.height * scale) / 2.0f, tex.width * scale, tex.height * scale };
            DrawTexturePro(tex, Rectangle{ 0, 0, (float)tex.width, (float)tex.height }, r, Vector2{ 0, 0 }, 0.0f, Fade(WHITE, gViewAnim));
        }
        char counter[16];
        snprintf(counter, sizeof(counter), "%d / %d", gShot + 1, shots);
        int cw = UiMeasure(counter, 20);
        DrawRectangleRounded(Rectangle{ SCREEN_W - 60.0f - cw - 24.0f, 34.0f, cw + 24.0f, 34.0f }, 0.5f, 8, Fade(BLACK, 0.55f * gViewAnim));
        UiTextMiddle(counter, SCREEN_W - 60 - cw - 12, 51.0f, 20, Fade(WHITE, gViewAnim));
        DrawBottomHints("[<][>] Next picture    [ESC] Close", gViewAnim);
    }

    DrawToast(app.toastText, app.toastTimer);
}
