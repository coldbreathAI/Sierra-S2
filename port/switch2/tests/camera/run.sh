#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -f -- "$work/camera" "$work/camera.o"; rmdir "$work"' EXIT
flags=(-I../../../../src/Game/Core -std=c++98 -Wall -Wextra -Werror -O2 -ffp-contract=off)
san=()
if [[ ${SANITIZE:-0} == 1 ]]; then
    san=(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
fi
"${CXX:-c++}" "${flags[@]}" "${san[@]}" test.cpp -o "$work/camera"
"$work/camera"
if [[ ${1:-} == --switch2 ]]; then
    "${DEVKITA64:-${DEVKITPRO:?}/devkitA64}/bin/aarch64-none-elf-g++" "${flags[@]}" \
        -mcpu=cortex-a78c+crypto -fno-exceptions -fno-rtti -c test.cpp -o "$work/camera.o"
    echo "Switch 2 camera module compilation passed"
fi

