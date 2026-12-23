#pragma once

// Screenshots, reviews and tags of the game on the details screen. They come from the Steam store (Epic games are found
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
bool ShotsInfo(SteamInfo& info);                    // Reviews, makers and tags, false = none or not known yet
bool ShotsInfoKnown(void);                         // true = the answer is here, also when there is nothing
// Hardware requirements and what the players wrote. The first call starts the download, so call it only
// when they are shown and until it returns TEXTS_READY (then the lists can still be empty)
enum TextsState { TEXTS_NONE, TEXTS_LOADING, TEXTS_READY };
struct GameTexts
{
    TextsState state = TEXTS_NONE;
    std::vector<GameRequirement> requirements;
    std::vector<PlayerReview>    reviews;
    bool requirementsFailed = false, reviewsFailed = false;     // No answer from Steam
};
TextsState ShotsTexts(GameTexts& texts);

bool ShotThumb(int index, Texture2D& tex);          // Small picture, false = still loading
void ShotWantFull(int index);                       // Starts loading the full size (one is kept at a time)
bool ShotFull(int index, Texture2D& tex);           // false = not there yet: draw the small one
