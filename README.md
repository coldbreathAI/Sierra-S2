<p align="center"><img src="https://github.com/user-attachments/assets/1c50d641-bf70-4f93-a481-50cee39abb5a" width="128" height="128" alt="Sierra S2 · San Andreas artwork"></p>
<h1 align="center">Sierra S2</h1>
<p align="center">Grand Theft Auto: San Andreas for Nintendo Switch 2 · Port by starina988</p>
<p align="center"><a href="https://github.com/coldbreathAI/Sierra-S2/releases/tag/v0.4.1"><strong>Download v0.4.1</strong></a> · <a href="docs/TESTING.md">Test results</a> · <a href="#install-on-windows">Install</a> · <a href="#update-an-existing-installation">Update</a> · <a href="docs/MODS.md">Mods</a> · <a href="docs/BUILD.md">Build from source</a></p>

> **v0.4.1 · Public beta**
>
> We tested an earlier build on Switch 2. For v0.4.1, we verified the console executable and tested gameplay on desktop. We still need feedback from Switch 2 players. **Back up your saves before updating.**

Sierra S2 runs classic San Andreas natively on Nintendo Switch 2. It adds PS2-style button positions, progressive right-stick camera controls and three visual styles. Open **Sierra** from the main menu or pause menu to change settings.

| Feature | Status | What to expect |
|---|---|---|
| Core game, controls, saves and language | Beta | Targets 1080p. A full playthrough and long sessions on this build still need testing on Switch 2. |
| [PS2 HD](#choose-a-visual-style) | Experimental beta | Converts supported assets from one PAL disc revision. Missing assets fall back to PC files. |
| [Community mods](docs/MODS.md) | Alpha | Supports selected file replacements. A pack can show **On** even when some files were skipped or overridden. |

[What we tested and what still needs checking](docs/TESTING.md) · [Report a problem](https://github.com/coldbreathAI/Sierra-S2/issues/new?template=bug-report.md)

**You need your own clean installation of San Andreas for PC, classic version 1.0.** The download contains the port and setup tools. You supply the game files. The Definitive Edition is incompatible. A PS2 disc or a Windows executable alone is insufficient.

## What you need

- A Nintendo Switch 2 that can already run Switch 2 homebrew applications (`.nro` files) and a compatible SD card.
- The PC game folder, including both `text/american.gxt` and `text/spanish.gxt`, even if you only play in English.
- A computer with [Python 3.9 or later](https://www.python.org/downloads/). The Windows setup wizard uses Tcl/Tk, included with the standard Python installer.
- **Optional for PS2 HD** — an ISO of your own European PAL disc (`SLES_525.41`, version 2.01). You can add this later.

| Installation | Free space on your computer | Free space on the SD card |
|---|---:|---:|
| PC game files | 6 GB | 6 GB |
| PC game files and PS2 HD | 16 GB during conversion | 8 GB |

## Install on Windows

1. Open the [v0.4.1 beta](https://github.com/coldbreathAI/Sierra-S2/releases/tag/v0.4.1). Under **Assets**, download **Sierra-S2-0.4.1.zip**. GitHub's *Source code* archives are for developers.
2. Extract the entire ZIP. Open **`Setup.cmd`** in the top folder.
3. Select the PC game folder containing `audio`, `data`, `models` and `text`. When asked about PS2 HD, choose **No** to use PC assets or **Yes** to select your PS2 ISO.
4. Choose a location on your computer outside the game folder. Setup creates a new `Ready-for-SD` folder there. Wait for verification and any conversion to finish.
5. Copy **the `switch` folder inside `Ready-for-SD`** to the root of your SD card. Check that the program is at `switch/SierraSA/SierraSA.nro`.
6. Open **GTA San Andreas - Sierra S2** in your homebrew launcher. New installations start in English. Change menus and subtitles under **Options → Language**. English and Spanish are available. Voices stay in English, and a missing Spanish mission line can appear in English.

Setup checks file contents locally using SHA-256. It leaves the ISO and Windows programs on your computer. Keep your prepared folder private.

**Using Linux or the command line?** Follow the [setup guide](port/switch2/setup/README.md).

## Update an existing installation

**Already on v0.4.1?** The beta label describes the existing build. You can keep your current installation.

To update from v0.4.0, close the game and back up `switch/SierraSA/user/`. Replace only **`switch/SierraSA/SierraSA.nro`** with the file at the same path in the new release ZIP. Keep your PC files and the `user`, `mods` and `editions` folders.

To add PS2 HD for the first time, run setup with your PC installation and ISO. Also copy `Ready-for-SD/switch/SierraSA/editions/ps2` to `switch/SierraSA/editions/ps2` on your SD card.

## Choose a visual style

Open **Sierra → Visual style** and press left or right. There are three choices. The third is **PS2** or **PS2 HD**, depending on the installed files. Quit completely and relaunch when switching into or out of PS2 HD.

| Style | What changes |
|---|---|
| **PC** | Original PC colours and assets. |
| **Sierra** | Warmer lighting and softer contrast. This is the default. |
| **PS2** | A PS2-style colour filter on PC assets when you skip disc conversion. |
| **PS2 HD** | Replaces the PS2 option when converted assets are available. Uses models, textures and lighting from your disc, with PC assets filling any gaps. |

The PS2 HD test conversion produced 15,005 models, 31,928 textures and 184 lighting samples. The PC engine renders them at a higher screen resolution. HD refers to screen resolution. The converter keeps the source texture detail. Materials, filtering and reflections can differ from PS2 hardware.

Under **Sierra → PS2 filter**, choose **Classic** for a softer picture or **Sharp** to align the colour layers while retaining the amber tint. **Intro movies** lets you skip the startup videos independently of in-game cutscenes.

## Controls

In menus, **A confirms** and **B goes back**. Gameplay buttons follow the physical positions on the [original PS2 controller](https://media-rockstargames-com.akamaized.net/rockstargames-newsite/img/manuals/en_us/GTATrilogy_GTASA_PS2_Manual_M01.pdf#page=3). Open **Sierra → PS2 controls** and press left or right to view the on-foot and driving guides. This screen only shows the default controls.

| Switch 2 button | On foot | In a car |
|---|---|---|
| B | Sprint | Accelerate |
| Y | Jump | Brake and reverse |
| X | Enter a vehicle | Exit the vehicle |
| A | Attack | Vehicle action |
| L | Centre the camera or check stats | Secondary action |
| R | Lock on | Handbrake |
| ZL / ZR | Cycle weapons | Look left or right. Hold both to look back. |
| Press left stick | Crouch | Horn |
| Press right stick | Look back | Special mission |
| Minus / Plus | Change view / pause | Change view / pause |

In free camera mode on foot or in a car, move the right stick slightly for fine adjustments or further for faster turns. Sierra keeps your sensitivity setting. When a controller connects, Sierra updates the old default layout automatically and preserves custom bindings. To replace custom bindings, choose **Options → Controller Setup → Restore Defaults**.

## Game fixes and mods

**Sierra → Game fixes** includes four individually selectable fixes adapted from [SilentPatch](https://github.com/CookiePLMonster/SilentPatch). All four are enabled by default and take effect immediately. The menu covers these four interface fixes, a subset of SilentPatch.

| Option | Effect |
|---|---|
| Mission title timing | Keeps titles visible for the same duration at every resolution. |
| Mission result timing | Keeps the result message from lingering longer at higher resolutions. |
| Help on completion | Keeps help messages visible when a mission ends. |
| Map cursor | Scales the cursor and keeps it within the map. |

**Sierra → Mods and textures** manages community packs separately. This feature is in **alpha**. Try one unpacked pack at a time under `switch/SierraSA/mods/`. Select it with **A**, quit the game completely and reopen it. Check the actual car, texture or weather in the game.

Sierra accepts compatible PC models, texture dictionaries and selected data files. CLEO scripts, ASI or DLL plug-ins, raw images and ZIP archives are unsupported. The [mod guide](docs/MODS.md) covers folder layout, load order and recovery.

## Troubleshooting

| Problem | What to check |
|---|---|
| Setup reports a missing file or checksum mismatch | Confirm you have classic PC 1.0. Restore the named file from your clean installation and apply mods after setup. |
| PS2 HD is missing | Check for `models` and `data` inside `switch/SierraSA/editions/ps2/`. A file named `mods/DISABLE` also pauses PS2 HD. Restart after making changes. |
| A pack shows **On** but nothing changed | Check the [file names, format and pack priority](docs/MODS.md#if-a-mod-has-no-effect). There is no per-file conflict report in v0.4.1. |
| The game stops launching after adding a mod | With the game closed, create an empty file named `switch/SierraSA/mods/DISABLE` with no extension. Follow the [recovery steps](docs/MODS.md#recover-after-a-crash). |

For other problems, [open an issue](https://github.com/coldbreathAI/Sierra-S2/issues/new?template=bug-report.md) with your Sierra version, visual style, controller and steps to reproduce the problem. Share only relevant lines from `switch/SierraSA/user/sierra.log` after removing personal details. If you already restarted, check `sierra.prev.log` in the same folder. Keep game files and saves private.

## Project

[Build and test](docs/BUILD.md) · [Credits](CREDITS.md) · [Notices](NOTICE.md) · [GPL v3](LICENSE)

Sierra S2 builds on CarlNX and [sa_modern](https://github.com/Almamu/sa_modern). This independent project has no affiliation with Rockstar Games, Take-Two Interactive, Sony or Nintendo. The San Andreas illustration shown above is used on GitHub only. The code licences do not cover the artwork or the commercial game data.
