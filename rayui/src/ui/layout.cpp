#include "ui/layout.h"
#include "stores/store.h"
#include "ui/widgets/small_keyboard.h"

#include <math.h>

// Place and size of a tile in the older main menu, the one in the middle is the biggest.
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

// Place of the buttons in the game details: 0 = the wide one, then the round ones.
Rectangle GetDetailButtonRect(int index)
{
    // The same as in the main menu: wide Play / Install, then round ones (favorite, "...")
    const float w = 220.0f, h = CENTER_ICON_SIZE, gap = 16.0f;
    if (index == 0) return Rectangle{ 520.0f, 556.0f, w, h };
    return Rectangle{ 520.0f + w + gap + (index - 1) * (h + gap), 556.0f, h, h };
}

// Place of the two buttons of the question about the PIN.
Rectangle GetChoiceButtonRect(int index)
{
    const float w = 220.0f, h = CENTER_ICON_SIZE, gap = 16.0f;     // Like "Play Game" and "..." in the main menu
    float x0 = SCREEN_W / 2.0f - (2 * w + gap) / 2.0f;
    return Rectangle{ x0 + index * (w + gap), 494.0f, w, h };
}

// Number of circles on "Who's playing?", with the "+" when another profile fits.
int ProfileTileCount(int profileCount)
{
    return profileCount + (profileCount < MAX_PROFILES ? 1 : 0);
}

// Middle of a circle on that screen, the more there are the closer they get.
Vector2 GetProfileCenter(int index, int tileCount)
{
    // Tiles get closer to each other when there are many of them
    float spacing = fminf(230.0f, 1000.0f / (float)(tileCount > 1 ? tileCount - 1 : 1));
    return Vector2{ SCREEN_W / 2.0f + (index - (tileCount - 1) / 2.0f) * spacing, 330.0f };
}

// Place of a key of the PIN pad.
Rectangle GetPinKeyRect(int index)
{
    // 3 columns x 4 rows of the keys of the small keyboard
    const float w = PIN_KEY_W, h = SMALL_KEY_H * PIN_KEYS_SCALE, gap = SMALL_KEY_GAP * PIN_KEYS_SCALE;
    const float x0 = SCREEN_W / 2.0f - (3.0f * w + 2.0f * gap) / 2.0f;
    return Rectangle{ x0 + (index % 3) * (w + gap), 335.0f + (index / 3) * (h + gap), w, h };
}

// Middle of the last icon on the right in the top bar.
Vector2 GetGearCenter(void)
{
    return Vector2{ SCREEN_W - 60.0f - GEAR_RADIUS, TOPBAR_CY };    // Right edge on the margin
}

static const float kRowGap = 12.0f, kHeaderH = SECTION_HEADER_H;
static float gRowH = SETTINGS_ROW_H;
// Height of the rows from the settings.
void  SetSettingsRowH(float h) { gRowH = h; }
// Height of a row now. Use it instead of the constant.
float SettingsRowH(void) { return gRowH; }

// Place of row number "index" in the settings.
Rectangle GetSettingsRowRect(int index, float scroll)
{
    return Rectangle{ SCREEN_W / 2.0f - 380.0f, SETTINGS_LIST_TOP + kHeaderH + index * (gRowH + kRowGap) - scroll, 760.0f, gRowH };
}

// Middle of the power icon, left of the gear.
Vector2 GetPowerCenter(void)
{
    Vector2 gear = GetGearCenter();
    return Vector2{ gear.x - GEAR_RADIUS - 24.0f - POWER_RADIUS, gear.y };
}

// Place of an item of the power menu, the whole menu is in the middle of the screen.
Rectangle GetPowerItemRect(int index, int count)
{
    const float w = 460.0f, h = 60.0f, gap = 10.0f;
    float total = count * h + (count - 1) * gap;
    float top = (SCREEN_H - total) / 2.0f + 30.0f;     // Room for the title above
    return Rectangle{ (SCREEN_W - w) / 2.0f, top + index * (h + gap), w, h };
}
