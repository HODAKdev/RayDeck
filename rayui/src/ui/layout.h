#pragma once

#include "core/types.h"

// On-screen keyboard layout (letters are shown in uppercase, the case is chosen automatically)
extern const int   kbCount[KB_ROWS];
extern const char* kbLabels[KB_ROWS][10];

// Returns the rectangle of a tile in a given slot.
// "scroll" is the animated (floating point) position of the selection.
Rectangle GetTileRect(int slot, float scroll);

// Returns the rectangle of a button on the details screen (0 = PLAY, 1 = Favorite, 2 = Back)
Rectangle GetDetailButtonRect(int index);

// Returns the rectangle of one of the two big buttons on the "PIN or no PIN" screen
Rectangle GetChoiceButtonRect(int index);

// Number of tiles on the profile screen: all profiles plus the "+" tile (if there is room)
int ProfileTileCount(int profileCount);

// Returns the center of a tile on the profile screen
Vector2 GetProfileCenter(int index, int tileCount);

// Returns the rectangle of a key on the PIN pad.
// Layout: 1 2 3 / 4 5 6 / 7 8 9 / DEL 0 BACK  (index 0..11)
Rectangle GetPinKeyRect(int index);

// Returns the rectangle of a key on the on-screen keyboard (see kbLabels)
Rectangle GetKbKeyRect(int row, int col);

// Center of the settings gear in the top bar (far right)
Vector2 GetGearCenter(void);

// Returns the rectangle of an option row on the settings screen
Rectangle GetSettingsRowRect(int index, float scroll);
