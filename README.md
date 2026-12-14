<p align="center"><img src="https://github.com/user-attachments/assets/1c50d641-bf70-4f93-a481-50cee39abb5a" width="128" height="128" alt="Sierra S2 · San Andreas artwork"></p>
<h1 align="center">Sierra S2</h1>
<p align="center">Grand Theft Auto: San Andreas for Nintendo Switch 2 · Port by starina988</p>
<p align="center"><a href="https://github.com/coldbreathAI/Sierra-S2/releases/latest"><strong>Download the latest release</strong></a> · <a href="#install-on-windows">Install</a> · <a href="#update-an-existing-installation">Update</a> · <a href="docs/MODS.md">Mods</a> · <a href="docs/BUILD.md">Build from source</a></p>

Sierra S2 runs the classic PC version of San Andreas natively on Nintendo Switch 2. It features PS2-style controls, a smoother right-stick camera, optional PS2 visuals and an in-game mod manager.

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

1. Open the [latest release](https://github.com/coldbreathAI/Sierra-S2/releases/latest). Under **Assets**, download the ZIP whose name starts with **Sierra-S2-**. GitHub's *Source code* archives are for developers.
2. Extract the entire ZIP. Open **`Setup.cmd`** in the top folder.
3. Select the PC game folder containing `audio`, `data`, `models` and `text`. When asked about PS2 HD, choose **No** to use PC assets or **Yes** to select your PS2 ISO.
4. Choose a location on your computer outside the game folder. Setup creates a new `Ready-for-SD` folder there. Wait for verification and any conversion to finish.
5. Copy **the `switch` folder inside `Ready-for-SD`** to the root of your SD card. Check that the program is at `switch/SierraSA/SierraSA.nro`.
6. Open **GTA San Andreas - Sierra S2** in your homebrew launcher. New installations start in English. You can switch to Spanish under **Options → Language**.

Setup checks file contents locally using SHA-256. It leaves the ISO and Windows programs on your computer. Keep your prepared folder private.

**Using Linux or the command line?** Follow the [setup guide](port/switch2/setup/README.md).

## Update an existing installation

Close the game and back up `switch/SierraSA/user/`. Replace only **`switch/SierraSA/SierraSA.nro`** with the file at the same path in the new release ZIP. Keep your PC files and the `user`, `mods` and `editions` folders.

To add PS2 HD for the first time, run setup with your PC installation and ISO. Also copy `Ready-for-SD/switch/SierraSA/editions/ps2` to `switch/SierraSA/editions/ps2` on your SD card.

## Choose a visual style

Open **Sierra → Visual style** from the main menu or pause menu. Use left and right to switch styles. If the game asks for a restart, quit completely and reopen it.

| Style | What changes |
|---|---|
| **PC** | Original PC colours and assets. |
| **Sierra** | Warmer lighting and softer contrast. |
| **PS2** | A PS2-style colour filter on PC assets when you skip disc conversion. |
| **PS2 HD** | Replaces the PS2 option when converted assets are available. Uses models, textures and lighting from your disc, with PC assets filling any gaps. |

The supported disc provides 15,005 models, 31,928 textures and 184 lighting samples for PS2 HD. Sierra renders at 1920 × 1080 using the PC engine. Reflections, filtering and materials can differ from original PS2 hardware.

Under **Sierra → PS2 filter**, choose **Classic** for a softer picture or **Sharp** to align the colour layers while retaining the amber tint. **Intro movies** lets you skip the startup videos independently of in-game cutscenes.

## Controls

In menus, **A confirms** and **B goes back**. Gameplay buttons follow the physical positions on the [original PS2 controller](https://media-rockstargames-com.akamaized.net/rockstargames-newsite/img/manuals/en_us/GTATrilogy_GTASA_PS2_Manual_M01.pdf#page=3). Open **Sierra → PS2 controls** and press left or right to switch between the two layouts.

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

Move the right stick slightly for fine adjustments or further for faster turns. Sierra keeps your sensitivity setting. When a controller connects, Sierra updates the old default layout automatically and preserves custom bindings. To replace custom bindings, choose **Options → Controller Setup → Restore Defaults**.

## Game fixes and mods

**Sierra → Game fixes** includes four individually selectable fixes adapted from [SilentPatch](https://github.com/CookiePLMonster/SilentPatch). Changes take effect immediately.

| Option | Effect |
|---|---|
| Mission title timing | Keeps titles visible for the same duration at every resolution. |
| Mission result timing | Restores the original duration of the mission result message. |
| Help on completion | Keeps help messages visible when a mission ends. |
| Map cursor | Scales the cursor and keeps it within the map. |

**Sierra → Mods and textures** manages community packs separately. Place each unpacked mod in its own folder under `switch/SierraSA/mods/`, select it with **A** and restart the game. See the [mod guide](docs/MODS.md) for a worked example, file formats, load order and recovery.

## Troubleshooting

| Problem | What to check |
|---|---|
| Setup reports a missing file or checksum mismatch | Confirm you have classic PC 1.0. Restore the named file from your clean installation and apply mods after setup. |
| PS2 HD is missing | Check for `models` and `data` inside `switch/SierraSA/editions/ps2/`. A file named `mods/DISABLE` also pauses PS2 HD. Restart after making changes. |
| The game stops launching after adding a mod | With the game closed, create an empty file named `switch/SierraSA/mods/DISABLE` with no extension. Follow the [recovery steps](docs/MODS.md#recover-after-a-crash). |

For other problems, [open an issue](https://github.com/coldbreathAI/Sierra-S2/issues) with your Sierra version, visual style, controller and steps to reproduce the problem. Share only relevant lines from `switch/SierraSA/user/sierra.log` after removing personal details. Keep game files and saves private.

## Project

[Build and test](docs/BUILD.md) · [Credits](CREDITS.md) · [Notices](NOTICE.md) · [GPL v3](LICENSE)

Sierra S2 builds on CarlNX and [sa_modern](https://github.com/Almamu/sa_modern). This independent project has no affiliation with Rockstar Games, Take-Two Interactive, Sony or Nintendo. The San Andreas illustration shown above is used on GitHub only. The code licences do not cover the artwork or the commercial game data.
