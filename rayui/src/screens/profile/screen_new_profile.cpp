#include "screens/screens.h"
#include "ui/widgets/keyboard.h"
#include "ui/widgets/small_keyboard.h"
#include "ui/layout.h"
#include "audio/sound.h"
#include "core/storage.h"
#include "ui/draw/ui.h"
#include "ui/language.h"
#include "ui/widgets/avatars.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// ------------------------------------------------------------------------------------
// SCREEN_RENAME: the picture and the name in the text box on the left, small keyboard on the right
// ------------------------------------------------------------------------------------
void OpenRenameProfile(App& app)
{
    if (app.activeProfile < 0) return;
    app.avatarEdit = false;                 // Back to the settings (the button on "Edit profile" sets it again: back there)
    TextInputBegin(app.input, app.profiles[app.activeProfile].name, NAME_MAX_LEN, true, false);
    app.screen = SCREEN_RENAME;
    app.fade = 1.0f;
}

// Goes back to where the renaming was opened from: the window of the avatar or the settings.
static void LeaveRename(App& app)
{
    if (app.avatarEdit) { OpenChangeAvatar(app); return; }
    app.screen = SCREEN_SETTINGS;
    app.fade = 1.0f;
}

// Checks the new name and saves it. An empty name or one that another profile has is refused.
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
        LeaveRename(app);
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

    if (me.pinHash == 0)
    {
        AppRenameActiveProfile(app, NULL);
        LeaveRename(app);
        return;
    }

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

// ----- Typing the name: the arrow in the corner belongs to it too -----
TextInputResult UpdateNameInput(App& app, const Frame& f, Vector2 keysAt)
{
    const SmallKeys& keys = app.input.keys;
    const bool hadBack = BackSelected();
    bool up = NavUp(), down = NavDown();
    const bool back = UpdateBackButton(f, up, down, keys.row == 0, keys.col == 0);
    if (back && !IsKeyPressed(KEY_BACKSPACE))       // BACKSPACE deletes a letter here
    {
        PlayUiSound(SND_BACK);
        return TEXT_INPUT_CANCEL;
    }

    // Typing on the real keyboard and the mouse over the keys go on without going back to them first
    bool typing = back;
    for (int key = KEY_APOSTROPHE; key <= KEY_GRAVE; key++) typing |= IsKeyPressed(key);
    if (CheckCollisionPointRec(f.mouse, SmallKeysRect(keysAt)) && (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f || MouseClicked())) typing = true;
    if (typing) UnselectBack();
    else if (hadBack || BackSelected()) return TEXT_INPUT_NONE;     // The arrows and ENTER were for the arrow
    return TextInputUpdate(app.input, keysAt, f);
}

// Draws the text box for a name with its keyboard.
void DrawNameInput(const App& app, const Frame& f, float open)
{
    if (open > 0.002f) BlurScreen(GetBlur(app.settings));   // For the text box and the keys
    TextInputDraw(app.input, NAME_BOX, NAME_KEYS, f, Tr("Name"), open, GetPopupBorder(app.settings), !BackSelected());
}

// Hints at the bottom while a name is typed.
void NameInputHints(const App& app)
{
    if (BackSelected()) DrawBottomHints(BackHints(""));
    else                TextInputHints(app.input);
}

// Input of the screen Rename profile.
void UpdateRenameScreen(App& app, const Frame& f)
{
    TextInputResult result = UpdateNameInput(app, f);

    if (result == TEXT_INPUT_OK) ConfirmRename(app);
    else if (result == TEXT_INPUT_CANCEL) LeaveRename(app);
}

// Large title in the middle at the top, the same on all the profile screens.
void DrawProfileTitle(const char* title)
{
    // Centered by its visible letters, as big as "Who's playing?"
    UiTextMiddle(title, (int)roundf(SCREEN_W / 2.0f - (UiMeasure(title, 36) + UiInkLeft(title, 36)) / 2.0f), PROFILE_TITLE_Y, 36, WHITE);
}

// Draws the screen Rename profile.
void DrawRenameScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    const Profile& me = app.profiles[app.activeProfile];
    DrawProfileTitle(Tr("Rename profile"));
    DrawAvatarEx(NAME_AVATAR, NAME_AVATAR_R, me.color, app.input.text, me.avatarStyle, me.avatarSeed);
    DrawNameInput(app, f, 1.0f);
    DrawBackButton();
    NameInputHints(app);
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

// Draws the question whether the new profile should have a PIN.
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
    BlurScreen(GetBlur(app.settings));     // For the buttons
    for (int i = 0; i < 2; i++)
    {
        Rectangle br = GetChoiceButtonRect(i);
        bool      sel = (i == app.choiceSel);

        // The same buttons as "Play Game" in the main menu: round ends (BUTTON_PILL), the thin ring on the focused one
        static float focusAnim[2] = { 0 };
        float focus = ButtonFocus(focusAnim[i], sel, f.dt);
        DrawBlur(br, BUTTON_PILL ? br.height / 2.0f : 8.0f, 1.0f);
        DrawButtonShape(br, BUTTON_PILL ? br.height / 2.0f : 8.0f, focus);
        const int size = UiFitSize(choiceLabels[i], BUTTON_TEXT, (int)br.width - 40, 14);
        float inkL = UiInkLeft(choiceLabels[i], size), inkW = UiMeasure(choiceLabels[i], size) - inkL;     // The visible letters are centered
        UiTextMiddle(choiceLabels[i], (int)(roundf(br.x + (br.width - inkW) / 2.0f) - inkL), br.y + br.height / 2.0f, size, ButtonFillInk(focus));
    }

    DrawBottomHints("[<][>] Move    [ENTER] Select    [ESC] Back");
}
