#include "screens/screens.h"
#include "core/storage.h"
#include "screens/details_pages.h"
#include "ui/layout.h"
#include "stores/library/library.h"
#include "stores/shots.h"
#include "stores/store.h"
#include "platform/platform.h"
#include "audio/sound.h"
#include "util/timeutil.h"
#include "ui/widgets/toast.h"
#include "ui/draw/menu_icons.h"
#include "ui/draw/ui.h"
#include "ui/widgets/topbar.h"
#include "ui/language.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace {

const int   kTextX = 520;                               // Left edge of the right side
const float kTextW = SCREEN_W - 60.0f - kTextX;         // Up to the right margin (700 px)
const float kTabsY = TOPBAR_CY;                         // Middle of the page tabs: level with the back arrow, like the tabs of the main menu

// Screenshots: a row of 4 above the buttons, the row shifts when the selection goes past its end
const int   kShotsShown = 4;
const float kShotGap = 12.0f, kShotY = 422.0f;     // The row ends level with the cover (515)
const float kShotW = (kTextW - (kShotsShown - 1) * kShotGap) / kShotsShown;     // 166 px
const float kShotH = 93.0f;                             // 16:9

// Rows from the bottom: the buttons, the screenshots (or the text of the other pages), the page tabs
enum { ROW_BUTTONS, ROW_CONTENT, ROW_TABS };
const char* const kPages[PAGE_COUNT] = { "Overview", "Requirements", "Reviews" };

int   gPage = PAGE_OVERVIEW;    // Shown page, the tabs are in the header row
int   gTab = PAGE_OVERVIEW;     // Focused tab, ENTER shows its page
int   gRow = ROW_BUTTONS;
int   ShownRow() { return BackSelected() ? -1 : gRow; }    // The row with the highlight, none while the back arrow has it
float gTabLine[PAGE_COUNT] = { 0 };     // Line under the focused tab, fades like in the main menu
int   gShot = 0;                // Selected screenshot
int   gFirst = 0;               // First one shown in the row
bool  gViewer = false;          // The selected one over the whole screen
float gViewAnim = 0.0f;         // 0..1 opening of the viewer
int   gViewArrow = 1;            // Its selected arrow: 0 previous, 1 next picture (the X is the back button)
float gArrowAnim[2] = { 0 };    // Their highlights
float gShotFade[SHOTS_MAX] = { 0 };     // Fade in of a loaded picture
float gNoteAnim = 0.0f;         // 0..1 "nothing found" fades in
float gInfoAnim = 0.0f;         // 0..1 the lines from Steam (makers, reviews, tags) fade in
float gTextAnim = 0.0f;         // 0..1 the description fades in, once it is known which lines are above it
float gTextMove = 0.0f;         // 0..1 it is under those lines (slides only when they came very late)
float gWaited = 0.0f;           // Seconds since the details opened

// "80823" -> "80,823"
std::string Thousands(int n)
{
    std::string s = std::to_string(n);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, ",");
    return s;
}

// Place of a tab. Each starts after the one before it, by the width of its text.
Rectangle TabRect(int t)
{
    float x = (float)kTextX;
    for (int i = 0; i < t; i++) x += UiMeasure(Tr(kPages[i]), 22) + 36.0f;
    return Rectangle{ x, kTabsY - 18.0f, (float)UiMeasure(Tr(kPages[t]), 22), 36.0f };
}

// Opens another tab. The focus leaves the content, because the new page has another one.
void OpenPage(int page)
{
    gTab = page;
    if (page == gPage) return;
    gPage = page;
    if (gRow == ROW_CONTENT) gRow = ROW_BUTTONS;
    DetailsPageOpen(page);
    PlayUiSound(SND_TAB);
}

// Small menu of the "..." button: pages of the game on the Steam web
bool  gMoreOpen = false;
float gMoreAnim = 0.0f;
int   gMoreItem = 0;

struct MoreItem { const char* label; std::string url; };

// Items of the "..." menu with the web page each one opens. Add another link here.
std::vector<MoreItem> MoreItems(const Game& g)
{
    SteamInfo info;
    ShotsInfo(info);
    std::string id = (g.store >= 0 && strcmp(GetStore(g.store)->Id(), "steam") == 0) ? g.storeId : info.appId;
    if (id.empty())                                             // Not found by its title
        return { { Tr("Search on Steam"), "https://store.steampowered.com/search/?term=" + UrlEncode(g.title) } };
    return { { Tr("Steam page"), "https://store.steampowered.com/app/" + id + "/" },
             { Tr("Guides from players"), "https://steamcommunity.com/app/" + id + "/guides/" } };
}

// Above the "..." button; row -1 = the whole menu
Rectangle MoreRect(int row, int count)
{
    const float w = 260.0f, rowH = 44.0f, pad = 8.0f;
    Rectangle b = GetDetailButtonRect(2);
    Rectangle all = { b.x, b.y - 16.0f - count * rowH - 2 * pad, w, count * rowH + 2 * pad };
    return row < 0 ? all : Rectangle{ all.x + pad, all.y + pad + row * rowH, w - 2 * pad, rowH };
}

// The viewer has its buttons on dark strips: the X at the top, the arrows with the counter between them at the bottom, as far from the edge
const float kViewStrip = 170.0f;
// Middle of the arrows under a large picture: 0 = back, 1 = next.
Vector2 ViewArrowCenter(int arrow) { return Vector2{ SCREEN_W / 2.0f + (arrow == 0 ? -80.0f : 80.0f), SCREEN_H - BackButtonCenter().y }; }

// Place of a small picture in the row, counted from the first visible one.
Rectangle ShotRect(int i) { return Rectangle{ kTextX + (i - gFirst) * (kShotW + kShotGap), kShotY, kShotW, kShotH }; }

// Moves the row of pictures so that the selected one can be seen.
void KeepShotVisible(void)
{
    if (gShot < gFirst) gFirst = gShot;
    if (gShot > gFirst + kShotsShown - 1) gFirst = gShot - kShotsShown + 1;
}

} // namespace

// Input of the game details: tabs, buttons, pictures, "..." menu and the large picture.
void UpdateDetailsScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    if (ShotsSelect(app.games[app.currentGame]))            // Another game: from the start
    {
        gRow = ROW_BUTTONS;
        gPage = gTab = PAGE_OVERVIEW;
        gShot = gFirst = 0;
        for (float& a : gTabLine) a = 0.0f;
        DetailsPagesReset();
        gViewer = false;
        gViewAnim = 0.0f;
        gMoreOpen = false;
        gMoreAnim = 0.0f;
        gInfoAnim = gNoteAnim = 0.0f;
        gTextAnim = gTextMove = gWaited = 0.0f;
        for (float& a : gShotFade) a = 0.0f;
    }
    const int shots = ShotsCount();
    for (int i = 0; i < shots; i++)
    {
        Texture2D tex;
        if (ShotThumb(i, tex)) gShotFade[i] = fminf(gShotFade[i] + f.dt * 4.0f, 1.0f);
    }
    gViewAnim += ((gViewer ? 1.0f : 0.0f) - gViewAnim) * (1.0f - expf(-f.dt * 16.0f));
    SteamInfo info;
    if (ShotsInfo(info)) gInfoAnim += (1.0f - gInfoAnim) * (1.0f - expf(-f.dt * 10.0f));
    gWaited += f.dt;
    const bool known = ShotsInfoKnown();
    if (known && gTextAnim <= 0.0f) gTextMove = 1.0f;       // Not visible yet: right in its place
    if (known) gTextMove += (1.0f - gTextMove) * (1.0f - expf(-f.dt * 10.0f));
    if (known || gWaited > 2.0f) gTextAnim += (1.0f - gTextAnim) * (1.0f - expf(-f.dt * 10.0f));    // Slow internet: no longer than 2 s

    bool left = NavLeft();              // Held arrows repeat
    bool right = NavRight();
    bool up = IsKeyPressed(KEY_UP) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP));
    bool down = IsKeyPressed(KEY_DOWN) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN));
    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));

    // ----- Screenshot over the whole screen: LEFT / RIGHT select an arrow, ENTER shows that picture (after the last one the first).
    // UP selects the X, like the back arrow. ESC or a click on the picture closes it too -----
    if (gViewer)
    {
        const bool hadBack = BackSelected(), arrows = shots > 1;
        const int  oldArrow = gViewArrow;
        back = UpdateBackButton(f, up, down, true);
        if (hadBack || BackSelected()) left = right = confirm = false;
        if (left)  gViewArrow = 0;
        if (right) gViewArrow = 1;
        for (int i = 0; i < 2 && arrows; i++)
        {
            if (!CheckCollisionPointCircle(f.mouse, ViewArrowCenter(i), TOPBAR_AVATAR_SIZE / 2.0f + 6.0f)) continue;
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f || MouseClicked()) { gViewArrow = i; UnselectBack(); }
            if (MouseClicked()) confirm = true;
        }
        if (arrows && gViewArrow != oldArrow) PlayUiSound(SND_MOVE);
        if (confirm && arrows)
        {
            gShot = (gShot + (gViewArrow == 0 ? shots - 1 : 1)) % shots;
            PlayUiSound(SND_TAB);
        }
        KeepShotVisible();
        ShotWantFull(gShot);
        const bool onPicture = f.mouse.y > kViewStrip && f.mouse.y < SCREEN_H - kViewStrip;      // Not next to a button by mistake
        if (back || (confirm && !arrows) || (MouseClicked() && onPicture)) { gViewer = false; UnselectBack(); PlayUiSound(SND_CLOSE); }
        return;
    }

    // ----- Menu of the "..." button: gets all the input while it is open -----
    gMoreAnim += ((gMoreOpen ? 1.0f : 0.0f) - gMoreAnim) * (1.0f - expf(-f.dt * 18.0f));
    if (gMoreOpen)
    {
        std::vector<MoreItem> items = MoreItems(app.games[app.currentGame]);
        int count = (int)items.size(), oldItem = gMoreItem;
        if (gMoreItem >= count) gMoreItem = count - 1;
        if (NavUp() && gMoreItem > 0)           gMoreItem--;
        if (NavDown() && gMoreItem < count - 1) gMoreItem++;
        bool hit = false;
        for (int i = 0; i < count; i++)
            if (CheckCollisionPointRec(f.mouse, MoreRect(i, count)))
            {
                hit = true;
                if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f || MouseClicked()) gMoreItem = i;
            }
        if (gMoreItem != oldItem) PlayUiSound(SND_MOVE);
        if (confirm || (hit && MouseClicked()))
        {
            PlayUiSound(SND_SELECT);
            OpenUrl(items[gMoreItem].url);
            ShowToast(app, MI_GLOBE, 2.5f, Tr("Opening in the web browser"));
            gMoreOpen = false;
        }
        else if (back || MouseClicked()) { gMoreOpen = false; PlayUiSound(SND_CLOSE); }
        DetailsPageUpdate(gPage, f.dt);
        return;
    }

    // ----- Pages: TAB / SHIFT+TAB, RB / LB, a click or ENTER on a tab (store games only) -----
    const bool tabs = app.games[app.currentGame].store >= 0;
    if (tabs)
    {
        bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        bool next = (IsKeyPressed(KEY_TAB) && !shift) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1));
        bool prev = (IsKeyPressed(KEY_TAB) && shift) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1));
        if (next)      OpenPage((gPage + 1) % PAGE_COUNT);
        else if (prev) OpenPage((gPage + PAGE_COUNT - 1) % PAGE_COUNT);
        for (int t = 0; t < PAGE_COUNT; t++)
            if (MouseClicked() && CheckCollisionPointRec(f.mouse, TabRect(t))) OpenPage(t);
    }
    DetailsPageUpdate(gPage, f.dt);

    // ----- Back arrow in the corner: UP from the highest row, or LEFT from the first tab; RIGHT / DOWN leave it -----
    const bool hadBack = BackSelected();
    const bool atTop = gRow == ROW_TABS || (!tabs && (gRow == ROW_CONTENT || shots == 0));
    back = UpdateBackButton(f, up, down, atTop);
    if (!back && hadBack && BackSelected() && right) UnselectBack();
    else if (!back && !hadBack && gRow == ROW_TABS && gTab == 0 && left) SelectBack();
    if (hadBack || BackSelected()) left = right = up = down = confirm = false;

    // ----- Move the highlight: UP / DOWN between the rows, a long text scrolls first -----
    const bool overview = (gPage == PAGE_OVERVIEW);
    const bool content = overview ? shots > 0 : DetailsPageCanScroll();
    int oldButton = app.detailButton, oldRow = gRow, oldShot = gShot, oldTab = gTab;
    if (gRow == ROW_CONTENT && !overview)
    {
        if (up && DetailsPageAtTop())            gRow = ROW_TABS;
        else if (down && DetailsPageAtBottom())  gRow = ROW_BUTTONS;
        else if (NavUp())                        DetailsPageScroll(-69.0f);
        else if (NavDown())                      DetailsPageScroll(69.0f);
    }
    else if (up && gRow != ROW_TABS)      gRow = (gRow == ROW_BUTTONS && content) ? ROW_CONTENT : tabs ? ROW_TABS : gRow;
    else if (down && gRow != ROW_BUTTONS) gRow = (gRow == ROW_TABS && content) ? ROW_CONTENT : ROW_BUTTONS;
    if (!overview) DetailsPageScroll(-MouseWheel() * 60.0f);

    if (gRow == ROW_TABS && oldRow == ROW_TABS)
    {
        // Only the focus moves, like in the main menu
        if (left && gTab > 0)                    gTab--;
        else if (right && gTab < PAGE_COUNT - 1) gTab++;
        if (confirm) { OpenPage(gTab); oldTab = gTab; confirm = false; }
    }
    else if (gRow == ROW_TABS) oldTab = gTab = gPage;       // Came up to the tabs: the shown one
    else if (overview && gRow == ROW_CONTENT && oldRow == ROW_CONTENT)
    {
        if (left && gShot > 0)          gShot--;
        if (right && gShot < shots - 1) gShot++;
        KeepShotVisible();
    }
    else if (gRow == ROW_BUTTONS && oldRow == ROW_BUTTONS)
    {
        if (left && app.detailButton > 0)                   app.detailButton--;
        if (right && app.detailButton < DETAIL_BUTTONS - 1)  app.detailButton++;
    }

    // Mouse: moving over a button / screenshot highlights it, clicking presses it
    bool moved = (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f);
    for (int b = 0; b < DETAIL_BUTTONS; b++)
    {
        if (CheckCollisionPointRec(f.mouse, GetDetailButtonRect(b)))
        {
            if (moved) { app.detailButton = b; gRow = ROW_BUTTONS; UnselectBack(); }
            if (MouseClicked()) { app.detailButton = b; gRow = ROW_BUTTONS; confirm = true; }
        }
    }
    for (int i = gFirst; overview && i < shots && i < gFirst + kShotsShown; i++)
    {
        if (CheckCollisionPointRec(f.mouse, ShotRect(i)))
        {
            if (moved) { gShot = i; gRow = ROW_CONTENT; UnselectBack(); }
            if (MouseClicked()) { gShot = i; gRow = ROW_CONTENT; confirm = true; }
        }
    }
    if (app.detailButton != oldButton || gRow != oldRow || gShot != oldShot || gTab != oldTab) PlayUiSound(SND_MOVE);

    // Go back to the menu
    if (back)
    {
        PlayUiSound(SND_BACK);
        ShotsClear();
        app.screen = SCREEN_MENU;
        app.fade = 1.0f;
    }
    else if (confirm && gRow == ROW_CONTENT && gPage == PAGE_OVERVIEW)
    {
        PlayUiSound(SND_OPEN);
        gViewer = true;
        gViewArrow = 1;
        ShotWantFull(gShot);
    }
    else if (confirm && gRow == ROW_BUTTONS)
    {
        Game* g = &app.games[app.currentGame];

        switch (app.detailButton)
        {
        case 0:     // PLAY
            if (g->store >= 0)
            {
                // Store game: the store's own client starts it (installing comes later)
                GameStore* store = GetStore(g->store);
                if (g->installed)
                {
                    PlayUiSound(SND_LAUNCH);
                    store->Launch(g->storeId);
                    ShowToast(app, MI_GAMEPAD, 2.5f, Tr("Starting %s in %s"), g->title, store->Name());
                }
                else
                {
                    PlayUiSound(SND_SELECT);
                    store->Install(g->storeId);           // Opens the install in the store app
                    ShowToast(app, MI_BAG, 2.5f, Tr("Installing %s in %s"), g->title, store->Name());
                }
            }
            else
            {
                // Demo game: fake loading screen
                PlayUiSound(SND_LAUNCH);
                app.loadProgress = 0.0f;
                app.screen = SCREEN_LOADING;
                app.fade = 1.0f;
            }
            break;

        case 1:     // Toggle favorite (the button label updates automatically)
            g->favorite = !g->favorite;
            PlayUiSound(g->favorite ? SND_FAVORITE : SND_OFF);
            AppSaveActive(app);
            break;

        case 2:     // "...": the menu above the button
            PlayUiSound(SND_OPEN);
            gMoreOpen = true;
            gMoreItem = 0;
            break;
        }
    }
}

// Page 1: facts, description and screenshots under the title
static void DrawOverview(const Game& game, float pulse, bool whiteRing)
{
    const Game* g = &game;
    const int   textX = kTextX;

    // One line: store / genre badge, install state (store games), play time, rating (demo games)
    const float rowY = 202.0f;
    int genreW = UiMeasure(g->genre, 20) + 30;
    DrawRectangleRounded(Rectangle{ (float)textX, rowY - 17.0f, (float)genreW, 34 }, 0.5f, 8, UiFill(0.2f));
    UiTextMiddle(g->genre, textX + 15, rowY, 20, UiTextInk());
    int infoX = textX + genreW + 20;
    char line[256];
    if (g->store >= 0) snprintf(line, sizeof(line), "%s  -  %s", LibraryGameState(*g).c_str(), TextFormat(Tr("Play time: %s"), FormatPlaytime(g->playSeconds)));
    else               snprintf(line, sizeof(line), Tr("Play time: %s"), FormatPlaytime(g->playSeconds));
    int lineSize = UiFitSize(line, 19, SCREEN_W - 60 - infoX, 14);
    UiTextMiddle(line, infoX, rowY, lineSize, Fade(UiTextInkSmall(), 0.9f));
    if (g->rating > 0) DrawRating(g->rating, infoX + UiMeasure(line, lineSize) + 24.0f, rowY);

    SteamInfo info;
    ShotsInfo(info);
    float y = 236.0f;                   // Row of the next line, the description comes under them

    // Year, developer and publisher
    std::string made = info.year > 0 ? std::to_string(info.year) : "";
    auto add = [&made](const std::string& part) { made += (made.empty() ? "" : "  -  ") + part; };
    if (!info.developer.empty() && info.developer == info.publisher) add(TextFormat(Tr("Developer and publisher: %s"), info.developer.c_str()));
    else
    {
        if (!info.developer.empty()) add(TextFormat(Tr("Developer: %s"), info.developer.c_str()));
        if (!info.publisher.empty()) add(TextFormat(Tr("Publisher: %s"), info.publisher.c_str()));
    }
    if (!made.empty())
    {
        UiTextMiddle(made.c_str(), textX, y, UiFitSize(made.c_str(), 19, (int)kTextW, 13), Fade(UiTextInkSmall(), 0.9f * gInfoAnim));
        y += 28.0f;
    }

    // What the players on Steam think: the verdict in the Steam colors, share of positive ones, how many
    if (info.count > 0)
    {
        Color verdict = info.percent >= 70 ? Color{ 102, 192, 244, 255 } : info.percent >= 40 ? Color{ 214, 184, 120, 255 } : Color{ 224, 110, 80, 255 };
        UiTextMiddle(Tr(info.label.c_str()), textX, y, 20, Fade(verdict, gInfoAnim));
        std::string rest = TextFormat(Tr("%d%% of %s Steam reviews are positive"), info.percent, Thousands(info.count).c_str());
        UiTextMiddle(rest.c_str(), textX + UiMeasure(Tr(info.label.c_str()), 20) + 14, y, 19, Fade(UiTextInkSmall(), 0.9f * gInfoAnim));
        y += 32.0f;
    }

    // Tags of the game on Steam, as many as fit in one row
    if (!info.tags.empty())
    {
        float x = (float)textX;
        for (const std::string& tag : info.tags)
        {
            float w = UiMeasure(tag.c_str(), 16) + 24.0f;
            if (x + w > textX + kTextW) break;
            DrawSoftRoundedRect(Rectangle{ x, y - 13.0f, w, 26.0f }, 8.0f, UiFill(0.16f * gInfoAnim));
            UiTextMiddle(tag.c_str(), (int)x + 12, y, 16, Fade(UiTextInkSmall(), 0.85f * gInfoAnim));
            x += w + 8.0f;
        }
        y += 38.0f;
    }

    // Description: longer texts end after a whole sentence
    const char* summary = g->store >= 0 ? LibraryGameSummary(*g) : g->description;
    if (summary)
    {
        float top = roundf(242.0f + (fmaxf(y, 242.0f) - 242.0f) * gTextMove);     // Makes room for the lines above
        char lines[3][256];
        int  count = UiWrapSentences(summary, 20, (int)kTextW, lines, 3);
        for (int i = 0; i < count; i++) UiTextMiddle(lines[i], textX, top + i * 26.0f, 20, Fade(UiTextInkSmall(), 0.9f * gTextAnim));
    }

    // ----- Screenshots ------------------------------------------------------
    const int shots = ShotsCount();

    // Nothing at all: said like on the other pages, in the same place. Not while something can still come
    const bool nothing = !summary && shots == 0 && info.Empty() && ShotsInfoKnown() && LibrarySummaryKnown(*g);
    gNoteAnim = nothing ? gNoteAnim + (1.0f - gNoteAnim) * (1.0f - expf(-GetFrameTime() * 10.0f)) : 0.0f;
    if (nothing)
    {
        const char* note = Tr("No information found on Steam");
        UiTextMiddle(note, (int)(textX + (kTextW - UiMeasure(note, 18)) / 2.0f), 353.5f, 18, Fade(UiTextInkSmall(), 0.6f * gNoteAnim));
    }
    for (int i = gFirst; i < shots && i < gFirst + kShotsShown; i++)
    {
        Rectangle r = ShotRect(i);
        bool      sel = (ShownRow() == ROW_CONTENT && i == gShot);
        if (sel && !TILE_FOCUS_RING)
            DrawRectangleRec(Rectangle{ r.x - 7, r.y - 7, r.width + 14, r.height + 14 }, Fade(WHITE, 0.15f + 0.15f * pulse));
        DrawSoftRoundedGradient(r, TILE_RADIUS, Fade(BLACK, 0.45f), Fade(BLACK, 0.45f));
        Texture2D tex;
        if (ShotThumb(i, tex)) DrawCoverImage(tex, r, BLACK, gShotFade[i], TILE_RADIUS);
        static float ring[SHOTS_MAX] = { 0 };           // The focus ring of the game tiles, fades in and out in place
        ButtonFocus(ring[i], sel, GetFrameTime());
        if (TILE_FOCUS_RING) DrawFocusRing(r, TILE_RADIUS, ring[i], whiteRing ? WHITE : BLANK);     // Like the games in the main menu
        else if (sel) DrawRectangleLinesEx(Rectangle{ r.x - 3, r.y - 3, r.width + 6, r.height + 6 }, 3, WHITE);
    }
    if (shots > kShotsShown)            // More than the row shows: which one is selected
    {
        char counter[16];
        snprintf(counter, sizeof(counter), "%d / %d", gShot + 1, shots);
        UiTextMiddle(counter, SCREEN_W - 60 - UiMeasure(counter, 15), kShotY + kShotH + 18.0f, 15, Fade(UiTextInk(), gRow == ROW_CONTENT ? 0.8f : 0.5f));
    }
}

// Draws the game details: cover on the left, title, tabs with their content and buttons on the right.
void DrawDetailsScreen(const App& app, const Frame& f)
{
    const Game* g = &app.games[app.currentGame];
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
    const int shots = ShotsCount();

    // Same themed background as the menu, slightly darkened
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    // Darker, so the text stays readable: everywhere, or only behind the text (fades in behind the cover, full where the text starts)
    if (DETAILS_SHADE_FULL) DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, DETAILS_SHADE));
    else
    {
        DrawRectangleGradientH(240, 0, kTextX - 240, SCREEN_H, Fade(BLACK, 0.0f), Fade(BLACK, DETAILS_SHADE));
        DrawRectangle(kTextX, 0, SCREEN_W - kTextX, SCREEN_H, Fade(BLACK, DETAILS_SHADE));
    }

    // Header
    if (!gViewer) DrawBackButton();         // The viewer has its X there
    if (g->store >= 0)
        for (int t = 0; t < PAGE_COUNT; t++)
        {
            Rectangle r = TabRect(t);
            UiTextMiddle(Tr(kPages[t]), (int)r.x, kTabsY, 22, t == gPage || (ShownRow() == ROW_TABS && t == gTab) ? UiTextInk() : Fade(UiTextInk(), 0.45f));
            gTabLine[t] += ((ShownRow() == ROW_TABS && t == gTab ? 1.0f : 0.0f) - gTabLine[t]) * (1.0f - expf(-f.dt * 18.0f));
            if (gTabLine[t] < 0.01f) continue;
            float x = roundf(r.x + UiInkLeft(Tr(kPages[t]), 22));
            DrawTabLine(x, roundf(r.x + r.width), roundf(kTabsY + UiCapHeight(22) / 2.0f + 12.0f), GetTabLineThick(app.settings),
                Fade(app.settings.whiteTabLine ? WHITE : FocusRingTint(), (0.6f + 0.4f * pulse) * gTabLine[t]));
        }
#if TOPBAR_LINE
    DrawLine(60, 100, SCREEN_W - 60, 100, Fade(UiInk(), 0.3f));   // Line under the top bar
#endif

    // ----- Cover (left side) ------------------------------------------------
    Rectangle cover = { 150, 125, 260, 390 };       // Portrait 2:3, like the store covers
    Texture2D portrait;
    const bool havePortrait = LibraryPortraitCover(*g, portrait);
    if (DETAILS_COVER_OWN_SHAPE && havePortrait)    // A squarer one: the same width, less high
    {
        const float aspect = (float)portrait.width / portrait.height;
        if (aspect - cover.width / cover.height >= 0.2f) cover.height = roundf(cover.width / aspect);
    }
    if (TILE_SHADOW)                                // Like the tiles in the main menu
        DrawSoftRoundedRect(Rectangle{ cover.x + 6, cover.y + 6, cover.width, cover.height }, TILE_RADIUS, Fade(BLACK, 0.35f));

    if (havePortrait)                       DrawCoverImage(portrait, cover, g->color, 1.0f, TILE_RADIUS);
    else if (g->coverState == COVER_READY)  DrawCoverImage(g->cover, cover, g->color, 1.0f, TILE_RADIUS);    // Wide art while the portrait loads
    else
    {
        const bool loading = g->coverState == COVER_ON_DISK || g->coverState == COVER_DECODING;
        DrawCoverPlaceholder(cover, TILE_RADIUS, loading ? NULL : g->title, 22, 1.0f);
    }

    if (DETAILS_COVER_FRAME) DrawRectangleLinesEx(cover, 3, Fade(WHITE, 0.8f));
    if (g->favorite)
        DrawStarShape(Vector2{ cover.x + cover.width - 28, cover.y + 28 }, 15.0f, Color{ 255, 200, 40, 255 });

    // ----- Info (right side) ------------------------------------------------
    const int textX = kTextX;
    int titleSize = UiFitSize(g->title, 56, (int)kTextW, 20);     // Long titles get smaller
    UiTextMiddle(UiCutText(g->title, titleSize, (int)kTextW).c_str(), textX, 150.0f, titleSize, UiTextInk());

    if (gPage == PAGE_OVERVIEW) DrawOverview(*g, pulse, app.settings.whiteTileRing);
    else DrawDetailsPage(gPage, ShownRow() == ROW_CONTENT);

    // ----- Buttons ----------------------------------------------------------
    const char* playLabel = (g->store >= 0 && !g->installed) ? Tr("Install") : Tr("Play Game");
    const char* labels[DETAIL_BUTTONS] = { playLabel, g->favorite ? Tr("Remove favorite") : Tr("Add favorite"), Tr("More") };

    BlurScreen(GetBlur(app.settings));     // For the buttons
    for (int b = 0; b < DETAIL_BUTTONS; b++)
    {
        Rectangle br = GetDetailButtonRect(b);
        bool      sel = (ShownRow() == ROW_BUTTONS && b == app.detailButton);     // Not while a screenshot is selected

        // The same look as in the main menu
        float   radius = (b == 0 && !BUTTON_PILL) ? 8.0f : br.height / 2.0f;
        Vector2 mid = { br.x + br.width / 2.0f, br.y + br.height / 2.0f };
        static float focusAnim[DETAIL_BUTTONS] = { 0 };
        float   focus = ButtonFocus(focusAnim[b], sel, f.dt);
        Color   ink = ButtonFillInk(focus);
        DrawBlur(br, radius, 1.0f);
        DrawButtonShape(br, radius, focus);

        if (b == 0)
        {
            const int size = UiFitSize(labels[b], BUTTON_TEXT, (int)br.width - 40, 14);
            float inkL = UiInkLeft(labels[b], size);        // The visible letters centered
            UiTextMiddle(labels[b], (int)roundf(mid.x - (UiMeasure(labels[b], size) + inkL) / 2.0f), mid.y, size, ink);
        }
        else if (b == 1) DrawStarShape(mid, 12.0f, !g->favorite || (sel && GetButtonStyle() == BUTTON_COLOR) ? ink : sel && (FOCUS_WHITE || GetButtonStyle() >= BUTTON_WHITE) ? Color{ 235, 165, 0, 255 } : Color{ 255, 200, 40, 255 });
        else
            for (int i = -1; i <= 1; i++) DrawSmoothDot(Vector2{ mid.x + i * 9.0f, mid.y }, 2.6f, ink);

        if (focus > 0.0f && b > 0)                                  // Only an icon: its name under it
            UiTextMiddle(labels[b], (int)roundf(mid.x - UiMeasure(labels[b], 15) / 2.0f), br.y + br.height + 20.0f, 15, Fade(UiTextInk(), 0.8f * focus));
    }

    // ----- Menu of the "..." button -------------------------------------------
    if (gMoreAnim > 0.01f)
    {
        std::vector<MoreItem> items = MoreItems(*g);
        int   count = (int)items.size();
        float rise = roundf((1.0f - gMoreAnim) * 10.0f);                // Slides up a little while it fades in
        Rectangle all = MoreRect(-1, count);
        all.y += rise;
        DrawPopupWindow(all, gMoreAnim);
        for (int i = 0; i < count; i++)
        {
            Rectangle r = MoreRect(i, count);
            r.y += rise;
            bool sel = (i == gMoreItem);
            DrawFocusBox(r, POPUP_RADIUS - (r.x - all.x), 0.0f, sel ? 1.0f : 0.0f, gMoreAnim);
            UiTextMiddle(items[i].label, (int)r.x + 16, r.y + r.height / 2.0f, UiFitSize(items[i].label, 20, (int)r.width - 32, 13), Fade(ButtonInk(sel ? 1.0f : 0.0f), gMoreAnim));
        }
    }

    if (gViewAnim < 0.99f || !gViewer)
    {
        const char* hints = gMoreOpen ? "[^][v] Move    [ENTER] Open    [ESC] Close"
            : gRow == ROW_TABS ? "[<][>] Select    [ENTER] Show    [v] Down    [ESC] Back"
            : gRow == ROW_CONTENT && gPage == PAGE_OVERVIEW ? "[<][>] Move    [ENTER] Show    [v] Buttons    [ESC] Back"
            : gRow == ROW_CONTENT ? "[^][v] Scroll    [TAB] Page    [ESC] Back"
            : g->store >= 0 ? "[<][>] Move    [TAB] Page    [ENTER] Select    [ESC] Back"
            : "[<][>] Move    [ENTER] Select    [ESC] Back";
        DrawBottomHints(gMoreOpen ? hints : BackHints(hints), 1.0f - gViewAnim);
    }

    // ----- The selected screenshot over the whole screen ----------------------
    if (gViewAnim > 0.01f)
    {
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, gViewAnim));
        Texture2D tex;
        if (ShotFull(gShot, tex) || ShotThumb(gShot, tex))          // The small one until the full one is there
        {
            float     scale = fminf((float)SCREEN_W / tex.width, (float)SCREEN_H / tex.height) * (0.94f + 0.06f * gViewAnim);
            Rectangle r = { (SCREEN_W - tex.width * scale) / 2.0f, (SCREEN_H - tex.height * scale) / 2.0f, tex.width * scale, tex.height * scale };
            DrawTexturePro(tex, Rectangle{ 0, 0, (float)tex.width, (float)tex.height }, r, Vector2{ 0, 0 }, 0.0f, Fade(WHITE, gViewAnim));
        }
        const Color dark = Fade(BLACK, 0.8f * gViewAnim), clear = Fade(BLACK, 0.0f);
        DrawRectangleGradientV(0, 0, SCREEN_W, (int)kViewStrip, dark, clear);
        DrawRectangleGradientV(0, SCREEN_H - (int)kViewStrip, SCREEN_W, (int)kViewStrip, clear, dark);
        DrawBottomHints(gViewer && BackSelected() ? "[v] Down    [ENTER] / [ESC] Close" : "[<][>] Move    [ENTER] Select    [ESC] Close", gViewAnim);      // First: it darkens the bottom too
        DrawCloseButton(gViewAnim);
        if (shots > 1)
        {
            for (int i = 0; i < 2; i++)
                DrawTopBarButton(i == 0 ? MI_BACK : MI_NEXT, ViewArrowCenter(i), i == 0 ? Tr("Previous") : Tr("Next"), gViewer && !BackSelected() && gViewArrow == i,
                    gArrowAnim[i], nullptr, WHITE, 24.0f, gViewAnim);
            char counter[16];
            snprintf(counter, sizeof(counter), "%d / %d", gShot + 1, shots);
            UiTextMiddle(counter, (int)roundf(SCREEN_W / 2.0f - (UiInkLeft(counter, 20) + UiInkRight(counter, 20)) / 2.0f), ViewArrowCenter(0).y, 20, Fade(WHITE, gViewAnim));
        }
    }

}
