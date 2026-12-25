#!/bin/sh
# Chalkboard mini as it goes on the card: "Chalkboard mini.sh" and the folder ChalkboardMini beside it, for
# roms/ports. The system has no WebKit, so the folder brings it: the program, every library it and WebKit's own
# programs load (all but the C library, which the system has, newer than Debian's), WebKit's helper programs (and where it looks for them changed, see below), the
# module that does TLS, the keyboard tables and a font. The card can't hold links, so each library is a file under
# the name it is asked for by.
#   sh browser/package.sh <chalkboard-mini> <folder>
set -e
BIN=$1
TO=$2/ChalkboardMini
ARCH=$(dpkg-architecture -qDEB_HOST_MULTIARCH 2>/dev/null || echo aarch64-linux-gnu)
L=/usr/lib/$ARCH
rm -rf "$2"
mkdir -p "$TO/lib" "$TO/wpe-webkit/injected-bundle" "$TO/gio" "$TO/fonts"
cp "$BIN" "$TO/chalkboard-mini"
cp "$L"/wpe-webkit-2.0/WPE*Process "$TO/wpe-webkit/"
cp "$L"/wpe-webkit-2.0/injected-bundle/*.so "$TO/wpe-webkit/injected-bundle/"
cp "$L"/gio/modules/libgiognutls.so "$TO/gio/"
cp -r /usr/share/X11/xkb "$TO/xkb"
# what kind of file a file is (a page opened from the card is a page, not a download)
mkdir -p "$TO/share/mime"
for f in mime.cache globs2 magic; do cp "/usr/share/mime/$f" "$TO/share/mime/"; done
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
# WebKit draws through EGL, whose libraries are opened by name while it runs, so ldd doesn't list them: the way in
# (libEGL, libGLESv2), Mesa behind it, and the note that names Mesa
GL="$L/libEGL.so.1 $L/libGLESv2.so.2 $L/libEGL_mesa.so.0"
for f in $GL "$L"/libgallium-*.so; do [ -e "$f" ] && cp -L "$f" "$TO/lib/${f##*/}"; done
printf '{ "file_format_version": "1.0.0", "ICD": { "library_path": "libEGL_mesa.so.0" } }\n' > "$TO/egl.json"
# every library these load, by the name it is asked for; the C library's own parts stay the system's
for f in "$TO/chalkboard-mini" "$TO"/wpe-webkit/WPE*Process "$TO"/wpe-webkit/injected-bundle/*.so "$TO"/gio/*.so "$L/libWPEBackend-fdo-1.0.so.1" $GL "$L"/libgallium-*.so; do
    ldd "$f" 2>/dev/null | awk '$2 == "=>" && $3 ~ /^\// { print $1, $3 }'
done | sort -u | while read -r name path; do
    case $name in
    libc.so.*|libm.so.*|libmvec.so.*|libdl.so.*|libpthread.so.*|librt.so.*|libresolv.so.*|libutil.so.*|ld-linux*) continue ;;
    esac
    cp -L "$path" "$TO/lib/$name"
done
cp -L "$L/libWPEBackend-fdo-1.0.so.1" "$TO/lib/"
# WebKit starts its helper programs from the folder it was built for, /usr/lib/<arch>/wpe-webkit-2.0, and Debian's
# build takes no other. The handheld's root can't be written, so in this copy of the library that folder's name is
# changed for one of the same length under /run, where the launcher puts a link to the folder on the card.
WAS="/usr/lib/$ARCH/wpe-webkit-2.0"
NOW="/run/banana/chalkboard-mini/wpe-webkit-20"
[ ${#WAS} = ${#NOW} ] || { echo "package.sh: $WAS and $NOW aren't the same length (another kind of chip?)"; exit 1; }
n=$(grep -c -a "$WAS" "$TO/lib/libWPEWebKit-2.0.so.1" || true)
[ "$n" -ge 1 ] || { echo "package.sh: WebKit's library doesn't name $WAS"; exit 1; }
LC_ALL=C sed -i "s|$WAS|$NOW|g" "$TO/lib/libWPEWebKit-2.0.so.1"
! grep -q -a "$WAS" "$TO/lib/libWPEWebKit-2.0.so.1" || { echo "package.sh: $WAS is still named"; exit 1; }
cp LICENSE "$TO/LICENSE.txt" 2>/dev/null || true
cat > "$TO/ABOUT.txt" << 'TXT'
Chalkboard mini: Aurora OS's own browser, by Peter Stam.
The part that understands web pages is WebKit (WPE WebKit, LGPL 2.1 and BSD), with the libraries it needs, as they
are in Debian 13: their sources are Debian's packages (https://sources.debian.org). One thing is changed in
WebKit's library: the folder it starts its helper programs from is /run/banana/chalkboard-mini/wpe-webkit-20
(browser/package.sh in Aurora OS's source does it). The font is DejaVu.
TXT
cat > "$2/Chalkboard mini.sh" << 'SH'
#!/bin/sh
# Chalkboard mini, started from Apps (a port). Everything it needs is in the folder beside this.
D="$(cd "$(dirname "$0")" && pwd)/ChalkboardMini"
R=/run/banana/chalkboard-mini
mkdir -p "$R" /data/banana/chalkboard-mini /data/banana/logs 2>/dev/null
# (where this WebKit looks for its helper programs: package.sh)
ln -sfn "$D/wpe-webkit" "$R/wpe-webkit-20"
# (drawn by the processor: the pages come to us in plain memory, which Mesa only does without the graphics chip)
export __EGL_VENDOR_LIBRARY_FILENAMES="$D/egl.json" LIBGL_ALWAYS_SOFTWARE=1
export LD_LIBRARY_PATH="$D/lib"
export GIO_MODULE_DIR="$D/gio" GIO_USE_VFS=local GSETTINGS_BACKEND=memory XKB_CONFIG_ROOT="$D/xkb"
export FONTCONFIG_FILE="$D/fonts.conf" XDG_RUNTIME_DIR="$R" XDG_DATA_DIRS="$D/share:/usr/share"
# (the system runs everything as root, without the user namespaces WebKit's sandbox is made of)
export WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1
export CHALKBOARD_DATA="${CHALKBOARD_DATA:-/data/banana/chalkboard-mini}" CHALKBOARD_CACHE="${CHALKBOARD_CACHE:-$R}"
exec "$D/chalkboard-mini" "$@" 2> "${CHALKBOARD_LOG:-/data/banana/logs/chalkboard-mini.log}"
SH
chmod +x "$2/Chalkboard mini.sh" "$TO/chalkboard-mini" "$TO"/wpe-webkit/WPE*Process
du -sh "$TO"
