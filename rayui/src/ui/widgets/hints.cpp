// Hint bar at the bottom of the screens ("[ESC] Back    [ENTER] Select"). Every [KEY] is
// drawn as a key icon from data/icons/inputs, for the device used last: keyboard keys, or
// Xbox controller buttons once a gamepad button is pressed.
//
// A token can name its gamepad button after a "|": "[F|button_y] Favorite" shows the F key on
// the keyboard and the Xbox Y button on the gamepad ("button_y" = xbox_button_y.png...).
// "[|menu] Settings": only on the gamepad, there is no key for it.
// Without "|" the usual button is used (ESC = B, ENTER = A, arrows = D-pad, TAB = RB).
// A hint whose key has no gamepad button ("[F11] Fullscreen", "[0-9] Type") is left out
// while the gamepad is used. Hints are separated by two or more spaces.

#include "ui/draw/ui.h"
#include "ui/language.h"

#include <ctype.h>
#include <math.h>
#include <map>
#include <string>
#include <vector>

namespace {

bool gGamepadUsed = false;

// Keyboard icon for a token: keyboard_<name>.png, "" = no icon (stays text)
std::string KeyboardIcon(const std::string& key)
{
    static const std::map<std::string, std::string> names = {
        { "ESC", "escape" }, { "ENTER", "enter" }, { "TAB", "tab" }, { "SPACE", "space" },
        { "BACKSPACE", "backspace" }, { "F11", "f11" }, { "CTRL", "ctrl" }, { "SHIFT", "shift" },
        { "<", "arrow_left" }, { ">", "arrow_right" }, { "^", "arrow_up" }, { "v", "arrow_down" },
        { "ARROWS", "arrows_all" }, { "Type", "keyboard" }, { "0-9", "keyboard" },      // The whole keyboard (keyboard.png)
    };
    auto it = names.find(key);
    if (it != names.end()) return it->second;
    if (key.size() == 1 && isalnum((unsigned char)key[0]))         // keyboard_a.png ... keyboard_9.png
        return std::string(1, (char)tolower((unsigned char)key[0]));
    return "";
}

// Usual Xbox button for a key: xbox_<name>.png, "" = none (the hint is left out)
std::string XboxIcon(const std::string& key)
{
    static const std::map<std::string, std::string> names = {
        { "ESC", "button_b" }, { "BACKSPACE", "button_b" }, { "ENTER", "button_a" }, { "SPACE", "button_a" },
        { "<", "dpad_horizontal" }, { ">", "dpad_horizontal" }, { "^", "dpad_vertical" }, { "v", "dpad_vertical" },
        { "ARROWS", "dpad_all" }, { "<>", "dpad_horizontal" }, { "^v", "dpad_vertical" }, { "TAB", "rb" },
    };
    auto it = names.find(key);
    return it != names.end() ? it->second : "";
}

// Loaded once per file (outline or filled as chosen in config.h); NULL = file missing
const Texture2D* LoadIcon(const std::string& dir, const std::string& name)
{
    static std::map<std::string, Texture2D> cache;
    std::string base = dir + "/" + name;
    auto it = cache.find(base);
    if (it == cache.end())
    {
        std::string path = base + (HINT_ICONS_OUTLINE ? "_outline.png" : ".png");
        if (!FileExists(path.c_str())) path = base + ".png";        // Some icons have no outline version
        Texture2D tex = { 0 };
        if (FileExists(path.c_str()))
        {
            tex = LoadTexture(path.c_str());
            GenTextureMipmaps(&tex);
            SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
        }
        it = cache.emplace(base, tex).first;
    }
    return it->second.id != 0 ? &it->second : NULL;
}

// Icon of a token for the current device. "hide" = the hint has no button on it
const Texture2D* TokenIcon(const std::string& token, bool& hide)
{
    size_t bar = token.find('|');
    std::string key = token.substr(0, bar);
    if (!gGamepadUsed)
    {
        if (key.empty()) { hide = true; return NULL; }
        std::string name = KeyboardIcon(key);
        return name.empty() ? NULL : LoadIcon(HINT_KEYBOARD_ICONS_DIR, name == "keyboard" ? name : "keyboard_" + name);
    }
    std::string pad = (bar != std::string::npos) ? token.substr(bar + 1) : XboxIcon(key);
    if (pad.empty() || pad == "-") { hide = true; return NULL; }
    if (pad.compare(0, 6, "button") != 0 && (pad == "a" || pad == "b" || pad == "x" || pad == "y" ||
        pad == "menu" || pad == "view" || pad == "back" || pad == "start"))
        pad = "button_" + pad;                                       // "y" -> xbox_button_y.png
    return LoadIcon(HINT_XBOX_ICONS_DIR, "xbox_" + pad);
}

// One piece of a hint: an icon, or a text
struct Piece
{
    const Texture2D* icon;
    std::string      text;
};

// Text of a hint in the chosen language, with the spaces around it as they were
std::string TrHint(const std::string& s)
{
    const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    if (a == std::string::npos) return s;
    return s.substr(0, a) + Tr(s.substr(a, b - a + 1).c_str()) + s.substr(b + 1);
}

// Pieces of one hint ("[ENTER] / [<][>] Change"); false when it is hidden on the gamepad
bool SplitHint(const std::string& s, std::vector<Piece>& out)
{
    std::string pending;
    const Texture2D* last = NULL;
    size_t i = 0;
    while (i < s.size())
    {
        size_t close = (s[i] == '[') ? s.find(']', i) : std::string::npos;
        if (close != std::string::npos)
        {
            bool hide = false;
            const Texture2D* icon = TokenIcon(s.substr(i + 1, close - i - 1), hide);
            if (hide) return false;
            if (icon != NULL)
            {
                if (!pending.empty()) { out.push_back({ NULL, TrHint(pending) }); pending.clear(); last = NULL; }
                if (icon != last) out.push_back({ icon, "" });      // "[<][>]" on the gamepad = one D-pad
                last = icon;
                i = close + 1;
                continue;
            }
        }
        pending += s[i++];
        if (s[i - 1] != ' ') last = NULL;
    }
    if (!pending.empty()) out.push_back({ NULL, TrHint(pending) });
    return true;
}

} // namespace

// Finds out whether the keyboard or the gamepad was used last, the hints show its buttons.
void UpdateInputDevice(void)
{
#if HINT_ICONS_FORCE
    gGamepadUsed = (HINT_ICONS_FORCE == 2);    // Debug switch in config.h
    return;
#endif
    // At start: gamepad icons if a gamepad is connected
    static bool started = false;
    if (!started) { started = true; gGamepadUsed = IsGamepadAvailable(0); }

    // Any gamepad button or a pushed stick: gamepad. Any key: keyboard.
    if (IsGamepadAvailable(0))
    {
        if (GetGamepadButtonPressed() != GAMEPAD_BUTTON_UNKNOWN) gGamepadUsed = true;
        for (int axis = 0; axis < 2; axis++)
            if (fabsf(GetGamepadAxisMovement(0, axis)) > 0.5f) gGamepadUsed = true;
    }
    for (int key = KEY_SPACE; key <= KEY_KB_MENU; key++)
        if (IsKeyPressed(key)) { gGamepadUsed = false; break; }
}

// Was the gamepad used last?
bool GamepadUsed(void) { return gGamepadUsed; }

namespace {

// All pieces of a hint bar text; hints are separated by 2+ spaces, the hidden ones are
// left out together with their gap
void BuildPieces(const char* text, std::vector<Piece>& pieces)
{
    // On the gamepad "[<][>]" / "[^][v]" are one D-pad picture with both directions
    std::string s = text;
    if (gGamepadUsed)
    {
        for (size_t p; (p = s.find("[<][>]")) != std::string::npos; ) s.replace(p, 6, "[<>]");
        for (size_t p; (p = s.find("[^][v]")) != std::string::npos; ) s.replace(p, 6, "[^v]");
    }
    size_t pos = 0;
    bool   first = true;
    while (pos < s.size())
    {
        size_t gap = s.find("  ", pos);
        size_t end = (gap == std::string::npos) ? s.size() : gap;
        size_t next = end;
        while (next < s.size() && s[next] == ' ') next++;

        std::vector<Piece> hint;
        if (end > pos && SplitHint(s.substr(pos, end - pos), hint))
        {
            if (!first) pieces.push_back({ NULL, "    " });
            pieces.insert(pieces.end(), hint.begin(), hint.end());
            first = false;
        }
        pos = next;
    }
}

// The key drawing fills about 3/4 of the icon picture, so the icon is drawn larger than
// the text to make the key itself about as tall as the letters
float IconSize(int fontSize) { return fontSize * 1.6f; }
float IconOverlap(int fontSize) { return IconSize(fontSize) * 0.12f; }  // Empty border of the picture
float IconGap(int fontSize) { return fontSize * 0.25f; }                // Between two keys ([<][>])

// Width of a hint with its icons.
float PiecesWidth(const std::vector<Piece>& pieces, int fontSize)
{
    float width = 0.0f;
    for (size_t i = 0; i < pieces.size(); i++)
    {
        if (pieces[i].icon && i > 0 && pieces[i - 1].icon) width += IconGap(fontSize);
        width += pieces[i].icon ? IconSize(fontSize) - 2.0f * IconOverlap(fontSize)
                                : (float)UiMeasure(pieces[i].text.c_str(), fontSize);
    }
    return width;
}

// Draws the pieces starting at x, all centered on the line "middle"
void DrawPieces(const std::vector<Piece>& pieces, float x, float middle, int fontSize, Color color)
{
    float iconSize = IconSize(fontSize), overlap = IconOverlap(fontSize);
    for (size_t i = 0; i < pieces.size(); i++)
    {
        const Piece& p = pieces[i];
        if (p.icon)
        {
            if (i > 0 && pieces[i - 1].icon) x += IconGap(fontSize);
            DrawTexturePro(*p.icon, Rectangle{ 0, 0, (float)p.icon->width, (float)p.icon->height },
                Rectangle{ x - overlap, middle - iconSize / 2.0f, iconSize, iconSize }, Vector2{ 0, 0 }, 0.0f, color);
            x += iconSize - 2.0f * overlap;
        }
        else
        {
            UiTextMiddle(p.text.c_str(), (int)x, middle, fontSize, color);   // Letters centered on the icons
            x += UiMeasure(p.text.c_str(), fontSize);
        }
    }
}

} // namespace

// Draws hints in the middle of a place. "[F|button_y] Favorite": the key, the button of the gamepad and the
// text.
void DrawHintBar(const char* text, int centerX, int y, int fontSize, Color color)
{
    std::vector<Piece> pieces;
    BuildPieces(text, pieces);
    DrawPieces(pieces, centerX - PiecesWidth(pieces, fontSize) / 2.0f, y + fontSize * 0.55f, fontSize, color);
}

// 0 = hidden .. 1 = shown (Settings > Controls > Button hints); -1 = not set yet
static float gHintsShown = -1.0f;
static float gStripShown = -1.0f;       // The same for the dark strip behind them (Hints background)

// Moves a value softly to 0 or 1.
static void FadeTo(float& shown, bool on, float dt)
{
    float target = on ? 1.0f : 0.0f;
    if (shown < 0.0f) shown = target;                       // Program start: no fade
    shown += (target - shown) * (1.0f - expf(-14.0f * dt));
    if (fabsf(target - shown) < 0.01f) shown = target;
}

// Turns the hints and their dark strip on or off by the settings.
void SetBottomHintsVisible(bool on, bool strip, float dt)
{
    FadeTo(gHintsShown, on, dt);
    FadeTo(gStripShown, strip, dt);
}

static float gHintsFade = 1.0f;
// Hides the hints for a while, 0 = hidden .. 1. For menus over a screen.
void SetBottomHintsFade(float alpha) { gHintsFade = alpha; }

// Hints in the right corner at the bottom, the same place on all screens.
void DrawBottomHints(const char* text, float alpha)
{
    alpha *= gHintsFade;
    if (gHintsShown >= 0.0f) alpha *= gHintsShown;
    if (alpha <= 0.0f) return;

    // Dark strip at the bottom: from transparent to slightly black
    const float stripH = 110.0f;
    DrawRectangleGradientV(0, (int)(SCREEN_H - stripH), SCREEN_W, (int)stripH,
        Fade(BLACK, 0.0f), Fade(BLACK, 0.6f * alpha * fabsf(gStripShown)));

    // Hints in the bottom-right corner
    int fontSize = 18;
    std::vector<Piece> pieces;
    BuildPieces(text, pieces);
    float right = SCREEN_W - 60.0f;     // Same right margin as the clock and the rest of the UI
    while (fontSize > 12 && PiecesWidth(pieces, fontSize) > right - 60.0f) fontSize--;      // Long words of another language
    DrawPieces(pieces, right - PiecesWidth(pieces, fontSize), SCREEN_H - 30.0f, fontSize, Fade(WHITE, 0.7f * alpha));
}
