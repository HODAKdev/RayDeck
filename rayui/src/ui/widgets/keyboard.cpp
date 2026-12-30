#include "ui/widgets/keyboard.h"
#include "ui/widgets/small_keyboard.h"
#include "audio/sound.h"
#include "ui/draw/ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// Place of the keyboard in the middle of the screen, at the height "y".
Vector2 TextInputKeysMiddle(float y)
{
    return Vector2{ roundf((SCREEN_W - SmallKeysRect(Vector2{ 0, 0 }).width) / 2.0f), y };
}

// Starts typing with a text, the longest length and whether it is hidden like a password.
void TextInputBegin(TextInput& in, const char* initial, int maxLen, bool autoCaps, bool masked)
{
    if (maxLen > TEXT_INPUT_MAX) maxLen = TEXT_INPUT_MAX;
    in.maxLen = maxLen;
    snprintf(in.text, (size_t)maxLen + 1, "%s", initial ? initial : "");
    in.len = (int)strlen(in.text);
    in.masked = masked;
    in.message[0] = '\0';
    SmallKeysBegin(in.keys, in.text, autoCaps);
}

// Takes away the spaces at the end.
void TextInputTrim(TextInput& in)
{
    while (in.len > 0 && in.text[in.len - 1] == ' ') in.text[--in.len] = '\0';
}

// One frame of typing, by the keyboard, mouse or gamepad. Says when it was confirmed or cancelled.
TextInputResult TextInputUpdate(TextInput& in, Vector2 keys, const Frame& f)
{
    const SmallKeysResult result = SmallKeysUpdate(in.keys, in.text, in.maxLen, keys, f);
    in.len = (int)strlen(in.text);
    switch (result)
    {
    case SMALL_KEYS_CHANGED: in.message[0] = '\0'; break;
    case SMALL_KEYS_OK:
    case SMALL_KEYS_TAB:     return TEXT_INPUT_OK;
    case SMALL_KEYS_CANCEL:  PlayUiSound(SND_BACK); return TEXT_INPUT_CANCEL;
    default: break;
    }
    return TEXT_INPUT_NONE;
}

// Draws the text box, the message under it and the keyboard.
void TextInputDraw(const TextInput& in, Rectangle box, Vector2 keys, const Frame& f, const char* placeholder, float open, float border, bool active)
{
    DrawBlur(box, 10.0f, open);
    DrawSoftRoundedRect(box, 10.0f, Fade(WHITE, 0.15f * open));

    char shown[TEXT_INPUT_MAX + 1];
    if (in.masked) { memset(shown, '*', (size_t)in.len); shown[in.len] = '\0'; }
    else snprintf(shown, sizeof(shown), "%s", in.text);

    const float mid = box.y + box.height / 2.0f;
    const int   size = UiFitSize(shown, 26, (int)box.width - 40, 14);       // Long texts get smaller
    const int   textW = UiMeasure(shown, size), middle = (int)(box.x + box.width / 2.0f), textX = middle - textW / 2;
    if (in.len > 0) UiTextMiddle(shown, textX, mid, size, WHITE);
    else            UiTextMiddle(placeholder, middle - UiMeasure(placeholder, 26) / 2, mid, 26, Fade(WHITE, 0.35f * open));
    if (((int)(f.time * 2.0)) % 2 == 0)                                     // Cursor
        DrawRectangleRec(Rectangle{ in.len > 0 ? (float)textX + textW + 3 : (float)(middle - UiMeasure(placeholder, 26) / 2 - 5), roundf(mid) - 15.0f, 2.0f, 30.0f }, Fade(WHITE, open));

    // Letters counter: ends exactly at the right edge of the box. The message is in the middle, instead of the counter when both do not fit
    char counter[16];
    snprintf(counter, sizeof(counter), "%d/%d", in.len, in.maxLen);
    const int messageW = in.message[0] != '\0' ? UiMeasure(in.message, 18) : 0;
    if (messageW == 0 || messageW / 2 + UiMeasure(counter, 15) + 12 < box.width / 2.0f)
        UiText(counter, (int)(box.x + box.width) - UiMeasure(counter, 15), (int)(box.y + box.height + 7), 15, Fade(WHITE, 0.5f * open));
    if (in.message[0] != '\0')
        DrawTextCentered(in.message, middle, (int)(box.y + box.height + 9), 18, Fade(Color{ 255, 120, 120, 255 }, open));

    SmallKeysDraw(in.keys, Vector2{ keys.x, keys.y + roundf((1.0f - open) * 10.0f) }, open, border, active, f.dt);
}

// Hints for typing at the bottom of the screen.
void TextInputHints(const TextInput& in)
{
    DrawBottomHints(in.keys.pad ? "[ARROWS] Move    [ENTER] Press key    [BACKSPACE|button_x] Delete    [ESC] Cancel"
        : "[Type] Text    [ENTER] OK    [BACKSPACE|button_x] Delete    [ESC] Cancel");
}
