# Sierra S2 for Nintendo Switch 2

[Español](../README.md) · [Download the latest release](https://github.com/coldbreathAI/Sierra-S2/releases/latest) · [Build guide](BUILD.md)

Sierra S2 is a native ARM64 homebrew port of the classic PC version of San Andreas. It includes Spanish and English menus, PS2-style controls, a revised camera and optional visuals converted from your own PS2 disc.

## What you need

- A Switch 2 already able to launch homebrew built for Switch 2 and a compatible SD card.
- Your own clean installation of **classic San Andreas PC 1.0**, including the original English and Spanish text files. The Definitive Edition is incompatible. The PS2 disc alone is insufficient.
- A PC with [Python 3.9 or newer](https://www.python.org/downloads/). The Windows GUI uses Tk. Allow 6 GB free on the computer and on the card for the PC installation.
- Optionally, a personal PAL European **SLES_525.41 v2.01** ISO for PS2 HD. Allow 16 GB of temporary space on the computer and 8 GB free on the SD card.

## Install

1. Download **Sierra-S2-0.4.0.zip** from [Releases](https://github.com/coldbreathAI/Sierra-S2/releases/latest). The automatically generated *Source code* archives require compilation.
2. Extract the entire ZIP. On Windows run **Preparar.cmd** in the top folder. On Linux use the [command line](../port/switch2/setup/README.md#terminal).
3. Select the PC folder with `data`, `models`, `audio` and `text`. Choose whether to add PS2 HD. Select your ISO if prompted. Pick a location for a new `Listo-SD` folder, outside the PC installation.
4. Wait for verification and conversion to finish. Copy **`Listo-SD/switch`** to the root of your SD card. Launch **GTA San Andreas - Sierra S2** from your homebrew launcher. The final path is `switch/SierraSA/SierraSA.nro`.
5. New installations start in Spanish. To switch, select **Opciones → Idioma → English**. To use your converted PS2 assets, choose **Sierra → Visual style → PS2 HD**, quit completely and relaunch.

The tool verifies game files locally, without uploading them. Restore any mismatched file from your clean installation and apply community mods separately afterwards. Your disc image stays on the computer.

**Updating** an existing installation only requires replacing `switch/SierraSA/SierraSA.nro` with the new NRO while the game is closed. Back up `user` first. Retain all other folders, especially `editions`, `mods` and `user`. If adding PS2 HD for the first time, copy the new `editions/ps2` folder as well.

## Controls

Open **Sierra → PS2 controls** from the main or pause menu and use left and right to switch between on-foot and car controls. Button positions follow the [original PS2 manual](https://media-rockstargames-com.akamaized.net/rockstargames-newsite/img/manuals/en_us/GTATrilogy_GTASA_PS2_Manual_M01.pdf#page=3). **A confirms** and **B cancels** in menus.

| Button | On foot | In a car |
|---|---|---|
| B | Sprint | Accelerate |
| Y | Jump | Brake and reverse |
| X | Enter a vehicle | Exit |
| A | Attack | Vehicle action |
| L | Centre camera or view stats | Secondary action |
| R | Target lock | Handbrake |
| ZL / ZR | Cycle weapons | Look left or right, both to look back |
| Press left stick | Crouch | Horn |
| Press right stick | Look behind | Special mission |
| Minus / Plus | Change view / pause | Change view / pause |

The right stick uses a radial dead zone and progressive response for free camera movement. Custom mappings are preserved. To replace a custom mapping with the new defaults, use **Options → Controller Setup → Restore Defaults**.

## Visual options, fixes and mods

- **PC** keeps PC colours. **Sierra** adds warmth. **PS2** uses a colour filter if you skipped disc conversion. **PS2 HD** uses converted models, textures and lighting data. The game runs at 1920 × 1080 with a choice of Classic or Sharp PS2 filtering. Reflections, filtering and materials may differ from original hardware.
- **Game fixes** offers four integrated SilentPatch adjustments. The first two affect mission title and result display times, the third keeps help visible at mission completion and the fourth corrects map cursor size and limits. Changes apply immediately.
- **Mods and textures** loads optional community packs. See the [examples and recovery guide](MODS.md#mods-and-textures). Restart to apply changes. If a pack prevents launch, create an empty file named `switch/SierraSA/mods/DISABLE` with no extension. This also pauses PS2 HD.
- **Intro movies** can be disabled independently of in-game cutscenes.

If you encounter a problem, [open an issue](https://github.com/coldbreathAI/Sierra-S2/issues) with your version, controller, profile and reproduction steps. Remove personal information from log excerpts. Please keep game data and saves private.

[Credits](../CREDITS.md) · [Notices](../NOTICE.md) · [License](../LICENSE)
