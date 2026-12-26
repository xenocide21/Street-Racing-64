#!/bin/sh
# Builds the itch.io downloads: the game with NetCart Desktop, for Windows (zip) and Linux (tar.gz), and the ROM and manual alone.
#   itch/package.sh <NetCart Desktop for Windows, unzipped> <the Linux one, unpacked> <new folder for the results>
# Both come from a release of N64-NetCart: NetCart-Desktop-<version>-win.zip and -linux-x64.tar.gz. Used for 0.23.0: 0.3.1 (both).
set -eu
WIN="$1"; LIN="$2"; mkdir "$3"; OUT="$(cd "$3" && pwd)"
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
(cd "$OUT/stage" && zip -qr "../$NAME-windows.zip" "$NAME-windows") &
(cd "$OUT/stage" && tar -czf "../$NAME-linux.tar.gz" "$NAME-linux") &
wait
cp "$root/builds/street_racing_64.z64" "$root/builds/street_racer_64_hardware_test_2.z64" "$root/manual/StreetRacer64-Manual.pdf" "$OUT/"
ls -la "$OUT"        # stage/ holds the same, unpacked, to try out; it can be deleted
