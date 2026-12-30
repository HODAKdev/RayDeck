// Shapes of ui.h with soft edges: star, marks, dots, gear, menu icons, round rectangles and images
#include "ui/draw/ui.h"
#include "ui/draw/ui_parts.h"
#include "ui/draw/menu_icons.h"

#include "rlgl.h"

#include <math.h>
#include <vector>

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

// Makes the texture of the star once, with soft edges.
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

// Star for favorites and ratings.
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

// X mark: does not meet the requirements.
void DrawCrossMark(Vector2 c, float size, Color col)
{
    static const Vector2 pts[12] = { { 128.0f, 104.0f }, { 204.0f, 28.0f }, { 228.0f, 52.0f }, { 152.0f, 128.0f }, { 228.0f, 204.0f }, { 204.0f, 228.0f },
                                     { 128.0f, 152.0f }, { 52.0f, 228.0f }, { 28.0f, 204.0f }, { 104.0f, 128.0f }, { 28.0f, 52.0f }, { 52.0f, 28.0f } };
    static Texture2D tex = SoftPolygon(pts, 12);
    DrawTexturePro(tex, Rectangle{ 0, 0, 256.0f, 256.0f }, Rectangle{ c.x - size / 2.0f, c.y - size / 2.0f, size, size }, Vector2{ 0, 0 }, 0.0f, col);
}

// Wave mark: about the same as required.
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

// Five stars, "rating" of them are filled.
void DrawRating(int rating, float x, float y)
{
    for (int i = 0; i < 5; i++)
    {
        Color col = (i < rating) ? Color{ 255, 200, 40, 255 } : Fade(WHITE, 0.25f);
        DrawStarShape(Vector2{ x + i * 30.0f + 12.0f, y }, 12.0f, col);
    }
}

// Gear icon made of simple shapes.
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

// Draws an icon from menu_icons.h in any size and color. "c" is its middle.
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

// Power symbol made of simple shapes.
void DrawPowerIcon(Vector2 c, float r, Color col)
{
    // Ring with a gap at the top (raylib angles: 0 = right, 90 = down, 270 = up)
    float t = r * 0.2f;                                          // Line thickness
    DrawRing(c, r - t, r, 270.0f + 40.0f, 270.0f + 360.0f - 40.0f, 36, col);
    DrawLineEx(Vector2{ c.x, c.y - r - 0.5f }, Vector2{ c.x, c.y - r * 0.1f }, t, col);
    DrawCircleV(Vector2{ c.x, c.y - r - 0.5f }, t / 2.0f, col);   // Round line ends
    DrawCircleV(Vector2{ c.x, c.y - r * 0.1f }, t / 2.0f, col);
}

// ------------------------------------------------------------------------------------
// Parts of the switch and round shapes. raylib draws shapes without antialiasing (hard pixel steps), so its parts
// are made once on the CPU 8x bigger with soft edges, mipmapped, and drawn scaled down.
// ------------------------------------------------------------------------------------

// Capsule w x h (UI px): filled, or only an outline "stroke" thick. "hole": radius of a round hole in its right end
Texture2D SoftCapsule(float w, float h, float stroke, float hole)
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

// Stretches a whole texture into a rectangle.
void DrawSoft(Texture2D t, Rectangle dst, Color c)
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

// Color between two others: t = 0 is "a", t = 1 is "b".
Color MixColor(Color a, Color b, float t)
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

// Box with round corners and a color gradient from the top to the bottom.
void DrawSoftRoundedGradient(Rectangle r, float radius, Color top, Color bottom)
{
    Texture2D white = { rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    DrawSoftRoundedImage(white, Rectangle{ 0, 0, 1, 1 }, r, radius, top, bottom);
}
