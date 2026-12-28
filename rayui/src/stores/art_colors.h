#pragma once

// ------------------------------------------------------------------------------------
// Colors taken from covers and background art (RGBA pixels, no GPU: runs on the worker threads)
// ------------------------------------------------------------------------------------

#include "core/types.h"

#include <vector>

// Main color of the rows y0..y1
Color ComputeAccent(const std::vector<unsigned char>& rgba, int w, int y0, int y1);

// Color of the focus ring: the hue that stands out most
Color ComputeFocusColor(const std::vector<unsigned char>& rgba, int w, int h);

// Average colors of the background art, one per ART_GRID x ART_GRID px of the 1280 x 720 screen
const int ART_GRID = 40, ART_GRID_W = SCREEN_W / ART_GRID, ART_GRID_H = SCREEN_H / ART_GRID;
std::vector<Color> ComputeArtGrid(const std::vector<unsigned char>& rgba, int w, int h);

// Color in CIELAB: x = lightness 0..100, y / z = green-red / blue-yellow. "light" darkens it first
Vector3 ToLab(Color c, float light = 1.0f);

// Cuts the middle 16:9 part out of an image and scales it down to at most 1920x1080
void CropTo16x9(std::vector<unsigned char>& rgba, int& w, int& h);
