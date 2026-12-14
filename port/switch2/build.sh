#!/usr/bin/env bash
set -euo pipefail
: "${DEVKITPRO:?Set DEVKITPRO to the Switch 2 SDK directory}"
root=$(cd "$(dirname "$0")/../.." && pwd)
cd "$root"
build="${1:-$root/build-sierra}"
export DEVKITA64="${DEVKITA64:-$DEVKITPRO/devkitA64}"
export PATH="$DEVKITA64/bin:$DEVKITPRO/portlibs/switch2/bin:$DEVKITPRO/tools/bin:$PATH"
export PYTHONDONTWRITEBYTECODE=1
cmake -S port/linux -B "$build" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/libounce/cmake/Switch2.cmake" \
  -DGTASA_NRO_VERSION=0.4.1 -DGTASA_PORT_ARCH=aarch64 -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG" -DCMAKE_C_FLAGS_RELEASE="-O2 -DNDEBUG" \
  -DGTASA_PORT_USERTRACKS=drmp3 -DGTASA_PORT_MOVIES=ffmpeg \
  -DGTASA_PORT_RENDERER=gles2 -DGTASA_PORT_WINDOW=sdl2 \
  -DGTASA_PORT_VULKAN=off -DGTASA_PORT_AUDIO=openal -DCARLNX_BETA_BUILD=OFF
cmake --build "$build" --parallel "${JOBS:-6}" --target gta_sa_nro
python3 -B port/switch2/tests/check_nro.py "$build/gta_sa.nro" \
  --elf "$build/gta_sa.elf" --nacp "$build/gta_sa.nacp" --icon port/switch/icon.jpg \
  --title 'GTA San Andreas - Sierra S2' --author 'starina988' --version '0.4.1'
test -z "$(aarch64-none-elf-nm -u "$build/gta_sa.elf")"
mkdir -p "$build/switch/SierraSA"
cp "$build/gta_sa.nro" "$build/switch/SierraSA/SierraSA.nro"

