#include "screens/screens.h"
#include "ui/keyboard.h"
#include "ui/layout.h"
#include "audio/sound.h"
#include "ui/ui.h"
#include "ui/avatars.h"

#include <math.h>

void UpdateProfilesScreen(App& app, const Frame& f)
{
    bool gamepad = IsGamepadAvailable(0);
    int  tileCount = ProfileTileCount(app.profileCount);
    if (app.profileSel >= tileCount) app.profileSel = tileCount - 1;

    // Power menu (ESC while nobody is logged in): fades in / out, gets all input while open
    app.powerAnim += ((app.powerOpen ? 1.0f : 0.0f) - app.powerAnim) * (1.0f - expf(-f.dt * 14.0f));
    if (app.powerOpen)
    {
        UpdatePowerMenu(app, f);
        return;
    }

    // Move the highlight between the tiles
    bool left = IsKeyPressed(KEY_LEFT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    bool right = IsKeyPressed(KEY_RIGHT) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
    int  oldSel = app.profileSel;
    if (left && app.profileSel > 0)              app.profileSel--;
    if (right && app.profileSel < tileCount - 1)  app.profileSel++;

    bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));

    // Mouse: moving over a tile highlights it, clicking selects it
    for (int i = 0; i < tileCount; i++)
    {
        if (CheckCollisionPointCircle(f.mouse, GetProfileCenter(i, tileCount), PROFILE_RADIUS * 1.15f))
        {
            if (f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f) app.profileSel = i;
            if (MouseClicked()) { app.profileSel = i; confirm = true; }
        }
    }
    if (app.profileSel != oldSel) PlayUiSound(SND_MOVE);

    // Zoom animation: the highlighted tile grows, the others shrink back
    for (int i = 0; i < tileCount; i++)
        app.profileAnim[i] += ((i == app.profileSel ? 1.0f : 0.0f) - app.profileAnim[i]) * 12.0f * f.dt;

    if (confirm)
    {
        if (app.profileSel == app.profileCount)     // The "+" tile: create a new profile
        {
            PlayUiSound(SND_SELECT);
            TextInputBegin(app.input, "", NAME_MAX_LEN, true, false);
            while (GetCharPressed() > 0) {}         // Drop keys typed before this screen
            app.screen = SCREEN_NEW_NAME;
            app.fade = 1.0f;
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
    else if (IsKeyPressed(KEY_ESCAPE) ||
        (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
    {
        // Somebody still logged in: back to the menu. Nobody: the power menu (sleep, shut
        // down, close the launcher); the locked profile stays locked
        if (app.activeProfile >= 0) { PlayUiSound(SND_BACK); app.screen = SCREEN_MENU; app.fade = 1.0f; }
        else OpenPowerMenu(app);
    }
}

void DrawProfilesScreen(const App& app, const Frame& f)
{
    float pulse = 0.5f + 0.5f * sinf((float)f.time * 4.0f);
    int   tileCount = ProfileTileCount(app.profileCount);

    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.25f));

    DrawTextCentered("Who's playing?", SCREEN_W / 2, 110, 48, WHITE);

    for (int i = 0; i < tileCount; i++)
    {
        bool    isAdd = (i == app.profileCount);                // The "+" tile
        Vector2 c = GetProfileCenter(i, tileCount);
        float   anim = app.profileAnim[i];
        float   r = PROFILE_RADIUS * (1.0f + 0.25f * anim);     // Highlighted tile is bigger

        // Shadow
        DrawCircle((int)c.x + 6, (int)c.y + 10, r, Fade(BLACK, 0.35f));

        if (isAdd)
        {
            // Round tile with a plus sign
            float arm = r * 0.4f;
            DrawCircle((int)c.x, (int)c.y, r, Fade(WHITE, 0.12f + 0.1f * anim));
            DrawRectangleRounded(Rectangle{ c.x - arm, c.y - 4.0f, arm * 2.0f, 8.0f }, 0.5f, 6, WHITE);
            DrawRectangleRounded(Rectangle{ c.x - 4.0f, c.y - arm, 8.0f, arm * 2.0f }, 0.5f, 6, WHITE);
        }
        else DrawProfileAvatar(c, r, app.profiles[i]);

        // Pulsing ring around the highlighted tile
        if (i == app.profileSel)
        {
            for (int ring = 1; ring <= 3; ring++)
                DrawRing(c, r + ring * 5.0f, r + ring * 5.0f + 2.0f, 0.0f, 360.0f, 64,
                    Fade(WHITE, (0.3f - ring * 0.08f) * (0.5f + pulse * 0.5f)));
            DrawRing(c, r + 1.0f, r + 5.0f, 0.0f, 360.0f, 64, WHITE);
        }

        // Lock badge for protected profiles
        if (!isAdd && app.profiles[i].pinHash != 0)
        {
            Vector2 lockPos = { c.x + r * 0.72f, c.y + r * 0.72f };
            DrawCircle((int)lockPos.x, (int)lockPos.y, 18, Fade(BLACK, 0.7f));
            DrawLockIcon(lockPos, 18.0f, WHITE);
        }

        // Name below the tile
        DrawTextCentered(isAdd ? "Add profile" : app.profiles[i].name,
            (int)c.x, (int)(c.y + r + 22), 26, Fade(WHITE, 0.5f + 0.5f * anim));
    }

    DrawBottomHints(app.activeProfile >= 0 ? "[<][>] Select    [ENTER] Choose    [ESC] Back"
        : "[<][>] Select    [ENTER] Choose    [ESC] Power");
    DrawPowerMenu(app, f);                          // Over everything when open
    DrawToast(app.toastText, app.toastTimer);      // "Profile ... deleted"
}
