#pragma once

// ------------------------------------------------------------------------------------
// UI sounds. Loaded from data/sounds/<SOUND_PACK>/<name>.wav (.ogg / .mp3 also work).
// A missing file is simply not played, so a sound pack can contain any subset.
// ------------------------------------------------------------------------------------

#include "core/types.h"

typedef enum {
    SND_MOVE,       // move.wav     - moving between tiles / rows / profiles
    SND_SELECT,     // select.wav   - confirm (Enter / A)
    SND_BACK,       // back.wav     - back (Esc / B)
    SND_TOGGLE,     // toggle.wav   - setting changed, favorite added / removed
    SND_KEY,        // key.wav      - on-screen keyboard and PIN keys
    SND_ERROR,      // error.wav    - wrong PIN, invalid input
    SND_FAILED,     // failed.wav   - store login failed (falls back to error.wav)
    SND_LAUNCH,     // launch.wav   - game started (falls back to select.wav)
    SND_LOGIN,      // login.wav    - profile logged in (falls back to select.wav)
    SND_NOTIFY,     // notify.wav   - toast message
    SND_TAB,        // tab.wav      - All Games / Favorites (falls back to move.wav)
    SND_COUNT
} UiSound;

void SoundInit(void);                               // After InitWindow
void SoundShutdown(void);                           // Before CloseWindow
void SoundApplySettings(const Settings* settings);  // Mute + volume (call once per frame)
void PlayUiSound(UiSound sound);
