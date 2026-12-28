#include "ui/keyboard.h"
#include "ui/language.h"
#include "audio/sound.h"
#include "ui/layout.h"
#include "ui/ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// ------------------------------------------------------------------------------------
// Editing helpers
// ------------------------------------------------------------------------------------

// Adds a character to the text
static void AddChar(TextInput& in, char c)
{
    if (in.len >= in.maxLen) return;
    if (c == ' ' && (in.len == 0 || in.text[in.len - 1] == ' ')) return;    // No leading/double spaces
    in.text[in.len++] = c;
    in.noAutoCap = false;      // Only for the one letter
    in.text[in.len] = '\0';
    in.message[0] = '\0';
}

// Removes the last character
static void DeleteChar(TextInput& in)
{
    if (in.len > 0) in.text[--in.len] = '\0';
    in.noAutoCap = false;
    in.message[0] = '\0';
}

// Clears the whole text
static void ClearText(TextInput& in)
{
    in.len = 0;
    in.text[0] = '\0';
    in.noAutoCap = false;
    in.message[0] = '\0';
    in.shift = 0;
}

// true at the start of a name and after a space (where a capital comes by itself)
static bool AutoCapital(const TextInput& in)
{
    return in.autoCaps && (in.len == 0 || in.text[in.len - 1] == ' ');
}

// true if the next letter typed on the on-screen keyboard will be a capital
static bool NextIsCapital(const TextInput& in)
{
    return in.shift != 0 || (AutoCapital(in) && !in.noAutoCap);
}

// Presses a key on the on-screen keyboard
static TextInputResult PressKey(TextInput& in, int row, int col)
{
    const char* label = kbLabels[row][col];

    if (strcmp(label, "DEL") == 0) DeleteChar(in);
    else if (strcmp(label, "SPACE") == 0) { AddChar(in, ' '); if (in.shift == 2) in.shift = 0; }     // CAPS ends with the word
    else if (strcmp(label, "CLEAR") == 0) ClearText(in);
    else if (strcmp(label, "CANCEL") == 0) return TEXT_INPUT_CANCEL;
    else if (strcmp(label, "OK") == 0) return TEXT_INPUT_OK;
    else if (strcmp(label, "SHIFT") == 0)
    {
        // On an automatic capital the first press makes the letter small,
        // otherwise: off -> one letter -> CAPS -> off
        if (in.shift == 0 && AutoCapital(in) && !in.noAutoCap) in.noAutoCap = true;
        else { in.shift = (in.shift + 1) % 3; in.noAutoCap = false; }
    }
    else
    {
        // Letters: capital at the start of the name and after a space, small otherwise
        char c = label[0];
        if (c >= 'A' && c <= 'Z')
        {
            if (!NextIsCapital(in)) c = (char)(c - 'A' + 'a');
            if (in.shift == 1) in.shift = 0;      // A single SHIFT works for one letter only (CAPS stays on)
        }
        AddChar(in, c);
    }
    return TEXT_INPUT_NONE;
}

// Moves the keyboard highlight to another row, choosing the key that is nearest horizontally
static void MoveRow(TextInput& in, int newRow)
{
    Rectangle cur = GetKbKeyRect(in.row, in.col);
    float     cx = cur.x + cur.width / 2.0f;
    int       best = 0;
    float     bestDist = 100000.0f;

    for (int c = 0; c < kbCount[newRow]; c++)
    {
        Rectangle r = GetKbKeyRect(newRow, c);
        float     d = fabsf(r.x + r.width / 2.0f - cx);
        if (d < bestDist) { bestDist = d; best = c; }
    }

    in.row = newRow;
    in.col = best;
}

// ------------------------------------------------------------------------------------
// Public functions
// ------------------------------------------------------------------------------------
void TextInputBegin(TextInput& in, const char* initial, int maxLen, bool autoCaps, bool masked)
{
    if (maxLen > TEXT_INPUT_MAX) maxLen = TEXT_INPUT_MAX;
    in.maxLen = maxLen;
    snprintf(in.text, (size_t)maxLen + 1, "%s", initial ? initial : "");
    in.len = (int)strlen(in.text);
    in.row = 1;
    in.col = 0;
    in.padMode = true;
    in.shift = 0;
    in.autoCaps = autoCaps;
    in.noAutoCap = false;
    in.masked = masked;
    in.message[0] = '\0';
}

void TextInputTrim(TextInput& in)
{
    while (in.len > 0 && in.text[in.len - 1] == ' ') in.text[--in.len] = '\0';
}

TextInputResult TextInputUpdate(TextInput& in, const Frame& f)
{
    TextInputResult result = TEXT_INPUT_NONE;
    bool gamepad = IsGamepadAvailable(0);

    // Move the highlight over the on-screen keyboard
    bool left = NavLeft();              // Held arrows repeat
    bool right = NavRight();
    bool up = NavUp();
    bool down = NavDown();
    int  oldRow = in.row, oldCol = in.col;
    if (left && in.col > 0)                      in.col--;
    if (right && in.col < kbCount[in.row] - 1)   in.col++;
    if (up && in.row > 0)                        MoveRow(in, in.row - 1);
    if (down && in.row < KB_ROWS - 1)            MoveRow(in, in.row + 1);

    // Using the arrows switches to "on-screen keyboard" mode
    if (left || right || up || down) in.padMode = true;

    // Gamepad A presses the highlighted key. ENTER does the same while you are
    // using the on-screen keys; after you type on the real keyboard, ENTER confirms.
    bool press = (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) ||
        (in.padMode && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)));

    // Mouse: hover highlights a key, click presses it
    for (int r = 0; r < KB_ROWS; r++)
    {
        for (int c = 0; c < kbCount[r]; c++)
        {
            if (CheckCollisionPointRec(f.mouse, GetKbKeyRect(r, c)))
            {
                if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) { in.row = r; in.col = c; in.padMode = true; }
                if (MouseClicked()) { in.row = r; in.col = c; press = true; }
            }
        }
    }

    if (in.row != oldRow || in.col != oldCol) PlayUiSound(SND_KEY_MOVE);

    if (press)
    {
        result = PressKey(in, in.row, in.col);
        if (result == TEXT_INPUT_NONE) PlayUiSound(strcmp(kbLabels[in.row][in.col], "DEL") == 0 || strcmp(kbLabels[in.row][in.col], "CLEAR") == 0 ? SND_DELETE : SND_KEY);   // OK / CANCEL: the caller plays its sound
    }

    // Direct typing on the physical keyboard (printable ASCII characters)
    int ch = GetCharPressed();
    while (ch > 0)
    {
        if (ch >= 32 && ch <= 126) { AddChar(in, (char)ch); in.padMode = false; }
        ch = GetCharPressed();
    }

    // CTRL+V pastes from the clipboard (handy for long keys and links)
    if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V))
    {
        const char* clip = GetClipboardText();
        for (const char* c = clip; c != NULL && *c; c++)
            if (*c >= 32 && *c <= 126) AddChar(in, *c);
        in.padMode = false;
    }

    if (IsKeyPressed(KEY_BACKSPACE)) DeleteChar(in);
    if (IsKeyPressed(KEY_DELETE)) ClearText(in);
    if (!in.padMode && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) result = TEXT_INPUT_OK;

    // Cancel
    if (IsKeyPressed(KEY_ESCAPE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
        result = TEXT_INPUT_CANCEL;
    if (result == TEXT_INPUT_CANCEL) PlayUiSound(SND_BACK);

    return result;
}

void TextInputDraw(const TextInput& in, const Frame& f, const char* placeholder)
{
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);

    // Text box with a blinking cursor
    Rectangle box = { SCREEN_W / 2.0f - 260.0f, KB_SCREEN_Y + 105.0f, 520.0f, 64.0f };
    DrawRectangleRounded(box, 0.3f, 8, Fade(WHITE, 0.15f));

    char shown[TEXT_INPUT_MAX + 1];
    if (in.masked) { memset(shown, '*', (size_t)in.len); shown[in.len] = '\0'; }
    else snprintf(shown, sizeof(shown), "%s", in.text);

    int  size = UiFitSize(shown, 30, (int)box.width - 40, 14);     // Long texts get smaller
    int  textW = UiMeasure(shown, size);
    int  textX = SCREEN_W / 2 - textW / 2;
    int  textY = (int)(box.y + (box.height - size) / 2.0f);
    if (in.len > 0) UiText(shown, textX, textY, size, WHITE);
    else            DrawTextCentered(placeholder, SCREEN_W / 2, (int)(box.y + (box.height - 30) / 2.0f), 30, Fade(WHITE, 0.35f));
    if (((int)(f.time * 2.0)) % 2 == 0)
        DrawRectangle(textX + textW + 3, (int)box.y + 14, 2, 36, WHITE);

    // Letters counter and message
    char counter[16];
    snprintf(counter, sizeof(counter), "%d/%d", in.len, in.maxLen);        // Ends exactly at the right edge of the box
    UiText(counter, (int)(box.x + box.width) - UiMeasure(counter, 16), (int)(box.y + box.height + 6), 16, Fade(WHITE, 0.5f));
    if (in.message[0] != '\0')
        DrawTextCentered(in.message, SCREEN_W / 2, KB_SCREEN_Y + 182, 18, Color{ 255, 120, 120, 255 });

    // The highlight fades out on the key that is left and fades in on the new one, in place, like the
    // top bar icons (KB_FOCUS_FADE). A keyboard that was just opened starts without a fade.
    static float  fadeIn[KB_ROWS][10] = { 0 };              // 0 = not highlighted .. 1 = fully, per key
    static double lastDraw = -10.0;
    const bool    snap = !KB_FOCUS_FADE || f.time - lastDraw > 0.5;
    const float   step = snap ? 1.0f : 1.0f - expf(-f.dt * 18.0f);
    lastDraw = f.time;

    // On-screen keyboard
    for (int r = 0; r < KB_ROWS; r++)
    {
        for (int c = 0; c < kbCount[r]; c++)
        {
            Rectangle   kr = GetKbKeyRect(r, c);
            bool        sel = (in.padMode && r == in.row && c == in.col);      // No highlight while typing on the real keyboard
            const char* label = kbLabels[r][c];
            fadeIn[r][c] += ((sel ? 1.0f : 0.0f) - fadeIn[r][c]) * step;
            const float a = fadeIn[r][c] < 0.01f ? 0.0f : fadeIn[r][c];

            // Letters are shown as capitals only when the next letter will be a capital
            char letter[2] = { label[0], '\0' };
            if (label[0] >= 'A' && label[0] <= 'Z' && label[1] == '\0')
            {
                if (!NextIsCapital(in)) letter[0] = (char)(label[0] - 'A' + 'a');
                label = letter;
            }
            int         keySize = (strlen(label) > 1) ? 20 : 28;

            const float radius = 0.15f * kr.height;         // Round corners, the ring follows them
            if (a > 0.0f && !BUTTON_FOCUS_RING)
                DrawRectangleRounded(Rectangle{ kr.x - 4, kr.y - 4, kr.width + 8, kr.height + 8 },
                    0.3f, 8, Fade(WHITE, (0.15f + 0.15f * pulse) * a));

            // The key: see-through, lighter while SHIFT is on, amber with the label "CAPS"
            Color keyColor = Fade(WHITE, 0.12f);
            if (strcmp(label, "SHIFT") == 0)
            {
                if (in.shift == 1) keyColor = Fade(WHITE, 0.47f);
                if (in.shift == 2) { keyColor = Color{ 200, 140, 20, 255 }; label = "CAPS"; }
            }
            DrawSoftRoundedRect(kr, radius, ColorLerp(keyColor, WHITE, FOCUS_WHITE ? a : 0.115f * a));       // 0.12 -> 0.22 visible
            if (BUTTON_FOCUS_RING && FOCUS_WHITE) DrawFocusRing(kr, radius, a);
            else if (BUTTON_FOCUS_RING)           DrawFocusEdge(kr, radius, a);
            if (strlen(label) > 1) { label = Tr(label); keySize = UiFitSize(label, keySize, (int)kr.width - 12, 12); }
            DrawTextCentered(label, (int)(kr.x + kr.width / 2.0f), (int)(kr.y + (kr.height - keySize) / 2.0f),
                keySize, ButtonInk(a));
        }
    }

    DrawBottomHints(in.padMode ? "[ARROWS] Move    [ENTER] Press key    [Type] Use real keyboard    [ESC] Cancel"
        : "[Type] Text    [ENTER] OK    [ARROWS] Use on-screen keys    [ESC] Cancel");
}
