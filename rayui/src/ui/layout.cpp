#include "ui/layout.h"
#include "stores/store.h"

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
    // The same as in the main menu: wide Play / Install, then round ones (favorite, "...", back)
    const float w = 220.0f, h = 52.0f, gap = 16.0f;
    if (index == 0) return Rectangle{ 520.0f, 556.0f, w, h };
    return Rectangle{ 520.0f + w + gap + (index - 1) * (h + gap), 556.0f, h, h };
}

Rectangle GetChoiceButtonRect(int index)
{
    const float w = 220.0f, h = 52.0f, gap = 16.0f;     // Like "Play Game" and "..." in the main menu
    float x0 = SCREEN_W / 2.0f - (2 * w + gap) / 2.0f;
    return Rectangle{ x0 + index * (w + gap), 494.0f, w, h };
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
    return Rectangle{ x0 + (index % 3) * (w + gap), 311.0f + (index / 3) * (h + gap), w, h };
}

Rectangle GetKbKeyRect(int row, int col)
{
    // Every row is 890 px wide (10 keys of 80 px + 9 gaps), so both sides of the keyboard are straight
    const float w = 80.0f, h = 60.0f, gap = 10.0f, rowW = 10 * w + 9 * gap;
    const float left = (SCREEN_W - rowW) / 2.0f;
    const float y = 230.0f + row * (h + gap);

    if (row == 2)       // A - L: 9 keys, each a bit wider
    {
        const float wide = (rowW - 8 * gap) / 9.0f;             // 90 px
        return Rectangle{ left + col * (wide + gap), y, wide, h };
    }
    if (row == 3)       // SHIFT and DEL fill the sides, the letters are as wide as in the upper rows
    {
        const float side = (rowW - 7 * w - 8 * gap) / 2.0f;     // 125 px
        if (col == 0) return Rectangle{ left, y, side, h };
        return Rectangle{ left + side + gap + (col - 1) * (w + gap), y, col == 8 ? side : w, h };
    }
    if (row == 4)       // SPACE is as wide as 4 keys, CLEAR, CANCEL and OK as 2: their edges match the upper rows
    {
        const float two = 2 * w + gap, four = 4 * w + 3 * gap;  // 170 and 350 px
        if (col == 0) return Rectangle{ left, y, four, h };
        return Rectangle{ left + four + gap + (col - 1) * (two + gap), y, two, h };
    }
    return Rectangle{ left + col * (w + gap), y, w, h };
}

Vector2 GetGearCenter(void)
{
    return Vector2{ SCREEN_W - 60.0f - GEAR_RADIUS, TOPBAR_CY };    // Right edge on the margin
}

// First option of every section: Clock, Appearance, Sound, Display, Accounts (one row per store +
// Delete profile), About (Licenses)
static int SectionFirst(int section)
{
    const int d = TOPBAR_DATE + TOPBAR_PERCENT;     // Rows switched off in config.h (date, battery percent): the rest moves up
    const int first[SETTINGS_SECTIONS] = { 0, 1 + d, 11 + d, 13 + d, 14 + d, SETTINGS_BASE_COUNT, SETTINGS_BASE_COUNT + StoreCount(), SETTINGS_BASE_COUNT + StoreCount() + 3 };
    return first[section];
}
static const float kRowH = 66.0f, kRowGap = 12.0f, kHeaderH = SECTION_HEADER_H;

int SettingsSectionOf(int index)
{
    int s = 0;
    while (s + 1 < SETTINGS_SECTIONS && index >= SectionFirst(s + 1)) s++;
    return s;
}

int SettingsSectionFirst(int section) { return SectionFirst(section); }

// Top of a row inside the list: every section adds its title height
static float RowY(int index) { return index * (kRowH + kRowGap) + (SettingsSectionOf(index) + 1) * kHeaderH; }

Rectangle GetSettingsRowRect(int index, float scroll)
{
    return Rectangle{ SCREEN_W / 2.0f - 380.0f, SETTINGS_LIST_TOP + RowY(index) - scroll, 760.0f, kRowH };
}

Rectangle GetSettingsHeaderRect(int section, float scroll)
{
    float y = RowY(SectionFirst(section)) - kHeaderH;
    return Rectangle{ SCREEN_W / 2.0f - 380.0f, SETTINGS_LIST_TOP + y - scroll, 760.0f, kHeaderH };
}

float SettingsContentHeight(int count) { return count > 0 ? RowY(count - 1) + kRowH : 0.0f; }

Vector2 GetPowerCenter(void)
{
    Vector2 gear = GetGearCenter();
    return Vector2{ gear.x - GEAR_RADIUS - 24.0f - POWER_RADIUS, gear.y };
}

Rectangle GetPowerItemRect(int index, int count)
{
    const float w = 460.0f, h = 60.0f, gap = 10.0f;
    float total = count * h + (count - 1) * gap;
    float top = (SCREEN_H - total) / 2.0f + 30.0f;     // Room for the title above
    return Rectangle{ (SCREEN_W - w) / 2.0f, top + index * (h + gap), w, h };
}
