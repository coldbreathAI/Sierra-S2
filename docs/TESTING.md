# Sierra S2 v0.4.1 · Test results and known limits

[Download the public beta](https://github.com/coldbreathAI/Sierra-S2/releases/tag/v0.4.1) · [Install](../README.md#install-on-windows) · [Mod guide](MODS.md) · [Build and test](BUILD.md)

**Start with the PC files and no mods.** Back up `switch/SierraSA/user/` before updating. Keep an existing save in a separate slot until you have saved, quit and reloaded successfully.

The public build is a **beta**. An earlier build ran on a physical Switch 2. For v0.4.1, we rebuilt the Switch 2 executable, checked the download and ran gameplay tests in a desktop build of the engine. A full playthrough, sustained performance and long sessions on Switch 2 remain unverified.

## What has been tested

| Area | Evidence | What still needs testing |
|---|---|---|
| Setup · Beta | Windows and Linux setup tests. The installer verified 407 PC files and completed the optional PS2 HD conversion on Linux. | Other installations can differ from the reference files. Only the documented disc revision is supported for PS2 HD. |
| Display and performance · Beta | The Switch 2 build requests 1920 × 1080. | Handheld and docked performance, frame pacing, audio and long sessions. |
| Controls and free camera · Beta | Automated tests cover the original default layout, custom bindings, dead zones, diagonals and inversion. A virtual controller was also used in a running desktop game. | Physical controllers, small stick movements and fast turns while driving on Switch 2. |
| English and Spanish · Beta | On desktop, switching in both directions and restarting preserved the selected text language. Voices stay in English. | Some missing Spanish mission lines can fall back to English. Full story coverage is unverified. |
| Saves and settings · Beta | File recovery and settings tests passed on a computer. A desktop save loaded across the PC and PS2 HD profiles. | Saving to a real SD card, closing the application and reloading after extended play. Keep backups. |
| Game fixes · Beta | Four independent settings control mission title timing, mission result timing, help messages and the map cursor. All four default to on. | The menu exposes a subset of SilentPatch fixes. Individual mission events and map behaviour still need console checks. |
| Visual styles · Beta | The PC, Sierra and PS2 styles use the PC engine. Switching into or out of a converted PS2 HD installation may require a restart. | Compare colour, shadows, fog and reflections in different areas and weather conditions. |
| PS2 HD · Experimental beta | A conversion of the supported PAL disc produced 15,005 models and 184 lighting samples. The reader verified 18,892 packed entries against the generated index. | The check verifies file reads. Materials, transparency and lighting can still look different in-game. The converter skipped 74 empty texture dictionaries. The loader uses the original PC files for missing assets. |
| Community mods · Alpha | On desktop, a local DFF/TXD pack changed the Infernus into a taxi and a separate `timecyc.dat` pack changed the sky. | These samples have yet to run on Switch 2. Large packs, file conflicts and third-party mods may cause missing changes or crashes. |

## Build checks

A clean rebuild of the v0.4.1 tag with the [documented toolchain](BUILD.md) produced the same NRO as the public ZIP. The build still reports warnings in inherited code, including legacy string types, keyboard code conversions and integer-to-pointer casts. See [the build guide](BUILD.md#run-the-tests) for the automated checks.

## If you want to test on Switch 2

1. Start without community packs. Note the controller, display mode and visual style.
2. Drive through a busy area and try small camera adjustments. Check the map near its edges and watch the mission title and result screens.
3. Save in a spare slot. Close the game completely, reopen it and load that slot.
4. If you have PS2 HD, switch profiles and restart when prompted. Compare the same location and time of day.
5. For a mod, try one pack at a time. Compare the same car or location before and after a full restart. **On** means the pack was enabled at startup. Sierra does not report every skipped or overridden file.

[Report a problem](https://github.com/coldbreathAI/Sierra-S2/issues/new?template=bug-report.md) with the shortest steps that reproduce it. Please leave game files, disc images, saves and personal information out of public reports.
