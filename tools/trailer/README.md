# The trailer

Everything in it is the game, recorded in ares' N64 core, which draws every picture once: 108.75 seconds, 1080p30. The score is
written here too. The video is not in the repository. This is the second trailer (0.23.0: what is new first, then the rest told
again); the first one's cut and score are in the history, at 8b51b5a.

1. `make DEFS="-DTRAILER"` builds a ROM that plays the takes in `takes.h` one after the other, in place of the opening film. It is a
   test build: a normal one has none of this in it. Every picture is exactly 1/30 s, so a take comes out the same each time.
2. `rec.js core.js rom t0 0 13` records takes 0 to 13. Run several ranges at once. Files that match `t*.json` are found by the
   editor; of two recordings of a take it uses the newer one.
3. `rec_net.js netcart rom net` records four consoles with NetCarts in one city:
   `make DEFS="-DTRAILER_NET -DNETCHECK -DAUTOPILOT -DCITY_AT=0"`.
4. `rec_pad.js` plays a normal ROM with buttons from a list, for photo mode and the achievements
   (`make DEFS="-DSPOT=119.5,20,3.1416 -DCASH=184500 -DREP=940 -DRIDE=V_RONIN -DNO_FILM"`).
5. `score.py folder/score.wav` and `logo.py folder/logo.png`.
6. `edit.py folder out.mp4` cuts it: the list `CUT` says which take is on in which bar, `SAY` what is written over it.
   `--sheet` makes a contact sheet, `--still` one picture, `--only A B` renders only those seconds again.
7. `cover.py folder cover.jpg` makes the picture for YouTube.

`core.js` is one line around `native.js` of the ares core in the N64-NetCart repository, which NetCart Desktop also carries:
`module.exports = async () => require("…/native.js")("…/netcart-ares.node");`

Without a graphics card: install Mesa's lavapipe and set `NETCART_SOFTWARE_VULKAN=1` and `VK_ICD_FILENAMES=…/lvp_icd.json`. The takes
only take longer that way. For the four consoles add `LOCKSTEP=1` and `ADDON=…/netcart-ares.node`: they wait for each other.

The crash in bar 22 has to land on `CRASH_AT` in `score.py`: if its take changes, move its start in `CUT`.
