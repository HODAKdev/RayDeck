// Search of the main menu (the magnifying glass behind the tabs): the same keyboard as for the name of a profile.
// OK shows the found games in the row of the menu (FILTER_SEARCH), until another tab is chosen or ESC is pressed.
#include "screens/screens.h"
#include "audio/sound.h"
#include "ui/keyboard.h"
#include "ui/language.h"
#include "ui/ui.h"
#include "util/search.h"

#include <stdio.h>
#include <string>

void OpenSearch(App& app)
{
    TextInputBegin(app.input, app.search, SEARCH_MAX_LEN, false, false);     // Starts with the last search while it is shown
    while (GetCharPressed() > 0) {}
    PlayUiSound(SND_PAGE);
    app.screen = SCREEN_SEARCH;
    app.fade = 1.0f;
}

void EndSearch(App& app)
{
    app.search[0] = '\0';
    if (app.filter != FILTER_SEARCH) return;
    app.filter = app.searchFrom;
    app.selected = app.filterSelected[app.filter];      // Kept in the list by main.cpp if it got shorter
    app.scroll = (float)app.selected;
    app.menuRow = 0;
}

static int CountFound(const App& app, const char* text)
{
    char query[SEARCH_TEXT_MAX];
    SearchText(text, query, sizeof(query));
    int found = 0;
    for (const Game& g : app.games) if (TitleMatches(g.title, query)) found++;
    return found;
}

static void ConfirmSearch(App& app)
{
    TextInputTrim(app.input);
    if (app.input.len > 0 && CountFound(app, app.input.text) == 0)
    {
        PlayUiSound(SND_ERROR);
        snprintf(app.input.message, sizeof(app.input.message), "%s", Tr("No game found"));
        return;
    }

    PlayUiSound(SND_SELECT);
    if (app.input.len == 0) EndSearch(app);             // Nothing typed: back to the tab
    else
    {
        if (app.filter != FILTER_SEARCH)
        {
            app.filterSelected[app.filter] = app.selected;
            app.searchFrom = app.filter;
        }
        snprintf(app.search, sizeof(app.search), "%s", app.input.text);
        app.filter = FILTER_SEARCH;
        app.selected = 0;
        app.scroll = 0.0f;
        app.menuRow = 0;
    }
    app.tabFocus = -1;                                  // On the found games
    app.screen = SCREEN_MENU;
    app.fade = 1.0f;
}

void UpdateSearchScreen(App& app, const Frame& f)
{
    TextInputResult result = TextInputUpdate(app.input, f);

    if (result == TEXT_INPUT_OK) ConfirmSearch(app);
    else if (result == TEXT_INPUT_CANCEL)
    {
        app.screen = SCREEN_MENU;
        app.fade = 1.0f;
    }
}

// "Found: 3   XCOM 2, XCOM: Chimera Squad, ..." under the text box, while typing
static void DrawFound(const App& app)
{
    char query[SEARCH_TEXT_MAX];
    SearchText(app.input.text, query, sizeof(query));
    if (query[0] == '\0' || app.input.message[0] != '\0') return;

    const int   size = 18, maxW = 860;
    std::string names;
    int         found = 0;
    bool        full = false;
    for (const Game& g : app.games)
    {
        if (!TitleMatches(g.title, query)) continue;
        found++;
        if (full) continue;
        std::string longer = names + (names.empty() ? "" : ", ") + g.title;
        if (UiMeasure(longer.c_str(), size) > maxW - 160) { full = true; names += names.empty() ? "" : ", ..."; }
        else names = longer;
    }
    std::string line = TextFormat(Tr("Found: %d"), found);
    if (!names.empty()) line += "    " + names;
    DrawTextCentered(line.c_str(), SCREEN_W / 2, KB_SCREEN_Y + 192, size, Fade(WHITE, 0.6f));
}

void DrawSearchScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    DrawTextCentered(Tr("Search games"), SCREEN_W / 2, KB_SCREEN_Y + 40, 36, WHITE);

    TextInputDraw(app.input, f, Tr("Name of the game"));
    DrawFound(app);
}
