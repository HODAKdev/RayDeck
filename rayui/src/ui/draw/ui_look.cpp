// Look of ui.h: colors taken from the game, focus ring, buttons, rows and windows
#include "ui/draw/ui.h"
#include "ui/draw/ui_parts.h"
#include "ui/layout.h"

#include "rlgl.h"

#include <algorithm>
#include <math.h>
#include <vector>

static bool gRingPulse = false;         // true = the whole ring pulses, false = the passing light
// Should the ring of the focus breathe?
void SetFocusRingPulse(bool on) { gRingPulse = on; }
static Color gRingTint = WHITE;
// Color of the focus for everything that is drawn after it.
void  SetFocusRingTint(Color c) { gRingTint = c; }
// Color of the focus now, to change it for a while and put it back.
Color FocusRingTint(void) { return gRingTint; }
// The same color made bright enough to be seen on a dark background.
Color BrightColor(Color c)
{
    Vector3 hsv = ColorToHSV(c);
    Color   out = ColorFromHSV(hsv.x, fminf(fmaxf(hsv.y, 0.45f), 0.8f), 1.0f);

    // Blue and red look dark even at full brightness: a bit of white until they are light enough
    float light = (0.299f * out.r + 0.587f * out.g + 0.114f * out.b) / 255.0f;
    if (light < 0.55f) out = MixColor(out, WHITE, (0.55f - light) / (1.0f - light));
    return out;
}
// Color of the icons and large texts: white with a bit of the color of the game.
Color UiInk(void) { return MixColor(WHITE, gRingTint, UI_GAME_COLOR); }
// The same for small texts.
Color UiInkSmall(void) { return MixColor(WHITE, gRingTint, UI_GAME_COLOR_SMALL); }
// Color of a dark area, with a bit of the color of the game when BUTTON_GAME_COLOR is on.
Color UiPanel(Color dark)
{
    if (!BUTTON_GAME_COLOR) return dark;
    float colored = fminf((255 - std::min(gRingTint.r, std::min(gRingTint.g, gRingTint.b))) / 60.0f, 1.0f);
    float k = std::max(dark.r, std::max(dark.g, dark.b)) / 255.0f;
    return MixColor(dark, Color{ (unsigned char)(gRingTint.r * k), (unsigned char)(gRingTint.g * k), (unsigned char)(gRingTint.b * k), dark.a }, colored);
}
// See-through background of buttons.
Color UiFill(float alpha)
{
    if (!BUTTON_GAME_COLOR) return Fade(WHITE, alpha);
    // The full color, or it would not be seen; a bit stronger, because a color is darker than white
    float colored = fminf((255 - std::min(gRingTint.r, std::min(gRingTint.g, gRingTint.b))) / 60.0f, 1.0f);
    return Fade(gRingTint, fminf(alpha * (1.0f + 0.5f * colored), 1.0f));
}

// The ring around a focused thing: "r" = the thing itself, "radius" of its corners (half its height = round).
// Built from small colored quads, so its brightness can change along the way; the edges are soft
void DrawTabLine(float x0, float x1, float y, float thick, Color c)
{
    const float scale = fminf((float)GetScreenWidth() / SCREEN_W, (float)GetScreenHeight() / SCREEN_H);
    const float offY = (GetScreenHeight() - SCREEN_H * scale) / 2.0f;
    const float h = fmaxf(1.0f, roundf(thick * scale)) / scale;
    DrawSoftRoundedRect(Rectangle{ x0, (roundf(offY + y * scale) - offY) / scale, x1 - x0, h }, h / 2.0f, c);
}

static float gRingThick = FOCUS_RING_THICK;
// Thickness of the ring from the settings.
void  SetFocusRingThick(float px) { gRingThick = px; }
// Thickness of the ring now.
float FocusRingThick(void) { return gRingThick; }

// Ring around the outside of a thing, with a gap. Give it the rectangle of the thing itself, the gap is added
// here.
void DrawFocusRing(Rectangle r, float radius, float alpha, Color tint)
{
    if (alpha <= 0.0f) return;
    if (tint.a == 0) tint = gRingTint;
    const float d = FOCUS_RING_GAP + gRingThick;
    const float x0 = r.x - d, y0 = r.y - d, x1 = r.x + r.width + d, y1 = r.y + r.height + d;
    const float rad = fminf(radius + d, fminf(x1 - x0, y1 - y0) / 2.0f);

    // Outline clockwise from the top left: position, direction outwards
    struct Point { Vector2 p, n; };
    static std::vector<Point> pts;
    pts.clear();
    auto add = [](Vector2 p, Vector2 n) { pts.push_back(Point{ p, n }); };
    const Vector2 center[4] = { { x1 - rad, y0 + rad }, { x1 - rad, y1 - rad }, { x0 + rad, y1 - rad }, { x0 + rad, y0 + rad } };
    const Vector2 normal[4] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };         // Side before each corner
    for (int k = 0; k < 4; k++)
    {
        Vector2 n = normal[k], from = center[(k + 3) % 4], to = center[k];
        int steps = (int)(hypotf(to.x - from.x, to.y - from.y) / 6.0f) + 1;         // Side
        for (int i = 0; i < steps; i++)
        {
            float t = (float)i / steps;
            add(Vector2{ from.x + (to.x - from.x) * t + n.x * rad, from.y + (to.y - from.y) * t + n.y * rad }, n);
        }
        for (int i = 0; i < 20; i++)                                                // Corner
        {
            float a = (-90.0f + 90.0f * (k + i / 20.0f)) * DEG2RAD;
            Vector2 m = { cosf(a), sinf(a) };
            add(Vector2{ to.x + m.x * rad, to.y + m.y * rad }, m);
        }
    }
    add(pts[0].p, pts[0].n);                                                        // Closed

    // Tilted light: how far each point is along a slanted axis (-1 = top left .. 1 = bottom right end)
    const Vector2 axis = { 0.857f, 0.515f }, mid = { (x0 + x1) / 2.0f, (y0 + y1) / 2.0f };
    const float   reach = (x1 - x0) / 2.0f * axis.x + (y1 - y0) / 2.0f * axis.y;
    // One way only: comes from outside (-2.2), leaves on the other end (2.2), then a pause
    const float   light = -2.2f + 4.4f * fminf((float)fmod(GetTime(), FOCUS_RING_TIME) / FOCUS_RING_PASS, 1.0f);
    const float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 4.0f);
    // How lit a point is (0..1). A colored ring is less see-through, or the background would eat its color
    const float colored = fminf((255 - std::min(tint.r, std::min(tint.g, tint.b))) / 60.0f, 1.0f);      // 0 = white .. 1
    auto lit = [&](const Point& q)
        {
            if (gRingPulse) return pulse;
            float away = ((q.p.x - mid.x) * axis.x + (q.p.y - mid.y) * axis.y) / reach - light;
            return expf(-away * away / 0.3f);
        };
    auto bright = [&](float l)
        {
            float white = gRingPulse ? 0.45f + 0.4f * l : 0.5f + 0.5f * l;
            return (white + (0.7f + 0.3f * l - white) * colored) * alpha;
        };

    // Across the line: soft edge, full, full, soft edge (distances from the outer edge inwards)
    const float off[4] = { -0.4f, 0.4f, gRingThick - 0.4f, gRingThick + 0.4f };
    const float cover[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
    rlCheckRenderBatchLimit((int)pts.size() * 18);
    rlBegin(RL_TRIANGLES);
    for (size_t i = 0; i + 1 < pts.size(); i++)
    {
        const Point& a = pts[i], & b = pts[i + 1];
        float la = lit(a), lb = lit(b);
        auto put = [&](const Point& q, float l, int e)
            {
                Color c = MixColor(tint, WHITE, 0.5f * l);            // The light itself is whiter
                rlColor4ub(c.r, c.g, c.b, (unsigned char)(255.0f * bright(l) * cover[e] + 0.5f));
                rlVertex2f(q.p.x - q.n.x * off[e], q.p.y - q.n.y * off[e]);
            };
        for (int e = 0; e < 3; e++)
        {
            put(a, la, e); put(a, la, e + 1); put(b, lb, e + 1);
            put(a, la, e); put(b, lb, e + 1); put(b, lb, e);
        }
    }
    rlEnd();
}

// The same ring right on the edge of "r", without the gap: for see-through things, where the gap would
// look like a second frame. It ends 1 px outside and covers the edge, so no seam shows between them; a thicker one grows inwards
void DrawFocusEdge(Rectangle r, float radius, float alpha, Color tint)
{
    const float in = FOCUS_RING_GAP + gRingThick - 1.0f;
    DrawFocusRing(Rectangle{ r.x + in, r.y + in, r.width - 2.0f * in, r.height - 2.0f * in }, fmaxf(radius, FOCUS_RING_GAP + 1.0f) - in, alpha, tint);
}

// Row, key or button with the focus look: "base" = how white it is without the focus (0..1), "focus" 0..1 makes
// it a bit lighter (or white: FOCUS_WHITE) and draws the ring on it
void DrawFocusBox(Rectangle r, float radius, float base, float focus, float alpha)
{
    if (focus > 0.0f && !BUTTON_FOCUS_RING)
    {
        float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 4.0f);
        DrawSoftRoundedRect(Rectangle{ r.x - 5, r.y - 5, r.width + 10, r.height + 10 }, radius + 5.0f, Fade(WHITE, (0.15f + 0.15f * pulse) * focus * alpha));
    }
    DrawSoftRoundedRect(r, radius, UiFill((base + (FOCUS_WHITE ? 1.0f - base : 0.1f) * focus) * alpha));
    if (BUTTON_FOCUS_RING && FOCUS_WHITE) DrawFocusRing(r, radius, focus * alpha);
    else if (BUTTON_FOCUS_RING)           DrawFocusEdge(r, radius, focus * alpha);
}

// Tile of a game without a picture: its title, or a breathing box while the picture is loading.
void DrawCoverPlaceholder(Rectangle r, float radius, const char* title, int fontSize, float alpha)
{
    float light = title ? 0.12f : 0.10f + 0.03f * sinf((float)GetTime() * 4.0f);
    DrawSoftRoundedRect(r, radius, BLACK);
    DrawSoftRoundedRect(r, radius, UiFill(light * alpha));
    if (title == NULL) return;

    char lines[3][256];
    int   count = UiWrapSentences(title, fontSize, (int)r.width - 24, lines, 3);
    float lineH = fontSize * 1.3f, y = r.y + r.height / 2.0f - (count - 1) * lineH / 2.0f;
    for (int i = 0; i < count; i++)
        UiTextMiddle(lines[i], (int)roundf(r.x + (r.width - UiMeasure(lines[i], fontSize)) / 2.0f), y + i * lineH, fontSize, Fade(UiTextInkSmall(), 0.8f * alpha));
}

// Moves the highlight of a button softly towards on or off and returns it (0 .. 1). "anim" has to be kept
// between the frames.
float ButtonFocus(float& anim, bool focused, float dt)
{
    float target = focused ? 1.0f : 0.0f;
    if (!BUTTON_FOCUS_RING) anim = target;
    else
    {
        anim += (target - anim) * (1.0f - expf(-dt * 18.0f));
        if (fabsf(target - anim) < 0.005f) anim = target;
    }
    return anim;
}

// Dark window with a thin line around it.
void DrawPopupWindow(Rectangle r, float alpha, float border, float radius)
{
    // The border is a solid color: a see-through one lets the pictures below shine through as a jagged line
    const Color dark = { 26, 26, 32, 255 }, line = UiFill(0.2f);
    const Color panel = MixColor(dark, UiPanel(dark), POPUP_COLOR);         // Only a hint of the color: a full one is heavy with yellow or red games
    const Color edge = MixColor(panel, Color{ line.r, line.g, line.b, 255 }, line.a / 255.0f);
    // Only a line around it, not a bigger box below: that one would show through the window
    DrawSoftRoundedRect(r, radius, Fade(panel, POPUP_ALPHA * alpha));
    if (border > 0.0f) DrawRectangleRoundedLinesEx(r, 2.0f * radius / fminf(r.width, r.height), 16, border, Fade(edge, alpha));
}

static float gWhiteTexts = 0.0f;                    // 0 = colored .. 1 = white
// Texts white, or in the color of the icons. Changes softly.
void  SetWhiteTexts(bool white, float dt) { gWhiteTexts += ((white ? 1.0f : 0.0f) - gWhiteTexts) * (1.0f - expf(-10.0f * dt)); }
// Color of the large texts.
Color UiTextInk() { return MixColor(UiInk(), WHITE, gWhiteTexts); }
// Color of the small texts.
Color UiTextInkSmall() { return MixColor(UiInkSmall(), WHITE, gWhiteTexts); }

// Dark color for things on a light background.
Color UiInkDark() { return UiPanel(Color{ 20, 20, 40, 255 }); }
// Text on a button: white, and dark when a white highlight is under it.
Color ButtonInk(float focus) { return MixColor(UiTextInk(), UiInkDark(), FOCUS_WHITE ? focus : 0.0f); }

static int gButtonStyle = BUTTON_OUTLINE;
// Look of the selected buttons from the settings.
void  SetButtonStyle(int style) { gButtonStyle = style; }
// The look that is used now.
int   GetButtonStyle() { return gButtonStyle; }
// Text on a filled button: dark on light colors, white on dark ones.
Color ButtonFillInk(float focus)
{
    if (gButtonStyle == BUTTON_OUTLINE) return ButtonInk(focus);
    // Dark on white and on light colors, white on the darker ones
    const Color c = gRingTint;
    const bool  light = gButtonStyle >= BUTTON_WHITE || 0.299f * c.r + 0.587f * c.g + 0.114f * c.b > 130.0f;
    return MixColor(UiTextInk(), light ? Color{ 20, 20, 20, 255 } : WHITE, focus);
}

// Only the ring of a button in the chosen look, for round pictures.
void DrawButtonRing(Rectangle r, float radius, float focus)
{
    if (gButtonStyle == BUTTON_OUTLINE) DrawFocusEdge(r, radius, focus);
    else DrawFocusRing(r, radius, focus, gButtonStyle >= BUTTON_WHITE ? WHITE : BLANK);
}

// Body of a button in the chosen look (Settings > Appearance > Selected button). The text is drawn after it.
void DrawButtonShape(Rectangle r, float radius, float focus, float alpha)
{
    if (gButtonStyle == BUTTON_OUTLINE) { DrawFocusBox(r, radius, 0.16f, focus, alpha); return; }
    DrawSoftRoundedRect(r, radius, gButtonStyle == BUTTON_WHITE_GRAY ? Fade(WHITE, 0.16f * alpha) : UiFill(0.16f * alpha));
    if (focus <= 0.0f) return;
    DrawSoftRoundedRect(r, radius, Fade(gButtonStyle >= BUTTON_WHITE ? WHITE : gRingTint, focus * alpha));
    DrawButtonRing(r, radius, focus * alpha);
}

static float gBoxSolid = 1.0f;       // How much of its dark base every box has: 0 = none, all shows through .. 1 = solid
static bool  gClearRows = false, gWhiteRows = false;
static Color gRowTop = BLACK, gRowBottom = BLACK;
// How the rows look: how solid they are, their color, white or not. Every frame from the settings.
void SetRowLook(float solid, bool clear, bool white, Color top, Color bottom) { gBoxSolid = solid; gClearRows = clear; gWhiteRows = white; gRowTop = top; gRowBottom = bottom; }

// Are the rows white?
bool WhiteRows() { return gWhiteRows; }

// Background of one row with its focus, the same for all lists.
void DrawRowBox(Rectangle r, float radius, float focus, float alpha)
{
    const float shown = gClearRows ? focus : 1.0f;      // How much of the background there is
    DrawBlur(r, radius, shown * alpha);
    if (gBoxSolid * shown * alpha > 0.0f)
    {
        auto at = [=](float y) { return Fade(MixColor(MixColor(gRowTop, gRowBottom, fminf(fmaxf(y / SCREEN_H, 0.0f), 1.0f)), BLACK, SETTINGS_SHADE), gBoxSolid * shown * alpha); };
        DrawSoftRoundedGradient(r, radius, at(r.y), at(r.y + r.height));
    }
    if (gWhiteRows)     // White like the gray buttons of the main menu, the ring too
    {
        DrawSoftRoundedRect(r, radius, Fade(WHITE, (0.12f * shown + 0.1f * focus) * alpha));
        DrawFocusEdge(r, radius, focus * alpha, WHITE);
        return;
    }
    DrawFocusBox(r, radius, 0.12f * shown, focus, alpha);
}

static int gPanelStyle = PANEL_ROW;
// Look of the keyboards from the settings.
void  SetPanelStyle(int style) { gPanelStyle = style; }
// The look that is used now.
int   GetPanelStyle() { return gPanelStyle; }
// How round the keys are, by the look.
float PanelKeyRadius() { return gPanelStyle == PANEL_ROW || gPanelStyle == PANEL_BOXES ? 0.1f * SettingsRowH() : 8.0f; }
static Color gPanelBase = BLANK;
// Dark color under the keyboards and boxes, BLANK = taken from the background.
void  SetPanelBase(Color c) { gPanelBase = c; }

// As dark as the background under it, but in the color of the keys: the background of a game can have quite another one
static Color PanelColor(float y)
{
    if (gPanelBase.a > 0) return gPanelBase;
    return UiPanel(MixColor(MixColor(gRowTop, gRowBottom, fminf(fmaxf(y / SCREEN_H, 0.0f), 1.0f)), BLACK, SETTINGS_SHADE));
}

// Dark layer under a box, so that texts can be read over pictures.
void DrawBoxBase(Rectangle r, float radius, float alpha)
{
    const float solid = gBoxSolid * alpha;
    if (solid <= 0.0f) return;
    DrawSoftRoundedGradient(r, radius, Fade(PanelColor(r.y), solid), Fade(PanelColor(r.y + r.height), solid));
}

// Draws one key of a keyboard without its letter. The screen of the keyboard calls BlurScreen before it.
void DrawPanelKey(Rectangle r, float base, float focus, float alpha)
{
    if (gPanelStyle == PANEL_BOXES)     // Its own dark base, so the letters can be read over pictures
    {
        DrawBlur(r, PanelKeyRadius(), alpha);
        DrawBoxBase(r, PanelKeyRadius(), alpha);
        base += 0.02f;          // As the boxes of the menus
    }
    DrawFocusBox(r, PanelKeyRadius(), base, focus, alpha);
}

// Draws the window around a keyboard, nothing when the keys are separate boxes.
void DrawPanel(Rectangle r, float alpha, float border)
{
    if (gPanelStyle == PANEL_BOXES) return;
    // Settings > Appearance > Transparency: the same in all styles, the dark one hides more
    if (gPanelStyle == PANEL_DARK)
    {
        DrawBoxBase(r, POPUP_RADIUS, alpha);
        DrawPopupWindow(r, alpha, border);
        return;
    }

    const bool  glass = gPanelStyle == PANEL_GLASS;
    const float radius = glass ? 18.0f : 0.1f * SettingsRowH();
    DrawBlur(r, radius, alpha);
    DrawBoxBase(r, radius, alpha);
    DrawSoftRoundedRect(r, radius, UiFill((glass ? 0.08f : 0.12f) * alpha));
    if (glass) DrawRectangleRoundedLinesEx(r, 2.0f * radius / fminf(r.width, r.height), 16, border, UiFill(0.3f * alpha));
}

static bool gFading = false;
// All that is drawn until EndUiFade is only this much visible. For things made of many parts.
void BeginUiFade(float alpha)
{
    if (alpha >= 0.999f) return;
    static Shader shader = LoadShaderFromMemory(NULL, R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform float visible;
out vec4 finalColor;
void main() { finalColor = texture(texture0, fragTexCoord) * fragColor * vec4(1.0, 1.0, 1.0, visible); }
)");
    static const int place = GetShaderLocation(shader, "visible");
    BeginShaderMode(shader);
    SetShaderValue(shader, place, &alpha, SHADER_UNIFORM_FLOAT);
    gFading = true;
}
// Ends BeginUiFade. Every begin needs its end.
void EndUiFade()
{
    if (gFading) EndShaderMode();
    gFading = false;
}
