// Text of ui.h: the font, measuring, wrapping, lines centered by their capital letters
#include "ui/draw/ui.h"

#include "rlgl.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

Font gFont;

// Draws a text in the font of the app, x and y are its top left corner.
void UiText(const char* text, int x, int y, int fontSize, Color color)
{
    DrawTextEx(gFont, text, Vector2{ (float)x, (float)y }, (float)fontSize, FONT_SPACING, color);
}

// Width of a text in px.
int UiMeasure(const char* text, int fontSize)
{
    return (int)MeasureTextEx(gFont, text, (float)fontSize, FONT_SPACING).x;
}

// Draws a text with its middle at centerX.
void DrawTextCentered(const char* text, int centerX, int y, int fontSize, Color color)
{
    UiText(text, centerX - UiMeasure(text, fontSize) / 2, y, fontSize, color);
}

// Makes the font smaller until the text fits, but not smaller than minSize.
int UiFitSize(const char* text, int size, int maxWidth, int minSize)
{
    while (size > minSize && UiMeasure(text, size) > maxWidth) size -= 2;
    return size;
}

// Cuts a long text and adds "...".
std::string UiCutText(const char* text, int size, int maxWidth)
{
    std::string s = text;
    if (UiMeasure(text, size) <= maxWidth) return s;
    while (!s.empty())
    {
        while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();       // Whole UTF-8 letter
        if (!s.empty()) s.pop_back();
        while (!s.empty() && s.back() == ' ') s.pop_back();
        std::string cut = s + "\xE2\x80\xA6";
        if (UiMeasure(cut.c_str(), size) <= maxWidth) return cut;
    }
    return s;
}

// Word wrap: fills up to "maxLines" lines no wider than maxW; returns the number of lines,
// "more" = text left over that did not fit
static int WrapText(const char* text, int fontSize, int maxW, char lines[][256], int maxLines, bool& more)
{
    int count = 0;
    const char* p = text;
    while (*p == ' ') p++;
    while (*p && count < maxLines)
    {
        int len = 0, fit = 0;
        char* out = lines[count];
        for (;;)
        {
            int end = len;
            while (p[end] && p[end] != ' ' && end < 250) end++;
            snprintf(out, 256, "%.*s", end, p);
            if (fit > 0 && UiMeasure(out, fontSize) > maxW) break;
            fit = end;
            if (!p[end] || end >= 250) break;
            len = end + 1;
        }
        snprintf(out, 256, "%.*s", fit, p);
        p += fit;
        while (*p == ' ') p++;
        count++;
    }
    more = (*p != 0);
    return count;
}

// Breaks a text into lines. When it is too long it ends after the last whole sentence that fits. Returns the
// number of lines.
int UiWrapSentences(const char* source, int fontSize, int maxW, char lines[][256], int maxLines)
{
    char text[1024];                                    // One space between words
    int  n = 0;
    for (const char* s = source; *s && n < (int)sizeof(text) - 1; s++)
        if (*s != ' ' || (n > 0 && text[n - 1] != ' ')) text[n++] = *s;
    text[n] = '\0';

    bool more = false;
    int  count = WrapText(text, fontSize, maxW, lines, maxLines, more);
    // The store text itself already cut with "..." / "\xE2\x80\xA6" (Steam does that): also whole sentences only
    bool cutShort = (n >= 3 && strcmp(text + n - 3, "...") == 0) || (n >= 3 && strcmp(text + n - 3, "\xE2\x80\xA6") == 0);
    if (!more && !cutShort) return count;

    // Shorter and shorter: cut after the last sentence end (". ", "! ", "? ") that still fits
    char cut[1024];
    for (int end = n - 1; end > 0; end--)
    {
        if (!strchr(".!?", text[end - 1]) || text[end] != ' ') continue;
        snprintf(cut, sizeof(cut), "%.*s", end, text);
        count = WrapText(cut, fontSize, maxW, lines, maxLines, more);
        if (!more) return count;
    }

    // Not even one sentence fits: "..." at the end (the store "..." stays when it all fits)
    count = WrapText(text, fontSize, maxW, lines, maxLines, more);
    if (count == 0) return 0;
    char* last = lines[count - 1];
    int   len = (int)strlen(last);
    while (more)
    {
        snprintf(last + len, 256 - len, "...");
        if (UiMeasure(last, fontSize) <= maxW || len == 0) break;
        while (len > 0 && last[len - 1] != ' ') len--;
        while (len > 0 && last[len - 1] == ' ') len--;
    }
    return count;
}

// Distance from the top of a text line to the middle of its capital letters (from the
// glyph of "H" in the loaded font), so texts of different sizes can share one middle line
float UiCapMiddle(int fontSize)
{
    int idx = GetGlyphIndex(gFont, 'H');
    float scale = (float)fontSize / (float)gFont.baseSize;
    return (gFont.glyphs[idx].offsetY + gFont.recs[idx].height / 2.0f) * scale;
}

// Empty space above the capital letters in a line.
float UiCapTop(int fontSize)
{
    int idx = GetGlyphIndex(gFont, 'H');
    return gFont.glyphs[idx].offsetY * (float)fontSize / (float)gFont.baseSize;
}

// Height of the capital letters.
float UiCapHeight(int fontSize)
{
    int idx = GetGlyphIndex(gFont, 'H');
    return gFont.recs[idx].height * (float)fontSize / (float)gFont.baseSize;
}

// Empty space before the first letter. Take it away from x to align a text exactly to an edge.
float UiInkLeft(const char* text, int fontSize)
{
    if (text == NULL || text[0] == 0) return 0.0f;
    int idx = GetGlyphIndex(gFont, (unsigned char)text[0]);
    return gFont.glyphs[idx].offsetX * (float)fontSize / (float)gFont.baseSize;
}

// Where the last letter really ends, counted from x.
float UiInkRight(const char* text, int fontSize)
{
    if (text == NULL || text[0] == 0) return 0.0f;
    int size = 0, idx = GetGlyphIndex(gFont, GetCodepointPrevious(text + strlen(text), &size));
    float empty = gFont.glyphs[idx].advanceX - gFont.glyphs[idx].offsetX - gFont.recs[idx].width;      // Behind the last letter
    return MeasureTextEx(gFont, text, (float)fontSize, FONT_SPACING).x - empty * (float)fontSize / (float)gFont.baseSize;
}

// Draws a text that ends exactly at "right".
void UiTextRight(const char* text, float right, float middleY, int fontSize, Color color)
{
    DrawTextEx(gFont, text, Vector2{ right - UiInkRight(text, fontSize), roundf(middleY - UiCapMiddle(fontSize)) }, (float)fontSize, FONT_SPACING, color);
}

// The first letter itself starts at x, without the small space the font leaves before it
void UiTextEdge(const char* text, float x, int y, int fontSize, Color color)
{
    DrawTextEx(gFont, text, Vector2{ x - UiInkLeft(text, fontSize), (float)y }, (float)fontSize, FONT_SPACING, color);
}

// Draws a text with the middle of its capital letters at middleY, so that it is level with icons next to it.
void UiTextMiddle(const char* text, int x, float middleY, int fontSize, Color color)
{
    DrawTextEx(gFont, text, Vector2{ (float)x, roundf(middleY - UiCapMiddle(fontSize)) }, (float)fontSize, FONT_SPACING, color);
}

// The font is a variable font and raylib loads only its Regular weight, so bold is faked:
// the text drawn twice, the second copy a little to the right (thicker vertical strokes)
void UiTextMiddleBold(const char* text, int x, float middleY, int fontSize, Color color)
{
    float y = roundf(middleY - UiCapMiddle(fontSize));
    float shift = fontSize * 0.035f;     // ~0.8 px at 22 px
    DrawTextEx(gFont, text, Vector2{ (float)x, y }, (float)fontSize, FONT_SPACING, color);
    DrawTextEx(gFont, text, Vector2{ (float)x + shift, y }, (float)fontSize, FONT_SPACING, color);
}

// Loads a TTF so that it stays smooth when drawn much smaller than "size": the glyph
// atlas gets wide padding (so the smaller mipmap levels do not mix neighbouring glyphs)
// and mipmaps with trilinear filtering. raylib's LoadFontEx has neither, which makes a
// 128 px font drawn at 16 px look jagged / pixelated.
Font LoadUiFont(const char* path, int size, const int* codepoints, int count)
{
    Font font = { 0 };
    int dataSize = 0;
    unsigned char* data = LoadFileData(path, &dataSize);
    if (data == NULL) return GetFontDefault();

    font.baseSize = size;
    font.glyphCount = count;
    font.glyphPadding = size / 8;               // 16 px at 128: still 2 px at 1/8 size
    font.glyphs = LoadFontData(data, dataSize, size, codepoints, count, FONT_DEFAULT, &font.glyphCount);
    UnloadFileData(data);
    if (font.glyphs == NULL) return GetFontDefault();

    Image atlas = GenImageFontAtlas(font.glyphs, &font.recs, font.glyphCount, size, font.glyphPadding, 0);
    font.texture = LoadTextureFromImage(atlas);
    UnloadImage(atlas);

    GenTextureMipmaps(&font.texture);
    SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
    return font;
}
