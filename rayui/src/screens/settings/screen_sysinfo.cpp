// System info: hardware and software of the computer, read-only, in the style of the
// settings (sections, rows with a label, a short description and the value on the right).
// Opened from Settings > About > System info. The values that change (free memory,
// uptime, battery, window size) are read again every second.

#include "core/storage.h"
#include "screens/screens.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "ui/layout.h"
#include "ui/draw/menu_icons.h"
#include "ui/widgets/topbar.h"
#include "ui/draw/ui.h"
#include "ui/language.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace {

const float kRowGap = 12.0f, kHeaderH = SECTION_HEADER_H;   // Same as the settings list

struct InfoRow
{
    int         section;        // Index into kSections
    int         icon;           // MenuIcon
    std::string label, sub, value;
};

const char* kSections[] = { "Hardware", "Software", "Display" };

std::vector<InfoRow> gRows;
int    gSel = 0;
float  gScroll = 0.0f;
double gReadTime = -10.0;       // When the rows were read (refreshed every second)

// Static values read once when the screen opens (they need no refresh)
std::string gOs, gCpu, gGpu, gGl;
int         gThreads = 0;

// Text put together like printf, as std::string.
std::string Format(const char* fmt, ...)
{
    char buffer[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    return buffer;
}

// Makes all the rows of the screen. Add another row here with gRows.push_back (section, icon, name, small text,
// value).
void ReadRows(void)
{
    gRows.clear();

    // --- Hardware ---------------------------------------------------------------
    gRows.push_back({ 0, MI_CPU, Tr("Processor"), Format(Tr("%d threads"), gThreads), gCpu });
    gRows.push_back({ 0, MI_GPU, Tr("Graphics"), IsIntegratedGpu(gGpu) ? Tr("Integrated graphics (iGPU)") : Tr("Dedicated graphics card"), gGpu });

    double total = 0.0, freeGB = 0.0;
    if (GetMemoryInfo(total, freeGB))
        gRows.push_back({ 0, MI_MEMORY, Tr("Memory"), Format(Tr("%.1f GB free"), freeGB), Format("%.1f GB", total) });
    if (GetDiskInfo(total, freeGB))
        gRows.push_back({ 0, MI_DISK, Tr("Storage"), Format(Tr("%.0f GB free on the drive of the launcher"), freeGB), Format("%.0f GB", total) });

    int  percent = 0;
    bool charging = false;
    if (GetBatteryStatus(percent, charging))
        gRows.push_back({ 0, MI_BATTERY_0 + BatteryLevel(percent), Tr("Battery"), charging ? Tr("Charging") : Tr("On battery"), Format("%d%%", percent) });

    // --- Software ---------------------------------------------------------------
    gRows.push_back({ 1, MI_PANES, Tr("Operating system"), Tr("Windows version and build"), gOs });

    int up = (int)GetUptimeSeconds();
    gRows.push_back({ 1, MI_CLOCK, Tr("Uptime"), Tr("Time since the computer started"),
        up >= 86400 ? Format(Tr("%dd %dh %dm"), up / 86400, up / 3600 % 24, up / 60 % 60) : Format(Tr("%dh %dm"), up / 3600, up / 60 % 60) });

    gRows.push_back({ 1, MI_CUBE, "OpenGL", Tr("Graphics driver used for drawing"), gGl });
    gRows.push_back({ 1, MI_CODE, "raylib", Tr("Library for the graphics, input and sound"), RAYLIB_VERSION });
    gRows.push_back({ 1, MI_GAMEPAD, WINDOW_NAME, Format(Tr("Version of the launcher, built %s"), __DATE__), Format(Tr("Version %s"), APP_VERSION) });

    // --- Display ----------------------------------------------------------------
    int monitor = GetCurrentMonitor();
    gRows.push_back({ 2, MI_MONITOR, Tr("Monitor"), GetMonitorName(monitor),
        Format("%d x %d  %d Hz", GetMonitorWidth(monitor), GetMonitorHeight(monitor), GetMonitorRefreshRate(monitor)) });
    gRows.push_back({ 2, MI_WINDOW, Tr("Window"), IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? Tr("Fullscreen") : Tr("Size of the launcher window"),
        Format("%d x %d", GetScreenWidth(), GetScreenHeight()) });
    gRows.push_back({ 2, MI_GAUGE, Tr("Frame rate"), Tr("Frames drawn per second"), Format("%d FPS", GetFPS()) });
}

// Top of row i inside the list: every new section adds its title height
float RowY(int i)
{
    float y = 0.0f;
    for (int k = 0; k <= i; k++)
    {
        if (k == 0 || gRows[k].section != gRows[k - 1].section) y += kHeaderH;
        if (k < i) y += SettingsRowH() + kRowGap;
    }
    return y;
}

// Top of a row in the list that is not scrolled.
float RowTop(int i) { return SETTINGS_LIST_TOP + RowY(i); }
// Where the list has to scroll to so that the row "sel" is visible.
float ScrollFor(int sel, float scroll) { return ListScrollTarget(sel, scroll, SettingsRowH(), RowTop); }
// The furthest the list can scroll.
float MaxScroll(void) { return gRows.empty() ? 0.0f : ScrollFor((int)gRows.size() - 1, 0.0f); }

// Place of a row on the screen with the present scrolling.
Rectangle RowRect(int i)
{
    return Rectangle{ SCREEN_W / 2.0f - 380.0f, SETTINGS_LIST_TOP + RowY(i) - gScroll, 760.0f, SettingsRowH() };
}

// Is this the first row of its section? Then a title is above it.
bool FirstOfSection(int i) { return i == 0 || gRows[i].section != gRows[i - 1].section; }

} // namespace

// Reads what does not change (names of the parts) once and opens the screen.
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

// Moving over the rows. The values are read again every second.
void UpdateSysInfoScreen(App& app, const Frame& f)
{
    if (f.time - gReadTime >= 1.0) { ReadRows(); gReadTime = f.time; }     // Live values
    int count = (int)gRows.size();

    bool up = NavUp();                  // Held arrows repeat
    bool down = NavDown();
    const bool back = UpdateBackButton(f, up, down, gSel <= 0, true);
    int  oldSel = gSel;
    if (up && gSel > 0)          gSel--;
    if (down && gSel < count - 1) gSel++;
    if (gSel >= count) gSel = count - 1;
    if (gSel != oldSel) PlayUiSound(SND_MOVE);

    // Scroll so the highlighted row is clear of the fade (same rules as the settings)
    float target = count > 0 ? ScrollFor(gSel, gScroll) : 0.0f;
    float oldScroll = gScroll;
    gScroll += (target - gScroll) * (1.0f - expf(-f.dt * 14.0f));
    if (fabsf(target - gScroll) < 0.2f) gScroll = target;
    ParticlesParallax(0.0f, gScroll - oldScroll);

    if (back)
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_SETTINGS;
        app.fade = 1.0f;
    }
}

// Draws the rows with the titles of the sections.
void DrawSysInfoScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, SETTINGS_SHADE));
    BlurScreen(GetBlur(app.settings));     // For the rows
    DrawBackButton();

    for (int i = 0; i < (int)gRows.size(); i++)
    {
        const InfoRow& row = gRows[i];
        Rectangle      rr = RowRect(i);

        // Section title above the first row of a section; the one on top stays there while its rows scroll
        if (FirstOfSection(i))
        {
            int last = i;
            while (last + 1 < (int)gRows.size() && gRows[last + 1].section == row.section) last++;
            float ty = rr.y - kHeaderH;
            float tvis = ListTitleFade(ty, rr.y + rr.height, RowRect(last).y);
            if (tvis > 0.0f) UiTextEdge(TrUpper(kSections[row.section]).c_str(), rr.x, (int)(ty + SECTION_TITLE_Y), 17, Fade(UiTextInk(), 0.65f * tvis));
        }

        float vis = ListRowFade(rr.y, rr.y + rr.height);
        if (vis <= 0.0f) continue;

        bool  sel = (i == gSel && !BackSelected());
        const bool dark = sel && FOCUS_WHITE;            // Dark text on a white row
        Color mainColor = Fade(dark ? Color{ 20, 20, 40, 255 } : UiTextInk(), vis);
        Color dimColor = dark ? Fade(Color{ 70, 70, 100, 255 }, vis) : Fade(UiTextInkSmall(), 0.6f * vis);

        const float radius = 0.1f * rr.height;          // Round corners, the ring follows them
        static float focusAnim[256] = { 0 };            // The see-through highlight fades, the white one jumps with its text
        float focus = ButtonFocus(focusAnim[i % 256], sel, f.dt);
        if (FOCUS_WHITE) focus = sel ? 1.0f : 0.0f;
        DrawRowBox(rr, radius, focus, vis);

        const RowStyle st = GetRowStyle(rr.height);
        const int textX = (int)rr.x + st.textX;
        if (SETTINGS_ICONS)                             // Same place and size as in the settings
        {
            DrawMenuIcon(row.icon, Vector2{ rr.x + st.iconX, rr.y + rr.height / 2.0f }, st.icon, mainColor);
        }
        UiTextEdge(row.label.c_str(), (float)textX, (int)rr.y + st.labelY, st.label, mainColor);
        UiTextEdge(row.sub.c_str(), (float)textX, (int)rr.y + st.subY, st.sub, dimColor);

        // Value on the right; long ones (CPU / GPU names) get a smaller font
        int labelRight = textX + UiMeasure(row.label.c_str(), st.label) + 40;
        int size = UiFitSize(row.value.c_str(), st.value, (int)(rr.x + rr.width - SETTINGS_ROW_PAD) - labelRight, 14);
        UiTextRight(row.value.c_str(), rr.x + rr.width - SETTINGS_ROW_PAD, rr.y + rr.height / 2.0f, size, mainColor);
    }

    DrawListScrollBar(SettingsRowH(), kRowGap, gScroll, MaxScroll());

    DrawBottomHints(BackHints("[^][v] Move    [ESC] Back"));
}
