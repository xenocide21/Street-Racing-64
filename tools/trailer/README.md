# The trailer

Everything in it is the game, recorded in ares' N64 core, which draws every picture once: 104.6 seconds, 1080p30. The score is
written here too. The video is not in the repository. This is the third trailer (0.25.0: police chases, the hideout, rally park,
Rust Bowl, endurance, Street Cup, pink slips). The earlier cuts and scores are in the history: the second at 541dd75, the first at
8b51b5a.

1. `scenes.sh chase` builds a scene of `live.h`: the game itself runs, always the same way, with the computer at the wheel, and only
   the camera differs. It is a test build: a normal one has none of this in it.
2. `rec_live.js core.js chase.z64 L-chase-2 2 480` records view 2 of it, 480 pictures long. The views are listed in `live.h`; the
   same moment can be recorded from every side and cut together. Run four at once. `CUT` in `edit.py` names the ones needed.
3. `make DEFS="-DTRAILER"` builds a ROM that plays the takes in `takes.h` one after the other, in place of the opening film;
   `rec.js core.js rom t0 0 13` records takes 0 to 13. Of two recordings of a take the editor uses the newer one. The finale uses
   14, 18, 23, 26, 33, 34, 36, 38, 47, 61, 67, 69 and 71.
4. `rec_net.js` (four consoles with NetCarts) and `rec_pad.js` (buttons from a list) are from the second trailer.
5. `score.py folder/score.wav` and `logo.py folder/logo.png`.
6. `edit.py folder out.mp4` cuts it: the list `CUT` says which recording is on in which bar, `SAY` what is written over it.
   `--sheet` makes a contact sheet, `--still` one picture, `--only A B` renders only those seconds again.
7. `cover.py folder cover.jpg` makes the picture for YouTube.

`core.js` is one line around `native.js` of the ares core in the N64-NetCart repository, which NetCart Desktop also carries:
`module.exports = async () => require("…/native.js")("…/netcart-ares.node");`

Without a graphics card: install Mesa's lavapipe and set `NETCART_SOFTWARE_VULKAN=1` and `VK_ICD_FILENAMES=…/lvp_icd.json`. The takes
only take longer that way. For the four consoles add `LOCKSTEP=1` and `ADDON=…/netcart-ares.node`: they wait for each other.
