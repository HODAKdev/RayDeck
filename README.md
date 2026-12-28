<p align="center"><img src="logo/new/raydeck_stack.png" width="260" alt="RayDeck logo"></p>

<p align="center"><b><a href="https://hodakdev.github.io/RayDeck/">Website of RayDeck</a></b></p>

**RayDeck is a game launcher for PC in the style of a console, made to be used from the couch with a gamepad.**

It puts your PC games on one fullscreen row of covers, the way a game console does. You pick your
profile, scroll through your games with a controller or the keyboard and press **A** to play.

It connects to your Steam and Epic Games libraries, so the covers and the list of games are filled in for you.

Written in C++17 with [raylib](https://www.raylib.com/).

Everything is drawn straight with OpenGL. No Electron, no Chromium / CEF, no Qt, no web view: just one
small native exe that starts fast and stays smooth.

Not just pixel perfect: **pixel perfect and color perfect**. Every edge sits on its pixel, and the texts, buttons,
icons and windows take their color from the game you have selected.

> **Platforms:** Windows only for now. Linux and RayDeckOS are planned.<br>
> **Stores:** Steam and Epic Games.

[![Discord](https://img.shields.io/badge/Discord-Join%20the%20server-5865F2?logo=discord&logoColor=white)](https://discord.gg/mPeKnsJRFF)

## Screenshots

![Main menu](screenshot/2/right_panel.png)
<p align="center"><b>Main menu with the battery window</b></p>

## Features

**Lightweight**
- Pure OpenGL through raylib, no browser engine or heavy UI framework inside
- No Electron, Chromium / CEF, Qt or web views, so no laggy menus and no hundreds of MB of RAM
- Native C++17, one small exe with `raylib.dll`

**Profiles**
- Several profiles, each with its own favorites, play time, theme and store logins
- Optional PIN, entered on a numeric pad on the screen
- Avatars: a letter, or a generated picture (DiceBear) you can reroll
- Keyboard on the screen, so everything works without a physical keyboard

**Library**
- Steam library with 600x900 covers (SteamID or profile name + Steam Web API key)
- Epic Games library with covers and play time (sign in on the Epic page, paste the code it shows)
- Tabs: All Games, Favorites and Installed
- Game details, and launching the game through its store (Steam, Epic Games Launcher)

**Look and feel**
- Pixel perfect and color perfect: the whole menu takes the color of the selected game
- The background follows the selected game: its colors or its art, with smooth fades
- Themes and animated colors
- Background particles (bubbles, snow, rain) with a 3D parallax effect while scrolling
- Screen saver that dims the screen to black with particles after 1 to 30 minutes, for OLED screens
- UI sounds with mute and volume

**Console feel**
- Works with a keyboard, a mouse or an Xbox controller; the button hints at the bottom show
  keyboard keys or Xbox buttons depending on what you used last
- Power menu: sleep, restart and shut down the PC, or switch the profile
- Window sizes from 1024x576 up to 3840x2160 (always 16:9), or borderless fullscreen with **F11**
- Battery indicator on laptops

**Settings > About**
- System info: processor, graphics, memory, storage, Windows version, monitor and more
- Licenses of the libraries and assets

## Is this AI slop?

No. The code is written with Claude Code, and that is no secret: it is in the credits too. But a human
decides what gets built, tries it on a real PC and sends it back until it is right.

- Every screen was checked on screenshots and corrected down to single pixels
- Ideas that did not look good were thrown away, and there were many of them
- It is a native C++ program that draws its own interface, not a web page in a window
- All of the code is here, so read it and judge it yourself

Found something bad? [Open an issue](https://github.com/HODAKdev/RayDeck/issues) and it will get looked at.

## Controls

| Action        | Keyboard          | Xbox controller |
|---------------|-------------------|-----------------|
| Move          | Arrow keys        | Directional pad |
| Select / play | Enter             | A               |
| Back          | Esc / Backspace   | B               |
| Fullscreen    | F11               |                 |

The hints at the bottom right of every screen show the other buttons for that screen.

## Requirements

RayDeck runs on Windows only for now. Support for **Linux** and **RayDeckOS** is planned:
the code only for Windows is kept in `rayui/src/platform/`, so other systems can be added there.

- Windows 10 or Windows 11 (64 bit)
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
    screens/      one file per screen, grouped in menu, profile and settings
    stores/       game stores (Steam, Epic Games), the merged library is in library
    ui/           draw has the drawing helpers, widgets the top bar, keyboard and hints; layout, languages, display
    audio/        UI sounds
    platform/     code only for Windows (HTTP, images, power, system info)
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
