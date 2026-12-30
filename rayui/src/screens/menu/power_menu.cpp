// Power items: switch profile, sleep, restart, shut down or close launcher. Restart and shut down need a second press.
// With POWER_IN_PROFILE they are rows of the small window under the avatar, or under the power icon on "Who's playing?"
// (quick_panel.cpp). Without it this big menu shows them (ESC, or the power icon of the old main menu): everything behind
// it is dimmed. "Switch profile" is there only when somebody is logged in.
#include "screens/screens.h"
#include "ui/layout.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "ui/widgets/toast.h"
#include "ui/draw/ui.h"
#include "ui/language.h"

#include <math.h>
#include <stdio.h>

enum PowerItem { PW_SWITCH_PROFILE, PW_SLEEP, PW_RESTART, PW_SHUTDOWN, PW_CLOSE };

static const char* kPowerLabels[POWER_ITEM_COUNT] = { "Switch profile", "Sleep", "Restart", "Shut down", "Close launcher" };
static const char* kPowerHints[POWER_ITEM_COUNT] = {
    "Log out and choose another profile",
    "Put the computer to sleep",
    "Restart the computer",
    "Turn the computer off",
    "Back to Windows",
};

// Items that have to be pressed twice. Add an item here to make it ask too.
static bool NeedsConfirm(int item) { return item == PW_RESTART || item == PW_SHUTDOWN; }

// Nobody logged in (opened on "Who's playing?"): there is no profile to switch, the menu
// starts at Sleep
static int FirstItem(const App& app) { return app.activeProfile < 0 ? PW_SLEEP : PW_SWITCH_PROFILE; }

// Rectangle of an item; the shown items are centered together
static Rectangle ItemRect(const App& app, int item)
{
    int first = FirstItem(app);
    return GetPowerItemRect(item - first, POWER_ITEM_COUNT - first);
}

// Opens the power menu on its first item.
void OpenPowerMenu(App& app)
{
    app.powerOpen = true;
    app.powerSel = FirstItem(app);
    app.powerConfirm = -1;
    app.powerConfirmTimer = 0.0f;
    PlayUiSound(SND_OPEN);
}

// Closes the power menu and also the window it was opened from.
static void ClosePowerMenu(App& app)
{
    app.powerOpen = false;
    CloseControlCenter(app);    // Or the window of the avatar
    app.powerConfirm = -1;
}

// Text of an item, or "Press again to..." while it waits for the second press.
const char* PowerItemLabel(const App& app, int item)
{
    if (item != app.powerConfirm) return Tr(kPowerLabels[item]);
    return item == PW_RESTART ? Tr("Press again to restart") : Tr("Press again to shut down");
}

// Counts down the time for the second press. When it runs out the item is back to normal.
void UpdatePowerConfirm(App& app, float dt)
{
    if (app.powerConfirmTimer <= 0.0f) return;
    app.powerConfirmTimer -= dt;
    if (app.powerConfirmTimer <= 0.0f) app.powerConfirm = -1;     // Not confirmed in time
}

// Does what the item says: switch profile, sleep, restart... Restart and shut down only ask at the first press
// (3 seconds).
void PressPowerItem(App& app, int item)
{
    // Restart / shut down: the first press only asks
    if (NeedsConfirm(item) && app.powerConfirm != item)
    {
        app.powerConfirm = item;
        app.powerConfirmTimer = 3.0f;
        PlayUiSound(SND_WARNING);
        return;
    }

    PlayUiSound(item == PW_SWITCH_PROFILE ? SND_LOGOUT : SND_SELECT);
    AppSaveActive(app);         // Nothing is lost, whatever happens next

    switch (item)
    {
    case PW_SWITCH_PROFILE:
        ClosePowerMenu(app);
        app.powerAnim = app.quickAnim = app.centerAnim = 0.0f;
        app.statusFocus = -1;
        AppLogout(app);         // A locked profile needs its PIN again
        break;

    case PW_SLEEP:
        ClosePowerMenu(app);
        if (!SystemSleep())
        {
            PlayUiSound(SND_ERROR);
            ShowToast(app, TOAST_ERROR, 2.5f, Tr("Sleep is not available on this computer"));
        }
        break;

    case PW_RESTART:
    case PW_SHUTDOWN:
        if ((item == PW_RESTART ? SystemRestart() : SystemShutdown()))
            app.running = false;    // Windows is closing everything, the launcher goes first
        else
        {
            ClosePowerMenu(app);
            PlayUiSound(SND_ERROR);
            ShowToast(app, TOAST_ERROR, 2.5f, "%s", Tr(item == PW_RESTART ? "Windows did not allow to restart" : "Windows did not allow to shut down"));
        }
        break;

    case PW_CLOSE:
        app.running = false;
        break;
    }
}

// Input of the power menu: moving, mouse, confirming and closing.
void UpdatePowerMenu(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);

    UpdatePowerConfirm(app, f.dt);

    // Move between the items (moving away cancels a pending confirmation)
    bool up = NavUp();                  // Held arrows repeat
    bool down = NavDown();
    int  oldSel = app.powerSel;
    if (up && app.powerSel > FirstItem(app))      app.powerSel--;
    if (down && app.powerSel < POWER_ITEM_COUNT - 1) app.powerSel++;

    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    bool clickedOutside = false;

    // Mouse: hover highlights, click presses; a click next to the panel closes it
    if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f || MouseClicked())
    {
        bool onItem = false;
        for (int i = FirstItem(app); i < POWER_ITEM_COUNT; i++)
        {
            if (!CheckCollisionPointRec(f.mouse, ItemRect(app, i))) continue;
            onItem = true;
            app.powerSel = i;
            if (MouseClicked()) confirm = true;
        }
        if (!onItem && MouseClicked()) clickedOutside = true;
    }
    if (app.powerSel != oldSel)
    {
        app.powerConfirm = -1;
        PlayUiSound(SND_MOVE);
    }

    bool back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
        (gamepad && (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) ||
                     IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE)));

    if (back || clickedOutside)
    {
        PlayUiSound(SND_CLOSE);
        ClosePowerMenu(app);
    }
    else if (confirm) PressPowerItem(app, app.powerSel);
}

// Draws the power menu over the whole screen, fading in with App::powerAnim.
void DrawPowerMenu(const App& app, const Frame& f)
{
    float a = app.powerAnim;
    if (a <= 0.01f) return;

    // Hide the menu (tiles, top bar) behind the plain background, like the settings
    // screen: the background is drawn again over it, fading in with the panel
    DrawGameBackgroundOver(app, f, a);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f * a));

    // The panel slides up a little while it fades in
    float slide = (1.0f - a) * 24.0f;
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);

    Rectangle first = ItemRect(app, FirstItem(app));
    Vector2   iconPos = { SCREEN_W / 2.0f - 50.0f, first.y - 44.0f + slide };
    DrawPowerIcon(iconPos, 13.0f, Fade(UiInk(), 0.9f * a));
    UiText(TrUpper("Power").c_str(), (int)iconPos.x + 26, (int)(iconPos.y - 14), 28, Fade(UiTextInk(), 0.9f * a));

    for (int i = FirstItem(app); i < POWER_ITEM_COUNT; i++)
    {
        Rectangle r = ItemRect(app, i);
        r.y += slide;
        bool  sel = (i == app.powerSel);
        bool  asking = (i == app.powerConfirm);
        Color mainColor = Fade(UiTextInk(), (sel ? 1.0f : 0.85f) * a);
        Color dimColor = Fade(UiTextInkSmall(), (sel ? 0.65f : 0.5f) * a);

        if (sel)
        {
            // Waiting for the second press of Restart / Shut down: pulsing red glow around it
            if (asking)
                DrawRectangleRounded(Rectangle{ r.x - 6, r.y - 6, r.width + 12, r.height + 12 },
                    0.25f, 8, Fade(Color{ 235, 80, 70, 255 }, (0.2f + 0.2f * pulse) * a));
            if (POWER_GLASS) DrawSelectionCard(r, 0.2f, f.time, a);
        }
        // The focus look of the settings rows (POWER_GLASS 1: the glass card with a sweeping light instead)
        static float focusAnim[POWER_ITEM_COUNT] = { 0 };
        float focus = ButtonFocus(focusAnim[i], sel, f.dt);
        if (!POWER_GLASS || !sel) DrawFocusBox(r, 0.1f * r.height, 0.07f, POWER_GLASS ? 0.0f : focus, a);

        UiText(Tr(kPowerLabels[i]), (int)r.x + 28, (int)r.y + 9, 24, mainColor);

        // Second line: what it does, or the confirmation question in red
        if (asking)
        {
            UiText(PowerItemLabel(app, i), (int)r.x + 28, (int)r.y + 36, 15, Fade(Color{ 220, 50, 50, 255 }, a));
        }
        else UiText(Tr(kPowerHints[i]), (int)r.x + 28, (int)r.y + 36, 15, dimColor);
    }

    DrawBottomHints("[^][v] Move    [ENTER] Select    [ESC] Cancel", a);
}
