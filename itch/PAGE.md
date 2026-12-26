# itch.io page: Street Racer 64

Everything for the game's itch.io page. The description is an HTML block: open the Description box's HTML view (`<>`) and paste
[description.html](description.html).

## Settings

| Field | Value |
| --- | --- |
| Title | Street Racer 64 |
| Project URL | street-racer-64 |
| Short description | An open-world street racer for the Nintendo 64, with 30 vehicles, 296 races and online play |
| Classification | Games |
| Kind of project | Downloadable |
| Release status | In development |
| Pricing | No payments, or donations |
| Genre | Racing |
| Tags | nintendo-64, n64, homebrew, open-world, street-racing, cars, drift, retro, low-poly, multiplayer |
| AI generation disclosure | Yes: graphics, sound, text and dialog, code |
| Trailer | https://www.youtube.com/watch?v=owLewSaHIzU (the first one, https://www.youtube.com/watch?v=tFgTnHNGQLE, is linked in the description) |
| Community | Comments |
| Content | No adult content |
| More information | Multiplayer: online, 2 to 4 players. Inputs: keyboard, gamepad |

## Uploads

Made by `package.sh` (its first lines say how). Version 0.23.0 has NetCart Desktop 0.3.1 for both.

| File | Tick | Display name |
| --- | --- | --- |
| `StreetRacer64-0.23.0-windows.zip` | Windows | Street Racer 64 for Windows (with NetCart Desktop) |
| `StreetRacer64-0.23.0-linux.tar.gz` | Linux | Street Racer 64 for Linux (with NetCart Desktop) |
| `street_racing_64.z64` | nothing | N64 ROM only |
| `street_racer_64_hardware_test_2.z64` | nothing | Hardware test 2: for real N64 consoles only, not the game |
| `StreetRacer64-Manual.pdf` | nothing; type: book or document | Manual |

Keep the ROM's name in every version: NetCart Desktop names the save after it. If it is ever renamed, players have to rename their save (`.srm`) to match.
The hardware test keeps its own name, so that it has a save of its own. It goes when the freeze in the opening film is cured.

## Pictures

- **Cover:** `images/cover-630x500.png`, or `cover.png` (1260x1000) for sharp screens. Made by `cover.py`.
- **Screenshots:** `images/01-…` to `18-…` (1280x960), in that order. All are pictures the game drew at the N64's resolution, 640x240,
  scaled up to 4:3. The menus and maps come from the game played with `tools/snap.js`; the races from the trailer's takes
  (`tools/trailer`), some with its camera; number 5 is four consoles over NetCart, side by side.

## For the next version

1. `builds/` has the new ROM and `src/hud.h` the new `VERSION`
2. `python3 manual/build.py` (it reads the vehicles and the version from the source)
3. `itch/package.sh …` into a new folder, and upload
4. The version in `description.html`
