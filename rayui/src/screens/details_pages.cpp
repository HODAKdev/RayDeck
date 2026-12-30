#include "screens/details_pages.h"
#include "stores/shots.h"
#include "core/config.h"
#include "ui/draw/ui.h"
#include "ui/language.h"

#include <math.h>
#include <string>
#include <vector>

namespace {

// Visible part: under the title, ends level with the cover (515) like the screenshots of the overview.
// The scroll bar ends at the right margin
const Rectangle kBox = { 520.0f, 192.0f, SCREEN_W - 60.0f - 520.0f, 323.0f };
const float kTextW = kBox.width - 24.0f;

struct Line         // One laid out line, y = its middle from the top of the text
{
    float       x, y;
    int         size;
    Color       color;
    std::string text;
    HwMatch     mark = HW_UNKNOWN;      // Check mark / wave / cross instead of the text, x = its middle
};

std::vector<Line> gLines[PAGE_COUNT];
float             gHeight[PAGE_COUNT] = { 0 };
const char*       gNote[PAGE_COUNT] = { 0 };        // Shown instead of an empty page
bool              gReady = false;
int               gPage = PAGE_OVERVIEW;
float             gScroll = 0.0f, gShown = 0.0f;    // Target / animated position
float             gFade = 0.0f;

// How far the open page can be scrolled, 0 = all of it fits.
float MaxScroll(void) { return gReady ? fmaxf(gHeight[gPage] - kBox.height, 0.0f) : 0.0f; }

// Wrapped text from the line whose top is y; returns the y under it
float AddText(std::vector<Line>& out, const std::string& text, float x, float y, float width, int size, float lineH, int maxLines, Color color)
{
    char lines[16][256];
    int  count = UiWrapSentences(text.c_str(), size, (int)width, lines, maxLines < 16 ? maxLines : 16);
    for (int i = 0; i < count; i++) out.push_back(Line{ x, y + (i + 0.5f) * lineH, size, color, lines[i] });
    return y + count * lineH;
}

// A table: label, minimum, recommended (or one wide column when the game has only the minimum)
void LayoutRequirements(const std::vector<GameRequirement>& rows)
{
    std::vector<Line>& out = gLines[PAGE_REQUIREMENTS];
    bool two = false;
    for (const GameRequirement& r : rows) if (!r.recommended.empty()) two = true;

    // The marks have their own narrow column left of the texts, so these stay in line
    const float labelW = 118.0f, markW = 22.0f, gap = 10.0f, lineH = 21.0f;
    const float col1 = labelW + markW;
    const float colW = two ? floorf((kTextW - col1 - gap - markW) / 2.0f) : kTextW - col1;
    const float col2 = col1 + colW + gap + markW;
    auto addMark = [&](HwMatch m, float x, float y)
    {
        if (m == HW_UNKNOWN) return;
        const Color color = m == HW_OK ? Color{ 125, 210, 140, 255 } : m == HW_CLOSE ? Color{ 240, 205, 95, 255 } : Color{ 235, 125, 95, 255 };
        out.push_back(Line{ x - markW + 7.0f, y + lineH / 2.0f, 14, color, "", m });
    };
    out.push_back(Line{ col1, 11.0f, 18, WHITE, Tr("Minimum") });
    if (two) out.push_back(Line{ col2, 11.0f, 18, WHITE, Tr("Recommended") });
    float y = 32.0f;
    for (const GameRequirement& r : rows)
    {
        float a = AddText(out, Tr(r.label.c_str()), 0.0f, y, labelW - 6.0f, 16, lineH, 3, Fade(WHITE, 0.55f));
        float b = AddText(out, r.minimum, col1, y, colW, 16, lineH, 16, Fade(WHITE, 0.9f));
        float c = two ? AddText(out, r.recommended, col2, y, colW, 16, lineH, 16, Fade(WHITE, 0.9f)) : y;
        addMark(r.minimumMatch, col1, y);
        if (two) addMark(r.recommendedMatch, col2, y);
        y = fmaxf(a, fmaxf(b, c)) + 8.0f;
    }
    gHeight[PAGE_REQUIREMENTS] = y - 8.0f;
}

// Like the entries of the licenses screen: big white title, colored line, dimmed text
void LayoutReviews(const std::vector<PlayerReview>& reviews)
{
    std::vector<Line>& out = gLines[PAGE_REVIEWS];
    const float lineH = 22.0f, gap = 26.0f;
    float y = 0.0f;
    for (const PlayerReview& r : reviews)
    {
        out.push_back(Line{ 0.0f, y + 14.0f, 26, WHITE, r.positive ? Tr("Recommended") : Tr("Not Recommended") });
        std::string info = r.minutes < 60 ? TextFormat(Tr("%d min played"), r.minutes) : TextFormat(Tr("%d h played"), r.minutes / 60);
        if (r.helpful > 0) info += std::string("  -  ") + TextFormat(Tr("%d found it helpful"), r.helpful);
        if (!r.date.empty()) info += "  -  " + r.date;
        Color accent = r.positive ? Color{ 120, 190, 255, 255 } : Color{ 235, 125, 95, 255 };
        out.push_back(Line{ 0.0f, y + 32.0f + lineH / 2.0f, 16, Fade(accent, 0.9f), info });
        y = AddText(out, r.text, 0.0f, y + 32.0f + lineH, kTextW, 16, lineH, 5, Fade(WHITE, 0.75f)) + gap;
    }
    gHeight[PAGE_REVIEWS] = fmaxf(y - gap, 0.0f);
}

} // namespace

// Forgets the texts of the last game. Call it when another game is opened.
void DetailsPagesReset(void)
{
    for (int p = 0; p < PAGE_COUNT; p++) { gLines[p].clear(); gHeight[p] = 0.0f; gNote[p] = nullptr; }
    gReady = false;
    DetailsPageOpen(PAGE_OVERVIEW);
}

// Shows a page (Overview, Requirements, Reviews) from its top.
void DetailsPageOpen(int page)
{
    gPage = page;
    gScroll = gShown = gFade = 0.0f;
}

// Fading and scrolling of the page. The texts are asked for only when a page that needs them is opened.
void DetailsPageUpdate(int page, float dt)
{
    if (page == PAGE_OVERVIEW) return;
    gFade += (1.0f - gFade) * (1.0f - expf(-dt * 12.0f));
    GameTexts texts;
    if (!gReady && ShotsTexts(texts) == TEXTS_READY)        // Laid out once, wrapping is slow
    {
        gReady = true;
        if (!texts.requirements.empty()) LayoutRequirements(texts.requirements);
        else gNote[PAGE_REQUIREMENTS] = texts.requirementsFailed ? Tr("Steam does not answer, try it later") : Tr("No requirements found on Steam");
        if (!texts.reviews.empty()) LayoutReviews(texts.reviews);
        else gNote[PAGE_REVIEWS] = texts.reviewsFailed ? Tr("Steam does not answer, try it later") : Tr("No reviews found on Steam");
    }
    gShown += (gScroll - gShown) * (1.0f - expf(-dt * 14.0f));
}

// Scrolls by some pixels, never past the ends.
void DetailsPageScroll(float pixels) { gScroll = fminf(fmaxf(gScroll + pixels, 0.0f), MaxScroll()); }
// Is the text longer than its box?
bool DetailsPageCanScroll(void)      { return MaxScroll() > 0.0f; }
// Is it scrolled to the top? Then UP leaves the text.
bool DetailsPageAtTop(void)          { return gScroll <= 0.5f; }
// Is it scrolled to the end?
bool DetailsPageAtBottom(void)       { return gScroll >= MaxScroll() - 0.5f; }

// Draws the text of the page in its box, "focused" = the arrows scroll it.
void DrawDetailsPage(int page, bool focused)
{
    const char* note = !gReady ? Tr("Loading...") : gNote[page];
    if (note)
    {
        UiTextMiddle(note, (int)(kBox.x + (kBox.width - UiMeasure(note, 18)) / 2.0f), kBox.y + kBox.height / 2.0f, 18, Fade(UiTextInkSmall(), 0.6f * gFade));
        return;
    }

    // Lines fade out at both ends; at the very start (end) there is nothing more, so the first (last) one is fully visible
    const float fade = 18.0f, maxScroll = MaxScroll();
    const float edgeTop = kBox.y - fmaxf(fade - 2.0f * gShown, 0.0f);
    const float edgeBottom = kBox.y + kBox.height + fmaxf(fade - 2.0f * (maxScroll - gShown), 0.0f);
    for (const Line& l : gLines[page])
    {
        float y = kBox.y + l.y - gShown, half = l.size * 0.5f;
        float vis = fminf(fmaxf(fminf(y - half - edgeTop, edgeBottom - y - half) / fade, 0.0f), 1.0f) * gFade;
        if (vis <= 0.0f) continue;
        const Color color = Fade(l.color.r == 255 && l.color.g == 255 && l.color.b == 255 ? (l.size <= 16 ? UiTextInkSmall() : UiTextInk()) : l.color, l.color.a / 255.0f * vis);
        if (l.mark == HW_OK)       DrawCheckMark(Vector2{ kBox.x + l.x, roundf(y) }, (float)l.size, color);
        else if (l.mark == HW_CLOSE) DrawAboutMark(Vector2{ kBox.x + l.x, roundf(y) }, (float)l.size, color);
        else if (l.mark == HW_LOW) DrawCrossMark(Vector2{ kBox.x + l.x, roundf(y) }, (float)l.size, color);
        else UiTextMiddle(l.text.c_str(), (int)(kBox.x + l.x), roundf(y), l.size, color);
    }

    // Brighter while UP / DOWN scroll the text
    if (maxScroll > 0.0f)
    {
        const float x = kBox.x + kBox.width - 4.0f, barH = fmaxf(kBox.height * kBox.height / gHeight[page], 24.0f);
        DrawRectangleRounded(Rectangle{ x, kBox.y, 4.0f, kBox.height }, 1.0f, 4, UiFill((focused ? 0.2f : 0.1f) * gFade));
        DrawRectangleRounded(Rectangle{ x, kBox.y + (kBox.height - barH) * gShown / maxScroll, 4.0f, barH }, 1.0f, 4,
            Fade(UiTextInk(), (focused ? 1.0f : 0.5f) * gFade));
    }
}
