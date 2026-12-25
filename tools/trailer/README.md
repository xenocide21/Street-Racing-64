# The trailer

Everything in it is the game, recorded in ares' N64 core, which draws every picture once: 97.5 seconds, 1080p30. The score is
written here too. The video is not in the repository.

1. `make DEFS="-DTRAILER"` builds a ROM that plays the takes in `takes.h` one after the other, in place of the opening film. It is a
   test build: a normal one has none of this in it. Every picture is exactly 1/30 s, so a take comes out the same each time.
2. `rec.js core.js rom t0 0 13` records takes 0 to 13. Run several ranges at once. Files that match `t*.json` are found by the
   editor; of two recordings of a take it uses the newer one.
3. `rec_net.js netcart rom net` records four consoles with NetCarts in one city:
   `make DEFS="-DTRAILER_NET -DNETCHECK -DAUTOPILOT -DCITY_AT=0"`.
4. `rec_pad.js` plays a normal ROM with buttons from a list, for the map and the dyno
   (`make DEFS="-DSTART_AT=15 -DCASH=184500 -DREP=940 -DRIDE=V_RONIN -DNO_FILM"`).
5. `score.py folder/score.wav` and `logo.py folder/logo.png`.
6. `edit.py folder out.mp4` cuts it: the list `CUT` says which take is on in which bar, `SAY` what is written over it.
   `--sheet` makes a contact sheet, `--still` one picture, `--only A B` renders only those seconds again.

`core.js` is `native.js` of the ares core in the N64-NetCart repository.
