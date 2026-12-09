# RayDeck

Console-style game launcher for Windows, written in C++17 with [raylib](https://www.raylib.com/).

- Profiles with optional PIN, on-screen keyboard (keyboard, mouse or gamepad)
- Steam library (SteamID / profile name + Steam Web API key) with 600x900 covers
- Background follows the selected game: cover colors or the game's art, with smooth cross-fades
- Tabs: All Games / Favorites / Installed
- UI sounds (`rayui/data/sounds/<pack>`), mute + volume in Settings
- Battery indicator on laptops

## Build

Open `rayui.sln` in Visual Studio 2022 and build **x64** (Debug or Release).
raylib headers and libraries are in `rayui/include` and `rayui/lib`; `raylib.dll`
is copied next to the exe after each build.

Run from Visual Studio (working directory = `rayui/`, where the `data` folder is).

## Data

Not stored in the repository (see `.gitignore`):

- `rayui/data/profiles.dat`, `rayui/data/settings.dat` - profiles and settings
- `rayui/data/stores/` - store logins (the Steam API key is encrypted with Windows DPAPI)
- `cache/` next to the exe - downloaded covers and background art
