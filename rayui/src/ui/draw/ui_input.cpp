// Input of ui.h: mouse and held arrows
#include "ui/draw/ui.h"

#include <math.h>

// ------------------------------------------------------------------------------------
// Mouse (switched off with DISABLE_MOUSE in config.h)
// ------------------------------------------------------------------------------------
bool MouseClicked(void)
{
#if DISABLE_MOUSE
    return false;
#else
    return IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
#endif
}

// Movement of the mouse wheel, 0 when the mouse is turned off in config.h.
float MouseWheel(void)
{
#if DISABLE_MOUSE
    return 0.0f;
#else
    return GetMouseWheelMove();
#endif
}

// ------------------------------------------------------------------------------------
// Held arrows repeat (moving through a long game list without pressing every time)
// ------------------------------------------------------------------------------------
static bool gNavRepeatOn = true;
// Does a held arrow keep moving?
void SetNavRepeatEnabled(bool on) { gNavRepeatOn = on; }

// Is it time for the next step of a held arrow? The first one is at once, then after NAV_REPEAT_DELAY, then
// faster.
static bool NavRepeat(bool pressed, bool down, bool blocked, float& heldTime, float& nextRepeat)
{
    if (pressed) { heldTime = 0.0f; nextRepeat = NAV_REPEAT_DELAY; return true; }
    // Not held, or the opposite arrow was pressed later and is held too: no repeat. Starts again
    // (after the delay) once the other arrow is released.
    if (!down || blocked) { heldTime = 0.0f; nextRepeat = NAV_REPEAT_DELAY; return false; }
    if (!gNavRepeatOn) return false;          // Settings: one step per press only

    heldTime += GetFrameTime();
    if (heldTime < nextRepeat) return false;
    // Faster after 2 s of holding
    nextRepeat += (heldTime > NAV_REPEAT_DELAY + 2.0f) ? NAV_REPEAT_RATE * 0.5f : NAV_REPEAT_RATE;
    return true;
}

// One arrow (keyboard key or d-pad button): pressed this frame / held
static bool ArrowPressed(int key, int button) { return IsKeyPressed(key) || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, button)); }
// Is the arrow held, on the keyboard or the gamepad?
static bool ArrowDown(int key, int button)    { return IsKeyDown(key) || (IsGamepadAvailable(0) && IsGamepadButtonDown(0, button)); }

// Both arrows of an axis held (left + right, up + down): only the one pressed last repeats,
// so the selection does not jump back and forth. "last" = -1 / +1, the arrow pressed last.
static int gLastH = 0, gLastV = 0;

// One of two opposite arrows. When both are held, the one pressed later wins.
static bool NavAxis(int dir, int key, int button, int otherKey, int otherButton, int& last, float& held, float& next)
{
    bool pressed = ArrowPressed(key, button);
    bool otherPressed = ArrowPressed(otherKey, otherButton);
    if (pressed && !otherPressed) last = dir;
    else if (otherPressed && !pressed) last = -dir;
    bool blocked = ArrowDown(otherKey, otherButton) && last == -dir;
    return NavRepeat(pressed, ArrowDown(key, button), blocked, held, next);
}

// LEFT was pressed or is repeating. Ask only once per frame, a second call would lose steps.
bool NavLeft(void)
{
    static float held = 0.0f, next = 0.0f;
    return NavAxis(-1, KEY_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT, KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, gLastH, held, next);
}

// The same for RIGHT.
bool NavRight(void)
{
    static float held = 0.0f, next = 0.0f;
    return NavAxis(1, KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, KEY_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT, gLastH, held, next);
}

// The same for UP.
bool NavUp(void)
{
    static float held = 0.0f, next = 0.0f;
    return NavAxis(-1, KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP, KEY_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN, gLastV, held, next);
}

// The same for DOWN.
bool NavDown(void)
{
    static float held = 0.0f, next = 0.0f;
    return NavAxis(1, KEY_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN, KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP, gLastV, held, next);
}
