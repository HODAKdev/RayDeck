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
    DrawParticles(particles, time);
}

void DrawBackgroundGradient(const Theme* theme, float alpha)
{
    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, Fade(theme->top, alpha), Fade(theme->bottom, alpha));
}

void DrawParticles(const Particle* particles, double time, float alpha)
{
    for (int i = 0; i < PARTICLE_COUNT; i++)
    {
        // Slight horizontal sway makes the movement feel organic
        float swayX = sinf((float)time * 0.8f + particles[i].size) * 15.0f;
        DrawCircle((int)(particles[i].pos.x + swayX), (int)particles[i].pos.y,
            particles[i].size, Fade(WHITE, particles[i].alpha * alpha));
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
    DrawRing(c, r - 3.0f, r, 270.0f + 40.0f, 270.0f + 360.0f - 40.0f, 36, col);
    DrawLineEx(Vector2{ c.x, c.y - r - 1.0f }, Vector2{ c.x, c.y - r * 0.15f }, 3.0f, col);
}
