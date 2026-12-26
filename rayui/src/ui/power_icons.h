#pragma once
// Shapes of the power icons (window of the avatar in the main menu): distance from the middle line of
// the strokes, on a 24 x 24 grid with 0, 0 in the middle (y down). Strokes are 2 wide with round ends.
// Same order as the items of the power menu: switch profile, sleep, restart, shut down, close.
#include <math.h>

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

inline float PowerIconDistance(int item, float x, float y)
{
    switch (item)
    {
    case 0:     // Person: head and shoulders
        return fminf(IconArc(x, y, 0.0f, -5.5f, 4.0f, 0.0f, 180.0f), IconArc(x, y, 0.0f, 9.5f, 7.5f, 270.0f, 90.0f));
    case 1:     // Moon: a circle with a smaller one cut out of its top right
        return fminf(IconArc(x, y, 0.0f, 0.0f, 9.0f, 135.0f, 129.0f), IconArc(x, y, 4.2f, -4.2f, 7.0f, 135.0f, 87.7f));
    case 2:     // Round arrow
        return fminf(IconArc(x, y, 0.0f, 0.0f, 8.5f, 178.5f, 153.5f),
            fminf(IconSegment(x, y, 8.5f, -9.0f, 8.5f, -4.0f), IconSegment(x, y, 8.5f, -4.0f, 3.5f, -4.0f)));
    case 3:     // Power sign
        return fminf(IconArc(x, y, 0.0f, 1.0f, 8.5f, 90.0f, 138.0f), IconSegment(x, y, 0.0f, -9.5f, 0.0f, -0.5f));
    default:    // Cross
        return fminf(IconSegment(x, y, -6.5f, -6.5f, 6.5f, 6.5f), IconSegment(x, y, -6.5f, 6.5f, 6.5f, -6.5f));
    }
}
