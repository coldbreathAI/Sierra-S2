# Building Sierra S2

[Installation](../README.md) · [SD setup](../port/switch2/setup/README.md) · [Loader tests](../port/switch2/tests/mods/README.md)

These instructions build the native ARM64 homebrew application for Nintendo Switch 2. You can compile the application and run the synthetic tests without game files. To play, [prepare your SD card](../port/switch2/setup/README.md) with your own PC game data.

See [v0.4.1 test results and known limits](TESTING.md) for the distinction between desktop checks and Switch 2 gameplay.

## Prerequisites

- Linux or WSL with Git, Bash, CMake, Ninja and Python 3.9 or later.
- devkitA64, the Switch 2 build of libounce, `nacptool` and `elf2nro`. The tested toolchain used GCC 15.2.0. Your SDK directory must contain `libounce/cmake/Switch2.cmake`.
- Switch 2 platform libraries and compatible portlibs for SDL2, EGL/GLES, OpenAL Soft, Ogg, Vorbis, FFmpeg, dav1d, bzip2 and zlib. Some headers and libraries use the `portlibs/switch` fallback. See the [CMake target definitions](../port/linux/CMakeLists.txt) for the search paths.

Install the SDK and system libraries separately. Run the commands below from the repository root.

## Build the application

Set `DEVKITPRO` to your SDK directory and start with a fresh build directory.

```sh
export DEVKITPRO=/opt/devkitpro
JOBS=6 bash port/switch2/build.sh
```

The script verifies the OUN0 platform ID, segments, ELF symbols, NACP metadata and embedded JPEG. It writes the application to `build-sierra/switch/SierraSA/SierraSA.nro`.

To use this build with the [command-line setup tool](../port/switch2/setup/README.md), add `--nro build-sierra/switch/SierraSA/SierraSA.nro` to your setup command. If you change SDKs, versions or icons, pass a fresh absolute build path to the script, for example `bash port/switch2/build.sh "$PWD/build-sierra-new"`.

## Build the optional PS2 converter

[Sierra RW](../port/switch2/convert/README.md) runs on your computer. It requires GCC, G++, CMake and Ninja. Cross-compiling for Windows also requires the POSIX variant of MinGW-w64. Choose the command for the computer that will run setup.

```sh
bash port/switch2/convert/build.sh linux "$PWD/build-converter"
bash port/switch2/convert/build.sh windows "$PWD/build-converter"
```

Pass `--converter` followed by the path to `sierra-rw` or `sierra-rw.exe` when running setup. The game recognises converted IMG directory tables using the hashes in [SierraEditionIndex.h](../port/linux/platform/SierraEditionIndex.h) to speed up startup. The header contains metadata only. Sierra scans unrecognised tables on first use.

## Run the tests

These checks use synthetic data and a host C++ compiler on Linux. The controls suite also compiles the game's input code.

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

With the console toolchain configured, append `--switch2` to the camera and mods test commands to compile the corresponding modules for the target.

If you have a prepared PS2 HD installation, check every packed asset against the compiled index with the following command. Replace the sample path with your local game folder.

```sh
python3 -B port/switch2/tests/mods/index.py --check /path/to/switch/SierraSA
```

Desktop checks cover the menus, virtual controller, mod selection and the PC and PS2 HD loading paths. Camera feel and vehicle controls still need confirmation on physical Switch 2 hardware.

## Check the v0.4.1 download

Download the ZIP and its `.sha256` file from the [release page](https://github.com/coldbreathAI/Sierra-S2/releases/tag/v0.4.1). In the download directory on Linux or WSL, run the following command.

```sh
sha256sum -c Sierra-S2-0.4.1.zip.sha256
```

The SHA-256 digest for `switch/SierraSA/SierraSA.nro` inside the ZIP is `830b251f78e6013f4dc54a84fe6fba29a8588a181000071ac386d78bc1c91643`. Local builds with a different compiler, SDK or flags may differ.

## Source layout

| Area | Source |
|---|---|
| Button defaults and migration | [SierraPad.h](../src/Game/Core/SierraPad.h) |
| Camera response | [SierraCamera.h](../src/Game/Core/SierraCamera.h) |
| In-game help, controls and labels | [SierraMenu.inc](../src/Game/FrontEnd/SierraMenu.inc) |
| SD loader, profiles and packages | [SierraMods.cpp](../port/linux/platform/SierraMods.cpp) |
| PC preparation and optional conversion | [setup](../port/switch2/setup), [edition](../port/switch2/edition), [convert](../port/switch2/convert) |
