#pragma once

// Screenshots and the review summary of the game on the details screen. They come from the Steam store (Epic games are found
// there by their title), are downloaded in the background and cached next to the covers.

#include "core/types.h"
#include "stores/store.h"

#define SHOTS_MAX 8         // Screenshots used per game

// The game whose screenshots are wanted (call every frame on the details screen). Another game than
// before: the old pictures are freed and the new ones start loading. Returns true when it changed.
bool ShotsSelect(const Game& g);

void ShotsClear(void);      // Details closed: frees the pictures and stops loading more
void ShotsShutdown(void);   // Before CloseWindow

int  ShotsCount(void);                              // 0 = none, or not known yet
bool ShotsReviews(GameReviews& reviews);             // What the Steam players think, false = none or not known yet
bool ShotThumb(int index, Texture2D& tex);          // Small picture, false = still loading
void ShotWantFull(int index);                       // Starts loading the full size (one is kept at a time)
bool ShotFull(int index, Texture2D& tex);           // false = not there yet: draw the small one
