#include "stores/library/art_colors.h"
#include "ui/draw/ui.h"

#include <algorithm>
#include <math.h>
#include <string.h>

// Main color of rows y0..y1 of an RGBA image. Vivid pixels count much more than grey
// ones, so a mostly dark cover with a red logo gives red, not muddy brown.
Color ComputeAccent(const std::vector<unsigned char>& rgba, int w, int y0, int y1)
{
    double r = 0, g = 0, b = 0, total = 0;
    for (int y = y0; y < y1; y += 3)
    {
        const unsigned char* row = rgba.data() + (size_t)y * w * 4;
        for (int x = 0; x < w; x += 3)
        {
            const unsigned char* p = row + x * 4;
            int    mx = std::max(p[0], std::max(p[1], p[2]));
            int    mn = std::min(p[0], std::min(p[1], p[2]));
            double v = mx / 255.0;
            double s = (mx > 0) ? (double)(mx - mn) / mx : 0.0;
            double weight = 0.03 + s * s * v;      // Small base weight: grey covers stay grey
            r += p[0] * weight;
            g += p[1] * weight;
            b += p[2] * weight;
            total += weight;
        }
    }
    if (total <= 0.0) return Color{ 40, 40, 40, 255 };
    return Color{ (unsigned char)(r / total), (unsigned char)(g / total), (unsigned char)(b / total), 255 };
}

// Color of the focus ring: the hue that stands out most in the picture (not an average of all of them, that
// would be muddy), made bright enough to be seen on a dark background. White when the picture is almost grey.
Color ComputeFocusColor(const std::vector<unsigned char>& rgba, int w, int h)
{
    const int BINS = 24;                            // 15 degrees each
    double weight[BINS] = { 0 }, r[BINS] = { 0 }, g[BINS] = { 0 }, b[BINS] = { 0 };
    double total = 0, samples = 0;
    for (int y = 0; y < h; y += 3)
    {
        const unsigned char* row = rgba.data() + (size_t)y * w * 4;
        for (int x = 0; x < w; x += 3)
        {
            const unsigned char* p = row + x * 4;
            samples += 1.0;
            int mx = std::max(p[0], std::max(p[1], p[2])), mn = std::min(p[0], std::min(p[1], p[2]));
            if (mx - mn < 40) continue;             // Grey, or too dark to have a color
            double c = (mx - mn) / 255.0, k = c * c;
            int    bin = (int)(ColorToHSV(Color{ p[0], p[1], p[2], 255 }).x / 360.0f * BINS) % BINS;
            weight[bin] += k;
            r[bin] += p[0] * k;
            g[bin] += p[1] * k;
            b[bin] += p[2] * k;
            total += k;
        }
    }
    if (samples <= 0.0 || total / samples < 0.004) return WHITE;

    // The strongest hue together with its neighbors
    int    best = 0;
    double bestSum = -1.0;
    for (int i = 0; i < BINS; i++)
    {
        double sum = weight[(i + BINS - 1) % BINS] + weight[i] + weight[(i + 1) % BINS];
        if (sum > bestSum) { bestSum = sum; best = i; }
    }
    double cr = 0, cg = 0, cb = 0;
    for (int k = -1; k <= 1; k++)
    {
        int i = (best + k + BINS) % BINS;
        cr += r[i]; cg += g[i]; cb += b[i];
    }
    return BrightColor(Color{ (unsigned char)(cr / bestSum), (unsigned char)(cg / bestSum), (unsigned char)(cb / bestSum), 255 });
}

// The background art as a grid of average colors, one per 40 x 40 px of the 1280 x 720 screen
std::vector<Color> ComputeArtGrid(const std::vector<unsigned char>& rgba, int w, int h)
{
    std::vector<Color> grid(ART_GRID_W * ART_GRID_H, BLACK);
    for (int cy = 0; cy < ART_GRID_H; cy++)
        for (int cx = 0; cx < ART_GRID_W; cx++)
        {
            unsigned int r = 0, g = 0, b = 0, count = 0;
            for (int y = cy * h / ART_GRID_H; y < (cy + 1) * h / ART_GRID_H; y += 4)
                for (int x = cx * w / ART_GRID_W; x < (cx + 1) * w / ART_GRID_W; x += 4)
                {
                    const unsigned char* p = rgba.data() + ((size_t)y * w + x) * 4;
                    r += p[0]; g += p[1]; b += p[2];
                    count++;
                }
            if (count > 0) grid[cy * ART_GRID_W + cx] = Color{ (unsigned char)(r / count), (unsigned char)(g / count), (unsigned char)(b / count), 255 };
        }
    return grid;
}

// Color in CIELAB, where distances are as big as the eye sees them: x = lightness 0..100, y / z = green-red / blue-yellow
Vector3 ToLab(Color c, float light)
{
    auto lin = [light](unsigned char v) { float f = v * light / 255.0f; return f <= 0.04045f ? f / 12.92f : powf((f + 0.055f) / 1.055f, 2.4f); };
    auto curve = [](float t) { return t > 0.008856f ? cbrtf(t) : 7.787f * t + 16.0f / 116.0f; };
    const float r = lin(c.r), g = lin(c.g), b = lin(c.b);
    const float x = curve((0.4124f * r + 0.3576f * g + 0.1805f * b) / 0.9505f);
    const float y = curve(0.2126f * r + 0.7152f * g + 0.0722f * b);
    const float z = curve((0.0193f * r + 0.1192f * g + 0.9505f * b) / 1.089f);
    return Vector3{ 116.0f * y - 16.0f, 500.0f * (x - y), 200.0f * (y - z) };
}

// Cuts the middle 16:9 part out of an image and scales it down to at most 1920x1080
// (bilinear), so every background fills the screen the same way.
void CropTo16x9(std::vector<unsigned char>& rgba, int& w, int& h)
{
    float cx = 0, cy = 0, cw = (float)w, ch = (float)h;
    if ((float)w / h > 16.0f / 9.0f) { cw = h * 16.0f / 9.0f; cx = (w - cw) / 2.0f; }
    else                             { ch = w * 9.0f / 16.0f; cy = (h - ch) / 2.0f; }

    int ow = (int)fminf(cw, 1920.0f);
    int oh = ow * 9 / 16;
    std::vector<unsigned char> out((size_t)ow * oh * 4);

    for (int y = 0; y < oh; y++)
    {
        float sy = cy + (y + 0.5f) * ch / oh - 0.5f;
        int   y0 = std::max(0, std::min(h - 1, (int)sy)), y1 = std::min(h - 1, y0 + 1);
        float fy = fminf(fmaxf(sy - y0, 0.0f), 1.0f);
        for (int x = 0; x < ow; x++)
        {
            float sx = cx + (x + 0.5f) * cw / ow - 0.5f;
            int   x0 = std::max(0, std::min(w - 1, (int)sx)), x1 = std::min(w - 1, x0 + 1);
            float fx = fminf(fmaxf(sx - x0, 0.0f), 1.0f);

            const unsigned char* a = &rgba[((size_t)y0 * w + x0) * 4];
            const unsigned char* b = &rgba[((size_t)y0 * w + x1) * 4];
            const unsigned char* c = &rgba[((size_t)y1 * w + x0) * 4];
            const unsigned char* d = &rgba[((size_t)y1 * w + x1) * 4];
            unsigned char*       o = &out[((size_t)y * ow + x) * 4];
            for (int k = 0; k < 4; k++)
            {
                float top = a[k] + (b[k] - a[k]) * fx;
                float bottom = c[k] + (d[k] - c[k]) * fx;
                o[k] = (unsigned char)(top + (bottom - top) * fy + 0.5f);
            }
        }
    }

    rgba.swap(out);
    w = ow;
    h = oh;
}
