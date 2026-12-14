# Mods and textures

[Back to Sierra S2](../README.md) · [Install a pack](#install-a-pack) · [Supported files](#supported-files) · [Troubleshooting](#recover-after-a-crash)

A pack is a folder containing one or more replacements for game files. For example, you can give a car a new paint job and a different model, then switch both on or off together. The separate **Sierra → Game fixes** menu controls the four built-in SilentPatch fixes.

## Install a pack

1. Close the game. Back up `switch/SierraSA/user/` on your computer.
2. Extract a mod for **classic San Andreas on PC**. Find its `models` or `data` folder.
3. On the SD card, create one folder under `switch/SierraSA/mods/` for the pack. Give it a short, descriptive name. Sierra uses this name in the menu.
4. Copy the mod's `models` or `data` folder into the pack. If the download only contains loose files, create the folders shown below. Keep the original game filenames.
5. Launch the game and open **Sierra → Mods and textures**. Select the pack and press **A**. New packs start disabled.
6. Quit the game completely and launch it again. The pack should now show **On**. Highlight it to see the file count, content type and whether the game is using it.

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

If a pack is missing from the list, check for extra folders such as `models/models/` or an extra directory between the pack name and `models`. Each pack needs at least one compatible file. A pack can appear even if Sierra skips some files.

## Manage your packs

| Menu item | What it means |
|---|---|
| **On** / **Off** | The current state of the pack. Press **A** to change it. |
| **Will enable** / **Will disable** | Sierra saved your choice. Restart the game to apply it. |
| **Page** | With more than five packs, highlight this row and press left or right to switch pages. |
| **Disable all** | Turn off all packs on the next launch. Files stay on the SD card. |
| **Paused** | The `mods/DISABLE` file is present. See the [recovery steps](#recover-after-a-crash). |

Enabled packs take priority over the visual style. When two active packs replace the same file, the last folder in alphabetical order wins. For example, `02 Paint` overrides `01 Paint`. Use numbered prefixes to set the order. Recheck your selection after renaming a folder.

## Supported files

| Type | Location inside the pack | Requirements |
|---|---|---|
| PC textures (`.txd`) and models (`.dff`) | `models/gta3/`, `models/gta_int/`, `models/cutscene/` or `models/player/` | Match an existing entry in the corresponding PC IMG archive. Up to 16 MiB per file. |
| Player clothing models | `models/player/` | Keep all three body variants and the original file's sector count. |
| Other PC texture dictionaries | Original path under `models/` | Match an existing file, up to 16 MiB. |
| Text data (`.dat`, `.cfg`, `.ide`, `.ipl`, `.zon`) | Original path under `data/` | Match an existing file, up to 4 MiB. The loader excludes `data/default.dat` and paths starting with `data/gta`. Lighting changes in `timecyc.dat` require all 184 rows. |

Sierra skips archives, whole IMG replacements, raw PNG or DDS images, CLEO scripts and Windows ASI or DLL plug-ins. It recognises up to **256 packs** and scans up to **32,768 entries**, including directories. High-resolution packs can exhaust available memory before reaching these limits. Try one pack at a time.

## Recover after a crash

1. Close the game. On the SD card, create an empty file named **`switch/SierraSA/mods/DISABLE`**. Check that the filename has no extension such as `.txt`.
2. Launch Sierra. This temporarily bypasses all community packs and PS2 HD while keeping your choices.
3. Close the game again. Move the suspect pack off the SD card and remove `DISABLE`.
4. Restart Sierra. If the problem persists, repeat the process with the other recently added packs.
