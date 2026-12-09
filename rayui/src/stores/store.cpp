#include "stores/store.h"

// List of the stores shown in the settings. Add Epic here later, or swap the Steam
// API-key login for another Steam implementation (e.g. e-mail + password).
static GameStore* RegisteredStores(int index)
{
    static GameStore* stores[] = {
        CreateSteamApiStore(),
    };
    static const int count = (int)(sizeof(stores) / sizeof(stores[0]));
    return (index >= 0 && index < count) ? stores[index] : nullptr;
}

int StoreCount(void)
{
    int n = 0;
    while (RegisteredStores(n) != nullptr && n < MAX_STORES) n++;
    return n;
}

GameStore* GetStore(int index)
{
    return RegisteredStores(index);
}
