#pragma once

// ------------------------------------------------------------------------------------
// UI sounds. Loaded from data/sounds/<pack>/<name>.wav (.ogg / .mp3 also work). Every folder
// there with at least one of these files is a pack that can be chosen in the settings.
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
    // More detailed sounds: a pack without them plays the more general one
    SND_ON,         // on.wav         - switched on (toggle.wav)
    SND_OFF,        // off.wav        - switched off, favorite removed (toggle.wav)
    SND_SLIDER,     // slider.wav     - step of a slider, higher = more (toggle.wav)
    SND_FAVORITE,   // favorite.wav   - favorite added (toggle.wav)
    SND_WARNING,    // warning.wav    - "Press again to ..." (toggle.wav)
    SND_OPEN,       // open.wav       - a window over the screen opens (select.wav)
    SND_CLOSE,      // close.wav      - ...and closes (back.wav)
    SND_PAGE,       // page.wav       - another screen: game details, settings, licenses (select.wav)
    SND_KEY_MOVE,   // key_move.wav   - moving over the keyboard and PIN keys (move.wav)
    SND_DELETE,     // delete.wav     - DEL / CLEAR on the keyboard, DEL of the PIN (key.wav)
    SND_PIN,        // pin.wav        - PIN digit (key.wav)
    SND_CONNECT,    // connect.wav    - Wi-Fi network connected (select.wav)
    SND_DISCONNECT, // disconnect.wav - ...or disconnected, also a store (back.wav)
    SND_LOGOUT,     // logout.wav     - switch profile (back.wav)
    SND_COUNT
} UiSound;

void SoundInit(void);                               // After InitWindow
void SoundShutdown(void);                           // Before CloseWindow
void SoundApplySettings(const Settings* settings);  // Mute + volume + sound pack (call once per frame)
void PlayUiSound(UiSound sound, float pitch = 1.0f);    // pitch: 1 = as recorded, 2 = an octave higher
float SliderPitch(float value);                         // Pitch of SND_SLIDER for a value 0 .. 1

void        SoundScanPacks(void);                   // Finds the packs again (new folders)
int         SoundPackCount(void);
int         SoundPackIndex(void);                   // Pack in use, -1 = none
const char* SoundPackName(int index);               // Name of its folder
