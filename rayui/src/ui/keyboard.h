#pragma once

// ------------------------------------------------------------------------------------
// On-screen keyboard with a text box. Used everywhere text is typed (profile name,
// store login...), so every text screen looks and works the same.
// ------------------------------------------------------------------------------------

#include "core/app.h"

typedef enum {
    TEXT_INPUT_NONE,
    TEXT_INPUT_OK,          // OK key, or ENTER after typing on the real keyboard
    TEXT_INPUT_CANCEL       // CANCEL key, ESC or gamepad B
} TextInputResult;

// Starts editing: "initial" is the starting text
void TextInputBegin(TextInput& in, const char* initial, int maxLen, bool autoCaps, bool masked);

// Handles keyboard, mouse and gamepad input for one frame
TextInputResult TextInputUpdate(TextInput& in, const Frame& f);

// Removes spaces at the end of the text
void TextInputTrim(TextInput& in);

// Draws the text box (with "placeholder" when empty), the message, the keyboard and the controls hint
void TextInputDraw(const TextInput& in, const Frame& f, const char* placeholder);
