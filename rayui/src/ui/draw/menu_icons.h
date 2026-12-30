#pragma once
// Shapes of the icons in the windows of the top bar (quick_panel.cpp) and in the settings: distance from the middle line of
// the strokes, on a 24 x 24 grid with 0, 0 in the middle (y down). Strokes are 2 wide with round ends.
#include <math.h>

// The first ones in the order of the items of the power menu
enum MenuIcon { MI_PROFILE, MI_SLEEP, MI_RESTART, MI_SHUTDOWN, MI_CLOSE, MI_VOLUME, MI_NOTE, MI_WIFI, MI_WIFI_1, MI_WIFI_2, MI_LOCK, MI_SLIDERS,     // All waves, only one, two
    MI_WIRED, MI_GEAR,
    MI_BATTERY, MI_BATTERY_0, MI_BATTERY_4 = MI_BATTERY_0 + 4,     // Empty; with the bar of the charge, 0 .. 4 (BatteryLevel)
    MI_GAUGE, MI_LEAF, MI_BOLT,
    // Settings
    MI_CLOCK, MI_CALENDAR, MI_DROP, MI_SPARKLE, MI_TEXT, MI_IMAGE, MI_TILES, MI_CARD, MI_FOCUS, MI_CONTRAST, MI_BORDER, MI_BUBBLES, MI_LAYERS, MI_SUN,
    MI_MONITOR, MI_FORWARD, MI_KEYBOARD, MI_BAG, MI_PENCIL, MI_TRASH, MI_INFO, MI_DOCUMENT, MI_BACK, MI_HEIGHT, MI_GLASS, MI_ROWS, MI_DISC, MI_GLOBE,
    // System info
    MI_CPU, MI_GPU, MI_MEMORY, MI_DISK, MI_PANES, MI_CUBE, MI_CODE, MI_GAMEPAD, MI_WINDOW, MI_SYNC,
    MI_SEARCH,          // Main menu
    MI_NEXT,            // Pictures of the game over the whole screen
    MI_FOLDER, MI_DOWNLOAD, MI_PLAY, MI_MORE, MI_COPY, MI_CUT, MI_PASTE,       // Files
    MI_COUNT };

inline float IconSegment(float x, float y, float ax, float ay, float bx, float by)
{
    float dx = bx - ax, dy = by - ay;
    float t = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy);
    t = fminf(fmaxf(t, 0.0f), 1.0f);
    return hypotf(x - ax - t * dx, y - ay - t * dy);
}

// Part of a circle: "half" degrees to both sides of the direction "mid" (0 = right, 90 = down)
inline float IconArc(float x, float y, float cx, float cy, float r, float mid, float half)
{
    const float deg = 3.14159265f / 180.0f;
    x -= cx; y -= cy;
    float a = fabsf(remainderf(atan2f(y, x) - mid * deg, 360.0f * deg));
    if (a <= half * deg) return fabsf(hypotf(x, y) - r);
    float a1 = (mid - half) * deg, a2 = (mid + half) * deg;
    return fminf(hypotf(x - r * cosf(a1), y - r * sinf(a1)), hypotf(x - r * cosf(a2), y - r * sinf(a2)));
}

// Line through the points
inline float IconPath(float x, float y, const float (*p)[2], int n, bool closed)
{
    float d = 100.0f;
    for (int i = 0; i + (closed ? 0 : 1) < n; i++) d = fminf(d, IconSegment(x, y, p[i][0], p[i][1], p[(i + 1) % n][0], p[(i + 1) % n][1]));
    return d;
}

// Box around cx, cy, half as wide as hw and as high as hh, with round corners
inline float IconBox(float x, float y, float cx, float cy, float hw, float hh, float r)
{
    float bx = fabsf(x - cx) - hw + r, by = fabsf(y - cy) - hh + r;
    return fabsf(hypotf(fmaxf(bx, 0.0f), fmaxf(by, 0.0f)) + fminf(fmaxf(bx, by), 0.0f) - r);
}

inline float IconCircle(float x, float y, float cx, float cy, float r) { return fabsf(hypotf(x - cx, y - cy) - r); }
inline float IconDot(float x, float y, float cx, float cy, float r) { return hypotf(x - cx, y - cy) - r + 1.0f; }

inline float MenuIconDistance(int icon, float x, float y)
{
    switch (icon)
    {
    case MI_SEARCH:     // Magnifying glass. Strokes 2.7 wide, not 2: next to the PNG icons of the top bar it is then as thick as they are
        return fminf(IconCircle(x, y, -1.6f, -1.6f, 6.6f), IconSegment(x, y, 3.1f, 3.1f, 8.6f, 8.6f)) - 0.35f;
    case MI_CPU:        // Chip with two pins on every side
    {
        float ax = fabsf(x), ay = fabsf(y);
        return fminf(fminf(IconBox(x, y, 0.0f, 0.0f, 6.5f, 6.5f, 1.5f), IconBox(x, y, 0.0f, 0.0f, 2.0f, 2.0f, 0.5f)),
            fminf(IconSegment(ax, ay, 3.0f, 6.5f, 3.0f, 10.0f), IconSegment(ax, ay, 6.5f, 3.0f, 10.0f, 3.0f)));
    }
    case MI_GPU:        // Graphics card: bracket, body with a fan, connector
    {
        static const float p[3][2] = { { -10.5f, -7.5f }, { -8.5f, -7.5f }, { -8.5f, 8.5f } };
        return fminf(fminf(IconPath(x, y, p, 3, false), IconBox(x, y, 1.0f, -0.5f, 9.5f, 5.5f, 1.5f)),
            fminf(IconCircle(x, y, 3.5f, -0.5f, 2.5f), IconSegment(x, y, -3.0f, 8.5f, 3.0f, 8.5f)));
    }
    case MI_MEMORY:     // Memory stick: chips and contacts
        return fminf(fminf(IconBox(x, y, 0.0f, -1.5f, 10.0f, 5.0f, 1.5f), IconSegment(fabsf(x), y, 4.5f, -3.0f, 4.5f, 0.0f)),
            fminf(IconSegment(x, y, 0.0f, -3.0f, 0.0f, 0.0f), fminf(IconSegment(fabsf(x), y, 2.5f, 3.5f, 2.5f, 7.0f), IconSegment(fabsf(x), y, 7.5f, 3.5f, 7.5f, 7.0f))));
    case MI_DISK:       // Drive: a box with a line and a light
        return fminf(fminf(IconBox(x, y, 0.0f, 0.0f, 9.5f, 7.5f, 2.0f), IconSegment(x, y, -9.5f, 1.5f, 9.5f, 1.5f)),
            fminf(IconDot(x, y, 5.5f, 4.5f, 1.2f), IconSegment(x, y, -5.5f, 4.5f, -1.0f, 4.5f)));
    case MI_PANES:      // Window with four panes
        return fminf(IconBox(x, y, 0.0f, 0.0f, 9.0f, 9.0f, 1.5f), fminf(IconSegment(x, y, 0.0f, -9.0f, 0.0f, 9.0f), IconSegment(x, y, -9.0f, 0.0f, 9.0f, 0.0f)));
    case MI_CUBE:       // 3D cube
        return fminf(fminf(IconSegment(fabsf(x), y, 0.0f, -10.0f, 8.7f, -5.0f), IconSegment(fabsf(x), y, 8.7f, -5.0f, 8.7f, 5.0f)),
            fminf(IconSegment(fabsf(x), y, 8.7f, 5.0f, 0.0f, 10.0f), fminf(IconSegment(fabsf(x), y, 0.0f, 0.0f, 8.7f, -5.0f), IconSegment(x, y, 0.0f, 0.0f, 0.0f, 10.0f))));
    case MI_CODE:       // < / >
        return fminf(IconSegment(fabsf(x), fabsf(y), 10.0f, 0.0f, 5.5f, 5.0f), IconSegment(x, y, 2.0f, -8.0f, -2.0f, 8.0f));
    case MI_GAMEPAD:    // Controller: cross and two buttons
        return fminf(IconBox(x, y, 0.0f, 0.0f, 10.5f, 6.5f, 5.5f),
            fminf(fminf(IconSegment(x, y, -7.0f, 0.0f, -2.5f, 0.0f), IconSegment(x, y, -4.75f, -2.25f, -4.75f, 2.25f)),
                fminf(IconDot(x, y, 3.5f, 1.8f, 1.4f), IconDot(x, y, 6.5f, -1.8f, 1.4f))));
    case MI_SYNC:       // Two round arrows
    {
        float d = 100.0f;
        for (int i = 0; i < 2; i++, x = -x, y = -y)
            d = fminf(d, fminf(IconArc(x, y, 0.0f, 0.0f, 8.5f, 268.0f, 70.0f),
                fminf(IconSegment(x, y, 8.5f, -8.5f, 8.5f, -3.5f), IconSegment(x, y, 8.5f, -3.5f, 3.5f, -3.5f))));
        return d;
    }
    case MI_WINDOW:     // Window with a title bar
        return fminf(IconBox(x, y, 0.0f, 0.0f, 9.5f, 8.0f, 2.0f), IconSegment(x, y, -9.5f, -3.5f, 9.5f, -3.5f));
    case MI_PROFILE:    // Person: head and shoulders
        return fminf(IconArc(x, y, 0.0f, -5.5f, 4.0f, 0.0f, 180.0f), IconArc(x, y, 0.0f, 9.5f, 7.5f, 270.0f, 90.0f));
    case MI_SLEEP:      // Moon: a circle with a smaller one cut out of its top right
        return fminf(IconArc(x, y, 0.0f, 0.0f, 9.0f, 135.0f, 129.0f), IconArc(x, y, 4.2f, -4.2f, 7.0f, 135.0f, 87.7f));
    case MI_RESTART:    // Round arrow
        return fminf(IconArc(x, y, 0.0f, 0.0f, 8.5f, 178.5f, 153.5f),
            fminf(IconSegment(x, y, 8.5f, -9.0f, 8.5f, -4.0f), IconSegment(x, y, 8.5f, -4.0f, 3.5f, -4.0f)));
    case MI_SHUTDOWN:   // Power sign, its round part in the exact middle (of the circle under it)
        return fminf(IconArc(x, y, 0.0f, 0.0f, 8.5f, 90.0f, 138.0f), IconSegment(x, y, 0.0f, -10.5f, 0.0f, -1.5f));
    case MI_VOLUME:     // Speaker with two waves
    {
        static const float p[6][2] = { { -1.0f, -7.0f }, { -5.5f, -3.0f }, { -9.5f, -3.0f }, { -9.5f, 3.0f }, { -5.5f, 3.0f }, { -1.0f, 7.0f } };
        float d = fminf(IconArc(x, y, -0.5f, 0.0f, 5.0f, 0.0f, 45.0f), IconArc(x, y, -0.5f, 0.0f, 9.5f, 0.0f, 45.0f));
        for (int i = 0; i < 6; i++) d = fminf(d, IconSegment(x, y, p[i][0], p[i][1], p[(i + 1) % 6][0], p[(i + 1) % 6][1]));
        return d;
    }
    case MI_NOTE:       // Two notes
        return fminf(fminf(IconArc(x, y, -6.0f, 6.5f, 3.0f, 0.0f, 180.0f), IconArc(x, y, 6.0f, 4.5f, 3.0f, 0.0f, 180.0f)),
            fminf(IconSegment(x, y, -3.0f, -7.0f, 9.0f, -9.0f),
                fminf(IconSegment(x, y, -3.0f, 6.5f, -3.0f, -7.0f), IconSegment(x, y, 9.0f, 4.5f, 9.0f, -9.0f))));
    case MI_WIFI: case MI_WIFI_1: case MI_WIFI_2:       // Dot and three waves above it (fewer: weak signal)
    {
        float d = IconDot(x, y, 0.0f, 7.0f, 1.5f);
        const int waves = icon == MI_WIFI ? 3 : icon == MI_WIFI_2 ? 2 : 1;
        for (int i = 1; i <= waves; i++) d = fminf(d, IconArc(x, y, 0.0f, 7.0f, i * 4.8f, 270.0f, 45.0f));
        return d;
    }
    case MI_LOCK:       // High shackle with straight legs, keyhole
        return fminf(fminf(IconBox(x, y, 0.0f, 4.0f, 7.5f, 5.5f, 2.0f), IconArc(x, y, 0.0f, -5.0f, 4.5f, 270.0f, 90.0f)),
            fminf(IconSegment(fabsf(x), y, 4.5f, -5.0f, 4.5f, -1.5f), IconSegment(x, y, 0.0f, 3.2f, 0.0f, 4.8f)));
    case MI_SLIDERS:    // Three lines with knobs
    {
        static const float knob[3] = { 3.5f, -4.0f, 1.5f };
        float d = 100.0f;
        for (int i = 0; i < 3; i++)
        {
            float ly = (i - 1) * 6.5f, k = knob[i];
            d = fminf(d, fminf(IconCircle(x, y, k, ly, 2.2f), fminf(IconSegment(x, y, -9.0f, ly, k - 2.2f, ly), IconSegment(x, y, k + 2.2f, ly, 9.0f, ly))));
        }
        return d;
    }
    case MI_WIRED:      // Cable network: one box connected to two
    {
        static const float box[3][2] = { { 0.0f, -6.5f }, { -6.5f, 6.5f }, { 6.5f, 6.5f } };
        float d = fminf(IconSegment(x, y, 0.0f, -4.0f, 0.0f, 0.0f), IconSegment(x, y, -6.5f, 0.0f, 6.5f, 0.0f));
        d = fminf(d, fminf(IconSegment(x, y, -6.5f, 0.0f, -6.5f, 4.0f), IconSegment(x, y, 6.5f, 0.0f, 6.5f, 4.0f)));
        for (int i = 0; i < 3; i++)
        {
            float bx = fabsf(x - box[i][0]), by = fabsf(y - box[i][1]);
            d = fminf(d, fminf(IconSegment(bx, by, 2.5f, 0.0f, 2.5f, 2.5f), IconSegment(bx, by, 0.0f, 2.5f, 2.5f, 2.5f)));
        }
        return d;
    }
    case MI_GEAR:       // Gear with 6 teeth: one half of a tooth, repeated around
    {
        const float deg = 3.14159265f / 180.0f;
        float a = fabsf(remainderf(atan2f(y, x) + 90.0f * deg, 60.0f * deg)), r = hypotf(x, y);
        float gx = r * cosf(a), gy = r * sinf(a);
        const float tx = 9.5f * cosf(12.0f * deg), ty = 9.5f * sinf(12.0f * deg), bx = 6.8f * cosf(18.0f * deg), by = 6.8f * sinf(18.0f * deg);
        float d = fminf(IconSegment(gx, gy, tx, 0.0f, tx, ty), IconSegment(gx, gy, tx, ty, bx, by));
        d = fminf(d, IconSegment(gx, gy, bx, by, 6.8f * cosf(30.0f * deg), 6.8f * sinf(30.0f * deg)));
        return fminf(d, fabsf(r - 2.8f));
    }
    case MI_BATTERY_0: case MI_BATTERY_0 + 1: case MI_BATTERY_0 + 2: case MI_BATTERY_0 + 3: case MI_BATTERY_4:
    {
        // Full bar: 11 x 5, the same gap of 2 to the line on every side
        static const float width[5] = { 2.0f, 4.0f, 6.5f, 9.0f, 11.0f };
        float w = width[icon - MI_BATTERY_0];
        float bx = fabsf(x + 7.0f - w / 2.0f) - w / 2.0f + 1.0f, by = fabsf(y) - 1.5f;
        float bar = hypotf(fmaxf(bx, 0.0f), fmaxf(by, 0.0f)) + fminf(fmaxf(bx, by), 0.0f);
        return fminf(bar, MenuIconDistance(MI_BATTERY, x, y));
    }
    case MI_BATTERY:    // Empty battery
        return fminf(IconBox(x, y, -1.5f, 0.0f, 8.5f, 5.5f, 2.0f), IconSegment(x, y, 10.0f, -1.5f, 10.0f, 1.5f));
    case MI_GAUGE:      // Speed gauge with a needle
        return fminf(IconArc(x, y, 0.0f, 2.0f, 9.0f, 270.0f, 125.0f),
            fminf(IconSegment(x, y, 0.0f, 2.0f, 2.8f, -1.2f), hypotf(x, y - 2.0f) - 0.7f));
    case MI_LEAF:       // Leaf with a stem
        return fminf(IconSegment(x, y, -9.0f, 9.0f, 2.0f, -2.0f),
            fminf(IconArc(x, y, -3.68f, -5.68f, 12.5f, 45.0f, 58.0f), IconArc(x, y, 5.68f, 3.68f, 12.5f, 225.0f, 58.0f)));
    case MI_BOLT:
    {
        static const float p[6][2] = { { 1.0f, -9.5f }, { -8.0f, 2.0f }, { 0.0f, 2.0f }, { -1.0f, 9.5f }, { 8.0f, -2.0f }, { 0.0f, -2.0f } };
        return IconPath(x, y, p, 6, true);
    }

    case MI_CLOCK:
        return fminf(IconCircle(x, y, 0.0f, 0.0f, 9.0f), fminf(IconSegment(x, y, 0.0f, -5.0f, 0.0f, 0.0f), IconSegment(x, y, 0.0f, 0.0f, 3.5f, 2.0f)));
    case MI_CALENDAR:
        return fminf(fminf(IconBox(x, y, 0.0f, 1.0f, 8.5f, 8.0f, 2.0f), IconSegment(x, y, -8.5f, -2.0f, 8.5f, -2.0f)),
            IconSegment(fabsf(x), y, 4.0f, -9.5f, 4.0f, -6.0f));
    case MI_DROP:       // Color theme
        return fminf(IconArc(x, y, 0.0f, 2.5f, 7.0f, 90.0f, 125.7f), IconSegment(fabsf(x), y, 0.0f, -9.5f, 5.69f, -1.59f));
    case MI_SPARKLE:    // Star with four points and a small plus
        return fminf(IconArc(fabsf(x + 1.5f), fabsf(y - 1.5f), 11.0f, 11.0f, 11.18f, 225.0f, 34.7f),
            fminf(IconSegment(x, y, 8.0f, -10.3f, 8.0f, -5.7f), IconSegment(x, y, 5.7f, -8.0f, 10.3f, -8.0f)));
    case MI_TEXT:       // A with a line below
        return fminf(fminf(IconSegment(fabsf(x), y, 0.0f, -9.0f, 6.0f, 5.0f), IconSegment(x, y, -4.3f, 1.0f, 4.3f, 1.0f)),
            IconSegment(x, y, -8.0f, 9.5f, 8.0f, 9.5f));
    case MI_IMAGE:      // Picture with a sun and mountains
    {
        static const float p[5][2] = { { -9.0f, 5.0f }, { -4.0f, 0.5f }, { 0.0f, 4.0f }, { 4.0f, -1.0f }, { 9.0f, 4.0f } };
        return fminf(fminf(IconBox(x, y, 0.0f, 0.0f, 9.5f, 8.0f, 2.0f), IconPath(x, y, p, 5, false)), IconDot(x, y, -3.5f, -3.5f, 1.6f));
    }
    case MI_TILES:
        return IconBox(fabsf(x), fabsf(y), 5.5f, 5.5f, 3.3f, 3.3f, 1.0f);
    case MI_CARD:
        return fminf(IconBox(x, y, 0.0f, 0.0f, 9.5f, 7.5f, 2.0f),
            fminf(IconSegment(x, y, -5.0f, -2.0f, 5.0f, -2.0f), IconSegment(x, y, -5.0f, 2.0f, 1.0f, 2.0f)));
    case MI_FOCUS:      // Four corners around a dot
    {
        float ax = fabsf(x), ay = fabsf(y);
        return fminf(fminf(IconSegment(ax, ay, 9.0f, 4.5f, 9.0f, 7.0f), IconSegment(ax, ay, 4.5f, 9.0f, 7.0f, 9.0f)),
            fminf(IconArc(ax, ay, 7.0f, 7.0f, 2.0f, 45.0f, 45.0f), IconDot(x, y, 0.0f, 0.0f, 2.5f)));
    }
    case MI_CONTRAST:   // Circle, the right half is full
        return fminf(IconCircle(x, y, 0.0f, 0.0f, 9.0f), fmaxf(hypotf(x, y) - 8.0f, 1.0f - x));
    case MI_BORDER:     // Three lines, thin to thick
        return fminf(IconSegment(x, y, -8.5f, -7.0f, 8.5f, -7.0f) + 0.25f,
            fminf(IconSegment(x, y, -8.0f, -1.0f, 8.0f, -1.0f) - 0.5f, IconSegment(x, y, -7.0f, 6.5f, 7.0f, 6.5f) - 1.5f));
    case MI_BUBBLES:
        return fminf(IconCircle(x, y, -3.5f, 2.5f, 5.5f), fminf(IconCircle(x, y, 6.0f, -5.5f, 3.0f), IconCircle(x, y, 7.0f, 6.5f, 1.8f)));
    case MI_SUN:        // Circle with eight rays: one ray, repeated around
    {
        const float step = 3.14159265f / 4.0f, a = remainderf(atan2f(y, x), step), d = hypotf(x, y);
        return fminf(IconCircle(x, y, 0.0f, 0.0f, 4.0f), IconSegment(d * cosf(a), d * sinf(a), 7.5f, 0.0f, 9.8f, 0.0f));
    }
    case MI_LAYERS:
        return fminf(IconSegment(fabsf(x), fabsf(y + 4.5f), 0.0f, 5.0f, 9.0f, 0.0f),
            fminf(IconSegment(fabsf(x), y, 0.0f, 5.0f, 9.0f, 0.0f), IconSegment(fabsf(x), y, 0.0f, 9.5f, 9.0f, 4.5f)));
    case MI_MONITOR:
        return fminf(IconBox(x, y, 0.0f, -2.0f, 9.5f, 6.5f, 2.0f),
            fminf(IconSegment(x, y, 0.0f, 4.5f, 0.0f, 8.5f), IconSegment(x, y, -4.5f, 8.5f, 4.5f, 8.5f)));
    case MI_FORWARD:    // Two arrows to the right
        return fminf(IconSegment(x, fabsf(y), 1.5f, 6.5f, 8.0f, 0.0f), IconSegment(x, fabsf(y), -7.0f, 6.5f, -0.5f, 0.0f));
    case MI_BACK:       // Arrow to the left
        return fminf(IconSegment(x, y, -8.0f, 0.0f, 8.0f, 0.0f), IconSegment(x, fabsf(y), -8.0f, 0.0f, -1.5f, 6.5f));
    case MI_NEXT:       // MI_BACK to the right
        return MenuIconDistance(MI_BACK, -x, y);
    case MI_HEIGHT:     // Arrow up and down between two lines
        return fminf(fminf(IconSegment(x, fabsf(y), -7.0f, 9.0f, 7.0f, 9.0f), IconSegment(x, fabsf(y), 0.0f, 0.0f, 0.0f, 5.0f)),
            IconSegment(fabsf(x), fabsf(y), 0.0f, 5.0f, 3.0f, 2.0f));
    case MI_GLASS:      // Pane with two reflections
        return fminf(IconBox(x, y, 0.0f, 0.0f, 9.0f, 9.0f, 2.5f), fminf(IconSegment(x, y, -4.5f, 0.5f, 0.5f, -4.5f), IconSegment(x, y, -4.0f, 5.0f, 5.0f, -4.0f)));
    case MI_GLOBE:      // Circle, equator and an ellipse of the meridians
    {
        const float e = hypotf(x / 4.0f, y / 9.0f), slope = fmaxf(hypotf(x / 16.0f, y / 81.0f), 0.0001f);
        return fminf(fminf(fabsf(hypotf(x, y) - 9.0f), fabsf(e * (e - 1.0f)) / slope), IconSegment(x, y, -9.0f, 0.0f, 9.0f, 0.0f));
    }
    case MI_DISC:       // Circle with something in it
        return fminf(fabsf(hypotf(x, y) - 9.0f), hypotf(x, y) - 2.5f);
    case MI_ROWS:       // Two rows
        return IconBox(x, fabsf(y), 0.0f, 5.5f, 9.5f, 3.5f, 1.5f);
    case MI_KEYBOARD:
        return fminf(fminf(IconBox(x, y, 0.0f, 0.0f, 10.0f, 6.5f, 2.0f), IconSegment(x, y, -4.0f, 2.5f, 4.0f, 2.5f)),
            fminf(IconDot(fabsf(x), y, 2.0f, -2.2f, 1.2f), IconDot(fabsf(x), y, 6.0f, -2.2f, 1.2f)));
    case MI_BAG:        // Game stores
    {
        static const float p[4][2] = { { -7.0f, -4.0f }, { 7.0f, -4.0f }, { 8.0f, 9.0f }, { -8.0f, 9.0f } };
        return fminf(IconPath(x, y, p, 4, true), IconArc(x, y, 0.0f, -4.5f, 4.0f, 270.0f, 90.0f));
    }
    case MI_PENCIL:     // Lying pencil, turned by 45 degrees
    {
        static const float p[5][2] = { { -12.0f, 0.0f }, { -7.5f, -3.0f }, { 9.5f, -3.0f }, { 9.5f, 3.0f }, { -7.5f, 3.0f } };
        float u = (x - y) * 0.70711f, v = (x + y) * 0.70711f;
        return fminf(IconPath(u, v, p, 5, true), IconSegment(u, v, 5.0f, -3.0f, 5.0f, 3.0f));
    }
    case MI_TRASH:
    {
        static const float lid[4][2] = { { -3.5f, -6.0f }, { -3.5f, -9.5f }, { 3.5f, -9.5f }, { 3.5f, -6.0f } };
        static const float can[4][2] = { { -7.0f, -6.0f }, { -6.0f, 9.5f }, { 6.0f, 9.5f }, { 7.0f, -6.0f } };
        return fminf(fminf(IconPath(x, y, lid, 4, false), IconPath(x, y, can, 4, false)),
            fminf(IconSegment(x, y, -9.0f, -6.0f, 9.0f, -6.0f), IconSegment(fabsf(x), y, 2.2f, -1.5f, 2.2f, 5.0f)));
    }
    case MI_INFO:
        return fminf(IconCircle(x, y, 0.0f, 0.0f, 9.5f), fminf(IconSegment(x, y, 0.0f, -0.5f, 0.0f, 5.0f), IconDot(x, y, 0.0f, -4.7f, 1.4f)));
    case MI_DOCUMENT:
    {
        static const float p[5][2] = { { -7.0f, -9.5f }, { 2.0f, -9.5f }, { 7.0f, -4.5f }, { 7.0f, 9.5f }, { -7.0f, 9.5f } };
        return fminf(IconPath(x, y, p, 5, true), fminf(IconSegment(x, y, -3.0f, 0.0f, 3.0f, 0.0f), IconSegment(x, y, -3.0f, 4.5f, 3.0f, 4.5f)));
    }
    case MI_FOLDER:
    {
        static const float p[6][2] = { { -9.0f, -7.5f }, { -3.0f, -7.5f }, { -0.5f, -4.5f }, { 9.0f, -4.5f }, { 9.0f, 7.5f }, { -9.0f, 7.5f } };
        return IconPath(x, y, p, 6, true);
    }
    case MI_DOWNLOAD:   // Arrow down into a tray
    {
        static const float tray[4][2] = { { -8.5f, 4.0f }, { -8.5f, 8.5f }, { 8.5f, 8.5f }, { 8.5f, 4.0f } };
        return fminf(IconPath(x, y, tray, 4, false), fminf(IconSegment(x, y, 0.0f, -9.0f, 0.0f, 3.0f), IconSegment(fabsf(x), y, 0.0f, 3.0f, 4.5f, -1.5f)));
    }
    case MI_PLAY:       // Video: frame with a triangle
    {
        static const float p[3][2] = { { -2.0f, -3.5f }, { 4.0f, 0.0f }, { -2.0f, 3.5f } };
        return fminf(IconBox(x, y, 0.0f, 0.0f, 9.5f, 8.0f, 2.0f), IconPath(x, y, p, 3, true));
    }
    case MI_MORE:       // Three dots
        return fminf(IconDot(x, y, 0.0f, 0.0f, 2.2f), IconDot(fabsf(x), y, 7.5f, 0.0f, 2.2f));
    case MI_COPY:       // Two sheets, the back one only as far as it shows
    {
        static const float p[6][2] = { { -5.5f, 4.0f }, { -9.0f, 4.0f }, { -9.0f, -9.0f }, { 4.0f, -9.0f }, { 4.0f, -5.5f }, { 4.0f, -5.5f } };
        return fminf(IconBox(x, y, 2.5f, 2.5f, 6.5f, 6.5f, 2.0f), IconPath(x, y, p, 5, false));
    }
    case MI_CUT:        // Scissors
        return fminf(IconCircle(fabsf(x), y, 5.0f, 6.0f, 3.0f), fminf(IconSegment(x, y, -3.2f, 3.6f, 5.5f, -9.0f), IconSegment(x, y, 3.2f, 3.6f, -5.5f, -9.0f)));
    case MI_PASTE:      // Clipboard
        return fminf(fminf(IconBox(x, y, 0.0f, 1.0f, 7.5f, 8.5f, 2.0f), IconBox(x, y, 0.0f, -7.5f, 3.5f, 2.0f, 1.0f)),
            fminf(IconSegment(x, y, -3.0f, 1.0f, 3.0f, 1.0f), IconSegment(x, y, -3.0f, 5.0f, 3.0f, 5.0f)));
    default:            // Cross
        return fminf(IconSegment(x, y, -6.5f, -6.5f, 6.5f, 6.5f), IconSegment(x, y, -6.5f, 6.5f, 6.5f, -6.5f));
    }
}
