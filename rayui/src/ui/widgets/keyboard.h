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

// Handles keyboard, mouse and gamepad input for one frame. "keysY" = top of the keyboard, it is in the middle of the width
TextInputResult TextInputUpdate(TextInput& in, float keysY, const Frame& f);

// Removes spaces at the end of the text
void TextInputTrim(TextInput& in);

// Draws the text box (with "placeholder" when empty), the counter, the message under it and the keyboard.
// "open" = 1 while typing; towards 0 all of it fades out and only the text stays. "border" = GetPopupBorder
void TextInputDraw(const TextInput& in, Rectangle box, float keysY, const Frame& f, const char* placeholder, float open, float border);

// Its controls at the bottom of the screen
void TextInputHints(const TextInput& in);
