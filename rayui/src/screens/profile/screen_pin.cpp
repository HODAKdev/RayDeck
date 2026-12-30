#include "screens/screens.h"
#include "ui/layout.h"
#include "audio/sound.h"
#include "core/storage.h"
#include "ui/draw/ui.h"
#include "ui/language.h"
#include "ui/widgets/avatars.h"
#include "ui/widgets/small_keyboard.h"

#include <algorithm>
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

    PlayUiSound(k == 9 ? SND_DELETE : SND_PIN);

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

// Input of the PIN pad. What a complete PIN does depends on App::pinMode: unlock, rename or a new profile.
void UpdatePinScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    // Move the highlight over the keypad (3 columns x 4 rows)
    bool left = NavLeft();              // Held arrows repeat
    bool right = NavRight();
    bool up = NavUp();
    bool down = NavDown();
    // Arrow in the corner: UP from the first row, LEFT from the first column, or the mouse
    const bool hadBack = BackSelected();
    bool back = UpdateBackButton(f, up, down, app.pinKey < 3, app.pinKey % 3 == 0);
    if (back && IsKeyPressed(KEY_BACKSPACE)) back = false;      // Here it deletes a digit
    const bool onArrow = back || hadBack || BackSelected();
    if (onArrow) left = right = up = down = false;
    int  oldKey = app.pinKey;
    if (left && app.pinKey % 3 > 0)  app.pinKey--;
    if (right && app.pinKey % 3 < 2)  app.pinKey++;
    if (up && app.pinKey / 3 > 0)  app.pinKey -= 3;
    if (down && app.pinKey / 3 < 3)  app.pinKey += 3;

    bool press = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    if (onArrow) press = false;

    // Mouse: hover highlights a key, click presses it
    for (int k = 0; k < 12; k++)
    {
        if (CheckCollisionPointRec(f.mouse, GetPinKeyRect(k)))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) { app.pinKey = k; UnselectBack(); }
            if (MouseClicked()) { app.pinKey = k; press = true; }
        }
    }
    if (app.pinKey != oldKey) PlayUiSound(SND_KEY_MOVE);

    if (press) PressPinKey(app, app.pinKey);

    // Direct typing on the keyboard
    int ch = GetCharPressed();
    while (ch > 0)
    {
        if (ch >= '0' && ch <= '9') UnselectBack();         // The next screen must not start on the arrow
        if (ch >= '0' && ch <= '9') PressPinKey(app, ch == '0' ? 10 : ch - '1');
        ch = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE)) PressPinKey(app, 9);

    // Cancel: the arrow, ESC or gamepad B
    if (back) PressPinKey(app, 11);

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
                snprintf(app.pinMessage, sizeof(app.pinMessage), Tr("Wrong PIN, try again"));
            }
        }
        else if (app.pinMode == PIN_RENAME)         // Renaming: check the PIN against the old name, then rename
        {
            bool ok = (HashPin(app.profiles[app.pinTarget].name, app.pinText) == app.profiles[app.pinTarget].pinHash);
            if (ok)
            {
                AppRenameActiveProfile(app, app.pinText);
                if (app.avatarEdit) OpenChangeAvatar(app);      // Renamed with the button on "Edit profile": back there
            }
            else
            {
                app.pinShake = 1.0f;
                PlayUiSound(SND_ERROR);
                snprintf(app.pinMessage, sizeof(app.pinMessage), Tr("Wrong PIN, try again"));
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
                snprintf(app.pinMessage, sizeof(app.pinMessage), Tr("PINs do not match, start again"));
            }
        }
    }
}

// Where a text starts so that its visible letters are in the middle (a "1" has more empty space behind it than before it)
static int InkMiddleX(const char* text, float middle, int size)
{
    return (int)roundf(middle - (UiInkLeft(text, size) + UiInkRight(text, size)) / 2.0f);
}

// Draws the profile, the dots of the PIN and the pad.
void DrawPinScreen(const App& app, const Frame& f)
{
    // Who is the PIN for: an existing profile, or the profile being created
    bool        existing = (app.pinMode == PIN_UNLOCK || app.pinMode == PIN_RENAME);
    const char* pinName = existing ? app.profiles[app.pinTarget].name : app.input.text;
    Color       pinColor = existing ? app.profiles[app.pinTarget].color : PaletteColor(app.newColor);
    const char* pinStyle = existing ? app.profiles[app.pinTarget].avatarStyle : app.newStyle;
    const char* pinSeed = existing ? app.profiles[app.pinTarget].avatarSeed : app.newSeed;
    const char* pinTitle = (app.pinMode == PIN_UNLOCK) ? Tr("Enter your PIN")
        : (app.pinMode == PIN_RENAME) ? TextFormat(Tr("Enter your PIN to rename to %s"), app.input.text)
        : (app.pinMode == PIN_SET ? Tr("Choose a 4-digit PIN") : Tr("Repeat the PIN"));

    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    // The whole group (avatar top 105 .. keypad bottom 614) is in the middle of the screen
    DrawAvatarEx(Vector2{ SCREEN_W / 2.0f, 145.0f }, 40.0f, pinColor, pinName, pinStyle, pinSeed);
    UiText(pinName, InkMiddleX(pinName, SCREEN_W / 2.0f, 28), 195, 28, WHITE);
    UiText(pinTitle, InkMiddleX(pinTitle, SCREEN_W / 2.0f, 20), 232, 20, Fade(WHITE, 0.7f));

    // PIN dots (they shake after a wrong PIN)
    float shakeX = sinf((float)f.time * 50.0f) * 12.0f * app.pinShake;
    for (int i = 0; i < PIN_LENGTH; i++)
    {
        Vector2 dot = { SCREEN_W / 2.0f + (i - (PIN_LENGTH - 1) / 2.0f) * 40.0f + shakeX, 282.0f };
        if (i < app.pinLen) DrawSmoothDot(dot, 10.0f, WHITE);
        else                DrawSoftCircleOutline(dot, 10.0f, Fade(WHITE, 0.6f));
    }
    if (app.pinMessage[0] != '\0')             // In the middle between the dots and the keys
        UiTextMiddle(app.pinMessage, InkMiddleX(app.pinMessage, SCREEN_W / 2.0f, 17), (282.0f + 10.0f + GetPinKeyRect(0).y) / 2.0f, 17, Color{ 255, 120, 120, 255 });

    // Keypad: the keys, the style and the color of the small keyboard (Settings > Appearance > Keyboard style, Keyboard color)
    const char*     keyLabels[12] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", Tr("DEL"), "0", Tr("BACK") };
    const Rectangle first = GetPinKeyRect(0), last = GetPinKeyRect(11);
    const Color     tint = FocusRingTint();
    SetFocusRingTint(SmallKeysColor());
    BlurScreen(GetBlur(app.settings));     // For the keys
    DrawPanel(Rectangle{ first.x - SMALL_KEYS_PAD, first.y - SMALL_KEYS_PAD, last.x + last.width - first.x + 2.0f * SMALL_KEYS_PAD,
        last.y + last.height - first.y + 2.0f * SMALL_KEYS_PAD }, 1.0f, GetPopupBorder(app.settings));
    const int digitSize = (int)(SMALL_KEY_TEXT * PIN_KEYS_SCALE), wordSize = (int)(SMALL_KEY_WORD * PIN_KEYS_SCALE), wordW = (int)first.width - 12;
    const int word = std::min(UiFitSize(keyLabels[9], wordSize, wordW, 12), UiFitSize(keyLabels[11], wordSize, wordW, 12));      // Both the same
    for (int k = 0; k < 12; k++)
    {
        const Rectangle kr = GetPinKeyRect(k);
        const int       size = (k == 9 || k == 11) ? word : digitSize;
        static float focusAnim[12] = { 0 };         // The highlight fades out / in in place
        const float  focus = ButtonFocus(focusAnim[k], k == app.pinKey && !BackSelected(), f.dt);
        DrawPanelKey(kr, 0.1f, focus, 1.0f);
        UiTextMiddle(keyLabels[k], InkMiddleX(keyLabels[k], kr.x + kr.width / 2.0f, size), kr.y + kr.height / 2.0f, size, ButtonInk(focus));
    }
    SetFocusRingTint(tint);

    DrawBackButton();
    DrawBottomHints(BackHints("[0-9] Type    [ARROWS] Move    [ENTER] Press key    [ESC] Back"));
}
