# The trailer and the shorts

Everything in them is the game, recorded in ares' N64 core in NetCart Desktop's HD picture, which draws every picture once. The music
is written here too. The videos are not in the repository. This is the last trailer, for version 1.0: 124.8 seconds, 1080p30, and
seven shorts of 1080x1920 for the days after it. The earlier trailers are in the history: the third in pull request 12 (`edit.py`),
the second at 541dd75, the first at 8b51b5a.

1. `scenes.sh chase` builds a scene of `live.h`: the game itself runs, always the same way, with the computer at the wheel, and only
   the camera differs. It is a test build: a normal one has none of this in it. Several can be built at once.
2. `rec_live.js core.js chase.z64 L-chase-2 2 480` records view 2 of it, 480 pictures long. The views are listed in `live.h`; the
   same moment can be recorded from every side and cut together. Run four at once. `NETCART_PICTURE=4` records 1280x960, 1 the
   console's own 640x240: that is quick, and good enough to choose from. Quick ones go in the folder `s`.
3. `scenes.sh takes` builds a ROM that plays the takes in `takes.h` one after the other, in place of the opening film;
   `rec.js core.js takes.z64 t0 0 13` records takes 0 to 13.
4. `scenes.sh net0` to `net3`, then `rec_net.js NETCART net%.z64 net`: four consoles with NetCarts in one city.
5. `score.py folder/score.wav` and `logo.py folder/logo.png`. The music has 150 beats a minute, so a beat is 12 pictures.
6. `finale.py folder out.mp4` and `shorts.py folder` cut them: `CUT` says which recording is on in which bar, `SAY` what is written
   over it. `--sheet` makes a contact sheet, `--still` one picture, `--only A B` draws only those bars again. `film.py` is what both use.
7. `cover.py folder cover.jpg` makes the picture for YouTube.

`hero.h` is the car of the finale, a TENSHI with everything on it. In `morph…` it is built a part a beat, and then the same car in the
same recording is each of the other 29 vehicles: only the vehicle changes, there is no cut. In `show` its hydraulics move to the music.

`core.js` is one line around `native.js` of the ares core in the N64-NetCart repository, which NetCart Desktop also carries:
`module.exports = async () => require("…/native.js")("…/netcart-ares.node");`

Without a graphics card: install Mesa's lavapipe and set `NETCART_SOFTWARE_VULKAN=1` and `VK_ICD_FILENAMES=…/lvp_icd.json`. The takes
only take longer that way. For the four consoles add `LOCKSTEP=1` and `ADDON=…/netcart-ares.node`: they wait for each other.

## The "Now on PC" video

50.4 seconds, 1080p60, recorded from the version for computers itself (`pc/`), without an emulator.

1. `scene_pc.sh chase OUT game.pack` builds a scene of `live.h` with `web/build.js --pc`.
2. `rec_pc.js OUT/chase/dist out.mkv 9 200` records view 9 in Chromium, 200 pictures long, every picture drawn once. `SET` gives it
   settings of the game, such as the N64 look.
3. `score_pc.py` writes the music, and `pc.py folder out.mp4` cuts it all; `--cover x.jpg` makes the picture for YouTube.
