#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
if [[ "$#" != 2 ]]; then
    echo "usage: bash build.sh linux|windows OUTPUT_DIR" >&2
    exit 2
fi
target=$1
out=$2
case "$target" in
    linux)
        export CC=gcc CXX=g++
        extra=()
        ld=()
        exe=sierra-rw ;;
    windows)
        export CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix
        extra=(-DCMAKE_SYSTEM_NAME=Windows)
        ld=(-static -municode -Wl,--no-insert-timestamp)
        exe=sierra-rw.exe ;;
    *) echo "usage: bash build.sh linux|windows OUTPUT_DIR" >&2; exit 2 ;;
esac
mkdir -p -- "$out"
out=$(cd -- "$out" && pwd)
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
cd "$stage"
tar xzf "$here/sources.tar.gz"
cp "$here/sierra-rw.cpp" "$here/test.cpp" .
# Keep RW's assertions and ensure fixed-size fields do not contain stack padding.
opts="-O2 -ftrivial-auto-var-init=zero -ffile-prefix-map=$stage=."
cmake -S librw -B build -G Ninja -DLIBRW_TOOLS=OFF -DLIBRW_INSTALL=OFF \
    -DLIBRW_PLATFORM=NULL -DCMAKE_BUILD_TYPE=Debug \
    "-DCMAKE_CXX_FLAGS_DEBUG=$opts" "-DCMAKE_C_FLAGS_DEBUG=$opts" "${extra[@]}"
cmake --build build --parallel "${JOBS:-3}"
common=(-std=gnu++17 -DRW_NULL -Ilibrw -Ilibrwgta/src)
"$CXX" "${common[@]}" $opts -c librwgta/src/{gtaplg,rsps2,rsxbox}.cpp
libs=(gtaplg.o rsps2.o rsxbox.o build/src/librw.a)
"$CXX" "${common[@]}" $opts sierra-rw.cpp "${libs[@]}" "${ld[@]}" -s -o "$exe"
if [[ "$target" == linux ]]; then
    "$CXX" "${common[@]}" $opts test.cpp "${libs[@]}" -o test
    ulimit -c 0
    ./test
    python3 "$here/test_cli.py" "$stage/$exe" "$stage"
fi
install -m 755 "$exe" "$out/$exe"

