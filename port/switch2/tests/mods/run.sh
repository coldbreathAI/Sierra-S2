#!/usr/bin/env bash
# Synthetic host test. Optional --switch2 also compiles the three production
# modules for AArch64. No game installation, SDL or network is required.
set -euo pipefail
root="$(cd -- "$(dirname -- "$0")/../../../.." && pwd -P)"
cd -- "$root"
work="$(mktemp -d "${TMPDIR:-/tmp}/sierra-mods.XXXXXXXX")"
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/game"

compiler="${CXX:-}"
if [[ -z "$compiler" ]]; then
    compiler="$(command -v clang++-21 || command -v clang++ || command -v g++)"
fi
# Parse the STL before the game compatibility header renames rand.
flags=(-include algorithm -std=gnu++98 -fno-exceptions -fno-rtti -O2 -D_GNU_SOURCE -DPLATFORM_LINUX
       -DNOASM -D_REENTRANT -I src/Game -I src -I src/RenderWare -I src/RenderWare/include
       -I port/linux/include -I port/linux/platform -include port/linux/include/gtasa_linux_compat.h
       -Wno-narrowing -fsigned-char -fno-strict-aliasing -ffunction-sections -fdata-sections)
host=(-pthread -Wl,--gc-sections)
if "$compiler" --version | grep -iq clang; then
    host+=(-fdelayed-template-parsing -fno-strict-return)
fi
sources=(port/linux/platform/{win32,SierraMods,cdstream_linux}.cpp)
"$compiler" "${flags[@]}" "${host[@]}" "${sources[@]}" port/switch2/tests/mods/test.cpp -o "$work/check"
(cd -- "$work/game" && "$work/check")

if [[ "${1:-}" == --switch2 ]]; then
    dk="${DEVKITPRO:?Set DEVKITPRO to the local Switch 2 toolchain}"
    arm="${DEVKITA64:-$dk/devkitA64}/bin/aarch64-none-elf-g++"
    target=(-mcpu=cortex-a78c+crypto -mtp=soft -ftls-model=local-exec -D__SWITCH__
            -D__SWITCH2__ -fPIE -Wno-template-body -isystem "$dk/libounce/include"
            -isystem "$dk/portlibs/switch/include" -isystem "$dk/portlibs/switch2/include")
    for source in "${sources[@]}"; do
        "$arm" "${flags[@]}" "${target[@]}" -c "$source" -o "$work/$(basename "$source").o"
    done
    echo "Switch 2 module compilation passed"
fi
