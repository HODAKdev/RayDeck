#pragma once

// ------------------------------------------------------------------------------------
// Rows of the settings, one call per row (like ImGui). A list is a function that calls them in order:
//
//     static void SoundRows(App& app)
//     {
//         ToggleInv("Sounds", "Clicks and effects of the launcher", MI_NOTE, &app.settings.muted);
//         if (Select("Speed", "How fast it is", MI_GAUGE, &app.settings.speed, { "Slow", "Fast" })) ApplySpeed();
//     }
//
// The function runs a few times per frame: to count the rows, to change the highlighted one and to draw them all
// (BeginRows .. EndRows). So a new option is only one new call: its place, scrolling, keys, sound and saving follow.
// The texts are translated here (ui/language.h). Only the values of Selector and Link, and texts put together with
// snprintf, need Tr() from the caller.
// Every row function returns true only when its value was just changed (or the row pressed).
// ------------------------------------------------------------------------------------

#include "audio/sound.h"
#include "core/app.h"

#include <initializer_list>

enum RowPass { ROWS_COUNT, ROWS_UPDATE, ROWS_DRAW };

// "id" = number of the first row, for the fades (every list has its own, 0 .. 255)
void BeginRows(RowPass pass, int id, int sel, float scroll, const Frame& f);
// After BeginRows(ROWS_UPDATE): -1 left, +1 right / ENTER, 0 nothing. "slide" is for the sliders (held arrows repeat).
// "arrow" = LEFT / RIGHT was pressed, not ENTER or a click: a switch then goes to that side (left = off, right = on)
void PressRow(int press, int slide, bool arrow);
int  EndRows(void);                         // Number of the rows

// A value was changed since BeginRows: save the settings, then play this sound
struct RowChange { bool any; UiSound sound; float pitch; };
RowChange GetRowChange(void);
void      RowChanged(UiSound sound = SND_TOGGLE, float pitch = 1.0f);   // Only needed after Selector and Link, the others call it

// On / off switch. ToggleInv is for the settings that are saved the other way round (hideHints, noParallax): on = false
bool Toggle(const char* label, const char* sub, int icon, bool* on);
bool ToggleInv(const char* label, const char* sub, int icon, bool* off);

// Several choices with arrows and dots. The value is the number of the choice. LEFT / RIGHT stop at the ends, ENTER goes around
bool SelectIndex(const char* label, const char* sub, int icon, int* index, std::initializer_list<const char*> names);
template <typename T> bool Select(const char* label, const char* sub, int icon, T* value, std::initializer_list<const char*> names)
{
    int index = (int)*value;
    if (!SelectIndex(label, sub, icon, &index, names)) return false;
    *value = (T)index;
    return true;
}

// The same look when the caller works out the next choice: returns the direction (-1 / +1), 0 = not pressed
int Selector(const char* label, const char* sub, int icon, const char* value, int index, int count);

// Slider min .. max. "format" is the text of the value. "widest": the longest text that has to fit right of the slider,
// so the sliders of one list start at the same place (NULL = the longest value of this one). "dim" = it has no effect now
bool Slider(const char* label, const char* sub, int icon, float* value, float min, float max, float step,
            const char* format = "%g", const char* widest = NULL, bool dim = false);

// Row that opens or does something: true = pressed. "arrow" = ">" behind the value
bool Link(const char* label, const char* sub, int icon, const char* value, bool arrow = true);

// Only the look of a row: box with its focus, icon and two lines of text; the second line is cut before subEnd
void      DrawRow(Rectangle r, int id, bool sel, float vis, float dt, int icon, const char* label, const char* sub, int subEnd);
void      DrawRowTexts(Rectangle r, int id, bool sel, float vis, float dt, int icon, const char* label, const char* sub, int subEnd);     // The same, but the texts are not translated (names of files)
Rectangle RowControlRect(Rectangle row);    // For DrawSelector and DrawToggle: they end SETTINGS_ROW_PAD before the edge
