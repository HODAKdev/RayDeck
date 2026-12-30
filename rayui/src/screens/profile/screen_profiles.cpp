#include "screens/screens.h"
#include "ui/layout.h"
#include "audio/sound.h"
#include "core/storage.h"
#include "ui/widgets/toast.h"
#include "ui/draw/ui.h"
#include "ui/language.h"
#include "ui/draw/menu_icons.h"
#include "ui/widgets/avatars.h"
#include "ui/widgets/topbar.h"

#include <math.h>

// Input of "Who's playing?": choosing a profile, a new one ("+") and the menus of the top bar.
void UpdateProfilesScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);
    int  tileCount = ProfileTileCount(app.profileCount);
    if (app.profileSel >= tileCount) app.profileSel = tileCount - 1;

    // Power menu (ESC while nobody is logged in) and the quick panel (top bar items): they fade
    // in / out and get all input while open
    app.powerAnim += ((app.powerOpen ? 1.0f : 0.0f) - app.powerAnim) * (1.0f - expf(-f.dt * 14.0f));
    if (!ControlCenterOn(app)) app.quickAnim += ((app.quickOpen ? 1.0f : 0.0f) - app.quickAnim) * (1.0f - expf(-f.dt * 14.0f));
    if (app.powerOpen)
    {
        UpdatePowerMenu(app, f);
        return;
    }
    static bool quickByEsc = false;         // The window of the power icon was opened with ESC / Guide: closing it goes back to the profiles
    if (app.quickOpen)
    {
        UpdateQuickPanel(app, f);
        if (!app.quickOpen && quickByEsc) app.statusFocus = -1;
        return;
    }
    quickByEsc = false;

    // Arrows (held ones keep moving): LEFT / RIGHT in the focused row, UP to the top bar items
    // (power, sound, Wi-Fi, battery, clock), DOWN back to the profiles
    bool left = NavLeft();
    bool right = NavRight();
    bool up = NavUp();
    bool down = NavDown();
    int  oldSel = app.profileSel, oldFocus = app.statusFocus;
    static int lastStatus = -1;         // Top bar item focused last: UP comes back to it
    if (app.statusFocus >= 0 && !StatusItemShown(app.statusFocus))       // Battery gone: the item left of it
    {
        int i = app.statusFocus - 1;
        while (i >= 0 && !StatusItemShown(i)) i--;
        app.statusFocus = i;
    }
    if (app.statusFocus >= 0)
    {
        if (left)
            for (int i = app.statusFocus - 1; i >= 0; i--) if (StatusItemShown(i)) { app.statusFocus = i; break; }
        if (right)
            for (int i = app.statusFocus + 1; i < STATUS_COUNT; i++) if (StatusItemShown(i)) { app.statusFocus = i; break; }
        if (down) app.statusFocus = -1;
    }
    else
    {
        if (left && app.profileSel > 0)              app.profileSel--;
        if (right && app.profileSel < tileCount - 1)  app.profileSel++;
        if (up)     // The item focused last time (first the leftmost one, also when that item is gone)
        {
            if (lastStatus >= 0 && StatusItemShown(lastStatus)) app.statusFocus = lastStatus;
            else
                for (int i = 0; i < STATUS_COUNT; i++) if (StatusItemShown(i)) { app.statusFocus = i; break; }
        }
    }

    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    bool back = IsKeyPressed(KEY_ESCAPE) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));

    // Mouse: moving over a tile / top bar item highlights it, clicking selects it
    bool moved = (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f);
    for (int i = 0; i < tileCount; i++)
    {
        if (CheckCollisionPointCircle(f.mouse, GetProfileCenter(i, tileCount), PROFILE_RADIUS * 1.15f))
        {
            if (moved) { app.profileSel = i; app.statusFocus = -1; }
            if (MouseClicked()) { app.profileSel = i; app.statusFocus = -1; confirm = true; }
        }
    }
    int hover = StatusItemAt(f.mouse);
    if (hover >= 0)
    {
        if (moved) app.statusFocus = hover;
        if (MouseClicked()) { app.statusFocus = hover; confirm = true; }
    }
    if (app.statusFocus >= 0) lastStatus = app.statusFocus;
    if (app.profileSel != oldSel || app.statusFocus != oldFocus) PlayUiSound(SND_MOVE);
    // The highlighted profile is remembered for the next start, also without logging in
    if (app.profileSel != oldSel && app.profileSel < app.profileCount && app.settings.lastProfile != app.profileSel)
    {
        app.settings.lastProfile = (unsigned char)app.profileSel;
        SaveSettings(&app.settings);
    }

    // Zoom animation: the highlighted tile grows, the others shrink back (all small while
    // the top bar has the focus)
    for (int i = 0; i < tileCount; i++)
        app.profileAnim[i] += ((i == app.profileSel && app.statusFocus < 0 ? 1.0f : 0.0f) - app.profileAnim[i]) * (1.0f - expf(-12.0f * f.dt));   // Never past the target, even in a very long frame (start)

    // Top bar item: ENTER opens the quick panel on its row, ESC goes back to the profiles
    if (app.statusFocus >= 0)
    {
        if (confirm) OpenQuickPanel(app, app.statusFocus);
        else if (back) { app.statusFocus = -1; PlayUiSound(SND_BACK); }
        return;
    }

    if (confirm)
    {
        if (app.profileSel == app.profileCount)     // The "+" tile: create a new profile
        {
            PlayUiSound(SND_SELECT);
            OpenNewProfile(app);
        }
        else
        {
            Profile* p = &app.profiles[app.profileSel];

            if (app.profileSel == app.activeProfile)    // Already logged in: just go back
            {
                PlayUiSound(SND_SELECT);
                app.screen = SCREEN_MENU;
                app.fade = 1.0f;
            }
            else if (p->pinHash != 0)               // Protected: ask for the PIN
            {
                PlayUiSound(SND_SELECT);
                app.pinMode = PIN_UNLOCK;
                app.pinTarget = app.profileSel;
                app.pinLen = 0;
                app.pinText[0] = '\0';
                app.pinMessage[0] = '\0';
                app.pinKey = 4;
                app.pinShake = 0.0f;
                while (GetCharPressed() > 0) {}
                app.screen = SCREEN_PIN;
                app.fade = 1.0f;
            }
            else AppLogin(app, app.profileSel);     // No PIN: log in directly
        }
    }
    else if (back || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE)))
    {
        // Somebody still logged in: back to the menu. Nobody: the power menu (sleep, shut
        // down, close the launcher); the locked profile stays locked
        if (app.activeProfile >= 0) { PlayUiSound(SND_BACK); app.screen = SCREEN_MENU; app.fade = 1.0f; }
        else if (ControlCenterOn(app)) OpenControlCenter(app);
        else if (POWER_IN_PROFILE)          // The window of the power icon
        {
            app.statusFocus = STATUS_PROFILE;
            quickByEsc = true;
            OpenQuickPanel(app, STATUS_PROFILE);
        }
        else OpenPowerMenu(app);
    }
}

// Draws the profiles in a row with their names.
void DrawProfilesScreen(const App& app, const Frame& f)
{
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
    int   tileCount = ProfileTileCount(app.profileCount);

    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.25f));

    DrawTextCentered(Tr("Who's playing?"), SCREEN_W / 2, 116, 36, WHITE);

    // A menu of the control center reaches over the profiles: they fade out under it, with the circles alone they stay
    const float menu = app.centerAnim * app.quickAnim;
    const float show = 1.0f - menu * menu * (3.0f - 2.0f * menu);
    BeginUiFade(show);
    for (int i = 0; i < tileCount && show > 0.002f; i++)
    {
        bool    isAdd = (i == app.profileCount);                // The "+" tile
        Vector2 c = GetProfileCenter(i, tileCount);
        float   anim = app.profileAnim[i];
        float   r = PROFILE_RADIUS * (1.0f + 0.25f * anim);     // Highlighted tile is bigger

        // Shadow: the same distance right and down (like the game tiles), soft edge; fades where the focus ring is
        float ring = TILE_FOCUS_RING ? anim : 0.0f;
        if (TILE_SHADOW) DrawSmoothDot(Vector2{ c.x + 6.0f, c.y + 6.0f }, r, Fade(BLACK, 0.35f * (1.0f - ring)));

        if (isAdd)
        {
            // Round tile with a plus sign
            float arm = r * 0.4f;
            // See-through white, soft edge, lighter when highlighted. With shadows solid: the shadow must not show through
            Color fill = { (unsigned char)(50 + 26 * anim), (unsigned char)(46 + 26 * anim), (unsigned char)(56 + 28 * anim), 255 };
            DrawSmoothDot(c, r, TILE_SHADOW ? fill : Fade(WHITE, 0.12f + 0.1f * anim));
            // The plus: two bars 8 px thick with round ends, soft edges, centered exactly on the circle
            DrawSoftRoundedRect(Rectangle{ c.x - arm, c.y - 4.0f, arm * 2.0f, 8.0f }, 4.0f, WHITE);
            DrawSoftRoundedRect(Rectangle{ c.x - 4.0f, c.y - arm, 8.0f, arm * 2.0f }, 4.0f, WHITE);
        }
        else DrawProfileAvatar(c, r, app.profiles[i]);

        // Highlighted tile: the thin ring of the game tiles, it fades with the zoom (or the old pulsing rings)
        if (TILE_FOCUS_RING) DrawFocusRing(Rectangle{ c.x - r, c.y - r, 2.0f * r, 2.0f * r }, r, ring);
        else if (i == app.profileSel && app.statusFocus < 0)
        {
            for (int k = 1; k <= 3; k++)
                DrawRing(c, r + k * 5.0f, r + k * 5.0f + 2.0f, 0.0f, 360.0f, 64,
                    Fade(WHITE, (0.3f - k * 0.08f) * (0.5f + pulse * 0.5f)));
            DrawRing(c, r + 1.0f, r + 5.0f, 0.0f, 360.0f, 64, WHITE);
        }

        // Lock badge for protected profiles
        if (!isAdd && app.profiles[i].pinHash != 0)
        {
            Vector2 lockPos = { c.x + r * 0.72f, c.y + r * 0.72f };
            DrawSmoothDot(lockPos, 18.0f, Fade(BLACK, 0.7f));      // Same center as the lock (no rounding to whole px)
            DrawMenuIcon(MI_LOCK, lockPos, 22.0f, WHITE);
        }

        // Name below the tile
        DrawTextCentered(isAdd ? Tr("Add profile") : app.profiles[i].name,
            (int)c.x, (int)(c.y + r + 22), 26, Fade(WHITE, 0.5f + 0.5f * anim));
    }
    EndUiFade();

    if (app.statusFocus >= 0)
        DrawBottomHints("[<][>] Select    [ENTER] Open    [ESC] Back", 1.0f - app.quickAnim);
    else if (ControlCenterOn(app))
        DrawBottomHints(app.activeProfile >= 0 ? "[<][>] Select    [ENTER] Choose    [ESC] Back" : "[<][>] Select    [ENTER] Choose    [ESC|guide] Control center");
    else
        DrawBottomHints(app.activeProfile >= 0 ? "[<][>] Select    [^] Status    [ENTER] Choose    [ESC] Back"
            : "[<][>] Select    [^] Status    [ENTER] Choose    [ESC] Power", 1.0f - app.quickAnim);
    if (!ControlCenterOn(app)) DrawQuickPanelDim(app);
    BeginUiFade(ToastClockAlpha());                // A notification is in its place
    DrawTopBarStatus(app, f, app.statusFocus);     // Same place as in the main menu; UP focuses its items
    EndUiFade();
    if (!ControlCenterOn(app)) DrawQuickPanel(app, f);                         // Small window under the focused item
    DrawPowerMenu(app, f);                          // Over everything when open
}
