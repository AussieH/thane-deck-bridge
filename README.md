# Thane Deck Bridge for Skyrim

The Skyrim half of [Thane Deck](https://teatimeservers.ca/plugins/thane-deck), a Stream Deck plugin. It is a small SKSE
plugin (`ThaneDeckBridge.dll`) for Skyrim Special Edition and Anniversary Edition: once a second it writes what your
character can see about themselves to `%APPDATA%\ThaneDeck\state.json`, which the plugin draws its keys from, and it runs
the two actions the plugin leaves in `%APPDATA%\ThaneDeck\command.json` (drink a potion, light or put away a torch).

It never changes a stat or spawns anything, opens no network connection, and only reads the player. Everything the
keys press (weapon, sneak, shout, hotkeys, menus) the plugin sends as your own key bindings; apart from the potion and the torch, the bridge only reports.
This repository is here so you can see exactly what the DLL does.

## Install

Get `ThaneDeckBridge-<version>.zip` from [teatimeservers.ca](https://teatimeservers.ca/plugins/thane-deck) and install it
with Vortex or Mod Organizer 2, or copy `SKSE\Plugins\ThaneDeckBridge.dll` into the game's `Data` folder. It needs
[SKSE](https://skse.silverlock.org/) for your game version and the
[Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444). One DLL is built for
1.5.97, the 1.6 Anniversary builds and 1.7; it has been tested on 1.6.1170.

Its log is `Documents\My Games\Skyrim Special Edition\SKSE\ThaneDeckBridge.log`: the version, the game version, and a
timing line once a minute showing how long its game-thread work took (usually a few hundredths of a millisecond).

## What it reads

- Health, magicka and stamina; level and progress to the next; gold and carry weight.
- What is in each hand; the selected shout or power and its cooldown; hotkeys 1 to 8.
- Combat, sneaking, weapon drawn, sprinting, swimming, mounted, first person, auto-move, always run, overencumbered,
  indoors; while sneaking, how well hidden you are.
- Werewolf or Vampire Lord form, whether you are a vampire, and your playable race (Nord ... Argonian).
- Location and hold, the time and the Tamrielic date, the weather.
- Your horse while mounted; up to 12 active effects; up to 6 followers and their health; the quest you are tracking;
  your bounty (total and in this hold); how many health, magicka and stamina potions and torches you carry.
- Which menus are open and whether the game is paused, loading or at the main menu.

Each part is read on the game thread through SKSE's task queue, only copying values; building the JSON and writing the
file happen on a separate thread. A part that fails (for example after a game update) is switched off for the session,
named once in the log and in the state file, and the rest carries on.

## Building

Visual Studio 2022 or later with the C++ desktop workload (it brings CMake, Ninja and vcpkg). Then:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1
```

It builds `build\release\ThaneDeckBridge.dll` and runs the core tests (`build\release\core_tests.exe`), which check the
JSON, the command file and the state file without the game. Dependencies come from vcpkg; CommonLibSSE-NG is fetched at
a fixed commit by CMake.

## Licence

[GPL-3.0-or-later](COPYING.txt) with the [Modding Exception and GPL-3.0 Linking Exception](EXCEPTIONS.md), the same
terms as [CommonLibSSE-NG](https://github.com/alandtse/CommonLibVR/tree/ng), which this DLL is built with.

The Stream Deck plugin that reads the state file is a separate program and is not part of this repository.
Skyrim is a trademark of ZeniMax Media Inc.; this project is not made or endorsed by Bethesda Softworks or ZeniMax.
