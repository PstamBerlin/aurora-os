#!/bin/sh
# Chalkboard mini as it goes on the card: "Chalkboard mini.sh" and the folder ChalkboardMini beside it, for
# roms/ports. The system has no WebKit, so the folder brings it: the program, every library it and WebKit's own
# programs load (all but the C library, which the system has, newer than Debian's), WebKit's helper programs, the
# module that does TLS, the keyboard tables and a font. The card can't hold links, so each library is a file under
# the name it is asked for by.
#   sh browser/package.sh <chalkboard-mini> <folder>
set -e
BIN=$1
TO=$2/ChalkboardMini
ARCH=$(dpkg-architecture -qDEB_HOST_MULTIARCH 2>/dev/null || echo aarch64-linux-gnu)
L=/usr/lib/$ARCH
rm -rf "$2"
mkdir -p "$TO/lib" "$TO/wpe-exec" "$TO/injected-bundle" "$TO/gio" "$TO/fonts"
cp "$BIN" "$TO/chalkboard-mini"
cp "$L"/wpe-webkit-2.0/WPE*Process "$TO/wpe-exec/"
cp "$L"/wpe-webkit-2.0/injected-bundle/*.so "$TO/injected-bundle/"
cp "$L"/gio/modules/libgiognutls.so "$TO/gio/"
cp -r /usr/share/X11/xkb "$TO/xkb"
cp /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf /usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf /usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf \
    /usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf "$TO/fonts/"
cat > "$TO/fonts.conf" << 'XML'
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "fonts.dtd">
<fontconfig>
  <dir prefix="relative">fonts</dir>
  <cachedir>/run/banana/chalkboard-mini/fontcache</cachedir>
  <alias><family>sans-serif</family><prefer><family>DejaVu Sans</family></prefer></alias>
  <alias><family>serif</family><prefer><family>DejaVu Serif</family></prefer></alias>
  <alias><family>monospace</family><prefer><family>DejaVu Sans Mono</family></prefer></alias>
</fontconfig>
XML
# every library these load, by the name it is asked for; the C library's own parts stay the system's
for f in "$TO/chalkboard-mini" "$TO"/wpe-exec/* "$TO"/injected-bundle/*.so "$TO"/gio/*.so "$L/libWPEBackend-fdo-1.0.so.1"; do
    ldd "$f" 2>/dev/null | awk '$2 == "=>" && $3 ~ /^\// { print $1, $3 }'
done | sort -u | while read -r name path; do
    case $name in
    libc.so.*|libm.so.*|libdl.so.*|libpthread.so.*|librt.so.*|libresolv.so.*|libutil.so.*|ld-linux*) continue ;;
    esac
    cp -L "$path" "$TO/lib/$name"
done
cp -L "$L/libWPEBackend-fdo-1.0.so.1" "$TO/lib/"
cp LICENSE "$TO/LICENSE.txt" 2>/dev/null || true
cat > "$TO/ABOUT.txt" << 'TXT'
Chalkboard mini: Aurora OS's own browser, by Peter Stam.
The part that understands web pages is WebKit (WPE WebKit, LGPL 2.1 and BSD), with the libraries it needs, as they
are in Debian 13: their sources are Debian's packages (https://sources.debian.org). The font is DejaVu.
TXT
cat > "$2/Chalkboard mini.sh" << 'SH'
#!/bin/sh
# Chalkboard mini, started from Apps (a port). Everything it needs is in the folder beside this.
D="$(cd "$(dirname "$0")" && pwd)/ChalkboardMini"
R=/run/banana/chalkboard-mini
mkdir -p "$R" /data/banana/chalkboard-mini /data/banana/logs 2>/dev/null
export LD_LIBRARY_PATH="$D/lib" WEBKIT_EXEC_PATH="$D/wpe-exec" WEBKIT_INJECTED_BUNDLE_PATH="$D/injected-bundle"
export GIO_MODULE_DIR="$D/gio" GIO_USE_VFS=local GSETTINGS_BACKEND=memory XKB_CONFIG_ROOT="$D/xkb"
export FONTCONFIG_FILE="$D/fonts.conf" XDG_RUNTIME_DIR="$R"
# (the system runs everything as root, without the user namespaces WebKit's sandbox is made of)
export WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1
export CHALKBOARD_DATA="${CHALKBOARD_DATA:-/data/banana/chalkboard-mini}" CHALKBOARD_CACHE="${CHALKBOARD_CACHE:-$R}"
exec "$D/chalkboard-mini" "$@" 2> "${CHALKBOARD_LOG:-/data/banana/logs/chalkboard-mini.log}"
SH
chmod +x "$2/Chalkboard mini.sh" "$TO/chalkboard-mini" "$TO"/wpe-exec/*
du -sh "$TO"
