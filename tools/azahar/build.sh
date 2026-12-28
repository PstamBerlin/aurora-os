#!/bin/sh
# Aurora OS's own build of the 3DS core. The source is Azahar (GPL-2.0-or-later) with the speed patches and the
# profile-guided optimisation of Peel 3DS by ievy3 (GPL-3.0-or-later, github.com/ievy3/Peel), taken from Peel's
# published source archive and built here by Peel's own core script. Only the OpenGL core, not Vulkan.
# Runs on an x86 Ubuntu 24.04 PC (GitHub's: .github/workflows/azahar.yml). build.sh <work folder>
set -eu
V=0.3.1
SHA=6b83470534dde6f6051a0ccc91bfc7e7a4c133508576fcc9fe898415301c28e5
mkdir -p "$1"
W=$(cd "$1" && pwd)
curl -fL -o "$W/src.tar.gz" "https://github.com/ievy3/Peel/releases/download/v$V/Peel-3DS-v$V-source.tar.gz"
echo "$SHA  $W/src.tar.gz" | sha256sum -c -
mkdir "$W/peel"
tar -xzf "$W/src.tar.gz" -C "$W/peel"
# (Peel's scripts call the folder test-device, the name it has in Peel's repository: docs/BUILD.md)
cp -a "$W/peel/standalone" "$W/peel/test-device"
bash "$W/peel/tools/setup-ubuntu.sh" cmake ninja-build
# the script builds the Vulkan core after the OpenGL one, in a last "( ... )" of its own: left out
sed -i '/^($/,$d' "$W/peel/standalone/state/build-core.sh"
# our own change, after the checks that Peel's patched source is as Peel published it: games get a buddy of Aurora
# Buddies where they ask for a Mii
P=$(cd "$(dirname "$0")" && pwd)/buddies.patch
sed -i "/^# Use the fixed c0211c build time/i patch --batch --fuzz=0 -p1 < '$P'" "$W/peel/standalone/state/build-core.sh"
grep -q buddies.patch "$W/peel/standalone/state/build-core.sh"
PEEL_PGO=1 bash "$W/peel/standalone/state/build-core.sh" "$W/peel" "$W/out"
cp "$W/out/azahar_libretro.so" "$W/azahar_libretro.so"
