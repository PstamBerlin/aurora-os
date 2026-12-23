#!/bin/sh
# Aurora OS's own build of Azahar's 3DS core (GPL-2.0-or-later), from Azahar's release source, tuned for the RG DS
# Plus's four Cortex-A55 cores. Runs on an arm64 Linux PC (GitHub's: .github/workflows/azahar.yml).
# build.sh <work folder>: leaves azahar_libretro.so in it
set -eu
V=2127.1.1
SHA=ec69549178fe097c26f9a9146f57585ae0134e57f9f3d7ccb2309168d2d6659e
W=$1
mkdir -p "$W/src"
cd "$W"
[ -f src.tar.xz ] || curl -fL -o src.tar.xz "https://github.com/azahar-emu/azahar/releases/download/$V/azahar-unified-source-$V.tar.xz"
echo "$SHA  src.tar.xz" | sha256sum -c -
tar -xJf src.tar.xz -C src --strip-components=1
# -Bsymbolic-functions: the core's calls to itself go straight there, not through the linker's table (measured on an
# RK3568 by github.com/cloudwithax/azahar, release rk3568-opt-v24: about 7 % faster)
FLAGS="-mcpu=cortex-a55 -DUSING_GLES"
cmake -S src -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_LIBRETRO=ON -DENABLE_OPENGL=ON \
    -DENABLE_LTO=ON -DENABLE_TESTS=OFF -DCITRA_WARNINGS_AS_ERRORS=OFF -DCITRA_USE_PRECOMPILED_HEADERS=OFF \
    -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_CXX_FLAGS="$FLAGS" -DCMAKE_SHARED_LINKER_FLAGS="-Wl,-Bsymbolic-functions"
cmake --build build --target citra_libretro -j "$(nproc)"
cp "$(find build -name azahar_libretro.so | head -n 1)" azahar_libretro.so
strip -s azahar_libretro.so
