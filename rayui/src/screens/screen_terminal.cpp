// Terminal: a plain text console for the system shell (Settings > Advanced > Terminal).
// Meant for maintenance like installing drivers; a real keyboard is expected, so there is
// no on-screen keyboard. On Windows the shell is cmd.exe (see ShellStart in platform.h).
// The shell keeps running while you are in other screens, until RayDeck closes.

#include "screens/screens.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "ui/ui.h"

#include <math.h>
#include <string>
#include <vector>

namespace {

const float kFontSize = 18.0f;
const int   kMaxLines = 3000;               // Scrollback
const int   kMaxInput = 4096;
const Rectangle kPanel = { 40, 96, SCREEN_W - 80, SCREEN_H - 96 - 60 };
const float kPad = 16.0f;

struct TerminalState
{
    bool                     started = false;
    bool                     fontLoaded = false;
    Font                     font = { 0 };
    std::vector<std::string> lines;         // Finished lines
    std::string              partial;       // Line being printed (usually the prompt)
    std::string              input;         // What the user is typing
    std::vector<std::string> history;
    int                      historyPos = 0;
    int                      scroll = 0;    // Visual lines scrolled up from the bottom
};

TerminalState gTerm;

void LoadMonoFont()
{
    if (gTerm.fontLoaded) return;
    gTerm.fontLoaded = true;

    std::vector<int> codepoints;
    for (int c = 32; c <= 126; c++)  codepoints.push_back(c);
    for (int c = 160; c <= 383; c++) codepoints.push_back(c);
    for (int c = 0x2500; c <= 0x257F; c++) codepoints.push_back(c);     // Box drawing
    codepoints.push_back(0xFFFD);

    if (FileExists(TERMINAL_FONT_PATH))
        gTerm.font = LoadFontEx(TERMINAL_FONT_PATH, 36, codepoints.data(), (int)codepoints.size());
    if (gTerm.font.texture.id == 0) gTerm.font = GetFontDefault();   // Still monospaced
    else SetTextureFilter(gTerm.font.texture, TEXTURE_FILTER_BILINEAR);
}

void AddLine(const std::string& line)
{
    gTerm.lines.push_back(line);
    if ((int)gTerm.lines.size() > kMaxLines) gTerm.lines.erase(gTerm.lines.begin(), gTerm.lines.begin() + 500);
}

// Adds shell output: \r is dropped, \n finishes a line, tabs become spaces
void AddOutput(const std::string& text)
{
    for (char c : text)
    {
        if (c == '\r') continue;
        if (c == '\n') { AddLine(gTerm.partial); gTerm.partial.clear(); }
        else if (c == '\t') gTerm.partial += "    ";
        else if ((unsigned char)c >= 32 || c < 0) gTerm.partial += c;     // Skip other control characters
    }
}

void StartShell(const char* note)
{
    if (note) AddLine(note);
    if (!ShellStart()) AddLine("[Could not start the shell]");
    gTerm.started = true;
}

// Removes the last UTF-8 character of a string
void PopUtf8(std::string& s)
{
    while (!s.empty())
    {
        unsigned char c = (unsigned char)s.back();
        s.pop_back();
        if ((c & 0xC0) != 0x80) break;      // Stop after the first byte of the character
    }
}

// Splits a line into pieces of at most "cols" characters (UTF-8 aware)
void Wrap(const std::string& line, int cols, std::vector<std::string>& out)
{
    if (line.empty()) { out.push_back(""); return; }
    size_t start = 0, i = 0;
    int    count = 0;
    while (i < line.size())
    {
        int len = 1;
        unsigned char c = (unsigned char)line[i];
        if      (c >= 0xF0) len = 4;
        else if (c >= 0xE0) len = 3;
        else if (c >= 0xC0) len = 2;
        if (count == cols) { out.push_back(line.substr(start, i - start)); start = i; count = 0; }
        i += len;
        count++;
    }
    out.push_back(line.substr(start));
}

float CharWidth() { return MeasureTextEx(gTerm.font, "M", kFontSize, 0.0f).x; }
int   Columns()   { return (int)((kPanel.width - 2 * kPad) / CharWidth()); }
int   Rows()      { return (int)((kPanel.height - 2 * kPad) / (kFontSize + 4.0f)); }

void SendLine(const std::string& line)
{
    AddLine(gTerm.partial + line);          // cmd.exe does not echo through a pipe: show it ourselves
    gTerm.partial.clear();
    ShellWrite(line + "\n");
    if (!line.empty() && (gTerm.history.empty() || gTerm.history.back() != line)) gTerm.history.push_back(line);
    gTerm.historyPos = (int)gTerm.history.size();
}

} // namespace

void OpenTerminal(App& app)
{
    LoadMonoFont();
    if (!gTerm.started) StartShell(NULL);
    gTerm.scroll = 0;
    while (GetCharPressed() > 0) {}         // Drop keys typed before this screen
    app.screen = SCREEN_TERMINAL;
    app.fade = 1.0f;
}

void TerminalShutdown(void)
{
    ShellStop();
    if (gTerm.fontLoaded && gTerm.font.texture.id != GetFontDefault().texture.id) UnloadFont(gTerm.font);
    gTerm = TerminalState();
}

void UpdateTerminalScreen(App& app, const Frame& f)
{
    (void)f;
    AddOutput(ShellRead());
    bool running = ShellRunning();
    bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);

    // Leave (the shell keeps running in the background)
    if (IsKeyPressed(KEY_ESCAPE) || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_SETTINGS;
        app.fade = 1.0f;
        return;
    }

    // Typing
    bool typed = false;
    for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed())
    {
        if (ctrl || (int)gTerm.input.size() >= kMaxInput) continue;
        int len = 0;
        const char* utf8 = CodepointToUTF8(ch, &len);
        gTerm.input.append(utf8, len);
        typed = true;
    }
    if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !gTerm.input.empty())
    {
        PopUtf8(gTerm.input);
        typed = true;
    }

    // CTRL+V pastes (several lines are sent one by one), CTRL+L clears the screen,
    // CTRL+C stops the running command by restarting the shell
    if (ctrl && IsKeyPressed(KEY_V))
    {
        std::string clip = GetClipboardText() ? GetClipboardText() : "";
        for (char c : clip)
        {
            if (c == '\r') continue;
            if (c == '\n') { if (running) SendLine(gTerm.input); gTerm.input.clear(); }
            else if ((unsigned char)c >= 32 || c < 0) gTerm.input += c;
        }
        typed = true;
    }
    if (ctrl && IsKeyPressed(KEY_L)) { gTerm.lines.clear(); gTerm.scroll = 0; }
    if (ctrl && IsKeyPressed(KEY_C))
    {
        AddLine(gTerm.partial + gTerm.input + "^C");
        gTerm.partial.clear();
        gTerm.input.clear();
        StartShell(NULL);
        typed = true;
    }

    // Command history
    if (IsKeyPressed(KEY_UP) && gTerm.historyPos > 0)
    {
        gTerm.input = gTerm.history[--gTerm.historyPos];
        typed = true;
    }
    if (IsKeyPressed(KEY_DOWN) && gTerm.historyPos < (int)gTerm.history.size())
    {
        gTerm.historyPos++;
        gTerm.input = gTerm.historyPos < (int)gTerm.history.size() ? gTerm.history[gTerm.historyPos] : "";
        typed = true;
    }

    // Run the command (or start a new shell after "exit")
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
    {
        if (running) SendLine(gTerm.input);
        else         StartShell(NULL);
        gTerm.input.clear();
        typed = true;
    }

    // Scrolling back: mouse wheel, PAGE UP / PAGE DOWN; typing jumps back to the bottom
    int page = Rows() - 2;
    float wheel = GetMouseWheelMove();
    if (wheel != 0.0f)                                                   gTerm.scroll += (int)(wheel * 3.0f);
    if (IsKeyPressed(KEY_PAGE_UP) || IsKeyPressedRepeat(KEY_PAGE_UP))     gTerm.scroll += page;
    if (IsKeyPressed(KEY_PAGE_DOWN) || IsKeyPressedRepeat(KEY_PAGE_DOWN)) gTerm.scroll -= page;
    if (typed) gTerm.scroll = 0;
    if (gTerm.scroll < 0) gTerm.scroll = 0;
}

void DrawTerminalScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.55f));

    // Header
    UiText("TERMINAL", 60, 40, 28, Fade(WHITE, 0.85f));
    UiText(ShellName(), 60 + UiMeasure("TERMINAL", 28) + 18, 48, 18, Fade(WHITE, 0.5f));
    bool running = ShellRunning();
    const char* state = running ? "Running" : "Stopped";
    UiText(state, SCREEN_W - 60 - UiMeasure(state, 18), 48, 18, running ? Color{ 90, 220, 120, 255 } : Color{ 235, 90, 80, 255 });

    // Console panel
    DrawRectangleRounded(kPanel, 0.02f, 6, Color{ 8, 8, 12, 235 });
    DrawRectangleRoundedLinesEx(kPanel, 0.02f, 6, 1.0f, Fade(WHITE, 0.15f));

    int   cols = Columns() > 0 ? Columns() : 1;
    int   rows = Rows();
    float lineH = kFontSize + 4.0f;

    // Visual lines from the bottom up: the line being typed first, then the history
    std::string current = running ? gTerm.partial + gTerm.input
                                  : std::string("[The shell has stopped - press ENTER to start a new one]");
    std::vector<std::string> visual;                // Bottom line first
    int need = rows + gTerm.scroll;
    {
        std::vector<std::string> wrapped;
        Wrap(current, cols, wrapped);
        for (int k = (int)wrapped.size() - 1; k >= 0; k--) visual.push_back(wrapped[k]);
    }
    int cursorRow = 0;                              // The cursor is on the last visual line
    int cursorCol = 0;
    {
        std::vector<std::string> wrapped;
        Wrap(current, cols, wrapped);
        cursorCol = (int)GetCodepointCount(wrapped.back().c_str());
    }
    for (int i = (int)gTerm.lines.size() - 1; i >= 0 && (int)visual.size() < need; i--)
    {
        std::vector<std::string> wrapped;
        Wrap(gTerm.lines[i], cols, wrapped);
        for (int k = (int)wrapped.size() - 1; k >= 0; k--) visual.push_back(wrapped[k]);
    }

    int maxScroll = (int)visual.size() - rows;
    int scroll = gTerm.scroll < maxScroll ? gTerm.scroll : (maxScroll > 0 ? maxScroll : 0);

    float bottomY = kPanel.y + kPanel.height - kPad - lineH;
    for (int r = 0; r < rows; r++)
    {
        int idx = r + scroll;
        if (idx >= (int)visual.size()) break;
        Color col = (idx == 0 && !running) ? Color{ 235, 160, 80, 255 } : Color{ 220, 220, 225, 255 };
        DrawTextEx(gTerm.font, visual[idx].c_str(), Vector2{ kPanel.x + kPad, bottomY - r * lineH }, kFontSize, 0.0f, col);
    }

    // Blinking block cursor
    if (running && scroll == 0 && fmodf((float)f.time, 1.0f) < 0.6f)
    {
        float cw = CharWidth();
        DrawRectangle((int)(kPanel.x + kPad + cursorCol * cw), (int)(bottomY - cursorRow * lineH + 2), (int)cw, (int)kFontSize, Fade(WHITE, 0.8f));
    }

    // Scrolled back: show how to return
    if (scroll > 0)
    {
        const char* note = "Scrolled back - type or PAGE DOWN to return";
        UiText(note, (int)(kPanel.x + kPanel.width - kPad - UiMeasure(note, 15)), (int)kPanel.y + 8, 15, Fade(WHITE, 0.6f));
    }

    DrawTextCentered("[ENTER] Run   [^][v] History   [PG UP/DN] Scroll   [CTRL+V] Paste   [CTRL+L] Clear   [CTRL+C] Stop   [ESC] Back",
        SCREEN_W / 2, SCREEN_H - 40, 17, Fade(WHITE, 0.55f));
}
