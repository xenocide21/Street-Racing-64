# Street Racer 64 for computers

The whole game for Windows, Linux and Mac, without an emulator: the C files in `src/` compiled to WebAssembly, in an Electron window.
It is the N64 game's own code, so cars drive, races end and saves look the same, and both play together over NetCart.

## What is where

| | |
| --- | --- |
| `../src/pc.h` | What the game's files know of this version. On the console it comes to nothing: the ROM is byte for byte the same |
| `../web/platform/` | The N64's parts, shared with the browser demo: pictures (`gfx.c`), sound, input, save chip |
| `platform/pc.c` | Time at any frame rate, the mouse in the menus |
| `platform/net.c` | The NetCart's registers. Packets on the network are the console's, highest byte first |
| `page/gl.js` | Draws with WebGL 2: any resolution, supersampling, or the N64's own look |
| `page/main.js`, `panel.js`, `nav.js` | The settings, the pages over the game, gamepads and keys in them |
| `page/capture.js`, `recorder-worker.js`, `recordings.js`, `mp4.js` | Recording. After NetCart Desktop |
| `page/netcart-esp32.js`, `net/` | The network side of NetCart, and the hub. Copies from N64-NetCart (MIT); take over what changes there |
| `main.js`, `preload.js` | The app: window, settings, save file, hub, recordings folder |

## Building

`EMSDK`, `LIBDRAGON` and `TINY3D` as in [web/README.md](../web/README.md), then

    node web/build.js --pc --release        the game and its page, into pc/build/dist
    cd pc && npm install
    node package.js [win] [win-old] [linux] [mac]        the downloads, into pc/build/out

`node package.js --app` only puts the app together in `build/app`, to start with any Electron.
On Linux, `RCODESIGN=/path/to/rcodesign` signs the Mac version (ad hoc, without a certificate; players right-click it and choose Open the first time),
and `LIBDMG=/folder` makes it a disk image: the build folder of [libdmg-hfsplus](https://github.com/mozilla/libdmg-hfsplus), with `mkfs.hfsplus` from the package `hfsprogs`. `dmg.js` says more.

| Download | Electron | Runs on |
| --- | --- | --- |
| `windows` | 43 | Windows 10 and 11, 64 bit |
| `windows-7-and-32-bit` | 22 | Windows 7, 8, 10 and 11, 32 and 64 bit |
| `linux` | 43 | 64 bit |
| `mac` | 43 | Intel Macs with macOS 12 or later, and Apple's own chips with Rosetta |

Electron 22 is the last one for Windows 7 and 8, and gets no more fixes. That is acceptable here because the app shows only its own files and opens no web pages.
So whatever the page uses must exist in Chromium 108. Electron 43 is the last with a 32-bit Windows version at all.

## Things to know

- HD lighting samples the mirrored city once before roads are drawn. It adds
  rough reflections, material highlights and quarter-resolution bloom. Turn
  it off in Picture to reduce GPU load. HD edge smoothing runs on display
  when supersampling is not already reducing the image.
- Round wheels replaces the two near wheel sets in memory at startup.
  Restart after changing it. This independent switch also affects N64 look.
  Distant traffic keeps its inexpensive geometry. The close wheel meshes
  use 128 segments, separate spokes, rotors and calipers. The calipers use
  projected up to cancel spin, so camera roll can change their orientation.
- In HD, draw tinted glass after the cabin. The desktop pack adds coordinate
  frames to the parts batches in cars.bin and carbits.bin. The renderer
  uses those frames to place floating point geometry from detail.js. The
  cabin measurements in wheels.js follow the order in tools/gen_car.py.
- HD suspension in suspension.js uses body and wheel transforms from the
  same frame. It supports either wheel setting. The driven wheels follow
  src/garage.c. The visible linkages are illustrative and leave the hydraulic
  simulation in src/lowride.c unchanged.
- All 30 near models use fitted cockpits, doors and roof frames. The seven
  pickups have separate cab walls and bed detailing. Tempesta, Comet and
  Imperatore also get custom ducts, extractor, rear intake and wing geometry.
  Geometry persists across texture changes. Use HD for translucent glass.
  Run `node pc/check-cabins.cjs path/to/game.pack` to verify the meshes.
  The renderer leaves saves, collision and cartridge data unchanged.

- **F10 → Picture → Texture pack** switches between HD (default) and Original.
  N64 look overrides the pack until turned off. The selection is saved separately from quality.
  The first switch to HD can pause briefly while the replacement textures are drawn.
- The built-in pack in `pc/page/hd.js` uses sprite names and decoded pixels from the game.
  It rebuilds selected materials at 8× or 16× per axis, keeping their original UVs.
  For a new material, follow the atlas layout in tools/gen_tex.py. Return null
  to keep the original. Game simulation, the ROM and NetCart packets are unaffected.

- **After every change in `src/`** build the ROM and compare it with the one before: it must be the same file. Mixed `int` and `float` in one `?:` changes it; use `PICK`.
- Without a graphics card that Chromium can use, the processor draws (SwiftShader). "Automatic" then begins with 360 lines at 30 pictures a second (240 lines on a processor with four threads or fewer), and otherwise with 1080 at 60. It goes lower by itself when pictures come late.
- The save file is NetCart Desktop's `.srm`; it lies in `saves` beside `settings.json` and `log.txt`: `%APPDATA%\Street Racer 64`, `~/.config/Street Racer 64`, `~/Library/Application Support/Street Racer 64`.
- `SR64_USER_DATA=folder` uses other settings and saves, and lets two run on one computer.
- `SR64_TEST='step=30'` stops the clock: `window.steps = n` draws n pictures. `window.game` holds the parts of the page.
