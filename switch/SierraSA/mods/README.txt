SIERRA S2   /   MODS AND TEXTURES

A mod is a community pack that changes content such as textures, models
or weather. The four built-in fixes are under Sierra > Game fixes.

1. Close the game and unzip a classic PC mod on your computer.
2. Create one folder per mod inside switch/SierraSA/mods on the SD card.
3. Put the mod's models or data folder inside. Examples

   switch/SierraSA/mods/01 Sky/data/timecyc.dat
   switch/SierraSA/mods/02 Paint/models/generic/vehicle.txd
   switch/SierraSA/mods/03 Infernus/models/gta3/infernus.txd
   switch/SierraSA/mods/03 Infernus/models/gta3/infernus.dff

   If you have just infernus.txd, create models/gta3 inside your mod.
   Keep the replacement's original filename. Avoid models/models.
4. Open Sierra > Mods and textures. New packs start disabled. Press A
   to enable one, quit completely and relaunch. Check that the pack
   is active. Switch pages with left and right when there are over five.
5. Press A again and restart to disable a pack. Disable all keeps the
   files on disk. Back up your user folder before experimenting.

PC-compatible TXD and DFF files can replace existing entries in gta3,
gta_int, cutscene and player, up to 16 MiB each. PLAYER clothing models
need all three body clumps and the original sector count. Text data can
replace existing DAT, CFG, IDE, IPL and ZON files up to 4 MiB each. Game
manifests are excluded. The timecyc.dat table needs all 184 rows.
The loader skips whole IMG files, archives, raw PNG/DDS, CLEO, ASI and DLL.
A pack can appear even if only some files are compatible.

There are limits of 256 packs and 32,768 scanned entries. Memory also
matters. Enabled mods override visual profiles. The last active pack
alphabetically wins on conflicts. Use numbered prefixes to set order.

To recover, close the game and create an empty file named DISABLE with
no extension in this folder. This also pauses PS2 HD. Move the faulty
pack off the card and remove DISABLE with the game closed, then restart.
