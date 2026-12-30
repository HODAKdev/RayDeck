// Connecting a game store: asks for every login field of the store, one after another,
// in a text box with the small keyboard, like the profile name.

#include "screens/screens.h"
#include "ui/widgets/keyboard.h"
#include "stores/library/library.h"
#include "platform/platform.h"
#include "core/storage.h"
#include "audio/sound.h"
#include "ui/widgets/toast.h"
#include "ui/draw/menu_icons.h"
#include "ui/draw/ui.h"
#include "ui/language.h"

#include <math.h>
#include <stdio.h>

// Text box and keyboard
static const Rectangle kBox = { SCREEN_W / 2.0f - 260.0f, 180.0f, 520.0f, 58.0f };
static const float     kKeysY = 330.0f;

// Shows the keyboard for the current login field (with the value typed before, if any)
static void BeginField(App& app)
{
    const StoreField& field = GetStore(app.loginStore)->Field(app.loginStep);
    TextInputBegin(app.input, app.loginAccount.values[app.loginStep].c_str(), field.maxLen, false, field.masked);
}

// Opens the login of a store. When it signs in on the web, the page opens in the browser.
void OpenStoreLogin(App& app, int store)
{
    app.loginStore = store;
    app.loginStep = 0;
    app.loginAccount = StoreAccount();
    BeginField(app);
    if (GetStore(store)->LoginUrl()) OpenUrl(GetStore(store)->LoginUrl());     // E.g. Epic: sign-in page that shows the code
    app.screen = SCREEN_STORE_LOGIN;
    app.fade = 1.0f;
}

// How the login has ended: a notification and back to the settings, or the error at the field that is wrong.
void StoreLoginResult(App& app, int store, bool ok, const char* error, int errorField)
{
    GameStore* s = GetStore(store);

    if (ok)
    {
        ShowToast(app, MI_BAG, 3.0f, Tr("%s connected: %d games"), s->Name(), (int)app.stores[store].games.size());
        PlayUiSound(SND_NOTIFY);
        if (app.screen == SCREEN_STORE_LOGIN && app.loginStore == store)
        {
            app.screen = SCREEN_SETTINGS;
            app.fade = 1.0f;
        }
        return;
    }

    if (app.screen != SCREEN_STORE_LOGIN || app.loginStore != store) return;

    PlayUiSound(SND_FAILED);

    // Go back to the field that is wrong (or stay on the last one) and show the error
    app.loginStep = (errorField >= 0 && errorField < s->FieldCount()) ? errorField : s->FieldCount() - 1;
    BeginField(app);
    snprintf(app.input.message, sizeof(app.input.message), "%s", Tr(error));
}

// Input of the login: typing the fields of the store one after another, or cancelling while it connects.
void UpdateStoreLoginScreen(App& app, const Frame& f)
{
    GameStore*  store = GetStore(app.loginStore);
    StoreState& st = app.stores[app.loginStore];

    // Waiting for the store: only cancelling is possible
    if (st.connecting)
    {
        if (IsKeyPressed(KEY_ESCAPE) || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
        {
            PlayUiSound(SND_BACK);
            LibraryCancelConnect(app, app.loginStore);
            BeginField(app);
        }
        return;
    }

    TextInputResult result = TextInputUpdate(app.input, TextInputKeysMiddle(kKeysY), f);

    if (result == TEXT_INPUT_OK)
    {
        TextInputTrim(app.input);
        if (app.input.len == 0)
        {
            PlayUiSound(SND_ERROR);
            snprintf(app.input.message, sizeof(app.input.message), Tr("Fill this in first"));
            return;
        }

        app.loginAccount.values[app.loginStep] = app.input.text;
        PlayUiSound(SND_SELECT);

        if (app.loginStep + 1 < store->FieldCount())
        {
            app.loginStep++;
            BeginField(app);
        }
        else LibraryConnect(app, app.loginStore, app.loginAccount);    // Result: StoreLoginResult()
    }
    else if (result == TEXT_INPUT_CANCEL)
    {
        if (app.loginStep > 0)                  // Back to the previous field
        {
            app.loginAccount.values[app.loginStep] = app.input.text;
            app.loginStep--;
            BeginField(app);
        }
        else
        {
            app.screen = SCREEN_SETTINGS;
            app.fade = 1.0f;
        }
    }
}

// Draws the field that is typed now with its keyboard, or that it is connecting.
void DrawStoreLoginScreen(const App& app, const Frame& f)
{
    GameStore*        store = GetStore(app.loginStore);
    const StoreField& field = store->Field(app.loginStep);

    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.35f));

    DrawTextCentered(TextFormat(Tr("Connect %s"), store->Name()), SCREEN_W / 2, 88, 34, WHITE);
    DrawTextCentered(TextFormat(Tr("Step %d/%d:  %s"), app.loginStep + 1, store->FieldCount(), Tr(field.label)),
        SCREEN_W / 2, 136, 20, Fade(WHITE, 0.75f));

    BlurScreen(GetBlur(app.settings));     // For the text box and the keys
    TextInputDraw(app.input, kBox, TextInputKeysMiddle(kKeysY), f, Tr(field.label), 1.0f, GetPopupBorder(app.settings));
    DrawTextCentered(Tr(field.help), SCREEN_W / 2, 284, 16, Fade(WHITE, 0.55f));

    // Waiting for the store
    if (app.stores[app.loginStore].connecting)
    {
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.7f));
        float angle = (float)f.time * 360.0f;
        DrawRing(Vector2{ SCREEN_W / 2.0f, 300 }, 30, 40, angle, angle + 110, 32, WHITE);
        DrawTextCentered(TextFormat(Tr("Connecting to %s..."), store->Name()), SCREEN_W / 2, 370, 30, WHITE);
        DrawTextCentered(Tr("Downloading your game library"), SCREEN_W / 2, 415, 20, Fade(WHITE, 0.6f));
        DrawBottomHints("[ESC] Cancel");
    }
    else TextInputHints(app.input);
}
