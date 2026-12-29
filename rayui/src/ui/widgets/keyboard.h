#pragma once

// ------------------------------------------------------------------------------------
// Text box with the small keyboard (ui/widgets/small_keyboard.h) under it: profile name, store login.
// The caller places both.
// ------------------------------------------------------------------------------------

#include "core/app.h"

typedef enum {
    TEXT_INPUT_NONE,
    TEXT_INPUT_OK,          // OK or TAB key, or ENTER after typing on the real keyboard
    TEXT_INPUT_CANCEL       // CANCEL key, ESC or gamepad B
} TextInputResult;

// Starts editing: "initial" is the starting text
void TextInputBegin(TextInput& in, const char* initial, int maxLen, bool autoCaps, bool masked);

// Handles keyboard, mouse and gamepad input for one frame. "keys" = top left corner of the keyboard
TextInputResult TextInputUpdate(TextInput& in, Vector2 keys, const Frame& f);

// The corner of a keyboard in the middle of the width
Vector2 TextInputKeysMiddle(float y);

// Removes spaces at the end of the text
void TextInputTrim(TextInput& in);

// Draws the text box (with "placeholder" when empty), the counter, the message under it and the keyboard.
// "open" = 1 while typing; towards 0 all of it fades out and only the text stays. "border" = GetPopupBorder, "active" = false: no highlighted key
void TextInputDraw(const TextInput& in, Rectangle box, Vector2 keys, const Frame& f, const char* placeholder, float open, float border, bool active = true);

// Its controls at the bottom of the screen
void TextInputHints(const TextInput& in);
