#!/usr/bin/env bash
# Read-only audit. All saved settings and validation caches use the temporary
# folder, independently of any selection stored alongside the game.
mode=--index
if [[ "${1:-}" == --all ]]; then mode=--all; shift; fi
if [[ "$#" != 1 || ! -d "$1/editions/ps2" ]]; then
    echo "Usage: inspect.sh [--all] GAME_ROOT" >&2
    exit 2
fi
game="$(cd -- "$1" && pwd -P)"
set -euo pipefail
root="$(cd -- "$(dirname -- "$0")/../../../.." && pwd -P)"
cd -- "$root"
work="$(mktemp -d "${TMPDIR:-/tmp}/sierra-mods.XXXXXXXX")"
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/user"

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
if [[ "${SIERRA_COLD_INDEX:-0}" == 1 ]]; then host+=(-DSIERRA_COLD_INDEX); fi
if "$compiler" --version | grep -iq clang; then
    host+=(-fdelayed-template-parsing -fno-strict-return)
fi
"$compiler" "${flags[@]}" "${host[@]}" port/linux/platform/win32.cpp \
    port/switch2/tests/mods/inspect.cpp -o "$work/audit"
"$work/audit" "$game" "$(cd -- "$work/user" && pwd -P)" "$mode"
