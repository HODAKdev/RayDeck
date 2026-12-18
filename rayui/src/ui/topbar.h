#pragma once

#include "core/app.h"

// Draws the battery (if there is one), the clock and the date on the right of the top bar.
// Returns the left edge of what was drawn (the main menu puts the profile left of it).
int DrawTopBarStatus(const App& app, const Frame& f);
