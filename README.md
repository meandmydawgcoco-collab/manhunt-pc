# Manhunt PC (Xbox)

> [!WARNING]
> **NEVER run random, untrusted PowerShell scripts from strangers.** Not from issues, comments, Discord or videos.
> A command like `iex (irm ...)` downloads and runs a program from someone else's site, and can take over your PC.
> This project never asks you to paste one: the only PowerShell it uses is in its own files and releases.
> If a comment tells you to run one, don't, and report it.

An unofficial native Windows port of the original Xbox version of **Manhunt** (2003), made by recompiling the game's
Xbox code into a PC program with [XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp). It runs at 60 fps, in a
window or full screen, at any resolution, and can use HD texture packs.

> [!NOTE]
> Nothing of the game is in this project or its downloads. You need your own copy of Manhunt for the Xbox: a disc
> image (`.iso`) you made from your disc. The port is built from it on your own PC.

Tested with the **European** release (title 54540019, `default.xbe` SHA-1 `15cbf961638eeb90404977f366519c800e5359c6`).
Other releases need their own config and are not supported yet.

## How to play

**With RecompLauncher (easiest):** add this project in [RecompLauncher](https://recomplauncher.com), pick your
Manhunt `.iso`, and press Play.

**By hand:**
1. Download the latest `Manhunt.zip` from [Releases](../../releases) and unzip it anywhere.
2. Put your Manhunt `.iso` in the `assets` folder beside `Manhunt.exe` (or start `Manhunt.exe --game="path\to\your.iso"`).
3. Start `Manhunt.exe`. The very first start turns the game's code into a PC program, which takes a few minutes and
   only happens once. Press Enter when it says it is ready.

Settings are in `settings.toml` beside the exe (display mode, resolution, frame rate cap, VSync, renderer, HDR,
texture filtering, HD textures). Saves are kept in the `hdd` folder.

The text comes in English, German, French, Spanish and Italian: press **F10** and choose under Language, or use
RecompLauncher's settings. It changes the next time the game starts.

## Widescreen, ultrawide and field of view

On a 16:9 screen people and things have their real shape. The Xbox game drew everything about 17% too wide there; the port
shows a little more at the sides instead. The radar, text, menus and videos keep the 4:3 shape they were made in.

Screens wider than 16:9 (21:9, 32:9) are filled: you see more of the level at the sides, not a stretched picture. The
radar, health, text and menus keep their shape and stay in the middle, and videos have black bars. It is on by itself;
`ultrawide = false` in `settings.toml` (or RecompLauncher) goes back to 16:9.

`fov` is the field of view in percent of the game's own, 100 by default: 120 shows more all round, up to 160.
A very wide picture takes more of the graphics card; lower Render Resolution if it does not hold 60 fps.

## Controls

Xbox, PlayStation and Switch controllers work (plug in any time, with rumble).

**Keyboard and mouse** play like the PC version: the mouse turns you and looks up and down, A and D step sideways.

| Key | What it does | Xbox pad |
| --- | --- | --- |
| Mouse | Turn, look up and down | Right stick |
| W A S D | Walk, step left and right | Left stick |
| Left mouse (or Space) | Quick attack, execute, shoot | A |
| Middle mouse or R | Hard attack, reload | X |
| Right mouse | Lock on, aim | Left trigger |
| Shift | Sprint | Right trigger |
| Ctrl | Walk softly (sneak) | Left stick, a little |
| E | Use, pick up, wall | Y |
| Q | Swap item (hold) | B |
| V | Free aim, first person view | Right stick click |
| C | Left stick click | Left stick click |
| 1 2 3 4 | D-pad up, down, left, right (items, leaning) | D-pad |
| Z / X | White / Black | White / Black |
| Enter or Esc | Pause | Start |
| Tab | Back | Back |

In menus: arrow keys or W A S D to choose, Enter, Space or left mouse to confirm, Esc, Q or right mouse to go back.
**F10**, or Back and Start held together on a controller, opens the port's own menu: mouse speed, a separate up and down
speed, inverting, and **Quit to Windows**. Alt+F4 quits too. Save first: the game only keeps what it saved itself.

The game's hints still name the Xbox buttons. The mouse settings are in RecompLauncher as well, or `mouse_sensitivity`
(percent), `mouse_vertical` (up and down, percent of that) and `mouse_invert` in `settings.toml`.

With a controller, the game's own Settings, Controls, **Type B** (Dual thumbstick movement) makes the left stick step
sideways and the right one turn, like newer games.

## HD textures

The port can use the textures of a **PC** Manhunt texture pack, such as the community "Manhunt HD Remaster", in place
of the Xbox ones. The pack itself is not included: use one you have.

1. Install or unpack the pack somewhere (it is a set of `.txd` files in `levels` and `pictures` folders).
2. With your `.iso` in `assets`, start **`Manhunt HD Pack.exe`** and pick the pack's folder (or drop the folder on it).
3. It writes the HD textures to `textures\replacement`. Start the game: they are used from then on.
   `custom_textures = false` in `settings.toml` turns them off.

With the HD Remaster pack it replaces 2,350 of the game's textures.

## What was fixed for this port

- **Audio:** the recompiler pushed 2 bytes for `push ds`/`push es` but popped 4, which crashed the Miles Sound System
  start up. Fixed in `sdk-patches/`, applied to the SDK automatically by the build.
- **Saves screen:** a save slot with no date yet crashed the save list; it now shows the game's own empty date.
- **Graphics:** the game's Direct3D library is optimised in a way the symbol finder cannot see into; the five values
  it needs were found by hand (`config/fixes.toml`, each with the instruction that proves it).
- **Text:** menu lines and other texts lost their first letters, as the game wrote the next text over one not drawn yet.
- **Videos:** the intro and the game's other videos showed one flat colour in place of the picture.
- **Colours:** textures with a palette took their colours from the wrong one, or showed something else that was in memory
  before: the Controls page's text could not be read.
- **Mouse look**, the PC version's keys, and starting from a disc image anywhere (`--game`).

## Request a feature

Is there something you would like to see, here or in any of these ports? Open an
[issue](../../issues/new) and say what you would like. Requests are looked at for all the games, not just this one.

## Building it yourself

1. Install [Visual Studio 2022](https://visualstudio.microsoft.com/) (Community is free) with **Desktop development
   with C++**. `build.bat` offers to add the clang and CMake parts it needs.
2. Clone this repository and put your Manhunt `.iso` (or the extracted game files) in its `assets` folder.
3. Double-click `build.bat`. It reads `default.xbe` from the image, finds the Xbox libraries' functions, recompiles
   the game and builds `out\build\release\Manhunt.exe`. The SDK is downloaded automatically.
4. `release.bat` makes `Manhunt.zip` for others: the program and the compiler, without any of the game's code.

Files:
- `config/game.toml`: where the Xbox libraries' functions are in the game (addresses only). Written by `xbe_symbols`;
  `config/fixes.toml` holds what was found by hand and is merged into it on every build.
- `src/game/`: the port's fixes to the game. `src/app/keyboard.cpp`: keyboard and mouse.
- `tools/hdpack/`: Manhunt HD Pack.exe. `tools/extract_xbe.ps1`: copies `default.xbe` out of a disc image.
- `sdk-patches/`: fixes to XboxXBERecomp, applied by CMake.

The technical details are in [for-nerds.md](for-nerds.md).

## Credits

- [XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp) by TGP482 (MIT), which does the recompiling and runs the
  game. Its third party licenses are in `THIRD_PARTY.txt` in the download.
- Manhunt is © Rockstar Games. This project is not affiliated with or endorsed by Rockstar Games or Take-Two.

🤖 Generated with [Claude Code](https://claude.com/claude-code)
