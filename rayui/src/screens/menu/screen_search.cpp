// Search of the main menu: the magnifying glass behind the tabs opens the small keyboard over the lower part of the menu.
// The text is written next to the magnifying glass and the row of games shows only the found ones while typing
// (FILTER_SEARCH). OK or UP from the keys leaves them there, until another tab is chosen or ESC is pressed.
#include "screens/screens.h"
#include "audio/sound.h"
#include "core/storage.h"
#include "ui/widgets/small_keyboard.h"
#include "ui/draw/ui.h"
#include "util/search.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// In the bottom left corner, as far from the bottom as from the left: the margin of the menu
static Vector2 KeysPos(void)
{
    const float edge = SmallKeysHiddenEdge();       // What is seen is there: the window, or the keys when they have none
    return Vector2{ 60.0f - edge, SCREEN_H - 60.0f - SmallKeysRect(Vector2{ 0, 0 }).height + edge };
}

// Opens the search with its keyboard. The tab and game are remembered, to come back to them after the search.
void OpenSearch(App& app)
{
    if (app.filter != FILTER_SEARCH)            // Otherwise the last text can be changed
    {
        app.filterSelected[app.filter] = app.selected;
        app.searchFrom = app.filter;
        app.search[0] = '\0';
    }
    app.searchOpen = true;
    SmallKeysBegin(app.searchKeys, app.search, false);
    PlayUiSound(SND_OPEN);
}

// Ends the search and goes back to the tab it was started from.
void EndSearch(App& app)
{
    app.searchOpen = false;
    app.search[0] = '\0';
    if (app.filter != FILTER_SEARCH) return;
    app.filter = app.searchFrom;
    app.selected = app.filterSelected[app.filter];      // Kept in the list by main.cpp if it got shorter
    app.scroll = (float)app.selected;
    app.menuRow = 0;
}

// Shows the games of the changed text, or the tab from before while there is none
static void TextChanged(App& app)
{
    if (app.search[0] == '\0')
    {
        EndSearch(app);
        app.searchOpen = true;
        return;
    }
    app.filter = FILTER_SEARCH;
    app.selected = 0;
    app.scroll = 0.0f;
}

// First game that matches the typed text, NULL = none.
static const Game* FirstFound(const App& app)
{
    char query[SEARCH_TEXT_MAX];
    SearchText(app.search, query, sizeof(query));
    for (const Game& g : app.games) if (TitleMatches(g.title, query)) return &g;
    return NULL;
}

// OK: the found games stay in the row and get the focus
static void Confirm(App& app)
{
    if (app.search[0] != '\0' && FirstFound(app) == NULL) { PlayUiSound(SND_ERROR); return; }
    PlayUiSound(SND_SELECT);
    if (app.search[0] == '\0') EndSearch(app);
    app.searchOpen = false;
    app.tabFocus = -1;
    app.menuRow = 0;
}

// TAB: the name of the first found game, as many whole words of it as fit
static void Complete(App& app)
{
    const Game* g = FirstFound(app);
    if (g == NULL) { PlayUiSound(SND_ERROR); return; }

    char name[SEARCH_TEXT_MAX];
    int  n = 0;
    for (const char* c = g->title; *c && n < (int)sizeof(name) - 8; )
    {
        if ((unsigned char)*c < 128) { name[n++] = *c++; continue; }
        // Only plain letters can be typed and deleted: accents go away, signs like TM too
        char      letter[8] = { 0 }, plain[8] = { 0 };
        int       size = 0;
        GetCodepointNext(c, &size);
        if (size < 1 || size > 4) size = 1;
        memcpy(letter, c, size);
        SearchText(letter, plain, sizeof(plain));
        const bool first = n == 0 || name[n - 1] == ' ';
        for (int i = 0; plain[i]; i++) name[n++] = first && i == 0 && plain[i] >= 'a' && plain[i] <= 'z' ? (char)(plain[i] - 'a' + 'A') : plain[i];
        c += size;
    }
    name[n] = '\0';
    if (n > SEARCH_MAX_LEN)
    {
        n = SEARCH_MAX_LEN;
        while (n > 0 && name[n] != ' ') n--;
        if (n == 0) n = SEARCH_MAX_LEN;                 // One very long word
    }
    while (n > 0 && name[n - 1] == ' ') n--;
    name[n] = '\0';
    if (n == 0 || strcmp(name, app.search) == 0) return;
    snprintf(app.search, sizeof(app.search), "%s", name);
    TextChanged(app);
    PlayUiSound(SND_KEY);
}

// Input while the search is open: typing filters the games at once.
void UpdateSearch(App& app, const Frame& f)
{
    switch (SmallKeysUpdate(app.searchKeys, app.search, SEARCH_MAX_LEN, KeysPos(), f))
    {
    case SMALL_KEYS_CHANGED: TextChanged(app); break;
    case SMALL_KEYS_OK:      Confirm(app); break;
    case SMALL_KEYS_UP:      if (app.search[0] != '\0') Confirm(app); break;
    case SMALL_KEYS_TAB:     Complete(app); break;
    case SMALL_KEYS_CANCEL:  EndSearch(app); PlayUiSound(SND_CLOSE); break;
    default: break;
    }
}

// Draws the keyboard of the search, it comes up a little while it fades in.
void DrawSearch(const App& app, const Frame& f)
{
    const float a = app.searchAnim * app.searchAnim * (3.0f - 2.0f * app.searchAnim);
    Vector2     pos = KeysPos();
    pos.y += roundf((1.0f - a) * 10.0f);                // Comes up a little while it fades in
    if (a > 0.002f) BlurScreen(GetBlur(app.settings));      // For the keys
    SmallKeysDraw(app.searchKeys, pos, a, GetPopupBorder(app.settings), app.searchOpen, f.dt);
}
