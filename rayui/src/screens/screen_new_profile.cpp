#include "screens/screens.h"
#include "ui/keyboard.h"
#include "ui/layout.h"
#include "audio/sound.h"
#include "core/storage.h"
#include "ui/ui.h"
#include "ui/language.h"
#include "ui/avatars.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// Finishes the name: checks it and moves on to the "PIN or no PIN" question
static void ConfirmName(App& app)
{
    TextInputTrim(app.input);

    if (app.input.len == 0)
    {
        PlayUiSound(SND_ERROR);
        snprintf(app.input.message, sizeof(app.input.message), Tr("Type a name first"));
        return;
    }

    for (int i = 0; i < app.profileCount; i++)
    {
        if (NamesEqualIgnoreCase(app.profiles[i].name, app.input.text))
        {
            PlayUiSound(SND_ERROR);
            snprintf(app.input.message, sizeof(app.input.message), Tr("This name is already used"));
            return;
        }
    }

    // Next: the look of the profile. Starts on the color it would get anyway, with a fresh
    // set of generated pictures
    PlayUiSound(SND_SELECT);
    app.newColor = app.profileCount % 8;
    app.newStyle[0] = '\0';
    app.newSeed[0] = '\0';
    app.avatarRow = 0;
    app.avatarEdit = false;
    app.avatarCol = app.newColor;
    MakeAvatarSeed(app.avatarSeed, sizeof(app.avatarSeed));
    app.screen = SCREEN_NEW_AVATAR;
    app.fade = 1.0f;
}

// ------------------------------------------------------------------------------------
// SCREEN_NEW_NAME
// ------------------------------------------------------------------------------------
void UpdateNewNameScreen(App& app, const Frame& f)
{
    TextInputResult result = TextInputUpdate(app.input, f);

    if (result == TEXT_INPUT_OK) ConfirmName(app);
    else if (result == TEXT_INPUT_CANCEL)
    {
        app.screen = SCREEN_PROFILES;
        app.fade = 1.0f;
    }
}

void DrawNewNameScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    DrawTextCentered(Tr("Create a profile"), SCREEN_W / 2, KB_SCREEN_Y + 40, 36, WHITE);

    TextInputDraw(app.input, f, Tr("Name"));
}

// ------------------------------------------------------------------------------------
// SCREEN_RENAME (from the settings): same keyboard, starts with the current name
// ------------------------------------------------------------------------------------
void OpenRenameProfile(App& app)
{
    if (app.activeProfile < 0) return;
    TextInputBegin(app.input, app.profiles[app.activeProfile].name, NAME_MAX_LEN, true, false);
    while (GetCharPressed() > 0) {}
    app.screen = SCREEN_RENAME;
    app.fade = 1.0f;
}

static void ConfirmRename(App& app)
{
    TextInputTrim(app.input);
    const Profile& me = app.profiles[app.activeProfile];

    if (app.input.len == 0)
    {
        PlayUiSound(SND_ERROR);
        snprintf(app.input.message, sizeof(app.input.message), Tr("Type a name first"));
        return;
    }
    if (strcmp(app.input.text, me.name) == 0)          // Nothing changed
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_SETTINGS;
        app.fade = 1.0f;
        return;
    }
    for (int i = 0; i < app.profileCount; i++)
    {
        if (i != app.activeProfile && NamesEqualIgnoreCase(app.profiles[i].name, app.input.text))
        {
            PlayUiSound(SND_ERROR);
            snprintf(app.input.message, sizeof(app.input.message), Tr("This name is already used"));
            return;
        }
    }

    if (me.pinHash == 0) { AppRenameActiveProfile(app, NULL); return; }

    // The PIN is stored together with the name: ask for it, then rename (screen_pin.cpp)
    PlayUiSound(SND_SELECT);
    app.pinMode = PIN_RENAME;
    app.pinTarget = app.activeProfile;
    app.pinLen = 0;
    app.pinText[0] = '\0';
    app.pinMessage[0] = '\0';
    app.pinKey = 4;
    app.pinShake = 0.0f;
    while (GetCharPressed() > 0) {}
    app.screen = SCREEN_PIN;
    app.fade = 1.0f;
}

void UpdateRenameScreen(App& app, const Frame& f)
{
    TextInputResult result = TextInputUpdate(app.input, f);

    if (result == TEXT_INPUT_OK) ConfirmRename(app);
    else if (result == TEXT_INPUT_CANCEL)
    {
        app.screen = SCREEN_SETTINGS;
        app.fade = 1.0f;
    }
}

void DrawRenameScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    DrawTextCentered(Tr("Rename profile"), SCREEN_W / 2, KB_SCREEN_Y + 40, 36, WHITE);

    TextInputDraw(app.input, f, Tr("Name"));
}

// ------------------------------------------------------------------------------------
// SCREEN_NEW_PINASK
// ------------------------------------------------------------------------------------
void UpdateNewPinAskScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    bool left = IsKeyPressed(KEY_LEFT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    bool right = IsKeyPressed(KEY_RIGHT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
    int  oldSel = app.choiceSel;
    if (left && app.choiceSel > 0)  app.choiceSel--;
    if (right && app.choiceSel < 1)  app.choiceSel++;

    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));

    // Mouse: hover highlights a button, click presses it
    for (int i = 0; i < 2; i++)
    {
        if (CheckCollisionPointRec(f.mouse, GetChoiceButtonRect(i)))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) app.choiceSel = i;
            if (MouseClicked()) { app.choiceSel = i; confirm = true; }
        }
    }
    if (app.choiceSel != oldSel) PlayUiSound(SND_MOVE);

    bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));

    if (back)
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_NEW_AVATAR;         // Go back and change the picture
        app.fade = 1.0f;
    }
    else if (confirm)
    {
        if (app.choiceSel == 0)                 // "Set a PIN": open the PIN pad
        {
            PlayUiSound(SND_SELECT);
            app.pinMode = PIN_SET;
            app.pinLen = 0;
            app.pinText[0] = '\0';
            app.pinMessage[0] = '\0';
            app.pinKey = 4;
            app.pinShake = 0.0f;
            while (GetCharPressed() > 0) {}
            app.screen = SCREEN_PIN;
            app.fade = 1.0f;
        }
        else AppCreateProfile(app, NULL);       // "No PIN": create the profile right away
    }
}

void DrawNewPinAskScreen(const App& app, const Frame& f)
{
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);

    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    // Preview of the new profile. The whole group (avatar top 174 .. buttons bottom 546) is in the middle of the screen
    DrawAvatarEx(Vector2{ SCREEN_W / 2.0f, 234.0f }, 60.0f, PaletteColor(app.newColor), app.input.text, app.newStyle, app.newSeed);
    DrawTextCentered(app.input.text, SCREEN_W / 2, 314, 34, WHITE);

    DrawTextCentered(Tr("Protect this profile with a PIN?"), SCREEN_W / 2, 384, 26, WHITE);
    DrawTextCentered(Tr("Others will need the PIN to open it."), SCREEN_W / 2, 424, 18, Fade(WHITE, 0.6f));

    const char* choiceLabels[2] = { Tr("Set a PIN"), Tr("No PIN") };
    for (int i = 0; i < 2; i++)
    {
        Rectangle br = GetChoiceButtonRect(i);
        bool      sel = (i == app.choiceSel);

        // The same buttons as "Play Game" in the main menu: round ends (BUTTON_PILL), the thin ring on the focused one
        static float focusAnim[2] = { 0 };
        float focus = ButtonFocus(focusAnim[i], sel, f.dt);
        DrawButtonShape(br, BUTTON_PILL ? br.height / 2.0f : 8.0f, focus);
        const int size = UiFitSize(choiceLabels[i], 22, (int)br.width - 40, 14);
        float inkL = UiInkLeft(choiceLabels[i], size), inkW = UiMeasure(choiceLabels[i], size) - inkL;     // The visible letters are centered
        UiTextMiddle(choiceLabels[i], (int)(roundf(br.x + (br.width - inkW) / 2.0f) - inkL), br.y + br.height / 2.0f, size, ButtonFillInk(focus));
    }

    DrawBottomHints("[<][>] Move    [ENTER] Select    [ESC] Back");
}
