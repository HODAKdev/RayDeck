#pragma once

#include "core/types.h"

// ------------------------------------------------------------------------------------
// Console settings
// ------------------------------------------------------------------------------------

// Loads the settings (defaults are used if the file is missing or not valid)
void LoadSettings(Settings* s);

// Writes the settings to disk
void SaveSettings(const Settings* s);
int  GetEffectStrength(const Settings& s);  // Background effect, 10 .. 100 %
int  GetTransparency(const Settings& s);    // 0 (solid) .. 100 %
float GetBlur(const Settings& s);           // For BlurScreen in UI px: 0 = off, also when nothing shows through
int  GetPopupDim(const Settings& s);        // 0 .. 100 %
float GetPopupBorder(const Settings& s);    // 1 .. POPUP_BORDER_MAX px
float GetSettingsRowH(const Settings& s);   // SETTINGS_ROW_H_MIN .. SETTINGS_ROW_H_MAX px
float GetRingThick(const Settings& s);      // 1 .. FOCUS_RING_MAX px
void  SetRingThick(Settings& s, float px);
float GetTabLineThick(const Settings& s);   // The same for the line under the focused tab
void  SetTabLineThick(Settings& s, float px);
float GetMenuLight(const Settings& s);      // Color added to the boxes of the menus, 0 .. MENU_LIGHT_MAX %
float GetCenterShade(const Settings& s);    // Shadow of the control center, 0 .. 100 %
float GetTopBarIconSize(const Settings& s); // TOPBAR_ICON_MIN .. TOPBAR_ICON_MAX %

// ------------------------------------------------------------------------------------
// Profile helpers (PIN hashing, saving and loading)
// ------------------------------------------------------------------------------------

// Compares two names ignoring upper/lower case
bool NamesEqualIgnoreCase(const char* a, const char* b);

// Hashes a PIN together with the profile name (FNV-1a, 32 bit).
// This is only a family "lock" - it keeps kids out, it is not real security.
unsigned int HashPin(const char* name, const char* pin);

// Writes the first "count" profiles to disk
bool SaveProfiles(const Profile* profiles, int count);

// Reads the profiles from disk. Returns the number of profiles, or 0 if the file
// is missing or not valid.
int LoadProfiles(Profile* profiles);
