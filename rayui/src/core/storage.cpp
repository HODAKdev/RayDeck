#include "core/storage.h"
#include "ui/display.h"
#include "ui/draw/ui.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static_assert(sizeof(Settings) == 68, "The settings file has to keep its length");
static_assert(PANEL_STYLE_COUNT == 4, "Every value of the 2 bits of panelStyle is a style, or it has to be checked after loading");

// Fills in the default settings, then reads the saved ones over them. The defaults for a new user are at the
// top of it; a value out of range is corrected here.
void LoadSettings(Settings* s)
{
    memset(s, 0, sizeof(Settings));
    s->magic = SETTINGS_MAGIC;
    s->use24h = true;
    s->showDate = true;
    s->volume = 8;
    s->screenSaver = 3;         // 5 minutes
    s->autoMenuTexts = true;

    int size = 0;
    unsigned char* data = LoadFileData(SETTINGS_FILE, &size);
    if (data == NULL) return;

    // Older (shorter) files are accepted too: new fields keep their default values
    if (size >= (int)sizeof(unsigned int) && size <= (int)sizeof(Settings))
    {
        Settings loaded = *s;
        memcpy(&loaded, data, size);
        if (loaded.magic == SETTINGS_MAGIC) *s = loaded;
    }
    if (s->volume > 10) s->volume = 10;
    s->soundPack[sizeof(s->soundPack) - 1] = 0;
    s->language[sizeof(s->language) - 1] = 0;
    if (s->particleStyle >= PARTICLE_STYLE_COUNT) s->particleStyle = PARTICLES_BUBBLES;
    if (s->lightColor >= LIGHT_COLOR_COUNT) s->lightColor = LIGHT_AUTO;
    if (s->shadeHeight > 10) s->shadeHeight = 10;
    if (s->screenSaver >= SCREEN_SAVER_OPTIONS) s->screenSaver = 0;
    if (s->frameRate >= FRAME_RATE_COUNT) s->frameRate = FRAME_VSYNC;
    if (s->resolution >= RESOLUTION_COUNT) s->resolution = 0;

    UnloadFileData(data);
}

// Writes the settings to data/settings.dat.
void SaveSettings(const Settings* s)
{
    SaveFileData(SETTINGS_FILE, (void*)s, (int)sizeof(Settings));
}

// Strength of the background effect in %, 10 .. 100.
int GetEffectStrength(const Settings& s) { return s.effectDim > 9 ? 10 : 100 - s.effectDim * 10; }

// Settings > Appearance > Transparency in %. Not set yet = TRANSPARENCY from config.h.
int GetTransparency(const Settings& s)
{
    if (s.transparency == 0) return TRANSPARENCY;
    const int t = (s.transparency - 1) * TRANSPARENCY_STEP;
    return t > 100 ? 100 : t;
}

// Settings > Appearance > Blur in UI px. 0 also when nothing shows through, then there is nothing to blur.
float GetBlur(const Settings& s) { return GetTransparency(s) > 0 ? (float)s.blur : 0.0f; }

// How dark the screen gets behind a menu, in %. Not set yet = POPUP_DIM from config.h.
int GetPopupDim(const Settings& s)
{
    if (s.popupDim == 0) return s.noPopupDim ? 0 : POPUP_DIM;
    return s.popupDim > 101 ? 100 : s.popupDim - 1;
}

// Thickness of the line around the windows in px. Not set yet = POPUP_BORDER from config.h.
float GetPopupBorder(const Settings& s)
{
    if (s.popupBorder == 0) return POPUP_BORDER;
    float b = 1.0f + (s.popupBorder - 1) * POPUP_BORDER_STEP;
    return b > POPUP_BORDER_MAX ? POPUP_BORDER_MAX : b;
}

// Height of the rows of the settings in px. Not set yet = SETTINGS_ROW_H from config.h.
float GetSettingsRowH(const Settings& s)
{
    if (s.settingsRow == 0) return SETTINGS_ROW_H;
    float h = SETTINGS_ROW_H_MIN + (s.settingsRow - 1) * SETTINGS_ROW_H_STEP;
    return h > SETTINGS_ROW_H_MAX ? SETTINGS_ROW_H_MAX : h;
}

// Only 2 bits in the file: the px that are not the normal ones get 1, 2, 3 in order (with 2 px as normal: 1, 3 and 4 px)
static float UnpackThick(int bits, float normal)
{
    return bits == 0 ? normal : bits < normal ? (float)bits : bits + 1.0f;
}
// Fits a thickness into the 2 bits it has in the settings file: 0 stands for the normal one. UnpackThick is the
// way back.
static unsigned char PackThick(float px, float normal)
{
    const int p = (int)(px + 0.5f), n = (int)normal;
    return (unsigned char)(p == n ? 0 : p < n ? p : p - 1);
}
// Thickness of the ring around the selected thing in px.
float GetRingThick(const Settings& s) { return UnpackThick(s.ringThick, FOCUS_RING_THICK); }
// Stores that thickness in the settings. SaveSettings has to follow, or it is lost at the end.
void  SetRingThick(Settings& s, float px) { s.ringThick = PackThick(px, FOCUS_RING_THICK); }
// Thickness of the line under the open tab in px.
float GetTabLineThick(const Settings& s) { return UnpackThick(s.tabLineThick, TAB_LINE_THICK); }
// Stores that thickness in the settings.
void  SetTabLineThick(Settings& s, float px) { s.tabLineThick = PackThick(px, TAB_LINE_THICK); }

// How much white or color is added to the boxes of the menus, in %.
float GetMenuLight(const Settings& s)
{
    if (s.menuLight == 0) return 0.0f;
    return fminf((s.menuLight - 1) * MENU_LIGHT_STEP, MENU_LIGHT_MAX);
}

// Strength of the shadow at the bottom of the control center, in %.
float GetCenterShade(const Settings& s)
{
    if (s.centerShade == 0) return 100.0f;
    float p = (s.centerShade - 1) * CENTER_SHADE_STEP;
    return p > 100.0f ? 100.0f : p;
}

// Size of the icons in the top bar, in %.
float GetTopBarIconSize(const Settings& s)
{
    if (s.topBarIcons == 0) return 100.0f;
    float p = TOPBAR_ICON_MIN + (s.topBarIcons - 1) * TOPBAR_ICON_STEP;
    return p > TOPBAR_ICON_MAX ? TOPBAR_ICON_MAX : p;
}

// Are two names the same when small and capital letters do not matter? Only for letters without accents.
bool NamesEqualIgnoreCase(const char* a, const char* b)
{
    while (*a && *b)
    {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
        a++;
        b++;
    }
    return *a == *b;
}

// Makes a number from the name and PIN, so the PIN itself is not in the file. Changing anything here makes all
// the existing PINs invalid.
unsigned int HashPin(const char* name, const char* pin)
{
    const char* parts[3] = { "GameStation", name, pin };
    unsigned int h = 2166136261u;

    for (int p = 0; p < 3; p++)
    {
        for (const char* c = parts[p]; *c; c++)
        {
            h ^= (unsigned char)*c;
            h *= 16777619u;
        }
        h ^= (unsigned int)':';             // Separator between the parts
        h *= 16777619u;
    }

    return (h != 0) ? h : 1u;               // 0 is reserved for "no PIN"
}

// Writes the profiles to data/profiles.dat, with a header that says their version and count.
bool SaveProfiles(const Profile* profiles, int count)
{
    unsigned char buffer[sizeof(SaveHeader) + sizeof(Profile) * MAX_PROFILES];
    SaveHeader header = { SAVE_MAGIC, SAVE_VERSION, count, (int)sizeof(Profile) };

    memcpy(buffer, &header, sizeof(header));
    memcpy(buffer + sizeof(header), profiles, sizeof(Profile) * count);

    return SaveFileData(PROFILES_FILE, buffer, (int)(sizeof(header) + sizeof(Profile) * count));
}

// Reads the profiles and returns how many there are. Files of older versions work too: what they do not have
// stays 0.
int LoadProfiles(Profile* profiles)
{
    int size = 0;
    unsigned char* data = LoadFileData(PROFILES_FILE, &size);
    if (data == NULL) return 0;

    int count = 0;
    if (size >= (int)sizeof(SaveHeader))
    {
        SaveHeader header;
        memcpy(&header, data, sizeof(header));

        // Files from older versions have a smaller Profile (fields were only ever added at
        // the end): their part is copied and the new fields stay zero (= no picture)
        if (header.magic == SAVE_MAGIC && header.version == SAVE_VERSION &&
            header.structSize > 0 && header.structSize <= (int)sizeof(Profile) &&
            header.count >= 1 && header.count <= MAX_PROFILES &&
            size == (int)(sizeof(SaveHeader) + header.structSize * header.count))
        {
            memset(profiles, 0, sizeof(Profile) * MAX_PROFILES);
            for (int i = 0; i < header.count; i++)
                memcpy(&profiles[i], data + sizeof(header) + header.structSize * i, header.structSize);
            count = header.count;
        }
    }

    UnloadFileData(data);
    return count;
}
