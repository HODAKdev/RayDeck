// Background art of the selected game, see library_parts.h
#include "stores/library/library_parts.h"
#include "stores/library/art_colors.h"
#include "ui/draw/ui.h"
#include "core/storage.h"

#include <algorithm>
#include <map>
#include <math.h>

namespace library {

// ------------------------------------------------------------------------------------
// Background art of the selected game (main thread data)
// ------------------------------------------------------------------------------------
enum BackdropState { BG_NONE, BG_DOWNLOADING, BG_ON_DISK, BG_DECODING, BG_READY, BG_MISSING };

struct Backdrop
{
    int           store = 0;
    std::string   id;
    BackdropState state = BG_NONE;
    Texture2D     tex = { 0 };
    float         alpha = 0.0f;         // Cross-fade: 0 = invisible, 1 = fully shown
    double        lastUsed = 0.0;
    std::vector<Color> grid;            // ComputeArtGrid, kept when the texture is unloaded
};

// Darkness over the art: everywhere, and how much more it gets from the middle to the bottom of the screen
const float ART_DIM = 0.40f, ART_DIM_BOTTOM = 0.70f;

std::map<std::string, Backdrop> gBackdrops;     // Key: "store:id"
std::string                     gBgTarget;      // Backdrop that should be shown ("" = colors)
double                          gBgTargetSince = 0.0;

// Cross-fade state (see LibraryUpdateBackdrop)
const int       BG_RT_W = 1920, BG_RT_H = 1080;    // Snapshot resolution (sharp also in fullscreen)
bool            gRTReady = false;
RenderTexture2D gSnapRT, gSpareRT, gLayerRT;
float           gSnapAlpha = 0.0f;      // Frozen previous picture
std::string     gLayerKey;              // Art fading in ("" = colors only)
bool            gLayerDrawn = false;    // gLayerRT holds the art of gLayerKey
float           gLayerAlpha = 0.0f;
float           gLightShow = 1.0f;      // Light beam / rays under water: they go away as the art comes

// Camera that maps the virtual 1280x720 screen onto a snapshot texture
Camera2D RtCamera()
{
    Camera2D cam = { 0 };
    cam.zoom = (float)BG_RT_W / SCREEN_W;
    return cam;
}

// Draws a finished picture over the whole screen. They are stored upside down, so it is turned here.
void DrawRenderTexture(const RenderTexture2D& rt, float alpha)
{
    if (alpha <= 0.0f) return;
    // Render textures are stored upside down: negative source height flips them
    DrawTexturePro(rt.texture, Rectangle{ 0, 0, (float)rt.texture.width, -(float)rt.texture.height },
        Rectangle{ 0, 0, (float)SCREEN_W, (float)SCREEN_H }, Vector2{ 0, 0 }, 0.0f, Fade(WHITE, alpha));
}

// Sets the alpha of the whole render texture back to fully opaque. Drawing semi-transparent
// things into it (the dark overlay, a half-faded image) lowers its alpha channel, and then the
// texture itself would be see-through when drawn - the old picture would shine through it
// and disappear with a jump at the end of the fade. Additive black changes no color, only alpha.
void SealAlpha()
{
    BeginBlendMode(BLEND_ADDITIVE);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, BLACK);
    EndBlendMode();
}

// How much the art hides the color gradient (0..1)
float ArtCover()
{
    if (!gRTReady) return 0.0f;
    return 1.0f - (1.0f - gSnapAlpha) * (1.0f - (gLayerDrawn ? gLayerAlpha : 0.0f));
}

// The colors under the art, or black (Settings > Appearance > Black background)
void DrawColors(const App& app, float alpha = 1.0f)
{
    if (app.settings.blackBack) DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, alpha));
    else                        DrawBackgroundGradient(&app.background, alpha);
}

// How much of the light is seen, unless it is wanted over the art too
float LightOverArt(const App& app) { return app.settings.lightOverArt ? 1.0f : gLightShow; }

// The light over them. The color of the theme is made as bright as it can be
void DrawBackLight(const App& app, int effect, double time, float alpha = 1.0f)
{
    Color tint = BLANK;
    alpha *= GetEffectStrength(app.settings) / 100.0f;
    if (alpha <= 0.0f) return;
    if (app.settings.lightColor == LIGHT_WHITE) tint = WHITE;
    else if (app.settings.lightColor == LIGHT_THEME || app.settings.blackBack)
    {
        const Color c = app.background.top;
        const float most = fmaxf(fmaxf(c.r, c.g), fmaxf(c.b, 1.0f));
        tint = Color{ (unsigned char)(c.r * 255.0f / most), (unsigned char)(c.g * 255.0f / most), (unsigned char)(c.b * 255.0f / most), 255 };
    }
    if (effect == BACK_BEAM)  DrawLightBeam(time, alpha, tint);
    if (effect == BACK_WATER) DrawWaterLight(time, alpha, tint);
}

// The art part of the background (drawn over the color gradient)
void DrawArtLayers(float alpha = 1.0f)
{
    if (!gRTReady) return;
    DrawRenderTexture(gSnapRT, gSnapAlpha * alpha);
    if (gLayerDrawn) DrawRenderTexture(gLayerRT, gLayerAlpha * alpha);
}

// The file of a background is there (or not available)
void BackdropDownloaded(const Event& e)
{
    auto it = gBackdrops.find(BgKey(e.store, e.gameId));
    if (it == gBackdrops.end() || it->second.state != BG_DOWNLOADING) return;
    // Downloaded (or not available); the update decodes it if it is still wanted
    it->second.state = PathExists(BgPath(e.store, e.gameId)) ? BG_ON_DISK
                     : BG_MISSING;      // Not available, or offline (tried again after a restart)
}

// Its pixels are ready: to the GPU
void BackdropDecoded(Event& e)
{
    auto it = gBackdrops.find(BgKey(e.store, e.gameId));
    if (it == gBackdrops.end() || it->second.state != BG_DECODING) return;

    Backdrop& b = it->second;
    if (e.width > 0)
    {
        Image img = { e.rgba.data(), e.width, e.height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        b.tex = LoadTextureFromImage(img);
        GenTextureMipmaps(&b.tex);                                  // Smooth in small windows
        SetTextureFilter(b.tex, TEXTURE_FILTER_TRILINEAR);
        b.state = BG_READY;
        b.alpha = 0.0f;
        b.grid = std::move(e.artGrid);
    }
    else b.state = BG_MISSING;
}

// Frees all the background pictures.
void UnloadBackdrops()
{
    for (auto& kv : gBackdrops)
        if (kv.second.state == BG_READY) UnloadTexture(kv.second.tex);
    gBackdrops.clear();

    if (gRTReady)
    {
        UnloadRenderTexture(gSnapRT);
        UnloadRenderTexture(gSpareRT);
        UnloadRenderTexture(gLayerRT);
        gRTReady = false;
    }
}

} // namespace library

using namespace library;

// Chooses the art of the selected game, loads it and slowly fades from the old one to it. Every frame.
void LibraryUpdateBackdrop(App& app, const Frame& f)
{
    // Which game's art should be shown: the selected one in the menu / details,
    // nothing on the other screens or when the plain colors are chosen in the settings
    std::string target;
    int         gi = -1;
    // Not on the power menu either: there only the colors stay behind the panel
    if (!app.settings.plainBackground && !app.powerOpen)
    {
        if (app.screen == SCREEN_MENU && f.visibleCount > 0) gi = f.visible[app.selected];
        else if (app.screen == SCREEN_DETAILS)               gi = app.currentGame;
    }
    if (gi >= 0 && gi < (int)app.games.size() && app.games[gi].store >= 0)
        target = BgKey(app.games[gi].store, app.games[gi].storeId);

    if (target != gBgTarget) { gBgTarget = target; gBgTargetSince = f.time; }

    // Starts loading the art of a game: from the cache, or downloads it first.
    // "now" = it is on screen right now, so it goes before everything else.
    auto request = [&](const Game& g, bool now) -> Backdrop&
    {
        Backdrop& b = gBackdrops[BgKey(g.store, g.storeId)];
        if (b.id.empty()) { b.store = g.store; b.id = g.storeId; }
        b.lastUsed = f.time;

        if (b.state == BG_NONE)
        {
            if (PathExists(BgPath(b.store, b.id)))             b.state = BG_ON_DISK;
            else if (PathExists(BgMissingPath(b.store, b.id))) b.state = BG_MISSING;
            else
            {
                b.state = BG_DOWNLOADING;
                {
                    std::lock_guard<std::mutex> lock(gBgMutex);
                    if (now) gBgJobs.push_back(std::make_pair(b.store, b.id));      // Taken first (LIFO)
                    else     gBgJobs.push_front(std::make_pair(b.store, b.id));
                }
                gBgCv.notify_one();
            }
        }
        if (b.state == BG_ON_DISK)
        {
            b.state = BG_DECODING;
            {
                std::lock_guard<std::mutex> lock(gDecodeMutex);
                DecodeJob job{ 0, -1, BgPath(b.store, b.id) };
                job.background = true;
                job.store = b.store;
                job.gameId = b.id;
                if (now) gDecodeJobs.push_front(job);
                else     gDecodeJobs.push_back(job);
            }
            gDecodeCv.notify_all();             // The cover threads wait on it too
        }
        return b;
    };

    Backdrop* active = nullptr;
    if (!target.empty())
    {
        // The selected game: right away when cached, otherwise after the selection stays
        // on it for a moment (fast scrolling does not download every game on the way)
        Backdrop& b = gBackdrops[target];
        bool cached = b.state != BG_NONE || PathExists(BgPath(app.games[gi].store, app.games[gi].storeId));
        if (cached || (f.time - gBgTargetSince) >= 0.15)
        {
            request(app.games[gi], true);

            // Prepare the neighbours in the menu too, so the next step is instant
            if (app.screen == SCREEN_MENU)
            {
                for (int d = 1; d <= BG_PRELOAD_RANGE; d++)
                    for (int side = -1; side <= 1; side += 2)
                    {
                        int v = app.selected + d * side;
                        if (v < 0 || v >= f.visibleCount) continue;
                        const Game& n = app.games[f.visible[v]];
                        if (n.store >= 0) request(n, false);
                    }
            }
        }
        if (b.state == BG_READY) active = &b;
    }

    // ----- Cross-fade ------------------------------------------------------------
    // What is on screen is: color gradient, then a frozen snapshot of the previous
    // background, then the new game's art fading in over it. When the selection changes
    // (even in the middle of a fade), the current picture is frozen into the snapshot
    // first, so a new fade always starts from exactly what is visible - no jumps.
    if (!gRTReady)
    {
        gSnapRT = LoadRenderTexture(BG_RT_W, BG_RT_H);
        gSpareRT = LoadRenderTexture(BG_RT_W, BG_RT_H);
        gLayerRT = LoadRenderTexture(BG_RT_W, BG_RT_H);
        SetTextureFilter(gSnapRT.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureFilter(gSpareRT.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureFilter(gLayerRT.texture, TEXTURE_FILTER_BILINEAR);
        gRTReady = true;
    }

    const bool atOnce = ScreenIsBlack(app);         // No fade behind a screen that just opened
    if (target != gLayerKey)
    {
        if (atOnce) gSnapAlpha = 0.0f;
        else if (gSnapAlpha > 0.0f || gLayerAlpha > 0.0f)
        {
            BeginTextureMode(gSpareRT);
            ClearBackground(BLACK);
            BeginMode2D(RtCamera());
            DrawColors(app);
            DrawArtLayers();
            SealAlpha();
            EndMode2D();
            EndTextureMode();
            std::swap(gSnapRT, gSpareRT);
            gSnapAlpha = 1.0f;
        }
        gLayerKey = target;
        gLayerDrawn = false;
        gLayerAlpha = 0.0f;
    }

    // The new art is ready: draw it (darkened) once into its own texture
    if (active != nullptr && !gLayerDrawn)
    {
        BeginTextureMode(gLayerRT);
        ClearBackground(BLACK);
        BeginMode2D(RtCamera());
        DrawTexturePro(active->tex, Rectangle{ 0, 0, (float)active->tex.width, (float)active->tex.height },
            Rectangle{ 0, 0, (float)SCREEN_W, (float)SCREEN_H }, Vector2{ 0, 0 }, 0.0f, WHITE);

        // Darken the art so the tiles and texts stay readable (more at the top and bottom bars)
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, ART_DIM));
        DrawRectangleGradientV(0, 0, SCREEN_W, 160, Fade(BLACK, 0.45f), Fade(BLACK, 0.0f));
        DrawRectangleGradientV(0, SCREEN_H / 2, SCREEN_W, SCREEN_H / 2, Fade(BLACK, 0.0f), Fade(BLACK, ART_DIM_BOTTOM));
        SealAlpha();
        EndMode2D();
        EndTextureMode();
        gLayerDrawn = true;
    }

    float t = atOnce ? 1.0f : 1.0f - expf(-f.dt * 7.0f);
    if (gLayerDrawn)
    {
        gLayerAlpha += (1.0f - gLayerAlpha) * t;
        if (gLayerAlpha > 0.995f) { gLayerAlpha = 1.0f; gSnapAlpha = 0.0f; }   // Snapshot fully covered
    }
    else if (target.empty())
    {
        gSnapAlpha += (0.0f - gSnapAlpha) * t;      // Back to the plain colors
        if (gSnapAlpha < 0.005f) gSnapAlpha = 0.0f;
    }
    // else: the new art is still loading, the snapshot stays

    // The light is not in the snapshot, so it follows on its own: never faster than in 0.2 s, or it would jump when a fade is cut
    const float light = 1.0f - ArtCover(), most = atOnce ? 1.0f : f.dt * 5.0f;
    gLightShow += fmaxf(-most, fminf(most, light - gLightShow));

    // Keep the shown image, its preloaded neighbours and a few recent ones on the GPU, free the rest
    std::vector<std::pair<double, Backdrop*>> ready;
    for (auto& kv : gBackdrops)
        if (kv.second.state == BG_READY && &kv.second != active)
            ready.push_back(std::make_pair(kv.second.lastUsed, &kv.second));
    std::sort(ready.begin(), ready.end(), [](const std::pair<double, Backdrop*>& a, const std::pair<double, Backdrop*>& b) { return a.first > b.first; });
    for (size_t i = BG_PRELOAD_RANGE * 2 + 3; i < ready.size(); i++)
    {
        UnloadTexture(ready[i].second->tex);
        ready[i].second->tex = Texture2D{ 0 };
        ready[i].second->state = BG_ON_DISK;
    }
}

// Would the color "ink" be hard to see on the art of this game?
bool LibraryColorBlends(const App& app, const Game& g, Color ink, bool before)
{
    if (app.settings.plainBackground || g.store < 0) return false;      // Only the dark gradient
    auto it = gBackdrops.find(BgKey(g.store, g.storeId));
    if (it == gBackdrops.end()) return before;
    const Backdrop& b = it->second;
    if (b.state == BG_MISSING) return false;
    if (b.grid.empty()) return before;                                  // Still loading

    // Behind the title and description: how strong the hue of the text is in the art, and how light the art is
    const int top = app.settings.hideInfoCards ? 480 : 360;             // They sit lower without the info cards
    const Vector3 text = ToLab(ink);
    const float   chroma = fmaxf(sqrtf(text.y * text.y + text.z * text.z), 1.0f);
    float sum = 0.0f;
    int   count = 0;
    for (int cy = top / ART_GRID; cy < (top + 160) / ART_GRID; cy++)
    {
        float down = fmaxf(0.0f, ((cy + 0.5f) * ART_GRID - SCREEN_H / 2.0f) / (SCREEN_H / 2.0f));
        float light = (1.0f - ART_DIM) * (1.0f - ART_DIM_BOTTOM * down);
        for (int cx = 40 / ART_GRID; cx < 960 / ART_GRID; cx++)
        {
            Vector3 art = ToLab(b.grid[cy * ART_GRID_W + cx], light);
            sum += fmaxf(0.0f, (art.y * text.y + art.z * text.z) / chroma) + 0.25f * art.x;
            count++;
        }
    }
    return sum / count >= TEXT_BLEND_LIMIT;
}

// Background of every screen: colors, light or ribbons, art of the game and particles.
void DrawGameBackground(const App& app, const Frame& f)
{
    if (app.settings.backEffect != BACK_RIBBONS) ResetRibbons();
    // The ribbons cover everything: not where the art of the game is (main menu, details), only if it is off
    const bool art = !app.settings.plainBackground && (app.screen == SCREEN_MENU || app.screen == SCREEN_DETAILS);
    if (app.settings.backEffect == BACK_RIBBONS && !art) DrawRibbons(1.0f, GetEffectStrength(app.settings) / 100.0f);
    else
    {
        DrawColors(app);
        DrawArtLayers();
        DrawBackLight(app, app.settings.backEffect, f.time, LightOverArt(app));
    }
    DrawParticles(app.particles, f.time, app.settings.particleStyle);
}

// The background again over what is drawn already, to hide the screen behind a menu. alpha 1 = nothing of it is
// seen.
void DrawGameBackgroundOver(const App& app, const Frame& f, float alpha)
{
    if (alpha <= 0.0f) return;
    if (app.settings.backEffect == BACK_RIBBONS) DrawRibbons(alpha, GetEffectStrength(app.settings) / 100.0f);
    else
    {
        // The colors lie under the art: only as much of them as shows through it, or they would flash during the fade
        float cover = ArtCover();
        DrawColors(app, alpha >= 1.0f ? 1.0f : alpha * (1.0f - cover) / (1.0f - alpha * cover));
        DrawArtLayers(alpha);
        DrawBackLight(app, app.settings.backEffect, f.time, alpha * LightOverArt(app));
    }
    DrawParticles(app.particles, f.time, app.settings.particleStyle, alpha);
}

// Light of the screen saver, when the particles are off.
void DrawScreenSaverLight(const App& app, const Frame& f, float alpha)
{
    if (app.settings.backEffect == BACK_RIBBONS) DrawRibbons(alpha, GetEffectStrength(app.settings) / 100.0f);
    else                                         DrawBackLight(app, BACK_WATER, f.time, alpha);
}
