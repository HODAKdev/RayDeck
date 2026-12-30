#include "ui/widgets/rows.h"
#include "ui/language.h"
#include "ui/layout.h"
#include "ui/draw/menu_icons.h"
#include "ui/draw/ui.h"

#include <math.h>
#include <stdio.h>

// The list between BeginRows and EndRows
static struct
{
    RowPass   pass;
    int       id, sel, count, press, slide;
    bool      arrow;
    float     scroll, dt;
    Vector2   mouse;
    RowChange change;
} gRows;

// Starts a list of rows. The same rows are gone through three times: to count, to change and to draw them
// ("pass").
void BeginRows(RowPass pass, int id, int sel, float scroll, const Frame& f)
{
    gRows = { pass, id, sel, 0, 0, 0, false, scroll, f.dt, f.mouse, { false, SND_TOGGLE, 1.0f } };
}

// Tells the selected row that it was pressed, before the pass that changes it.
void      PressRow(int press, int slide, bool arrow) { gRows.press = press; gRows.slide = slide; gRows.arrow = arrow; }
// Ends the list and returns the number of its rows.
int       EndRows(void) { return gRows.count; }
// Was a value changed, and what should it sound like?
RowChange GetRowChange(void) { return gRows.change; }
// Says that a value was changed, so it is saved and heard.
void      RowChanged(UiSound sound, float pitch) { gRows.change = { true, sound, pitch }; }

// ----- Look of a row -----

// DrawSelector and DrawToggle end 30 px before the right edge of a row, here it is SETTINGS_ROW_PAD
Rectangle RowControlRect(Rectangle row) { row.width += 30.0f - SETTINGS_ROW_PAD; return row; }

// Texts of a row: dark on a white highlight
static Color RowInk(bool sel, float vis) { return Fade(sel && FOCUS_WHITE ? Color{ 20, 20, 40, 255 } : UiTextInk(), vis); }

// Look of one row, the texts are translated here.
void DrawRow(Rectangle rr, int id, bool sel, float vis, float dt, int icon, const char* label, const char* sub, int subEnd)
{
    DrawRowTexts(rr, id, sel, vis, dt, icon, Tr(label), Tr(sub), subEnd);
}

// The same without translating, for names of files and such. Change the look of all rows in the app here.
void DrawRowTexts(Rectangle rr, int id, bool sel, float vis, float dt, int icon, const char* label, const char* sub, int subEnd)
{
    // Focus ring (or the old pulsing glow) around the highlighted row
    const float radius = 0.1f * rr.height;          // Round corners, the ring follows them
    static float focusAnim[256] = { 0 };            // The see-through highlight fades, the white one jumps with its text
    float focus = ButtonFocus(focusAnim[id % 256], sel, dt);
    if (FOCUS_WHITE) focus = sel ? 1.0f : 0.0f;
    DrawRowBox(rr, radius, focus, vis);

    const RowStyle st = GetRowStyle(rr.height);
    const int textX = (int)rr.x + st.textX;
    if (SETTINGS_ICONS)                             // Like the texts: white or in the color of the background
    {
        DrawMenuIcon(icon, Vector2{ rr.x + st.iconX, rr.y + rr.height / 2.0f }, st.icon, RowInk(sel, vis));
    }
    UiTextEdge(label, (float)textX, (int)rr.y + st.labelY, st.label, RowInk(sel, vis));
    Color dimColor = sel && FOCUS_WHITE ? Fade(Color{ 70, 70, 100, 255 }, vis) : Fade(UiTextInkSmall(), 0.6f * vis);
    UiTextEdge(UiCutText(sub, st.sub, subEnd - 20 - textX).c_str(), (float)textX, (int)rr.y + st.subY, st.sub, dimColor);
}

// ----- One row of the list -----

struct Row
{
    int       index, id;
    Rectangle r;
    bool      sel;
    float     vis;          // Rows scrolling out fade away
    bool      draw;         // Draw it now
};

// Place and state of the next row in the list.
static Row NextRow(void)
{
    Row row;
    row.index = gRows.count++;
    row.id = gRows.id + row.index;
    row.r = GetSettingsRowRect(row.index, gRows.scroll);
    row.sel = row.index == gRows.sel;
    row.vis = ListRowFade(row.r.y, row.r.y + row.r.height);
    row.draw = gRows.pass == ROWS_DRAW && row.vis > 0.0f;
    return row;
}

// Direction it was pressed in, 0 = not pressed
static int Pressed(const Row& row) { return gRows.pass == ROWS_UPDATE && row.sel ? gRows.press : 0; }

// Right edge of what is inside the row.
static float RowRight(const Row& row) { return row.r.x + row.r.width - SETTINGS_ROW_PAD; }

// Box, icon, texts and the value as a plain text. The second line never runs into a long value (name of an account)
static void DrawValueRow(const Row& row, int icon, const char* label, const char* sub, const char* value)
{
    const RowStyle st = GetRowStyle(row.r.height);
    DrawRow(row.r, row.id, row.sel, row.vis, gRows.dt, icon, label, sub, (int)RowRight(row) - UiMeasure(value, st.value));
    UiTextRight(value, RowRight(row), row.r.y + row.r.height / 2.0f, st.value, RowInk(row.sel, row.vis));
}

// The same with the arrows and dots (count = -1: only the arrow ">")
static void DrawSelectorRow(const Row& row, int icon, const char* label, const char* sub, const char* value, int index, int count)
{
    const RowStyle st = GetRowStyle(row.r.height);
    DrawRow(row.r, row.id, row.sel, row.vis, gRows.dt, icon, label, sub, (int)RowRight(row) - UiMeasure(value, st.value));
    DrawSelector(RowControlRect(row.r), value, index, count, row.sel, row.vis, row.id, (float)st.value);
}

// ----- Kinds of rows -----

// Common part of Toggle and ToggleInv, "whenOn" = the value that means on.
static bool ToggleRow(const char* label, const char* sub, int icon, bool* value, bool whenOn)
{
    const Row row = NextRow();
    if (row.draw)
    {
        DrawRow(row.r, row.id, row.sel, row.vis, gRows.dt, icon, label, sub, (int)RowRight(row));
        DrawToggle(RowControlRect(row.r), *value == whenOn, row.sel, row.vis, row.id, UiTextInk(), GetRowStyle(row.r.height).scale);     // White like the texts
    }
    const int press = Pressed(row);
    if (press == 0) return false;
    if (gRows.arrow && (press > 0) == (*value == whenOn)) return false;     // Already on that side
    *value = !*value;
    RowChanged(*value == whenOn ? SND_ON : SND_OFF);
    return true;
}
// Row with a switch.
bool Toggle(const char* label, const char* sub, int icon, bool* on) { return ToggleRow(label, sub, icon, on, true); }
// Row with a switch for a value that is saved the other way round ("noParallax": false = on).
bool ToggleInv(const char* label, const char* sub, int icon, bool* off) { return ToggleRow(label, sub, icon, off, false); }

// Row with a value between arrows, when the caller chooses the next value. Returns -1 / +1, 0 = not pressed.
int Selector(const char* label, const char* sub, int icon, const char* value, int index, int count)
{
    const Row row = NextRow();
    if (row.draw)
    {
        if (count > 0) DrawSelectorRow(row, icon, label, sub, value, index, count);
        else           DrawValueRow(row, icon, label, sub, value);
    }
    const int dir = Pressed(row);
    // LEFT / RIGHT stop at the first and last choice like the switches, ENTER and a click go around
    if (gRows.arrow && count > 0 && (index + dir < 0 || index + dir >= count)) return 0;
    return dir;
}

// Row with several choices, the value is the number of the choice.
bool SelectIndex(const char* label, const char* sub, int icon, int* index, std::initializer_list<const char*> names)
{
    const int count = (int)names.size();
    const int now = *index >= 0 && *index < count ? *index : 0;
    const int dir = Selector(label, sub, icon, Tr(names.begin()[now]), now, count);
    if (dir == 0) return false;
    *index = (now + dir + count) % count;
    RowChanged();
    return true;
}

// The widest value keeps its place on the right, so the slider does not move when the value changes
static Rectangle SliderRect(Rectangle row, float min, float step, int steps, const char* format, const char* widest)
{
    const float w = 220.0f, gap = 18.0f;
    const int   size = GetRowStyle(row.height).value;
    float valueW = 0.0f;
    for (int i = 0; i <= (widest != NULL ? 0 : steps); i++)
    {
        char text[32];
        snprintf(text, sizeof(text), format, min + i * step);
        const char* t = widest != NULL ? widest : text;
        valueW = fmaxf(valueW, UiInkRight(t, size) - UiInkLeft(t, size));
    }
    float right = roundf(row.x + row.width - SETTINGS_ROW_PAD - valueW - gap);
    return Rectangle{ right - w, row.y, w, row.height };
}

// Row with a slider from min to max by "step". "format" is the text of the value, like "%g%%".
bool Slider(const char* label, const char* sub, int icon, float* value, float min, float max, float step,
            const char* format, const char* widest, bool dim)
{
    const Row row = NextRow();
    const int steps = (int)((max - min) / step + 0.5f), now = (int)((*value - min) / step + 0.5f);
    const int dir = gRows.pass == ROWS_UPDATE && row.sel ? gRows.slide : 0;
    if (!row.draw && dir == 0) return false;

    const Rectangle s = SliderRect(row.r, min, step, steps, format, widest);
    if (row.draw)
    {
        const RowStyle st = GetRowStyle(row.r.height);
        const float    middle = row.r.y + row.r.height / 2.0f;
        char text[32];
        snprintf(text, sizeof(text), format, *value);
        DrawRow(row.r, row.id, row.sel, row.vis, gRows.dt, icon, label, sub, (int)s.x);
        UiTextRight(text, RowRight(row), middle, st.value, RowInk(row.sel, row.vis));
        DrawSlider(s.x, s.x + s.width, middle, now / (float)steps, dim, row.vis, row.id, UiTextInk());
        return false;
    }

    // A step with the arrows, or a click on the slider
    int next = now + dir;
    if (MouseClicked())
    {
        if (gRows.mouse.x < s.x) return false;
        next = (int)roundf((gRows.mouse.x - s.x - 8.0f) / (s.width - 16.0f) * steps);
    }
    next = next < 0 ? 0 : next > steps ? steps : next;
    if (next == now) return false;
    *value = min + next * step;
    RowChanged(SND_SLIDER, SliderPitch(next / (float)steps));
    return true;
}

// Row that opens something, true = it was pressed.
bool Link(const char* label, const char* sub, int icon, const char* value, bool arrow)
{
    const Row row = NextRow();
    if (row.draw)
    {
        if (arrow) DrawSelectorRow(row, icon, label, sub, value, -1, -1);
        else       DrawValueRow(row, icon, label, sub, value);
    }
    return Pressed(row) > 0;        // LEFT: nothing
}
