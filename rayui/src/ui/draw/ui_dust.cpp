// Golden dust, the beam of light and the light under water: effects behind the screens (Settings > Appearance).
// The dust is calculated from the time only, it does not use the Particle data of the other styles.
#include "ui/draw/ui.h"
#include "rlgl.h"

#include <math.h>

namespace {

// 0 before a, 1 after b, smooth in between
float Ramp(float t, float a, float b)
{
    float x = fminf(fmaxf((t - a) / (b - a), 0.0f), 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

// The beam of light from the top left, its haze on the floor and the dark blue around it
const char* kBeam = R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform float uTime;
uniform float uLight;           // 0 = dark .. 1 = the beam is on
uniform vec4  uTint;            // The light gets this color, a = how much of it

float Hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float Noise(float x, float row)
{
    float i = floor(x), f = fract(x);
    return mix(Hash(vec2(i, row)), Hash(vec2(i + 1.0, row)), f * f * (3.0 - 2.0 * f));
}

void main()
{
    vec2  p = vec2(fragTexCoord.x * 16.0 / 9.0, fragTexCoord.y);        // y goes down
    vec2  d = p - vec2(0.30, -0.22);
    float dist = length(d), angle = atan(d.x, d.y);

    // Rays of two sizes that slowly slide over each other; soft edge on the left, sharper on the right
    float rays = 0.55 + 0.30 * Noise(angle * 9.0 + uTime * 0.12, 1.0) + 0.25 * Noise(angle * 26.0 - uTime * 0.2, 2.0);
    float cone = smoothstep(-0.75, -0.05, angle) * (1.0 - smoothstep(0.55, 0.85, angle));
    vec3  col = vec3(0.46, 0.38, 0.35) * cone * rays * exp(-dist * 1.35);

    vec2 floorD = (p - vec2(0.42, 0.90)) / vec2(0.75, 0.13);
    col += vec3(0.10, 0.14, 0.17) * exp(-dot(floorD, floorD));
    col += vec3(0.022, 0.028, 0.055);
    col = mix(col, uTint.rgb * max(col.r, max(col.g, col.b)), uTint.a) * uLight;
    col += (Hash(gl_FragCoord.xy + fract(uTime) * 91.0) - 0.5) / 255.0;  // Against banding
    finalColor = vec4(col, 1.0);
}
)GLSL";

// Under water: many rays from the surface over the whole width, they sway, cross each other and reach differently deep
const char* kWater = R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform float uTime;
uniform float uLight;
uniform vec4  uTint;                // Like above

float Hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float Noise(float x, float row)
{
    float i = floor(x), f = fract(x);
    return mix(Hash(vec2(i, row)), Hash(vec2(i + 1.0, row)), f * f * (3.0 - 2.0 * f));
}

// Rays next to each other: "x" across them, "sharp" = how narrow they are
float Rays(float x, float row, float sharp) { return pow(Noise(x, row), sharp); }

void main()
{
    vec2  p = vec2((fragTexCoord.x - 0.5) * 16.0 / 9.0, fragTexCoord.y);        // y goes down
    // The sun is high above the surface, a bit left: the rays spread only a little. The waves bend them
    vec2  d = p - vec2(-0.25, -0.9);
    float a = d.x / d.y;
    a += 0.010 * sin(p.y * 5.0 - uTime * 0.50 + a * 9.0) + 0.012 * sin(uTime * 0.23 + a * 5.0);

    // Wide soft ones, narrow ones and the finest, every layer slides its own way; they flicker like the waves above
    float wide = Rays(a * 6.0 + uTime * 0.10, 3.0, 1.8);
    float mid  = Rays(a * 15.0 - uTime * 0.16, 5.0, 2.6) * (0.55 + 0.45 * sin(uTime * 0.7 + a * 21.0));
    float fine = Rays(a * 38.0 + uTime * 0.30, 7.0, 3.0) * (0.55 + 0.45 * sin(uTime * 1.1 - a * 34.0));

    float deep = 1.1 + 1.6 * Noise(a * 8.0 - uTime * 0.07, 9.0);                // Bigger = the ray ends sooner
    float fade = exp(-p.y * deep) * (1.0 - smoothstep(0.75, 1.05, p.y));
    float light = (0.62 * wide + 0.75 * mid + 0.42 * fine) * fade;

    vec3 col = vec3(0.30, 0.44, 0.46) * light;
    col += vec3(0.030, 0.055, 0.065) * exp(-p.y * 2.2);                         // Haze under the surface
    col = mix(col, uTint.rgb * max(col.r, max(col.g, col.b)), uTint.a) * uLight;
    col += (Hash(gl_FragCoord.xy + fract(uTime) * 91.0) - 0.5) / 255.0;         // Against banding
    finalColor = vec4(col, 1.0);
}
)GLSL";

// Always the same "random" number 0..1 for a grain and a purpose
float Rnd(int i, int salt)
{
    unsigned int h = (unsigned int)i * 374761393u + (unsigned int)salt * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFFFF) / (float)0xFFFFFF;
}

// Blurred spot of light: flat inside like a real out of focus point, with a soft edge
void DrawSpot(Vector2 c, float r, Color col)
{
    static Texture2D tex = { 0 };
    if (tex.id == 0)
    {
        const int S = 128;
        Image  img = GenImageColor(S, S, Color{ 255, 255, 255, 0 });
        Color* px = (Color*)img.data;
        for (int y = 0; y < S; y++)
            for (int x = 0; x < S; x++)
            {
                float d = hypotf(x + 0.5f - S / 2.0f, y + 0.5f - S / 2.0f) / (S / 2.0f);
                px[y * S + x].a = (unsigned char)(255.0f * (1.0f - Ramp(d, 0.72f, 0.98f)) + 0.5f);
            }
        tex = LoadTextureFromImage(img);
        UnloadImage(img);
        GenTextureMipmaps(&tex);
        SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    }
    DrawTexturePro(tex, Rectangle{ 0, 0, (float)tex.width, (float)tex.height }, Rectangle{ c.x - r, c.y - r, 2.0f * r, 2.0f * r }, Vector2{ 0, 0 }, 0.0f, col);
}

// Parallax: how far the UI in front has scrolled, all together
double gShiftX = 0.0, gShiftY = 0.0;

// x moved around in the range from .. from + span
float Wrap(double x, float from, float span)
{
    const double at = fmod(x - from, span);
    return from + (float)(at < 0.0 ? at + span : at);
}

} // namespace

void MoveDust(float dx, float dy) { gShiftX += dx; gShiftY += dy; }

// One of the lights above over the whole screen, added to what is there
static void DrawLight(const char* code, Shader& shader, double time, float light, Color tint)
{
    if (shader.id == 0) shader = LoadShaderFromMemory(NULL, code);      // At the first use
    if (light <= 0.0f || shader.id == 0 || shader.id == rlGetShaderIdDefault()) return;

    const float   t = (float)time;
    const Vector4 color = ColorNormalize(tint);
    const Texture2D white = { rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    BeginBlendMode(BLEND_ADDITIVE);
    BeginShaderMode(shader);
    SetShaderValue(shader, GetShaderLocation(shader, "uTime"), &t, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, GetShaderLocation(shader, "uLight"), &light, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, GetShaderLocation(shader, "uTint"), &color, SHADER_UNIFORM_VEC4);
    DrawTexturePro(white, Rectangle{ 0, 0, 1, 1 }, Rectangle{ 0, 0, (float)SCREEN_W, (float)SCREEN_H }, Vector2{ 0, 0 }, 0.0f, WHITE);
    EndShaderMode();
    EndBlendMode();
}

void DrawLightBeam(double time, float alpha, Color tint)
{
    static Shader shader = { 0 };
    DrawLight(kBeam, shader, time, 0.72f * alpha, tint);
}

void DrawWaterLight(double time, float alpha, Color tint)
{
    static Shader shader = { 0 };
    DrawLight(kWater, shader, time, alpha, tint);
}

void DrawDust(double t, float alpha)
{
    if (alpha <= 0.0f) return;
    BeginBlendMode(BLEND_ADDITIVE);
    const int kGrains = 560, kFree = 150;                           // The first kFree ones float over the whole screen, the others make a wave
    for (int i = 0; i < kGrains; i++)
    {
        const bool  freeGrain = i < kFree;
        const float z = 2.0f * Rnd(i, 5) - 1.0f;                    // Distance from the sharp plane, -1 = close to the camera
        const float depth = 0.35f - 0.2f * z;                       // How much it follows the scrolling: the close ones more

        // Its place: free anywhere, or in the wave (low on the left, a dip in the middle, up on the right; thinner in the middle).
        // The scrolling moves the grains along the wave, the wave stays
        const float u = Wrap(-0.08 + 1.16 * Rnd(i, 7) - gShiftX * depth / SCREEN_W, -0.08f, 1.16f);
        const float g = Rnd(i, 8) + Rnd(i, 9) + Rnd(i, 10) - 1.5f;  // About -1.5 .. 1.5, mostly around 0
        const float waveY = 0.95f - 0.26f * u - 0.06f * (float)sin(u * 6.0 - 0.6 + t * 0.10);
        Vector2 c = { u * SCREEN_W, (waveY + g * (0.10f + 0.12f * fabsf(u - 0.45f))) * SCREEN_H };
        if (freeGrain) c.y = Wrap(1.1 * Rnd(i, 8) - 0.05 - gShiftY * depth / SCREEN_H, -0.05f, 1.1f) * SCREEN_H;

        // Air: slow circles of its own
        const float ph = 6.283f * Rnd(i, 14), sp = 0.5f + 0.7f * Rnd(i, 15);
        c.x += (10.0f + 14.0f * Rnd(i, 16)) * (float)sin(t * sp + ph) - 30.0f * z * (float)sin(t * 0.11 + ph);
        c.y += (8.0f + 10.0f * Rnd(i, 17)) * (float)cos(t * sp * 0.8 + ph * 1.7f);

        // The further from the sharp plane, the bigger and fainter
        const float grain = 1.3f + 1.3f * Rnd(i, 18) * Rnd(i, 18);
        const float r = grain + (freeGrain ? 2.5f : 8.5f) * z * z * (z < 0.0f ? 1.3f : 0.7f);
        // Glitter: now and then it turns to the light (only the small ones: a big circle that lights up looks like a new one)
        const float small = 1.0f - Ramp(r, 2.5f, 5.0f);
        const float tw = (float)sin(t * (1.2f + 2.4f * Rnd(i, 20)) + 6.283f * Rnd(i, 21));
        const float flash = powf(fmaxf(tw, 0.0f), 10.0f) * small;
        const float a = fminf(1.0f, 0.20f + 1.1f * powf(grain / r, 1.1f)) * (0.40f + 0.22f * tw * (0.35f + 0.65f * small) + 0.8f * flash) * 0.64f;

        const float warm = Rnd(i, 22);
        Color col = warm < 0.62f ? Color{ 255, 190, 112, 255 } : warm < 0.86f ? Color{ 255, 232, 200, 255 } : Color{ 255, 146, 96, 255 };
        col.g = (unsigned char)(col.g + (255 - col.g) * 0.6f * flash);
        col.b = (unsigned char)(col.b + (255 - col.b) * 0.5f * flash);
        DrawSpot(c, r, Fade(col, fminf(a, 1.0f) * alpha));
    }
    EndBlendMode();
}
