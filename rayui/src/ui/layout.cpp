#include "ui/layout.h"

#include <math.h>

const int kbCount[KB_ROWS] = { 10, 10, 9, 9, 4 };
const char* kbLabels[KB_ROWS][10] = {
    { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" },
    { "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P" },
    { "A", "S", "D", "F", "G", "H", "J", "K", "L" },
    { "SHIFT", "Z", "X", "C", "V", "B", "N", "M", "DEL" },
    { "SPACE", "CLEAR", "CANCEL", "OK" }
};

Rectangle GetTileRect(int slot, float scroll)
{
    float offset = slot - scroll;                 // Distance from the selection in tiles
    float distance = fabsf(offset);

    // The closer the tile is to the center, the bigger it is
    float zoom = 1.0f + TILE_ZOOM * fmaxf(0.0f, 1.0f - distance);
    float w = TILE_W * zoom;
    float h = TILE_H * zoom;

    // Neighbours are pushed away a little, so the enlarged tile never overlaps them
    float clamped = fmaxf(-1.0f, fminf(1.0f, offset));
    float push = clamped * (TILE_W * TILE_ZOOM / 2.0f);

    float centerX = SCREEN_W / 2.0f + offset * (TILE_W + TILE_GAP) + push;

    return Rectangle{ centerX - w / 2.0f, TILE_CENTER_Y - h / 2.0f, w, h };
}

Rectangle GetDetailButtonRect(int index)
{
    const float w = 200.0f, h = 56.0f, gap = 20.0f;
    return Rectangle{ 520.0f + index * (w + gap), 520.0f, w, h };
}

Rectangle GetChoiceButtonRect(int index)
{
    const float w = 260.0f, h = 64.0f, gap = 30.0f;
    float x0 = SCREEN_W / 2.0f - (2 * w + gap) / 2.0f;
    return Rectangle{ x0 + index * (w + gap), 420.0f, w, h };
}

int ProfileTileCount(int profileCount)
{
    return profileCount + (profileCount < MAX_PROFILES ? 1 : 0);
}

Vector2 GetProfileCenter(int index, int tileCount)
{
    // Tiles get closer to each other when there are many of them
    float spacing = fminf(230.0f, 1000.0f / (float)(tileCount > 1 ? tileCount - 1 : 1));
    return Vector2{ SCREEN_W / 2.0f + (index - (tileCount - 1) / 2.0f) * spacing, 330.0f };
}

Rectangle GetPinKeyRect(int index)
{
    const float w = 110.0f, h = 70.0f, gap = 16.0f;
    float x0 = SCREEN_W / 2.0f - (3 * w + 2 * gap) / 2.0f;
    return Rectangle{ x0 + (index % 3) * (w + gap), 285.0f + (index / 3) * (h + gap), w, h };
}

Rectangle GetKbKeyRect(int row, int col)
{
    const float h = 60.0f, gap = 10.0f;
    float y = 230.0f + row * (h + gap);

    if (row == 4)       // Bottom row has four wide keys: SPACE, CLEAR, CANCEL, OK
    {
        const float widths[4] = { 280.0f, 160.0f, 160.0f, 160.0f };
        float x = SCREEN_W / 2.0f - (280.0f + 160.0f + 160.0f + 160.0f + 3 * gap) / 2.0f;
        for (int c = 0; c < col; c++) x += widths[c] + gap;
        return Rectangle{ x, y, widths[col], h };
    }

    const float w = 80.0f;
    int   n = kbCount[row];
    float x = SCREEN_W / 2.0f - (n * w + (n - 1) * gap) / 2.0f + col * (w + gap);
    return Rectangle{ x, y, w, h };
}

Vector2 GetGearCenter(void)
{
    return Vector2{ SCREEN_W - 74.0f, 52.0f };
}

Rectangle GetSettingsRowRect(int index, float scroll)
{
    return Rectangle{ SCREEN_W / 2.0f - 380.0f, 112.0f + (index - scroll) * 78.0f, 760.0f, 66.0f };
}
