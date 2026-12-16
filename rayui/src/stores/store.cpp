#include "stores/store.h"

// List of the stores shown in the settings. To change how a store logs in, swap its
// implementation here (e.g. Steam e-mail + password instead of the API key).
static GameStore* RegisteredStores(int index)
{
    static GameStore* stores[] = {
        CreateSteamApiStore(),
        CreateEpicStore(),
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
