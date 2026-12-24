# Street Racing 64

An open-world night-time street racer for the Nintendo 64, built with libdragon and Tiny3D.
This is step 1, the driving prototype: one car, one night city, everyday traffic. The Expansion Pak is required.

A ready-to-run ROM is in `builds/`.

## Controls

| | |
|---|---|
| Stick | Steer |
| A / B | Gas / brake, then reverse |
| Z | Handbrake: tap it while turning to start a drift |
| R | Nitrous |
| C up / C down | Change camera / look back |
| D-pad up, down | Tune: stock, street, max |
| D-pad left, right | Paint |
| L | Frame counter |
| C left | Back to the start |
| Start | Pause and controls |
| Z while paused | Run the benchmark |

## Benchmark

It drives the same seven scenes every time (about 35 seconds) and shows, for each one, the frame rate and the
average and longest CPU and graphics time in milliseconds. A frame has 33.3 ms. Graphics time covers the RSP and
RDP together, from the start of a frame until its last pixel. If it goes over budget the game lowers its detail by
itself; the frame counter (L) shows by how much.

The reference emulator runs the real RSP code but does not time how long the RDP takes to fill pixels, so its
graphics times are lower than a console's.

`make clean && make BENCH=1` builds a ROM that starts with the benchmark; one is in `builds/`.

## Building

1. libdragon: github.com/xenocide21/libdragon, branch `preview`, installed at `$N64_INST`
2. Tiny3D: github.com/HailToDodongo/tiny3d (tested with commit `f81bd5b`), `make install` with the same `$N64_INST`
3. `make`

`make TRAFFIC=20` changes the number of cars about. `make assets` rebuilds the city, cars, textures and sounds from
the scripts in `tools/` (needs Python 3 with numpy and Pillow).

## Checking without a console

- `node tools/run.js <n64.js> street_racing_64.z64 <output folder> <script.json>` plays a ROM in NetCart's reference
  emulator with scripted input, saves screenshots and prints live numbers from the game.
- `tools/handling.c` measures the driving model on a PC:
  `cc -O2 -Isrc tools/handling.c src/car.c -lm -o handling && ./handling`

## Notes for whoever changes the renderer

- Finish every batch of triangles with a sync (`t3d_tri_draw_strip_and_sync`) before loading more vertices. Clipping
  swaps its code in over Tiny3D's vertex loader until the next sync; without it the RSP crashes near the camera.
- Call `t3d_init` before recording any block that contains Tiny3D commands.
- The RDP's colour sums wrap round above 1.5, so the car's reflection texture stays under half brightness.

- `kernel_init` is there for a reason: waiting then happens in an idle loop that emulators skip, which makes the
  game about 13% cheaper to emulate.

## Credits

Fonts: Saira Stencil One and Silkscreen, both under the SIL Open Font License (texts in `assets/fonts`).
All car makes, brands and shops are invented.
