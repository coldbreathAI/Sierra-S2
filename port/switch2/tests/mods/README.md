# Testing the Sierra visual profiles and mod loader

Run these commands from the repository root on Linux. For player instructions, see the [mod guide](../../../../docs/MODS.md).

## Run the synthetic tests

The host suite generates temporary game data, exercises the game's file readers and CD streaming thread, then removes the temporary directory. It requires Bash and Clang or GCC.

```sh
bash port/switch2/tests/mods/run.sh
```

With devkitA64 and libounce available, set `DEVKITPRO` to your SDK directory and add `--switch2` to compile the production modules for AArch64 as well.

```sh
bash port/switch2/tests/mods/run.sh --switch2
```

## Inspect a prepared installation

Pass the game folder containing the PC data and `editions/ps2/`. The inspector uses a temporary user directory for settings and caches. It leaves the game and your saves untouched.

```sh
bash port/switch2/tests/mods/inspect.sh /path/to/switch/SierraSA
bash port/switch2/tests/mods/inspect.sh --all /path/to/switch/SierraSA
```

The first command checks the directory tables and lists rejected entries. With `--all`, the inspector requests each packed asset through `ReadAsset` and compares its bytes, including sector padding, with the corresponding entry in the converted archive. It checks virtual directory mappings and verifies that PLAYER retains the original entry count. Check model appearance and stability separately in the running game.

## Verify or regenerate the built-in index

To audit an installation against the existing [SierraEditionIndex.h](../../../linux/platform/SierraEditionIndex.h), run the read-only check.

```sh
python3 -B port/switch2/tests/mods/index.py --check /path/to/switch/SierraSA
```

If you are building a new index, finish all four IMG archives first. Run the generator, then verify the resulting header before compiling the game.

```sh
python3 -B port/switch2/tests/mods/index.py /path/to/switch/SierraSA
python3 -B port/switch2/tests/mods/index.py --check /path/to/switch/SierraSA
```

The generator builds a temporary reader with the built-in index disabled. Every record must pass a full read with no other replacement taking priority. The generator stops if the archives change during the audit. It updates only `port/linux/platform/SierraEditionIndex.h`. The verification step confirms that the reader selects the compiled index for all four archives.

For each archive the header stores the record count, size in sectors and SHA-256 digest of the VER2 directory records. It omits asset names and payloads. A matching directory lets Sierra skip the full startup scan. Changing an asset without changing its directory record can leave the initial counts unchanged. Sierra checks the format again at read time and falls back to the PC sectors if the asset fails.

Sierra scans unrecognised tables on startup. If an archive is at least 8 MiB and has a timestamp, Sierra can cache a rebuildable index in `user/Sierra-<archive>.idx`. It stores identifiers and validation results. Paths and offsets always come from the current tables. The first launch after replacing assets can take longer.

## Paths and precedence

Profile 2 mounts the converted edition at startup. Restart the game to change the mounted edition or apply a new pack selection. An empty `mods/DISABLE` file bypasses both mods and PS2 HD while retaining saved preferences.

| Path under `editions/ps2/` | Accepted content |
|---|---|
| `models/gta3.img`, `models/gta_int.img`, `models/cutscene.img` | PC-compatible TXD and DFF replacements matching existing entry names |
| `models/player.img` | TXD files within the memory limit and clothing DFFs with three clumps and the original PC sector count |
| `models/gta3/`, `models/gta_int/`, `models/cutscene/`, `models/player/` | Loose files subject to the same checks as their corresponding archive |
| `models/` and its subdirectories | External TXD dictionaries matching an existing path |
| `data/timecyc.dat` | A table with 23 weather types and eight samples per type |

The loader checks enabled user mods first, then loose edition files, packed edition files and finally PC originals. ASCII names are case-insensitive. Targets shared by loose and packed replacements count once. Counts include compatible installed assets even when a different profile is active. The loader flags a partial edition if it rejects a file or if textures, models or lighting are missing.

## Archive and file requirements

- **IMG** — Each partial VER2 archive uses 2,048-byte sectors. Records require a unique, null-terminated name of up to 23 bytes, a size in sectors and a zero `realSize`. Records must occupy non-overlapping sectors and match existing entries in the corresponding PC archive. Limits are 65,536 entries per archive and 16 MiB per asset. The loose edition scan allows 32,768 entries, including directories. The loader excludes `anim/cuts.img`.
- **TXD** — The reader accepts PC D3D9 rasters in BGRA, BGRX, DXT1, DXT3 or DXT5 and a subset of uncompressed D3D8 rasters. It validates every texture level.
- **GTA3, GTA_INT and CUTSCENE models** — A DFF must contain one PC clump with generic geometry. A UV dictionary may precede the clump. The loader checks each light's frame reference, properties and extensions. Cameras are unsupported.
- **PLAYER models** — Require three consecutive generic clumps and only zero bytes as trailing padding. Clothing replacements retain the original DFF's address and sector count. The reader rejects addresses shared by multiple entries.

The game rejects native PS2 formats. Run the [converter](../../convert/README.md) on your computer before testing the installation.
