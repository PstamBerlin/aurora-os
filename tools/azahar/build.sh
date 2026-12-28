#!/bin/sh
# Aurora OS's 3DS core: Azahar (GPL-2.0-or-later, github.com/azahar-emu/azahar), its own published source and the
# patches beside this file, nothing else. Only OpenGL ES, no Vulkan, and none of Nintendo's keys: it reads games
# that are already decrypted, your own dumps and homebrew.
# Runs on an ARM Linux PC (GitHub's: .github/workflows/azahar.yml). build.sh <work folder>
set -eu
V=2127.1.1
SHA=ec69549178fe097c26f9a9146f57585ae0134e57f9f3d7ccb2309168d2d6659e
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1/src"
W=$(cd "$1" && pwd)
curl -fL -o "$W/src.tar.xz" "https://github.com/azahar-emu/azahar/releases/download/$V/azahar-unified-source-$V.tar.xz"
echo "$SHA  $W/src.tar.xz" | sha256sum -c -
tar -xJf "$W/src.tar.xz" -C "$W/src" --strip-components=1
for p in "$HERE"/*.patch; do patch --batch --fuzz=0 -d "$W/src" -p1 < "$p"; done
# shellcheck disable=SC2046    # one option a word
cmake -S "$W/src" -B "$W/build" -G Ninja $(grep -v '^#' "$HERE/options") \
    -DCMAKE_C_FLAGS=-mcpu=cortex-a55 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a55
cmake --build "$W/build" --target citra_libretro
strip -s -o "$W/azahar_libretro.so" "$(find "$W/build" -name azahar_libretro.so)"
ls -l "$W/azahar_libretro.so"
