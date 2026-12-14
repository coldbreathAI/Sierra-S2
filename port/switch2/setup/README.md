# Prepare an SD card for Sierra S2

Use the [v0.4.1 public beta ZIP](https://github.com/coldbreathAI/Sierra-S2/releases/tag/v0.4.1) and your own clean installation of **San Andreas for PC, classic version 1.0**. Keep both the English and Spanish text files. Setup runs offline and requires Python 3.9 or later.

| Installation | Free space on your computer | Free space on the SD card |
| --- | ---: | ---: |
| PC | 6 GB | 6 GB |
| PC with PS2 HD | 16 GB during conversion | 8 GB |

Start with the PC files alone to check that the game launches before adding community packs. PS2 HD is an experimental beta and community mods are in alpha. See the [test results and limitations](../../../docs/TESTING.md).

## Windows

1. Extract the entire release ZIP. Open **Setup.cmd** in the top folder.
2. Select your installed PC game folder. It should contain `data`, `models`, `audio` and `text`. Setup skips the Windows executable.
3. Choose **No** to use the PC files alone. To add PS2 HD, choose **Yes** and select your European PAL disc image (`SLES_525.41` v2.01). Both options require the PC files.
4. Choose a location on your computer outside the game folder. Setup creates a new `Ready-for-SD` folder there. If that folder already exists, choose another location.
5. Wait for **Ready**. Copy the **`switch`** folder inside `Ready-for-SD` to the root of your SD card. The program should now be at `switch/SierraSA/SierraSA.nro`. Keep your ISO on your computer.
6. Launch **GTA San Andreas - Sierra S2** from your Switch 2 homebrew launcher. To use the optional disc visuals, choose **Sierra → Visual style → PS2 HD**, close the game completely and launch it again.

## Updates

Back up `switch/SierraSA/user/` before updating. For a program update, replace only `switch/SierraSA/SierraSA.nro` with the one from the release ZIP. Keep your saved games, settings, mods and game data in place.

To add PS2 HD to an existing PC setup, follow steps 1–4 above. When setup finishes, copy `Ready-for-SD/switch/SierraSA/editions/ps2` to `switch/SierraSA/editions/ps2` on your SD card.

## Terminal

Run these commands from the root of the extracted release. Windows users can substitute `py -3` for `python3`. If you omit the arguments, the script prompts for paths.

### PC

```sh
python3 -B port/switch2/setup/prepare.py --pc "/path/to/GTA San Andreas" --out "Ready-for-SD"
```

### PC with PS2 HD

```sh
python3 -B port/switch2/setup/prepare.py --pc "/path/to/GTA San Andreas" --ps2 "/path/to/disc.iso" --out "Ready-for-SD"
```

Each command creates a new output folder. Copy the resulting `switch` folder to the root of your SD card.

The release includes Sierra RW for the PS2 HD conversion. On Linux, run `chmod +x port/switch2/convert/sierra-rw` if extraction dropped the executable flag. For a local build, use `--nro build-sierra/switch/SierraSA/SierraSA.nro` and pass the converter path with `--converter` if needed.

## File checks

`pc.sha256` and `ps2-input.sha256` list filenames and SHA-256 hashes. Setup checks 407 reference PC files, five of them optional, and eight disc resources if you choose PS2 HD. It skips unrelated files. If verification fails, check your game edition and restore the named file from your clean installation. Install mods separately in `switch/SierraSA/mods/`.

Keep the generated folder private. It contains files from your copy of the game.

Run the setup tests without game files using the following command.

```sh
python3 -B port/switch2/setup/test_prepare.py
```
