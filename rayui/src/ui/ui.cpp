#include "ui/ui.h"
#include "ui/menu_icons.h"

#include "rlgl.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

Font gFont;

void UiText(const char* text, int x, int y, int fontSize, Color color)
{
    DrawTextEx(gFont, text, Vector2{ (float)x, (float)y }, (float)fontSize, FONT_SPACING, color);
}

int UiMeasure(const char* text, int fontSize)
{
    return (int)MeasureTextEx(gFont, text, (float)fontSize, FONT_SPACING).x;
}

void DrawTextCentered(const char* text, int centerX, int y, int fontSize, Color color)
{
    UiText(text, centerX - UiMeasure(text, fontSize) / 2, y, fontSize, color);
}

Color PaletteColor(int i)
{
    static const Color palette[8] = {
        { 40, 120, 220, 255 }, { 40, 160,  80, 255 }, { 230, 150,  30, 255 }, { 200,  40,  40, 255 },
        { 150,  70, 190, 255 }, { 30, 170, 170, 255 }, { 220,  90, 150, 255 }, { 110, 120, 130, 255 }
    };
    return palette[i % 8];
}

// Five-pointed star (inner radius 0.45 of the outer one, a point up), soft edges: made once on
// the CPU at 256 x 256 from the distance to its outline, mipmapped, drawn scaled down
static const float kStarTexR = 124.0f;          // Outer radius inside the 256 px texture (2 px free)
// Polygon (corners in px of a 256 x 256 texture), white, soft edges
static Texture2D SoftPolygon(const Vector2* pts, int n)
{
    const int S = 256;
    Image img = GenImageColor(S, S, Color{ 255, 255, 255, 0 });
    Color* px = (Color*)img.data;
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++)
        {
            float qx = x + 0.5f, qy = y + 0.5f, best = 1e9f;
            bool  inside = false;
            for (int i = 0, j = n - 1; i < n; j = i++)
            {
                Vector2 a = pts[j], b = pts[i];
                if (((a.y > qy) != (b.y > qy)) && (qx < (b.x - a.x) * (qy - a.y) / (b.y - a.y) + a.x)) inside = !inside;
                float dx = b.x - a.x, dy = b.y - a.y;
                float t = fminf(fmaxf(((qx - a.x) * dx + (qy - a.y) * dy) / (dx * dx + dy * dy), 0.0f), 1.0f);
                float ex = qx - (a.x + t * dx), ey = qy - (a.y + t * dy);
                best = fminf(best, ex * ex + ey * ey);
            }
            float d = sqrtf(best) * (inside ? -1.0f : 1.0f);         // Texture px, < 0 inside
            px[y * S + x].a = (unsigned char)(fminf(fmaxf(0.5f - d / 2.0f, 0.0f), 1.0f) * 255.0f + 0.5f);   // Smooth edge, the mipmaps do the rest
        }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(t, TEXTURE_WRAP_CLAMP);          // Repeat would bleed one edge onto the other side (a faint line)
    return t;
}

static Texture2D SoftStar()
{
    const float c = 128.0f, R = kStarTexR, r = R * 0.45f;
    Vector2 pts[10];
    for (int i = 0; i < 10; i++)
    {
        float a = -PI / 2.0f + i * PI / 5.0f, rad = (i % 2 == 0) ? R : r;
        pts[i] = Vector2{ c + cosf(a) * rad, c + sinf(a) * rad };
    }
    return SoftPolygon(pts, 10);
}

void DrawStarShape(Vector2 c, float outerR, Color col)
{
    static Texture2D star = SoftStar();
    float half = outerR * (star.width / 2.0f) / kStarTexR;          // Texture edge around the star
    DrawTexturePro(star, Rectangle{ 0, 0, (float)star.width, (float)star.height },
        Rectangle{ c.x - half, c.y - half, 2.0f * half, 2.0f * half }, Vector2{ 0, 0 }, 0.0f, col);
}

// "Play" triangle pointing right, soft edges, filling "box" (4 px of the 256 px texture left free
// around it, so the edge pixels are not cut)
void DrawPlayTriangle(Rectangle box, Color col)
{
    static const Vector2 pts[3] = { { 4.0f, 4.0f }, { 4.0f, 252.0f }, { 252.0f, 128.0f } };
    static Texture2D tri = SoftPolygon(pts, 3);
    float sx = box.width / 248.0f, sy = box.height / 248.0f;
    DrawTexturePro(tri, Rectangle{ 0, 0, 256.0f, 256.0f },
        Rectangle{ box.x - 4.0f * sx, box.y - 4.0f * sy, 256.0f * sx, 256.0f * sy }, Vector2{ 0, 0 }, 0.0f, col);
}

// Check mark and cross, strokes of the same thickness, soft edges
void DrawCheckMark(Vector2 c, float size, Color col)
{
    static const Vector2 pts[6] = { { 10.0f, 136.0f }, { 34.0f, 112.0f }, { 92.0f, 170.0f }, { 222.0f, 40.0f }, { 246.0f, 64.0f }, { 92.0f, 218.0f } };
    static Texture2D tex = SoftPolygon(pts, 6);
    DrawTexturePro(tex, Rectangle{ 0, 0, 256.0f, 256.0f }, Rectangle{ c.x - size / 2.0f, c.y - size / 2.0f, size, size }, Vector2{ 0, 0 }, 0.0f, col);
}

void DrawCrossMark(Vector2 c, float size, Color col)
{
    static const Vector2 pts[12] = { { 128.0f, 104.0f }, { 204.0f, 28.0f }, { 228.0f, 52.0f }, { 152.0f, 128.0f }, { 228.0f, 204.0f }, { 204.0f, 228.0f },
                                     { 128.0f, 152.0f }, { 52.0f, 228.0f }, { 28.0f, 204.0f }, { 104.0f, 128.0f }, { 28.0f, 52.0f }, { 52.0f, 28.0f } };
    static Texture2D tex = SoftPolygon(pts, 12);
    DrawTexturePro(tex, Rectangle{ 0, 0, 256.0f, 256.0f }, Rectangle{ c.x - size / 2.0f, c.y - size / 2.0f, size, size }, Vector2{ 0, 0 }, 0.0f, col);
}

void DrawAboutMark(Vector2 c, float size, Color col)
{
    static Texture2D tex = [] {
        // One wave as thick as the strokes of the other marks: its upper edge from left to right, then the lower one back
        const int N = 32;
        Vector2   pts[2 * N];
        for (int i = 0; i < N; i++)
        {
            float t = i / (float)(N - 1), a = t * 2.0f * PI, slope = -40.0f * cosf(a) * 2.0f * PI / 212.0f;
            float x = 22.0f + 212.0f * t, y = 128.0f - 40.0f * sinf(a), len = sqrtf(1.0f + slope * slope);
            float nx = slope / len * 17.0f, ny = -17.0f / len;
            pts[i] = Vector2{ x + nx, y + ny };
            pts[2 * N - 1 - i] = Vector2{ x - nx, y - ny };
        }
        return SoftPolygon(pts, 2 * N);
    }();
    DrawTexturePro(tex, Rectangle{ 0, 0, 256.0f, 256.0f }, Rectangle{ c.x - size / 2.0f, c.y - size / 2.0f, size, size }, Vector2{ 0, 0 }, 0.0f, col);
}

// Round dot, soft edges (raylib draws circles without antialiasing)
void DrawSmoothDot(Vector2 c, float r, Color col)
{
    static Texture2D dot = [] {
        const float R = 124.0f;
        Vector2 pts[96];
        for (int i = 0; i < 96; i++) pts[i] = Vector2{ 128.0f + R * cosf(i * 2.0f * PI / 96), 128.0f + R * sinf(i * 2.0f * PI / 96) };
        return SoftPolygon(pts, 96);
    }();
    float half = r * 128.0f / 124.0f;
    DrawTexturePro(dot, Rectangle{ 0, 0, 256.0f, 256.0f }, Rectangle{ c.x - half, c.y - half, 2.0f * half, 2.0f * half },
        Vector2{ 0, 0 }, 0.0f, col);
}

void DrawRating(int rating, float x, float y)
{
    for (int i = 0; i < 5; i++)
    {
        Color col = (i < rating) ? Color{ 255, 200, 40, 255 } : Fade(WHITE, 0.25f);
        DrawStarShape(Vector2{ x + i * 30.0f + 12.0f, y }, 12.0f, col);
    }
}

void DrawGear(Vector2 c, float r, Color col)
{
    // Teeth around the body
    for (int i = 0; i < 8; i++)
    {
        float deg = i * 45.0f;
        float a = deg * DEG2RAD;
        DrawRectanglePro(Rectangle{ c.x + cosf(a) * r * 0.8f, c.y + sinf(a) * r * 0.8f, r * 0.4f, r * 0.34f },
            Vector2{ r * 0.2f, r * 0.17f }, deg, col);
    }

    // Body with a hole in the middle
    DrawRing(c, r * 0.38f, r * 0.72f, 0.0f, 360.0f, 32, col);
}

void DrawBackground(const Theme* theme, const Particle* particles, double time)
{
    DrawBackgroundGradient(theme);
    DrawParticles(particles, time, PARTICLES_BUBBLES);
}

void DrawBackgroundGradient(const Theme* theme, float alpha)
{
    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, Fade(theme->top, alpha), Fade(theme->bottom, alpha));
}

// ------------------------------------------------------------------------------------
// Background particles: bubbles (float up), rain (falls fast, slanted), snow (drifts down)
// ------------------------------------------------------------------------------------
static const Vector2 kRainDir = { -0.17f, 0.985f };     // Falling a little to the left (wind)

static int ParticleCountOf(int style)
{
    switch (style)
    {
    case PARTICLES_BUBBLES: return 70;
    case PARTICLES_RAIN:    return PARTICLE_COUNT;
    case PARTICLES_SNOW:    return 110;
    default:                return 0;
    }
}

// New particle: "anywhere" scatters it over the whole screen (when the style changes),
// otherwise it starts just outside the edge it comes from
static void SpawnParticle(Particle& p, int style, bool anywhere)
{
    float y = (float)GetRandomValue(0, SCREEN_H);
    switch (style)
    {
    case PARTICLES_RAIN:
        p.pos = Vector2{ (float)GetRandomValue(0, SCREEN_W + 160), anywhere ? y : (float)GetRandomValue(-80, -20) };
        p.speed = (float)GetRandomValue(650, 1000);
        p.size = (float)GetRandomValue(12, 28);
        p.alpha = GetRandomValue(10, 30) / 100.0f;
        break;

    case PARTICLES_SNOW:
        p.pos = Vector2{ (float)GetRandomValue(-20, SCREEN_W + 20), anywhere ? y : (float)GetRandomValue(-30, -8) };
        p.speed = (float)GetRandomValue(18, 60);
        p.size = GetRandomValue(12, 40) / 10.0f;
        p.alpha = GetRandomValue(30, 70) / 100.0f;
        break;

    default:    // Bubbles
        p.pos = Vector2{ (float)GetRandomValue(0, SCREEN_W), anywhere ? y : SCREEN_H + 10.0f };
        p.speed = (float)GetRandomValue(10, 40);
        p.size = (float)GetRandomValue(2, 7);
        p.alpha = GetRandomValue(5, 25) / 100.0f;
        break;
    }
}

// Style the particle data was last spawned for. Drawing uses it (not the setting), so the
// frame in which the setting changes, before UpdateParticles has respawned them, does not
// draw e.g. raindrop lengths (12-28 px) as bubble sizes
static int gSpawnedStyle = -1;

// Parallax: how far the UI in front has scrolled since the last UpdateParticles (px)
static float gParallaxX = 0.0f, gParallaxY = 0.0f;
static bool  gParallaxOn = true;

void SetParallaxEnabled(bool on) { gParallaxOn = on; }

void ParticlesParallax(float dx, float dy) { if (gParallaxOn) { gParallaxX += dx; gParallaxY += dy; } }

// A particle leaves the screen this far outside its edges. The parallax wraps it at the same place: with a
// smaller limit in UpdateParticles, a snowflake wrapped to the bottom was started at the top again at once,
// and all of them gathered there while a list was scrolled down
static const float kParticleEdge = 30.0f;

// Moves the particles by the parallax: closer ones move more with the UI, far ones less, so
// the background looks deep. Bubbles and snowflakes: bigger = closer. Rain (size = streak
// length): a fixed depth per drop. The real position is moved (not only the drawing), so
// the respawn at the screen edge happens where the particle is really seen. Wrapped around
// the edges so none get lost.
static void ApplyParallax(Particle* particles, int count, int style)
{
    if (gParallaxX == 0.0f && gParallaxY == 0.0f) return;
    const float spanX = SCREEN_W + 2.0f * kParticleEdge, spanY = SCREEN_H + 2.0f * kParticleEdge;
    for (int i = 0; i < count; i++)
    {
        Particle& p = particles[i];
        float depth = (style == PARTICLES_RAIN) ? 0.25f + 0.45f * ((i * 37) % 100) / 100.0f
                                                : fminf(0.15f + 0.08f * p.size, 0.75f);
        p.pos.x -= gParallaxX * depth;
        p.pos.y -= gParallaxY * depth;
        while (p.pos.x < -kParticleEdge)            p.pos.x += spanX;
        while (p.pos.x >= SCREEN_W + kParticleEdge) p.pos.x -= spanX;
        while (p.pos.y < -kParticleEdge)            p.pos.y += spanY;
        while (p.pos.y >= SCREEN_H + kParticleEdge) p.pos.y -= spanY;
    }
    gParallaxX = gParallaxY = 0.0f;
}

void UpdateParticles(Particle* particles, int style, float dt)
{
    int count = ParticleCountOf(style);
    if (style != gSpawnedStyle)         // New style: fill the whole screen right away
    {
        for (int i = 0; i < count; i++) SpawnParticle(particles[i], style, true);
        gSpawnedStyle = style;
    }
    ApplyParallax(particles, count, style);

    for (int i = 0; i < count; i++)
    {
        Particle& p = particles[i];
        switch (style)
        {
        case PARTICLES_RAIN:
            p.pos.x += kRainDir.x * p.speed * dt;
            p.pos.y += kRainDir.y * p.speed * dt;
            if (p.pos.y > SCREEN_H + kParticleEdge || p.pos.x < -40.0f) SpawnParticle(p, style, false);
            break;

        case PARTICLES_SNOW:
            p.pos.y += p.speed * dt;
            p.pos.x -= 6.0f * dt;                       // Light wind
            if (p.pos.x < -kParticleEdge) p.pos.x += SCREEN_W + 2.0f * kParticleEdge;
            if (p.pos.y > SCREEN_H + kParticleEdge) SpawnParticle(p, style, false);
            break;

        default:    // Bubbles float up and come back at the bottom
            p.pos.y -= p.speed * dt;
            if (p.pos.y < -kParticleEdge) SpawnParticle(p, style, false);
            break;
        }
    }
}

void DrawParticles(const Particle* particles, double time, int style, float alpha)
{
    if (gSpawnedStyle >= 0) style = gSpawnedStyle;     // What the particle data really holds
    int count = ParticleCountOf(style);
    for (int i = 0; i < count; i++)
    {
        const Particle& p = particles[i];
        switch (style)
        {
        case PARTICLES_RAIN:    // Thin streak along the falling direction
        {
            Vector2 tail = { p.pos.x - kRainDir.x * p.size, p.pos.y - kRainDir.y * p.size };
            DrawLineEx(tail, p.pos, 1.5f, Fade(Color{ 200, 220, 255, 255 }, p.alpha * alpha));
        } break;

        case PARTICLES_SNOW:    // Soft flake that swings left and right while falling
        {
            float swayX = sinf((float)time * 1.3f + i * 0.7f) * (6.0f + p.size * 3.0f);
            DrawCircleV(Vector2{ p.pos.x + swayX, p.pos.y }, p.size, Fade(WHITE, p.alpha * alpha));
        } break;

        default:                // Bubble: slight horizontal sway makes the movement feel organic
        {
            float swayX = sinf((float)time * 0.8f + p.size) * 15.0f;
            DrawCircle((int)(p.pos.x + swayX), (int)p.pos.y, p.size, Fade(WHITE, p.alpha * alpha));
        } break;
        }
    }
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

int UiFitSize(const char* text, int size, int maxWidth, int minSize)
{
    while (size > minSize && UiMeasure(text, size) > maxWidth) size -= 2;
    return size;
}

std::string UiCutText(const char* text, int size, int maxWidth)
{
    std::string s = text;
    if (UiMeasure(text, size) <= maxWidth) return s;
    while (!s.empty())
    {
        while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();       // Whole UTF-8 letter
        if (!s.empty()) s.pop_back();
        while (!s.empty() && s.back() == ' ') s.pop_back();
        std::string cut = s + "\xE2\x80\xA6";
        if (UiMeasure(cut.c_str(), size) <= maxWidth) return cut;
    }
    return s;
}

// Word wrap: fills up to "maxLines" lines no wider than maxW; returns the number of lines,
// "more" = text left over that did not fit
static int WrapText(const char* text, int fontSize, int maxW, char lines[][256], int maxLines, bool& more)
{
    int count = 0;
    const char* p = text;
    while (*p == ' ') p++;
    while (*p && count < maxLines)
    {
        int len = 0, fit = 0;
        char* out = lines[count];
        for (;;)
        {
            int end = len;
            while (p[end] && p[end] != ' ' && end < 250) end++;
            snprintf(out, 256, "%.*s", end, p);
            if (fit > 0 && UiMeasure(out, fontSize) > maxW) break;
            fit = end;
            if (!p[end] || end >= 250) break;
            len = end + 1;
        }
        snprintf(out, 256, "%.*s", fit, p);
        p += fit;
        while (*p == ' ') p++;
        count++;
    }
    more = (*p != 0);
    return count;
}

int UiWrapSentences(const char* source, int fontSize, int maxW, char lines[][256], int maxLines)
{
    char text[1024];                                    // One space between words
    int  n = 0;
    for (const char* s = source; *s && n < (int)sizeof(text) - 1; s++)
        if (*s != ' ' || (n > 0 && text[n - 1] != ' ')) text[n++] = *s;
    text[n] = '\0';

    bool more = false;
    int  count = WrapText(text, fontSize, maxW, lines, maxLines, more);
    // The store text itself already cut with "..." / "\xE2\x80\xA6" (Steam does that): also whole sentences only
    bool cutShort = (n >= 3 && strcmp(text + n - 3, "...") == 0) || (n >= 3 && strcmp(text + n - 3, "\xE2\x80\xA6") == 0);
    if (!more && !cutShort) return count;

    // Shorter and shorter: cut after the last sentence end (". ", "! ", "? ") that still fits
    char cut[1024];
    for (int end = n - 1; end > 0; end--)
    {
        if (!strchr(".!?", text[end - 1]) || text[end] != ' ') continue;
        snprintf(cut, sizeof(cut), "%.*s", end, text);
        count = WrapText(cut, fontSize, maxW, lines, maxLines, more);
        if (!more) return count;
    }

    // Not even one sentence fits: "..." at the end (the store "..." stays when it all fits)
    count = WrapText(text, fontSize, maxW, lines, maxLines, more);
    if (count == 0) return 0;
    char* last = lines[count - 1];
    int   len = (int)strlen(last);
    while (more)
    {
        snprintf(last + len, 256 - len, "...");
        if (UiMeasure(last, fontSize) <= maxW || len == 0) break;
        while (len > 0 && last[len - 1] != ' ') len--;
        while (len > 0 && last[len - 1] == ' ') len--;
    }
    return count;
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

void DrawMenuIcon(int item, Vector2 c, float size, Color col)
{
    static Texture2D tex[MI_COUNT] = {};
    if (item < 0 || item >= MI_COUNT) return;
    if (tex[item].id == 0)
    {
        const int S = 128;                          // Made once, big, drawn scaled down
        Image  img = GenImageColor(S, S, Color{ 255, 255, 255, 0 });
        Color* px = (Color*)img.data;
        for (int y = 0; y < S; y++)
            for (int x = 0; x < S; x++)
            {
                float d = MenuIconDistance(item, (x + 0.5f) * 24.0f / S - 12.0f, (y + 0.5f) * 24.0f / S - 12.0f);
                px[y * S + x].a = (unsigned char)(fminf(fmaxf((1.0f - d) * S / 24.0f + 0.5f, 0.0f), 1.0f) * 255.0f + 0.5f);
            }
        tex[item] = LoadTextureFromImage(img);
        UnloadImage(img);
        GenTextureMipmaps(&tex[item]);
        SetTextureFilter(tex[item], TEXTURE_FILTER_TRILINEAR);
    }
    DrawTexturePro(tex[item], Rectangle{ 0, 0, (float)tex[item].width, (float)tex[item].height },
        Rectangle{ c.x - size / 2.0f, c.y - size / 2.0f, size, size }, Vector2{ 0, 0 }, 0.0f, col);
}

void DrawPowerIcon(Vector2 c, float r, Color col)
{
    // Ring with a gap at the top (raylib angles: 0 = right, 90 = down, 270 = up)
    float t = r * 0.2f;                                          // Line thickness
    DrawRing(c, r - t, r, 270.0f + 40.0f, 270.0f + 360.0f - 40.0f, 36, col);
    DrawLineEx(Vector2{ c.x, c.y - r - 0.5f }, Vector2{ c.x, c.y - r * 0.1f }, t, col);
    DrawCircleV(Vector2{ c.x, c.y - r - 0.5f }, t / 2.0f, col);   // Round line ends
    DrawCircleV(Vector2{ c.x, c.y - r * 0.1f }, t / 2.0f, col);
}

// Distance from the top of a text line to the middle of its capital letters (from the
// glyph of "H" in the loaded font), so texts of different sizes can share one middle line
float UiCapMiddle(int fontSize)
{
    int idx = GetGlyphIndex(gFont, 'H');
    float scale = (float)fontSize / (float)gFont.baseSize;
    return (gFont.glyphs[idx].offsetY + gFont.recs[idx].height / 2.0f) * scale;
}

float UiCapTop(int fontSize)
{
    int idx = GetGlyphIndex(gFont, 'H');
    return gFont.glyphs[idx].offsetY * (float)fontSize / (float)gFont.baseSize;
}

float UiCapHeight(int fontSize)
{
    int idx = GetGlyphIndex(gFont, 'H');
    return gFont.recs[idx].height * (float)fontSize / (float)gFont.baseSize;
}

float UiInkLeft(const char* text, int fontSize)
{
    if (text == NULL || text[0] == 0) return 0.0f;
    int idx = GetGlyphIndex(gFont, (unsigned char)text[0]);
    return gFont.glyphs[idx].offsetX * (float)fontSize / (float)gFont.baseSize;
}

float UiInkRight(const char* text, int fontSize)
{
    if (text == NULL || text[0] == 0) return 0.0f;
    int size = 0, idx = GetGlyphIndex(gFont, GetCodepointPrevious(text + strlen(text), &size));
    float empty = gFont.glyphs[idx].advanceX - gFont.glyphs[idx].offsetX - gFont.recs[idx].width;      // Behind the last letter
    return MeasureTextEx(gFont, text, (float)fontSize, FONT_SPACING).x - empty * (float)fontSize / (float)gFont.baseSize;
}

void UiTextRight(const char* text, float right, float middleY, int fontSize, Color color)
{
    DrawTextEx(gFont, text, Vector2{ right - UiInkRight(text, fontSize), roundf(middleY - UiCapMiddle(fontSize)) }, (float)fontSize, FONT_SPACING, color);
}

// The first letter itself starts at x, without the small space the font leaves before it
void UiTextEdge(const char* text, float x, int y, int fontSize, Color color)
{
    DrawTextEx(gFont, text, Vector2{ x - UiInkLeft(text, fontSize), (float)y }, (float)fontSize, FONT_SPACING, color);
}

void UiTextMiddle(const char* text, int x, float middleY, int fontSize, Color color)
{
    DrawTextEx(gFont, text, Vector2{ (float)x, roundf(middleY - UiCapMiddle(fontSize)) }, (float)fontSize, FONT_SPACING, color);
}

// The font is a variable font and raylib loads only its Regular weight, so bold is faked:
// the text drawn twice, the second copy a little to the right (thicker vertical strokes)
void UiTextMiddleBold(const char* text, int x, float middleY, int fontSize, Color color)
{
    float y = roundf(middleY - UiCapMiddle(fontSize));
    float shift = fontSize * 0.035f;     // ~0.8 px at 22 px
    DrawTextEx(gFont, text, Vector2{ (float)x, y }, (float)fontSize, FONT_SPACING, color);
    DrawTextEx(gFont, text, Vector2{ (float)x + shift, y }, (float)fontSize, FONT_SPACING, color);
}

// Loads a TTF so that it stays smooth when drawn much smaller than "size": the glyph
// atlas gets wide padding (so the smaller mipmap levels do not mix neighbouring glyphs)
// and mipmaps with trilinear filtering. raylib's LoadFontEx has neither, which makes a
// 128 px font drawn at 16 px look jagged / pixelated.
Font LoadUiFont(const char* path, int size, const int* codepoints, int count)
{
    Font font = { 0 };
    int dataSize = 0;
    unsigned char* data = LoadFileData(path, &dataSize);
    if (data == NULL) return GetFontDefault();

    font.baseSize = size;
    font.glyphCount = count;
    font.glyphPadding = size / 8;               // 16 px at 128: still 2 px at 1/8 size
    font.glyphs = LoadFontData(data, dataSize, size, codepoints, count, FONT_DEFAULT, &font.glyphCount);
    UnloadFileData(data);
    if (font.glyphs == NULL) return GetFontDefault();

    Image atlas = GenImageFontAtlas(font.glyphs, &font.recs, font.glyphCount, size, font.glyphPadding, 0);
    font.texture = LoadTextureFromImage(atlas);
    UnloadImage(atlas);

    GenTextureMipmaps(&font.texture);
    SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
    return font;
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

// ------------------------------------------------------------------------------------
// Mouse (switched off with DISABLE_MOUSE in config.h)
// ------------------------------------------------------------------------------------
bool MouseClicked(void)
{
#if DISABLE_MOUSE
    return false;
#else
    return IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
#endif
}

float MouseWheel(void)
{
#if DISABLE_MOUSE
    return 0.0f;
#else
    return GetMouseWheelMove();
#endif
}

// ------------------------------------------------------------------------------------
// Held arrows repeat (moving through a long game list without pressing every time)
// ------------------------------------------------------------------------------------
static bool gNavRepeatOn = true;
void SetNavRepeatEnabled(bool on) { gNavRepeatOn = on; }

static bool NavRepeat(bool pressed, bool down, bool blocked, float& heldTime, float& nextRepeat)
{
    if (pressed) { heldTime = 0.0f; nextRepeat = NAV_REPEAT_DELAY; return true; }
    // Not held, or the opposite arrow was pressed later and is held too: no repeat. Starts again
    // (after the delay) once the other arrow is released.
    if (!down || blocked) { heldTime = 0.0f; nextRepeat = NAV_REPEAT_DELAY; return false; }
    if (!gNavRepeatOn) return false;          // Settings: one step per press only

    heldTime += GetFrameTime();
    if (heldTime < nextRepeat) return false;
    // Faster after 2 s of holding
    nextRepeat += (heldTime > NAV_REPEAT_DELAY + 2.0f) ? NAV_REPEAT_RATE * 0.5f : NAV_REPEAT_RATE;
    return true;
}

// One arrow (keyboard key or d-pad button): pressed this frame / held
static bool ArrowPressed(int key, int button) { return IsKeyPressed(key) || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, button)); }
static bool ArrowDown(int key, int button)    { return IsKeyDown(key) || (IsGamepadAvailable(0) && IsGamepadButtonDown(0, button)); }

// Both arrows of an axis held (left + right, up + down): only the one pressed last repeats,
// so the selection does not jump back and forth. "last" = -1 / +1, the arrow pressed last.
static int gLastH = 0, gLastV = 0;

static bool NavAxis(int dir, int key, int button, int otherKey, int otherButton, int& last, float& held, float& next)
{
    bool pressed = ArrowPressed(key, button);
    bool otherPressed = ArrowPressed(otherKey, otherButton);
    if (pressed && !otherPressed) last = dir;
    else if (otherPressed && !pressed) last = -dir;
    bool blocked = ArrowDown(otherKey, otherButton) && last == -dir;
    return NavRepeat(pressed, ArrowDown(key, button), blocked, held, next);
}

bool NavLeft(void)
{
    static float held = 0.0f, next = 0.0f;
    return NavAxis(-1, KEY_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT, KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, gLastH, held, next);
}

bool NavRight(void)
{
    static float held = 0.0f, next = 0.0f;
    return NavAxis(1, KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, KEY_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT, gLastH, held, next);
}

bool NavUp(void)
{
    static float held = 0.0f, next = 0.0f;
    return NavAxis(-1, KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP, KEY_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN, gLastV, held, next);
}

bool NavDown(void)
{
    static float held = 0.0f, next = 0.0f;
    return NavAxis(1, KEY_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN, KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP, gLastV, held, next);
}

void DrawScrollBar(float x, float top, float bottom, float view, float content, float scroll)
{
    if (content <= view) return;                    // Everything fits: no bar
    float trackH = bottom - top;
    float barH = fmaxf(trackH * view / content, 24.0f);
    float t = fminf(fmaxf(scroll / (content - view), 0.0f), 1.0f);
    DrawRectangleRounded(Rectangle{ x, top, 4.0f, trackH }, 1.0f, 4, Fade(UiInk(), 0.1f));
    DrawRectangleRounded(Rectangle{ x, top + (trackH - barH) * t, 4.0f, barH }, 1.0f, 4, Fade(UiInk(), 0.5f));
}

float ListRowFade(float top, float bottom)
{
    // Fully visible from the place of the first row under its title down to the end of the list
    float up = (top - (SETTINGS_LIST_TOP + SECTION_HEADER_H - ROW_FADE)) / ROW_FADE;
    float down = (SETTINGS_LIST_BOTTOM + ROW_FADE_BOTTOM - bottom) / ROW_FADE_BOTTOM;
    return fminf(fmaxf(fminf(up, down), 0.0f), 1.0f);
}

float ListTitleFade(float& y, float firstRowBottom, float lastRowTop)
{
    y = fmaxf(y, SETTINGS_LIST_TOP);
    return ListRowFade(lastRowTop, firstRowBottom);
}

void DrawListScrollBar(float rowH, float rowGap, float scroll, float maxScroll)
{
    const float top = SETTINGS_LIST_TOP + SECTION_HEADER_H;
    const float rows = floorf((SETTINGS_LIST_BOTTOM - top + rowGap) / (rowH + rowGap));       // Whole rows that fit
    const float height = rows * (rowH + rowGap) - rowGap;
    DrawScrollBar(SCROLLBAR_X, top, top + height, height, height + maxScroll, scroll);
}

float ListScrollTarget(int sel, float scroll, float rowH, const std::function<float(int)>& rowTop)
{
    const float under = SETTINGS_LIST_TOP + SECTION_HEADER_H;       // Place of a row right under the title
    float target = fminf(scroll, rowTop(sel) - under);
    target = fmaxf(target, rowTop(sel) + rowH - SETTINGS_LIST_BOTTOM);
    for (int i = 0; i < sel; i++)                                   // The next position with a row in that place
        if (rowTop(i) - under >= target - 0.25f) return rowTop(i) - under;
    return rowTop(sel) - under;
}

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

// ------------------------------------------------------------------------------------
// On / off switch. raylib draws shapes without antialiasing (hard pixel steps), so its parts
// are made once on the CPU 8x bigger with soft edges, mipmapped, and drawn scaled down.
// ------------------------------------------------------------------------------------

// Capsule w x h (UI px): filled, or only an outline "stroke" thick. "hole": radius of a round hole in its right end
static Texture2D SoftCapsule(float w, float h, float stroke, float hole = 0.0f)
{
    const float k = 8.0f;
    int W = (int)(w * k), H = (int)(h * k);
    float r = H / 2.0f, st = stroke * k;
    Image img = GenImageColor(W, H, Color{ 255, 255, 255, 0 });
    Color* px = (Color*)img.data;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
        {
            float cx = fminf(fmaxf(x + 0.5f, r), W - r);                 // Nearest point on the middle line
            float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - r) * (y + 0.5f - r)) - r;   // < 0 inside
            float a = fminf(fmaxf(0.5f - d, 0.0f), 1.0f);
            if (st > 0.0f) a *= fminf(fmaxf(d + st + 0.5f, 0.0f), 1.0f);
            if (hole > 0.0f) a *= fminf(fmaxf(hypotf(x + 0.5f - (W - r), y + 0.5f - r) - hole * k + 0.5f, 0.0f), 1.0f);
            px[y * W + x].a = (unsigned char)(a * 255.0f + 0.5f);
        }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    return t;
}

static void DrawSoft(Texture2D t, Rectangle dst, Color c)
{
    DrawTexturePro(t, Rectangle{ 0, 0, (float)t.width, (float)t.height }, dst, Vector2{ 0, 0 }, 0.0f, c);
}

// Empty circle with soft edges, the line is 0.15 of the radius thick (1.5 px at 10)
void DrawSoftCircleOutline(Vector2 c, float r, Color col)
{
    static Texture2D ring = SoftCapsule(20.0f, 20.0f, 1.5f);
    DrawSoft(ring, Rectangle{ c.x - r, c.y - r, 2.0f * r, 2.0f * r }, col);
}

// Rectangle with round corners of "radius" (UI px) and soft edges: the four quarters of a smooth
// disc in the corners + plain rectangles between them (nothing drawn twice, so see-through colors
// stay even). The corners are exact circles at any size, unlike DrawRectangleRounded.
void DrawSoftRoundedRect(Rectangle r, float radius, Color c)
{
    static Texture2D disc = SoftCapsule(64.0f, 64.0f, 0.0f);
    float rad = fminf(radius, fminf(r.width, r.height) / 2.0f);
    float h = disc.width / 2.0f;
    float x0 = r.x, y0 = r.y, x1 = r.x + r.width, y1 = r.y + r.height;
    DrawTexturePro(disc, Rectangle{ 0, 0, h, h }, Rectangle{ x0, y0, rad, rad }, Vector2{ 0, 0 }, 0.0f, c);
    DrawTexturePro(disc, Rectangle{ h, 0, h, h }, Rectangle{ x1 - rad, y0, rad, rad }, Vector2{ 0, 0 }, 0.0f, c);
    DrawTexturePro(disc, Rectangle{ 0, h, h, h }, Rectangle{ x0, y1 - rad, rad, rad }, Vector2{ 0, 0 }, 0.0f, c);
    DrawTexturePro(disc, Rectangle{ h, h, h, h }, Rectangle{ x1 - rad, y1 - rad, rad, rad }, Vector2{ 0, 0 }, 0.0f, c);
    if (r.width > 2.0f * rad) DrawRectangleRec(Rectangle{ x0 + rad, y0, r.width - 2.0f * rad, r.height }, c);
    if (r.height > 2.0f * rad)
    {
        DrawRectangleRec(Rectangle{ x0, y0 + rad, rad, r.height - 2.0f * rad }, c);
        DrawRectangleRec(Rectangle{ x1 - rad, y0 + rad, rad, r.height - 2.0f * rad }, c);
    }
}

static Color MixColor(Color a, Color b, float t)
{
    return Color{ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                  (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t) };
}

// Image (its part "src") in a rectangle with round corners and soft edges, tinted "top" to "bottom".
// A fan from the middle + a thin fading rim, so the picture itself is cut round
void DrawSoftRoundedImage(Texture2D tex, Rectangle src, Rectangle r, float radius, Color top, Color bottom)
{
    const float soft = 0.4f;                    // Half of the soft edge, like the focus ring
    const float rad = fminf(radius, fminf(r.width, r.height) / 2.0f);
    const float x0 = r.x, y0 = r.y, x1 = r.x + r.width, y1 = r.y + r.height;
    const Vector2 center[4] = { { x1 - rad, y0 + rad }, { x1 - rad, y1 - rad }, { x0 + rad, y1 - rad }, { x0 + rad, y0 + rad } };
    const int kSteps = 10, kCount = 4 * (kSteps + 1);

    auto put = [&](Vector2 p, float cover)
        {
            float u = (p.x - x0) / r.width, v = (p.y - y0) / r.height;
            Color c = MixColor(top, bottom, fminf(fmaxf(v, 0.0f), 1.0f));
            rlColor4ub(c.r, c.g, c.b, (unsigned char)(c.a * cover + 0.5f));
            rlTexCoord2f((src.x + src.width * u) / tex.width, (src.y + src.height * v) / tex.height);
            rlVertex2f(p.x, p.y);
        };
    auto point = [&](int i, float out)          // Outline clockwise, moved "out" px outwards
        {
            int   k = (i % kCount) / (kSteps + 1), s = (i % kCount) % (kSteps + 1);
            float a = (-90.0f + 90.0f * (k + (float)s / kSteps)) * DEG2RAD;
            return Vector2{ center[k].x + cosf(a) * (rad + out), center[k].y + sinf(a) * (rad + out) };
        };

    const Vector2 mid = { (x0 + x1) / 2.0f, (y0 + y1) / 2.0f };
    rlCheckRenderBatchLimit(kCount * 8);
    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
    for (int i = 0; i < kCount; i++)
    {
        Vector2 a = point(i, -soft), b = point(i + 1, -soft);
        put(a, 1.0f); put(mid, 1.0f); put(b, 1.0f); put(b, 1.0f);
        put(point(i, soft), 0.0f); put(a, 1.0f); put(b, 1.0f); put(point(i + 1, soft), 0.0f);
    }
    rlEnd();
    rlSetTexture(0);
}

void DrawSoftRoundedGradient(Rectangle r, float radius, Color top, Color bottom)
{
    Texture2D white = { rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    DrawSoftRoundedImage(white, Rectangle{ 0, 0, 1, 1 }, r, radius, top, bottom);
}

static bool gRingPulse = false;         // true = the whole ring pulses, false = the passing light
void SetFocusRingPulse(bool on) { gRingPulse = on; }
static Color gRingTint = WHITE;
void  SetFocusRingTint(Color c) { gRingTint = c; }
Color FocusRingTint(void) { return gRingTint; }
Color BrightColor(Color c)
{
    Vector3 hsv = ColorToHSV(c);
    Color   out = ColorFromHSV(hsv.x, fminf(fmaxf(hsv.y, 0.45f), 0.8f), 1.0f);

    // Blue and red look dark even at full brightness: a bit of white until they are light enough
    float light = (0.299f * out.r + 0.587f * out.g + 0.114f * out.b) / 255.0f;
    if (light < 0.55f) out = MixColor(out, WHITE, (0.55f - light) / (1.0f - light));
    return out;
}
Color UiInk(void) { return MixColor(WHITE, gRingTint, UI_GAME_COLOR); }
Color UiInkSmall(void) { return MixColor(WHITE, gRingTint, UI_GAME_COLOR_SMALL); }
Color UiPanel(Color dark)
{
    if (!BUTTON_GAME_COLOR) return dark;
    float colored = fminf((255 - std::min(gRingTint.r, std::min(gRingTint.g, gRingTint.b))) / 60.0f, 1.0f);
    float k = std::max(dark.r, std::max(dark.g, dark.b)) / 255.0f;
    return MixColor(dark, Color{ (unsigned char)(gRingTint.r * k), (unsigned char)(gRingTint.g * k), (unsigned char)(gRingTint.b * k), dark.a }, colored);
}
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
void  SetFocusRingThick(float px) { gRingThick = px; }
float FocusRingThick(void) { return gRingThick; }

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

void DrawPopupWindow(Rectangle r, float alpha, float border)
{
    // The border is a solid color: a see-through one lets the pictures below shine through as a jagged line
    const Color dark = { 26, 26, 32, 255 }, line = UiFill(0.2f);
    const Color panel = MixColor(dark, UiPanel(dark), POPUP_COLOR);         // Only a hint of the color: a full one is heavy with yellow or red games
    const Color edge = MixColor(panel, Color{ line.r, line.g, line.b, 255 }, line.a / 255.0f);
    // Only a line around it, not a bigger box below: that one would show through the window
    DrawSoftRoundedRect(r, POPUP_RADIUS, Fade(panel, POPUP_ALPHA * alpha));
    DrawRectangleRoundedLinesEx(r, 2.0f * POPUP_RADIUS / fminf(r.width, r.height), 16, border, Fade(edge, alpha));
}

static float gWhiteTexts = 0.0f;                    // 0 = colored .. 1 = white
void  SetWhiteTexts(bool white, float dt) { gWhiteTexts += ((white ? 1.0f : 0.0f) - gWhiteTexts) * (1.0f - expf(-10.0f * dt)); }
Color UiTextInk() { return MixColor(UiInk(), WHITE, gWhiteTexts); }
Color UiTextInkSmall() { return MixColor(UiInkSmall(), WHITE, gWhiteTexts); }

Color UiInkDark() { return UiPanel(Color{ 20, 20, 40, 255 }); }
Color ButtonInk(float focus) { return MixColor(UiTextInk(), UiInkDark(), FOCUS_WHITE ? focus : 0.0f); }

static int gButtonStyle = BUTTON_OUTLINE;
void  SetButtonStyle(int style) { gButtonStyle = style; }
int   GetButtonStyle() { return gButtonStyle; }
Color ButtonFillInk(float focus)
{
    if (gButtonStyle == BUTTON_OUTLINE) return ButtonInk(focus);
    // Dark on white and on light colors, white on the darker ones
    const Color c = gRingTint;
    const bool  light = gButtonStyle >= BUTTON_WHITE || 0.299f * c.r + 0.587f * c.g + 0.114f * c.b > 130.0f;
    return MixColor(UiTextInk(), light ? Color{ 20, 20, 20, 255 } : WHITE, focus);
}

void DrawButtonRing(Rectangle r, float radius, float focus)
{
    if (gButtonStyle == BUTTON_OUTLINE) DrawFocusEdge(r, radius, focus);
    else DrawFocusRing(r, radius, focus, gButtonStyle >= BUTTON_WHITE ? WHITE : BLANK);
}

void DrawButtonShape(Rectangle r, float radius, float focus, float alpha)
{
    if (gButtonStyle == BUTTON_OUTLINE) { DrawFocusBox(r, radius, 0.16f, focus, alpha); return; }
    DrawSoftRoundedRect(r, radius, gButtonStyle == BUTTON_WHITE_GRAY ? Fade(WHITE, 0.16f * alpha) : UiFill(0.16f * alpha));
    if (focus <= 0.0f) return;
    DrawSoftRoundedRect(r, radius, Fade(gButtonStyle >= BUTTON_WHITE ? WHITE : gRingTint, focus * alpha));
    DrawButtonRing(r, radius, focus * alpha);
}

static bool  gSolidRows = false, gClearRows = false, gWhiteRows = false;
static Color gRowTop = BLACK, gRowBottom = BLACK;
void SetRowLook(bool solid, bool clear, bool white, Color top, Color bottom) { gSolidRows = solid; gClearRows = clear; gWhiteRows = white; gRowTop = top; gRowBottom = bottom; }

void DrawRowBox(Rectangle r, float radius, float focus, float alpha)
{
    const float shown = gClearRows ? focus : 1.0f;      // How much of the background there is
    if (gSolidRows && shown * alpha > 0.0f)
    {
        auto at = [=](float y) { return Fade(MixColor(MixColor(gRowTop, gRowBottom, fminf(fmaxf(y / SCREEN_H, 0.0f), 1.0f)), BLACK, SETTINGS_SHADE), shown * alpha); };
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
    DrawSoftRoundedRect(Rectangle{ left, y - trackH / 2.0f, right - left, trackH }, trackH / 2.0f, track);
    // One solid color: a see-through bar would show under the knob
    const Color bar = Fade(MixColor(UiPanel(Color{ 26, 26, 32, 255 }), color, dim ? 0.4f : 1.0f), alpha);
    DrawSoftRoundedRect(Rectangle{ left, y - trackH / 2.0f, knobX - left, trackH }, trackH / 2.0f, bar);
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
    float right = row.x + row.width - 30.0f;
    // Not highlighted: the value ends on the row margin like the switches and the other texts.
    // Highlighted: it slides left to make room for the right arrow, whose point ends on the margin.
    float textRight = right - s * (arrowW - arrowPad + gap);
    float textX = textRight - UiInkRight(text, (int)fs);         // The last letter ends there, without its empty side
    float textY = roundf(row.y + row.height / 2.0f - (dots ? (UiCapTop((int)fs) + fs + 8.5f) / 2.0f : UiCapMiddle((int)fs)));     // With the dots: both together are in the middle
    DrawTextEx(gFont, text, Vector2{ textX, textY }, fs, FONT_SPACING, main);

    if (s > 0.01f)
    {
        Color ac = main;
        ac.a = (unsigned char)(ac.a * s);                         // The arrows fade in while the value slides
        // Middle of the capitals and digits
        float cy = textY + UiCapTop((int)fs) + UiCapHeight((int)fs) / 2.0f;
        Rectangle src = { 0, 0, (float)chevron.width, (float)chevron.height };
        DrawTexturePro(chevron, src, Rectangle{ right + arrowPad - arrowW, cy - arrowH / 2.0f, arrowW, arrowH }, Vector2{ 0, 0 }, 0.0f, ac);
        src.width = -src.width;                                   // Mirrored: "<"
        if (!link)
            DrawTexturePro(chevron, src, Rectangle{ textX + UiInkLeft(text, (int)fs) - gap - arrowW, cy - arrowH / 2.0f, arrowW, arrowH }, Vector2{ 0, 0 }, 0.0f, ac);
    }
    if (dots)
    {
        const float r = 2.5f, step = 10.0f;
        float cx0 = roundf(textRight) - r - (count - 1) * step;         // Right-aligned under the value
        float cy = textY + fs + 6.0f;
        for (int i = 0; i < count; i++)
        {
            Color c = main;
            if (i != index) c.a = (unsigned char)(c.a * (selected ? 0.25f : 0.3f));
            DrawTexturePro(dot, Rectangle{ 0, 0, (float)dot.width, (float)dot.height },
                Rectangle{ cx0 + i * step - r, cy - r, 2.0f * r, 2.0f * r }, Vector2{ 0, 0 }, 0.0f, c);
        }
    }
}
