// System info: hardware and software of the computer, read-only, in the style of the
// settings (sections, rows with a label, a short description and the value on the right).
// Opened from Settings > About > System info. The values that change (free memory,
// uptime, battery, window size) are read again every second.

#include "screens/screens.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "ui/ui.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace {

const float kRowH = 66.0f, kRowGap = 12.0f, kHeaderH = 44.0f;   // Same as the settings list

struct InfoRow
{
    int         section;        // Index into kSections
    std::string label, sub, value;
};

const char* kSections[] = { "HARDWARE", "SOFTWARE", "DISPLAY" };

std::vector<InfoRow> gRows;
int    gSel = 0;
float  gScroll = 0.0f;
double gReadTime = -10.0;       // When the rows were read (refreshed every second)

// Static values read once when the screen opens (they need no refresh)
std::string gOs, gCpu, gGpu, gGl;
int         gThreads = 0;

std::string Format(const char* fmt, ...)
{
    char buffer[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    return buffer;
}

void ReadRows(void)
{
    gRows.clear();

    // --- Hardware ---------------------------------------------------------------
    gRows.push_back({ 0, "Processor", Format("%d threads", gThreads), gCpu });
    gRows.push_back({ 0, "Graphics", IsIntegratedGpu(gGpu) ? "Integrated graphics (iGPU)" : "Dedicated graphics card", gGpu });

    double total = 0.0, freeGB = 0.0;
    if (GetMemoryInfo(total, freeGB))
        gRows.push_back({ 0, "Memory", Format("%.1f GB free", freeGB), Format("%.1f GB", total) });
    if (GetDiskInfo(total, freeGB))
        gRows.push_back({ 0, "Storage", Format("%.0f GB free on the drive of the launcher", freeGB), Format("%.0f GB", total) });

    int  percent = 0;
    bool charging = false;
    if (GetBatteryStatus(percent, charging))
        gRows.push_back({ 0, "Battery", charging ? "Charging" : "On battery", Format("%d%%", percent) });

    // --- Software ---------------------------------------------------------------
    gRows.push_back({ 1, "Operating system", "Windows version and build", gOs });

    int up = (int)GetUptimeSeconds();
    gRows.push_back({ 1, "Uptime", "Time since the computer started",
        up >= 86400 ? Format("%dd %dh %dm", up / 86400, up / 3600 % 24, up / 60 % 60) : Format("%dh %dm", up / 3600, up / 60 % 60) });

    gRows.push_back({ 1, "OpenGL", "Graphics driver used for drawing", gGl });
    gRows.push_back({ 1, "raylib", "Library for the graphics, input and sound", RAYLIB_VERSION });
    gRows.push_back({ 1, WINDOW_NAME, "Version of the launcher, built " __DATE__, "Version " APP_VERSION });

    // --- Display ----------------------------------------------------------------
    int monitor = GetCurrentMonitor();
    gRows.push_back({ 2, "Monitor", GetMonitorName(monitor),
        Format("%d x %d  %d Hz", GetMonitorWidth(monitor), GetMonitorHeight(monitor), GetMonitorRefreshRate(monitor)) });
    gRows.push_back({ 2, "Window", IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Fullscreen" : "Size of the launcher window",
        Format("%d x %d", GetScreenWidth(), GetScreenHeight()) });
    gRows.push_back({ 2, "Frame rate", "Frames drawn per second", Format("%d FPS", GetFPS()) });
}

// Top of row i inside the list: every new section adds its title height
float RowY(int i)
{
    float y = 0.0f;
    for (int k = 0; k <= i; k++)
    {
        if (k == 0 || gRows[k].section != gRows[k - 1].section) y += kHeaderH;
        if (k < i) y += kRowH + kRowGap;
    }
    return y;
}

float ContentHeight(void) { return gRows.empty() ? 0.0f : RowY((int)gRows.size() - 1) + kRowH + 8.0f; }
float MaxScroll(void) { return fmaxf(ContentHeight() - (SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP), 0.0f); }

Rectangle RowRect(int i)
{
    return Rectangle{ SCREEN_W / 2.0f - 380.0f, SETTINGS_LIST_TOP + RowY(i) - gScroll, 760.0f, kRowH };
}

bool FirstOfSection(int i) { return i == 0 || gRows[i].section != gRows[i - 1].section; }

} // namespace

void OpenSysInfoScreen(App& app)
{
    gOs = GetOsName();
    gCpu = GetCpuName();
    gGpu = GetGpuName();
    gGl = GetGlVersion();
    gThreads = GetCpuThreads();
    ReadRows();
    gReadTime = GetTime();
    gSel = 0;
    gScroll = 0.0f;
    app.screen = SCREEN_SYSINFO;
    app.fade = 1.0f;
}

void UpdateSysInfoScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    if (f.time - gReadTime >= 1.0) { ReadRows(); gReadTime = f.time; }     // Live values
    int count = (int)gRows.size();

    bool up = NavUp();                  // Held arrows repeat
    bool down = NavDown();
    int  oldSel = gSel;
    if (up && gSel > 0)          gSel--;
    if (down && gSel < count - 1) gSel++;
    if (gSel >= count) gSel = count - 1;
    if (gSel != oldSel) PlayUiSound(SND_MOVE);

    // Scroll so the highlighted row is clear of the fade (same rules as the settings)
    float viewH = SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP;
    float rowY = SETTINGS_LIST_TOP + RowY(gSel);
    float selTop = (FirstOfSection(gSel) ? rowY - kHeaderH : rowY - 6.0f - SECTION_TITLE_Y) - SETTINGS_LIST_TOP - SCROLL_FADE;
    float selBottom = rowY + kRowH + 6.0f + SCROLL_FADE - SETTINGS_LIST_TOP;
    float target = gScroll;
    if (selTop < target)            target = selTop;
    if (selBottom > target + viewH) target = selBottom - viewH;
    target = fminf(fmaxf(target, 0.0f), MaxScroll());
    float oldScroll = gScroll;
    gScroll += (target - gScroll) * (1.0f - expf(-f.dt * 14.0f));
    if (fabsf(target - gScroll) < 0.2f) gScroll = target;
    ParticlesParallax(0.0f, gScroll - oldScroll);

    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_SETTINGS;
        app.fade = 1.0f;
    }
}

void DrawSysInfoScreen(const App& app, const Frame& f)
{
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);

    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));
    UiText("SYSTEM INFO", 60, 40, 28, Fade(WHITE, 0.8f));

    for (int i = 0; i < (int)gRows.size(); i++)
    {
        const InfoRow& row = gRows[i];
        Rectangle      rr = RowRect(i);

        // Section title above the first row of a section
        if (FirstOfSection(i))
        {
            float ty = rr.y - kHeaderH + SECTION_TITLE_Y;
            float tvis = ScrollFade(ty, ty + 17.0f, gScroll, MaxScroll());
            if (tvis > 0.0f) UiText(kSections[row.section], (int)rr.x + 6, (int)ty, 17, Fade(WHITE, 0.65f * tvis));
        }

        float vis = ScrollFade(rr.y, rr.y + rr.height, gScroll, MaxScroll());
        if (vis <= 0.0f) continue;

        bool  sel = (i == gSel);
        const bool dark = sel && SETTINGS_ROW_WHITE;            // Dark text on a white row
        Color mainColor = Fade(dark ? Color{ 20, 20, 40, 255 } : WHITE, vis);
        Color dimColor = dark ? Fade(Color{ 70, 70, 100, 255 }, vis) : Fade(WHITE, 0.6f * vis);

        const float radius = 0.1f * rr.height;          // Round corners, the ring follows them
        static float focusAnim[256] = { 0 };            // The see-through highlight fades, the white one jumps with its text
        float focus = ButtonFocus(focusAnim[i % 256], sel, f.dt);
        if (SETTINGS_ROW_WHITE) focus = sel ? 1.0f : 0.0f;
        if (BUTTON_FOCUS_RING) DrawFocusRing(rr, radius, vis * focus);       // The same ring as the buttons and the game tiles
        else if (sel)
            DrawRectangleRounded(Rectangle{ rr.x - 6, rr.y - 6, rr.width + 12, rr.height + 12 },
                0.2f, 8, Fade(WHITE, (0.15f + 0.15f * pulse) * vis));
        DrawSoftRoundedRect(rr, radius, Fade(WHITE, (0.12f + (SETTINGS_ROW_WHITE ? 0.88f : 0.1f) * focus) * vis));

        UiText(row.label.c_str(), (int)rr.x + 30, (int)rr.y + 12, 26, mainColor);
        UiText(row.sub.c_str(), (int)rr.x + 30, (int)rr.y + 42, 16, dimColor);

        // Value on the right; long ones (CPU / GPU names) get a smaller font
        int labelRight = (int)rr.x + 30 + UiMeasure(row.label.c_str(), 26) + 40;
        int size = UiFitSize(row.value.c_str(), 24, (int)(rr.x + rr.width - 30) - labelRight, 14);
        int valueW = UiMeasure(row.value.c_str(), size);
        UiText(row.value.c_str(), (int)(rr.x + rr.width - 30 - valueW), (int)(rr.y + (rr.height - size) / 2.0f), size, mainColor);
    }

    DrawScrollBar(SCROLLBAR_X, SCROLLBAR_TOP, SETTINGS_LIST_BOTTOM, SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP,
        ContentHeight(), gScroll);

    DrawBottomHints("[^][v] Move    [ESC] Back");
}
