#pragma once

#include <string>

// ------------------------------------------------------------------------------------
// Game library: store logins per profile, background syncing and the cover cache.
// Works the same for every GameStore (see store.h).
// ------------------------------------------------------------------------------------

#include "core/app.h"

// Starts the worker thread and creates the data folders (call once after InitWindow)
void LibraryInit(void);

// Stops the worker threads and unloads all cover textures (call before CloseWindow)
void LibraryShutdown(App& app);

// Loads the store logins and cached libraries of the active profile and starts syncing
void LibraryLoadProfile(App& app);

// Forgets the store logins and games of the active profile (log out), the files stay
void LibraryUnloadProfile(App& app);

// Writes the store logins, favorites and cached libraries of the active profile
void LibrarySaveProfile(App& app);

// Gives the active profile a new name and moves its store files along (they are named after it)
void LibraryRenameProfile(App& app, const char* newName);

// Tries to log in to a store with the typed values; the result arrives in LibraryPoll()
void LibraryConnect(App& app, int store, const StoreAccount& account);

// Cancels a running login attempt
void LibraryCancelConnect(App& app, int store);

// Removes the store login from the active profile
void LibraryDisconnect(App& app, int store);

// Switches the covers between portrait and the 16:9 tile art (settings: Game tiles)
void LibrarySetWideTiles(App& app, bool wide);
std::string LibraryGameState(const Game& g);     // Store game: "Installed  -  Last played 5 Dec 2025"

// Portrait cover of a game for the details screen (also while the menu shows the wide tile art).
// false = not there (yet): the caller draws the tile art or the placeholder.
bool LibraryPortraitCover(const Game& g, Texture2D& tex);

// Short description of a game from its store (nullptr = none, or not downloaded yet: it is
// fetched in the background once the selection stays on the game, then cached as a text file)
const char* LibraryGameSummary(const Game& g);
bool        LibrarySummaryKnown(const Game& g);     // true = the answer is here, also when there is none

// Downloads the library of a connected store again
void LibraryRefresh(App& app, int store);

// Applies results from the worker threads (call once per frame, before the visible list is built)
void LibraryPoll(App& app);

// Loads covers near the selection and frees the far ones (call once per frame)
void LibraryUpdateCovers(App& app, const Frame& f);

// true while any store is downloading its library
bool LibraryAnySyncing(const App& app);

// Picks / downloads / cross-fades the background art of the selected game (call once per frame)
void LibraryUpdateBackdrop(App& app, const Frame& f);

// true = texts in this color would blend in with the art of the game behind the title and description of the main
// menu ("before" while the art is not known yet)
bool LibraryColorBlends(const App& app, const Game& g, Color ink, bool before);

// Draws the screen background: color gradient, game art (if enabled) and particles.
// Used by every screen instead of DrawBackground().
void DrawGameBackground(const App& app, const Frame& f);

// The same background drawn over what is already on screen with "alpha" (0..1):
// at 1 it hides everything below (used to fade the menu out behind the power menu)
void DrawGameBackgroundOver(const App& app, const Frame& f, float alpha);
// The light of the screen saver, over its black: the ribbons if they are chosen, else the rays under water (the beam hardly moves, bad for an OLED)
void DrawScreenSaverLight(const App& app, const Frame& f, float alpha);
