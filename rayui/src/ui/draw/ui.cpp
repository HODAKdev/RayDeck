// Bigger things of ui.h: avatars, covers, toast, selected card. The rest is in ui_text, ui_shapes, ui_look,
// ui_controls, ui_background and ui_input.cpp
#include "ui/draw/ui.h"
#include "ui/draw/ui_parts.h"

#include "rlgl.h"

#include <ctype.h>
#include <math.h>
#include <vector>

Color PaletteColor(int i)
{
    static const Color palette[8] = {
        { 40, 120, 220, 255 }, { 40, 160,  80, 255 }, { 230, 150,  30, 255 }, { 200,  40,  40, 255 },
        { 150,  70, 190, 255 }, { 30, 170, 170, 255 }, { 220,  90, 150, 255 }, { 110, 120, 130, 255 }
    };
    return palette[i % 8];
}

void DrawAvatar(Vector2 center, float radius, Color color, const char* name)
{
    // The gradient has a hard edge: a soft disc in its outer color sticks out 1 px from under it
    const Color edge = ColorBrightness(color, -0.15f);
    DrawSmoothDot(center, radius, edge);
    // Newer raylib versions take the center as a Vector2 (older ones take two ints)
    DrawCircleGradient(center, radius - 1.0f, ColorBrightness(color, 0.25f), edge);

    char letter[2] = { name[0] != '\0' ? (char)toupper((unsigned char)name[0]) : '?', '\0' };
    // Centered by the visible letter, not by its text line. No rounding: it stays in the middle also while
    // the circle grows and shrinks
    int   glyph = GetGlyphIndex(gFont, letter[0]);
    float scale = radius / (float)gFont.baseSize;           // Letter size = radius
    float inkMidX = (gFont.glyphs[glyph].offsetX + gFont.recs[glyph].width / 2.0f) * scale;
    int   capIdx = GetGlyphIndex(gFont, 'H');
    float inkMidY = (gFont.glyphs[capIdx].offsetY + gFont.recs[capIdx].height / 2.0f) * scale;
    DrawTextEx(gFont, letter, Vector2{ center.x - inkMidX, center.y - inkMidY }, radius, 0.0f, WHITE);
}

// Strong blur in one pass: 9 x 9 samples of a small mipmap (about 48 px wide), so the picture has to have mipmaps
static const char* const kBlurShader = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
out vec4 finalColor;
void main()
{
    vec2  size = vec2(textureSize(texture0, 0));
    float lod = max(log2(size.x / 48.0), 0.0);
    vec2  px = exp2(lod) / size;
    vec3  sum = vec3(0.0);
    float weights = 0.0;
    for (int y = -4; y <= 4; y++)
        for (int x = -4; x <= 4; x++)
        {
            float w = exp(-float(x * x + y * y) / 8.0);
            sum += textureLod(texture0, clamp(fragTexCoord + vec2(x, y) * px, vec2(0.0), vec2(1.0)), lod).rgb * w;
            weights += w;
        }
    finalColor = vec4(sum / weights, 1.0) * fragColor;
}
)";

void DrawCoverImage(Texture2D tex, Rectangle r, Color background, float alpha, float radius)
{
    float texAspect = (float)tex.width / (float)tex.height;
    float boxAspect = r.width / r.height;

    if (fabsf(texAspect - boxAspect) < 0.2f)
    {
        // Fill: crop the longer side so the image is not stretched
        Rectangle src = { 0, 0, (float)tex.width, (float)tex.height };
        if (texAspect > boxAspect) { src.width = tex.height * boxAspect; src.x = (tex.width - src.width) / 2.0f; }
        else                       { src.height = tex.width / boxAspect; src.y = (tex.height - src.height) / 2.0f; }
        if (radius > 0.0f) DrawSoftRoundedImage(tex, src, r, radius, Fade(WHITE, alpha), Fade(WHITE, alpha));
        else DrawTexturePro(tex, src, r, Vector2{ 0, 0 }, 0.0f, Fade(WHITE, alpha));
    }
    else
    {
        // Fit: the whole image in the middle, behind it a blurred, darker copy that fills the place (or a color)
        Color top = Fade(ColorBrightness(background, -0.2f), alpha), bottom = Fade(ColorBrightness(background, -0.6f), alpha);
        if (COVER_BLUR_FILL)
        {
            static Shader blur = LoadShaderFromMemory(NULL, kBlurShader);
            Rectangle src = { 0, 0, (float)tex.width, (float)tex.height };
            if (texAspect > boxAspect) { src.width = tex.height * boxAspect; src.x = (tex.width - src.width) / 2.0f; }
            else                       { src.height = tex.width / boxAspect; src.y = (tex.height - src.height) / 2.0f; }
            const Color dark = Fade(Color{ 150, 150, 150, 255 }, alpha);
            BeginShaderMode(blur);
            DrawSoftRoundedImage(tex, src, r, radius, dark, dark);
            EndShaderMode();
        }
        else if (radius > 0.0f) DrawSoftRoundedGradient(r, radius, top, bottom);
        else DrawRectangleGradientV((int)r.x, (int)r.y, (int)r.width, (int)r.height, top, bottom);
        float w = r.width, h = r.width / texAspect;
        if (h > r.height) { h = r.height; w = h * texAspect; }
        Rectangle dst = { r.x + (r.width - w) / 2.0f, r.y + (r.height - h) / 2.0f, w, h };
        DrawTexturePro(tex, Rectangle{ 0, 0, (float)tex.width, (float)tex.height }, dst, Vector2{ 0, 0 }, 0.0f, Fade(WHITE, alpha));
    }
}

void DrawToast(const char* text, float timer)
{
    if (timer <= 0.0f) return;

    float a = fminf(timer, 0.5f) / 0.5f;       // Fade out during the last 0.5 s
    int   w = UiMeasure(text, 22) + 50;
    Rectangle box = { SCREEN_W / 2.0f - w / 2.0f, 115, (float)w, 44 };
    DrawRectangleRounded(box, 0.5f, 8, Fade(BLACK, 0.65f * a));
    DrawTextCentered(text, SCREEN_W / 2, 126, 22, Fade(WHITE, a));
}

// ------------------------------------------------------------------------------------
// Selected card (console style): dark glass, a soft light sweeping across it and a thin
// border that lights up where the sweep passes
// ------------------------------------------------------------------------------------

namespace {

// Look of the selected card at one point: dark glass, lighter on the left, plus the
// slanted light band ("sheen") centered at u = sheenX, where u = x shifted by the height
// so the band leans like "/"
struct CardLook
{
    Rectangle r;
    float     alpha;
    float     sheenX, sheenHalfW, slant;

    float Sheen(float x, float y) const
    {
        float u = x - (r.y + r.height / 2.0f - y) * slant;
        float d = fabsf(u - sheenX) / sheenHalfW;
        if (d >= 1.0f) return 0.0f;
        float s = 1.0f - d;
        return s * s * (3.0f - 2.0f * s);          // Smooth edges
    }

    Color At(float x, float y) const
    {
        float left = 1.0f - (x - r.x) / r.width;    // 1 at the left edge, 0 at the right
        float sheen = Sheen(x, y);
        float mix = 0.20f * left + 0.22f * sheen;
        Color dark = { 36, 38, 48, 255 }, light = { 165, 165, 178, 255 };
        Color c;
        c.r = (unsigned char)(dark.r + (light.r - dark.r) * mix);
        c.g = (unsigned char)(dark.g + (light.g - dark.g) * mix);
        c.b = (unsigned char)(dark.b + (light.b - dark.b) * mix);
        c.a = (unsigned char)(255.0f * alpha * (0.82f + 0.10f * sheen));
        return c;
    }
};

} // namespace

void DrawSelectionCard(Rectangle r, float roundness, double time, float alpha)
{
    float radius = roundness * fminf(r.width, r.height) / 2.0f;

    // Light sweeping from left to right every few seconds (slowing down near the ends)
    const float period = 4.0f;
    float t = fmodf((float)time, period) / period;
    float ease = 0.5f - 0.5f * cosf(t * PI);
    CardLook look;
    look.r = r;
    look.alpha = alpha;
    look.slant = 0.6f;
    look.sheenHalfW = r.width * 0.22f;
    float reach = look.sheenHalfW + r.height * look.slant;             // Fully outside at both ends
    look.sheenX = r.x - reach + ease * (r.width + 2.0f * reach);

    // The card is drawn as thin columns (shaped by the rounded corners), each split into
    // a few cells whose corner colors come from CardLook, so the slanted gradient follows
    // the rounded shape exactly with no seams
    // (1 px columns along the rounded ends, 4 px in the straight middle part)
    const int   rows = 4;
    for (float x0 = r.x; x0 < r.x + r.width - 0.01f; )
    {
        bool  atEnd = (x0 < r.x + radius) || (x0 >= r.x + r.width - radius - 4.0f);
        float x1 = fminf(x0 + (atEnd ? 1.0f : 4.0f), r.x + r.width);
        // Inset at the top / bottom from the rounded corner (at the column's middle)
        float xm = (x0 + x1) / 2.0f, inset = 0.0f;
        float dx = 0.0f;
        if (xm < r.x + radius)                dx = r.x + radius - xm;
        else if (xm > r.x + r.width - radius) dx = xm - (r.x + r.width - radius);
        if (dx > 0.0f) inset = radius - sqrtf(fmaxf(radius * radius - dx * dx, 0.0f));

        float y0 = r.y + inset, h = r.height - 2.0f * inset;
        for (int k = 0; k < rows; k++)
        {
            float ya = y0 + h * k / rows, yb = y0 + h * (k + 1) / rows;
            DrawRectangleGradientEx(Rectangle{ x0, ya, x1 - x0, yb - ya },
                look.At(x0, ya), look.At(x0, yb), look.At(x1, yb), look.At(x1, ya));
        }
        x0 = x1;
    }

    // Thin border on the edge of the card, brighter where the light band crosses the top
    // and bottom edges. raylib draws outlines outside the rectangle, so the outline is
    // drawn around a rectangle shrunk by its thickness (same outer corner shape)
    const float line = 1.5f;
    const Color kEdgeGlow = WHITE;  // Color of the light on the border
    Rectangle inner = { r.x + line, r.y + line, r.width - 2 * line, r.height - 2 * line };
    float innerRound = (radius - line) / (fminf(inner.width, inner.height) / 2.0f);
    DrawRectangleRoundedLinesEx(inner, innerRound, 12, line, Fade(Color{ 200, 200, 212, 255 }, 0.50f * alpha));
    // The glow follows the whole outline (straight edges and rounded corners), so it does
    // not stop where the corners begin: the outline's middle line is walked in short
    // steps and each step gets the light of its middle point
    float cr = radius - line / 2.0f;                          // Radius of the middle line
    Rectangle c = { r.x + line / 2.0f, r.y + line / 2.0f, r.width - line, r.height - line };
    Vector2 centers[4] = {                                    // Corner circle centers, clockwise from top-left
        { c.x + cr, c.y + cr }, { c.x + c.width - cr, c.y + cr },
        { c.x + c.width - cr, c.y + c.height - cr }, { c.x + cr, c.y + c.height - cr } };
    std::vector<Vector2> path;
    for (int k = 0; k < 4; k++)
    {
        // Corner arc (180..270 deg for top-left, then +90 for each next corner)
        for (int s = 0; s <= 8; s++)
        {
            float a = (180.0f + 90.0f * k + 90.0f * s / 8.0f) * DEG2RAD;
            path.push_back(Vector2{ centers[k].x + cosf(a) * cr, centers[k].y + sinf(a) * cr });
        }
        // Straight edge to the next corner, in steps of about 3 px
        Vector2 from = path.back();
        int    next = (k + 1) % 4;
        float  a2 = (180.0f + 90.0f * next) * DEG2RAD;
        Vector2 to = { centers[next].x + cosf(a2) * cr, centers[next].y + sinf(a2) * cr };
        float  len = sqrtf((to.x - from.x) * (to.x - from.x) + (to.y - from.y) * (to.y - from.y));
        int    steps = (int)(len / 3.0f);
        for (int s = 1; s < steps; s++)
            path.push_back(Vector2{ from.x + (to.x - from.x) * s / steps, from.y + (to.y - from.y) * s / steps });
    }
    for (size_t i = 0; i < path.size(); i++)
    {
        Vector2 p0 = path[i], p1 = path[(i + 1) % path.size()];
        float glow = look.Sheen((p0.x + p1.x) / 2.0f, (p0.y + p1.y) / 2.0f);
        if (glow <= 0.01f) continue;
        DrawLineEx(p0, p1, line, Fade(kEdgeGlow, 0.85f * alpha * glow));
    }
}
