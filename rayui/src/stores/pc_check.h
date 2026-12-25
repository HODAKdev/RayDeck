#pragma once

#include "platform/platform.h"
#include "stores/store.h"

// Compares the requirements of a game with this computer and fills in the marks of every row.
// Windows, memory, DirectX and storage are plain numbers. Processors and graphics cards are free text:
// they get a mark only when the answer is clear, HW_UNKNOWN (no mark) is better than a wrong one.
// installed = the game is on the disk already: its storage is not a question any more
void CheckRequirements(std::vector<GameRequirement>& rows, const PcSpecs& pc, bool installed);
