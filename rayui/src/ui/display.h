#pragma once

#include "core/types.h"

// Window size / fullscreen (Settings > Display > Resolution). The UI itself is always laid
// out for SCREEN_W x SCREEN_H and scaled to the window, so this only changes how big (and
// how sharp) it is on the screen.

#define RESOLUTION_COUNT 14         // 13 window sizes + fullscreen
#define RESOLUTION_FULLSCREEN 5     // The numbers are saved in the settings: new sizes go to the end (their order on the screen: kOrder in display.cpp)

// "1600 x 900", or "Fullscreen (2560 x 1440)" with the size of the monitor
void ResolutionName(int index, char* out, int outSize);

// Next option in direction dir (+1 / -1), skipping window sizes that do not fit the monitor
int  NextResolution(int index, int dir);

// For the dots of the settings row: how many options fit the monitor, and which of them "index" is (0 = the first)
int  ResolutionOptions(int index, int* position);

// Makes the window match settings.resolution (call after InitWindow and after a change)
void ApplyDisplay(const Settings& settings);

// Sets the frame rate chosen in the settings (call once per frame, it only acts on a change)
void ApplyFrameRate(const Settings& settings);
