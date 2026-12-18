<div align="center">

<img src="docs/store/icon.png" width="96" alt="VI Trainer icon">

# VI Trainer

**A free, open-source single-player trainer for GTA VI.**

God mode, noclip, a vehicle spawner, a gravity gun, weapons, money, teleports, weather and much more,
in a clean menu styled after the game's sunset colours.

[**Download**](https://github.com/IkBrian/VI-Trainer/releases/latest) ·
[Install](#install) ·
[Features](#features) ·
[Screenshots](#screenshots) ·
[More mods](#more-gta-vi-mods)

[![Release](https://img.shields.io/github/v/release/IkBrian/VI-Trainer?style=flat-square&color=c9349b&label=release)](https://github.com/IkBrian/VI-Trainer/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/IkBrian/VI-Trainer/total?style=flat-square&color=8e2a8c)](https://github.com/IkBrian/VI-Trainer/releases)
[![License](https://img.shields.io/github/license/IkBrian/VI-Trainer?style=flat-square&color=ff9b55)](LICENSE)
![C++](https://img.shields.io/badge/C++-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![Dear ImGui](https://img.shields.io/badge/Dear_ImGui-1f1f2e?style=flat-square)

<img src="docs/store/banner.png" width="720" alt="VI Trainer: single-player trainer for GTA VI">

</div>

> [!IMPORTANT]
> VI Trainer works with **one game build only**: the Xbox Series ("Scarlett") version **1.0.2.1**. The trainer
> checks the build and won't hook into any other version. Use it with your own copy of the game, in **story mode only**.
>
> It works with any runner that runs this build and can load a DLL into the game.

## Install

1. Download `VITrainer.dll` from the [latest release](https://github.com/IkBrian/VI-Trainer/releases/latest).
2. Put it in the `mods` folder next to VODKA: `VODKA\mods\VITrainer.dll`.
3. Start the game through VODKA as usual.
4. Wait about 20 seconds after the game window appears. The trainer hooks in by itself.
5. Press **Insert** to show or hide the menu.

On another runner, load `VITrainer.dll` the way it loads mods or DLLs. The menu works the same.

To remove it, close the game and delete `VITrainer.dll` from the `mods` folder.

### Keys

| Key | What it does |
| --- | --- |
| **Insert** | Show or hide the menu |
| **W A S D** | Noclip: move (with the menu hidden) |
| **Space / Ctrl** | Noclip: up / down |
| **Shift** | Noclip: 3× speed |
| **Space** | Super jump (on foot, when switched on) |
| **Right mouse / left click** | Gravity gun: grab / throw (when switched on) |

The **×** button only hides the menu. **Settings → Unload trainer** switches everything off and unhooks it until the
next start.

## Features

<table>
<tr><td width="50%" valign="top">

**Player**
- God mode, never wanted, infinite stamina, invisible
- Noclip with adjustable speed
- Super jump, no gravity, no ragdoll, faster running and swimming
- Auto heal, police ignore you, everyone ignores you
- Heal, refill armour, clear wanted level, clean up
- Bring the other character to you
- Add money ($10K to $10M at a time)
- Explosions in front of you (81 types)
- Character progress: Lucia's and Jason's stat ranks, criminal record and their relationship

</td><td valign="top">

**Weapons**
- Give any of 106 weapons and equipment, or all of them at once
- Infinite ammo, no reload, refill ammo
- **Teleport gun**: shoot to land where the bullet hits
- **Gravity gun**: grab people and vehicles, carry them, throw them

**Teleport**
- To your map waypoint (waits for the area to load)
- To the other character, 50 m forward, skydive from +500 m
- Save your own spots and come back to them any time

</td></tr>
<tr><td valign="top">

**Vehicles**
- Spawn any of 329 vehicles, and get put straight into the driver's seat
- Vehicle god mode, repair, flip upright, boost
- Nitro, bulletproof tyres, infinite fuel, auto-repair, auto-flip
- Engine power and top speed
- Burnout, handbrake, doors, lights, alarm, clean or dirty
- Invisible vehicle, no-gravity vehicle

</td><td valign="top">

**World**
- Set the time or freeze the clock
- Change the weather
- Game speed (slow motion)
- Traffic and pedestrian density
- Blackout

</td></tr>
</table>

Switches follow you when you swap between Lucia and Jason, and vehicle switches follow you into every vehicle you
get into.

> [!NOTE]
> Some features may not work or have crash issues at the moment.

## Screenshots

| | |
| --- | --- |
| ![Player](docs/screenshots/player.png) | ![Player: progress](docs/screenshots/player-progress.png) |
| ![Weapons](docs/screenshots/weapons.png) | ![Vehicles](docs/screenshots/vehicles.png) |
| ![Vehicle controls](docs/screenshots/vehicles-controls.png) | ![Spawner](docs/screenshots/spawner.png) |
| ![World](docs/screenshots/world.png) | ![Teleport](docs/screenshots/teleport.png) |
| ![Settings and credits](docs/screenshots/settings.png) | |

## Troubleshooting

**The menu says "Waiting for the game" for a long time.** The trainer hooks in about 20 seconds after the game
starts. If it never connects, you're probably on a different game version.

**The log.** The trainer writes what it does to `%LOCALAPPDATA%\VITrainer\trainer.log`. Paste that path into the
Windows address bar, or use **Settings → Open folder**. The log starts fresh every time the game starts, stays on
your PC and is never sent anywhere. Attach it when you report a problem.

**Saved locations** are kept in the same folder, in `locations.txt`.

**Something doesn't work, or the game crashed.** Please [open an issue](https://github.com/IkBrian/VI-Trainer/issues) with what you were doing and your log file.

## Build from source

You need Windows and [Visual Studio](https://visualstudio.microsoft.com/) or the Build Tools, with the
**Desktop development with C++** workload.

```bat
git clone --recursive https://github.com/IkBrian/VI-Trainer.git
cd VI-Trainer
build.bat
```

This makes three files in `build\`:

| File | What it is |
| --- | --- |
| `VITrainer.dll` | The trainer. Copy it to `VODKA\mods` (or load it with your runner). |
| `preview.exe` | Opens the menu on its own, without the game, so you can work on the UI. Set `VITRAINER_PAGE=0..6` to start on a page, `VITRAINER_SCROLL=<px>` (0 = bottom) to start scrolled. |
| `selftest.exe` | Checks the trainer against your game files without running the game: `build\selftest.exe "path\to\game_scarlett_master.exe"` |

### How it works

- **`src/runtime.cpp`** finds the game in memory, reads every native function's hash from its stub, hooks the
  script-update function and runs the trainer's work on the game's script thread. Every call into the game is
  guarded, so a bad handle fails that call instead of crashing the game.
- **`src/features.cpp`** holds all the features. Money and weapons go through the game's own transaction system,
  and the spawner finds the vehicle it created in the vehicle pool so it can put you in it.
- **`src/ui.cpp`** is the menu: Dear ImGui and Direct3D 11 in its own window.
- **`src/natives.hpp`** lists every native hash and game address used, with its argument layout.
- **`tools/`** has the scripts that generate the weapon, vehicle and icon-font files.

Not possible yet: freecam, outfits, and vehicle colours, upgrades and plates. Nobody has mapped the game functions
for those on this build.

## More GTA VI mods

All free, open source and made to work together on game build 1.0.2.1.

<table>
<tr>
<td align="center" width="33%" valign="top">
<a href="https://github.com/IkBrian/VI-Trainer"><img src="docs/store/icon.png" width="80" alt="VI Trainer icon"><br><b>VI Trainer</b></a><br>
<sub>God mode, noclip, 329 vehicles, 106 weapons, a gravity gun and teleports</sub><br><sub><i>you're here</i></sub>
</td>
<td align="center" width="33%" valign="top">
<a href="https://github.com/IkBrian/VI-Presence"><img src="https://raw.githubusercontent.com/IkBrian/VI-Presence/main/docs/modpage/icon.png" width="80" alt="VI-Presence icon"><br><b>VI-Presence</b></a><br>
<sub>Discord Rich Presence: your mission, vehicle, wanted stars and character</sub><br><sub><a href="https://github.com/IkBrian/VI-Presence/releases/latest">Download</a></sub>
</td>
<td align="center" width="33%" valign="top">
<a href="https://github.com/IkBrian/VI-CopBlips"><img src="https://raw.githubusercontent.com/IkBrian/VI-CopBlips/main/docs/modpage/icon.png" width="80" alt="VI-CopBlips icon"><br><b>VI-CopBlips</b></a><br>
<sub>Red and blue flashing cop dots back on the minimap</sub><br><sub><a href="https://github.com/IkBrian/VI-CopBlips/releases/latest">Download</a></sub>
</td>
</tr>
</table>

## Credits

- **[IkBrian](https://github.com/IkBrian)**: made the trainer.
- **Skuza**: VODKA, the runner the trainer was tested on.
- **[oakboat/gta6master](https://github.com/oakboat/gta6master)**: the native and memory research for this game
  build that made the trainer possible. Their findings are used, not their code.
- [Dear ImGui](https://github.com/ocornut/imgui) (MIT) and [Lucide](https://lucide.dev) icons (ISC). See
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Disclaimer

VI Trainer is a fan project. It is not affiliated with, endorsed by or connected to Rockstar Games or Take-Two
Interactive. Grand Theft Auto and GTA are their trademarks. No game files are included. It is meant for single-player
only. Use it at your own risk, and back up your save first: character progress changes are saved to your game.

Released under the [MIT licence](LICENSE).

<sub>portwatch-verify-m6642jpaqcep</sub>
