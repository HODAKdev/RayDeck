// Blurred screen behind the see-through rows, menus and notifications (Settings > Appearance > Blur)
#include "core/config.h"
#include "ui/draw/ui.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>

namespace {

// The blur is always computed in this small size, so it costs the same in every resolution
const int kSmallW = 320, kSmallH = 180;

// 4 x 4 samples over the pixels that become one, so thin bright things do not flicker when they move
const char* const kShrink = R"(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 stepUv;
out vec4 finalColor;
void main()
{
    vec3 sum = vec3(0.0);
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) sum += texture(texture0, fragTexCoord + (vec2(x, y) - 1.5) / 4.0 * stepUv).rgb;
    finalColor = vec4(sum / 16.0, 1.0);
}
)";

// One direction of a Gaussian blur
const char* const kSpread = R"(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 stepUv;
uniform float sigma;
out vec4 finalColor;
void main()
{
    vec3  sum = vec3(0.0);
    float weights = 0.0;
    int   count = int(ceil(sigma * 2.5));
    for (int i = -count; i <= count; i++)
    {
        float w = exp(-float(i * i) / (2.0 * sigma * sigma));
        sum += texture(texture0, fragTexCoord + float(i) * stepUv).rgb * w;
        weights += w;
    }
    finalColor = vec4(sum / weights, 1.0);
}
)";

RenderTexture2D gScreen = {}, gHalf = {}, gSide = {}, gBlur = {};
bool  gReady = false;                       // There is a picture of this frame
float gScale = 1.0f, gOffX = 0.0f, gOffY = 0.0f;        // UI px to pixels of the window

// Makes a texture that can be drawn into, smooth when it is stretched.
RenderTexture2D Target(int w, int h)
{
    RenderTexture2D t = LoadRenderTexture(w, h);
    SetTextureFilter(t.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(t.texture, TEXTURE_WRAP_CLAMP);
    return t;
}

// Draws one texture into another through a shader.
void Pass(const Texture2D& from, const RenderTexture2D& to, Shader shader)
{
    BeginTextureMode(to);
    BeginShaderMode(shader);
    DrawTexturePro(from, Rectangle{ 0, 0, (float)from.width, (float)from.height },
        Rectangle{ 0, 0, (float)to.texture.width, (float)to.texture.height }, Vector2{ 0, 0 }, 0.0f, WHITE);
    EndShaderMode();
    EndTextureMode();
}

} // namespace

// Takes what is drawn so far and blurs it for DrawBlur. Call it once, right before the boxes that use it;
// "size" 0 = off.
void BlurScreen(float size)
{
    gReady = false;
    const int w = GetRenderWidth(), h = GetRenderHeight();
    if (size <= 0.0f || w <= 0 || h <= 0) return;

    static Shader shrink = LoadShaderFromMemory(NULL, kShrink), spread = LoadShaderFromMemory(NULL, kSpread);
    static const int shrinkStep = GetShaderLocation(shrink, "stepUv"), spreadStep = GetShaderLocation(spread, "stepUv"),
        spreadSigma = GetShaderLocation(spread, "sigma");
    if (gBlur.id == 0)
    {
        gHalf = Target(2 * kSmallW, 2 * kSmallH);
        gSide = Target(kSmallW, kSmallH);
        gBlur = Target(kSmallW, kSmallH);
    }
    if (gScreen.texture.width != w || gScreen.texture.height != h)      // First time, or another resolution
    {
        if (gScreen.id != 0) UnloadRenderTexture(gScreen);
        gScreen = Target(w, h);
    }
    if (gScreen.id == 0 || gHalf.id == 0 || gSide.id == 0 || gBlur.id == 0) return;

    // What is drawn so far. The window has antialiasing: its picture can only be copied in the same size
    rlDrawRenderBatchActive();
    const Matrix view = rlGetMatrixModelview();         // The camera of the UI: rendering to a texture resets it
    rlBindFramebuffer(RL_READ_FRAMEBUFFER, 0);
    rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, gScreen.id);
    rlBlitFramebuffer(0, 0, w, h, 0, 0, w, h, 0x4000);  // GL_COLOR_BUFFER_BIT
    rlBindFramebuffer(RL_READ_FRAMEBUFFER, 0);
    rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, 0);

    // Every pass turns the picture upside down, as the copy already is: after three it is the right way up
    const Vector2 whole = { 1.0f / gHalf.texture.width, 1.0f / gHalf.texture.height };
    const Vector2 across = { 1.0f / kSmallW, 0.0f }, down = { 0.0f, 1.0f / kSmallH };
    const float   sigma = size * kSmallW / SCREEN_W;
    SetShaderValue(shrink, shrinkStep, &whole, SHADER_UNIFORM_VEC2);
    Pass(gScreen.texture, gHalf, shrink);
    SetShaderValue(spread, spreadSigma, &sigma, SHADER_UNIFORM_FLOAT);
    SetShaderValue(spread, spreadStep, &across, SHADER_UNIFORM_VEC2);
    Pass(gHalf.texture, gSide, spread);
    SetShaderValue(spread, spreadStep, &down, SHADER_UNIFORM_VEC2);
    Pass(gSide.texture, gBlur, spread);

    rlLoadIdentity();
    rlMultMatrixf(MatrixToFloat(view));
    gScale = view.m0;
    gOffX = view.m12;
    gOffY = view.m13;
    gReady = true;
}

// Puts the blurred screen under a see-through box. The box itself has to be drawn after it.
void DrawBlur(Rectangle r, float radius, float alpha)
{
    if (!gReady || alpha <= 0.0f) return;
    const float x = (float)kSmallW / gScreen.texture.width, y = (float)kSmallH / gScreen.texture.height;
    const Rectangle src = { (r.x * gScale + gOffX) * x, (r.y * gScale + gOffY) * y, r.width * gScale * x, r.height * gScale * y };
    DrawSoftRoundedImage(gBlur.texture, src, r, radius, Fade(WHITE, alpha), Fade(WHITE, alpha));
}
