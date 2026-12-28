#pragma once

// ------------------------------------------------------------------------------------
// Shared by the files that make up ui.h (ui_*.cpp), not for the screens
// ------------------------------------------------------------------------------------

#include "raylib.h"

// Soft edged shapes made as textures (ui_shapes.cpp). raylib draws shapes without antialiasing
Texture2D SoftCapsule(float w, float h, float stroke, float hole = 0.0f);   // Filled or only an outline, "hole" = round hole in its right end
void      DrawSoft(Texture2D t, Rectangle dst, Color c);

// Color between "a" (t = 0) and "b" (t = 1)
Color MixColor(Color a, Color b, float t);
