#include "screens/screens.h"
#include "ui/layout.h"
#include "audio/sound.h"
#include "core/storage.h"
#include "ui/ui.h"
#include "ui/avatars.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// Presses a key on the PIN pad (0..8 = digits 1..9, 9 = DEL, 10 = digit 0, 11 = BACK)
static void PressPinKey(App& app, int k)
{
    if (k == 11)        // BACK: leave the PIN screen
    {
        PlayUiSound(SND_BACK);
        app.pinLen = 0;
        app.pinText[0] = '\0';
        app.pinMessage[0] = '\0';
        app.screen = (app.pinMode == PIN_UNLOCK) ? SCREEN_PROFILES : (app.pinMode == PIN_RENAME ? SCREEN_RENAME : SCREEN_NEW_PINASK);
        app.fade = 1.0f;
        return;
    }

    PlayUiSound(SND_KEY);

    if (k == 9)         // DEL: remove the last digit
    {
        if (app.pinLen > 0) app.pinText[--app.pinLen] = '\0';
        return;
    }

    if (app.pinLen < PIN_LENGTH)
    {
        app.pinText[app.pinLen++] = (k == 10) ? '0' : (char)('1' + k);
        app.pinText[app.pinLen] = '\0';
        app.pinMessage[0] = '\0';
    }
}

void UpdatePinScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    // Move the highlight over the keypad (3 columns x 4 rows)
    bool left = NavLeft();              // Held arrows repeat
    bool right = NavRight();
    bool up = NavUp();
    bool down = NavDown();
    int  oldKey = app.pinKey;
    if (left && app.pinKey % 3 > 0)  app.pinKey--;
    if (right && app.pinKey % 3 < 2)  app.pinKey++;
    if (up && app.pinKey / 3 > 0)  app.pinKey -= 3;
    if (down && app.pinKey / 3 < 3)  app.pinKey += 3;

    bool press = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));

    // Mouse: hover highlights a key, click presses it
    for (int k = 0; k < 12; k++)
    {
        if (CheckCollisionPointRec(f.mouse, GetPinKeyRect(k)))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) app.pinKey = k;
            if (MouseClicked()) { app.pinKey = k; press = true; }
        }
    }
    if (app.pinKey != oldKey) PlayUiSound(SND_MOVE);

    if (press) PressPinKey(app, app.pinKey);

    // Direct typing on the keyboard
    int ch = GetCharPressed();
    while (ch > 0)
    {
        if (ch >= '0' && ch <= '9') PressPinKey(app, ch == '0' ? 10 : ch - '1');
        ch = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE)) PressPinKey(app, 9);

    // Cancel
    if (IsKeyPressed(KEY_ESCAPE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
        PressPinKey(app, 11);

    // All digits entered: do something with the PIN
    if (app.screen == SCREEN_PIN && app.pinLen == PIN_LENGTH)
    {
        if (app.pinMode == PIN_UNLOCK)              // Check the PIN of an existing profile
        {
            bool ok = (HashPin(app.profiles[app.pinTarget].name, app.pinText) == app.profiles[app.pinTarget].pinHash);
            app.pinLen = 0;
            app.pinText[0] = '\0';

            if (ok) AppLogin(app, app.pinTarget);
            else
            {
                app.pinShake = 1.0f;
                PlayUiSound(SND_ERROR);
                snprintf(app.pinMessage, sizeof(app.pinMessage), "Wrong PIN, try again");
            }
        }
        else if (app.pinMode == PIN_RENAME)         // Renaming: check the PIN against the old name, then rename
        {
            bool ok = (HashPin(app.profiles[app.pinTarget].name, app.pinText) == app.profiles[app.pinTarget].pinHash);
            if (ok) AppRenameActiveProfile(app, app.pinText);
            else
            {
                app.pinShake = 1.0f;
                PlayUiSound(SND_ERROR);
                snprintf(app.pinMessage, sizeof(app.pinMessage), "Wrong PIN, try again");
            }
            app.pinLen = 0;
            app.pinText[0] = '\0';
        }
        else if (app.pinMode == PIN_SET)            // New profile: remember the first PIN, ask again
        {
            snprintf(app.pinFirst, sizeof(app.pinFirst), "%s", app.pinText);
            app.pinLen = 0;
            app.pinText[0] = '\0';
            app.pinMessage[0] = '\0';
            app.pinMode = PIN_CONFIRM;
        }
        else                                        // New profile: both PINs must match
        {
            if (strcmp(app.pinText, app.pinFirst) == 0)
            {
                AppCreateProfile(app, app.pinText);
                app.pinLen = 0;
                app.pinText[0] = '\0';
            }
            else
            {
                app.pinLen = 0;
                app.pinText[0] = '\0';
                app.pinShake = 1.0f;
                PlayUiSound(SND_ERROR);
                app.pinMode = PIN_SET;
                snprintf(app.pinMessage, sizeof(app.pinMessage), "PINs do not match, start again");
            }
        }
    }
}

void DrawPinScreen(const App& app, const Frame& f)
{
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);

    // Who is the PIN for: an existing profile, or the profile being created
    bool        existing = (app.pinMode == PIN_UNLOCK || app.pinMode == PIN_RENAME);
    const char* pinName = existing ? app.profiles[app.pinTarget].name : app.input.text;
    Color       pinColor = existing ? app.profiles[app.pinTarget].color : PaletteColor(app.newColor);
    const char* pinStyle = existing ? app.profiles[app.pinTarget].avatarStyle : app.newStyle;
    const char* pinSeed = existing ? app.profiles[app.pinTarget].avatarSeed : app.newSeed;
    const char* pinTitle = (app.pinMode == PIN_UNLOCK) ? "Enter your PIN"
        : (app.pinMode == PIN_RENAME) ? TextFormat("Enter your PIN to rename to %s", app.input.text)
        : (app.pinMode == PIN_SET ? "Choose a 4-digit PIN" : "Repeat the PIN");

    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    // The whole group (avatar top 81 .. keypad bottom 639) is in the middle of the screen
    DrawAvatarEx(Vector2{ SCREEN_W / 2.0f, 121.0f }, 40.0f, pinColor, pinName, pinStyle, pinSeed);
    DrawTextCentered(pinName, SCREEN_W / 2, 171, 28, WHITE);
    DrawTextCentered(pinTitle, SCREEN_W / 2, 208, 20, Fade(WHITE, 0.7f));

    // PIN dots (they shake after a wrong PIN)
    float shakeX = sinf((float)f.time * 50.0f) * 12.0f * app.pinShake;
    for (int i = 0; i < PIN_LENGTH; i++)
    {
        Vector2 dot = { SCREEN_W / 2.0f + (i - (PIN_LENGTH - 1) / 2.0f) * 40.0f + shakeX, 258.0f };
        if (i < app.pinLen) DrawSmoothDot(dot, 10.0f, WHITE);
        else                DrawSoftCircleOutline(dot, 10.0f, Fade(WHITE, 0.6f));
    }
    if (app.pinMessage[0] != '\0')
        DrawTextCentered(app.pinMessage, SCREEN_W / 2, 278, 18, Color{ 255, 120, 120, 255 });

    // Keypad
    const char* keyLabels[12] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "DEL", "0", "BACK" };
    for (int k = 0; k < 12; k++)
    {
        Rectangle kr = GetPinKeyRect(k);
        bool      sel = (k == app.pinKey);
        int       size = (k == 9 || k == 11) ? 20 : 30;

        // Like the keys of the on-screen keyboard: the lighter key (KEY_WHITE) and its ring fade out / in in place
        static float focusAnim[12] = { 0 };
        const float  focus = ButtonFocus(focusAnim[k], sel, f.dt), radius = 0.15f * kr.height;
        if (BUTTON_FOCUS_RING && KEY_WHITE) DrawFocusRing(kr, radius, focus);
        else if (sel && !BUTTON_FOCUS_RING)
            DrawRectangleRounded(Rectangle{ kr.x - 5, kr.y - 5, kr.width + 10, kr.height + 10 },
                0.3f, 8, Fade(WHITE, 0.15f + 0.15f * pulse));

        DrawSoftRoundedRect(kr, radius, Fade(WHITE, 0.12f + (KEY_WHITE ? 0.88f : 0.1f) * focus));
        if (BUTTON_FOCUS_RING && !KEY_WHITE) DrawFocusEdge(kr, radius, focus);
        DrawTextCentered(keyLabels[k], (int)(kr.x + kr.width / 2.0f), (int)(kr.y + (kr.height - size) / 2.0f),
            size, ButtonInk(KEY_WHITE ? focus : 0.0f));
    }

    DrawBottomHints("[0-9] Type    [ARROWS] Move    [ENTER] Press key    [ESC] Back");
}
