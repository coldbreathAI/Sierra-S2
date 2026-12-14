# Sierra RW

**PS2 HD is an experimental beta.** Sierra S2 v0.4.1 supports automatic setup from a European PAL disc image (`SLES_525.41`, version 2.01). The converter tests below check individual files. See the [in-game test coverage](../../../docs/TESTING.md) for the limits of the converted edition.

Sierra RW converts individual RenderWare assets from the PS2 edition of San Andreas into PC-compatible files. It runs locally on your computer. For a full PS2 HD installation, use the [SD setup tool](../setup/README.md), which handles the disc image and runs this converter for you.

## Convert a single asset

Pass one input file and an unused output path with the same extension. The destination directory must already exist.

```sh
./sierra-rw input.txd output.txd
./sierra-rw input.dff output.dff
```

In PowerShell, use `.\sierra-rw.exe` with the same arguments. A zero exit code indicates success. A warning about repaired UV coordinates can accompany a successful conversion. Importers must check the exit code before accepting an output file.

Use trusted local files and run each conversion in a separate process. Third-party libraries use assertions and may abort on corrupt input. Discard rejected outputs and keep your originals. For an IMG archive, an ISO or a directory of assets, use an importer that feeds one file at a time to Sierra RW.

## Supported formats

### TXD texture dictionaries

The converter accepts dictionaries with a PS2 or unspecified device ID. Each texture needs the PS2 native signature and version 2 GIF transfers. Supported formats include 4-bit and 8-bit indexed textures and 32-bit RGBA.

Sierra RW reads the palette, reconstructs the PS2 pixel layout and converts alpha values. Output uses device 2, platform 9 and A8R8G8B8 pixels. The converter keeps names, masks and filters. It rebuilds the required mip levels from the base image using alpha-weighted colours. The result can be larger than the input.

### DFF models

Sierra RW converts native PS2 geometry to platform-independent geometry. It supports a leading UV dictionary and multiple clumps. It translates building and vehicle rendering IDs, maps skin and MatFX pipelines and preserves generic clumps that pass validation.

Checks cover chunk boundaries, mesh and material references, vertex positions and triangle indices. During conversion, the tool replaces non-finite UV coordinates in unpacked geometry with the texture origin.

### Limits

An IMG entry can include trailing sector padding. Before opening the output path, Sierra RW reads the converted asset back in memory using the D3D9 platform. Each asset and each RenderWare memory block has a 256 MiB limit. Some PS2 effects may render differently. Testing the result in the game still requires a separate run.

## Build and test

The tested Linux environment was Ubuntu 24.04 x86-64 with Bash, GCC and G++ 13, CMake, Ninja, GNU tar, gzip and Python 3. Building the Windows executable also requires the x86-64 POSIX variants of MinGW-w64 GCC and G++ 13. Once installed, the build runs offline. Run these commands from this directory.

```sh
bash build.sh linux ./out
bash build.sh windows ./out
```

Each build uses a temporary directory and replaces the corresponding executable in the output directory. Set `JOBS` to change the number of parallel build jobs.

The Linux build automatically runs [test.cpp](test.cpp) and [test_cli.py](test_cli.py). The tests generate a coloured triangle mesh with UV coordinates and 4-bit, 8-bit and 32-bit texture patterns. They check BGRA pixels, transparency, mipmaps, vertex data, invalid coordinates, multiple clumps, unsupported platforms, truncated input and protection of existing output files.

## Reference conversion results

Two Linux passes over the European disc sample processed 19,191 source assets each. All 19,189 accepted outputs matched byte for byte between passes. These are individual converter results before the game's additional compatibility checks.

| Input | Result |
|---|---|
| TXD | All 4,016 passed, including 38 external dictionaries. |
| DFF | 15,173 of 15,175 passed. The generic `player.img` entries `mohican.dff` and `shirt.dff` had inconsistent clump boundaries. Importers can keep the original PC models for these entries. |
| UV repairs | The converter repaired seven UV pairs across `cscamera.dff`, `gb_foodwrap01.dff` and `gb_foodwrap04.dff`. |
| Cross-platform check | Seven representative samples produced identical files on Windows x64 and Linux x86-64. |

## Sources and licences

Sierra RW and its tests use GPL-3.0-or-later. See [COPYING](COPYING). Keep the source code and notices with the converter when redistributing it.

[sources.tar.gz](sources.tar.gz) contains the required portions of two repositories by aap, including their original notices and licence declarations.

- [librw](https://github.com/aap/librw/tree/18532c2e13efbc1aa43f0b00b4459831f9414de0) uses the MIT licence, copyright 2014 aap. See [LICENSE-librw](LICENSE-librw) and individual component headers, including LodePNG.
- [librwgta](https://github.com/aap/librwgta/tree/eb06ee545af46298696532b6f394cf83ac1337c3) provides aap's plug-ins under the GPL option described in `librwgta/README.md`. The converter compiles `gtaplg`, `rsps2` and `rsxbox` to resolve registered plug-ins.
