# Building Sierra S2

[Instalación](../README.md) · [Installation](EN.md) · [Setup tool](../port/switch2/setup/README.md)

## Target and dependencies

The release target is ARM64 Switch 2 homebrew. Use Linux or WSL with Git, CMake, Ninja, Python 3.9+, devkitA64, the Switch 2 build of libounce, nacptool and elf2nro. The tested toolchain used GCC 15.2.0. Export DEVKITPRO pointing to an SDK installation containing `libounce/cmake/Switch2.cmake`.

The CMake configuration expects the Switch 2 platform libraries and compatible portlibs for SDL2, EGL/GLES, OpenAL Soft, Ogg, Vorbis, FFmpeg, dav1d, bzip2 and zlib. Some headers and libraries use the `portlibs/switch` fallback. See [the target definitions](../port/linux/CMakeLists.txt) for exact discovery rules. The SDK and system libraries are separate requirements.

From the repository root, using a fresh build directory

```sh
export DEVKITPRO=/opt/devkitpro
JOBS=6 bash port/switch2/compilar.sh
```

The build produces `build-sierra/switch/SierraSA/SierraSA.nro`. The build script checks the OUN0 platform ID, segments, ELF symbols, NACP and embedded JPEG. It requires no retail data. If you change SDK, version or icon, choose a new output directory by passing its absolute path to the script.

To prepare your card from this build, follow the [setup instructions](../port/switch2/setup/README.md) and add `--nro build-sierra/switch/SierraSA/SierraSA.nro` to the command.

## Optional PS2 conversion

To rebuild the standalone converter, use a modern GCC and G++ with CMake and Ninja. Windows cross-compilation uses MinGW-w64 POSIX. Source dependencies and attribution are in [convert](../port/switch2/convert/README.md).

```sh
bash port/switch2/convert/build.sh linux "$PWD/build-converter"
bash port/switch2/convert/build.sh windows "$PWD/build-converter"
```

Pass `--converter` with the resulting executable to the preparer. Conversion runs locally on the computer. The game uses the directory fingerprints in `port/linux/platform/SierraEditionIndex.h` to speed up startup. Those hashes contain no textures, meshes or lighting data. The fallback scans unrecognized directories. See [loader tests](../port/switch2/tests/mods/README.md).

## Verification

Run the following on Linux. These tests use synthetic fixtures and a host C++ compiler. The controls test also compiles actual game input code.

```sh
python3 -B port/switch2/setup/test_prepare.py
python3 -B port/switch2/tests/check_options.py
python3 -B port/switch2/tests/lighting/run.py
bash port/switch2/tests/camera/run.sh
bash port/switch2/tests/controls/run.sh
bash port/switch2/tests/mods/run.sh
c++ -std=c++98 -O2 port/switch2/tests/save_recovery.cpp -o /tmp/sierra-save-test
/tmp/sierra-save-test
```

With the console toolchain configured, append `--switch2` to the camera and mods test commands for module compilation checks. On a private prepared installation you can run `python3 port/switch2/tests/mods/index.py --check /path/to/switch/SierraSA` for a full read audit.

The 0.4.0 build was cross-compiled for Switch 2. Desktop checks covered the menu, virtual controller, mod selection and the PC/PS2 HD loading paths. Final camera feel and vehicle control on physical Switch 2 hardware remain to be tested.

## Source layout

| Area | Source |
|---|---|
| Button defaults and migration | [SierraPad.h](../src/Game/Core/SierraPad.h) |
| Camera response | [SierraCamera.h](../src/Game/Core/SierraCamera.h) |
| In-game help, controls and labels | [SierraMenu.inc](../src/Game/FrontEnd/SierraMenu.inc) |
| SD loader, profiles and packages | [SierraMods.cpp](../port/linux/platform/SierraMods.cpp) |
| PC preparation and optional conversion | [setup](../port/switch2/setup), [edition](../port/switch2/edition), [convert](../port/switch2/convert) |
