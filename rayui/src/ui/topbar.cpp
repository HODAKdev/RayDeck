// Right side of the top bar: battery (laptops) + clock + date. Shared by the main menu
// (MENU_STYLE 1) and the profile select, so the clock stays in the same place between them.

#include "ui/topbar.h"
#include "platform/platform.h"
#include "util/timeutil.h"
#include "ui/ui.h"

#include <math.h>
#include <stdio.h>

namespace {

// Battery indicator in the top bar (same as in the classic menu)
// ------------------------------------------------------------------------------------

struct BatteryInfo { bool present; int percent; bool charging; };

// Reads the battery state at most once per 5 seconds (the value changes slowly)
BatteryInfo GetBattery(double time)
{
    static BatteryInfo info = { false, 0, false };
    static double      lastRead = -100.0;
    if (time - lastRead >= 5.0 || time < lastRead)
    {
        lastRead = time;
        info.present = GetBatteryStatus(info.percent, info.charging);
    }
    return info;
}

// Draws "85%" (unless hidden in the settings) + a slim battery icon whose right edge is at "right". Returns the left edge.
int DrawBattery(const BatteryInfo& b, int right, float centerY, bool showPercent)
{
#if BATTERY_SQUARE
    // Square icon on whole pixels: 2 px frame, sharp corners, nub on the right
    const int bodyW = 30, bodyH = 15, nubW = 3, nubH = 7, line = 2, gap = 2;
    int   bodyX = right - nubW - bodyW;
    int   bodyY = (int)roundf(centerY - bodyH / 2.0f);
    bool  low = (b.percent <= 20 && !b.charging);
    // Charging used to be green, Color{ 90, 220, 120, 255 }; now it is white like the rest
    Color fillCol = low ? Color{ 235, 70, 70, 255 } : WHITE;
    Color frame = WHITE;

    DrawRectangle(bodyX, bodyY, bodyW, line, frame);                        // top
    DrawRectangle(bodyX, bodyY + bodyH - line, bodyW, line, frame);         // bottom
    DrawRectangle(bodyX, bodyY + line, line, bodyH - 2 * line, frame);      // left
    DrawRectangle(bodyX + bodyW - line, bodyY + line, line, bodyH - 2 * line, frame); // right
    DrawRectangle(bodyX + bodyW, bodyY + (bodyH - nubH) / 2, nubW, nubH, frame);       // nub

    int inset = line + gap;
    int innerW = (int)roundf((bodyW - 2 * inset) * b.percent / 100.0f);
    if (b.percent > 0 && innerW < 2) innerW = 2;
    if (innerW > 0)
        DrawRectangle(bodyX + inset, bodyY + inset, innerW, bodyH - 2 * inset, fillCol);

    float textRight = bodyX - 8.0f;
    if (b.charging)
    {
        float cx = bodyX - 10.0f, cy = (float)bodyY + bodyH / 2.0f;
        DrawTriangle(Vector2{ cx + 2.0f, cy - 8 }, Vector2{ cx - 5, cy + 1 }, Vector2{ cx + 0.5f, cy + 1 }, fillCol);
        DrawTriangle(Vector2{ cx - 0.5f, cy - 1 }, Vector2{ cx - 2.0f, cy + 8 }, Vector2{ cx + 5, cy - 1 }, fillCol);
        textRight = cx - 9.0f;
    }
    if (!showPercent) return b.charging ? bodyX - 15 : bodyX;

    char text[8];
    snprintf(text, sizeof(text), "%d%%", b.percent);
    int textX = (int)textRight - UiMeasure(text, 17);
    UiTextMiddle(text, textX, centerY, 17, low ? fillCol : Fade(WHITE, 0.8f));
    return textX;
#else
    const float bodyW = 26.0f, bodyH = 13.0f, nubW = 2.5f, nubH = 5.0f, line = 1.5f, gap = 1.5f;
    float bodyX = right - nubW - bodyW;
    float bodyY = centerY - bodyH / 2.0f;
    bool  low = (b.percent <= 20 && !b.charging);
    // Charging used to be green, Color{ 90, 220, 120, 255 }; now it is white like the rest
    Color fillCol = low ? Color{ 235, 70, 70, 255 } : WHITE;
    Color frame = Fade(WHITE, 0.85f);

    DrawRectangleRoundedLinesEx(Rectangle{ bodyX, bodyY, bodyW, bodyH }, 0.35f, 8, line, frame);
    DrawRectangleRounded(Rectangle{ bodyX + bodyW + 0.5f, centerY - nubH / 2.0f, nubW, nubH }, 0.6f, 4, frame);

    float inset = line + gap;
    float innerW = (bodyW - 2.0f * inset) * b.percent / 100.0f;
    if (innerW >= 1.0f)
        DrawRectangleRounded(Rectangle{ bodyX + inset, bodyY + inset, innerW, bodyH - 2.0f * inset }, 0.3f, 4, fillCol);

    float textRight = bodyX - 7.0f;
    if (b.charging)
    {
        float cx = bodyX - 9.0f, cy = centerY;
        DrawTriangle(Vector2{ cx + 1.5f, cy - 7 }, Vector2{ cx - 4, cy + 1 }, Vector2{ cx + 0.5f, cy + 1 }, fillCol);
        DrawTriangle(Vector2{ cx - 0.5f, cy - 1 }, Vector2{ cx - 1.5f, cy + 7 }, Vector2{ cx + 4, cy - 1 }, fillCol);
        textRight = cx - 8.0f;
    }
    if (!showPercent) return (int)(b.charging ? bodyX - 13.0f : bodyX);

    char text[8];
    snprintf(text, sizeof(text), "%d%%", b.percent);
    int textX = (int)textRight - UiMeasure(text, 17);
    UiTextMiddle(text, textX, centerY, 17, low ? fillCol : Fade(WHITE, 0.8f));
    return textX;
#endif
}

} // namespace

int DrawTopBarStatus(const App& app, const Frame& f)
{
    // Clock block width: the wider of the clock and the date, and at least a full time
    struct tm tmInfo = GetLocalTime();
    const char* clockText = FormatClock(&tmInfo, app.settings.use24h);
    int blockW = UiMeasure(clockText, 28);
    int fullW  = UiMeasure(app.settings.use24h ? "00:00" : "00:00 PM", 28);
    if (fullW > blockW) blockW = fullW;
    if (app.settings.showDate)
    {
        int dateW = UiMeasure(FormatDate(&tmInfo), 16);
        if (dateW > blockW) blockW = dateW;
    }

    // Clock far right (on the margin), the battery left of it
    BatteryInfo battery = GetBattery(f.time);
    int clockRight = SCREEN_W - 60;
    int left = clockRight - blockW;
    if (battery.present)
        left = DrawBattery(battery, clockRight - blockW - 26, TOPBAR_CY, !app.settings.hideBatteryPercent);

    int clockX = clockRight - UiMeasure(clockText, 28);
    UiTextMiddle(clockText, clockX, app.settings.showDate ? TOPBAR_CY - 11.0f : TOPBAR_CY, 28, WHITE);
    if (app.settings.showDate)
    {
        const char* dateText = FormatDate(&tmInfo);
        UiText(dateText, clockRight - UiMeasure(dateText, 16), 63, 16, Fade(WHITE, 0.6f));
    }
    return left;
}
