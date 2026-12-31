# The browser demo

The version for computers ([pc/](../pc/README.md)) is built from the same files with `--pc`.

Chapter 1 of Street Racer 64 in a web page. It is a port, not an emulator: the game's own source files are compiled to WebAssembly, and the
parts of the console that they talk to (graphics, sound, controllers, save chip) are written anew for browsers. The picture has the console's
320 x 240 pixels and 30 pictures a second.

## What is in it

The rules are in `../src/demo.h` and `platform/demo.c`. In the game for the console `DEMO` is 0, and the compiler leaves all of it out.

| In the demo | To be seen, and in the full game |
|---|---|
| The city and the highway | The hillside and the airport (their ways are fenced), the raceway, the Rust Bowl, the Street Cup, drift events |
| Chapter 1 up to its boss | Chapters 2 to 8 |
| Every vehicle of tier C | Tiers B, A and S |
| The first level of every part and of every look, all colours | The levels after it |
| 12 pieces of hidden cash, all 24 tips | The other 36 |
| Special events in the city and on the highway | The showdown, autocross, Drift or Die, rallies, derbies |
| Quickplay with tier C in the city and on the highway | Every other race |

Whoever picks something that is not in it gets a page with a button to the game's page on itch.io (`FULL` in `page/main.js`).

## Build

    export EMSDK=... LIBDRAGON=... TINY3D=...      # LIBDRAGON: the game's fork, with its tools built (make tools)
    node web/build.js --release                    # web/build/dist: open it through a web server

`--define NAME[=VALUE]` passes the game's switches for tests, such as `--define START_RACE=3 --define AUTOPILOT`; `--out DIR` keeps such a build
apart. `?step` in the address stops the clock until `window.steps` is raised, for pictures that can be compared.

For a new version of the game: merge it, build, play. `build.js` stops with a message when a line of libdragon or of the game that it patches has changed.

## Parts

- `build.js`: compiles, converts the assets, turns the worlds and vehicles into little-endian and packs them into `game.pack`.
- `overlay/`: headers in place of some of libdragon's.
- `platform/gfx.c` and `page/gl.js`: rdpq, sprites, fonts and Tiny3D as lists of triangles, drawn with WebGL 2.
- `platform/audio.c` and `page/audio.js`: the mixer at 26 kHz.
- `platform/sys.c`, `page/input.js`, `page/save.js`: time, files, controllers, the save chip.
- `page/touch.js`: the buttons on a touch screen. They are shown by themselves where a finger is the way to point, and elsewhere from the first touch of the
  picture; a key or a gamepad puts them away. `platform/sys.c` says which page of the game is on (`scene`), and gives the buttons their names in the game's texts.
- `platform/demo.c`: what is not in the demo, and the page that says so.

## Saves

The browser keeps the save (localStorage). "Save file" gives it as `street_racing_64.srm`, the format of NetCart Desktop, and the full game goes on from it.

## itch.io

Upload the zip, tick "This file will be played in the browser", viewport 960 x 720, with the full screen button off: the page has its own.
SharedArrayBuffer support is not needed. Tick "Mobile friendly", orientation landscape: phones and tablets get their buttons on the screen.
