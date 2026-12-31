# itch.io page: Street Racer 64

Everything for the game's itch.io page. The description is an HTML block: open the Description box's HTML view (`<>`) and paste
[description.html](description.html).

## Settings

| Field | Value |
| --- | --- |
| Title | Street Racer 64 |
| Project URL | street-racer-64 |
| Short description | An open-world street racer for the Nintendo 64, with 30 vehicles to build your way, police chases, rallies, derbies and online play |
| Classification | Games |
| Kind of project | Downloadable |
| Release status | Released (in development until 1.0) |
| Pricing | No payments, or donations |
| Genre | Racing |
| Tags | nintendo-64, n64, homebrew, open-world, street-racing, cars, drift, retro, low-poly, multiplayer |
| AI generation disclosure | Yes: graphics, sound, text and dialog, code |
| Trailer | https://www.youtube.com/watch?v=Fjv2hvOkoR0 (the final trailer; trailers 1 to 3 are linked in the description) |
| Community | Comments |
| Content | No adult content |
| More information | Multiplayer: online, 2 to 4 players. Inputs: keyboard, gamepad |

## Uploads

The first four are the version for computers, made by `pc/package.js` ([pc/README.md](../pc/README.md)). Since it is there, the older downloads with NetCart Desktop in them
(`StreetRacer64-1.0-windows.zip`, `-linux.tar.gz`, `-mac-intel.zip`, made by `package.sh`) are hidden, not deleted.

| File | Tick | Display name |
| --- | --- | --- |
| `StreetRacer64-PC-1.0-windows.zip` | Windows | Street Racer 64 for Windows 10 and 11 |
| `StreetRacer64-PC-1.0-windows-7-and-32-bit.zip` | Windows | Street Racer 64 for Windows 7 and 8, and 32 bit (untested there) |
| `StreetRacer64-PC-1.0-linux.tar.gz` | Linux | Street Racer 64 for Linux |
| `StreetRacer64-PC-1.0-mac.zip` | macOS | Street Racer 64 for Mac, macOS 12 or newer (testers wanted) |
| `street_racing_64.z64` | nothing | N64 ROM only |
| `StreetRacer64-Manual.pdf` | nothing; type: book or document | Manual |

Keep the ROM's name in every version: NetCart Desktop names the save after it. If it is ever renamed, players have to rename their save (`.srm`) to match.

## Pictures

- **Cover:** `images/cover-630x500.png`, or `cover.png` (1260x1000) for sharp screens. Made by `cover.py`.
- **Screenshots of the version for computers:** `34-…` to `38-…`, 16:9. Put 34 and 35 first.
- **Screenshots:** `images/01-…` to `33-…` (1280x960). New for 1.0: 28 (a wide body), 29 (a carbon hood), 30 (rims), 31 (open doors), 32 (hydraulics),
  33 (police in a street race), and 12 (a car in flames) was taken again; put these right after 01. For 0.24.0, 01 to 03, 11 and 15 to 18 were taken again, as the race screen has changed. All are pictures the game drew at the N64's resolution, 640x240,
  scaled up to 4:3. The menus and maps come from the game played with `tools/snap.js`; most of the races from the trailer's takes
  (`tools/trailer`), some with its camera; number 5 is four consoles over NetCart, side by side.

## For the next version

1. `builds/` has the new ROM and `src/hud.h` the new `VERSION`
2. `python3 manual/build.py` (it reads the vehicles and the version from the source)
3. The version for computers: its number in `pc/package.json`, then `node web/build.js --pc --release` and `node pc/package.js`. Upload its four files and the ROM
4. The version in `description.html`. Compare it with the live page first: the page is sometimes edited there, and pasting replaces it all
5. The browser demo of the same version, so that everything on the page is current. It is chapter 1, compiled from the source and not from the ROM (`web/`, which comes with
   pull request 14: that has to be merged first). From the commit of the release: `node web/build.js --release`, then play it. If the build stops, a line of the source that it
   patches has changed: bring the patch in `web/build.js` up to date. A new file in `assets/data` needs an entry there as well (`horns.bin` is new in 1.0): the build
   does not notice that one is missing, the demo stops when it wants to read it. Zip `web/build/dist`, upload it at the top, tick "This file will be played in the browser",
   and hide the old one. In the embed options tick "Mobile friendly", orientation landscape. `web/README.md` has the other settings
