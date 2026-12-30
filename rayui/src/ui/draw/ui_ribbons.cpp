// Ribbons of colored light on a dark background, a GLSL shader (Settings > Appearance > Background effect).
// The first 12 seconds are an intro: a star draws a thread of light, which opens into the ribbons.
#include "ui/draw/ui.h"
#include "rlgl.h"

#include <math.h>

static const char* const kRibbons = R"GLSL(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
out vec4 finalColor;
uniform float uTime;                // Seconds since the start of the intro
uniform vec2  uSize;                // Of the picture in real pixels

const float SEED  = 16.799741;
const float TAU   = 6.283185307;
const float HOME  = 12.0;           // The intro ends here, after it only the ribbons flow
const int   BANDS = 10;             // Samples of the spectrum in a ribbon (7 = faster, more grain)
const float FLOW  = 0.38;           // Angle of the lanes
const float LANE  = 1.15;           // Distance between the lanes

float now, front, part, prism, kick;

// The spectrum is the same for all ribbons: calculated once per pixel
vec3 bandTone[BANDS];
vec3 bandLamp[BANDS];               // x, warm base, cold lamp
vec3 bandWhite;

mat2 rot(float a) { float s = sin(a), c = cos(a); return mat2(c, s, -s, c); }
float h1(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
vec2 h2(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * vec3(.1031, .1030, .0973)); q += dot(q, q.yzx + 33.33);
    return fract((q.xx + q.yz) * q.zy);
}
float vn(vec2 p)
{
    vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f);
    return mix(mix(h1(i), h1(i + vec2(1, 0)), f.x), mix(h1(i + vec2(0, 1)), h1(i + vec2(1)), f.x), f.y);
}
float grain(vec2 p, float frame)
{
    uvec2 q = uvec2(p);
    uint k = q.x * 0x9E3779B1u + q.y * 0x85EBCA77u + uint(frame) * 0xC2B2AE3Du;
    k = (k ^ (k >> 16u)) * 0x7FEB352Du;
    k = (k ^ (k >> 15u)) * 0x846CA68Bu;
    return float(k ^ (k >> 16u)) * 2.328306437e-10;
}
float bell(float x) { return exp(-x * x); }

vec3 spectrum(float x)
{
    return vec3(bell((x - .80) / .21) + .28 * bell((x - .05) / .09), bell((x - .53) / .17), bell((x - .25) / .16));
}
void prepareBands(float jitter)
{
    bandWhite = vec3(0);
    for (int i = 0; i < BANDS; i++)
    {
        float x = (float(i) + jitter) / float(BANDS);
        bandTone[i] = spectrum(x);
        bandLamp[i] = vec3(x, .2 * bell((x - .08) / .14), 1.15 * bell((x - .15) / .2));
        bandWhite += bandTone[i];
    }
}

float unfold(float T) { return smoothstep(1.5, 4., T); }
vec2 beat(float T)
{
    float tau = clamp(T - 4., 0., 52.), s = tau / 52.;
    float phase = 1.2 * tau + 27.73 * s * s * s;
    return vec2(phase, fract(phase) / (1.2 + 1.6 * s * s));
}

float curve(float x, float t, float k)
{
    return .20 * sin(1.25 * x + .29 * t + k * 2.1 + SEED) + .09 * sin(2.7 * x - .21 * t + k * 4.3 + 1.6 * sin(.8 * x + .13 * t + k));
}
float torsion(float x, float t, float k, float bend)
{
    return 1. + .45 * sin(1.7 * x + .19 * t + k * 3.3 + 1.3 * SEED + 2.2 * bend);
}
vec3 sheet(vec2 l, float t, float k)
{
    float bend = curve(l.x, t, k), twist = torsion(l.x, t, k, bend);
    float n = vn(vec2(1.4 * l.x + 7. * k + .06 * t, 1.2 * l.y - .05 * t + SEED)) - .5;
    return vec3((l.y - bend) * twist + .10 * n, twist, l.x);
}

vec3 ribbon(vec2 l, vec2 off, float t, float rate, float id, float shift, float width, float warm, float cool, float gain)
{
    if (id > 0.) gain *= part;
    if (gain <= 0.) return vec3(0);
    float k = id * part + shift;
    vec3 s = sheet(l - off * part, t * mix(1., rate, part), k);
    float f = s.x, along = s.z;
    float seen = smoothstep(0., .3, front - along);
    float open = unfold(now - .4 * (clamp(along, -1.2, 1.2) + 1.2));
    width = mix(.006, width, open);
    float slope = 1.1 * s.y;
    float spread = width * (.45 + 1.2 * vn(vec2(2. * along + 3. * k, .11 * t + k))) * open * (1. + 1.4 * prism);
    float u = f / width;
    float across = clamp(u, -1.6, 1.6);
    float hue = max(.68, warm + .16 * (vn(vec2(1.3 * along - .08 * t, 5. * k)) - .5) - .065 * across);
    float cold = clamp(cool + smoothstep(1.22, 1.44, s.y), 0., 1.);
    float sheen = .64 + .36 * sin(3.1 * along - .5 * t + id + .8 * across);
    vec3 col = vec3(0);

    // Far from the ribbon its spectrum cannot be seen: the loop is skipped
    if (abs(f) < .5 * spread + width * (f < 0. ? 3.2 : 4.5))
    {
        float fringe = .07 + .3 * smoothstep(.45, 1.3, abs(across));
        float tint = smoothstep(0., .45, open);
        float focus = mix(3., mix(1.8, 4., vn(vec2(.9 * along + k, .07 * t))), open);
        for (int i = 0; i < BANDS; i++)
        {
            vec3 b = bandLamp[i];
            float v = (f + (b.x - .5) * spread) / width;
            v *= v < 0. ? 1. : .72;
            float lamp = mix(bell((b.x - hue) / .21) + b.y, b.z, cold);
            col += bandTone[i] * (exp(-pow(abs(v), focus)) * mix(1., fringe + lamp, tint));
        }
        col *= 1.7 * sheen * (.5 + 1.15 / (.55 + slope)) * (1. + 2.4 * open * (1. - open)) / bandWhite;
        col += vec3(.86, .74, 1.) * .55 * open * bell(2.2 * u) * pow(max(0., 1.3 - slope), 2.) * sheen;
        float crease = u - .42 * sin(2.3 * along + .4 * t + 2. * id);
        float lit = smoothstep(.35, .8, vn(vec2(1.7 * along + .1 * t, 9. * id)));
        col += vec3(1., .86, .96) * .24 * open * bell(crease / .13) * bell(.8 * u) * lit * sheen;
    }
    col += mix(spectrum(hue), spectrum(.15), cold) * .04 * open * exp(-.9 * abs(u));
    col *= gain * seen;

    // The thread of light and the star are only in the intro
    if (id == 0. && shift == 0. && open < 1.)
    {
        float d = abs(f) / s.y;
        col += vec3(.62, .70, 1.) * .10 * (1. - open) * seen * exp(-d / .03);
        float a = (front + 1.2) / 2.4;
        vec2 q = vec2(along - front, d);
        float star = 2.2 * bell(length(q) / .02) + .5 * exp(-abs(q.x) / .11) * bell(q.y / .004) + .35 * exp(-q.y / .07) * bell(q.x / .004);
        col += vec3(.92, .88, 1.) * star * clamp(12. * a * (1. - a), 0., 1.) * (.8 + .2 * sin(31. * uTime));
    }
    return col;
}

vec3 field(vec2 g, float t, float jitter)
{
    vec2 L = rot(FLOW) * g;
    float lane = floor(L.y / LANE + .5);
    float show = lane == 0. ? 1. : smoothstep(9., 12., now);
    vec2 l = vec2(L.x, L.y - lane * LANE);
    show *= 1. - smoothstep(.5 * LANE - .3, .5 * LANE, abs(l.y));
    if (show <= 0.) return vec3(0);
    prepareBands(jitter);
    float shift = 2.37 * lane;
    float cooler = lane == 0. ? 0. : smoothstep(.7, .8, h1(vec2(lane, 3.)));
    vec3 light = ribbon(l, vec2(.00, .05), t, .7, 3., shift, .42, .72, mix(.4, 1., cooler), .03);
    light += ribbon(l, vec2(.06, -.25), t, 1., 2., shift, .06, .74, cooler, .55);
    light += ribbon(l, vec2(-.05, .23), t, 1.2, 1., shift, .045, .80, .85, .75);
    light += ribbon(l, vec2(0), t, 1., 0., shift, .10, .84, cooler, 1.);
    return light * show;
}

vec3 dust(vec2 p, float t, float light)
{
    vec3 acc = vec3(0);
    float px = 1. / min(uSize.x, uSize.y);
    vec2 r0 = rot(FLOW) * p;
    for (int l = 0; l < 3; l++)
    {
        float fl = float(l), scale = 90. + 60. * fl;
        vec2 q = r0 * scale + vec2(t * (.5 + .4 * fl), 17. * fl + SEED);
        vec2 id = floor(q);
        float pick = h1(1.7 * id + 13. * fl);
        if (pick < .84) continue;
        vec2 rnd = h2(id + 91. * fl);
        vec2 d = fract(q) - .5 - .7 * (rnd - .5);
        d.x /= mix(1., 4.5, pow(h1(id + 5.3), 7.));
        float r = max(.05 + .07 * h1(id + 9.1), .75 * scale * px);
        float blink = .6 + .4 * sin(t * (1. + 3. * rnd.x) + TAU * rnd.y);
        vec3 tint = mix(vec3(1), spectrum(h1(id + 2.2)), .7);
        acc += tint * bell(length(d) / r) * blink * (pick - .84) * 6.;
    }
    return acc * (.2 + 1.3 * light);
}

void main()
{
    vec2 pixel = vec2(fragTexCoord.x, 1. - fragTexCoord.y) * uSize;     // y goes up
    vec2 p = (pixel - .5 * uSize) / min(uSize.x, uSize.y);
    float T = min(uTime, HOME);
    now = T;
    front = mix(-1.2, 1.2, smoothstep(.2, 1.8, T)) + 1e3 * smoothstep(1.7, 2., T);
    part = smoothstep(3.5, 8., T);
    prism = smoothstep(6., 12., T);
    kick = step(4., T) * exp(-5. * beat(T).y);

    float t = .66 * uTime + 11. + SEED;
    float frame = floor(uTime * 24.);
    float jitter = grain(pixel, frame + 7.);

    vec3 light = field(p, t, jitter) * (1. + .12 * kick);
    vec3 col = vec3(.012, .009, .016);
    col += vec3(.036, .012, .015) * smoothstep(-.3, .95, dot(p, vec2(.86, .5)));
    col += vec3(.008, .006, .020) * vn(1.6 * p + vec2(.04 * t, SEED));
    col += light + dust(p, t, dot(light, vec3(.3, .5, .2)));
    col *= smoothstep(0., .5, T);

    col = 1. - exp(-1.45 * col);
    col = max(mix(vec3(dot(col, vec3(.3, .5, .2))), col, 1.3), 0.);
    col *= 1. - .42 * dot(p, p);
    col += (grain(pixel, frame) - .5) * (.02 + .05 * dot(col, vec3(.333)));
    finalColor = vec4(max(col, 0.) * fragColor.r, fragColor.a);
}
)GLSL";

static double gStart = -1.0;        // GetTime() of the start, < 0 = not shown

// The next time the ribbons start from their intro.
void ResetRibbons() { gStart = -1.0; }

// Draws the ribbons of light over the whole screen. The picture itself is made by the shader above.
void DrawRibbons(float alpha, float strength)
{
    static Shader shader = LoadShaderFromMemory(NULL, kRibbons);
    static int    locTime = GetShaderLocation(shader, "uTime"), locSize = GetShaderLocation(shader, "uSize");
    if (shader.id == 0 || shader.id == rlGetShaderIdDefault())      // It did not compile
    {
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, alpha));
        return;
    }
    if (gStart < 0.0) gStart = GetTime();
    const float   time = (float)(GetTime() - gStart);
    const float   scale = fminf((float)GetRenderWidth() / SCREEN_W, (float)GetRenderHeight() / SCREEN_H);
    const Vector2 size = { roundf(SCREEN_W * scale), roundf(SCREEN_H * scale) };
    const Texture2D white = { rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    BeginShaderMode(shader);
    SetShaderValue(shader, locTime, &time, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, locSize, &size, SHADER_UNIFORM_VEC2);
    DrawTexturePro(white, Rectangle{ 0, 0, 1, 1 }, Rectangle{ 0, 0, (float)SCREEN_W, (float)SCREEN_H }, Vector2{ 0, 0 }, 0.0f, Fade(ColorLerp(BLACK, WHITE, strength), alpha));
    EndShaderMode();
}
