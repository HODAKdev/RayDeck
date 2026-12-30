#pragma once

#include "core/types.h"

#include <functional>
#include <string>

// The UI font used for all text (loaded in main() after the window is created)
extern Font gFont;

// Loads a TTF that stays smooth when drawn smaller than "size" (mipmaps + padded atlas).
// Falls back to raylib's default font when the file is missing.
Font LoadUiFont(const char* path, int size, const int* codepoints, int count);

// Draws text with the custom UI font (same arguments as raylib's DrawText)
void UiText(const char* text, int x, int y, int fontSize, Color color);
void UiTextEdge(const char* text, float x, int y, int fontSize, Color color);     // The first letter starts exactly at x

// Returns the width of a text in pixels when drawn with the custom UI font
int UiMeasure(const char* text, int fontSize);

// Mouse input, so DISABLE_MOUSE (config.h) can switch the mouse off in one place:
// a left click this frame / the wheel movement (false / 0 when the mouse is disabled)
bool  MouseClicked(void);
float MouseWheel(void);

// Arrows (keyboard or gamepad d-pad) with auto-repeat while held: true on the press, then
// after NAV_REPEAT_DELAY every NAV_REPEAT_RATE seconds (faster the longer it is held).
// Call each one at most once per frame.
bool NavLeft(void);
bool NavRight(void);
bool NavUp(void);
bool NavDown(void);
void SetNavRepeatEnabled(bool on);      // Settings > Controls > Hold to repeat

// Text whose capital letters are vertically centered on "middleY" (lines up texts of
// different sizes and icons on one row, e.g. the top bar)
void  UiTextMiddle(const char* text, int x, float middleY, int fontSize, Color color);
void  UiTextMiddleBold(const char* text, int x, float middleY, int fontSize, Color color);   // Faked bold (drawn twice)
float UiCapMiddle(int fontSize);
float UiCapTop(int fontSize);       // From the top of a text line to the top of its capital letters
float UiCapHeight(int fontSize);    // Height of the capital letters
float UiInkLeft(const char* text, int fontSize);   // From the text x to where its first letter really starts (its empty side)
float UiInkRight(const char* text, int fontSize);  // From the text x to where its last letter really ends
void  UiTextRight(const char* text, float right, float middleY, int fontSize, Color color);     // The last letter ends exactly at right, capitals centered on middleY

// Draws text horizontally centered around centerX
void DrawTextCentered(const char* text, int centerX, int y, int fontSize, Color color);

// Hint bar text centered around centerX, e.g. "[ESC] Back    [ENTER] Select": every [KEY]
// is drawn as a keyboard key or Xbox button icon, for the device used last (hints.cpp).
// "[F|button_y] Favorite" names the gamepad button; hints without one are hidden on the gamepad.
void DrawHintBar(const char* text, int centerX, int y, int fontSize, Color color);
// Same hints in the bottom-right corner over a dark strip (black fading up into the picture)
void DrawBottomHints(const char* text, float alpha = 1.0f);
void SetBottomHintsFade(float alpha);        // All hints drawn after it: 0 = hidden .. 1 (the control center hides those of the screen behind it)
void SetBottomHintsVisible(bool on, bool strip, float dt);     // Every frame: Settings > Controls > Button hints, Developer > Hints background (they fade in and out)
void UpdateInputDevice(void);      // Every frame: notices whether keyboard or gamepad is used
bool GamepadUsed(void);

// Returns a nice avatar color for the profile with the given index
Color PaletteColor(int i);

// On / off switch at the right end of a settings row (like on a phone): an outline when off, filled
// when on, the knob slides over. "selected" = the row is the white highlighted one (colors swap).
// "id" keeps the slide animation of each switch apart (any number that is unique on the screen).
// Sizes of the things in a row of the settings and system info: they shrink with the height of the row
struct RowStyle
{
    int   label, sub, value;        // Font sizes: name, second line, value on the right
    int   labelY, subY;             // Top of the two lines from the top of the row: together they are in its middle
    float icon;                     // Size of the icon
    float iconX;                    // Its middle from the left edge of the row: the widest icon starts SETTINGS_ROW_PAD px in
    int   textX;                    // Start of the texts, from the left edge of the row
    float scale;                    // The switch
};
RowStyle GetRowStyle(float rowH);
// Background and focus of a row. "solid" (1 - Transparency) = a piece of the background under it covers the particles, so only they
// disappear; "clear" (Row background off) = only the highlighted row has a background
void SetRowLook(float solid, bool clear, bool white, Color top, Color bottom);     // Every frame, with the colors of the background
void DrawRowBox(Rectangle r, float radius, float focus, float alpha);
bool WhiteRows();                           // Row color = White: the scroll bar next to the rows is white too
// "color" (also below): BLANK = the color of the icons (UiInk)
void DrawToggle(Rectangle row, bool on, bool selected, float alpha, int id, Color color = BLANK, float scale = 1.0f);

// Slider from "left" to "right" around the line "y": the filled part and the knob move smoothly to "value" (0..1).
// "dim" = it has no effect now (sounds off). "id": as in DrawToggle
void DrawSlider(float left, float right, float y, float value, bool dim, float alpha, int id, Color color = BLANK);
const float TOGGLE_W = 52.0f, TOGGLE_H = 28.0f;

// Value with several choices at the right end of a settings row: the value with small arrows on both
// sides (only on the highlighted row) and a dot per choice
// under it, right-aligned (no dots for more than 8 choices). "index" = the current choice, 0 .. count - 1.
// Everything hangs on the right end of the row. Not highlighted, the value ends on the row margin like
// the other values; highlighted, it slides left and the arrows fade in. "id": as in DrawToggle.
// count < 0: a row that opens something (screen, keyboard, Windows settings): only the right arrow, always
// shown (no slide), no dots.
void DrawSelector(Rectangle row, const char* text, int index, int count, bool selected, float alpha, int id, float fs = 24.0f);

// Draws a filled 5-point star (used for favorites and ratings)
void DrawStarShape(Vector2 c, float outerR, Color col);
void DrawPlayTriangle(Rectangle box, Color col);     // Soft-edged "play" triangle pointing right, filling box
void DrawSmoothDot(Vector2 c, float r, Color col);   // Soft-edged round dot
void DrawCheckMark(Vector2 c, float size, Color col);           // Soft edges, c = middle
void DrawCrossMark(Vector2 c, float size, Color col);
void DrawAboutMark(Vector2 c, float size, Color col);           // A wave: "about the same"
void DrawSoftRoundedRect(Rectangle r, float radius, Color c);   // Exact round corners, soft edges
void DrawSoftCircleOutline(Vector2 c, float r, Color col);      // Empty circle, soft edges
void DrawSoftRoundedImage(Texture2D tex, Rectangle src, Rectangle r, float radius, Color top, Color bottom);   // The same with an image
void DrawSoftRoundedGradient(Rectangle r, float radius, Color top, Color bottom);
void BlurScreen(float size);                                    // Blurs what is drawn so far for DrawBlur, in UI px, 0 = DrawBlur draws nothing. Call it before the boxes
void DrawBlur(Rectangle r, float radius, float alpha);          // The blurred screen under a see-through box, draw the box over it
void SetFocusRingTint(Color c);                                  // Every frame: color of the focus (white, or the color of the game)
Color FocusRingTint(void);
Color BrightColor(Color c);                                      // The same hue, bright enough for texts and lines on a dark background
Color UiInk(void);                                               // Icons, tabs, clock: white with a bit of the game's color (UI_GAME_COLOR)
// Tile of a game without its cover: dark, with a bit of the current color. title = NULL while the cover loads (it breathes)
void DrawCoverPlaceholder(Rectangle r, float radius, const char* title, int fontSize, float alpha);
Color UiPanel(Color dark);                                       // Dark panels: "dark" as it is, or the same darkness in the color of the game (BUTTON_GAME_COLOR)
Color UiInkSmall(void);                                          // The same for small text (UI_GAME_COLOR_SMALL)
Color UiFill(float alpha);                                       // See-through background of buttons and labels (BUTTON_GAME_COLOR)
void SetFocusRingPulse(bool on);                                  // Every frame: Settings > Appearance > Focus style
void DrawTabLine(float x0, float x1, float y, float thick, Color c);       // Line under a focused tab, y = its top, on whole pixels of the window
void  SetFocusRingThick(float px);        // Settings > Appearance > Focus thickness
float FocusRingThick(void);
void DrawFocusRing(Rectangle r, float radius, float alpha, Color tint = BLANK);     // The ring around a focused thing (FOCUS_RING_*), r = the thing itself; BLANK = SetFocusRingTint()
void DrawFocusEdge(Rectangle r, float radius, float alpha, Color tint = BLANK);      // The same ring right on its edge, for see-through things
void DrawFocusBox(Rectangle r, float radius, float base, float focus, float alpha);   // Row / key / button + its focus look; base = whiteness without the focus

// Buttons of the main menu and the game details (BUTTON_FOCUS_RING). focus 0..1 comes from ButtonFocus(),
// which fades it in "anim" (one per button, call it once per frame)
float ButtonFocus(float& anim, bool focused, float dt);
Color ButtonInk(float focus);                      // Text / icon: white, dark on the focused button with FOCUS_WHITE
void  DrawPopupWindow(Rectangle r, float alpha, float border = POPUP_BORDER, float radius = POPUP_RADIUS);   // Small dark window with a thin border around r ("..." menu, top bar icons)
// The box of the small keyboard in the chosen look (PanelStyle), and the round corners of the keys on it.
// Needs SetRowLook: its color comes from the background, so it looks like the rows of the settings there and dims pictures under it
void  SetPanelStyle(int style);                                             // Every frame
int   GetPanelStyle();
void  DrawPanel(Rectangle r, float alpha, float border);
float PanelKeyRadius();
void  DrawPanelKey(Rectangle r, float base, float focus, float alpha);      // One key, base = whiteness without the focus
void  DrawBoxBase(Rectangle r, float radius, float alpha);                  // The dark base of a box over pictures in the color of the panel, how much of it: "solid" of SetRowLook
void  SetPanelBase(Color c);                                              // Dark color of the panel, BLANK = from the background
// Everything drawn in between is this much visible (0..1), whatever colors it has
void  BeginUiFade(float alpha);
void  EndUiFade();
// Texts: like UiInk / UiInkSmall (icons, switches), or white (settings: Menu texts / Colored texts in settings)
void  SetWhiteTexts(bool white, float dt);         // Every frame, changes smoothly
Color UiTextInk();
Color UiTextInkSmall();
Color UiInkDark();                                 // Dark ink on a light part (switch, white circle): a dark shade of the color of the game
void  SetButtonStyle(int style);                   // Every frame: ButtonStyle (Settings > Appearance > Selected button)
int   GetButtonStyle();
Color ButtonFillInk(float focus);                  // Text / icon on DrawButtonShape
void  DrawButtonRing(Rectangle r, float radius, float focus);      // Only its line (profile picture)
void  DrawButtonShape(Rectangle r, float radius, float focus, float alpha = 1.0f);

// Draws "rating" filled stars out of 5, starting at x (left aligned)
void DrawRating(int rating, float x, float y);

// Draws a gear icon: 8 teeth around a ring
void DrawGear(Vector2 c, float r, Color col);

// Draws the power symbol: an open ring with a line at the top
void DrawPowerIcon(Vector2 c, float r, Color col);
void DrawMenuIcon(int icon, Vector2 c, float size, Color col);         // MenuIcon (ui/draw/menu_icons.h), soft edges

// Highlight of the selected item (console style): dark glass, a light
// sweeping across it and a thin border that lights up where the light passes
void DrawSelectionCard(Rectangle r, float roundness, double time, float alpha);

// Draws the themed gradient background and the floating particles
void DrawBackground(const Theme* theme, const Particle* particles, double time);

// The two parts of DrawBackground (game art is drawn between them)
void DrawBackgroundGradient(const Theme* theme, float alpha = 1.0f);
// Background particles in the chosen ParticleStyle (bubbles, rain, snow, off)
void UpdateParticles(Particle* particles, int style, float dt);
void DrawParticles(const Particle* particles, double time, int style, float alpha = 1.0f);
// Parallax: the UI in front scrolled by dx / dy px (right / down = positive), the particles follow a bit
void ParticlesParallax(float dx, float dy);
// Settings > Appearance > Background effect: warm light from the top left corner, added to the background under the particles
// "tint" = the color of the light, BLANK = its own
void DrawLightBeam(double time, float alpha = 1.0f, Color tint = BLANK);
// ... many swaying rays from above, like under water
void DrawWaterLight(double time, float alpha = 1.0f, Color tint = BLANK);
// ... or ribbons of colored light, a whole background (ui_ribbons.cpp). They start with an intro of 12 s, after ResetRibbons again
void DrawRibbons(float alpha, float strength = 1.0f);
void ResetRibbons();
void SetParallaxEnabled(bool on);       // Settings > Appearance > Parallax

// Draws a round avatar with the first letter of the name
void DrawAvatar(Vector2 center, float radius, Color color, const char* name, float alpha = 1.0f);

// Largest font size (from "size" down to "minSize") at which the text fits into maxWidth
int UiFitSize(const char* text, int size, int maxWidth, int minSize);
// Wraps a description into at most maxLines lines; too long: whole sentences only, as many as fit. Returns the lines used
std::string UiCutText(const char* text, int size, int maxWidth);     // Too long even at this size: cut, with "..." at the end
int UiWrapSentences(const char* source, int fontSize, int maxW, char lines[][256], int maxLines);

// Draws a cover image into a rectangle. Images with the same shape fill it (cropped a bit
// if needed), very different shapes (wide header images) are fitted inside.
void DrawCoverImage(Texture2D tex, Rectangle r, Color background, float alpha, float radius = 0.0f);     // radius = round corners

// Thin vertical scroll bar from top to bottom at x: "view" px of "content" px are visible,
// scrolled by "scroll" px. Nothing is drawn when everything fits.
void DrawScrollBar(float x, float top, float bottom, float view, float content, float scroll);

// Alpha 0..1 of an item from y "top" to "bottom" in a scrolling list (settings, licenses): it
// fades out over SCROLL_FADE px before it reaches the top / bottom of the scroll bar, so
// nothing is drawn past them. scroll / maxScroll: current and largest scroll position.
float ScrollFade(float top, float bottom, float scroll, float maxScroll);

// Lists with section titles (settings, system info): the title of the section on top stays at the top of the list.
// ListRowFade: visibility of a row (it is gone before it touches that title).
// ListTitleFade: visibility of a title; moves "y" (top of its line) to where it is drawn. It comes with the
// first row of its section and goes away with the last one
// ListScrollTarget: where the list has to stop so row "sel" is visible: always with a whole row right under the
// title, no half faded ones. rowTop(i) = top of a row in the unscrolled list (y on the screen)
float ListRowFade(float top, float bottom);
float ListTitleFade(float& y, float firstRowBottom, float lastRowTop);
float ListScrollTarget(int sel, float scroll, float rowH, const std::function<float(int)>& rowTop);
// Scroll bar of such a list: from the top edge of the first row to the bottom edge of the last whole one, not from the title
void  DrawListScrollBar(float rowH, float rowGap, float scroll, float maxScroll, float x = SCROLLBAR_X);
