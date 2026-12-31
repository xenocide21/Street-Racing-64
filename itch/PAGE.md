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
| Trailer | https://www.youtube.com/watch?v=owLewSaHIzU (the first one, https://www.youtube.com/watch?v=tFgTnHNGQLE, is linked in the description) |
| Community | Comments |
| Content | No adult content |
| More information | Multiplayer: online, 2 to 4 players. Inputs: keyboard, gamepad |

## Uploads

Made by `package.sh` (its first lines say how). Version 1.0 has NetCart Desktop 0.6.2 in all three.

| File | Tick | Display name |
| --- | --- | --- |
| `StreetRacer64-1.0-windows.zip` | Windows | Street Racer 64 for Windows (with NetCart Desktop) |
| `StreetRacer64-1.0-linux.tar.gz` | Linux | Street Racer 64 for Linux (with NetCart Desktop) |
| `StreetRacer64-1.0-mac-intel.zip` | macOS | Street Racer 64 for Intel Macs, macOS 12 or newer, UNTESTED (with NetCart Desktop) |
| `street_racing_64.z64` | nothing | N64 ROM only |
| `StreetRacer64-Manual.pdf` | nothing; type: book or document | Manual |

Keep the ROM's name in every version: NetCart Desktop names the save after it. If it is ever renamed, players have to rename their save (`.srm`) to match.

## Pictures

- **Cover:** `images/cover-630x500.png`, or `cover.png` (1260x1000) for sharp screens. Made by `cover.py`.
- **Screenshots:** `images/01-…` to `33-…` (1280x960). New for 1.0: 28 (a wide body), 29 (a carbon hood), 30 (rims), 31 (open doors), 32 (hydraulics),
  33 (police in a street race), and 12 (a car in flames) was taken again; put these right after 01. For 0.24.0, 01 to 03, 11 and 15 to 18 were taken again, as the race screen has changed. All are pictures the game drew at the N64's resolution, 640x240,
  scaled up to 4:3. The menus and maps come from the game played with `tools/snap.js`; most of the races from the trailer's takes
  (`tools/trailer`), some with its camera; number 5 is four consoles over NetCart, side by side.

## For the next version

1. `builds/` has the new ROM and `src/hud.h` the new `VERSION`
2. `python3 manual/build.py` (it reads the vehicles and the version from the source)
3. `itch/package.sh …` into a new folder, and upload
4. The version in `description.html`. Compare it with the live page first: the page is sometimes edited there, and pasting replaces it all
5. The browser demo of the same version, so that everything on the page is current. It is chapter 1, compiled from the source and not from the ROM (`web/`, which comes with
   pull request 14: that has to be merged first). From the commit of the release: `node web/build.js --release`, then play it. If the build stops, a line of the source that it
   patches has changed: bring the patch in `web/build.js` up to date. A new file in `assets/data` needs an entry there as well (`horns.bin` is new in 1.0): the build
   does not notice that one is missing, the demo stops when it wants to read it. Zip `web/build/dist`, upload it at the top, tick "This file will be played in the browser",
   and hide the old one. In the embed options tick "Mobile friendly", orientation landscape. `web/README.md` has the other settings
