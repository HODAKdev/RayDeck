#include "ui/ui.h"

#include <ctype.h>
#include <math.h>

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

void DrawStarShape(Vector2 c, float outerR, Color col)
{
    float innerR = outerR * 0.45f;

    for (int i = 0; i < 10; i++)
    {
        float a1 = -PI / 2.0f + i * PI / 5.0f;
        float a2 = -PI / 2.0f + (i + 1) * PI / 5.0f;
        float r1 = (i % 2 == 0) ? outerR : innerR;
        float r2 = ((i + 1) % 2 == 0) ? outerR : innerR;

        Vector2 p1 = { c.x + cosf(a1) * r1, c.y + sinf(a1) * r1 };
        Vector2 p2 = { c.x + cosf(a2) * r2, c.y + sinf(a2) * r2 };

        // raylib only draws triangles with the right winding order,
        // so we draw each triangle in both orientations
        DrawTriangle(c, p1, p2, col);
        DrawTriangle(c, p2, p1, col);
    }
}

void DrawRating(int rating, float x, float y)
{
    for (int i = 0; i < 5; i++)
    {
        Color col = (i < rating) ? Color{ 255, 200, 40, 255 } : Fade(WHITE, 0.25f);
        DrawStarShape(Vector2{ x + i * 30.0f + 12.0f, y }, 12.0f, col);
    }
}

void DrawLockIcon(Vector2 c, float s, Color col)
{
    // Shackle (the arch on top)
    DrawRing(Vector2{ c.x, c.y - s * 0.1f }, s * 0.22f, s * 0.34f, 180.0f, 360.0f, 16, col);

    // Body
    DrawRectangleRounded(Rectangle{ c.x - s / 2.0f, c.y - s * 0.1f, s, s * 0.7f }, 0.25f, 6, col);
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

void UpdateParticles(Particle* particles, int style, float dt)
{
    static int lastStyle = -1;
    int count = ParticleCountOf(style);
    if (style != lastStyle)             // New style: fill the whole screen right away
    {
        for (int i = 0; i < count; i++) SpawnParticle(particles[i], style, true);
        lastStyle = style;
    }

    for (int i = 0; i < count; i++)
    {
        Particle& p = particles[i];
        switch (style)
        {
        case PARTICLES_RAIN:
            p.pos.x += kRainDir.x * p.speed * dt;
            p.pos.y += kRainDir.y * p.speed * dt;
            if (p.pos.y > SCREEN_H + 30.0f || p.pos.x < -40.0f) SpawnParticle(p, style, false);
            break;

        case PARTICLES_SNOW:
            p.pos.y += p.speed * dt;
            p.pos.x -= 6.0f * dt;                       // Light wind
            if (p.pos.y > SCREEN_H + 10.0f) SpawnParticle(p, style, false);
            break;

        default:    // Bubbles float up and come back at the bottom
            p.pos.y -= p.speed * dt;
            if (p.pos.y < -10.0f) SpawnParticle(p, style, false);
            break;
        }
    }
}

void DrawParticles(const Particle* particles, double time, int style, float alpha)
{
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
    // Newer raylib versions take the center as a Vector2 (older ones take two ints)
    DrawCircleGradient(center, radius, ColorBrightness(color, 0.25f), ColorBrightness(color, -0.15f));

    char letter[2] = { name[0] != '\0' ? (char)toupper((unsigned char)name[0]) : '?', '\0' };
    int  size = (int)(radius * 1.0f);
    int  width = UiMeasure(letter, size);
    UiText(letter, (int)(center.x - width / 2.0f), (int)(center.y - size * 0.55f), size, WHITE);
}

int UiFitSize(const char* text, int size, int maxWidth, int minSize)
{
    while (size > minSize && UiMeasure(text, size) > maxWidth) size -= 2;
    return size;
}

void DrawCoverImage(Texture2D tex, Rectangle r, Color background, float alpha)
{
    float texAspect = (float)tex.width / (float)tex.height;
    float boxAspect = r.width / r.height;

    if (fabsf(texAspect - boxAspect) < 0.2f)
    {
        // Fill: crop the longer side so the image is not stretched
        Rectangle src = { 0, 0, (float)tex.width, (float)tex.height };
        if (texAspect > boxAspect) { src.width = tex.height * boxAspect; src.x = (tex.width - src.width) / 2.0f; }
        else                       { src.height = tex.width / boxAspect; src.y = (tex.height - src.height) / 2.0f; }
        DrawTexturePro(tex, src, r, Vector2{ 0, 0 }, 0.0f, Fade(WHITE, alpha));
    }
    else
    {
        // Fit: colored background with the whole image in the middle
        DrawRectangleGradientV((int)r.x, (int)r.y, (int)r.width, (int)r.height,
            Fade(ColorBrightness(background, -0.2f), alpha), Fade(ColorBrightness(background, -0.6f), alpha));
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

void UiTextMiddle(const char* text, int x, float middleY, int fontSize, Color color)
{
    DrawTextEx(gFont, text, Vector2{ (float)x, roundf(middleY - UiCapMiddle(fontSize)) }, (float)fontSize, FONT_SPACING, color);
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
