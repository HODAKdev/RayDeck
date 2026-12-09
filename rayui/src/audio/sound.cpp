#include "audio/sound.h"
#include "core/config.h"

#include "raylib.h"

#include <stdio.h>

namespace {

struct SoundSlot
{
    const char* name;
    UiSound     fallback;   // Played when this file is missing (SND_COUNT = none)
};

const SoundSlot kSlots[SND_COUNT] = {
    { "move",   SND_COUNT  },
    { "select", SND_COUNT  },
    { "back",   SND_COUNT  },
    { "toggle", SND_COUNT  },
    { "key",    SND_COUNT  },
    { "error",  SND_COUNT  },
    { "failed", SND_ERROR  },
    { "launch", SND_SELECT },
    { "login",  SND_SELECT },
    { "notify", SND_COUNT  },
    { "tab",    SND_MOVE   },
};

bool  gAudioOk = false;
Sound gSounds[SND_COUNT];
bool  gLoaded[SND_COUNT];
bool  gMuted = false;

} // namespace

void SoundInit(void)
{
    InitAudioDevice();
    gAudioOk = IsAudioDeviceReady();
    if (!gAudioOk) return;          // No audio device: the launcher works silently

    const char* exts[] = { ".wav", ".ogg", ".mp3" };
    for (int i = 0; i < SND_COUNT; i++)
    {
        gLoaded[i] = false;
        for (const char* ext : exts)
        {
            char path[256];
            snprintf(path, sizeof(path), "%s%s/%s%s", SOUNDS_DIR, SOUND_PACK, kSlots[i].name, ext);
            if (!FileExists(path)) continue;

            gSounds[i] = LoadSound(path);
            gLoaded[i] = IsSoundValid(gSounds[i]);
            if (gLoaded[i]) break;
        }
    }
}

void SoundShutdown(void)
{
    if (!gAudioOk) return;
    for (int i = 0; i < SND_COUNT; i++)
        if (gLoaded[i]) UnloadSound(gSounds[i]);
    CloseAudioDevice();
    gAudioOk = false;
}

void SoundApplySettings(const Settings* settings)
{
    if (!gAudioOk) return;
    gMuted = settings->muted || settings->volume == 0;
    SetMasterVolume(settings->volume / 10.0f);
}

void PlayUiSound(UiSound sound)
{
    if (!gAudioOk || gMuted || sound < 0 || sound >= SND_COUNT) return;

    // Missing file: try the fallback sound, otherwise stay silent
    while (!gLoaded[sound])
    {
        sound = kSlots[sound].fallback;
        if (sound == SND_COUNT) return;
    }
    PlaySound(gSounds[sound]);
}
