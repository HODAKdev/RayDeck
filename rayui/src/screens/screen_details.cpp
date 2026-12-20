#include "screens/screens.h"
#include "ui/layout.h"
#include "stores/library.h"
#include "audio/sound.h"
#include "util/timeutil.h"
#include "ui/ui.h"

#include <math.h>
#include <stdio.h>

void UpdateDetailsScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    // Move the highlight between the buttons
    bool left = IsKeyPressed(KEY_LEFT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    bool right = IsKeyPressed(KEY_RIGHT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
    int  oldButton = app.detailButton;
    if (left && app.detailButton > 0)                   app.detailButton--;
    if (right && app.detailButton < DETAIL_BUTTONS - 1)  app.detailButton++;

    // Press the highlighted button
    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));

    // Mouse: moving over a button highlights it, clicking presses it
    for (int b = 0; b < DETAIL_BUTTONS; b++)
    {
        if (CheckCollisionPointRec(f.mouse, GetDetailButtonRect(b)))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) app.detailButton = b;
            if (MouseClicked()) { app.detailButton = b; confirm = true; }
        }
    }
    if (app.detailButton != oldButton) PlayUiSound(SND_MOVE);

    // Go back to the menu
    bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
    if (back)
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_MENU;
        app.fade = 1.0f;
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
    const int textX = 520;
    int titleSize = UiFitSize(g->title, 56, SCREEN_W - 60 - textX, 28);     // Long titles get smaller
    UiText(g->title, textX, 160 + (56 - titleSize) / 2, titleSize, WHITE);

    // Genre badge
    int genreW = UiMeasure(g->genre, 20) + 30;
    DrawRectangleRounded(Rectangle{ (float)textX, 235, (float)genreW, 34 }, 0.5f, 8, Fade(WHITE, 0.2f));
    UiText(g->genre, textX + 15, 242, 20, WHITE);

    // Description, play time and rating
    UiText(g->description, textX, 295, 24, Fade(WHITE, 0.9f));
    UiText(TextFormat("Play time: %s", FormatPlaytime(g->playSeconds)), textX, 360, 22, Fade(WHITE, 0.8f));
    if (g->rating > 0)
    {
        UiText("Rating:", textX, 400, 22, Fade(WHITE, 0.8f));
        DrawRating(g->rating, textX + UiMeasure("Rating:", 22) + 12.0f, 411.0f);
    }

    // ----- Buttons ----------------------------------------------------------
    const char* playLabel = (g->store >= 0 && !g->installed) ? "INSTALL" : "PLAY";
    const char* labels[DETAIL_BUTTONS] = { playLabel, g->favorite ? "Remove Favorite" : "Add Favorite", "Back" };

    for (int b = 0; b < DETAIL_BUTTONS; b++)
    {
        Rectangle br = GetDetailButtonRect(b);
        bool      sel = (b == app.detailButton);

        // Pulsing glow behind the highlighted button
        if (sel)
            DrawRectangleRounded(Rectangle{ br.x - 6, br.y - 6, br.width + 12, br.height + 12 },
                0.3f, 8, Fade(WHITE, 0.15f + 0.15f * pulse));

        DrawRectangleRounded(br, 0.3f, 8, sel ? WHITE : Fade(WHITE, 0.12f));
        DrawTextCentered(labels[b], (int)(br.x + br.width / 2.0f), (int)(br.y + (br.height - 22) / 2.0f),
            22, sel ? Color{ 20, 20, 40, 255 } : WHITE);
    }

    DrawBottomHints("[<][>] Move    [ENTER] Select    [ESC] Back");

    DrawToast(app.toastText, app.toastTimer);
}
