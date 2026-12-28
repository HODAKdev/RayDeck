#include "ui/widgets/keyboard.h"
#include "ui/widgets/small_keyboard.h"
#include "audio/sound.h"
#include "ui/draw/ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static Vector2 KeysPos(float y)
{
    return Vector2{ roundf((SCREEN_W - SmallKeysRect(Vector2{ 0, 0 }).width) / 2.0f), y };
}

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

void TextInputTrim(TextInput& in)
{
    while (in.len > 0 && in.text[in.len - 1] == ' ') in.text[--in.len] = '\0';
}

TextInputResult TextInputUpdate(TextInput& in, float keysY, const Frame& f)
{
    const SmallKeysResult result = SmallKeysUpdate(in.keys, in.text, in.maxLen, KeysPos(keysY), f);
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

void TextInputDraw(const TextInput& in, Rectangle box, float keysY, const Frame& f, const char* placeholder, float open, float border)
{
    DrawSoftRoundedRect(box, 10.0f, Fade(WHITE, 0.15f * open));

    char shown[TEXT_INPUT_MAX + 1];
    if (in.masked) { memset(shown, '*', (size_t)in.len); shown[in.len] = '\0'; }
    else snprintf(shown, sizeof(shown), "%s", in.text);

    const float mid = box.y + box.height / 2.0f;
    const int   size = UiFitSize(shown, 26, (int)box.width - 40, 14);       // Long texts get smaller
    const int   textW = UiMeasure(shown, size), textX = SCREEN_W / 2 - textW / 2;
    if (in.len > 0) UiTextMiddle(shown, textX, mid, size, WHITE);
    else            UiTextMiddle(placeholder, SCREEN_W / 2 - UiMeasure(placeholder, 26) / 2, mid, 26, Fade(WHITE, 0.35f * open));
    if (((int)(f.time * 2.0)) % 2 == 0)                                     // Cursor
        DrawRectangleRec(Rectangle{ in.len > 0 ? (float)textX + textW + 3 : SCREEN_W / 2.0f - UiMeasure(placeholder, 26) / 2 - 5, roundf(mid) - 15.0f, 2.0f, 30.0f }, Fade(WHITE, open));

    // Letters counter: ends exactly at the right edge of the box. The message is in the middle
    char counter[16];
    snprintf(counter, sizeof(counter), "%d/%d", in.len, in.maxLen);
    UiText(counter, (int)(box.x + box.width) - UiMeasure(counter, 15), (int)(box.y + box.height + 7), 15, Fade(WHITE, 0.5f * open));
    if (in.message[0] != '\0')
        DrawTextCentered(in.message, SCREEN_W / 2, (int)(box.y + box.height + 9), 18, Fade(Color{ 255, 120, 120, 255 }, open));

    SmallKeysDraw(in.keys, KeysPos(keysY + roundf((1.0f - open) * 10.0f)), open, border, true, f.dt);
}

void TextInputHints(const TextInput& in)
{
    DrawBottomHints(in.keys.pad ? "[ARROWS] Move    [ENTER] Press key    [BACKSPACE|button_x] Delete    [ESC] Cancel"
        : "[Type] Text    [ENTER] OK    [BACKSPACE|button_x] Delete    [ESC] Cancel");
}
