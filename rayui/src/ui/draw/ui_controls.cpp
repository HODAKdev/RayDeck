// Controls of ui.h: scroll bars, switch, slider, selector
#include "ui/draw/ui.h"
#include "rlgl.h"
#include "ui/draw/ui_parts.h"

#include <math.h>
#include <stdio.h>

// Scroll bar with a white part as long as the visible part of the list. Not drawn when everything fits.
void DrawScrollBar(float x, float top, float bottom, float view, float content, float scroll)
{
    if (content <= view) return;                    // Everything fits: no bar
    const Color ink = WhiteRows() ? WHITE : UiInk();    // Like the rows next to it
    float trackH = bottom - top;
    float barH = fmaxf(trackH * view / content, 24.0f);
    float t = fminf(fmaxf(scroll / (content - view), 0.0f), 1.0f);
    DrawRectangleRounded(Rectangle{ x, top, 4.0f, trackH }, 1.0f, 4, Fade(ink, 0.1f));
    DrawRectangleRounded(Rectangle{ x, top + (trackH - barH) * t, 4.0f, barH }, 1.0f, 4, Fade(ink, 0.5f));
}

// How visible a row is (0 .. 1): it fades at both ends of the list.
float ListRowFade(float top, float bottom)
{
    // Fully visible from the place of the first row under its title down to the end of the list
    float up = (top - (SETTINGS_LIST_TOP + SECTION_HEADER_H - ROW_FADE)) / ROW_FADE;
    float down = (SETTINGS_LIST_BOTTOM + ROW_FADE_BOTTOM - bottom) / ROW_FADE_BOTTOM;
    return fminf(fmaxf(fminf(up, down), 0.0f), 1.0f);
}

// The same for the title of a section, and keeps it at the top while its rows go under it.
float ListTitleFade(float& y, float firstRowBottom, float lastRowTop)
{
    y = fmaxf(y, SETTINGS_LIST_TOP);
    return ListRowFade(lastRowTop, firstRowBottom);
}

// Scroll bar next to a list of rows, level with the first and last whole row.
void DrawListScrollBar(float rowH, float rowGap, float scroll, float maxScroll, float x)
{
    const float top = SETTINGS_LIST_TOP + SECTION_HEADER_H;
    const float rows = floorf((SETTINGS_LIST_BOTTOM - top + rowGap) / (rowH + rowGap));       // Whole rows that fit
    const float height = rows * (rowH + rowGap) - rowGap;
    DrawScrollBar(x, top, top + height, height, height + maxScroll, scroll);
}

// Where to scroll so that the selected row is whole and does not stand half under the title.
float ListScrollTarget(int sel, float scroll, float rowH, const std::function<float(int)>& rowTop)
{
    const float under = SETTINGS_LIST_TOP + SECTION_HEADER_H;       // Place of a row right under the title
    float target = fminf(scroll, rowTop(sel) - under);
    target = fmaxf(target, rowTop(sel) + rowH - SETTINGS_LIST_BOTTOM);
    for (int i = 0; i < sel; i++)                                   // The next position with a row in that place
        if (rowTop(i) - under >= target - 0.25f) return rowTop(i) - under;
    return rowTop(sel) - under;
}

// Fading at both ends of a scrolled text, none at its very start and end.
float ScrollFade(float top, float bottom, float scroll, float maxScroll)
{
    // The fade edges sit at the top / bottom of the scroll bar. At the very start (end) of
    // the list there is nothing more to scroll to, so the edge moves out of the way and
    // the first (last) item is fully visible right at the edge.
    float edgeTop = SCROLLBAR_TOP - fmaxf(SCROLL_FADE - 2.0f * scroll, 0.0f);
    float edgeBottom = SETTINGS_LIST_BOTTOM + fmaxf(SCROLL_FADE - 2.0f * (maxScroll - scroll), 0.0f);
    float vis = fminf(top - edgeTop, edgeBottom - bottom) / SCROLL_FADE;
    return fminf(fmaxf(vis, 0.0f), 1.0f);
}

// Sizes of the texts and icons in a row by its height. Change the pairs (smallest, largest) here.
RowStyle GetRowStyle(float rowH)
{
    const float t = fminf(fmaxf((rowH - SETTINGS_ROW_H_MIN) / (SETTINGS_ROW_H_MAX - SETTINGS_ROW_H_MIN), 0.0f), 1.0f);     // 0 = smallest row .. 1 = largest
    auto size = [t](float small, float large) { return small + (large - small) * t; };
    RowStyle s;
    s.label = (int)roundf(size(22.0f, 26.0f));
    s.sub = (int)roundf(size(14.0f, 16.0f));
    s.value = (int)roundf(size(21.0f, 24.0f));
    s.icon = roundf(size(20.0f, 24.0f));
    const float ink = 23.0f * s.icon / 24.0f;                       // Width of the widest icons (gamepad, graphics card) without the empty edge
    s.iconX = SETTINGS_ROW_PAD + ink / 2.0f;
    s.textX = (int)roundf(SETTINGS_ROW_PAD + (SETTINGS_ICONS ? ink + 20.0f * s.icon / 24.0f : 0.0f));
    s.scale = size(0.84f, 1.0f);
    // From the top of the capitals of the name to the bottom of those of the second line
    const float gap = size(9.0f, 12.0f), labelH = UiCapHeight(s.label), subH = UiCapHeight(s.sub);
    const float top = (rowH - labelH - gap - subH) / 2.0f;
    s.labelY = (int)roundf(top - UiCapTop(s.label));
    s.subY = (int)roundf(top + labelH + gap - UiCapTop(s.sub));
    return s;
}

// Draws a switch. "id" is its number for the animation, every switch on the screen needs another one.
void DrawToggle(Rectangle row, bool on, bool selected, float alpha, int id, Color color, float scale)
{
    if (color.a == 0) color = UiInk();
    const float w = roundf(TOGGLE_W * scale), h = roundf(TOGGLE_H * scale);
    selected = selected && FOCUS_WHITE;                                 // Dark only on a white row
    static Texture2D fill = SoftCapsule(TOGGLE_W, TOGGLE_H, 0.0f);
    static Texture2D fillHole = SoftCapsule(TOGGLE_W, TOGGLE_H, 0.0f, 9.5f);        // Without the place under the knob (10 px)
    static Texture2D outline = SoftCapsule(TOGGLE_W, TOGGLE_H, 2.0f);
    static Texture2D knob = SoftCapsule(64.0f, 64.0f, 0.0f);          // A circle
    static float     anim[256];                                         // 0 = off .. 1 = on, per switch
    static bool      started[256];

    // Slide: quick, soft stop
    int   slot = ((id % 256) + 256) % 256;
    float target = on ? 1.0f : 0.0f;
    if (!started[slot]) { anim[slot] = target; started[slot] = true; }
    anim[slot] += (target - anim[slot]) * fminf(1.0f, 14.0f * GetFrameTime());
    float t = anim[slot];

    // Right end of the row, like the value text (30 px in), centered on the row
    Rectangle tr = { roundf(row.x + row.width - 30.0f - w), roundf(row.y + (row.height - h) / 2.0f), w, h };
    const Color ink = UiInkDark();
    Color main = selected ? ink : color;                      // Filled track when on, outline when off
    Color knobOff = Fade(main, selected ? 0.45f : 0.6f);
    Color knobOn = selected ? WHITE : ink;

    DrawSoft(outline, tr, Fade(main, (selected ? 0.4f : 0.5f) * (1.0f - t) * alpha));
    // While it fades in or out the knob is see-through too: the light track must not show under it
    DrawSoft(alpha < 1.0f && t > 0.99f ? fillHole : fill, tr, Fade(main, t * alpha));

    float rOff = 8.0f * scale, rOn = 10.0f * scale, r = rOff + (rOn - rOff) * t;
    float cxOff = tr.x + h / 2.0f, cxOn = tr.x + w - h / 2.0f;
    float cx = cxOff + (cxOn - cxOff) * t, cy = tr.y + h / 2.0f;
    Color kc = MixColor(knobOff, knobOn, t);
    kc.a = (unsigned char)(kc.a * alpha);
    DrawSoft(knob, Rectangle{ cx - r, cy - r, 2.0f * r, 2.0f * r }, kc);
}

// All that is drawn until EndShaderMode has a round hole there (UI px), with a soft edge.
static void BeginHole(Vector2 c, float r)
{
    static Shader shader = LoadShaderFromMemory(NULL, R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec3 hole;              // Middle and radius in pixels of the window, y goes up
out vec4 finalColor;
void main()
{
    float seen = clamp(distance(gl_FragCoord.xy, hole.xy) - hole.z + 0.5, 0.0, 1.0);
    finalColor = texture(texture0, fragTexCoord) * fragColor * vec4(1.0, 1.0, 1.0, seen);
}
)");
    static const int place = GetShaderLocation(shader, "hole");
    const Matrix  view = rlGetMatrixModelview();        // The camera of the UI
    const Vector3 hole = { c.x * view.m0 + view.m12, GetRenderHeight() - (c.y * view.m0 + view.m13), r * view.m0 };
    BeginShaderMode(shader);
    SetShaderValue(shader, place, &hole, SHADER_UNIFORM_VEC3);
}

// Draws a slider with "value" 0 .. 1 between left and right.
void DrawSlider(float left, float right, float y, float value, bool dim, float alpha, int id, Color color)
{
    const Color track = color.a == 0 ? UiFill(0.25f * alpha) : Fade(color, 0.25f * alpha);
    if (color.a == 0) color = UiInk();
    static float anim[256];
    static bool  started[256];
    int slot = ((id % 256) + 256) % 256;
    if (!started[slot]) { anim[slot] = value; started[slot] = true; }
    anim[slot] += (value - anim[slot]) * (1.0f - expf(-GetFrameTime() * 18.0f));

    const float trackH = 6.0f, knobR = 8.0f;
    const float knobX = left + knobR + (right - left - 2.0f * knobR) * anim[slot];      // The knob stays inside the track
    // While it fades in or out everything is see-through: nothing may lie under the bar and the knob
    const bool  fading = alpha < 1.0f;
    const float trackX = fading ? knobX : left;
    if (fading) BeginHole(Vector2{ knobX, y }, knobR);
    DrawSoftRoundedRect(Rectangle{ trackX, y - trackH / 2.0f, right - trackX, trackH }, trackH / 2.0f, track);
    // One solid color: a see-through bar would show under the knob
    const Color bar = Fade(MixColor(UiPanel(Color{ 26, 26, 32, 255 }), color, dim ? 0.4f : 1.0f), alpha);
    DrawSoftRoundedRect(Rectangle{ left, y - trackH / 2.0f, knobX - left, trackH }, trackH / 2.0f, bar);
    if (fading) EndShaderMode();
    DrawSmoothDot(Vector2{ knobX, y }, knobR, bar);
}

// Arrow ">" (UI px box 10 x 15, line 2.5 thick, round ends), soft edges like the switch
static Texture2D SoftChevron()
{
    const float k = 8.0f, bw = 10.0f, bh = 15.0f, half = 1.25f;
    const float ax = 3.0f, ay = 3.0f, bx = 7.0f, by = 7.5f, cx = 3.0f, cy = 12.0f;
    int W = (int)(bw * k), H = (int)(bh * k);
    Image img = GenImageColor(W, H, Color{ 255, 255, 255, 0 });
    Color* px = (Color*)img.data;
    auto segDist = [](float px_, float py, float x0, float y0, float x1, float y1) {
        float dx = x1 - x0, dy = y1 - y0;
        float t = fminf(fmaxf(((px_ - x0) * dx + (py - y0) * dy) / (dx * dx + dy * dy), 0.0f), 1.0f);
        float ex = px_ - (x0 + t * dx), ey = py - (y0 + t * dy);
        return sqrtf(ex * ex + ey * ey);
    };
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
        {
            float ux = (x + 0.5f) / k, uy = (y + 0.5f) / k;
            float d = fminf(segDist(ux, uy, ax, ay, bx, by), segDist(ux, uy, bx, by, cx, cy)) - half;   // UI px, < 0 inside
            float a = fminf(fmaxf(0.5f - d * k, 0.0f), 1.0f);
            px[y * W + x].a = (unsigned char)(a * 255.0f + 0.5f);
        }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    return t;
}

// Draws a value between two arrows, with dots under it that show how many choices there are.
void DrawSelector(Rectangle row, const char* text, int index, int count, bool selected, float alpha, int id, float fs)
{
    static float anim[256];                                      // 0 = plain .. 1 = highlighted, per selector
    int   slot = ((id % 256) + 256) % 256;
    anim[slot] += ((selected ? 1.0f : 0.0f) - anim[slot]) * fminf(1.0f, 16.0f * GetFrameTime());
    float s = anim[slot];
    static Texture2D chevron = SoftChevron();
    static Texture2D dot = SoftCapsule(64.0f, 64.0f, 0.0f);
    const Color ink = UiInkDark();
    Color main = selected && FOCUS_WHITE ? ink : UiTextInk();
    main.a = (unsigned char)(255 * alpha);

    const float arrowW = 10.0f, arrowH = 15.0f, gap = 7.0f;   // 9 px between the arrow and the text
    const float arrowPad = 1.75f;                                 // Empty side of the arrow box next to its point
    bool  link = count < 0;                                       // Opens something: only the right arrow
    if (link) s = 1.0f;                                           // Its arrow is always there, nothing moves
    bool  dots = count > 1 && count <= 8;
    const float r = 2.5f, step = 10.0f;                           // The dots
    const bool  only = dots && text[0] == 0;                      // Without a value: the dots are between the arrows
    float right = row.x + row.width - 30.0f;
    // Not highlighted: the value ends on the row margin like the switches and the other texts.
    // Highlighted: it slides left to make room for the right arrow, whose point ends on the margin.
    float textRight = right - s * (arrowW - arrowPad + gap);
    float textX = textRight - (only ? (count - 1) * step + 2.0f * r : UiInkRight(text, (int)fs));         // The last letter ends there, without its empty side
    float textY = roundf(row.y + row.height / 2.0f - (dots && !only ? (UiCapTop((int)fs) + fs + 8.5f) / 2.0f : UiCapMiddle((int)fs)));     // With the dots: both together are in the middle
    DrawTextEx(gFont, text, Vector2{ textX, textY }, fs, FONT_SPACING, main);

    if (s > 0.01f)
    {
        Color ac = main;
        ac.a = (unsigned char)(ac.a * s);                         // The arrows fade in while the value slides
        // The arrow that leads nowhere (first / last choice) is dim
        static float ends[256][2];                                // 1 = dim: left, right
        const float  k = fminf(1.0f, 16.0f * GetFrameTime());
        ends[slot][0] += ((!link && index <= 0 ? 1.0f : 0.0f) - ends[slot][0]) * k;
        ends[slot][1] += ((!link && index >= count - 1 ? 1.0f : 0.0f) - ends[slot][1]) * k;
        Color leftC = ac, rightC = ac;
        leftC.a = (unsigned char)(ac.a * (1.0f - 0.75f * ends[slot][0]));
        rightC.a = (unsigned char)(ac.a * (1.0f - 0.75f * ends[slot][1]));
        // Middle of the capitals and digits
        float cy = textY + UiCapTop((int)fs) + UiCapHeight((int)fs) / 2.0f;
        Rectangle src = { 0, 0, (float)chevron.width, (float)chevron.height };
        DrawTexturePro(chevron, src, Rectangle{ right + arrowPad - arrowW, cy - arrowH / 2.0f, arrowW, arrowH }, Vector2{ 0, 0 }, 0.0f, rightC);
        src.width = -src.width;                                   // Mirrored: "<"
        if (!link)
            DrawTexturePro(chevron, src, Rectangle{ textX + UiInkLeft(text, (int)fs) - gap - arrowW, cy - arrowH / 2.0f, arrowW, arrowH }, Vector2{ 0, 0 }, 0.0f, leftC);
    }
    if (dots)
    {
        float cx0 = roundf(textRight) - r - (count - 1) * step;         // Right-aligned under the value
        float cy = only ? textY + UiCapMiddle((int)fs) : textY + fs + 6.0f;
        for (int i = 0; i < count; i++)
        {
            Color c = main;
            if (i != index) c.a = (unsigned char)(c.a * (selected ? 0.25f : 0.3f));
            DrawTexturePro(dot, Rectangle{ 0, 0, (float)dot.width, (float)dot.height },
                Rectangle{ cx0 + i * step - r, cy - r, 2.0f * r, 2.0f * r }, Vector2{ 0, 0 }, 0.0f, c);
        }
    }
}
