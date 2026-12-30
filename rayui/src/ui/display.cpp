// Window size / fullscreen. Fullscreen is borderless (a window covering the monitor), so
// the monitor keeps its own resolution and switching is quick and safe.

#include "ui/display.h"
#include "ui/language.h"

#include <stdio.h>

namespace {

// By the saved number. All are exactly 16:9, so there are no black bars
const int kSizes[RESOLUTION_COUNT][2] = {
    { 1280, 720 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 },
    { 0, 0 },                                                                       // RESOLUTION_FULLSCREEN
    { 1024, 576 }, { 1152, 648 }, { 1360, 765 }, { 1440, 810 }, { 1760, 990 }, { 2048, 1152 }, { 2880, 1620 }, { 3200, 1800 },
};

// Order in the settings: from the smallest window to the largest, then fullscreen
const int kOrder[RESOLUTION_COUNT] = { 6, 7, 0, 8, 9, 1, 10, 2, 11, 3, 12, 13, 4, RESOLUTION_FULLSCREEN };

// Place of a resolution in the order shown to the user. The numbers in the settings file never change, only
// this order.
int OrderOf(int index)
{
    for (int i = 0; i < RESOLUTION_COUNT; i++) if (kOrder[i] == index) return i;
    return 0;
}

// A window size fits when it is smaller than the monitor (the title bar needs some room)
bool Fits(int index)
{
    if (index == RESOLUTION_FULLSCREEN || index == 0) return true;     // 1280 x 720 is always offered
    int monitor = GetCurrentMonitor();
    return kSizes[index][0] <= GetMonitorWidth(monitor) && kSizes[index][1] < GetMonitorHeight(monitor);
}

} // namespace

// Text of a resolution: "1600 x 900" or Fullscreen with the size of the monitor.
void ResolutionName(int index, char* out, int outSize)
{
    if (index < 0 || index >= RESOLUTION_COUNT) index = 0;
    int monitor = GetCurrentMonitor();
    if (index == RESOLUTION_FULLSCREEN)
        snprintf(out, outSize, Tr("Fullscreen (%d x %d)"), GetMonitorWidth(monitor), GetMonitorHeight(monitor));
    else
        snprintf(out, outSize, "%d x %d", kSizes[index][0], kSizes[index][1]);
}

// Next resolution to the left or right, those too big for the monitor are skipped.
int NextResolution(int index, int dir)
{
    int place = OrderOf(index);
    for (int step = 0; step < RESOLUTION_COUNT; step++)
    {
        place = (place + dir + RESOLUTION_COUNT) % RESOLUTION_COUNT;
        if (Fits(kOrder[place])) return kOrder[place];
    }
    return 0;
}

// How many resolutions fit the monitor and which of them is chosen, for the dots of the row.
int ResolutionOptions(int index, int* position)
{
    int count = 0;
    *position = 0;
    for (int i : kOrder)
    {
        if (i == index) *position = count;
        if (Fits(i)) count++;
    }
    return count;
}

// Sets the frame rate from the settings. In the background it is never unlimited, or it would slow down a
// running game.
void ApplyFrameRate(const Settings& settings)
{
    // Unlocked only while the launcher is used: in the background it would slow down a running game
    int mode = settings.frameRate;
    if (mode == FRAME_UNLOCKED && !IsWindowFocused()) mode = FRAME_60;

    static int applied = -1;
    if (mode == applied) return;
    applied = mode;

    if (mode != FRAME_VSYNC)
    {
        ClearWindowState(FLAG_VSYNC_HINT);
        SetTargetFPS(mode == FRAME_60 ? 60 : 0);        // 0 = no limit
        return;
    }
    // The monitor sets the pace. The limit is far above it and only matters when the graphics driver has
    // V-Sync switched off: the launcher must not draw thousands of pictures per second then
    SetWindowState(FLAG_VSYNC_HINT);
    int hz = GetMonitorRefreshRate(GetCurrentMonitor());
    SetTargetFPS(hz > 60 ? 2 * hz : 120);
}

// Makes the window as big as the settings say, or fullscreen.
void ApplyDisplay(const Settings& settings)
{
    int  index = (settings.resolution < RESOLUTION_COUNT) ? settings.resolution : 0;
    bool borderless = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);

    if (index == RESOLUTION_FULLSCREEN)
    {
        if (IsWindowFullscreen()) ToggleFullscreen();
        if (!borderless) ToggleBorderlessWindowed();
        return;
    }

    // Window: leave fullscreen first, then set the size and center it on the monitor
    if (IsWindowFullscreen()) ToggleFullscreen();
    if (borderless) ToggleBorderlessWindowed();
    if (IsWindowMaximized()) RestoreWindow();
    if (!Fits(index)) index = 0;

    int monitor = GetCurrentMonitor();
    int w = kSizes[index][0], h = kSizes[index][1];
    SetWindowSize(w, h);
    Vector2 origin = GetMonitorPosition(monitor);
    SetWindowPosition((int)origin.x + (GetMonitorWidth(monitor) - w) / 2,
                      (int)origin.y + (GetMonitorHeight(monitor) - h) / 2);
}
