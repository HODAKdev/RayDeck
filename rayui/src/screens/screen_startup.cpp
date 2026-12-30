// Startup: "RayDeck" fades in on black and out again (about 3 seconds), over everything.
// With STARTUP_SHADER 1 in config.h there is also a shader animation behind the title
// (about 8 seconds); with 0 (default) no shader is loaded or rendered at all.
// The shader animation:
// Three GLSL passes (like a Shadertoy with Buffer A, Buffer B and Image):
//   A     - 8 small glowing dots that orbit around the middle, rotated in 3D
//   B     - trails: the dots of A + the previous B, slightly spread out and fading (feedback),
//           so every dot leaves a light streak behind it
//   Image - A + B + a soft blue glow in the middle, drawn over the screen
// B is ping-pong: it reads the texture of the previous frame and writes into the other one.
// The passes are rendered in UpdateStartup (render textures cannot be used inside the
// camera of the drawing); DrawStartup only draws the result scaled to the UI.
// Then "RayDeck" fades in, everything fades out and the profile select appears.
// It cannot be skipped: keys, buttons and clicks are ignored until it ends, and the
// screen below gets no input while it runs. If a shader cannot be compiled, the intro is skipped.

#include "screens/screens.h"
#include "ui/draw/ui.h"
#include "rlgl.h"

#include <math.h>

namespace {

#if STARTUP_SHADER
const float kLength = 8.0f;     // Seconds until the fade out ends by itself
const float kTitleIn[2] = { 5.6f, 6.6f };    // The title fades in during this time
#else
const float kLength = 3.0f;     // Only the title: shorter
const float kTitleIn[2] = { 0.3f, 1.1f };
#endif
const float kOutTime = 1.0f;    // Length of the final fade out

// --- Buffer A: the orbiting dots (HDR light: a white-hot core + a colored halo) ----------
const char* kBufferA = R"GLSL(
#version 330
out vec4 finalColor;
uniform vec2  uRes;
uniform float uTime;
uniform float uSettle;      // 0 = tumbling in 3D .. 1 = a flat ring circling around the title

const float pi = 3.14159265358979323;

vec3 rX(vec3 p, float a) { float c = cos(a), s = sin(a); return vec3(p.x, c * p.y - s * p.z, s * p.y + c * p.z); }
vec3 rY(vec3 p, float a) { float c = cos(a), s = sin(a); return vec3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z); }
vec3 rZ(vec3 p, float a) { float c = cos(a), s = sin(a); return vec3(c * p.x - s * p.y, s * p.x + c * p.y, p.z); }
vec2 dirDist(float dir, float dist) { return vec2(cos(dir) * dist, sin(dir) * dist); }

vec3 animation(vec2 uv, float time)
{
    vec3 light = vec3(0.0);
    for (float k = 0.0; k < 8.0; k++)
    {
        float direction = time * k * 0.1;
        float distance = 0.2;
        vec3 position = vec3(dirDist(direction, distance), 0.0);
        position = rY(position, time * 1.1);
        position = rZ(position, time * 2.15);
        position = rX(position, time * 0.52);

        // When the title shows: the dots glide onto an even ring around it and just circle
        vec2 ring = dirDist(k / 8.0 * 2.0 * pi + time * 1.2, 0.32);
        position.xy = mix(position.xy, ring, uSettle);

        // Depth: dots in front are a bit bigger and brighter (only while tumbling)
        float near = mix(1.0 + position.z * 2.0, 1.0, uSettle);

        // Each dot has its own color, from cyan to violet
        vec3  tint = mix(vec3(0.25, 0.75, 1.0), vec3(0.62, 0.42, 1.0), k / 7.0);
        float d = length(uv - position.xy);
        float core = 1.0 - smoothstep(0.0, 0.009 * near, d);
        float halo = exp(-d * d / (0.0011 * near * near));
        light += vec3(1.0) * core * 1.6 * near + tint * halo * 0.55 * near;
    }
    return light;
}

void main()
{
    vec2 uv = gl_FragCoord.xy / uRes;
    vec2 suv = uv - 0.5; suv.x /= uRes.y / uRes.x;
    finalColor = vec4(animation(suv, uTime), 1.0);
}
)GLSL";

// --- Buffer B: trails (feedback of itself) ------------------------------------------------
// The previous frame is softly blurred and fades; red fades first, so old trails turn blue.
const char* kBufferB = R"GLSL(
#version 330
out vec4 finalColor;
uniform vec2      uRes;
uniform sampler2D uA;       // Buffer A of this frame
uniform sampler2D uPrev;    // Buffer B of the previous frame

const float pi = 3.14159265358979323;
#define L 8.0

void main()
{
    vec2 uv = gl_FragCoord.xy / uRes;
    vec3 sum = texture(uPrev, uv).rgb * 2.0;
    for (float i = 0.0; i < L; i++)
    {
        float a = (i / L) * pi * 2.0;
        sum += texture(uPrev, uv + vec2(cos(a), sin(a)) * 1.2 / uRes).rgb;
    }
    vec3 trail = sum / (L + 2.0) * vec3(0.93, 0.95, 0.972);
    finalColor = vec4(trail + texture(uA, uv).rgb * 0.45, 1.0);
}
)GLSL";

// --- Image: A + B + background ------------------------------------------------------------
const char* kImage = R"GLSL(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;     // Buffer A (the texture that is drawn)
uniform sampler2D uB;           // Buffer B
uniform vec2  uRes;
uniform float uTime;
uniform float uSettle;
uniform float uFade;            // Fade in * fade out

float Hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float Noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(Hash(i), Hash(i + vec2(1, 0)), f.x), mix(Hash(i + vec2(0, 1)), Hash(i + vec2(1, 1)), f.x), f.y);
}
float Fbm(vec2 p) { float v = 0.0, a = 0.5; for (int i = 0; i < 4; i++) { v += a * Noise(p); p *= 2.1; a *= 0.5; } return v; }

void main()
{
    vec2  uv = fragTexCoord;
    vec2  suv = uv - 0.5; suv.x /= uRes.y / uRes.x;
    float r = length(suv);
    float t = uTime;

    // Deep blue glow with a slowly moving violet haze
    vec3 col = vec3(0.025, 0.035, 0.11) * exp(-r * r * 5.0);
    col += vec3(0.05, 0.03, 0.12) * Fbm(suv * 3.0 + vec2(t * 0.03, -t * 0.02)) * exp(-r * r * 3.0);

    // Faint drifting dust
    vec2  g = (suv + vec2(t * 0.004, t * 0.002)) * 90.0;
    vec2  id = floor(g);
    float h = Hash(id);
    if (h > 0.88)
    {
        float d = length(fract(g) - 0.5 - (vec2(Hash(id + 1.3), Hash(id + 2.7)) - 0.5) * 0.6);
        col += vec3(0.5, 0.6, 1.0) * (1.0 - smoothstep(0.0, 0.08, d)) * (0.15 + 0.15 * sin(t * 2.0 + h * 50.0)) * exp(-r * r * 2.0);
    }

    // Soft halo of the ring once the dots circle around the title
    col += vec3(0.25, 0.45, 1.0) * exp(-pow((r - 0.32) / 0.035, 2.0)) * 0.06 * uSettle;

    // Light of the dots and their trails
    col += texture(texture0, uv).rgb + texture(uB, uv).rgb;

    // Filmic tone curve (bright cores turn white, nothing clips hard), vignette, dither against banding
    col = 1.0 - exp(-col * 1.4);
    col *= 1.0 - 0.55 * smoothstep(0.35, 0.95, r);
    col += (Hash(gl_FragCoord.xy + fract(t) * 91.0) - 0.5) / 255.0;

    finalColor = vec4(col * uFade, 1.0);
}
)GLSL";

Shader          gA = { 0 }, gB = { 0 }, gImage = { 0 };
int             gLocAResTime[2], gLocASettle, gLocBRes, gLocBA, gLocBPrev, gLocImgB, gLocImgRes, gLocImgFade, gLocImgTime, gLocImgSettle;
RenderTexture2D gTexA = { 0 }, gTexB[2] = { 0 };
int             gCur = 0;           // Which gTexB is the newest
int             gTexW = 0, gTexH = 0;

bool  gActive = STARTUP_SCREEN != 0;   // Runs once, at startup (off in config.h: never)
bool  gInit = false;
Texture2D gLogo = { 0 };   // 17 x 17 px pixel logo, drawn scaled up with sharp pixels (STARTUP_LOGO)
float gTime = 0.0f;     // Seconds since the start

// 0 before a, 1 after b, smooth in between
float Ramp(float t, float a, float b)
{
    float x = fminf(fmaxf((t - a) / (b - a), 0.0f), 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

// 0 outside [a, d], fades in during a..b and out during c..d
float Window(float t, float a, float b, float c, float d) { return Ramp(t, a, b) * (1.0f - Ramp(t, c, d)); }

// 0 = dots tumbling in 3D .. 1 = flat ring around the title (together with the title, 5.6 .. 6.6 s)
float Settle(void) { return Ramp(gTime, 5.0f, 6.4f); }

// Frees the textures the intro was drawn into.
void UnloadTextures(void)
{
    if (gTexW == 0) return;
    UnloadRenderTexture(gTexA);
    UnloadRenderTexture(gTexB[0]);
    UnloadRenderTexture(gTexB[1]);
    gTexW = gTexH = 0;
}

// Render texture with 16-bit float colors: in 8 bits the fading trails (x 0.95 per frame)
// would get stuck at a dim value because of rounding and never disappear
RenderTexture2D LoadFloatTexture(int w, int h)
{
    RenderTexture2D rt = { 0 };
    rt.id = rlLoadFramebuffer();
    rlEnableFramebuffer(rt.id);
    rt.texture.id = rlLoadTexture(NULL, w, h, PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, 1);
    rt.texture.width = w;
    rt.texture.height = h;
    rt.texture.format = PIXELFORMAT_UNCOMPRESSED_R16G16B16A16;
    rt.texture.mipmaps = 1;
    rlFramebufferAttach(rt.id, rt.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    if (!rlFramebufferComplete(rt.id)) TraceLog(LOG_WARNING, "STARTUP: float render texture not complete");
    rlDisableFramebuffer();
    return rt;
}

// Render textures in the real pixel size of the UI in the window (sharp at any resolution)
void EnsureTextures(void)
{
    float winW = (float)GetScreenWidth(), winH = (float)GetScreenHeight();
    float scale = fminf(winW / SCREEN_W, winH / SCREEN_H);
    int   w = (int)(SCREEN_W * scale), h = (int)(SCREEN_H * scale);
    if (w == gTexW && h == gTexH) return;

    UnloadTextures();
    gTexA = LoadFloatTexture(w, h);
    gTexB[0] = LoadFloatTexture(w, h);
    gTexB[1] = LoadFloatTexture(w, h);
    for (RenderTexture2D* rt : { &gTexA, &gTexB[0], &gTexB[1] })
    {
        SetTextureFilter(rt->texture, TEXTURE_FILTER_BILINEAR);
        BeginTextureMode(*rt);
        ClearBackground(BLACK);
        EndTextureMode();
    }
    gTexW = w;
    gTexH = h;
}

// Ends the intro and frees all it has loaded.
void Shutdown(void)
{
    gActive = false;
    if (gLogo.id != 0) { UnloadTexture(gLogo); gLogo = Texture2D{ 0 }; }
#if STARTUP_SHADER
    UnloadTextures();
    UnloadShader(gA);
    UnloadShader(gB);
    UnloadShader(gImage);
#endif
}

// Loads the logo and shaders at the first frame of the intro. What is used is chosen by STARTUP_* in config.h.
void Init(void)
{
    gInit = true;
#if STARTUP_LOGO
    if (FileExists(STARTUP_LOGO_PATH))
    {
        gLogo = LoadTexture(STARTUP_LOGO_PATH);
        SetTextureFilter(gLogo, TEXTURE_FILTER_POINT);     // Whole pixels, no blur
    }
#endif
#if !STARTUP_SHADER
    return;         // Shader switched off in config.h: nothing is loaded or rendered
#endif
    gA = LoadShaderFromMemory(NULL, kBufferA);
    gB = LoadShaderFromMemory(NULL, kBufferB);
    gImage = LoadShaderFromMemory(NULL, kImage);
    if (!IsShaderValid(gA) || !IsShaderValid(gB) || !IsShaderValid(gImage)) { Shutdown(); return; }   // No intro

    gLocAResTime[0] = GetShaderLocation(gA, "uRes");
    gLocAResTime[1] = GetShaderLocation(gA, "uTime");
    gLocASettle = GetShaderLocation(gA, "uSettle");
    gLocBRes = GetShaderLocation(gB, "uRes");
    gLocBA = GetShaderLocation(gB, "uA");
    gLocBPrev = GetShaderLocation(gB, "uPrev");
    gLocImgB = GetShaderLocation(gImage, "uB");
    gLocImgRes = GetShaderLocation(gImage, "uRes");
    gLocImgFade = GetShaderLocation(gImage, "uFade");
    gLocImgTime = GetShaderLocation(gImage, "uTime");
    gLocImgSettle = GetShaderLocation(gImage, "uSettle");
}

// Renders buffer A and buffer B for this frame (outside BeginDrawing / the camera)
void RenderBuffers(void)
{
    EnsureTextures();
    float res[2] = { (float)gTexW, (float)gTexH };

    // A: the dots
    BeginTextureMode(gTexA);
    BeginShaderMode(gA);
    SetShaderValue(gA, gLocAResTime[0], res, SHADER_UNIFORM_VEC2);
    SetShaderValue(gA, gLocAResTime[1], &gTime, SHADER_UNIFORM_FLOAT);
    float settle = Settle();
    SetShaderValue(gA, gLocASettle, &settle, SHADER_UNIFORM_FLOAT);
    DrawRectangle(0, 0, gTexW, gTexH, WHITE);
    EndShaderMode();
    EndTextureMode();

    // B: reads the previous B, writes the other one
    int prev = gCur;
    gCur = 1 - gCur;
    BeginTextureMode(gTexB[gCur]);
    BeginShaderMode(gB);
    SetShaderValue(gB, gLocBRes, res, SHADER_UNIFORM_VEC2);
    SetShaderValueTexture(gB, gLocBA, gTexA.texture);
    SetShaderValueTexture(gB, gLocBPrev, gTexB[prev].texture);
    DrawRectangle(0, 0, gTexW, gTexH, WHITE);
    EndShaderMode();
    EndTextureMode();
}

} // namespace

// Moves the intro on, true = still running. It is over after kLength seconds.
bool UpdateStartup(const Frame& f)
{
    if (!gActive) return false;
    if (!gInit) { Init(); if (!gActive) return false; }

    gTime += fminf(f.dt, 1.0f / 30.0f);     // The first frame can be long (loading): no jump

    if (gTime >= kLength) { Shutdown(); return true; }     // The frame that ends it also gets no input

#if STARTUP_SHADER
    RenderBuffers();
#endif
    return true;
}

// Draws the intro over the first screen, which appears as the intro fades out.
void DrawStartup(const Frame& f)
{
    (void)f;
    if (!gActive || !gInit) return;
    float t = gTime;

    // Overall visibility: fade out at the end
    float out = 1.0f - Ramp(t, kLength - kOutTime, kLength);
    // Opaque black base: the screen below appears only once this fades
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, out));

#if STARTUP_SHADER
    // Image pass: A + B + glow, the render texture scaled to the UI (flipped: GL textures are upside down)
    if (gTexW > 0)
    {
        float fade = Ramp(t, 0.0f, 1.0f) * out;
        float settle = Settle();
        float res[2] = { (float)gTexW, (float)gTexH };
        BeginBlendMode(BLEND_ADDITIVE);
        BeginShaderMode(gImage);
        SetShaderValue(gImage, gLocImgRes, res, SHADER_UNIFORM_VEC2);
        SetShaderValue(gImage, gLocImgFade, &fade, SHADER_UNIFORM_FLOAT);
        SetShaderValue(gImage, gLocImgTime, &t, SHADER_UNIFORM_FLOAT);
        SetShaderValue(gImage, gLocImgSettle, &settle, SHADER_UNIFORM_FLOAT);
        SetShaderValueTexture(gImage, gLocImgB, gTexB[gCur].texture);
        DrawTexturePro(gTexA.texture, Rectangle{ 0, 0, (float)gTexW, -(float)gTexH },
            Rectangle{ 0, 0, (float)SCREEN_W, (float)SCREEN_H }, Vector2{ 0, 0 }, 0.0f, WHITE);
        EndShaderMode();
        EndBlendMode();
    }
#endif

    // Name of the launcher in the middle
    float title = Window(t, kTitleIn[0], kTitleIn[1], kLength - kOutTime, kLength) * out;
    if (title > 0.0f)
    {
        const char* name = "RayDeck";
        int size = 72;
        int w = UiMeasure(name, size);
        int x = (SCREEN_W - w) / 2, y = SCREEN_H / 2 - size / 2;

        // Logo on the left of the name (6 screen px per logo pixel), both centered together
        if (gLogo.id != 0)
        {
            // The logo has a black outline (1 logo pixel on every side) that is invisible on the
            // black background: the centering uses only the visible colors
            // Pixel perfect: one logo pixel = a whole number of real screen pixels (about 6 UI px),
            // placed on whole screen pixels. Same window scaling as the camera in main.cpp.
            const float cellUi = 6.0f, gapUi = 36.0f;      // Gap between the visible logo and the text
            float winW = (float)GetScreenWidth(), winH = (float)GetScreenHeight();
            float viewScale = fminf(winW / SCREEN_W, winH / SCREEN_H);
            float offX = (winW - SCREEN_W * viewScale) / 2.0f, offY = (winH - SCREEN_H * viewScale) / 2.0f;

            int   cell = (int)fmaxf(1.0f, roundf(cellUi * viewScale));         // Screen px per logo pixel
            float visibleW = (float)((gLogo.width - 2) * cell);                 // Without the outline
            float totalW = visibleW + gapUi * viewScale + w * viewScale;
            float visLeft = roundf(offX + (SCREEN_W * viewScale - totalW) / 2.0f);
            float top = roundf(offY + (SCREEN_H * viewScale - gLogo.height * cell) / 2.0f);

            // Back to UI coordinates: the camera turns them into exactly these screen pixels
            float uiX = (visLeft - cell - offX) / viewScale, uiY = (top - offY) / viewScale;
            float uiSize = gLogo.width * cell / viewScale;
            DrawTexturePro(gLogo, Rectangle{ 0, 0, (float)gLogo.width, (float)gLogo.height },
                Rectangle{ uiX, uiY, uiSize, uiSize }, Vector2{ 0, 0 }, 0.0f, Fade(WHITE, title));

            int textX = (int)roundf((visLeft + visibleW - offX) / viewScale + gapUi);
            UiTextMiddle(name, textX, uiY + uiSize / 2.0f, size, Fade(WHITE, title * 0.95f));
        }
        else UiText(name, x, y, size, Fade(WHITE, title * 0.95f));
    }
}
