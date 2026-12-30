#include "ui/widgets/small_keyboard.h"
#include "audio/sound.h"
#include "ui/language.h"
#include "ui/draw/ui.h"

#include <math.h>
#include <string.h>

namespace {

// Keys that are not a character
const char DEL = '\b', TAB = '\t', CAPS = '\x01', OK = '\n', SHIFT = '\x02', CLEAR = '\x03', CANCEL = '\x1b';

const int   kRows = 5, kMaxKeys = 14;
const char* kKeys[kRows] = { "`1234567890-=\b", "\tqwertyuiop[]\\", "\x01" "asdfghjkl;'\n", "\x02" "zxcvbnm,./\x02", "\x03 \x1b" };
const char* kPlain   = "`1234567890-=[]\\;',./";     // With SHIFT these turn into the sign in the same place below
const char* kShifted = "~!@#$%^&*()_+{}|:\"<>?";

// Like on a real keyboard: every row is 15 keys wide, the ones on the sides fill it
const float kKeyW = SMALL_KEY_W, kKeyH = SMALL_KEY_H, kGap = SMALL_KEY_GAP, kPad = SMALL_KEYS_PAD, kUnits = 15.0f;

// Number of keys in a row.
int KeyCount(int row) { return (int)strlen(kKeys[row]); }

// Width of a key, 1 = a normal letter. The rows have to be equally wide together.
float KeyUnits(int row, int col)
{
    const bool first = col == 0, last = col == KeyCount(row) - 1;
    switch (row)
    {
    case 0:  return last ? 2.0f : 1.0f;
    case 1:  return first || last ? 1.5f : 1.0f;
    case 2:  return first ? 1.75f : last ? 2.25f : 1.0f;
    case 3:  return first ? 2.25f : last ? 2.75f : 1.0f;
    default: return first ? 2.25f : last ? 2.75f : 10.0f;
    }
}

// Place of a key on the screen.
Rectangle KeyRect(Vector2 pos, int row, int col)
{
    float units = 0.0f;
    for (int c = 0; c < col; c++) units += KeyUnits(row, c);
    // Whole pixels on both sides, so the gaps are the same everywhere
    const float x0 = roundf(units * (kKeyW + kGap)), x1 = roundf((units + KeyUnits(row, col)) * (kKeyW + kGap)) - kGap;
    return Rectangle{ pos.x + kPad + x0, pos.y + kPad + row * (kKeyH + kGap), x1 - x0, kKeyH };
}

// What a character key writes now
char Shown(const SmallKeys& k, char key)
{
    if (key >= 'a' && key <= 'z') return k.shift != (k.caps || k.capital) ? (char)(key - 'a' + 'A') : key;
    const char* p = k.shift ? strchr(kPlain, key) : NULL;
    return p != NULL ? kShifted[p - kPlain] : key;
}

// Adds a letter to the text. false = it is full, or it would be a second space.
bool AddChar(char* text, int maxLen, char c)
{
    const int n = (int)strlen(text);
    if (n >= maxLen || (c == ' ' && (n == 0 || text[n - 1] == ' '))) return false;      // No leading or double spaces
    text[n] = c;
    text[n + 1] = '\0';
    return true;
}

// The key of the row above / below the middle of this one, or the nearest
void MoveRow(SmallKeys& k, int row)
{
    const Rectangle now = KeyRect(Vector2{ 0, 0 }, k.row, k.col);
    const float     x = now.x + now.width / 2.0f;
    float best = 100000.0f;
    int   col = 0;
    for (int c = 0; c < KeyCount(row); c++)
    {
        const Rectangle r = KeyRect(Vector2{ 0, 0 }, row, c);
        const float     d = fmaxf(fmaxf(r.x - x, x - r.x - r.width), 0.0f);
        if (d < best - 0.01f) { best = d; col = c; }
    }
    k.row = row;
    k.col = col;
}

} // namespace

// Will the next letter be a capital? At the start of words when autoCaps is on.
static bool NextIsCapital(const SmallKeys& k, const char* text)
{
    return k.autoCaps && (text[0] == '\0' || text[strlen(text) - 1] == ' ');
}

// Prepares the keyboard for typing.
void SmallKeysBegin(SmallKeys& k, const char* text, bool autoCaps)
{
    k = SmallKeys{};
    k.autoCaps = autoCaps;
    k.capital = NextIsCapital(k, text);
    while (GetCharPressed() > 0) {}
}

// Edge around the keys that is not visible in the look Boxes, to align other things with the keys.
float SmallKeysHiddenEdge() { return GetPanelStyle() == PANEL_BOXES ? kPad : 0.0f; }

// Size of the whole keyboard.
Rectangle SmallKeysRect(Vector2 pos)
{
    return Rectangle{ pos.x, pos.y, kUnits * (kKeyW + kGap) - kGap + 2.0f * kPad, kRows * (kKeyH + kGap) - kGap + 2.0f * kPad };
}

// One frame of input: moving over the keys, pressing them and typing on a real keyboard. Returns what has
// happened.
SmallKeysResult SmallKeysUpdate(SmallKeys& k, char* text, int maxLen, Vector2 pos, const Frame& f)
{
    const bool gamepad = IsGamepadAvailable(0);
    auto button = [&](int b) { return gamepad && IsGamepadButtonPressed(0, b); };

    // ----- Moving over the keys -----
    const bool left = NavLeft(), right = NavRight(), up = NavUp(), down = NavDown();
    const int  oldRow = k.row, oldCol = k.col;
    if (left && k.col > 0) k.col--;
    if (right && k.col < KeyCount(k.row) - 1) k.col++;
    if (down && k.row < kRows - 1) MoveRow(k, k.row + 1);
    if (up && k.row > 0) MoveRow(k, k.row - 1);
    else if (up && (IsKeyPressed(KEY_UP) || button(GAMEPAD_BUTTON_LEFT_FACE_UP))) return SMALL_KEYS_UP;     // Not while it is held
    if (left || right || up || down) k.pad = true;

    // ENTER presses the highlighted key, after typing on the real keyboard it is OK
    const bool enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    bool press = button(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || (enter && k.pad);
    for (int r = 0; r < kRows; r++)
        for (int c = 0; c < KeyCount(r); c++)
        {
            if (!CheckCollisionPointRec(f.mouse, KeyRect(pos, r, c))) continue;
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f || MouseClicked()) { k.row = r; k.col = c; k.pad = true; }
            if (MouseClicked()) press = true;
        }
    if (k.row != oldRow || k.col != oldCol) PlayUiSound(SND_KEY_MOVE);

    // Keys with their own button: gamepad X = delete, Y = space, LB = SHIFT, RB = TAB
    char key = press ? kKeys[k.row][k.col] : '\0';
    if (enter && !k.pad)                                                                key = OK;
    if (IsKeyPressed(KEY_ESCAPE) || button(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))            key = CANCEL;
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE) || button(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) key = DEL;
    if (IsKeyPressed(KEY_DELETE))                                                       key = CLEAR;
    if (IsKeyPressed(KEY_TAB) || button(GAMEPAD_BUTTON_RIGHT_TRIGGER_1))                key = TAB;
    if (button(GAMEPAD_BUTTON_LEFT_TRIGGER_1))                                          key = SHIFT;
    if (button(GAMEPAD_BUTTON_RIGHT_FACE_UP))                                           key = ' ';

    bool changed = false;
    switch (key)
    {
    case '\0':   break;
    case OK:     return SMALL_KEYS_OK;
    case CANCEL: return SMALL_KEYS_CANCEL;
    case TAB:    return SMALL_KEYS_TAB;
    case SHIFT:  k.shift = !k.shift; PlayUiSound(SND_KEY); break;      // For one character
    case CAPS:   k.caps = !k.caps; PlayUiSound(SND_KEY); break;
    case DEL:
    case CLEAR:
        if (text[0] == '\0') break;
        {
            size_t end = key == DEL ? strlen(text) - 1 : 0;
            while (end > 0 && ((unsigned char)text[end] & 0xC0) == 0x80) end--;     // A letter like č has more bytes
            text[end] = '\0';
        }
        changed = true;
        PlayUiSound(SND_DELETE);
        break;
    default:
        if (!AddChar(text, maxLen, Shown(k, key))) break;
        k.shift = false;
        changed = true;
        PlayUiSound(SND_KEY);
    }
    for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed())
        if (ch >= 32 && ch <= 126)
        {
            changed |= AddChar(text, maxLen, (char)ch);
            k.pad = false;
        }
        else if (ch > 160 && k.anyLetter)
        {
            int size = 0;
            const char* bytes = CodepointToUTF8(ch, &size);
            const int n = (int)strlen(text);
            if (n + size > maxLen) continue;
            memcpy(text + n, bytes, (size_t)size);
            text[n + size] = '\0';
            changed = true;
            k.pad = false;
        }
    if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V))
    {
        for (const char* c = GetClipboardText(); c != NULL && *c; c++)
            if (*c >= 32 && *c <= 126) changed |= AddChar(text, maxLen, *c);
        k.pad = false;
    }
    k.capital = NextIsCapital(k, text);
    return changed ? SMALL_KEYS_CHANGED : SMALL_KEYS_NONE;
}

static Color gKeysColor = WHITE;
// Color of the keyboard from the settings.
void  SetSmallKeysColor(Color c) { gKeysColor = c; }
// Color of the keyboard now.
Color SmallKeysColor() { return gKeysColor; }

// Draws the keyboard. "active" = false: no key is highlighted.
void SmallKeysDraw(const SmallKeys& k, Vector2 pos, float alpha, float border, bool active, float dt)
{
    static float fade[kRows][kMaxKeys] = { 0 };         // Focus of every key
    if (alpha <= 0.002f) { memset(fade, 0, sizeof(fade)); return; }

    // Everything here takes its color from the tint of the focus: changed for the keyboard only, then back
    const Color tint = FocusRingTint();
    SetFocusRingTint(gKeysColor);

    DrawPanel(SmallKeysRect(pos), alpha, border);
    for (int r = 0; r < kRows; r++)
        for (int c = 0; c < KeyCount(r); c++)
        {
            const char      key = kKeys[r][c];
            const Rectangle b = KeyRect(pos, r, c);
            const float     focus = ButtonFocus(fade[r][c], active && k.pad && r == k.row && c == k.col, dt);
            const bool      on = (key == SHIFT && k.shift) || (key == CAPS && k.caps);
            DrawPanelKey(b, on ? 0.26f : 0.1f, focus, alpha);

            const Vector2 mid = { b.x + b.width / 2.0f, b.y + b.height / 2.0f };
            const Color   ink = Fade(ButtonInk(focus), alpha);

            const char  letter[2] = { Shown(k, key), '\0' };
            const char* label = key == DEL ? "DEL" : key == ' ' ? Tr("SPACE") : key == TAB ? "TAB" : key == CAPS ? "CAPS" : key == SHIFT ? Tr("SHIFT") : key == OK ? Tr("OK") :
                key == CLEAR ? Tr("CLEAR") : key == CANCEL ? Tr("CANCEL") : letter;
            const int   size = label == letter ? SMALL_KEY_TEXT : UiFitSize(label, SMALL_KEY_WORD, (int)b.width - 12, 10);
            const float inkL = UiInkLeft(label, size);
            UiTextMiddle(label, (int)roundf(mid.x - (UiMeasure(label, size) + inkL) / 2.0f), mid.y, size, ink);
        }
    SetFocusRingTint(tint);
}
