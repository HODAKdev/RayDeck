// Licenses of the libraries and assets the launcher uses. The text is read from
// LICENSES_FILE (data/licenses.txt), so it can be edited without building again:
//   "# Name"  starts a new entry (big title)
//   http...   lines are links (drawn in the accent color)
//   anything else is plain text, an empty line is a small gap

#include "screens/screens.h"
#include "audio/sound.h"
#include "ui/draw/ui.h"

#include <math.h>
#include <string>
#include <vector>

namespace {

const float kTop = SETTINGS_LIST_TOP, kBottom = SETTINGS_LIST_BOTTOM;   // Visible part of the text (config.h)
const float kTitleH = 46.0f, kLineH = 22.0f, kGapH = 12.0f;
const float kTextX = SCREEN_W / 2.0f - 380.0f + 6.0f;   // Left edge of the text: the column of the settings list (760 px wide, centered)

std::vector<std::string> gLines;
float gScroll = 0.0f;        // Target scroll position (px)
float gShown = 0.0f;         // Animated scroll position, chases gScroll

// Height of a line: empty ones are lower, titles (starting with #) higher.
float LineHeight(const std::string& line)
{
    if (line.empty()) return kGapH;
    return line[0] == '#' ? kTitleH : kLineH;
}

// Height of the whole text, for the scrolling.
float ContentHeight(void)
{
    float h = 0.0f;
    for (const std::string& l : gLines) h += LineHeight(l);
    return h;
}

} // namespace

// Reads data/licenses.txt and opens the screen. To change the text edit that file, not the code.
void OpenLicensesScreen(App& app)
{
    gLines.clear();
    char* text = LoadFileText(LICENSES_FILE);
    if (text != NULL)
    {
        std::string all = text, line;
        UnloadFileText(text);
        for (char c : all)
        {
            if (c == '\r') continue;
            if (c == '\n') { gLines.push_back(line); line.clear(); }
            else line += c;
        }
        if (!line.empty()) gLines.push_back(line);
    }
    if (gLines.empty()) gLines.push_back("Could not read " LICENSES_FILE);

    gScroll = gShown = 0.0f;
    app.screen = SCREEN_LICENSES;
    app.fade = 1.0f;
}

// Scrolling by arrows, stick and mouse wheel, and the way back.
void UpdateLicensesScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    bool up = NavUp(), down = NavDown();
    const bool back = UpdateBackButton(f, up, down, gScroll <= 0.0f, true);     // UP at the start of the text selects the arrow, LEFT anywhere

    // Scrolling: arrows / D-pad (held), stick, page keys, mouse wheel
    float speed = 0.0f;
    if (IsKeyDown(KEY_DOWN) || (gamepad && IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN))) speed += 1.0f;
    if (IsKeyDown(KEY_UP) || (gamepad && IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_UP)))     speed -= 1.0f;
    if (gamepad && fabsf(GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y)) > 0.25f) speed += GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
    gScroll += speed * 600.0f * f.dt;
    if (IsKeyPressed(KEY_PAGE_DOWN)) gScroll += kBottom - kTop - 60.0f;
    if (IsKeyPressed(KEY_PAGE_UP))   gScroll -= kBottom - kTop - 60.0f;
    if (IsKeyPressed(KEY_HOME))      gScroll = 0.0f;
    if (IsKeyPressed(KEY_END))       gScroll = 1e9f;
    gScroll -= MouseWheel() * 60.0f;

    float maxScroll = fmaxf(ContentHeight() - (kBottom - kTop), 0.0f);
    gScroll = fminf(fmaxf(gScroll, 0.0f), maxScroll);
    float oldShown = gShown;
    gShown += (gScroll - gShown) * fminf(f.dt * 14.0f, 1.0f);
    ParticlesParallax(0.0f, gShown - oldShown);                 // Particles follow the text a little

    if (back)
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_SETTINGS;
        app.fade = 1.0f;
    }
}

// Draws the lines that are visible now with a scroll bar.
void DrawLicensesScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    DrawBackButton();
    float y = kTop - gShown;
    for (const std::string& line : gLines)
    {
        float h = LineHeight(line);
        // Lines fade out before the top and bottom end of the scroll bar
        float top = (!line.empty() && line[0] == '#') ? y + SECTION_TITLE_Y : y;     // Titles are drawn lower in their line
        float vis = ScrollFade(top, y + h, gShown, fmaxf(ContentHeight() - (kBottom - kTop), 0.0f));
        if (vis > 0.0f && !line.empty())
        {
            if (line[0] == '#')
            {
                const char* title = line.c_str() + 1;
                while (*title == ' ') title++;
                UiText(title, (int)kTextX, (int)(y + SECTION_TITLE_Y), 26, Fade(UiTextInk(), vis));
            }
            else if (line.compare(0, 4, "http") == 0)
                UiText(line.c_str(), (int)kTextX, (int)y, 16, Fade(Color{ 120, 190, 255, 255 }, 0.9f * vis));
            else
                UiText(line.c_str(), (int)kTextX, (int)y, 16, Fade(UiTextInkSmall(), 0.65f * vis));
        }
        y += h;
    }

    // Scroll bar next to the text when it is longer than the screen (like the settings)
    DrawScrollBar(SCROLLBAR_X, SCROLLBAR_TOP, kBottom, kBottom - kTop, ContentHeight(), gShown);

    DrawBottomHints(BackHints("[^][v] Scroll    [ESC] Back"));
}
