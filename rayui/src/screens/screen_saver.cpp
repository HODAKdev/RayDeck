// Screen saver / OLED protection: after the idle time chosen in the settings the picture
// fades to black with only the background particles (or the light under water) slowly moving, so nothing static
// stays lit on the screen. Any key, gamepad button, stick or mouse move wakes it up;
// that input is only used to wake up, it does not also press something on the screen.

#include "screens/screens.h"
#include "stores/library/library.h"
#include "ui/draw/ui.h"

#include <math.h>

const int kScreenSaverMinutes[SCREEN_SAVER_OPTIONS] = { 0, 1, 2, 5, 10, 15, 30 };

namespace {

float gIdle = 0.0f;     // Seconds without any input
bool  gOn = false;      // Saver is shown
float gAlpha = 0.0f;    // 0..1 fade of the black screen

// Is anything pressed or moved: a key, the mouse or the gamepad?
bool AnyInput(const Frame& f)
{
    for (int key = KEY_SPACE; key <= KEY_KB_MENU; key++)
        if (IsKeyDown(key)) return true;
    if (IsGamepadAvailable(0))
    {
        for (int b = GAMEPAD_BUTTON_LEFT_FACE_UP; b <= GAMEPAD_BUTTON_RIGHT_THUMB; b++)
            if (IsGamepadButtonDown(0, b)) return true;
        for (int axis = 0; axis < 4; axis++)
            if (fabsf(GetGamepadAxisMovement(0, axis)) > 0.3f) return true;
    }
    if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) return true;
    if (MouseClicked()) return true;
    return false;
}

} // namespace

// Counts the time without any input and starts the saver after the chosen minutes. true = it is shown and the
// screen gets no input.
bool UpdateScreenSaver(App& app, const Frame& f)
{
    int  minutes = kScreenSaverMinutes[app.settings.screenSaver < SCREEN_SAVER_OPTIONS ? app.settings.screenSaver : 0];
    bool allowed = minutes > 0 && app.screen != SCREEN_PLAYING && app.screen != SCREEN_LOADING;
    bool input = AnyInput(f);

    if (input) gIdle = 0.0f;
    else       gIdle += f.dt;

    bool wasOn = gOn;
    if (gOn && input)                                       gOn = false;    // Wake up
    else if (!gOn && allowed && gIdle >= minutes * 60.0f)   gOn = true;
    if (!allowed) gOn = false;

    // Slow fade in (2 s), quick fade out
    if (gOn) gAlpha = fminf(gAlpha + f.dt * 0.5f, 1.0f);
    else     gAlpha = fmaxf(gAlpha - f.dt * 4.0f, 0.0f);

    // While it is shown, and in the frame that wakes it up, the screen gets no input
    return gOn || wasOn;
}

// Draws the saver over everything: black with the particles, or with the moving light when they are off.
void DrawScreenSaver(const App& app, const Frame& f)
{
    if (gAlpha <= 0.0f) return;
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, gAlpha));
    // With the particles off it shows the moving light, so the screen is not just black
    if (app.settings.particleStyle == PARTICLES_OFF) DrawScreenSaverLight(app, f, gAlpha);
    else                                             DrawParticles(app.particles, f.time, app.settings.particleStyle, gAlpha);
}
