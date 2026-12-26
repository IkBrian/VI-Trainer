<div align="center">

<img src="docs/store/banner.png" width="100%" alt="VI Trainer: single-player trainer for GTA VI">

# VI Trainer

**A free, open-source single-player trainer for *Grand Theft Auto VI* on PC (game build `1.0.2.1`)**<br>
*God mode, noclip, a vehicle spawner, a gravity gun, weapons, money, teleports and weather, in a menu styled after the game's sunset colours.*

<a href="https://github.com/IkBrian/VI-Trainer/releases/latest"><img src="https://img.shields.io/badge/Download-VITrainer.dll-c9349b?style=for-the-badge&logo=github&logoColor=white" alt="Download VITrainer.dll"></a>

[![Release](https://img.shields.io/github/v/release/IkBrian/VI-Trainer?style=flat-square&color=c9349b&label=release&labelColor=1d0a33)](https://github.com/IkBrian/VI-Trainer/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/IkBrian/VI-Trainer/total?style=flat-square&color=8e2a8c&labelColor=1d0a33)](https://github.com/IkBrian/VI-Trainer/releases)
![Single-player](https://img.shields.io/badge/mode-single--player-4fe0a6?style=flat-square&labelColor=1d0a33)
![One DLL](https://img.shields.io/badge/install-one_DLL-ff9b55?style=flat-square&labelColor=1d0a33)
![Runner compatible](https://img.shields.io/badge/runner-compatible-b56bff?style=flat-square&labelColor=1d0a33)
[![License](https://img.shields.io/github/license/IkBrian/VI-Trainer?style=flat-square&color=f36a78&labelColor=1d0a33)](LICENSE)

**[Preview](#preview)** · **[Features](#features)** · **[Install](#install)** · **[Keys](#keys)** · **[Update](#update)** ·
**[Troubleshooting](#troubleshooting)** · **[More mods](#more-gta-vi-mods)**

</div>

---

## Preview

<div align="center">

<table>
<tr>
<td width="50%"><img src="docs/store/gallery-1-player.png" alt="Player page"><p align="center"><sub><b>Player</b></sub></p></td>
<td width="50%"><img src="docs/store/gallery-2-player-progress.png" alt="Character progress"><p align="center"><sub><b>Character progress</b></sub></p></td>
</tr>
<tr>
<td><img src="docs/store/gallery-3-weapons.png" alt="Weapons page"><p align="center"><sub><b>Weapons</b></sub></p></td>
<td><img src="docs/store/gallery-4-vehicles.png" alt="Vehicles page"><p align="center"><sub><b>Vehicles</b></sub></p></td>
</tr>
</table>

<details>
<summary><b>More screenshots</b></summary>

<br>

<table>
<tr>
<td width="50%"><img src="docs/store/gallery-5-vehicles-controls.png" alt="Vehicle controls"><p align="center"><sub><b>Vehicle controls</b></sub></p></td>
<td width="50%"><img src="docs/store/gallery-6-spawner.png" alt="Vehicle spawner"><p align="center"><sub><b>Spawner</b></sub></p></td>
</tr>
<tr>
<td><img src="docs/store/gallery-7-world.png" alt="World page"><p align="center"><sub><b>World</b></sub></p></td>
<td><img src="docs/store/gallery-8-teleport.png" alt="Teleport page"><p align="center"><sub><b>Teleport</b></sub></p></td>
</tr>
</table>

</details>

</div>

---

## Features

- **329 vehicles:** spawn any of them and get put straight into the driver's seat.
- **106 weapons:** give any weapon or all of them, with infinite ammo, plus a **teleport gun** and a **gravity gun**.
- **God mode and noclip:** never wanted, infinite stamina, invisible, super jump, no ragdoll and more.
- **Teleports:** to your waypoint, to the other character, or to your own saved spots.
- **World:** set the time or freeze it, change the weather, slow motion, traffic and blackout.
- **Character progress:** Lucia's and Jason's stat ranks, criminal record and their relationship.
- **Follows you:** switches stay on when you swap between Lucia and Jason, and vehicle switches follow you into every
  vehicle.
- **Guarded calls:** every call into the game is guarded, so a bad call fails instead of crashing the game.

<details>
<summary><b>Everything in the menu</b></summary>

<br>

<table>
<tr><td width="50%" valign="top">

### 🧍 Player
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

### 🔫 Weapons
- Give any of 106 weapons and equipment, or all of them at once
- Infinite ammo, no reload, refill ammo
- **Teleport gun**: shoot to land where the bullet hits
- **Gravity gun**: grab people and vehicles, carry them, throw them

### 📍 Teleport
- To your map waypoint (waits for the area to load)
- To the other character, 50 m forward, skydive from +500 m
- Save your own spots and come back to them any time

</td></tr>
<tr><td valign="top">

### 🚗 Vehicles
- Spawn any of 329 vehicles, and get put straight into the driver's seat
- Vehicle god mode, repair, flip upright, boost
- Nitro, bulletproof tyres, infinite fuel, auto-repair, auto-flip
- Engine power and top speed
- Burnout, handbrake, doors, lights, alarm, clean or dirty
- Invisible vehicle, no-gravity vehicle

</td><td valign="top">

### 🌤️ World
- Set the time or freeze the clock
- Change the weather
- Game speed (slow motion)
- Traffic and pedestrian density
- Blackout

</td></tr>
</table>

</details>

> [!NOTE]
> Some features may not work or have crash issues at the moment.

---

## Compatibility

| | |
| :--- | :--- |
| **Game** | GTA VI PC, build **1.0.2.1** only (the trainer checks the build and won't hook into any other version) |
| **Mode** | Story mode, with your own copy of the game |
| **Runner** | Any runner that runs this build and can load a DLL into the game |
| **System** | Windows 10 or 11 |

---

## Install

> [!TIP]
> Three steps, about a minute.

1. **Download** `VITrainer.dll` from the [latest release](https://github.com/IkBrian/VI-Trainer/releases/latest).
2. **Drop it** in your runner's `mods` folder (or load it the way your runner loads DLLs).
3. **Play.** Start the game as usual. About 20 seconds after the game window appears, the trainer hooks in by itself.
   Press **Insert** to show or hide the menu.

To remove it, close the game and delete `VITrainer.dll` from the `mods` folder.

### Keys

| Key | What it does |
| --- | --- |
| <kbd>Insert</kbd> | Show or hide the menu |
| <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd> | Noclip: move (with the menu hidden) |
| <kbd>Space</kbd> / <kbd>Ctrl</kbd> | Noclip: up / down |
| <kbd>Shift</kbd> | Noclip: 3× speed |
| <kbd>Space</kbd> | Super jump (on foot, when switched on) |
| <kbd>Right mouse</kbd> / <kbd>Left click</kbd> | Gravity gun: grab / throw (when switched on) |

The **×** button only hides the menu. **Settings → Unload trainer** switches everything off and unhooks it until the
next start.

## Update

1. Close the game.
2. Replace `VITrainer.dll` in your `mods` folder with the new one.

Your saved teleport spots stay, in `%LOCALAPPDATA%\VITrainer\locations.txt`.

---

## Troubleshooting

<details>
<summary><b>Common problems</b></summary>

<br>

- **The menu says "Waiting for the game" for a long time:** the trainer hooks in about 20 seconds after the game
  starts. If it never connects, you're probably on a different game version.
- **Where is the log?** `%LOCALAPPDATA%\VITrainer\trainer.log`. Paste that path into the Windows address bar, or use
  **Settings → Open folder**. The log starts fresh every time the game starts, stays on your PC and is never sent
  anywhere.
- **Something doesn't work, or the game crashed:** [open an issue](https://github.com/IkBrian/VI-Trainer/issues) with
  what you were doing and your log file.

</details>

---

## For developers

<details>
<summary><b>Build from source</b></summary>

<br>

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
| `VITrainer.dll` | The trainer. Copy it to your runner's `mods` folder (or load it with your runner). |
| `preview.exe` | Opens the menu on its own, without the game, so you can work on the UI. Set `VITRAINER_PAGE=0..6` to start on a page, `VITRAINER_SCROLL=<px>` (0 = bottom) to start scrolled. |
| `selftest.exe` | Checks the trainer against your game files without running the game: `build\selftest.exe "path\to\game_scarlett_master.exe"` |

</details>

<details>
<summary><b>How it works</b></summary>

<br>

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

</details>

<div align="center">

## More GTA VI mods

<sub>All free and open source, and they work together on game build 1.0.2.1.</sub>

<table>
<tr>
<td align="center" width="50%" valign="top">
<a href="https://github.com/IkBrian/VI-Trainer"><img src="docs/store/banner.png" alt="VI Trainer"></a><br>
<b>VI Trainer</b><br>
<sub>God mode, noclip, 329 vehicles, 106 weapons, a gravity gun and teleports</sub><br><br>
<img src="https://img.shields.io/badge/you're_here-555?style=flat-square" alt="You're here">
</td>
<td align="center" width="50%" valign="top">
<a href="https://github.com/IkBrian/VI-Presence"><img src="https://raw.githubusercontent.com/IkBrian/VI-Presence/main/docs/modpage/banner.png" alt="VI-Presence"></a><br>
<b><a href="https://github.com/IkBrian/VI-Presence">VI-Presence</a></b><br>
<sub>Discord Rich Presence: where you are, your mission, vehicle, weather and character</sub><br><br>
<a href="https://github.com/IkBrian/VI-Presence/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI-Presence"></a>
</td>
</tr>
<tr>
<td align="center" width="50%" valign="top">
<a href="https://github.com/IkBrian/VI-CopBlips"><img src="https://raw.githubusercontent.com/IkBrian/VI-CopBlips/main/docs/modpage/banner.png" alt="VI-CopBlips"></a><br>
<b><a href="https://github.com/IkBrian/VI-CopBlips">VI-CopBlips</a></b><br>
<sub>Red and blue flashing cop dots back on the minimap</sub><br><br>
<a href="https://github.com/IkBrian/VI-CopBlips/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI-CopBlips"></a>
</td>
<td align="center" width="50%" valign="top">
<a href="https://github.com/IkBrian/VI-SeaLevel"><img src="https://raw.githubusercontent.com/IkBrian/VI-SeaLevel/main/docs/banner.png" alt="VI-SeaLevel"></a><br>
<b><a href="https://github.com/IkBrian/VI-SeaLevel">VI-SeaLevel</a></b><br>
<sub>Flood the streets, or drain the sea to walk the seabed</sub><br><br>
<a href="https://github.com/IkBrian/VI-SeaLevel/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI-SeaLevel"></a>
</td>
</tr>
<tr>
<td align="center" colspan="2" valign="top">
<a href="https://github.com/IkBrian/VI-Snow"><img src="https://raw.githubusercontent.com/IkBrian/VI-Snow/main/docs/banner.png" width="50%" alt="VI-Snow"></a><br>
<b><a href="https://github.com/IkBrian/VI-Snow">VI-Snow</a></b><br>
<sub>Let it snow in Leonida: snow on the ground and falling snow, on and off with F11</sub><br><br>
<a href="https://github.com/IkBrian/VI-Snow/releases/latest"><img src="https://img.shields.io/badge/Download-c9349b?style=flat-square" alt="Download VI-Snow"></a>
</td>
</tr>
</table>

</div>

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

---

<div align="center">

<sub>Released under the <a href="LICENSE">MIT licence</a>.</sub>

<sub>portwatch-verify-m6642jpaqcep</sub>

</div>
