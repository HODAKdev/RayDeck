// The beam of light and the light under water: effects behind the screens (Settings > Appearance > Background effect).
#include "ui/draw/ui.h"
#include "rlgl.h"

namespace {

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

} // namespace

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

// One wide beam of light from the corner over the background.
void DrawLightBeam(double time, float alpha, Color tint)
{
    static Shader shader = { 0 };
    DrawLight(kBeam, shader, time, 0.72f * alpha, tint);
}

// Many moving rays from above, like under water.
void DrawWaterLight(double time, float alpha, Color tint)
{
    static Shader shader = { 0 };
    DrawLight(kWater, shader, time, alpha, tint);
}
