// Right side of the top bar: sound, Wi-Fi, battery (laptops), clock (+ date). Shared by the main menu
// (MENU_STYLE 1) and the profile select, so the clock stays in the same place between them.

#include "ui/widgets/topbar.h"
#include "ui/language.h"
#include "core/storage.h"
#include "platform/platform.h"
#include "util/timeutil.h"
#include "ui/draw/menu_icons.h"
#include "ui/draw/ui.h"
#include "ui/widgets/avatars.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <chrono>
#include <future>

namespace {

// ------------------------------------------------------------------------------------
// System state (battery, network), read now and then: it changes slowly
// ------------------------------------------------------------------------------------

struct BatteryInfo { bool present; int percent; bool charging; int minutes; bool filling; };

// Time left from the power that flows out of (into) the battery. The power jumps with what the PC does,
// so it is averaged over about a minute; it starts again when the charger is plugged in or out.
// The charging power climbs for a while after plugging in: no time until it settles, only "filling"
void UpdateBatteryTime(BatteryInfo& info, double time)
{
    static float  average = 0.0f;
    static double last = 0.0, started = 0.0;
    static bool   first = true;                 // Start of the launcher: the charger was plugged in before
    const double  settle = 30.0;
    const bool    launch = first;
    first = false;
    float energy = 0.0f, full = 0.0f, power = 0.0f;
    info.minutes = -1;
    info.filling = false;
    if (!info.present || !GetBatteryPower(energy, full, power) || power == 0.0f || (power > 0.0f) != info.charging)
    {
        average = 0.0f;                         // Full, or the charger was plugged in / out just now
        return;
    }
    if (average == 0.0f || (average > 0.0f) != (power > 0.0f))
    {
        average = power;
        started = launch ? time - settle : time;
    }
    else if (power > 0.0f && time - started < settle) average = power;      // Not averaged while it climbs
    else average += (power - average) * (1.0f - expf(-(float)(time - last) / 60.0f));
    last = time;

    info.filling = average > 0.0f;
    if (info.filling && time - started < settle) return;
    float minutes = (info.filling ? full - energy : energy) / fabsf(average) * 60.0f;
    if (minutes < 0.0f || minutes > 24.0f * 60.0f) return;      // Nonsense (almost no power)
    info.minutes = minutes < 1.0f ? 1 : minutes < 60.0f ? (int)(minutes + 0.5f) : (int)(minutes / 5.0f + 0.5f) * 5;    // From an hour up in steps of 5
}

// Reads the battery state at most once per 5 seconds
BatteryInfo GetBattery(double time)
{
    static BatteryInfo info = { false, 0, false, -1, false };
    static double      lastRead = -100.0;
    if (time - lastRead >= 5.0 || time < lastRead)
    {
        lastRead = time;
        info.present = GetBatteryStatus(info.percent, info.charging);
        UpdateBatteryTime(info, time);
    }
    return info;
}

// Network state and Wi-Fi signal, read on a worker thread every 5 seconds (the Windows calls can take a moment)
struct NetInfo { NetState state = NET_NONE; int signal = -1; std::string name; };

// State of the network. It is read every 5 seconds on another thread, because Windows can take long.
NetInfo GetNet(double time)
{
    static NetInfo              info;
    static std::future<NetInfo> pending;
    static double                lastStart = -100.0;
    if (pending.valid() && pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        info = pending.get();
    if (!pending.valid() && (time - lastStart >= 5.0 || time < lastStart))
    {
        lastStart = time;
        pending = std::async(std::launch::async, []() {
            NetInfo n;
            n.state = GetNetworkStatus();
            if (n.state == NET_WIFI) n.signal = GetWifiSignal(&n.name);
            return n;
        });
    }
    NetInfo now = info;
    if (WIFI_SIMULATED) ApplyWifiState(now.state, now.signal, now.name);
    return now;
}

// ------------------------------------------------------------------------------------
// PNG icons (data/icons/ui), loaded the first time they are drawn. The empty border around
// the picture is cut off (found from the pixels), so "h" is the height of the visible part.
// They are drawn much smaller than the file: mipmaps keep them smooth.
// ------------------------------------------------------------------------------------

struct CroppedIcon { Texture2D tex = { 0 }; Rectangle src = { 0 }; bool tried = false; };

// Loads an icon and finds where its picture really is, without the empty edges.
void LoadCroppedIcon(CroppedIcon& ic, const char* path)
{
    if (ic.tried) return;
    ic.tried = true;
    Image img = LoadImage(path);
    if (img.data == NULL) return;

    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    const unsigned char* px = (const unsigned char*)img.data;
    int x0 = img.width, y0 = img.height, x1 = -1, y1 = -1;
    for (int y = 0; y < img.height; y++)
        for (int x = 0; x < img.width; x++)
            if (px[(y * img.width + x) * 4 + 3] > 0)
            {
                if (x < x0) x0 = x;
                if (y < y0) y0 = y;
                if (x > x1) x1 = x;
                if (y > y1) y1 = y;
            }
    if (x1 >= x0)
    {
        ic.src = Rectangle{ (float)x0, (float)y0, (float)(x1 - x0 + 1), (float)(y1 - y0 + 1) };
        ic.tex = LoadTextureFromImage(img);
        GenTextureMipmaps(&ic.tex);
        SetTextureFilter(ic.tex, TEXTURE_FILTER_TRILINEAR);
    }
    UnloadImage(img);
}

// Draws the icon with its right edge at "right", centered on "centerY". Returns its left edge.
float DrawCroppedIcon(CroppedIcon& ic, const char* path, float right, float centerY, float h, Color tint)
{
    LoadCroppedIcon(ic, path);
    if (ic.tex.id == 0) return right;               // Missing file: nothing drawn
    // Whole pixels (left, right, width), so the gaps between the icons come out exact
    float w = 2.0f * roundf(ic.src.width * h / ic.src.height / 2.0f);   // Even: centered exactly in the 36 px highlight
    right = roundf(right);
    DrawTexturePro(ic.tex, ic.src, Rectangle{ right - w, centerY - h / 2.0f, w, h }, Vector2{ 0, 0 }, 0.0f, tint);
    return right - w;
}

// Draws a variant of an icon (a PNG of the same size: fewer Wi-Fi arcs, another battery bar...) exactly
// where and as big as the normal icon would be: the part the normal icon shows is cut out of the variant,
// so an icon with less in it is never moved or scaled up. Missing variant: the normal icon.
float DrawIconVariant(CroppedIcon& base, const char* basePath, CroppedIcon& var, const char* varPath,
                      float right, float centerY, float h, Color tint)
{
    LoadCroppedIcon(base, basePath);
    LoadCroppedIcon(var, varPath);
    if (var.tex.id == 0 || base.tex.id == 0 || var.tex.width != base.tex.width || var.tex.height != base.tex.height)
        return DrawCroppedIcon(base, basePath, right, centerY, h, tint);
    float w = 2.0f * roundf(base.src.width * h / base.src.height / 2.0f);
    right = roundf(right);
    const float more = fmaxf(var.src.x + var.src.width - base.src.x - base.src.width, 0.0f);     // The X of the speaker goes a bit further right
    Rectangle src = base.src;
    src.width += more;
    DrawTexturePro(var.tex, src, Rectangle{ right - w, centerY - h / 2.0f, w * src.width / base.src.width, h }, Vector2{ 0, 0 }, 0.0f, tint);
    return right - w;
}

// Width of a PNG icon drawn "h" tall (whole pixels, as DrawCroppedIcon draws it), 0 = missing
float CroppedIconWidth(CroppedIcon& ic, const char* path, float h)
{
    LoadCroppedIcon(ic, path);
    return ic.tex.id != 0 ? 2.0f * roundf(ic.src.width * h / ic.src.height / 2.0f) : 0.0f;
}

CroppedIcon gBatteryIcon, gWifiIcon, gSoundIcon, gSoundLowIcon, gSoundZeroIcon, gSoundMutedIcon;
CroppedIcon gBatteryLevelIcon[5];
CroppedIcon gWifiVariantIcon[4];
const char* kWifiVariantPaths[4] = { WIFI_0_ICON_PATH, WIFI_1_ICON_PATH, WIFI_2_ICON_PATH, WIFI_OFF_ICON_PATH };
const char* kBatteryLevelPaths[5] = { BATTERY_0_ICON_PATH, BATTERY_1_ICON_PATH, BATTERY_2_ICON_PATH,
                                      BATTERY_3_ICON_PATH, BATTERY_4_ICON_PATH };

// Where the status items were drawn last frame (for the mouse and the profile screen)
bool      gShown[STATUS_COUNT];
bool      gOnlyState = false;           // Control center on: only the clock is shown, nothing can be focused
Rectangle gItem[STATUS_COUNT];          // Visible part (icon / digits)

float     gMid = 0.0f;                  // Vertical middle of the items

// Smooth white disc or ring: raylib draws shapes without antialiasing (hard pixel steps), so they are
// made once on the CPU, 256 px big with soft edges, mipmapped and drawn scaled down. "inner" is the
// hole of a ring as a part of the outer radius (0 = full disc).
Texture2D SoftCircleTexture(float inner)
{
    const int   S = 256;
    const float R = S / 2.0f, Rin = R * inner;
    Image img = GenImageColor(S, S, Color{ 255, 255, 255, 0 });
    Color* px = (Color*)img.data;
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++)
        {
            float d = sqrtf((x + 0.5f - R) * (x + 0.5f - R) + (y + 0.5f - R) * (y + 0.5f - R));
            float a = fminf(fmaxf(R - d, 0.0f), 1.0f);                              // Outer edge
            if (inner > 0.0f) a *= fminf(fmaxf(d - Rin + 0.5f, 0.0f), 1.0f);    // Inner edge
            px[y * S + x].a = (unsigned char)(a * 255.0f + 0.5f);
        }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    return t;
}

// Draws a soft circle texture with its center at "c", "r" = outer radius (UI px)
void DrawSoftCircle(Texture2D t, Vector2 c, float r, Color tint)
{
    DrawTexturePro(t, Rectangle{ 0, 0, (float)t.width, (float)t.height }, Rectangle{ c.x - r, c.y - r, 2.0f * r, 2.0f * r },
        Vector2{ 0, 0 }, 0.0f, tint);
}

// Highlight around a focused item, centered on the top bar row. Every icon gets the
// same square (its slot), the clock one is as wide as the time.
const float HL_SIZE = 36.0f;            // Highlight height (icons: a square)
const float HL_PAD_X = 9.0f;            // Clock highlight: space left and right of the digits (+1 on the left:
                                        // the first digit starts with a soft, almost invisible pixel column)

float gCircle = HL_SIZE;                // The circles of the icons now: bigger with Icon background (TOPBAR_DISC_SIZE)

// Place of the highlight around an item of the top bar.
Rectangle HighlightRect(int item)
{
    Rectangle r = gItem[item];
    float top = roundf(gMid - HL_SIZE / 2.0f);
    if (item == STATUS_CLOCK)
    {
        float x0 = roundf(r.x - HL_PAD_X) + 1.0f, x1 = roundf(r.x + r.width + HL_PAD_X);
        return Rectangle{ x0, top, x1 - x0, HL_SIZE };
    }
    float w = fmaxf(gCircle, r.width);
    return Rectangle{ roundf(r.x + r.width / 2.0f - w / 2.0f), roundf(gMid - gCircle / 2.0f), w, gCircle };
}

// Width of the visible digits of the widest time of the day, measured once per format (12 / 24 hour)
float WidestClock(bool use24h)
{
    static float widest[2] = { 0.0f, 0.0f };
    float& w = widest[use24h ? 1 : 0];
    if (w > 0.0f) return w;
    struct tm t = {};
    for (t.tm_hour = 0; t.tm_hour < 24; t.tm_hour++)
        for (t.tm_min = 0; t.tm_min < 60; t.tm_min++)
        {
            const char* text = FormatClock(&t, use24h);
            w = fmaxf(w, UiMeasure(text, 28) - UiInkLeft(text, 28));
        }
    return w;
}

} // namespace

// How many bars the icon of the battery has. The limits in % are here.
int BatteryLevel(int percent) { return percent <= 10 ? 0 : percent <= 35 ? 1 : percent <= 60 ? 2 : percent <= 85 ? 3 : 4; }

// No network: X; Wi-Fi: arcs by the signal (75+ / 50+ / 25+ / less %); cable: the full icon
void DrawTopBarWifi(double time, Vector2 c, float h, Color col)
{
    const NetInfo net = GetNet(time);
    DrawWifiIcon(net.state, net.signal, c, h, col);
}

// Speaker with waves by the volume, or with an X when the sounds are off.
void DrawSoundIcon(const Settings& s, Vector2 c, float h, Color col)
{
    const float right = c.x + CroppedIconWidth(gSoundIcon, SOUND_ICON_PATH, h) / 2.0f;
    if (s.muted)            DrawIconVariant(gSoundIcon, SOUND_ICON_PATH, gSoundMutedIcon, SOUND_MUTED_ICON_PATH, right, c.y, h, col);
    else if (s.volume == 0) DrawIconVariant(gSoundIcon, SOUND_ICON_PATH, gSoundZeroIcon, SOUND_ZERO_ICON_PATH, right, c.y, h, col);
    else if (s.volume <= 4) DrawIconVariant(gSoundIcon, SOUND_ICON_PATH, gSoundLowIcon, SOUND_LOW_ICON_PATH, right, c.y, h, col);
    else                    DrawCroppedIcon(gSoundIcon, SOUND_ICON_PATH, right, c.y, h, col);
}

// Wi-Fi icon with waves by the signal.
void DrawWifiIcon(NetState state, int signal, Vector2 c, float h, Color col)
{
    const float   right = c.x + CroppedIconWidth(gWifiIcon, WIFI_ICON_PATH, h) / 2.0f;
    int v = -1;                                             // -1 = the normal icon
    if (state == NET_NONE) v = 3;
    else if (state == NET_WIFI && signal >= 0)
        v = signal >= 75 ? -1 : signal >= 50 ? 2 : signal >= 25 ? 1 : 0;
    if (v < 0) DrawCroppedIcon(gWifiIcon, WIFI_ICON_PATH, right, c.y, h, col);
    else       DrawIconVariant(gWifiIcon, WIFI_ICON_PATH, gWifiVariantIcon[v], kWifiVariantPaths[v], right, c.y, h, col);
}

// Name of the day, the date and the battery in two lines, for the control center.
void DrawDateBlock(const App& app, double time, float right, float mid, Color ink, Color small, bool withBattery)
{
    const struct tm now = GetLocalTime();
    const char*     day = FormatWeekday(&now);
    UiTextMiddle(day, (int)right - UiMeasure(day, 24), mid - 12.0f, 24, ink);
    const char*     date = FormatDay(&now);
    const int       dateX = (int)right - UiMeasure(date, 17);
    UiTextMiddle(date, dateX, mid + 14.0f, 17, small);
    // Charge of the battery in front of the date, the same text on the same line (Settings > Appearance > Top bar > Battery percentage)
    int percent = 0; bool charging = false;
    if (!withBattery || app.settings.hideBatteryPercent || !TopBarBattery(time, percent, charging)) return;
    const char* charge = TextFormat("%d%%", percent);
    DrawSmoothDot(Vector2{ dateX - 12.0f, mid + 14.0f }, 1.6f, small);
    UiTextMiddle(charge, dateX - 24 - UiMeasure(charge, 17), mid + 14.0f, 17,
        percent <= 20 && !charging ? Fade(Color{ 235, 70, 70, 255 }, ink.a / 255.0f) : small);
}

// Draws the right side of the top bar: icons, clock and avatar. "focus" = the highlighted item, -1 = none.
int DrawTopBarStatus(const App& app, const Frame& f, int focus, const Profile* profile)
{
    // Settings > Appearance > Top bar > Colored top bar: the color of the game, or everything white with a dark icon in the focus
    const bool  white = app.settings.whiteTopBar;
    const Color bar = white ? WHITE : UiInk();
    const Color barDark = white ? Color{ 20, 20, 20, 255 } : UiInkDark();
    // Settings > Appearance > Top bar > Icon background: every icon is a round button like Install, with the same focus
    const bool  discs = app.settings.topBarDiscs && TOPBAR_SELECT_STYLE == 2;
    gCircle = discs ? TOPBAR_DISC_SIZE : HL_SIZE;
    const Color barRing = white && !discs ? WHITE : BLANK;        // BLANK = the color of the game

    // Clock block width: the wider of the clock and the date, and at least a full time
    struct tm tmInfo = GetLocalTime();
    const float widestClock = WidestClock(app.settings.use24h);     // Before clockText: both use the same text buffers
    const char* clockText = FormatClock(&tmInfo, app.settings.use24h);
    int blockW = UiMeasure(clockText, 28);
    int fullW  = UiMeasure(app.settings.use24h ? "00:00" : "00:00 PM", 28);
    if (fullW > blockW) blockW = fullW;
    if (TOPBAR_DATE && app.settings.showDate)
    {
        int dateW = UiMeasure(FormatDate(&tmInfo), 16);
        if (dateW > blockW) blockW = dateW;
    }

    // Exact top of the clock digits and bottom of the date (or of the clock without the date):
    // the icons are centered on this block, their sizes are parts of its height
    float clockMid = (TOPBAR_DATE && app.settings.showDate) ? TOPBAR_CY - 11.0f : TOPBAR_CY;
    float clockY = roundf(clockMid - UiCapMiddle(28));                  // Same rounding as UiTextMiddle
    float blockTop = clockY + UiCapTop(28);
    float blockBottom = (TOPBAR_DATE && app.settings.showDate) ? 63.0f + UiCapTop(16) + UiCapHeight(16)
                                              : blockTop + UiCapHeight(28);
    float iconH = blockBottom - blockTop, iconMid = (blockTop + blockBottom) / 2.0f;

    // ----- Layout, right to left: clock far right (on the margin), then battery, Wi-Fi, sound -----
    for (int i = 0; i < STATUS_COUNT; i++) gShown[i] = false;
    gOnlyState = !app.settings.noControlCenter;     // Then only the clock is here, everything else is in the control center
    gMid = iconMid;
    int   clockRight = SCREEN_W - 60;
    int   clockX = clockRight - UiMeasure(clockText, 28);
    float clockInk = clockX + UiInkLeft(clockText, 28);
    gShown[STATUS_CLOCK] = true;
    gItem[STATUS_CLOCK] = Rectangle{ clockInk, blockTop, clockRight - clockInk, blockBottom - blockTop };
    // Every icon sits in the middle of a slot as wide as its highlight square; the slots and the
    // clock highlight are TOPBAR_SLOT_GAP apart, so the highlights are evenly spaced
#if TOPBAR_GAP_LIVE
    // From the first visible digit of the current time (the icons move a few px when the time
    // gets wider or narrower, like on phones)
    float x = roundf(clockInk - HL_PAD_X) + 1.0f - TOPBAR_SLOT_GAP;         // Right edge of the first slot
#else
    // Fixed: the same gap, but from the widest time of the day, so the icons never move with the time
    float x = roundf(clockRight - widestClock - HL_PAD_X) + 1.0f - TOPBAR_SLOT_GAP;
#endif
    float left = (float)(clockRight - blockW);
    auto place = [&](int item, float w, float ih)
    {
        float slot = fmaxf(gCircle, w);
        gShown[item] = true;
        gItem[item] = Rectangle{ x - slot / 2.0f - w / 2.0f, iconMid - ih / 2.0f, w, ih };
        x -= slot + TOPBAR_SLOT_GAP;
    };

    BatteryInfo battery = GetBattery(f.time);
    bool  low = battery.present && battery.percent <= 20 && !battery.charging;
    // Settings > Developer > Top bar icons, and some air around them in the circles
    const float iconK = GetTopBarIconSize(app.settings) / 100.0f * (discs ? TOPBAR_DISC_ICONS : 1.0f);
    float batH = iconH * PNG_BATTERY_SIZE * iconK, h = iconH * PNG_ICON_SIZE * iconK;
    char  percentText[8] = "";
    bool  showPercent = TOPBAR_PERCENT && !app.settings.hideBatteryPercent;
    if (battery.present && !gOnlyState)
    {
        // The battery item is the icon + "85%" left of it (when shown)
        float w = CroppedIconWidth(gBatteryIcon, BATTERY_ICON_PATH, batH);
        if (showPercent)
        {
            snprintf(percentText, sizeof(percentText), "%d%%", battery.percent);
            w += 6.0f + UiMeasure(percentText, 17);
        }
        place(STATUS_BATTERY, w, batH);
    }
#if TOPBAR_STATUS_ICONS
    if (!gOnlyState) place(STATUS_WIFI, CroppedIconWidth(gWifiIcon, WIFI_ICON_PATH, h), h);
    if (!gOnlyState) place(STATUS_SOUND, CroppedIconWidth(gSoundIcon, SOUND_ICON_PATH, h), h);
#endif
    // The profile avatar: as big as the highlight disc of the icons (TOPBAR_AVATAR_SIZE), so the focus rings match.
    // Its focus is only the ring around it, no white disc
    const float avatarR = (discs ? TOPBAR_DISC_SIZE : TOPBAR_AVATAR_SIZE) / 2.0f;
    const bool power = POWER_IN_PROFILE && !gOnlyState && profile == nullptr && app.activeProfile < 0;     // Nobody logged in: a power icon there
    if ((profile && !gOnlyState) || power) place(STATUS_PROFILE, 2.0f * avatarR, 2.0f * avatarR);
    for (int i = 0; i < STATUS_COUNT; i++)
        if (gShown[i] && gItem[i].x < left) left = gItem[i].x;

    // ----- Focused item -----
    // TOPBAR_SELECT_STYLE 0: white pill with a pulsing glow and dark ink (like the buttons)
    // TOPBAR_SELECT_STYLE 1: see-through light square, the ink stays white (like Windows 11 / macOS)
    // TOPBAR_SELECT_STYLE 2: white circle with dark ink and the focus ring around it, a few px out
    //                        (the clock: a rounded box and ring)
    // TOPBAR_FOCUS_WHITE 0: the circle is only a faint light and the ink stays white
    const bool  seeThrough = TOPBAR_SELECT_STYLE == 1 || (TOPBAR_SELECT_STYLE == 2 && (!TOPBAR_FOCUS_WHITE || discs));
    const float discA = seeThrough ? 0.2f : 1.0f;
    const Color ink = seeThrough ? WHITE : barDark;
    // TOPBAR_DEBUG_HIGHLIGHT: all of them highlighted at once (no glow), to check the spacing
    auto isFocus = [&](int item) { return TOPBAR_DEBUG_HIGHLIGHT ? true : item == focus; };
    // TOPBAR_SLIDE (style 2): no jump and no movement: the white circle, its ring and the name under it
    // fade out on the item that is left and fade in on the new one, in place (each item has its own fade)
    const bool slide = TOPBAR_SELECT_STYLE == 2 && TOPBAR_SLIDE && !TOPBAR_DEBUG_HIGHLIGHT;
    static float fadeIn[STATUS_COUNT] = { 0 };               // 0 = not focused .. 1 = fully focused, per item
    {
        float k = 1.0f - expf(-GetFrameTime() * 18.0f);
        for (int i = 0; i < STATUS_COUNT; i++)
        {
            bool on = slide && i == focus && gShown[i] && i != STATUS_CLOCK;
            fadeIn[i] += ((on ? 1.0f : 0.0f) - fadeIn[i]) * k;
            if (!gShown[i]) fadeIn[i] = 0.0f;
        }
    }
    static Texture2D disc = SoftCircleTexture(0.0f);
    if (discs)
    {
        for (int i = 0; i < STATUS_COUNT; i++)
        {
            if (!gShown[i] || i == STATUS_CLOCK || (i == STATUS_PROFILE && !power)) continue;       // The avatar is a circle already
            Rectangle hr = HighlightRect(i);
            if (hr.width > gCircle) { hr.x -= 5.0f; hr.width += 10.0f; }                             // Battery with its percentage: longer
            DrawFocusBox(hr, gCircle / 2.0f, 0.16f, slide ? fadeIn[i] : isFocus(i) ? 1.0f : 0.0f, 1.0f);
        }
    }
    else if (slide)
    {
        for (int i = 0; i < STATUS_COUNT; i++)
        {
            if (fadeIn[i] < 0.01f || i == STATUS_CLOCK) continue;
            Rectangle hr = HighlightRect(i);
            Vector2   c = { hr.x + hr.width / 2.0f, hr.y + hr.height / 2.0f };
            if (i == STATUS_PROFILE && !power) continue;          // Only a ring, drawn over the avatar below
            float r = HL_SIZE / 2.0f;
            DrawSoftCircle(disc, c, r, Fade(bar, discA * fadeIn[i]));
            DrawFocusRing(Rectangle{ c.x - r, c.y - r, 2.0f * r, 2.0f * r }, r, fadeIn[i], barRing);
        }
    }
    for (int i = 0; i < STATUS_COUNT; i++)
    {
        if (!gShown[i] || !isFocus(i)) continue;
        if ((slide || discs) && i != STATUS_CLOCK) continue;           // Drawn above (sliding)
        float     pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
        Rectangle hr = HighlightRect(i);
        if (TOPBAR_SELECT_STYLE == 1)
        {
            DrawRectangleRounded(hr, 0.5f, 12, Fade(WHITE, 0.18f + 0.04f * pulse));
            continue;
        }
        if (TOPBAR_SELECT_STYLE == 2)
        {
            // Corner radius 9 inside, the ring follows it (radius 9 + gap), so they stay parallel
            const float radius = 9.0f;
            if (i != STATUS_CLOCK)          // Icons: a white circle and a round ring (the clock keeps its rounded box)
            {
                Vector2 c = { hr.x + hr.width / 2.0f, hr.y + hr.height / 2.0f };
                float   r = hr.height / 2.0f;
                static Texture2D disc = SoftCircleTexture(0.0f);
                DrawSoftCircle(disc, c, r, Fade(bar, discA));
                DrawFocusRing(Rectangle{ c.x - r, c.y - r, 2.0f * r, 2.0f * r }, r, 1.0f, barRing);
                continue;
            }
            DrawSoftRoundedRect(hr, radius, Fade(bar, discA));
            DrawFocusRing(hr, radius, 1.0f, barRing);
            continue;
        }
        if (!TOPBAR_DEBUG_HIGHLIGHT)
            DrawRectangleRounded(Rectangle{ hr.x - 5, hr.y - 5, hr.width + 10, hr.height + 10 }, 0.6f, 12,
                Fade(WHITE, 0.15f + 0.15f * pulse));
        DrawRectangleRounded(hr, 0.6f, 12, WHITE);
    }
    // Dim when there is no network / the sounds are off; dark on the white pill
    auto tint = [&](int item, bool on, Color normal) -> Color
    {
        // How much the white circle is under the item (sliding: partly while it passes)
        float k = isFocus(item) ? 1.0f : 0.0f;
        if (slide && item != STATUS_CLOCK)
        {
            k = fadeIn[item];
        }
        if (seeThrough) k = 0.0f;                   // The icons keep their colors (red = low battery)
        Color c = { (unsigned char)(normal.r + (ink.r - normal.r) * k), (unsigned char)(normal.g + (ink.g - normal.g) * k),
                    (unsigned char)(normal.b + (ink.b - normal.b) * k), (unsigned char)(normal.a + (ink.a - normal.a) * k) };
        return on ? c : Fade(c, 0.3f);
    };

    // ----- Draw -----
    // The icon variants (battery charge, Wi-Fi signal, volume) are drawn in the frame of the normal
    // icon (DrawIconVariant), so they never move or change size
    if (gShown[STATUS_BATTERY])
    {
        Rectangle r = gItem[STATUS_BATTERY];
        Color c = tint(STATUS_BATTERY, true, low ? Color{ 235, 70, 70, 255 } : bar);
        int level = BatteryLevel(battery.percent);              // The bar shows the charge
        float iconLeft = DrawIconVariant(gBatteryIcon, BATTERY_ICON_PATH, gBatteryLevelIcon[level], kBatteryLevelPaths[level],
            r.x + r.width, iconMid, batH, c);
        if (percentText[0]) UiTextMiddle(percentText, (int)iconLeft - 6 - UiMeasure(percentText, 17), iconMid, 17, c);
    }
    if (gShown[STATUS_WIFI])
    {
        Rectangle r = gItem[STATUS_WIFI];
        DrawTopBarWifi(f.time, Vector2{ r.x + r.width / 2.0f, iconMid }, h, tint(STATUS_WIFI, true, bar));
    }
    if (gShown[STATUS_SOUND])
    {
        Rectangle r = gItem[STATUS_SOUND];
        DrawSoundIcon(app.settings, Vector2{ r.x + r.width - CroppedIconWidth(gSoundIcon, SOUND_ICON_PATH, h) / 2.0f, iconMid }, h, tint(STATUS_SOUND, true, bar));
    }

    if (power)
    {
        Rectangle r = HighlightRect(STATUS_PROFILE);
        DrawMenuIcon(MI_SHUTDOWN, Vector2{ r.x + r.width / 2.0f, r.y + r.height / 2.0f }, 24.0f * iconK, tint(STATUS_PROFILE, true, bar));
    }
    else if (gShown[STATUS_PROFILE])
    {
        Rectangle r = HighlightRect(STATUS_PROFILE);        // The same middle as the focus ring, so the gap is even
        Vector2   c = { r.x + r.width / 2.0f, r.y + r.height / 2.0f };
        const Rectangle ar = { c.x - avatarR, c.y - avatarR, 2.0f * avatarR, 2.0f * avatarR };
        const float     af = slide ? fadeIn[STATUS_PROFILE] : isFocus(STATUS_PROFILE) ? 1.0f : 0.0f;
        // Without its background over a circle in the color of the game (Icon background: the same as under the icons); the normal picture until that one is downloaded
        const Texture2D* clear = TOPBAR_AVATAR_BG != 1 ? AvatarTexture(profile->avatarStyle, profile->avatarSeed, true) : NULL;
        if (clear != NULL)
        {
            if (discs)                      DrawSoftRoundedRect(ar, avatarR, UiFill(0.16f + 0.1f * af));     // DrawButtonShape, its ring comes over the picture
            else if (TOPBAR_AVATAR_BG == 2) DrawSoftCircle(disc, c, avatarR, bar);
            DrawTexturePro(*clear, Rectangle{ 0, 0, (float)clear->width, (float)clear->height },
                ar, Vector2{ 0, 0 }, 0.0f, WHITE);
        }
        else if (AvatarTexture(profile->avatarStyle, profile->avatarSeed) != NULL) DrawProfileAvatar(c, avatarR, *profile);
        else
        {
            DrawSoftCircle(disc, c, avatarR, profile->color);
            char letter[2] = { (char)toupper((unsigned char)profile->name[0]), '\0' };
            UiTextMiddle(letter, (int)roundf(c.x - UiMeasure(letter, 20) / 2.0f), c.y, 20, WHITE);
        }
        if (discs)      DrawFocusEdge(ar, avatarR, af);
        else if (slide) DrawFocusRing(ar, avatarR, af, barRing);
    }

    UiTextMiddle(clockText, clockX, clockMid, 28, isFocus(STATUS_CLOCK) ? ink : bar);
    // Control center: only the battery percentage, on the middle line of the clock (Settings > Appearance > Control center > Date and battery)
    if (gOnlyState && app.settings.batteryOnTop && !app.settings.hideDate && battery.present && !app.settings.hideBatteryPercent)
    {
        const char* charge = TextFormat("%d%%", battery.percent);       // From the first digit of the time, so the space is always the same
        // The middle of the digits as they are drawn (the clock is rounded), rounded to pixels of the window: UiTextMiddle was up to 1 px off
        const float scale = GetScreenHeight() / (float)SCREEN_H;
        const float y = roundf((blockTop + UiCapHeight(28) / 2.0f - UiCapMiddle(CENTER_BATTERY_SIZE)) * scale) / scale;
        const float x = roundf(clockInk - CENTER_BATTERY_GAP) - UiMeasure(charge, CENTER_BATTERY_SIZE);
        DrawTextEx(gFont, charge, Vector2{ x, y }, (float)CENTER_BATTERY_SIZE, FONT_SPACING, low ? Color{ 235, 70, 70, 255 } : Fade(bar, 0.6f));
    }

#if TOPBAR_SELECT_LABEL
    // Name of the focused item under its highlight (and its ring), centered; with the fade every
    // item's name fades with its circle (the old one out, the new one in)
    for (int i = 0; i < STATUS_COUNT; i++)
    {
        float a = (slide && i != STATUS_CLOCK) ? fadeIn[i] : (i == focus ? 1.0f : 0.0f);
        if (!gShown[i] || a < 0.01f) continue;
        static const char* kNames[STATUS_COUNT] = { "Profile", "Volume", "Wi-Fi", "Battery", "Time" };
        const char* name = (i == STATUS_WIFI && GetNet(f.time).state == NET_WIRED) ? "Ethernet" : Tr(kNames[i]);
        if (i == STATUS_PROFILE) name = profile ? profile->name : Tr("Power");
        Rectangle hr = HighlightRect(i);
        int w = UiMeasure(name, 16);
        UiText(name, (int)roundf(hr.x + hr.width / 2.0f - w / 2.0f), (int)(hr.y + hr.height + (TOPBAR_SELECT_STYLE == 2 ? FOCUS_RING_GAP + FocusRingThick() : 0) + 3), 16, Fade(bar, 0.85f * a));
    }
#endif
    return (int)left;
}

// Height of the icons in the top bar, so that others can be the same.
float TopBarIconHeight(const App& app)
{
    const bool discs = app.settings.topBarDiscs && TOPBAR_SELECT_STYLE == 2;
    return UiCapHeight(28) * PNG_ICON_SIZE * GetTopBarIconSize(app.settings) / 100.0f * (discs ? TOPBAR_DISC_ICONS : 1.0f);
}

// The same steps as for the icons in DrawTopBarStatus (style 2)
void DrawTopBarButton(int icon, Vector2 c, const char* name, bool focused, float& anim, const App* app, Color idle, float size, float alpha)
{
    static Texture2D disc = SoftCircleTexture(0.0f);
    anim += ((focused ? 1.0f : 0.0f) - anim) * (1.0f - expf(-GetFrameTime() * 18.0f));
    const float a = anim < 0.01f ? 0.0f : anim;
    // Without "app" always white; with it the settings Colored top bar and Icon background
    const bool  white = app == nullptr || app->settings.whiteTopBar;
    const bool  discs = app != nullptr && app->settings.topBarDiscs;
    const Color bar = white ? WHITE : UiInk();
    const float r = (discs ? TOPBAR_DISC_SIZE : HL_SIZE) / 2.0f;
    const bool  seeThrough = !TOPBAR_FOCUS_WHITE || discs;
    const Rectangle box = { c.x - r, c.y - r, 2.0f * r, 2.0f * r };
    if (discs) DrawFocusBox(box, r, 0.16f, a, alpha);
    else if (a > 0.0f)
    {
        DrawSoftCircle(disc, c, r, Fade(bar, (seeThrough ? 0.2f : 1.0f) * a * alpha));
        DrawFocusRing(box, r, a * alpha, white ? WHITE : BLANK);
    }
#if TOPBAR_SELECT_LABEL
    if (a > 0.0f) UiText(name, (int)roundf(c.x - UiMeasure(name, 16) / 2.0f), (int)(c.y + r + FOCUS_RING_GAP + FocusRingThick() + 3), 16, Fade(bar, 0.85f * a * alpha));
#endif
    const Color ink = seeThrough ? bar : white ? Color{ 20, 20, 20, 255 } : UiInkDark();
    const Color col = ColorLerp(idle, ink, a);
    DrawMenuIcon(icon, c, size, Fade(col, alpha * col.a / 255.0f));
}

// Items that can be focused and clicked (the clock only with TOPBAR_CLOCK_SELECT)
bool StatusItemShown(int item)
{
    if (gOnlyState || (item == STATUS_CLOCK && !TOPBAR_CLOCK_SELECT)) return false;
    return item >= 0 && item < STATUS_COUNT && gShown[item];
}

// Which item is under the mouse, -1 = none.
int StatusItemAt(Vector2 p)
{
    for (int i = 0; i < STATUS_COUNT; i++)
        if (StatusItemShown(i) && CheckCollisionPointRec(p, HighlightRect(i)))
            return i;
    return -1;
}

// Is the mouse over the clock?
bool TopBarClockAt(Vector2 p) { return gShown[STATUS_CLOCK] && CheckCollisionPointRec(p, HighlightRect(STATUS_CLOCK)); }

// Charge of the battery, false = there is none.
bool TopBarBattery(double time, int& percent, bool& charging)
{
    BatteryInfo b = GetBattery(time);
    percent = b.percent;
    charging = b.charging;
    return b.present;
}

// Minutes until the battery is empty, or full while it is charging. -1 = not known.
int TopBarBatteryMinutes(double time, bool& filling)
{
    BatteryInfo b = GetBattery(time);
    filling = b.filling;
    return b.minutes;
}

// State of the network and the name of the Wi-Fi.
NetState TopBarNetwork(double time, std::string* name)
{
    NetInfo n = GetNet(time);
    if (name) *name = n.name;
    return n.state;
}

// The focus look of the top bar (TOPBAR_SELECT_STYLE 2, like the clock): a white box with
// rounded corners and the focus ring around it, a few px out
Rectangle StatusItemRect(int item) { return HighlightRect(item); }

// Highlight around an item of the top bar or a tab.
void DrawTopBarFocusBox(Rectangle hr)
{
    const float radius = 9.0f;
    DrawFocusBox(hr, radius, 0.0f, 1.0f, 1.0f);
}
