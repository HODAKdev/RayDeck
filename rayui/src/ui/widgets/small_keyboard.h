#pragma once

// ------------------------------------------------------------------------------------
// Small full keyboard (letters, numbers, signs, TAB, CAPS, SHIFT) in a window over a screen, which stays visible.
// The caller keeps and shows the text; used by the search of the main menu and by the text boxes (ui/widgets/keyboard.h).
// ------------------------------------------------------------------------------------

#include "core/app.h"

enum SmallKeysResult {
    SMALL_KEYS_NONE,
    SMALL_KEYS_CHANGED,     // The text is different now
    SMALL_KEYS_OK,          // OK key, or ENTER after typing on the real keyboard: the caller plays the sound
    SMALL_KEYS_CANCEL,      // CANCEL key, ESC or gamepad B
    SMALL_KEYS_TAB,         // TAB: the next field, completing the text...
    SMALL_KEYS_UP           // UP pressed on the first row: out of the keyboard
};

// One key with a letter, the space between two keys and from the keys to the edge of the window. The PIN pad has the same ones, PIN_KEYS_SCALE times bigger: it is alone on its screen
const float SMALL_KEY_W = 44.0f, SMALL_KEY_H = 42.0f, SMALL_KEY_GAP = 6.0f, SMALL_KEYS_PAD = 14.0f;
const int   SMALL_KEY_TEXT = 21, SMALL_KEY_WORD = 15;       // Size of a letter, of "DEL", "OK"...
const float PIN_KEYS_SCALE = 1.5f, PIN_KEY_W = 84.0f;      // Wider than the letters: "BACK" needs space on its sides

// Starts on the letter Q. "text" = the text at the start, "autoCaps" = capitals at the start of the words (names). Letters already waiting from the real keyboard are thrown away
void SmallKeysBegin(SmallKeys& k, const char* text, bool autoCaps);

// Size of its window, "pos" = its top left corner
Rectangle SmallKeysRect(Vector2 pos);
// Empty space between its edge and the keys that is not seen (Keyboard style = Boxes has nothing around the keys), 0 = the window is seen
float SmallKeysHiddenEdge();

// One frame of the input, CTRL + V pastes. "text" has room for maxLen characters + the 0 at the end
SmallKeysResult SmallKeysUpdate(SmallKeys& k, char* text, int maxLen, Vector2 pos, const Frame& f);

// "alpha" = fading in / out, "border" = the line around the window (GetPopupBorder), "active" = false: no highlighted key
void SmallKeysDraw(const SmallKeys& k, Vector2 pos, float alpha, float border, bool active, float dt);
void SetSmallKeysColor(Color c);             // Every frame: white, or the color of the game / background (Settings > Appearance)
Color SmallKeysColor();                      // The notifications have it too
