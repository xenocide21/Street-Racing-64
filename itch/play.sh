#!/bin/sh
# Starts Street Racer 64 in NetCart Desktop.
# --no-sandbox: Ubuntu 24.04 and later block Chromium's sandbox for apps from outside the package manager; the app loads only its
# own files and your ROMs.
here="$(cd "$(dirname "$0")" && pwd)"
exec "$here/netcart-desktop/netcart-desktop" --no-sandbox "$here/street_racing_64.z64" "$@"
