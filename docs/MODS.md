# Mods and textures

[Back to Sierra S2](../README.md) · [Install a pack](#install-a-pack) · [Supported files](#supported-files) · [Troubleshooting](#if-a-mod-has-no-effect) · [Crash recovery](#recover-after-a-crash)

> **Community mods are in alpha.** In desktop tests, one local sample pack replaced the Infernus model and textures with those of a taxi. Another changed the sky colour using `timecyc.dat`. Neither pack has been tested on a physical Switch 2. Try one pack at a time and back up your saves first.

A pack is a folder of replacements for existing game files. You can switch a car's model and textures on or off together. The four built-in SilentPatch settings are separate, under **Sierra → Game fixes**.

## Install a pack

1. Close the game. Back up `switch/SierraSA/user/` on your computer.
2. Extract a mod for **classic San Andreas on PC**. Find its `models` or `data` folder.
3. On the SD card, create one folder under `switch/SierraSA/mods/` for the pack. Give it a short, descriptive name. Sierra uses this name in the menu.
4. Copy the mod's `models` or `data` folder into the pack. For loose files, create the folders shown below. Keep the original game filenames and leave the base game folders untouched.
5. Launch the game and open **Sierra → Mods and textures**. If the pack shows **Off**, select it and press **A**. You should see **Will enable**.
6. Quit the game completely and launch it again. Check for **On**, then look for the actual change in the game. For a car replacement, find that specific car.

### Example car pack

For an Infernus replacement, put the model (`.dff`) and textures (`.txd`) together. If you only have a texture, include just `infernus.txd`.

```text
switch/SierraSA/mods/
└── 03 Infernus/
    └── models/
        └── gta3/
            ├── infernus.dff
            └── infernus.txd
```

Other valid paths include `switch/SierraSA/mods/01 Sky/data/timecyc.dat` for lighting and weather, and `switch/SierraSA/mods/02 Paint/models/generic/vehicle.txd` for shared vehicle textures.

## Manage your packs

**On** and **In use** mean that Sierra enabled the pack at startup. The count shows how many files passed the initial checks. Sierra can skip individual files, fall back to the original during loading or use another pack's replacement. The menu has no per-file report or conflict warnings yet.

| Menu item | What it means |
|---|---|
| **On** / **Off** | The current state of the pack. Press **A** to change it. |
| **Will enable** / **Will disable** | Sierra saved your choice. Restart the game to apply it. |
| **Page** | With more than five packs, highlight this row and press left or right to switch pages. |
| **Disable all** | Turn off all packs on the next launch. Files stay on the SD card. |
| **Bypassed** / **Paused** | The `mods/DISABLE` file is present. See the [recovery steps](#recover-after-a-crash). |

Enabled packs take priority over the visual style. If two enabled packs supply a valid replacement for the same file, the last folder in alphabetical order wins. For example, `02 Paint` overrides `01 Paint` for that file. Both can still show **On**. Sierra remembers selections by folder name, so recheck the settings after renaming a pack.

## Supported files

| Type | Location inside the pack | Requirements |
|---|---|---|
| PC textures (`.txd`) and models (`.dff`) | `models/gta3/`, `models/gta_int/`, `models/cutscene/` or `models/player/` | Match an existing entry in the corresponding PC IMG archive. Up to 16 MiB per file. |
| Player clothing models | `models/player/` | Keep all three body variants and the original file's sector count. |
| Other PC texture dictionaries | Original path under `models/` | Match an existing file, up to 16 MiB. |
| Text data (`.dat`, `.cfg`, `.ide`, `.ipl`, `.zon`) | Original path under `data/` | Match an existing file, up to 4 MiB. The loader excludes `data/default.dat` and paths starting with `data/gta`. Lighting changes in `timecyc.dat` require all 184 rows. |

**Unsupported** formats include ZIP and other archives, whole IMG replacements, raw PNG or DDS images, native PS2 models and textures, CLEO scripts and Windows ASI or DLL plug-ins. A mod that depends on a script or plug-in may be incomplete even if Sierra accepts its textures.

## If a mod has no effect

- **Missing from the menu** — Put `models` or `data` directly inside the pack folder. Remove extra folders such as `models/models/`. Copy actual files and folders to the SD card. Sierra lists packs that pass the initial checks for at least one file.
- **On but unchanged** — Disable the other packs, fully quit the game, then relaunch and check the same car, location or weather. Compare the filenames with the original PC files. Check that the mod was built for the classic PC version and can run without scripts or plug-ins.
- **Scan limit reached** — Move unused packs off the card. Sierra recognises up to **256 packs** and scans up to **32,768 entries**, including directories. High-resolution textures can exhaust memory well before these limits.

## Recover after a crash

1. Close the game. On the SD card, create an empty file named **`switch/SierraSA/mods/DISABLE`**. Check that the filename has no extension such as `.txt`.
2. Launch Sierra. This temporarily bypasses all community packs and PS2 HD while keeping your choices.
3. Close the game again. Move the suspect pack off the SD card and remove `DISABLE`.
4. Restart Sierra. If the problem persists, repeat the process with the other recently added packs.
