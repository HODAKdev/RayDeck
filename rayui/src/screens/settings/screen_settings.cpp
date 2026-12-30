#include "screens/screens.h"
#include "ui/layout.h"
#include "stores/library/library.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "core/storage.h"
#include "util/timeutil.h"
#include "ui/widgets/topbar.h"
#include "ui/widgets/toast.h"
#include "ui/draw/ui.h"
#include "ui/language.h"
#include "ui/display.h"
#include "ui/draw/menu_icons.h"
#include "ui/widgets/rows.h"

#include <math.h>
#include <string.h>
#include <stdio.h>

// ------------------------------------------------------------------------------------
// What is in the settings: one function per section, one call per row (ui/widgets/rows.h)
// ------------------------------------------------------------------------------------

// Sections that are not in the list, but behind a row of "Appearance" (the last ones of kSections, in this order)
enum SubSection { SUB_TOP_BAR, SUB_CONTROL_CENTER, SUB_COUNT };
static void OpenSubSection(App& app, int sub);

// Rows of Settings > Appearance. Each call of Toggle, Select, Slider or Link is one row, their order is the
// order on the screen.
static void AppearanceRows(App& app)
{
    Settings& s = app.settings;

    if (Link("Top bar", "Time format, battery percentage and notifications", MI_CLOCK, Tr("Show"))) OpenSubSection(app, SUB_TOP_BAR);
    if (Link("Control center", "Shadow, date and the look of the menus", MI_SLIDERS, Tr("Show")))   OpenSubSection(app, SUB_CONTROL_CENTER);

    // The files in data/languages. Their name is written in their own language, so it is found in any of them
    if (int dir = Selector("Language", "More of them can be added in data/languages", MI_GLOBE, LanguageName(LanguageIndex()), LanguageIndex(), LanguageCount()))
    {
        const int n = LanguageCount();
        snprintf(s.language, sizeof(s.language), "%s", LanguageId((LanguageIndex() + dir + n) % n));
        SetLanguage(s.language);
        RowChanged();
    }

    // Color theme (saved in the profile)
    if (int dir = Selector("Color theme", "Background of the launcher", MI_DROP, Tr(app.themes[app.themeIndex].name), app.themeIndex, app.themeCount))
    {
        app.themeIndex = (app.themeIndex + dir + app.themeCount) % app.themeCount;
        AppSaveActive(app);
        RowChanged();
    }
    Toggle("Animated colors", "Background colors slowly change over time", MI_SPARKLE, &s.animatedColors);

    // Texts of the main menu and game details
    static const char* textSubs[3] = { "Color of the game, white where it would blend in", "Always in the color of the game", "Always white" };
    int texts = s.autoMenuTexts ? 0 : s.whiteMenuTexts ? 2 : 1;
    if (Select("Menu texts", textSubs[texts], MI_TEXT, &texts, { "Auto", "Color", "White" }))
    {
        s.autoMenuTexts = (texts == 0);
        s.whiteMenuTexts = (texts == 2);
    }

    Select("Background", "Behind the menu and game details", MI_IMAGE, &s.plainBackground, { "Game art", "Colors only" });
    float clear = (float)GetTransparency(s);
    if (Slider("Transparency", "Rows, menus, keyboard and notifications, 0% = nothing shows through", MI_GLASS, &clear, 0.0f, 100.0f, (float)TRANSPARENCY_STEP, "%g%%"))
        s.transparency = (unsigned char)(clear / TRANSPARENCY_STEP + 1.5f);
    float blur = s.blur;
    if (Slider("Blur", "How soft the background behind rows and menus is, 0 = off", MI_GLASS, &blur, 0.0f, BLUR_MAX, 1.0f, "%g", "100%", GetTransparency(s) == 0)) s.blur = (unsigned char)(blur + 0.5f);
    if (Select("Game tiles", "Shape of the games in the main menu", MI_TILES, &s.wideTiles, { "Portrait", "Wide" })) LibrarySetWideTiles(app, s.wideTiles);
    ToggleInv("Info cards", "Play time, status and favorite under the game in the main menu", MI_CARD, &s.hideInfoCards);
    Select("Focus style", "The line around the selected thing", MI_FOCUS, &s.focusPulse, { "Moving light", "Pulsing" });
    float thick = GetRingThick(s);
    if (Slider("Focus thickness", "The line around the selected thing, in pixels", MI_BORDER, &thick, 1.0f, FOCUS_RING_MAX, 1.0f, "%g", "100%")) SetRingThick(s, thick);
    unsigned char button = s.buttonStyle;
    if (Select("Selected button", "Play and the other round buttons", MI_CONTRAST, &button, { "Outline", "Game color", "White", "White, others gray" })) s.buttonStyle = button;
    unsigned char tabLine = s.whiteTabLine;
    if (Select("Tab line", "Under the selected tab, like All Games", MI_TEXT, &tabLine, { "Game color", "White" })) s.whiteTabLine = tabLine;
    float lineThick = GetTabLineThick(s);
    if (Slider("Tab line thickness", "In pixels, the same number = as thick as the focus", MI_BORDER, &lineThick, 1.0f, FOCUS_RING_MAX, 1.0f, "%g", "100%")) SetTabLineThick(s, lineThick);
    static const char* panelSubs[PANEL_STYLE_COUNT] = { "One box like these rows", "See-through with a thin line", "Dark windows like in the control center", "Every key is a box, nothing around them" };
    unsigned char panel = s.panelStyle;
    if (Select("Keyboard style", panelSubs[s.panelStyle % PANEL_STYLE_COUNT], MI_WINDOW, &panel, { "Like settings", "Glass", "Dark", "Boxes" })) s.panelStyle = panel;
    unsigned char keys = s.whiteKeys;
    if (Select("Keyboard color", keys ? "Always white, the notifications too" : "In the color of the game or background, the notifications too", MI_KEYBOARD, &keys, { "Game color", "White" })) s.whiteKeys = keys;
    bool noShade = s.noKeysShade;
    if (ToggleInv("Keyboard shadow", "Behind the keyboard of the search, set in Control center", MI_CONTRAST, &noShade)) s.noKeysShade = noShade;
    static const char* effectSubs[BACK_EFFECT_COUNT] = { "Moving light behind all screens", "Warm light from the top left corner", "Ribbons of light, the main menu shows the art of the game", "Swaying rays from above, like under water" };
    static const unsigned char kEffects[BACK_EFFECT_COUNT] = { BACK_NONE, BACK_BEAM, BACK_WATER, BACK_RIBBONS };     // Both lights next to each other
    int effect = 0;
    while (effect < BACK_EFFECT_COUNT - 1 && kEffects[effect] != s.backEffect) effect++;
    if (Select("Background effect", effectSubs[s.backEffect], MI_SUN, &effect, { "Off", "Light beam", "Underwater", "Ribbons" })) s.backEffect = kEffects[effect];
    float strength = (float)GetEffectStrength(s);
    if (Slider("Effect strength", "Of the light in the background, less = weaker", MI_SUN, &strength, 10.0f, 100.0f, 10.0f, "%g%%")) s.effectDim = (unsigned char)((100.0f - strength) / 10.0f + 0.5f);
    static const char* lightSubs[LIGHT_COLOR_COUNT] = { "Its own, on the black background that of the theme", "In the color of the theme or game", "Always pure white" };
    unsigned char light = s.lightColor;
    if (Select("Light color", lightSubs[s.lightColor % LIGHT_COLOR_COUNT], MI_DROP, &light, { "Auto", "Theme color", "White" })) s.lightColor = light;
    bool overArt = s.lightOverArt;
    if (Toggle("Light over games", "Light beam and Underwater also over the art of the game", MI_IMAGE, &overArt)) s.lightOverArt = overArt;
    bool black = s.blackBack;
    if (Toggle("Black background", "Instead of the colors of the theme", MI_CONTRAST, &black)) s.blackBack = black;
    Select("Particles", "Little things moving over the background", MI_BUBBLES, &s.particleStyle, { "Bubbles", "Rain", "Snow", "Off" });
    ToggleInv("Parallax", "Particles move a little with the scrolling, like a 3D depth", MI_LAYERS, &s.noParallax);
}

// Rows of Appearance > Top bar.
static void TopBarRows(App& app)
{
    Settings& s = app.settings;

    struct tm now = GetLocalTime();
    char nowText[48];
    snprintf(nowText, sizeof(nowText), Tr("Now: %s"), FormatClock(&now, s.use24h));       // The current time as a preview
    Select("Time format", nowText, MI_CLOCK, &s.use24h, { "12-hour (AM/PM)", "24-hour" });
    if (TOPBAR_DATE)    Toggle("Show date", "Date under the clock in the top bar", MI_CALENDAR, &s.showDate);
    if (ControlCenterOn(app) ? !s.hideDate : TOPBAR_PERCENT)
        ToggleInv("Battery percentage", ControlCenterOn(app) ? s.batteryOnTop ? "Next to the clock (laptops only)" : "Next to the date (laptops only)" : "Percent next to the battery icon (laptops only)", MI_BATTERY, &s.hideBatteryPercent);
    ToggleInv("Colored top bar", "Icons and clock in the color of the game, off = white", MI_DROP, &s.whiteTopBar);
    bool noToasts = s.noToasts;
    if (ToggleInv("Notifications", "Short messages in the place of the clock, errors are always shown", MI_INFO, &noToasts)) s.noToasts = noToasts;
    if (!s.noToasts)
    {
        unsigned char corners = s.toastCorners;
        if (Select("Notification corners", "How round they are, a change shows one", MI_WINDOW, &corners, { "Small", "Medium", "Large", "Round" }))
        {
            s.toastCorners = corners;
            ShowToast(app, MI_INFO, 2.0f, "%s", Tr("Notification"));
        }
    }
    if (!ControlCenterOn(app))      // With it there are no icons in the top bar
        Toggle("Icon background", "Circle in the color of the game under every top bar icon", MI_DISC, &s.topBarDiscs);
}

// The icons at the bottom of the screen and their menus. Turned off, the same menus open from the top bar
static void ControlCenterRows(App& app)
{
    Settings& s = app.settings;

    bool noCenter = s.noControlCenter;
    if (ToggleInv("Control center", "Sound, Wi-Fi, battery and power in a row at the bottom, off = in the top bar", MI_SLIDERS, &noCenter)) s.noControlCenter = noCenter;
    if (ControlCenterOn(app) || !s.noKeysShade)      // The shadow at the bottom of it, the keyboard of the search has it too
    {
        unsigned char color = s.centerShadeColor;
        if (Select("Shadow color", "Behind the icons of the control center and the keyboard", MI_DROP, &color, { "Black", "Game color" })) s.centerShadeColor = color;
        float shade = GetCenterShade(s);
        if (Slider("Shadow strength", "How much it covers the bottom of the screen", MI_CONTRAST, &shade, 0.0f, 100.0f, CENTER_SHADE_STEP, "%g%%"))
            s.centerShade = (unsigned char)(shade / CENTER_SHADE_STEP + 1.5f);
        float height = s.shadeHeight * 10.0f;
        if (Slider("Shadow height", "How far up it goes, 0% = only behind the icons", MI_HEIGHT, &height, 0.0f, 100.0f, 10.0f, "%g%%"))
            s.shadeHeight = (unsigned char)(height / 10.0f + 0.5f);
    }
    float dim = (float)GetPopupDim(s);
    if (Slider("Dim background", "Darker screen behind the icons and their menus", MI_CONTRAST, &dim, 0.0f, 100.0f, POPUP_DIM_STEP, "%g%%"))
        s.popupDim = (unsigned char)(dim + 1.5f);
    if (ControlCenterOn(app))
    {
        int place = s.hideDate ? 2 : s.batteryOnTop;
        if (Select("Date and battery", "Where the day, date and battery percentage are", MI_CALENDAR, &place, { "Control center", "Battery at the top", "Hidden" }))
        {
            s.batteryOnTop = (place == 1);
            s.hideDate = (place == 2);
        }
    }
    static const char* menuSubs[] = { "Every row is a see-through box", "Every row is a dark box", "One window with a line around it" };
    int menus = s.windowMenus ? 2 : s.darkMenus;
    if (Select("Menu style", menuSubs[menus], MI_ROWS, &menus, { "Boxes", "Dark boxes", "Window" }))
    {
        s.windowMenus = menus == 2;
        s.darkMenus = menus == 1;
    }
    unsigned char menuCorners = s.menuCorners;
    if (!s.windowMenus && Select("Menu corners", "How round the boxes are, Round = like the icons", MI_WINDOW, &menuCorners, { "Small", "Medium", "Large", "Round" })) s.menuCorners = menuCorners;
    unsigned char menuColor = s.whiteMenus;
    if (Select("Menu color", "Boxes, the selected one and what is turned on", MI_DROP, &menuColor, { "Game color", "White" })) s.whiteMenus = menuColor;
    float light = GetMenuLight(s);
    if (!s.windowMenus && Slider("Color strength", "Adds white or game color to the boxes, 0% = normal", MI_CONTRAST, &light, 0.0f, MENU_LIGHT_MAX, MENU_LIGHT_STEP, "%g%%"))
        s.menuLight = (unsigned char)(light / MENU_LIGHT_STEP + 1.5f);
    if (ControlCenterOn(app))
    {
        bool keep = s.menuKeepsName;
        if (Toggle("Keep the name", "The name above the icon stays while its menu is open, the menu moves up", MI_TEXT, &keep)) s.menuKeepsName = keep;
    }
}

// Rows of Settings > Sound.
static void SoundRows(App& app)
{
    Settings& s = app.settings;

    ToggleInv("Sounds", "Clicks and effects of the launcher", MI_NOTE, &s.muted);
    float volume = s.volume * 10.0f;
    if (Slider("Volume", s.muted ? "Sounds are off" : "Loudness of the launcher sounds", MI_VOLUME, &volume, 0.0f, 100.0f, 10.0f, "%g%%", NULL, s.muted))
        s.volume = (unsigned char)(volume / 10.0f + 0.5f);

    // Sound pack: the folders in data/sounds
    char pack[128];
    snprintf(pack, sizeof(pack), "%s", SoundPackCount() > 0 ? SoundPackName(SoundPackIndex()) : Tr("None found"));
    if (pack[0] >= 'a' && pack[0] <= 'z') pack[0] -= 'a' - 'A';
    if (int dir = Selector("Sound pack", "Folders with sounds in data/sounds", MI_SLIDERS, pack, SoundPackIndex(), SoundPackCount()))
    {
        SoundScanPacks();
        const int n = SoundPackCount(), cur = SoundPackIndex();
        if (n > 0)
        {
            snprintf(s.soundPack, sizeof(s.soundPack), "%s", SoundPackName(cur < 0 ? 0 : (cur + dir + n) % n));
            RowChanged(SND_SELECT);         // How the new pack sounds
        }
    }
}

// Rows of Settings > Display: window size, frame rate and screen saver.
static void DisplayRows(App& app)
{
    Settings& s = app.settings;

    // Window sizes that fit the monitor + fullscreen
    char res[48];
    ResolutionName(s.resolution, res, sizeof(res));
    int       place = 0;
    const int options = ResolutionOptions(s.resolution, &place);
    if (int dir = Selector("Resolution", "Size of the window, or fullscreen (also F11)", MI_MONITOR, res, place, options))
    {
        s.resolution = (unsigned char)NextResolution(s.resolution, dir);
        ApplyDisplay(s);
        RowChanged();
    }

    char rate[96];
    if (s.frameRate == FRAME_VSYNC)   snprintf(rate, sizeof(rate), Tr("Smoothest, the same as the monitor (%d Hz)"), GetMonitorRefreshRate(GetCurrentMonitor()));
    else if (s.frameRate == FRAME_60) snprintf(rate, sizeof(rate), "Always 60 frames per second");
    else                              snprintf(rate, sizeof(rate), Tr("No limit, uses more power (now %d FPS)"), GetFPS());
    unsigned char frames = s.frameRate;
    if (Select("Frame rate", rate, MI_SYNC, &frames, { "V-Sync", "60 FPS", "Unlocked" })) s.frameRate = frames;

    char minutes[32];
    snprintf(minutes, sizeof(minutes), "%s", Tr("Off"));
    if (kScreenSaverMinutes[s.screenSaver] != 0) snprintf(minutes, sizeof(minutes), Tr("%d min"), kScreenSaverMinutes[s.screenSaver]);
    if (int dir = Selector("Screen saver", "Black screen when nothing is pressed, protects OLED screens", MI_SLEEP, minutes, s.screenSaver, SCREEN_SAVER_OPTIONS))
    {
        s.screenSaver = (unsigned char)((s.screenSaver + dir + SCREEN_SAVER_OPTIONS) % SCREEN_SAVER_OPTIONS);
        RowChanged();
    }
}

// Rows of Settings > Controls.
static void ControlsRows(App& app)
{
    Settings& s = app.settings;

    ToggleInv("Hold to repeat", "Holding an arrow keeps moving through games, settings and menus", MI_FORWARD, &s.noNavRepeat);
    ToggleInv("Button hints", "Keys and buttons at the bottom of the screens", MI_KEYBOARD, &s.hideHints);
}

// ENTER on a store row: connect, or (pressed twice) disconnect
static void PressStoreRow(App& app, int s)
{
    StoreState& st = app.stores[s];
    if (st.connecting) return;

    if (!st.account.connected)
    {
        PlayUiSound(SND_PAGE);
        OpenStoreLogin(app, s);
    }
    else if (app.disconnectStore == s && app.disconnectTimer > 0.0f)
    {
        PlayUiSound(SND_DISCONNECT);
        LibraryDisconnect(app, s);
        app.disconnectTimer = 0.0f;
        ShowToast(app, MI_BAG, 2.0f, Tr("%s disconnected"), GetStore(s)->Name());
    }
    else
    {
        PlayUiSound(SND_WARNING);
        app.disconnectStore = s;    // Ask for a second press first
        app.disconnectTimer = 3.0f;
    }
}

// Rows of Settings > Profile: first the stores (one row for each), then the profile itself.
static void ProfileRows(App& app)
{
    // One row per game store
    for (int i = 0; i < StoreCount(); i++)
    {
        const char*       name = GetStore(i)->Name();
        const StoreState& st = app.stores[i];

        char label[64], sub[160], value[128];
        snprintf(label, sizeof(label), Tr("%s account"), name);

        if (st.error[0] != '\0')       snprintf(sub, sizeof(sub), "%s", st.error);
        else if (st.syncing)           snprintf(sub, sizeof(sub), Tr("Updating your %s library..."), name);
        else if (st.account.connected) snprintf(sub, sizeof(sub), Tr("Your %s library and covers are in the menu"), name);
        else                           snprintf(sub, sizeof(sub), Tr("Show your %s library and covers in the menu"), name);

        if (st.connecting)              snprintf(value, sizeof(value), Tr("Connecting..."));
        else if (!st.account.connected) snprintf(value, sizeof(value), Tr("Connect"));
        else if (app.disconnectStore == i && app.disconnectTimer > 0.0f) snprintf(value, sizeof(value), Tr("Press again to disconnect"));
        else snprintf(value, sizeof(value), Tr("%s  -  %d games"), st.account.displayName.c_str(), (int)st.games.size());

        if (Link(label, sub, MI_BAG, value, !st.connecting && !st.account.connected)) PressStoreRow(app, i);
    }

    char name[64];
    snprintf(name, sizeof(name), "%s", app.activeProfile >= 0 ? app.profiles[app.activeProfile].name : "");
    if (Link("Profile name", "Shown on \"Who's playing?\" and in the top bar", MI_PENCIL, name))
    {
        PlayUiSound(SND_PAGE);
        OpenRenameProfile(app);
    }
    if (Link("Profile picture", "A color with the first letter, or a generated picture", MI_PROFILE, Tr("Change")))
    {
        PlayUiSound(SND_PAGE);
        OpenChangeAvatar(app);
    }

    // Delete the profile: the first press asks, the second (within 3 s) deletes
    char sub[160];
    snprintf(sub, sizeof(sub), Tr("Removes %s with its store logins and favorites"), name[0] != 0 ? name : Tr("this profile"));
    const bool asking = app.deleteProfileTimer > 0.0f;
    if (Link("Delete profile", sub, MI_TRASH, asking ? Tr("Press again to delete") : Tr("Delete"), !asking))
    {
        PlayUiSound(asking ? SND_BACK : SND_WARNING);
        app.deleteProfileTimer = asking ? 0.0f : 3.0f;
        if (asking) AppDeleteActiveProfile(app);
    }
}

// Rows of Settings > About.
static void AboutRows(App& app)
{
    if (Link("System info", "Processor, graphics, memory, Windows and display", MI_INFO, Tr("Show")))
    {
        PlayUiSound(SND_PAGE);
        OpenSysInfoScreen(app);
    }
    if (Link("Licenses", "Libraries, icons and pictures used by the launcher", MI_DOCUMENT, Tr("Show")))
    {
        PlayUiSound(SND_PAGE);
        OpenLicensesScreen(app);
    }
}

// Fine tuning of the look that a normal user does not need
static void DeveloperRows(App& app)
{
    Settings& s = app.settings;

    float icons = GetTopBarIconSize(s);         // With the control center there are no icons
    if (!ControlCenterOn(app) && Slider("Top bar icons", "Size of the icons next to the clock", MI_VOLUME, &icons, TOPBAR_ICON_MIN, TOPBAR_ICON_MAX, TOPBAR_ICON_STEP, "%g%%", "100%"))
        s.topBarIcons = (unsigned char)((icons - TOPBAR_ICON_MIN) / TOPBAR_ICON_STEP + 1.5f);

    bool whiteRing = s.whiteTileRing;
    if (ToggleInv("Colored game ring", "Around the selected game and its pictures, off = white", MI_FOCUS, &whiteRing)) s.whiteTileRing = whiteRing;

    // Windows of the top bar icons
    float border = GetPopupBorder(s);
    if (s.windowMenus && Slider("Window border", "Line around top bar windows, in pixels", MI_BORDER, &border, 1.0f, POPUP_BORDER_MAX, POPUP_BORDER_STEP, "%g", "100%"))
        s.popupBorder = (unsigned char)((border - 1.0f) / POPUP_BORDER_STEP + 1.5f);

    // Rows of the settings and system info
    float rowH = GetSettingsRowH(s);
    if (Slider("Row height", "Height of the rows in the settings, in pixels", MI_HEIGHT, &rowH, SETTINGS_ROW_H_MIN, SETTINGS_ROW_H_MAX, SETTINGS_ROW_H_STEP, "%g", "100%"))
        s.settingsRow = (unsigned char)((rowH - SETTINGS_ROW_H_MIN) / SETTINGS_ROW_H_STEP + 1.5f);
    bool clearRows = s.clearRows;
    if (ToggleInv("Row background", "Off = only the selected row has a color", MI_ROWS, &clearRows)) s.clearRows = clearRows;
    unsigned char rowColor = s.whiteRows;
    if (Select("Row color", "Boxes of the rows in the settings", MI_DROP, &rowColor, { "Background color", "White" })) s.whiteRows = rowColor;
    Toggle("Colored texts in settings", "In the color of the background, off = white", MI_TEXT, &s.coloredTexts);
    ToggleInv("Hints background", s.hideHints ? "Button hints are off" : "Dark strip behind the button hints", MI_KEYBOARD, &s.noHintStrip);
}

// The sections. Every one is a screen of its own, opened from a list
static const struct { const char* name; const char* sub; int icon; void (*rows)(App&); } kSections[] = {
    { "Appearance",           "Top bar, control center, language and colors",        MI_DROP,    AppearanceRows },
    { "Sound",                "Volume and sound packs",                              MI_VOLUME,  SoundRows },
    { "Display",              "Resolution, frame rate and screen saver",             MI_MONITOR, DisplayRows },
    { "Controls",             "Hold to repeat and button hints",                     MI_GAMEPAD, ControlsRows },
    { "Profile and accounts", "Name, picture, Steam and Epic Games",                 MI_PROFILE, ProfileRows },
    { "Files",                "Folders and drives of the computer",                  MI_FOLDER,  NULL },       // A screen of its own (screen_files.cpp)
    { "About",                "System info and licenses",                            MI_INFO,    AboutRows },
    { "Developer",            "Fine tuning of the look: icons, windows and rows",    MI_CODE,    DeveloperRows },
    // SubSection
    { "Top bar",              "Time format, battery percentage and notifications",  MI_CLOCK,   TopBarRows },
    { "Control center",       "Shadow, date and the look of the menus",              MI_SLIDERS, ControlCenterRows },
};
static const int kSectionCount = (int)(sizeof(kSections) / sizeof(kSections[0])) - SUB_COUNT;       // In the list

// Numbers of the rows for their fades: every section has its own, the list of the sections too
static int RowId(int section)                                 // Behind them are those of the quick panel (200 ..), all below 256
{
    for (int i = section; i >= 0; i--) if (kSections[i].rows == NULL) return (section - 1) * 22;     // "Files" has no rows here
    return section * 22;
}
static const int kSectionsId = 232;

// Where the section behind a row was opened from: "Back" returns there
static int   gParentSection = 0, gParentSel = 0;
static float gParentScroll = 0.0f;

// Opens a section on a certain row, for going into a section and back.
static void ShowRows(App& app, int section, int sel, float scroll)
{
    app.settingsSection = section;
    app.settingsSel = sel;
    app.settingsScroll = scroll;
    app.fade = 1.0f;
}

// Opens a section inside a section and remembers where to come back.
static void OpenSubSection(App& app, int sub)
{
    PlayUiSound(SND_PAGE);
    gParentSection = app.settingsSection;
    gParentSel = app.settingsSel;
    gParentScroll = app.settingsScroll;
    ShowRows(app, kSectionCount + sub, 0, 0.0f);
}

// Number of rows in the open section. Goes through them without drawing or changing anything.
static int CountRows(App& app, const Frame& f)
{
    BeginRows(ROWS_COUNT, 0, -1, 0.0f, f);
    kSections[app.settingsSection].rows(app);
    return EndRows();
}

// Scroll position that shows row "sel" of the open section
static float ScrollFor(int sel, float scroll)
{
    return ListScrollTarget(sel, scroll, SettingsRowH(), [](int i) { return GetSettingsRowRect(i, 0.0f).y; });
}

// ----- Back arrow in the top left corner -----
// Highlighted with UP from the first row, LEFT, or the mouse. It looks like the icons of the top bar, with the same focus.
static const float kBackR = TOPBAR_AVATAR_SIZE / 2.0f;      // As big as the circles of the top bar
// Mirrors the top bar: the same middle line as its clock and icons, the tip of the arrow as far from the left edge as the clock is from
// the right one (60 px). The tip is 9 px left of the middle of the icon.
static Vector2 BackCenter(void) { return Vector2{ 60.0f + 9.0f, roundf(roundf(TOPBAR_CY - UiCapMiddle(28)) + UiCapTop(28) + UiCapHeight(28) / 2.0f - kBackR) + kBackR }; }
static bool gBackSel = false;

// Is the arrow in the corner highlighted instead of a row?
bool BackSelected(void) { return gBackSel; }
// Takes the highlight from the arrow, when the mouse goes to a row.
void UnselectBack(void)
{
    if (gBackSel) PlayUiSound(SND_MOVE);
    gBackSel = false;
}
// Hints for the bottom: those of the arrow while it is highlighted, else the given ones.
const char* BackHints(const char* hints) { return gBackSel ? "[v] Down    [ENTER] / [ESC] Back" : hints; }

// Highlights the arrow in the corner.
void SelectBack(void)
{
    if (!gBackSel) PlayUiSound(SND_MOVE);
    gBackSel = true;
}

// Input of the arrow in the corner, the same for all the screens that have it. true = go back.
bool UpdateBackButton(const Frame& f, bool& up, bool& down, bool atTop, bool atLeft)
{
    const bool gamepad = IsGamepadAvailable(0);
    bool clicked = false;
    const Vector2 c = BackCenter();
    if (CheckCollisionPointRec(f.mouse, Rectangle{ c.x - kBackR, c.y - kBackR, 2.0f * kBackR, 2.0f * kBackR }))
    {
        clicked = MouseClicked();
        if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) SelectBack();       // Not when the mouse only lies there
    }
    else if (MouseClicked()) UnselectBack();        // A click somewhere else; the mouse alone leaves it highlighted, like in the top bar

    // New presses only: a held arrow stops at the edge of the list
    auto pressed = [&](int key, int button) { return IsKeyPressed(key) || (gamepad && IsGamepadButtonPressed(0, button)); };
    if (gBackSel && (down || pressed(KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT))) { UnselectBack(); down = false; }     // To the row that was highlighted before
    else if (!gBackSel && atLeft && pressed(KEY_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) SelectBack();
    else if (!gBackSel && atTop && pressed(KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP)) SelectBack();
    if (gBackSel) up = false;

    bool back = clicked || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
    if (gBackSel && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)))) back = true;
    if (back) gBackSel = false;         // The next screen starts on its list
    return back;
}

// Draws the arrow in the corner.
void DrawBackButton(void)
{
    static float anim = 0.0f;
    static double last = 0.0;
    if (GetTime() - last > 0.25) anim = 0.0f;       // Not on the screen before: no rest of the old highlight
    last = GetTime();
    DrawTopBarButton(MI_BACK, BackCenter(), Tr("Back"), gBackSel, anim);
}

// Middle of that arrow, to place other things level with it.
Vector2 BackButtonCenter(void) { return BackCenter(); }

// The same button as an X, over a large picture.
void DrawCloseButton(float alpha)
{
    static float anim = 0.0f;
    if (alpha < 0.05f) anim = 0.0f;
    DrawTopBarButton(MI_CLOSE, BackCenter(), Tr("Close"), gBackSel, anim, nullptr, WHITE, 24.0f, alpha);
}

// Position of the list of the sections: it only scrolls when the rows are high
static float gSectionScroll = 0.0f;

// List of the sections: ENTER opens one, ESC goes to the menu
static void UpdateSectionList(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);
    int  oldSel = app.settingsSection;
    bool up = NavUp(), down = NavDown();
    const bool hadBack = BackSelected();
    const bool back = UpdateBackButton(f, up, down, app.settingsSection == 0, true);
    if (up && app.settingsSection > 0) app.settingsSection--;
    if (down && app.settingsSection < kSectionCount - 1) app.settingsSection++;

    bool open = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)));
    if (hadBack || BackSelected()) open = false;
    for (int s = 0; s < kSectionCount; s++)
    {
        const Rectangle rr = GetSettingsRowRect(s, gSectionScroll);
        if (ListRowFade(rr.y, rr.y + rr.height) > 0.9f && CheckCollisionPointRec(f.mouse, rr))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) { app.settingsSection = s; UnselectBack(); }
            if (MouseClicked()) { app.settingsSection = s; UnselectBack(); open = true; }
        }
    }
    const float target = ScrollFor(app.settingsSection, gSectionScroll);
    gSectionScroll += (target - gSectionScroll) * (1.0f - expf(-f.dt * 14.0f));
    if (fabsf(target - gSectionScroll) < 0.2f) gSectionScroll = target;

    if (back)
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_MENU;
        app.fade = 1.0f;
    }
    else if (open && kSections[app.settingsSection].rows == NULL)
    {
        PlayUiSound(SND_PAGE);
        OpenFilesScreen(app);
    }
    else if (open)
    {
        PlayUiSound(SND_PAGE);
        app.settingsOpen = true;
        app.settingsSel = 0;
        app.settingsScroll = 0.0f;
        app.fade = 1.0f;
    }
    else if (app.settingsSection != oldSel) PlayUiSound(SND_MOVE);
}

// Opens the settings on the list of the sections.
void OpenSettings(App& app)
{
    PlayUiSound(SND_PAGE);
    SoundScanPacks();           // For the "Sound pack" row
    app.settingsOpen = false;   // Starts with the list of the sections
    app.settingsSection = 0;
    gSectionScroll = 0.0f;
    app.screen = SCREEN_SETTINGS;
    app.fade = 1.0f;
}

// Input of the open section: moving over the rows and pressing them. The rows themselves are in the ...Rows
// functions above.
void UpdateSettingsScreen(App& app, const Frame& f)
{
    if (!app.settingsOpen) { UpdateSectionList(app, f); return; }

    bool gamepad = IsGamepadAvailable(0);
    const int count = CountRows(app, f);

    // Move between the options
    bool up = NavUp();                  // Held arrows repeat
    bool down = NavDown();
    const bool hadBack = BackSelected();
    const bool back = UpdateBackButton(f, up, down, app.settingsSel == 0);      // LEFT changes the values, see below
    int  oldSel = app.settingsSel;
    if (up && app.settingsSel > 0)          app.settingsSel--;
    if (down && app.settingsSel < count - 1) app.settingsSel++;

    // Change the highlighted option (the direction only matters where there are more choices)
    int dir = 0;
    if (IsKeyPressed(KEY_LEFT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT))) dir = -1;
    if (IsKeyPressed(KEY_RIGHT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT))) dir = 1;
    bool arrow = dir != 0;      // The switches go to the side of the arrow, ENTER flips them
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)))
    {
        dir = 1;
        arrow = false;
    }

    // Sliders: only the arrows move them (held ones keep moving)
    const bool left = NavLeft(), right = NavRight();
    int slide = left ? -1 : right ? 1 : 0;
    if (hadBack || BackSelected()) dir = slide = 0;

    // Mouse: hover highlights an option, click changes it (only fully visible rows)
    for (int i = 0; i < count; i++)
    {
        Rectangle rr = GetSettingsRowRect(i, app.settingsScroll);
        if (ListRowFade(rr.y, rr.y + rr.height) > 0.9f && CheckCollisionPointRec(f.mouse, rr))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) { app.settingsSel = i; UnselectBack(); }
            if (MouseClicked()) { app.settingsSel = i; UnselectBack(); dir = slide = 1; arrow = false; }
        }
    }
    if (app.settingsSel != oldSel) PlayUiSound(SND_MOVE);

    // Scroll so the highlighted row is visible (smoothly), below the section title that stays on top
    float target = ScrollFor(app.settingsSel, app.settingsScroll);
    float oldScroll = app.settingsScroll;
    app.settingsScroll += (target - app.settingsScroll) * (1.0f - expf(-f.dt * 14.0f));
    if (fabsf(target - app.settingsScroll) < 0.2f) app.settingsScroll = target;
    ParticlesParallax(0.0f, app.settingsScroll - oldScroll);     // Particles follow the list a little

    // Back to the list of the sections, or to the row that opened this one
    if (back)
    {
        PlayUiSound(SND_BACK);
        if (app.settingsSection >= kSectionCount) { ShowRows(app, gParentSection, gParentSel, gParentScroll); return; }
        app.settingsOpen = false;
        app.disconnectTimer = 0.0f;         // "Press again" does not wait for the next visit
        app.deleteProfileTimer = 0.0f;
        app.fade = 1.0f;
        return;
    }

    // The highlighted row changes its value or opens something
    if (dir == 0 && slide == 0) return;
    BeginRows(ROWS_UPDATE, RowId(app.settingsSection), app.settingsSel, app.settingsScroll, f);
    PressRow(dir, slide, arrow);
    kSections[app.settingsSection].rows(app);
    EndRows();
    const RowChange change = GetRowChange();
    if (!change.any)
    {
        if (dir < 0) SelectBack();      // A new press of LEFT with nothing more on that side: to the arrow
        return;
    }
    SaveSettings(&app.settings);
    SoundApplySettings(&app.settings);     // So the click below already uses the new volume
    PlayUiSound(change.sound, change.pitch);
}

// Title above the rows: the only one of the screen
static void DrawListTitle(const char* title)
{
    UiTextEdge(title, GetSettingsRowRect(0, 0.0f).x, (int)(SETTINGS_LIST_TOP + SECTION_TITLE_Y), 17, Fade(UiTextInk(), 0.65f));
}

// Draws the list of the sections, or the rows of the open one with their titles.
void DrawSettingsScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, SETTINGS_SHADE));
    BlurScreen(GetBlur(app.settings));     // For the rows
    DrawBackButton();
    const float rowGap = GetSettingsRowRect(1, 0.0f).y - GetSettingsRowRect(0, 0.0f).y - SettingsRowH();

    if (!app.settingsOpen)
    {
        DrawListTitle(TrUpper("Settings").c_str());
        for (int s = 0; s < kSectionCount; s++)
        {
            Rectangle rr = GetSettingsRowRect(s, gSectionScroll);
            const float vis = ListRowFade(rr.y, rr.y + rr.height);
            if (vis <= 0.0f) continue;
            bool      sel = (s == app.settingsSection && !BackSelected());
            const int id = kSectionsId + s;                 // Its own fades, not those of the options
            DrawRow(rr, id, sel, vis, f.dt, kSections[s].icon, kSections[s].name, kSections[s].sub, (int)(rr.x + rr.width) - 50);
            DrawSelector(RowControlRect(rr), "", -1, -1, sel, vis, id, (float)GetRowStyle(rr.height).value);
        }
        DrawListScrollBar(SettingsRowH(), rowGap, gSectionScroll, ScrollFor(kSectionCount - 1, 0.0f));
        DrawBottomHints(BackHints("[^][v] Move    [ENTER] Open    [ESC] Back"));
        return;
    }

    // The rows only change something in the update, so the app stays as it is here
    BeginRows(ROWS_DRAW, RowId(app.settingsSection), BackSelected() ? -1 : app.settingsSel, app.settingsScroll, f);
    kSections[app.settingsSection].rows(const_cast<App&>(app));
    const int count = EndRows();

    // Title of the section: stays on top while its rows scroll
    DrawListTitle(TrUpper(kSections[app.settingsSection].name).c_str());

    // Scroll bar next to the list when it is longer than the screen
    DrawListScrollBar(SettingsRowH(), rowGap, app.settingsScroll, ScrollFor(count - 1, 0.0f));

    DrawBottomHints(BackHints("[^][v] Move    [ENTER] / [<][>] Change    [ESC] Back"));

}
