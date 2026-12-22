<img align="left" style="width:260px" src="logo/new/raydeck_stack.png" width="260px" alt="RayDeck logo">

**RayDeck is a console-style game launcher for PC, made to be used from the couch with a gamepad.**

It puts your PC games on one full-screen row of covers, the way a game console does. You pick your
profile, scroll through your games with a controller or the keyboard and press **A** to play.

It connects to your Steam and Epic Games libraries, so the covers and the list of games are filled in for you.

Written in C++17 with [raylib](https://www.raylib.com/).

<br clear="left">

Everything is drawn straight with OpenGL. No Electron, no Chromium / CEF, no Qt, no web view: just one
small native exe that starts fast and stays smooth.

> **Platforms:** Windows only for now. Linux and RayDeckOS are planned.<br>
> **Stores:** Steam and Epic Games.

[![Discord](https://img.shields.io/badge/Discord-Join%20the%20server-5865F2?logo=discord&logoColor=white)](https://discord.gg/mPeKnsJRFF)

## Screenshots

![Main menu](screenshot/main_menu_2.png)
<p align="center"><b>Main menu</b></p>

![Profile select](screenshot/profile_select.png)
<p align="center"><b>Profile select</b></p>

![No games yet](screenshot/no_games.png)
<p align="center"><b>Empty library and top bar icons</b></p>

![Battery panel](screenshot/right_panel.png)
<p align="center"><b>Quick panel of a top bar icon (battery)</b></p>

![Power menu](screenshot/power.png)
<p align="center"><b>Power menu</b></p>

![Settings](screenshot/settings.png)
<p align="center"><b>Settings</b></p>

![Profile picture](screenshot/change_picture.png)
<p align="center"><b>Profile picture</b></p>

![On-screen keyboard](screenshot/virtual_keyboard.png)
<p align="center"><b>On-screen keyboard</b></p>

![System info](screenshot/system_info.png)
<p align="center"><b>System info</b></p>

![Licenses](screenshot/text.png)
<p align="center"><b>Licenses</b></p>

## Features

**Lightweight**
- Pure OpenGL through raylib, no browser engine or heavy UI framework inside
- No Electron, Chromium / CEF, Qt or web views, so no laggy menus and no hundreds of MB of RAM
- Native C++17, one small exe with `raylib.dll`

**Profiles**
- Several profiles, each with its own favorites, play time, theme and store logins
- Optional PIN, entered on an on-screen numeric pad
- Avatars: a letter, or a generated picture (DiceBear) you can reroll
- On-screen keyboard, so everything works without a physical keyboard

**Library**
- Steam library with 600x900 covers (SteamID or profile name + Steam Web API key)
- Epic Games library with covers and play time (sign in on the Epic page, paste the code it shows)
- Tabs: All Games, Favorites and Installed
- Game details, and launching the game through its store (Steam, Epic Games Launcher)

**Look and feel**
- The background follows the selected game: its colors or its art, with smooth cross-fades
- Themes and animated colors
- Background particles (bubbles, snow, rain) with a 3D parallax effect while scrolling
- Screen saver that dims the screen to black with particles after 1 to 30 minutes, for OLED screens
- UI sounds with mute and volume

**Console feel**
- Works with a keyboard, a mouse or an Xbox controller; the button hints at the bottom show
  keyboard keys or Xbox buttons depending on what you used last
- Power menu: sleep, restart and shut down the PC, or switch the profile
- Window sizes from 1280x720 up to 3840x2160 (always 16:9), or borderless fullscreen with **F11**
- Battery indicator on laptops

**Settings > About**
- System info: processor, graphics, memory, storage, Windows version, monitor and more
- Licenses of the libraries and assets

## Controls

| Action        | Keyboard          | Xbox controller |
|---------------|-------------------|-----------------|
| Move          | Arrow keys        | D-pad           |
| Select / play | Enter             | A               |
| Back          | Esc / Backspace   | B               |
| Fullscreen    | F11               |                 |

The hints at the bottom right of every screen show the other buttons for that screen.

## Requirements

RayDeck runs on Windows only for now. Support for **Linux** and **RayDeckOS** is planned:
the Windows-only code is kept in `rayui/src/platform/`, so other systems can be added there.

- Windows 10 or Windows 11 (64-bit)
- A graphics card with OpenGL 3.3
- For the Steam library: a Steam account and a [Steam Web API key](https://steamcommunity.com/dev/apikey)
- For the Epic Games library: an Epic account (the Epic Games Launcher to play the games)

## Build

1. Open `rayui.sln` in **Visual Studio 2022**.
2. Build **x64** (Debug or Release).
3. Run it from Visual Studio. The working directory is `rayui/`, where the `data` folder is.

raylib, spdlog and nlohmann/json headers are in `rayui/include`, the raylib library is in `rayui/lib`. `raylib.dll` is copied next
to the exe after each build.

## Project structure

```
rayui/
  data/           fonts, sounds, icons, avatars, licenses.txt
  src/
    core/         app state, settings, saving and loading, log
    screens/      one file per screen (profiles, menu, settings, ...)
    stores/       game stores (Steam, Epic Games) and the merged library
    ui/           drawing helpers, layout, on-screen keyboard, hints, display
    audio/        UI sounds
    platform/     Windows-only code (HTTP, images, power, system info)
    util/         time helpers
logo/             RayDeck logo
screenshot/       screenshots for this README
```

## Your data

These files are created when you use the launcher and are not stored in the repository
(see `.gitignore`):

- `rayui/data/profiles.dat`, `rayui/data/settings.dat`: profiles and settings
- `rayui/data/stores/`: store logins (the Steam API key and the Epic login token are encrypted with Windows DPAPI)
- `cache/` next to the exe: downloaded covers and background art

## License

RayDeck is licensed under the [GNU General Public License v3.0](LICENSE). You may use, change and
share it, but every changed or derived version must also be released as open source under the GPL.

The libraries and assets it uses have their own licenses, listed in
[`rayui/data/licenses.txt`](rayui/data/licenses.txt) and on the Licenses screen in the settings.
