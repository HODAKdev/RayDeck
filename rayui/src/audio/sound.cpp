#include "audio/sound.h"
#include "core/config.h"

#include "raylib.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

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
    { "on",         SND_TOGGLE },
    { "off",        SND_TOGGLE },
    { "slider",     SND_TOGGLE },
    { "favorite",   SND_TOGGLE },
    { "warning",    SND_TOGGLE },
    { "open",       SND_SELECT },
    { "close",      SND_BACK   },
    { "page",       SND_SELECT },
    { "key_move",   SND_MOVE   },
    { "delete",     SND_KEY    },
    { "pin",        SND_KEY    },
    { "connect",    SND_SELECT },
    { "disconnect", SND_BACK   },
    { "logout",     SND_BACK   },
};

bool  gAudioOk = false;
Sound gSounds[SND_COUNT][SOUND_VOICES];    // The first one owns the samples, the others only play them (aliases)
int   gVoice[SND_COUNT];                    // The one to play next
bool  gLoaded[SND_COUNT];
bool  gMuted = false;
std::vector<std::string> gPacks;        // Folders with sounds, sorted by name
std::string gPack;                      // The loaded one

const char* kExts[] = { ".wav", ".ogg", ".mp3" };

// File of a sound in a pack, empty = the pack does not have it
std::string SoundFile(const std::string& pack, int sound)
{
    for (const char* ext : kExts)
    {
        std::string path = std::string(SOUNDS_DIR) + pack + "/" + kSlots[sound].name + ext;
        if (FileExists(path.c_str())) return path;
    }
    return "";
}

// Place of a sound pack in the list by the name of its folder, -1 = it is not there.
int FindPack(const std::string& name)
{
    for (int i = 0; i < (int)gPacks.size(); i++)
        if (gPacks[i] == name) return i;
    return -1;
}

// Frees all the sounds of the pack that is in use. The copies (voices) have to go before their original.
void UnloadPack(void)
{
    for (int i = 0; i < SND_COUNT; i++)
    {
        if (!gLoaded[i]) continue;
        for (int v = 1; v < SOUND_VOICES; v++) UnloadSoundAlias(gSounds[i][v]);
        UnloadSound(gSounds[i][0]);
        gLoaded[i] = false;
    }
}

// Loads every sound of a pack and makes SOUND_VOICES copies of each, so one sound can play several times at
// once. A missing file only leaves its place empty.
void LoadPack(const std::string& pack)
{
    UnloadPack();
    gPack = pack;
    for (int i = 0; i < SND_COUNT; i++)
    {
        std::string path = SoundFile(pack, i);
        if (path.empty()) continue;
        gSounds[i][0] = LoadSound(path.c_str());
        gLoaded[i] = IsSoundValid(gSounds[i][0]);
        gVoice[i] = 0;
        for (int v = 1; v < SOUND_VOICES && gLoaded[i]; v++) gSounds[i][v] = LoadSoundAlias(gSounds[i][0]);
    }
}

} // namespace

// Makes the list of the packs: every folder in data/sounds is one. Call it again when a new folder could be
// there.
void SoundScanPacks(void)
{
    gPacks.clear();
    if (!DirectoryExists(SOUNDS_DIR)) return;
    FilePathList list = LoadDirectoryFiles(SOUNDS_DIR);
    for (unsigned int i = 0; i < list.count; i++)
    {
        std::string name = GetFileName(list.paths[i]);
        if (!DirectoryExists(list.paths[i]) || name.size() >= sizeof(Settings::soundPack)) continue;
        for (int s = 0; s < SND_COUNT; s++)
            if (!SoundFile(name, s).empty()) { gPacks.push_back(name); break; }
    }
    UnloadDirectoryFiles(list);
    std::sort(gPacks.begin(), gPacks.end());
}

// How many sound packs were found.
int SoundPackCount(void) { return (int)gPacks.size(); }
// Place of the pack in use in the list, -1 = none.
int SoundPackIndex(void) { return FindPack(gPack); }
// Name of a pack (of its folder), "" when the index is not valid.
const char* SoundPackName(int index) { return index >= 0 && index < (int)gPacks.size() ? gPacks[index].c_str() : ""; }

// Starts the sound, after InitWindow. Without an audio device the launcher just stays silent.
void SoundInit(void)
{
    SoundScanPacks();
    InitAudioDevice();
    gAudioOk = IsAudioDeviceReady();
    // No audio device: the launcher works silently. The sounds are loaded by SoundApplySettings
}

// Frees the sounds and closes the audio device, before CloseWindow.
void SoundShutdown(void)
{
    if (!gAudioOk) return;
    UnloadPack();
    CloseAudioDevice();
    gAudioOk = false;
}

// Takes the volume, mute and sound pack from the settings. It is cheap when nothing has changed, so it can be
// called every frame.
void SoundApplySettings(const Settings* settings)
{
    // The chosen pack, or the default one (or any) when its folder is gone
    int pack = settings->soundPack[0] ? FindPack(settings->soundPack) : -1;
    if (pack < 0) pack = FindPack(SOUND_PACK);
    if (pack < 0 && !gPacks.empty()) pack = 0;
    if (pack >= 0 && gPacks[pack] != gPack)
    {
        if (gAudioOk) LoadPack(gPacks[pack]);
        else gPack = gPacks[pack];
    }

    if (!gAudioOk) return;
    gMuted = settings->muted || settings->volume == 0;
    SetMasterVolume(settings->volume / 10.0f);
}

// How high a slider sounds at a value 0 .. 1: more to the right = higher. Change the two numbers for another
// range.
float SliderPitch(float value) { return 0.8f + 0.5f * value; }

// Plays one sound of the menu. When the pack does not have it, the fallback from kSlots is played.
void PlayUiSound(UiSound sound, float pitch)
{
    if (!gAudioOk || gMuted || sound < 0 || sound >= SND_COUNT) return;

    // Missing file: try the fallback sound, otherwise stay silent
    while (!gLoaded[sound])
    {
        sound = kSlots[sound].fallback;
        if (sound == SND_COUNT) return;
    }
    // Every time another voice, so the one before can end by itself. Starting the same one again would cut it off in the
    // middle of a wave, which crackles when an arrow is held
    Sound& voice = gSounds[sound][gVoice[sound]];
    gVoice[sound] = (gVoice[sound] + 1) % SOUND_VOICES;
    SetSoundPitch(voice, pitch);
    PlaySound(voice);
}
