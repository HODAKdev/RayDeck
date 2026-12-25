#pragma once

#include "platform/platform.h"
#include "stores/store.h"

// Compares the requirements of a game with this computer and fills in the marks of every row.
// Windows, memory, DirectX and storage are plain numbers. Processors and graphics cards are free text:
// models of the same maker are compared, HW_CLOSE when the difference is small or not sure. Another
// maker or no model at all: HW_UNKNOWN, no mark is better than a wrong one.
// installed = the game is on the disk already: its storage is not a question any more
void CheckRequirements(std::vector<GameRequirement>& rows, const PcSpecs& pc, bool installed);
