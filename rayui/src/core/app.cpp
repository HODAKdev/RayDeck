#include "core/app.h"
#include "stores/library/library.h"
#include "audio/sound.h"
#include "core/storage.h"
#include "screens/screens.h"
#include "ui/widgets/toast.h"
#include "ui/draw/menu_icons.h"
#include "ui/draw/ui.h"
#include "ui/widgets/small_keyboard.h"
#include "ui/language.h"
#include "util/search.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// Sets everything up at the start: color themes, settings, profiles, particles and the game library. New color
// themes are added in the list "themes" here.
void AppInit(App& app)
{
    // --- Color themes (cycle with T) -------------------------------------------------
    const Theme themes[THEME_COUNT] = {
        { Color{ 10,  30,  90, 255}, Color{ 0,  0, 20, 255}, "Midnight Blue" },
        { Color{ 60,  10,  80, 255}, Color{10,  0, 25, 255}, "Purple Haze"   },
        { Color{ 10,  70,  60, 255}, Color{ 0, 15, 15, 255}, "Deep Teal"     },
        { Color{ 90,  20,  20, 255}, Color{20,  0,  0, 255}, "Crimson"       },
    };
    for (int i = 0; i < THEME_COUNT; i++) app.themes[i] = themes[i];
    app.themeCount = THEME_COUNT;
    app.themeIndex = 0;
    app.background = app.themes[0];
    app.bgTop = Vector3{ (float)themes[0].top.r, (float)themes[0].top.g, (float)themes[0].top.b };
    app.bgBottom = Vector3{ (float)themes[0].bottom.r, (float)themes[0].bottom.g, (float)themes[0].bottom.b };

    // --- Profiles (none on the first start: the screen then only offers "Add profile") ---
    app.profileCount = LoadProfiles(app.profiles);

    for (int i = 0; i < app.profileCount; i++)      // Protect against a broken theme number
        if (app.profiles[i].themeIndex < 0 || app.profiles[i].themeIndex >= app.themeCount) app.profiles[i].themeIndex = 0;

    // --- Settings ----------------------------------------------------------------------
    LoadSettings(&app.settings);
    app.profileSel = (app.settings.lastProfile < app.profileCount) ? app.settings.lastProfile : 0;

    // --- Background particles --------------------------------------------------------
    for (int i = 0; i < PARTICLE_COUNT; i++)
    {
        app.particles[i].pos = Vector2{ (float)GetRandomValue(0, SCREEN_W), (float)GetRandomValue(0, SCREEN_H) };
        app.particles[i].speed = (float)GetRandomValue(10, 40);
        app.particles[i].size = (float)GetRandomValue(2, 7);
        app.particles[i].alpha = GetRandomValue(5, 25) / 100.0f;
    }
}

// Logs a profile in: takes its theme, tab and selected games and opens the main menu.
void AppLogin(App& app, int idx)
{
    app.activeProfile = idx;
    app.settings.lastProfile = (unsigned char)idx;      // Highlighted again at the next start
    SaveSettings(&app.settings);
    app.themeIndex = app.profiles[idx].themeIndex;
    // The tab and games where this profile left the menu (kept in the list by main.cpp)
    const Profile& p = app.profiles[idx];
    app.filter = (p.lastFilter >= 0 && p.lastFilter < FILTER_COUNT) ? p.lastFilter : FILTER_ALL;
    for (int t = 0; t < FILTER_COUNT; t++) app.filterSelected[t] = p.lastSelected[t] > 0 ? p.lastSelected[t] : 0;
    app.search[0] = '\0';
    app.searchOpen = false;
    app.searchAnim = 0.0f;
    app.selected = app.filterSelected[app.filter];
    app.scroll = (float)app.selected;
    LibraryLoadProfile(app);        // Store logins + cached libraries
    ShowToast(app, TOAST_PROFILE, 2.5f, Tr("Welcome, %s"), app.profiles[idx].name);
    PlayUiSound(SND_LOGIN);
    app.screen = SCREEN_MENU;
    app.fade = 1.0f;
}

// Remembers where the profile was in the menu and writes the profiles and settings to the disk.
void AppSaveActive(App& app)
{
    if (app.activeProfile < 0) return;

    Profile& p = app.profiles[app.activeProfile];
    p.themeIndex = app.themeIndex;
    // Where the menu was, so the next start opens on the same tab and game
    app.filterSelected[app.filter] = app.selected;
    p.lastFilter = app.filter == FILTER_SEARCH ? app.searchFrom : app.filter;
    for (int t = 0; t < FILTER_COUNT; t++) p.lastSelected[t] = app.filterSelected[t];
    SaveProfiles(app.profiles, app.profileCount);

    LibrarySaveProfile(app);        // Store logins, favorites and cached libraries
}

// Adds a new profile from the texts and look chosen on the screen before and logs it in. "pin" = NULL: without
// a PIN.
void AppCreateProfile(App& app, const char* pin)
{
    if (app.profileCount >= MAX_PROFILES) return;

    int      idx = app.profileCount;
    Profile* p = &app.profiles[idx];

    memset(p, 0, sizeof(Profile));
    snprintf(p->name, sizeof(p->name), "%s", app.input.text);
    p->color = PaletteColor(app.newColor);                       // Look chosen on SCREEN_NEW_AVATAR
    snprintf(p->avatarStyle, sizeof(p->avatarStyle), "%s", app.newStyle);
    snprintf(p->avatarSeed, sizeof(p->avatarSeed), "%s", app.newSeed);
    p->themeIndex = idx % app.themeCount;
    p->pinHash = (pin != NULL) ? HashPin(p->name, pin) : 0;

    app.profileCount++;
    SaveProfiles(app.profiles, app.profileCount);
    AppLogin(app, idx);
}

// ------------------------------------------------------------------------------------
// Background that follows the selected game
// ------------------------------------------------------------------------------------
static Vector3 ToVec(Color c) { return Vector3{ (float)c.r, (float)c.g, (float)c.b }; }
// Color from three numbers 0 .. 255, rounded. The background is moved in decimals so that slow changes are
// smooth.
static Color   ToColor(Vector3 v) { return Color{ (unsigned char)(v.x + 0.5f), (unsigned char)(v.y + 0.5f), (unsigned char)(v.z + 0.5f), 255 }; }

// Same hue as the cover color, but dark and not too saturated, so text stays readable
static Color BackgroundShade(Color c, float value)
{
    Vector3 hsv = ColorToHSV(c);            // x = hue, y = saturation, z = value
    return ColorFromHSV(hsv.x, fminf(hsv.y, 0.85f), value);
}

// Same brightness, hue turned by "degrees". Grayish colors get some saturation,
// otherwise there would be nothing to animate.
static Color ShiftHue(Color c, float degrees)
{
    Vector3 hsv = ColorToHSV(c);
    return ColorFromHSV(fmodf(hsv.x + degrees, 360.0f), fmaxf(hsv.y, 0.55f), hsv.z);
}

// Moves the colors of the background and texts a little towards their target (theme or selected game), every
// frame. This is where the soft color changes come from.
void AppUpdateBackground(App& app, const Frame& f)
{
    const bool atOnce = ScreenIsBlack(app);
    const float textDt = atOnce ? 10.0f : f.dt;
    // Target: the color theme, or the colors of the selected game
    Color top = app.themes[app.themeIndex].top;
    Color bottom = app.themes[app.themeIndex].bottom;

    int gi = -1;
    if (app.screen == SCREEN_MENU && f.visibleCount > 0) gi = f.visible[app.selected];
    else if (app.screen == SCREEN_DETAILS)               gi = app.currentGame;

    if (gi >= 0 && gi < (int)app.games.size())
    {
        const Game& g = app.games[gi];
        if (g.hasAccent)                    // Store game: colors of the cover image
        {
            top = BackgroundShade(g.accentTop, 0.40f);
            bottom = BackgroundShade(g.accentBottom, 0.08f);
        }
        // Store game whose cover is not loaded yet: keep the theme until it is
    }

    // "Animated colors": the hue slowly travels around the color wheel (one round per
    // COLOR_CYCLE_SECONDS). Only the gradient changes, the game art stays as it is.
    // Turned off, the phase goes back to 0 and the fade below returns to the normal colors.
    if (app.settings.animatedColors)
    {
        app.colorPhase = fmodf(app.colorPhase + f.dt * 360.0f / COLOR_CYCLE_SECONDS, 360.0f);
        top = ShiftHue(top, app.colorPhase);
        bottom = ShiftHue(bottom, app.colorPhase + 30.0f);     // A bit ahead: livelier gradient
    }
    else app.colorPhase = 0.0f;

    // Focus ring in the color of the same game, in the settings in the color of the background (theme,
    // also while it slowly changes), white on the other screens (smooth change)
    {
        static Vector3 tint = { 255.0f, 255.0f, 255.0f };
        Color to = WHITE;
        const bool inSettings = app.screen == SCREEN_SETTINGS || app.screen == SCREEN_SYSINFO || app.screen == SCREEN_LICENSES || app.screen == SCREEN_FILES;
        const bool inMenu = app.screen == SCREEN_MENU || app.screen == SCREEN_DETAILS;
        const bool inTyping = app.screen == SCREEN_NEW_AVATAR || app.screen == SCREEN_STORE_LOGIN;      // Only the keyboard has a color there
        if (inSettings || inTyping) SetWhiteTexts(!app.settings.coloredTexts, textDt);
        else if (inMenu)                                                        // The other screens are white anyway
        {
            static bool blends = false;             // Auto: kept until the art of the next game is known
            if (gi >= 0 && gi < (int)app.games.size())
            {
                const Game& g = app.games[gi];
                bool loading = g.coverState == COVER_ON_DISK || g.coverState == COVER_DECODING;
                if (g.hasAccent || !loading) blends = LibraryColorBlends(app, g, g.hasAccent ? g.accentFocus : BrightColor(top), blends);
            }
            SetWhiteTexts(app.settings.autoMenuTexts ? blends : app.settings.whiteMenuTexts, textDt);
        }
        if (FOCUS_GAME_COLOR && inMenu) to = BrightColor(top);      // No game, or one without a color: that of the background, white would make the shadows gray
        if (FOCUS_GAME_COLOR && gi >= 0 && gi < (int)app.games.size())
        {
            const Game& g = app.games[gi];
            bool loading = g.coverState == COVER_ON_DISK || g.coverState == COVER_DECODING;
            if (g.hasAccent)  to = g.accentFocus;
            else if (loading) to = FocusRingTint();         // Known in a moment: no white flash in between
        }
        else if (SETTINGS_COLOR && inSettings) to = BrightColor(top);
        float k = atOnce ? 1.0f : 1.0f - expf(-10.0f * f.dt);
        tint.x += (to.r - tint.x) * k;
        tint.y += (to.g - tint.y) * k;
        tint.z += (to.b - tint.z) * k;
        SetFocusRingTint(Color{ (unsigned char)(tint.x + 0.5f), (unsigned char)(tint.y + 0.5f), (unsigned char)(tint.z + 0.5f), 255 });

        // Small keyboard: the same color in the main menu, on the other screens the color of the background like in the settings
        SetSmallKeysColor(app.settings.whiteKeys ? WHITE : inMenu ? FocusRingTint() : BrightColor(app.background.top));
        // They lie on the color of the menus of the control center: over the art of a game the background, which cannot be seen, can have quite another one
        SetPanelBase(inMenu ? ControlCenterShade(app) : BLANK);
    }

    // Smooth fade: covers about 70% of the way in 0.3 s, independent of the frame rate
    float t = atOnce ? 1.0f : 1.0f - expf(-f.dt * 4.0f);
    Vector3 tt = ToVec(top), tb = ToVec(bottom);
    app.bgTop.x += (tt.x - app.bgTop.x) * t;
    app.bgTop.y += (tt.y - app.bgTop.y) * t;
    app.bgTop.z += (tt.z - app.bgTop.z) * t;
    app.bgBottom.x += (tb.x - app.bgBottom.x) * t;
    app.bgBottom.y += (tb.y - app.bgBottom.y) * t;
    app.bgBottom.z += (tb.z - app.bgBottom.z) * t;

    app.background.top = ToColor(app.bgTop);
    app.background.bottom = ToColor(app.bgBottom);
    app.background.name = app.themes[app.themeIndex].name;
}

// Does this game belong to the open tab (all, favorites, installed), or does it match the searched text?
bool GameInFilter(const App& app, const Game& g)
{
    if (app.filter == FILTER_SEARCH)
    {
        static char last[SEARCH_MAX_LEN + 1] = "", query[SEARCH_TEXT_MAX] = "";
        if (strcmp(last, app.search) != 0) { snprintf(last, sizeof(last), "%s", app.search); SearchText(last, query, sizeof(query)); }
        return TitleMatches(g.title, query);
    }
    switch (app.filter)
    {
    case FILTER_FAVORITES: return g.favorite;
    case FILTER_INSTALLED: return g.installed;
    default:               return true;
    }
}

// ------------------------------------------------------------------------------------
// Deleting the logged in profile
// ------------------------------------------------------------------------------------
void AppDeleteActiveProfile(App& app)
{
    int idx = app.activeProfile;
    if (idx < 0 || idx >= app.profileCount) return;

    // Store logins and cached libraries of this profile (the files are named after the
    // profile, a new profile with the same name must not get them)
    for (int s = 0; s < StoreCount(); s++)
        if (app.stores[s].account.connected) LibraryDisconnect(app, s);

    char name[sizeof(app.profiles[idx].name)];
    snprintf(name, sizeof(name), "%s", app.profiles[idx].name);

    for (int i = idx; i < app.profileCount - 1; i++) app.profiles[i] = app.profiles[i + 1];
    app.profileCount--;
    memset(&app.profiles[app.profileCount], 0, sizeof(Profile));
    SaveProfiles(app.profiles, app.profileCount);

    app.activeProfile = -1;
    app.profileSel = 0;
    app.settings.lastProfile = 0;                       // The indexes moved
    SaveSettings(&app.settings);
    ShowToast(app, MI_TRASH, 2.5f, Tr("Profile %s deleted"), name);
    app.screen = SCREEN_PROFILES;
    app.fade = 1.0f;
}

// ------------------------------------------------------------------------------------
// Renaming the logged in profile
// ------------------------------------------------------------------------------------
void AppRenameActiveProfile(App& app, const char* pin)
{
    int idx = app.activeProfile;
    if (idx < 0 || idx >= app.profileCount) return;

    LibraryRenameProfile(app, app.input.text);
    Profile* p = &app.profiles[idx];
    if (pin != NULL) p->pinHash = HashPin(p->name, pin);    // The PIN hash includes the name
    SaveProfiles(app.profiles, app.profileCount);

    PlayUiSound(SND_SELECT);
    ShowToast(app, TOAST_PROFILE, 2.5f, Tr("Profile renamed to %s"), p->name);
    app.screen = SCREEN_SETTINGS;
    app.fade = 1.0f;
}

// ------------------------------------------------------------------------------------
// Logging out (switch profile)
// ------------------------------------------------------------------------------------
void AppLogout(App& app)
{
    if (app.activeProfile < 0) return;
    AppSaveActive(app);
    LibraryUnloadProfile(app);
    app.profileSel = app.activeProfile;     // Highlight the profile that was just used
    app.activeProfile = -1;
    app.screen = SCREEN_PROFILES;
    app.fade = 1.0f;
}
