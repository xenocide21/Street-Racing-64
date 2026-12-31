#!/bin/sh
# Builds the itch.io downloads: the game with NetCart Desktop, for Windows (zip), Linux (tar.gz) and Intel Macs (zip), and the ROM and manual alone.
#   itch/package.sh <NetCart Desktop for Windows, unzipped> <the Linux one, unpacked> <the Mac's NetCart Desktop.app> <new folder for the results>
# All come from a release of N64-NetCart: NetCart-Desktop-<version>-win.zip, -linux-x64.tar.gz and -mac-intel.zip. Used for 0.24.0 and 0.25.0: 0.5.1, for 0.26.0: 0.6.0, for 1.0: 0.6.2.
set -eu
WIN="$1"; LIN="$2"; MAC="$3"; mkdir "$4"; OUT="$(cd "$4" && pwd)"
here="$(cd "$(dirname "$0")" && pwd)"; root="$(dirname "$here")"
VER="$(sed -n 's/.*VERSION *"\([^"]*\)".*/\1/p' "$root/src/hud.h" | head -1)"
NAME="StreetRacer64-$VER"
common() {   # $1: the folder to fill
  cp "$root/builds/street_racing_64.z64" "$1/"
  cp "$root/manual/StreetRacer64-Manual.pdf" "$1/Manual.pdf"
  sed "s/@VERSION@/$VER/" "$here/README.txt" > "$1/README.txt"
}
w="$OUT/stage/$NAME-windows"; mkdir -p "$w"; cp -r "$WIN" "$w/NetCart Desktop"; common "$w"
cp "$here/play.bat" "$w/Play Street Racer 64.bat"; sed -i 's/$/\r/' "$w/README.txt"
l="$OUT/stage/$NAME-linux"; mkdir -p "$l"; cp -r "$LIN" "$l/netcart-desktop"; common "$l"
cp "$here/play.sh" "$l/play.sh"; chmod +x "$l/play.sh" "$l/netcart-desktop/netcart-desktop"
# The app is signed as it is, links and all: nothing in it may change, or macOS calls it damaged. No starter script: macOS would
# ask about that one too, and the app remembers the ROM.
m="$OUT/stage/$NAME-mac-intel"; mkdir -p "$m"; cp -a "$MAC" "$m/NetCart Desktop.app"; common "$m"
(cd "$OUT/stage" && zip -qry "../$NAME-mac-intel.zip" "$NAME-mac-intel") &
(cd "$OUT/stage" && zip -qr "../$NAME-windows.zip" "$NAME-windows") &
(cd "$OUT/stage" && tar -czf "../$NAME-linux.tar.gz" "$NAME-linux") &
wait
cp "$root/builds/street_racing_64.z64" "$root/manual/StreetRacer64-Manual.pdf" "$OUT/"
ls -la "$OUT"        # stage/ holds the same, unpacked, to try out; it can be deleted
