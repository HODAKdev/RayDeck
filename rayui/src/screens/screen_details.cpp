#include "screens/screens.h"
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

// Screenshots: a row of 4 above the buttons, the row shifts when the selection goes past its end
const int   kShotsShown = 4;
const float kShotGap = 12.0f, kShotY = 422.0f;     // The row ends level with the cover (515)
const float kShotW = (kTextW - (kShotsShown - 1) * kShotGap) / kShotsShown;     // 166 px
const float kShotH = 93.0f;                             // 16:9

int   gRow = 0;                 // 0 = the buttons, 1 = the screenshots
int   gShot = 0;                // Selected screenshot
int   gFirst = 0;               // First one shown in the row
bool  gViewer = false;          // The selected one over the whole screen
float gViewAnim = 0.0f;         // 0..1 opening of the viewer
float gShotFade[SHOTS_MAX] = { 0 };     // Fade in of a loaded picture
float gInfoAnim = 0.0f;         // 0..1 the review line and tags fade in, the description moves down for them

// "80823" -> "80,823"
std::string Thousands(int n)
{
    std::string s = std::to_string(n);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, ",");
    return s;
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
        gRow = gShot = gFirst = 0;
        gViewer = false;
        gViewAnim = 0.0f;
        gInfoAnim = 0.0f;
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

    // ----- Move the highlight: UP to the screenshots (if there are any), DOWN to the buttons -----
    int oldButton = app.detailButton, oldRow = gRow, oldShot = gShot;
    if (up && shots > 0) gRow = 1;
    if (down)            gRow = 0;
    if (gRow == 1 && oldRow == 1)
    {
        if (left && gShot > 0)          gShot--;
        if (right && gShot < shots - 1) gShot++;
        KeepShotVisible();
    }
    else if (gRow == 0 && oldRow == 0)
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
            if (moved) { app.detailButton = b; gRow = 0; }
            if (MouseClicked()) { app.detailButton = b; gRow = 0; confirm = true; }
        }
    }
    for (int i = gFirst; i < shots && i < gFirst + kShotsShown; i++)
    {
        if (CheckCollisionPointRec(f.mouse, ShotRect(i)))
        {
            if (moved) { gShot = i; gRow = 1; }
            if (MouseClicked()) { gShot = i; gRow = 1; confirm = true; }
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
    else if (confirm && gRow == 1)
    {
        PlayUiSound(SND_SELECT);
        gViewer = true;
        ShotWantFull(gShot);
    }
    else if (confirm)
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

void DrawDetailsScreen(const App& app, const Frame& f)
{
    const Game* g = &app.games[app.currentGame];
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);

    // Same themed background as the menu, slightly darkened
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    // Header
    UiText("GAME DETAILS", 60, 40, 28, Fade(WHITE, 0.8f));
#if TOPBAR_LINE
    DrawLine(60, 100, SCREEN_W - 60, 100, Fade(WHITE, 0.3f));   // Line under the top bar
#endif

    // ----- Cover (left side) ------------------------------------------------
    Rectangle cover = { 150, 125, 260, 390 };       // Portrait 2:3, like the store covers
    DrawRectangleRec(Rectangle{ cover.x + 10, cover.y + 16, cover.width, cover.height }, Fade(BLACK, 0.4f));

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
    UiTextMiddle(line, infoX, rowY, lineSize, Fade(WHITE, 0.8f));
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
        UiTextMiddle(made.c_str(), textX, y, UiFitSize(made.c_str(), 19, (int)kTextW, 13), Fade(WHITE, 0.8f * gInfoAnim));
        y += 28.0f;
    }

    // What the players on Steam think: the verdict in the Steam colors, share of positive ones, how many
    if (info.count > 0)
    {
        Color verdict = info.percent >= 70 ? Color{ 102, 192, 244, 255 } : info.percent >= 40 ? Color{ 214, 184, 120, 255 } : Color{ 224, 110, 80, 255 };
        UiTextMiddle(info.label.c_str(), textX, y, 20, Fade(verdict, gInfoAnim));
        std::string rest = std::to_string(info.percent) + "% of " + Thousands(info.count) + " Steam reviews are positive";
        UiTextMiddle(rest.c_str(), textX + UiMeasure(info.label.c_str(), 20) + 14, y, 19, Fade(WHITE, 0.8f * gInfoAnim));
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
        float top = roundf(242.0f + (fmaxf(y, 242.0f) - 242.0f) * gInfoAnim);     // Makes room for the lines above
        char lines[3][256];
        int  count = UiWrapSentences(summary, 20, (int)kTextW, lines, 3);
        for (int i = 0; i < count; i++) UiTextMiddle(lines[i], textX, top + i * 26.0f, 20, Fade(WHITE, 0.9f));
    }

    // ----- Screenshots ------------------------------------------------------
    const int shots = ShotsCount();
    for (int i = gFirst; i < shots && i < gFirst + kShotsShown; i++)
    {
        Rectangle r = ShotRect(i);
        bool      sel = (gRow == 1 && i == gShot);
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
        UiTextMiddle(counter, SCREEN_W - 60 - UiMeasure(counter, 15), kShotY + kShotH + 18.0f, 15, Fade(WHITE, gRow == 1 ? 0.8f : 0.5f));
    }

    // ----- Buttons ----------------------------------------------------------
    const char* playLabel = (g->store >= 0 && !g->installed) ? "Install" : "Play Game";
    const char* labels[DETAIL_BUTTONS] = { playLabel, g->favorite ? "Remove Favorite" : "Add Favorite", "Back" };

    for (int b = 0; b < DETAIL_BUTTONS; b++)
    {
        Rectangle br = GetDetailButtonRect(b);
        bool      sel = (gRow == 0 && b == app.detailButton);     // Not while a screenshot is selected

        // Pulsing glow behind the highlighted button
        if (sel)
            DrawRectangleRounded(Rectangle{ br.x - 6, br.y - 6, br.width + 12, br.height + 12 },
                0.3f, 8, Fade(WHITE, 0.15f + 0.15f * pulse));

        DrawRectangleRounded(br, 0.3f, 8, sel ? WHITE : Fade(WHITE, 0.12f));
        DrawTextCentered(labels[b], (int)(br.x + br.width / 2.0f), (int)(br.y + (br.height - 22) / 2.0f),
            22, sel ? Color{ 20, 20, 40, 255 } : WHITE);
    }

    if (gViewAnim < 0.99f || !gViewer)
        DrawBottomHints(gRow == 1 ? "[<][>] Move    [ENTER] Show    [v] Buttons    [ESC] Back"
            : shots > 0 ? "[<][>] Move    [^] Screenshots    [ENTER] Select    [ESC] Back"
            : "[<][>] Move    [ENTER] Select    [ESC] Back", 1.0f - gViewAnim);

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
