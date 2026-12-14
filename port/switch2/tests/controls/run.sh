#!/usr/bin/env bash
# Build and run the Switch controls test on the host without game data or a console.
set -euo pipefail
cd "$(dirname "$0")/../../../.."
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
compiler="${CXX:-$(command -v clang++-21 || command -v clang++ || command -v g++)}"
flags=(-std=gnu++98 -fno-exceptions -fno-rtti -O1 -D_GNU_SOURCE -DPLATFORM_LINUX
       -DNOASM -D_REENTRANT -D__SWITCH__ -D__SWITCH2__ -I src/Game -I src
       -isystem src/RenderWare/include -isystem port/linux/include -funsigned-char
       -include port/linux/include/gtasa_linux_compat.h -include src/Game/precompiled.h
       -Wno-narrowing -Wno-format-security -fno-strict-aliasing -ffunction-sections -fdata-sections)
if "$compiler" --version | grep -iq clang; then
    flags+=(-fdelayed-template-parsing -fno-strict-return)
fi
if [[ "${SANITIZE:-}" == 1 ]]; then
    flags+=(-g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie)
fi
"$compiler" "${flags[@]}" -Wl,--gc-sections src/Game/Core/{ControllerConfig,Pad}.cpp \
  port/switch2/tests/controls/test.cpp -o "$tmp/check"
"$tmp/check"
