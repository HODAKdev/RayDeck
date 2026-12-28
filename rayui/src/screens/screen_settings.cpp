#include "screens/screens.h"
#include "ui/layout.h"
#include "stores/library.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "core/storage.h"
#include "util/timeutil.h"
#include "ui/topbar.h"
#include "ui/ui.h"
#include "ui/display.h"
#include "ui/menu_icons.h"

#include <math.h>
#include <string.h>
#include <stdio.h>

// Fixed options + one row per game store + "Profile name" + "Profile picture" + "Delete profile" + "System info" + "Licenses" at the end
static int SettingsCount(void) { return SETTINGS_BASE_COUNT + StoreCount() + 5; }
static int RenameRow(void) { return SETTINGS_BASE_COUNT + StoreCount(); }
static int PictureRow(void) { return RenameRow() + 1; }
static int DeleteRow(void) { return RenameRow() + 2; }
static int SysInfoRow(void) { return DeleteRow() + 1; }
static int LicensesRow(void) { return DeleteRow() + 2; }

// Fixed option shown in row "i" (the cases below): options switched off in config.h are
// skipped ("Show date" = 1 with TOPBAR_DATE 0, "Battery percentage" = 2 with TOPBAR_PERCENT 0)
// and the rows after them move up
static int OptionOf(int i)
{
    // Display order of the options, by sections (SectionFirst in layout.cpp knows how many each one has)
    static const int kOrder[] = {
        3, 4, 19, 18, 24, 25, 26, 5, 13, 14, 16, 6, 7,      // Appearance: theme, animated colors, menu texts, settings texts, row height, transparent rows, row background, background, game tiles, info cards, focus style, particles, parallax
        0, 1, 2, 27, 17, 21,                      // Top bar: time, date, battery percentage, colored top bar, dim background, window border
        9, 10, 20,                              // Sound: sounds, volume, sound pack
        11, 22, 8,                              // Display: resolution, frame rate, screen saver
        12, 15, 23 };                           // Controls: hold to repeat, button hints, hints background
    for (int k = 0; k < (int)(sizeof(kOrder) / sizeof(kOrder[0])); k++)
    {
        int opt = kOrder[k];
        if ((opt == 1 && !TOPBAR_DATE) || (opt == 2 && !TOPBAR_PERCENT)) continue;
        if (i-- == 0) return opt;
    }
    return -1;
}

// Icon of row "i"
static int IconOf(int i)
{
    switch (i < SETTINGS_BASE_COUNT ? OptionOf(i) : -1)
    {
    case 0:  return MI_CLOCK;
    case 1:  return MI_CALENDAR;
    case 2:  return MI_BATTERY;
    case 3: case 27: return MI_DROP;
    case 4:  return MI_SPARKLE;
    case 5:  return MI_IMAGE;
    case 6:  return MI_BUBBLES;
    case 7:  return MI_LAYERS;
    case 8:  return MI_SLEEP;
    case 9:  return MI_NOTE;
    case 10: return MI_VOLUME;
    case 11: return MI_MONITOR;
    case 12: return MI_FORWARD;
    case 13: return MI_TILES;
    case 14: return MI_CARD;
    case 15: return MI_KEYBOARD;
    case 16: return MI_FOCUS;
    case 17: case 23: return MI_CONTRAST;
    case 21: return MI_BORDER;
    case 22: return MI_SYNC;
    case 24: return MI_HEIGHT;
    case 25: return MI_GLASS;
    case 26: return MI_ROWS;
    case 18: case 19: return MI_TEXT;
    case 20: return MI_SLIDERS;
    }
    if (i == RenameRow())   return MI_PENCIL;
    if (i == PictureRow())  return MI_PROFILE;
    if (i == DeleteRow())   return MI_TRASH;
    if (i == SysInfoRow())  return MI_INFO;
    if (i == LicensesRow()) return MI_DOCUMENT;
    return MI_BAG;          // Game stores
}

// Sections: names, what is in them and icons
static const char* kSectionNames[SETTINGS_SECTIONS] = { "Appearance", "Top bar", "Sound", "Display", "Controls", "Profile and accounts", "About" };
static const char* kSectionSubs[SETTINGS_SECTIONS] = {
    "Colors, texts, background, game tiles and particles",
    "Time format and the windows of the icons",
    "Volume and sound packs",
    "Resolution, frame rate and screen saver",
    "Hold to repeat and button hints",
    "Name, picture, Steam and Epic Games",
    "System info and licenses" };
static const int kSectionIcons[SETTINGS_SECTIONS] = { MI_DROP, MI_CLOCK, MI_VOLUME, MI_MONITOR, MI_GAMEPAD, MI_PROFILE, MI_INFO };

// Rows of a section: first .. last
static int FirstRow(int section) { return SettingsSectionFirst(section); }
static int LastRow(int section) { return (section + 1 < SETTINGS_SECTIONS ? SettingsSectionFirst(section + 1) : SettingsCount()) - 1; }

// Scroll position that shows row "sel" of its section, and the largest one of a section
static float ScrollFor(int sel, float scroll)
{
    const int first = FirstRow(SettingsSectionOf(sel));
    return ListScrollTarget(sel - first, scroll, GetSettingsRowRect(first, 0.0f).height, [first](int i) { return GetSettingsRowRect(first + i, 0.0f).y; });
}
static float MaxScroll(int section) { return ScrollFor(LastRow(section), 0.0f); }

// 1 = well inside the visible part of the list, fading to 0 before the ends of the scroll bar
static float Visibility(Rectangle r) { return ListRowFade(r.y, r.y + r.height); }

// Slider of the volume, dim background, window border and row height rows: x = left end, width = length (the value has its place right of it)
static bool IsSlider(int i)
{
    int opt = i < SETTINGS_BASE_COUNT ? OptionOf(i) : -1;
    return opt == 10 || opt == 17 || opt == 21 || opt == 24;
}
// Place of the window border slider: 0 (1 px) .. kBorderSteps (POPUP_BORDER_MAX)
static const int kBorderSteps = (int)((POPUP_BORDER_MAX - 1.0f) / POPUP_BORDER_STEP + 0.5f);
static int BorderStep(const Settings& s) { return (int)((GetPopupBorder(s) - 1.0f) / POPUP_BORDER_STEP + 0.5f); }

// Place of the row height slider: 0 (SETTINGS_ROW_H_MIN) .. kRowSteps (SETTINGS_ROW_H_MAX)
static const int kRowSteps = (int)((SETTINGS_ROW_H_MAX - SETTINGS_ROW_H_MIN) / SETTINGS_ROW_H_STEP + 0.5f);
static int RowStep(const Settings& s) { return (int)((GetSettingsRowH(s) - SETTINGS_ROW_H_MIN) / SETTINGS_ROW_H_STEP + 0.5f); }

// The widest value of the option keeps its place on the right, so the slider does not move when the value changes
static Rectangle SliderRect(Rectangle row, int opt)
{
    const float w = 220.0f, gap = 18.0f;
    const int   size = GetRowStyle(row.height).value;
    float valueW = 0.0f;
    if (opt == 24)      // Row height: two digits
    {
        for (int i = 0; i <= kRowSteps; i++)
        {
            const char* text = TextFormat("%g", SETTINGS_ROW_H_MIN + i * SETTINGS_ROW_H_STEP);
            valueW = fmaxf(valueW, UiInkRight(text, size) - UiInkLeft(text, size));
        }
    }
    else valueW = UiInkRight("100%", size) - UiInkLeft("100%", size);       // The others: the same place in the whole section
    float right = roundf(row.x + row.width - SETTINGS_ROW_PAD - valueW - gap);
    return Rectangle{ right - w, row.y, w, row.height };
}

// New value of the slider row (0 .. max) after a step with the arrows or a click on it, -1 = nothing changes
static int SliderValue(const App& app, const Frame& f, int value, int max, int dir)
{
    int v = value + dir;
    if (MouseClicked())
    {
        Rectangle s = SliderRect(GetSettingsRowRect(app.settingsSel, app.settingsScroll), OptionOf(app.settingsSel));
        if (f.mouse.x < s.x) return -1;
        v = (int)roundf((f.mouse.x - s.x - 8.0f) / (s.width - 16.0f) * max);
    }
    v = v < 0 ? 0 : v > max ? max : v;
    return v == value ? -1 : v;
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
        snprintf(app.toastText, sizeof(app.toastText), "%s disconnected", GetStore(s)->Name());
        app.toastTimer = 2.0f;
    }
    else
    {
        PlayUiSound(SND_WARNING);
        app.disconnectStore = s;    // Ask for a second press first
        app.disconnectTimer = 3.0f;
    }
}

// Menu texts: 0 = auto, 1 = color of the game, 2 = white
static int MenuTexts(const Settings& s) { return s.autoMenuTexts ? 0 : s.whiteMenuTexts ? 2 : 1; }

// On / off switch of an option: 1 = on, 0 = off, -1 = not a switch
static int ToggleOf(const Settings& s, int opt)
{
    switch (opt)
    {
    case 1:  return s.showDate ? 1 : 0;
    case 2:  return s.hideBatteryPercent ? 0 : 1;
    case 4:  return s.animatedColors ? 1 : 0;
    case 7:  return s.noParallax ? 0 : 1;
    case 9:  return s.muted ? 0 : 1;
    case 12: return s.noNavRepeat ? 0 : 1;
    case 14: return s.hideInfoCards ? 0 : 1;
    case 15: return s.hideHints ? 0 : 1;
    case 23: return s.noHintStrip ? 0 : 1;
    case 18: return s.coloredTexts ? 1 : 0;
    case 25: return s.solidRows ? 0 : 1;
    case 26: return s.clearRows ? 0 : 1;
    case 27: return s.whiteTopBar ? 0 : 1;
    }
    return -1;
}

// Sound of a changed option: switched on, off, a step of a slider (higher = more) or another choice
static void PlayRowSound(const App& app, int opt)
{
    int on = ToggleOf(app.settings, opt);
    if (opt == 10)      PlayUiSound(SND_SLIDER, SliderPitch(app.settings.volume / 10.0f));
    else if (opt == 17) PlayUiSound(SND_SLIDER, SliderPitch(GetPopupDim(app.settings) / 100.0f));
    else if (opt == 21) PlayUiSound(SND_SLIDER, SliderPitch(BorderStep(app.settings) / (float)kBorderSteps));
    else if (opt == 24) PlayUiSound(SND_SLIDER, SliderPitch(RowStep(app.settings) / (float)kRowSteps));
    else                PlayUiSound(on < 0 ? SND_TOGGLE : on ? SND_ON : SND_OFF);
}

// ----- Back arrow in the top left corner -----
// Highlighted with UP from the first row, or the mouse. It looks like the icons of the top bar, with the same focus.
static const float kBackR = TOPBAR_AVATAR_SIZE / 2.0f;      // As big as the circles of the top bar
// Mirrors the top bar: the same middle line as its clock and icons, the tip of the arrow as far from the left edge as the clock is from
// the right one (60 px). The tip is 9 px left of the middle of the icon.
static Vector2 BackCenter(void) { return Vector2{ 60.0f + 9.0f, roundf(roundf(TOPBAR_CY - UiCapMiddle(28)) + UiCapTop(28) + UiCapHeight(28) / 2.0f - kBackR) + kBackR }; }
static bool gBackSel = false;

bool BackSelected(void) { return gBackSel; }
void UnselectBack(void)
{
    if (gBackSel) PlayUiSound(SND_MOVE);
    gBackSel = false;
}
const char* BackHints(const char* hints) { return gBackSel ? "[v] Down    [ENTER] / [ESC] Back" : hints; }

static void SelectBack(void)
{
    if (!gBackSel) PlayUiSound(SND_MOVE);
    gBackSel = true;
}

bool UpdateBackButton(const Frame& f, bool& up, bool& down, bool atTop)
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

    if (gBackSel && down) { UnselectBack(); down = false; }     // To the row that was highlighted before
    else if (!gBackSel && atTop && (IsKeyPressed(KEY_UP) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP)))) SelectBack();    // A new press: a held UP stops at the first row
    if (gBackSel) up = false;

    bool back = clicked || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
    if (gBackSel && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)))) back = true;
    if (back) gBackSel = false;         // The next screen starts on its list
    return back;
}

void DrawBackButton(void)
{
    static float anim = 0.0f;
    static double last = 0.0;
    if (GetTime() - last > 0.25) anim = 0.0f;       // Not on the screen before: no rest of the old highlight
    last = GetTime();
    DrawTopBarButton(MI_BACK, BackCenter(), "Back", gBackSel, anim);
}

// List of the sections: ENTER opens one, ESC goes to the menu
static void UpdateSectionList(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);
    int  oldSel = app.settingsSection;
    bool up = NavUp(), down = NavDown();
    const bool back = UpdateBackButton(f, up, down, app.settingsSection == 0);
    if (up && app.settingsSection > 0) app.settingsSection--;
    if (down && app.settingsSection < SETTINGS_SECTIONS - 1) app.settingsSection++;

    bool open = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)));
    if (BackSelected()) open = false;
    for (int s = 0; s < SETTINGS_SECTIONS; s++)
        if (CheckCollisionPointRec(f.mouse, GetSettingsSectionRect(s)))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) { app.settingsSection = s; UnselectBack(); }
            if (MouseClicked()) { app.settingsSection = s; UnselectBack(); open = true; }
        }

    if (back)
    {
        PlayUiSound(SND_BACK);
        app.screen = SCREEN_MENU;
        app.fade = 1.0f;
    }
    else if (open)
    {
        PlayUiSound(SND_PAGE);
        app.settingsOpen = true;
        app.settingsSel = FirstRow(app.settingsSection);
        app.settingsScroll = 0.0f;
        app.fade = 1.0f;
    }
    else if (app.settingsSection != oldSel) PlayUiSound(SND_MOVE);
}

void OpenSettings(App& app)
{
    PlayUiSound(SND_PAGE);
    SoundScanPacks();           // For the "Sound pack" row
    app.settingsOpen = false;   // Starts with the list of the sections
    app.settingsSection = 0;
    app.screen = SCREEN_SETTINGS;
    app.fade = 1.0f;
}

void UpdateSettingsScreen(App& app, const Frame& f)
{
    if (!app.settingsOpen) { UpdateSectionList(app, f); return; }

    bool gamepad = IsGamepadAvailable(0);
    const int first = FirstRow(app.settingsSection), last = LastRow(app.settingsSection);

    // Move between the options
    bool up = NavUp();                  // Held arrows repeat
    bool down = NavDown();
    const bool back = UpdateBackButton(f, up, down, app.settingsSel == first);
    int  oldSel = app.settingsSel;
    if (up && app.settingsSel > first)  app.settingsSel--;
    if (down && app.settingsSel < last) app.settingsSel++;

    // Change the highlighted option (the direction only matters for the theme)
    int dir = 0;
    if (IsKeyPressed(KEY_LEFT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT))) dir = -1;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) ||
            IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)))) dir = 1;

    // Sliders: only the arrows move them (held ones keep moving)
    const bool left = NavLeft(), right = NavRight();
    if (IsSlider(app.settingsSel)) dir = left ? -1 : right ? 1 : 0;
    if (BackSelected()) dir = 0;

    // Mouse: hover highlights an option, click changes it (only fully visible rows)
    for (int i = first; i <= last; i++)
    {
        Rectangle rr = GetSettingsRowRect(i, app.settingsScroll);
        if (Visibility(rr) > 0.9f && CheckCollisionPointRec(f.mouse, rr))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) { app.settingsSel = i; UnselectBack(); }
            if (MouseClicked()) { app.settingsSel = i; UnselectBack(); dir = 1; }
        }
    }
    if (app.settingsSel != oldSel) PlayUiSound(SND_MOVE);

    // Scroll so the highlighted row is visible (smoothly), below the section title that stays on top
    float target = ScrollFor(app.settingsSel, app.settingsScroll);
    float oldScroll = app.settingsScroll;
    app.settingsScroll += (target - app.settingsScroll) * (1.0f - expf(-f.dt * 14.0f));
    if (fabsf(target - app.settingsScroll) < 0.2f) app.settingsScroll = target;
    ParticlesParallax(0.0f, app.settingsScroll - oldScroll);     // Particles follow the list a little

    // Back to the list of the sections
    if (back)
    {
        PlayUiSound(SND_BACK);
        app.settingsOpen = false;
        app.disconnectTimer = 0.0f;         // "Press again" does not wait for the next visit
        app.deleteProfileTimer = 0.0f;
        app.fade = 1.0f;
    }
    else if (dir > 0 && app.settingsSel == SysInfoRow())
    {
        PlayUiSound(SND_PAGE);
        OpenSysInfoScreen(app);
    }
    else if (dir != 0 && app.settingsSel == SysInfoRow()) { }    // LEFT: nothing
    else if (dir > 0 && app.settingsSel == LicensesRow())
    {
        PlayUiSound(SND_PAGE);
        OpenLicensesScreen(app);
    }
    else if (dir != 0 && app.settingsSel == LicensesRow()) { }   // LEFT: nothing
    else if (dir > 0 && app.settingsSel == RenameRow())
    {
        PlayUiSound(SND_PAGE);
        OpenRenameProfile(app);
    }
    else if (dir != 0 && app.settingsSel == RenameRow()) { }     // LEFT: nothing
    else if (dir > 0 && app.settingsSel == PictureRow())
    {
        PlayUiSound(SND_PAGE);
        OpenChangeAvatar(app);
    }
    else if (dir != 0 && app.settingsSel == PictureRow()) { }    // LEFT: nothing
    else if (dir > 0 && app.settingsSel == DeleteRow())
    {
        // Delete the profile: the first press asks, the second (within 3 s) deletes
        if (app.deleteProfileTimer > 0.0f)
        {
            PlayUiSound(SND_BACK);
            app.deleteProfileTimer = 0.0f;
            AppDeleteActiveProfile(app);
        }
        else
        {
            PlayUiSound(SND_WARNING);
            app.deleteProfileTimer = 3.0f;
        }
    }
    else if (dir != 0 && app.settingsSel == DeleteRow()) { }     // LEFT on the delete row: nothing
    else if (dir != 0 && app.settingsSel >= SETTINGS_BASE_COUNT)
    {
        if (dir > 0)
        {
            PressStoreRow(app, app.settingsSel - SETTINGS_BASE_COUNT);
        }
    }
    else if (dir != 0)
    {
        switch (OptionOf(app.settingsSel))
        {
        case 0:     // Time format: 24-hour <-> 12-hour (AM/PM)
            app.settings.use24h = !app.settings.use24h;
            break;

        case 1:     // Show / hide the date under the clock
            app.settings.showDate = !app.settings.showDate;
            break;

        case 2:     // Show / hide the battery percentage next to the battery icon
            app.settings.hideBatteryPercent = !app.settings.hideBatteryPercent;
            break;

        case 3:     // Color theme (saved in the profile)
            app.themeIndex = (app.themeIndex + dir + app.themeCount) % app.themeCount;
            AppSaveActive(app);
            break;

        case 4:     // Animated colors on / off
            app.settings.animatedColors = !app.settings.animatedColors;
            break;

        case 5:     // Background: game art <-> plain colors
            app.settings.plainBackground = !app.settings.plainBackground;
            break;

        case 6:     // Particles: bubbles -> rain -> snow -> off (LEFT goes back)
            app.settings.particleStyle = (unsigned char)((app.settings.particleStyle + dir + PARTICLE_STYLE_COUNT) % PARTICLE_STYLE_COUNT);
            break;

        case 7:     // Parallax on / off
            app.settings.noParallax = !app.settings.noParallax;
            break;

        case 8:     // Screen saver: off, 1, 2, 5, 10, 15, 30 minutes (LEFT goes back)
            app.settings.screenSaver = (unsigned char)((app.settings.screenSaver + dir + SCREEN_SAVER_OPTIONS) % SCREEN_SAVER_OPTIONS);
            break;

        case 9:     // UI sounds on / off
            app.settings.muted = !app.settings.muted;
            break;

        case 10:     // Volume 0..10: arrows, or a click on the slider
        {
            int v = SliderValue(app, f, app.settings.volume, 10, dir);
            if (v < 0) return;
            app.settings.volume = (unsigned char)v;
            break;
        }

        case 11:     // Resolution: window sizes that fit the monitor + fullscreen (LEFT goes back)
            app.settings.resolution = (unsigned char)NextResolution(app.settings.resolution, dir);
            ApplyDisplay(app.settings);
            break;

        case 22:     // Frame rate: V-Sync -> 60 FPS -> unlocked (LEFT goes back)
            app.settings.frameRate = (unsigned char)((app.settings.frameRate + dir + FRAME_RATE_COUNT) % FRAME_RATE_COUNT);
            break;

        case 12:     // Held arrows: repeat on / off
            app.settings.noNavRepeat = !app.settings.noNavRepeat;
            break;

        case 13:     // Game tiles: portrait covers <-> 16:9 store art
            app.settings.wideTiles = !app.settings.wideTiles;
            LibrarySetWideTiles(app, app.settings.wideTiles);
            break;

        case 14:     // Info cards under the buttons in the main menu: on / off
            app.settings.hideInfoCards = !app.settings.hideInfoCards;
            break;

        case 15:     // Button hints at the bottom of the screens: on / off
            app.settings.hideHints = !app.settings.hideHints;
            break;

        case 23:     // Dark strip behind the button hints: on / off
            app.settings.noHintStrip = !app.settings.noHintStrip;
            break;

        case 16:     // Ring around the focused thing: moving light <-> pulsing
            app.settings.focusPulse = !app.settings.focusPulse;
            break;

        case 17:     // Darker screen behind the windows of the top bar icons: 0 .. 100 %
        {
            int v = SliderValue(app, f, GetPopupDim(app.settings) / POPUP_DIM_STEP, 100 / POPUP_DIM_STEP, dir);
            if (v < 0) return;
            app.settings.popupDim = (unsigned char)(v * POPUP_DIM_STEP + 1);
            break;
        }

        case 18:     // Texts of the settings: color of the background <-> white
            app.settings.coloredTexts = !app.settings.coloredTexts;
            break;

        case 19:     // Texts of the main menu and game details: auto -> color of the game -> white (LEFT goes back)
        {
            int next = (MenuTexts(app.settings) + dir + 3) % 3;
            app.settings.autoMenuTexts = (next == 0);
            app.settings.whiteMenuTexts = (next == 2);
            break;
        }

        case 21:     // Line around the windows of the top bar icons
        {
            int v = SliderValue(app, f, BorderStep(app.settings), kBorderSteps, dir);
            if (v < 0) return;
            app.settings.popupBorder = (unsigned char)(v + 1);
            break;
        }

        case 25:     // Particles show through the rows of the settings: on / off
            app.settings.solidRows = !app.settings.solidRows;
            break;

        case 26:     // Background of the rows that are not highlighted: on / off
            app.settings.clearRows = !app.settings.clearRows;
            break;

        case 27:     // Top bar in the color of the game <-> white
            app.settings.whiteTopBar = !app.settings.whiteTopBar;
            break;

        case 24:     // Height of the rows of the settings and system info
        {
            int v = SliderValue(app, f, RowStep(app.settings), kRowSteps, dir);
            if (v < 0) return;
            app.settings.settingsRow = (unsigned char)(v + 1);
            break;
        }

        case 20:     // Sound pack: the folders in data/sounds (LEFT goes back)
        {
            SoundScanPacks();
            int n = SoundPackCount();
            if (n == 0) return;
            int cur = SoundPackIndex();
            int next = cur < 0 ? 0 : (cur + dir + n) % n;
            snprintf(app.settings.soundPack, sizeof(app.settings.soundPack), "%s", SoundPackName(next));
            SaveSettings(&app.settings);
            SoundApplySettings(&app.settings);
            PlayUiSound(SND_SELECT);            // How the new pack sounds
            return;
        }
        }
        SaveSettings(&app.settings);
        SoundApplySettings(&app.settings);     // So the click below already uses the new volume
        PlayRowSound(app, OptionOf(app.settingsSel));
    }
}

// DrawSelector and DrawToggle end 30 px before the right edge of a row, here it is SETTINGS_ROW_PAD
static Rectangle ControlRect(Rectangle row) { row.width += 30.0f - SETTINGS_ROW_PAD; return row; }

// Texts of a row: dark on a white highlight
static Color RowInk(bool sel, float vis) { return Fade(sel && FOCUS_WHITE ? Color{ 20, 20, 40, 255 } : UiTextInk(), vis); }

// Box of a row with its focus ring, icon and two lines of text. The second line is cut before subEnd
static void DrawRow(Rectangle rr, int id, bool sel, float vis, float dt, int icon, const char* label, const char* sub, int subEnd)
{
    // Focus ring (or the old pulsing glow) around the highlighted row
    const float radius = 0.1f * rr.height;          // Round corners, the ring follows them
    static float focusAnim[256] = { 0 };            // The see-through highlight fades, the white one jumps with its text
    float focus = ButtonFocus(focusAnim[id % 256], sel, dt);
    if (FOCUS_WHITE) focus = sel ? 1.0f : 0.0f;
    DrawRowBox(rr, radius, focus, vis);

    const RowStyle st = GetRowStyle(rr.height);
    const int textX = (int)rr.x + st.textX;
    if (SETTINGS_ICONS)                             // Like the texts: white or in the color of the background
    {
        DrawMenuIcon(icon, Vector2{ rr.x + st.iconX, rr.y + rr.height / 2.0f }, st.icon, RowInk(sel, vis));
    }
    UiTextEdge(label, (float)textX, (int)rr.y + st.labelY, st.label, RowInk(sel, vis));
    Color dimColor = sel && FOCUS_WHITE ? Fade(Color{ 70, 70, 100, 255 }, vis) : Fade(UiTextInkSmall(), 0.6f * vis);
    UiTextEdge(UiCutText(sub, st.sub, subEnd - 20 - textX).c_str(), (float)textX, (int)rr.y + st.subY, st.sub, dimColor);
}

// Title above the rows: the only one of the screen
static void DrawListTitle(const char* title)
{
    UiTextEdge(title, GetSettingsSectionRect(0).x, (int)(SETTINGS_LIST_TOP + SECTION_TITLE_Y), 17, Fade(UiTextInk(), 0.65f));
}

void DrawSettingsScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, SETTINGS_SHADE));
    DrawBackButton();

    if (!app.settingsOpen)
    {
        DrawListTitle("SETTINGS");
        for (int s = 0; s < SETTINGS_SECTIONS; s++)
        {
            Rectangle rr = GetSettingsSectionRect(s);
            bool      sel = (s == app.settingsSection && !BackSelected());
            const int id = 200 + s;                 // Its own fades, not those of the options
            DrawRow(rr, id, sel, 1.0f, f.dt, kSectionIcons[s], kSectionNames[s], kSectionSubs[s], (int)(rr.x + rr.width) - 50);
            DrawSelector(ControlRect(rr), "", -1, -1, sel, 1.0f, id, (float)GetRowStyle(rr.height).value);
        }
        DrawBottomHints(BackHints("[^][v] Move    [ENTER] Open    [ESC] Back"));
        DrawToast(app.toastText, app.toastTimer);
        return;
    }

    // Texts of the options (the time format row shows the current time as a preview)
    struct tm tmInfo = GetLocalTime();
    char nowText[48];
    snprintf(nowText, sizeof(nowText), "Now: %s", FormatClock(&tmInfo, app.settings.use24h));

    char themeValue[48];
    snprintf(themeValue, sizeof(themeValue), "%s", app.themes[app.themeIndex].name);

    for (int i = FirstRow(app.settingsSection); i <= LastRow(app.settingsSection); i++)
    {
        Rectangle rr = GetSettingsRowRect(i, app.settingsScroll);
        float     vis = Visibility(rr);                  // Rows scrolling out fade away
        if (vis <= 0.0f) continue;

        bool      sel = (i == app.settingsSel && !BackSelected());
        Color     mainColor = RowInk(sel, vis);

        char label[64], sub[160], value[128];
        const int toggle = i < SETTINGS_BASE_COUNT ? ToggleOf(app.settings, OptionOf(i)) : -1;     // 0 / 1: an on / off switch is drawn instead of the value text
        int  choice = -1, choices = 0;      // Several choices: arrows + dots (DrawSelector)
        float slider = -1.0f;               // 0 .. 1: a slider left of the value
        switch (i < SETTINGS_BASE_COUNT ? OptionOf(i) : -1)
        {
        case 0:
            snprintf(label, sizeof(label), "Time format");
            snprintf(sub, sizeof(sub), "%s", nowText);
            snprintf(value, sizeof(value), "%s", app.settings.use24h ? "24-hour" : "12-hour (AM/PM)");
            break;
        case 1:
            snprintf(label, sizeof(label), "Show date");
            snprintf(sub, sizeof(sub), "Date under the clock in the top bar");
            value[0] = 0;
            break;
        case 2:
            snprintf(label, sizeof(label), "Battery percentage");
            snprintf(sub, sizeof(sub), "Percent next to the battery icon (laptops only)");
            value[0] = 0;
            break;
        case 3:
            snprintf(label, sizeof(label), "Color theme");
            snprintf(sub, sizeof(sub), "Background of the launcher");
            snprintf(value, sizeof(value), "%s", themeValue);
            choice = app.themeIndex; choices = app.themeCount;
            break;
        case 4:
            snprintf(label, sizeof(label), "Animated colors");
            snprintf(sub, sizeof(sub), "Background colors slowly change over time");
            value[0] = 0;
            break;
        case 5:
            snprintf(label, sizeof(label), "Background");
            snprintf(sub, sizeof(sub), "Behind the menu and game details");
            snprintf(value, sizeof(value), "%s", app.settings.plainBackground ? "Colors only" : "Game art");
            break;
        case 6:
        {
            static const char* names[PARTICLE_STYLE_COUNT] = { "Bubbles", "Rain", "Snow", "Off" };
            int style = app.settings.particleStyle < PARTICLE_STYLE_COUNT ? app.settings.particleStyle : 0;
            snprintf(label, sizeof(label), "Particles");
            snprintf(sub, sizeof(sub), "Little things moving over the background");
            snprintf(value, sizeof(value), "%s", names[style]);
            choice = style; choices = PARTICLE_STYLE_COUNT;
        } break;
        case 7:
            snprintf(label, sizeof(label), "Parallax");
            snprintf(sub, sizeof(sub), "Particles move a little with the scrolling, like a 3D depth");
            value[0] = 0;
            break;
        case 8:
            snprintf(label, sizeof(label), "Screen saver");
            snprintf(sub, sizeof(sub), "Black screen when nothing is pressed, protects OLED screens");
            if (kScreenSaverMinutes[app.settings.screenSaver] == 0) snprintf(value, sizeof(value), "Off");
            else snprintf(value, sizeof(value), "%d min", kScreenSaverMinutes[app.settings.screenSaver]);
            choice = app.settings.screenSaver; choices = SCREEN_SAVER_OPTIONS;
            break;
        case 9:
            snprintf(label, sizeof(label), "Sounds");
            snprintf(sub, sizeof(sub), "Clicks and effects of the launcher");
            value[0] = 0;
            break;
        case 10:
            snprintf(label, sizeof(label), "Volume");
            snprintf(sub, sizeof(sub), "%s", app.settings.muted ? "Sounds are off" : "Loudness of the launcher sounds");
            snprintf(value, sizeof(value), "%d%%", app.settings.volume * 10);
            slider = app.settings.volume / 10.0f;
            break;
        case 11:
        {
            char res[48];
            ResolutionName(app.settings.resolution, res, sizeof(res));
            snprintf(label, sizeof(label), "Resolution");
            snprintf(sub, sizeof(sub), "Size of the window, or fullscreen (also F11)");
            snprintf(value, sizeof(value), "%s", res);
            choice = app.settings.resolution; choices = RESOLUTION_COUNT;
        } break;
        case 22:
        {
            static const char* names[FRAME_RATE_COUNT] = { "V-Sync", "60 FPS", "Unlocked" };
            snprintf(label, sizeof(label), "Frame rate");
            if (app.settings.frameRate == FRAME_VSYNC) snprintf(sub, sizeof(sub), "Smoothest, the same as the monitor (%d Hz)", GetMonitorRefreshRate(GetCurrentMonitor()));
            else if (app.settings.frameRate == FRAME_60) snprintf(sub, sizeof(sub), "Always 60 frames per second");
            else snprintf(sub, sizeof(sub), "No limit, uses more power (now %d FPS)", GetFPS());
            snprintf(value, sizeof(value), "%s", names[app.settings.frameRate]);
            choice = app.settings.frameRate; choices = FRAME_RATE_COUNT;
        } break;
        case 12:
            snprintf(label, sizeof(label), "Hold to repeat");
            snprintf(sub, sizeof(sub), "Holding an arrow keeps moving through games, settings and menus");
            value[0] = 0;
            break;
        case 13:
            snprintf(label, sizeof(label), "Game tiles");
            snprintf(sub, sizeof(sub), "Shape of the games in the main menu");
            snprintf(value, sizeof(value), "%s", app.settings.wideTiles ? "Wide 16:9" : "Portrait");
            choice = app.settings.wideTiles ? 1 : 0; choices = 2;
            break;
        case 14:
            snprintf(label, sizeof(label), "Info cards");
            snprintf(sub, sizeof(sub), "Play time, status and favorite under the game in the main menu");
            value[0] = 0;
            break;
        case 15:
            snprintf(label, sizeof(label), "Button hints");
            snprintf(sub, sizeof(sub), "Keys and buttons at the bottom of the screens");
            value[0] = 0;
            break;
        case 23:
            snprintf(label, sizeof(label), "Hints background");
            snprintf(sub, sizeof(sub), "%s", app.settings.hideHints ? "Button hints are off" : "Dark strip behind the button hints");
            value[0] = 0;
            break;
        case 16:
            snprintf(label, sizeof(label), "Focus style");
            snprintf(sub, sizeof(sub), "The line around the selected thing");
            snprintf(value, sizeof(value), "%s", app.settings.focusPulse ? "Pulsing" : "Moving light");
            choice = app.settings.focusPulse ? 1 : 0; choices = 2;
            break;
        case 17:
            snprintf(label, sizeof(label), "Dim background");
            snprintf(sub, sizeof(sub), "Darker screen behind the top bar windows");
            snprintf(value, sizeof(value), "%d%%", GetPopupDim(app.settings));
            slider = GetPopupDim(app.settings) / 100.0f;
            break;
        case 18:
            snprintf(label, sizeof(label), "Colored texts in settings");
            snprintf(sub, sizeof(sub), "In the color of the background, off = white");
            value[0] = 0;
            break;
        case 19:
        {
            static const char* names[3] = { "Auto", "Color", "White" };
            static const char* subs[3] = { "Color of the game, white where it would blend in", "Always in the color of the game", "Always white" };
            choice = MenuTexts(app.settings); choices = 3;
            snprintf(label, sizeof(label), "Menu texts");
            snprintf(sub, sizeof(sub), "%s", subs[choice]);
            snprintf(value, sizeof(value), "%s", names[choice]);
        } break;
        case 21:
            snprintf(label, sizeof(label), "Window border");
            snprintf(sub, sizeof(sub), "Line around top bar windows, in pixels");
            snprintf(value, sizeof(value), "%g", GetPopupBorder(app.settings));
            slider = BorderStep(app.settings) / (float)kBorderSteps;
            break;
        case 25:
            snprintf(label, sizeof(label), "Transparent rows");
            snprintf(sub, sizeof(sub), "Particles show through the rows in the settings");
            value[0] = 0;
            break;
        case 26:
            snprintf(label, sizeof(label), "Row background");
            snprintf(sub, sizeof(sub), "Off = only the selected row has a color");
            value[0] = 0;
            break;
        case 27:
            snprintf(label, sizeof(label), "Colored top bar");
            snprintf(sub, sizeof(sub), "Icons and clock in the color of the game, off = white");
            value[0] = 0;
            break;
        case 24:
            snprintf(label, sizeof(label), "Row height");
            snprintf(sub, sizeof(sub), "Height of the rows in the settings, in pixels");
            snprintf(value, sizeof(value), "%g", GetSettingsRowH(app.settings));
            slider = RowStep(app.settings) / (float)kRowSteps;
            break;
        case 20:
            snprintf(label, sizeof(label), "Sound pack");
            snprintf(sub, sizeof(sub), "Folders with sounds in data/sounds");
            snprintf(value, sizeof(value), "%s", SoundPackCount() > 0 ? SoundPackName(SoundPackIndex()) : "None found");
            if (value[0] >= 'a' && value[0] <= 'z') value[0] -= 'a' - 'A';
            choice = SoundPackIndex(); choices = SoundPackCount();
            break;
        default:
        if (i == SysInfoRow())
        {
            snprintf(label, sizeof(label), "System info");
            snprintf(sub, sizeof(sub), "Processor, graphics, memory, Windows and display");
            snprintf(value, sizeof(value), "Show  >");
        }
        else if (i == LicensesRow())
        {
            snprintf(label, sizeof(label), "Licenses");
            snprintf(sub, sizeof(sub), "Libraries, icons and pictures used by the launcher");
            snprintf(value, sizeof(value), "Show  >");
        }
        else if (i == RenameRow())
        {
            snprintf(label, sizeof(label), "Profile name");
            snprintf(sub, sizeof(sub), "Shown on \"Who's playing?\" and in the top bar");
            snprintf(value, sizeof(value), "%s  >", app.activeProfile >= 0 ? app.profiles[app.activeProfile].name : "");
        }
        else if (i == PictureRow())
        {
            snprintf(label, sizeof(label), "Profile picture");
            snprintf(sub, sizeof(sub), "A color with the first letter, or a generated picture");
            snprintf(value, sizeof(value), "Change  >");
        }
        else if (i == DeleteRow())
        {
            snprintf(label, sizeof(label), "Delete profile");
            snprintf(sub, sizeof(sub), "Removes %s with its store logins and favorites", app.activeProfile >= 0 ? app.profiles[app.activeProfile].name : "this profile");
            snprintf(value, sizeof(value), "%s", app.deleteProfileTimer > 0.0f ? "Press again to delete" : "Delete  >");
        }
        else
        {
            int               s = i - SETTINGS_BASE_COUNT;
            const GameStore*  store = GetStore(s);
            const StoreState& st = app.stores[s];

            snprintf(label, sizeof(label), "%s account", store->Name());

            if (st.error[0] != '\0')     snprintf(sub, sizeof(sub), "%s", st.error);
            else if (st.syncing)         snprintf(sub, sizeof(sub), "Updating your %s library...", store->Name());
            else if (st.account.connected) snprintf(sub, sizeof(sub), "Your %s library and covers are in the menu", store->Name());
            else                         snprintf(sub, sizeof(sub), "Show your %s library and covers in the menu", store->Name());

            if (st.connecting)              snprintf(value, sizeof(value), "Connecting...");
            else if (!st.account.connected) snprintf(value, sizeof(value), "Connect  >");
            else if (app.disconnectStore == s && app.disconnectTimer > 0.0f) snprintf(value, sizeof(value), "Press again to disconnect");
            else snprintf(value, sizeof(value), "%s  -  %d games", st.account.displayName.c_str(), (int)st.games.size());
        } break;
        }

        // "...  >": a row that opens something; the ">" becomes the drawn arrow (DrawSelector, no dots)
        size_t valueLen = strlen(value);
        bool   link = valueLen >= 3 && strcmp(value + valueLen - 3, "  >") == 0;
        if (link) value[valueLen - 3] = 0;
        const RowStyle st = GetRowStyle(rr.height);
        int valueW = UiMeasure(value, st.value);
        // The second line never runs into a long value (name of an account)
        const int subEnd = slider >= 0.0f ? (int)SliderRect(rr, OptionOf(i)).x : (int)(rr.x + rr.width - SETTINGS_ROW_PAD) - valueW;
        DrawRow(rr, i, sel, vis, f.dt, IconOf(i), label, sub, subEnd);
        if (choices > 0 || link) DrawSelector(ControlRect(rr), value, choice, link ? -1 : choices, sel, vis, i, (float)st.value);
        else
            UiTextRight(value, rr.x + rr.width - SETTINGS_ROW_PAD, rr.y + rr.height / 2.0f, st.value, mainColor);
        if (toggle >= 0) DrawToggle(ControlRect(rr), toggle == 1, sel, vis, i, UiTextInk(), st.scale);      // White like the texts
        if (slider >= 0.0f)
        {
            Rectangle s = SliderRect(rr, OptionOf(i));
            DrawSlider(s.x, s.x + s.width, rr.y + rr.height / 2.0f, slider, OptionOf(i) == 10 && app.settings.muted, vis, i, UiTextInk());
        }
    }

    // Title of the section: stays on top while its rows scroll
    char title[48];
    snprintf(title, sizeof(title), "%s", kSectionNames[app.settingsSection]);
    for (char* c = title; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 'a' - 'A';
    DrawListTitle(title);

    // Scroll bar next to the list when it is longer than the screen (like the licenses)
    DrawScrollBar(SCROLLBAR_X, SCROLLBAR_TOP, SETTINGS_LIST_BOTTOM, SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP,
        MaxScroll(app.settingsSection) + SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP, app.settingsScroll);

    DrawBottomHints(BackHints("[^][v] Move    [ENTER] / [<][>] Change    [ESC] Back"));

    DrawToast(app.toastText, app.toastTimer);
}
