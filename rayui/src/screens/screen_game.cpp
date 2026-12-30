#include "screens/screens.h"
#include "ui/draw/ui.h"
#include "ui/language.h"

#include <math.h>

// ------------------------------------------------------------------------------------
// SCREEN_LOADING
// ------------------------------------------------------------------------------------
void UpdateLoadingScreen(App& app, const Frame& f)
{
    // Fake loading with a slightly uneven speed
    app.loadProgress += f.dt * (0.35f + 0.25f * fabsf(sinf((float)f.time * 3.0f)));

    if (app.loadProgress >= 1.0f)
    {
        app.loadProgress = 1.0f;
        app.sessionTime = 0.0f;
        app.screen = SCREEN_PLAYING;
        app.fade = 1.0f;
    }

    // Cancel loading and go back to the details screen
    if (IsKeyPressed(KEY_ESCAPE) ||
        (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
    {
        app.screen = SCREEN_DETAILS;
        app.fade = 1.0f;
    }
}

// Draws the pretended loading of a demo game: ring, title and progress bar.
void DrawLoadingScreen(const App& app, const Frame& f)
{
    const Game* g = &app.games[app.currentGame];

    // Background based on the game's color
    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H,
        ColorBrightness(g->color, -0.3f), ColorBrightness(g->color, -0.85f));

    // Spinning ring
    float angle = (float)f.time * 360.0f;
    DrawRing(Vector2{ SCREEN_W / 2.0f, 200 }, 30, 40, angle, angle + 110, 32, WHITE);

    // Game title and subtitle
    DrawTextCentered(g->title, SCREEN_W / 2, 280, 64, WHITE);
    DrawTextCentered(g->genre, SCREEN_W / 2, 355, 24, Fade(WHITE, 0.6f));

    // Progress bar
    const int barW = 500, barH = 14;
    const int barX = SCREEN_W / 2 - barW / 2, barY = 440;
    DrawRectangle(barX, barY, barW, barH, Fade(BLACK, 0.4f));
    DrawRectangle(barX, barY, (int)(barW * app.loadProgress), barH, WHITE);
    DrawRectangleLines(barX, barY, barW, barH, Fade(WHITE, 0.6f));
    DrawTextCentered(TextFormat(Tr("Loading... %d%%"), (int)(app.loadProgress * 100)),
        SCREEN_W / 2, barY + 28, 20, Fade(WHITE, 0.8f));

    DrawTextCentered(Tr("Press ESC to cancel"), SCREEN_W / 2, SCREEN_H - 50, 18, Fade(WHITE, 0.5f));
}

// ------------------------------------------------------------------------------------
// SCREEN_PLAYING
// ------------------------------------------------------------------------------------
void UpdatePlayingScreen(App& app, const Frame& f)
{
    // Track play time while the "game" is running
    app.sessionTime += f.dt;
    app.games[app.currentGame].playSeconds += f.dt;

    // Return to the menu and save the new play time
    if (IsKeyPressed(KEY_ESCAPE) ||
        (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
    {
        AppSaveActive(app);
        app.screen = SCREEN_MENU;
        app.fade = 1.0f;
    }
}

// Draws the pretended game of the demo games, real games run in their own window.
void DrawPlayingScreen(const App& app, const Frame& f)
{
    const Game* g = &app.games[app.currentGame];

    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H,
        ColorBrightness(g->color, -0.1f), ColorBrightness(g->color, -0.7f));

    // Simple animated demo: soft circles floating around
    for (int i = 0; i < 6; i++)
    {
        float x = SCREEN_W / 2.0f + cosf((float)f.time * 0.7f + i) * 380.0f;
        float y = SCREEN_H / 2.0f + sinf((float)f.time * 0.9f + i * 1.3f) * 180.0f;
        DrawCircle((int)x, (int)y, 40.0f + i * 10.0f, Fade(WHITE, 0.08f));
    }

    UiText(g->title, 60, 40, 40, WHITE);
    DrawTextCentered(Tr("Game is running (demo)"), SCREEN_W / 2, 320, 36, WHITE);

    int minutes = (int)app.sessionTime / 60;
    int seconds = (int)app.sessionTime % 60;
    DrawTextCentered(TextFormat(Tr("Session time: %02d:%02d"), minutes, seconds),
        SCREEN_W / 2, 375, 24, Fade(WHITE, 0.8f));

    DrawTextCentered(Tr("Press ESC to return to the menu"), SCREEN_W / 2, SCREEN_H - 50, 18, Fade(WHITE, 0.5f));
}
