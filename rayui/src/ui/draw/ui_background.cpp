// Background of ui.h: color gradient and particles
#include "ui/draw/ui.h"

#include <math.h>

// Color gradient and bubbles, the simple background without the art of games.
void DrawBackground(const Theme* theme, const Particle* particles, double time)
{
    DrawBackgroundGradient(theme);
    DrawParticles(particles, time, PARTICLES_BUBBLES);
}

// Only the color gradient from the top to the bottom.
void DrawBackgroundGradient(const Theme* theme, float alpha)
{
    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, Fade(theme->top, alpha), Fade(theme->bottom, alpha));
}

// ------------------------------------------------------------------------------------
// Background particles: bubbles (float up), rain (falls fast, slanted), snow (drifts down).
// ------------------------------------------------------------------------------------
static const Vector2 kRainDir = { -0.17f, 0.985f };     // Falling a little to the left (wind)

// How many particles each style has. Never more than PARTICLE_COUNT.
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

// Turns on the parallax: the particles move a bit with the menu.
void SetParallaxEnabled(bool on) { gParallaxOn = on; }

// Tells the particles how far the menu has moved in this frame.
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

// Moves the particles by one frame, those that left the screen start again.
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

// Draws the particles: bubbles, rain or snow. Their looks are here, their movement is in UpdateParticles.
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
