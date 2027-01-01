# Street Racer 64: Pocket (Nintendo DS)
City, street plan, driving code (car.c, streets.c) and textures come from Street-Racing-64. Nothing there is changed.
1. Tools: wonderful bootstrap (wonderful.asie.pl), `wf-config repo enable blocksds`, `wf-pacman -Syu`, `wf-pacman -S blocksds-toolchain`.
2. In this folder: `mkdir -p data nitro && python3 tools/convert.py ..` (about a minute) writes data/, nitro/ and source/made.h, links.h.
3. `make clean; make; make dldipatch` gives StreetRacer64Pocket.nds for the R4. Test 10 is demo 0.6.0.
4. Check: `tools/try.py` runs it in DeSmuME (pip py-desmume) with scripted keys and takes pictures. It does not count polygons and its timing is not the console's.

Test 2: traffic and the race are in source/play.arm.c, fast sines and roots in source/fast.*. `make DEFINES=-DAUTO` drives the race by itself, `-DPROFILE` shows the microseconds of each part. The Makefile now always packs for the R4.

Test 3: twelve races (source/races.h from tools/races.py), the list on the touch screen, the speedometer (source/dial.h from tools/dial.py), darkened panels behind texts. `tools/sim.c` runs every route on a PC (blocked spots, rivals' times).

Test 4: the dealer MOTOR ROW (all 30 vehicles; garage.arm.c and car_sizes.h come from Street-Racing-64), prize money, saving to fat:/street_racer_64_pocket.sav. `make dldipatch` puts the original R4's card driver in; do it for every build that is handed out. `tools/pace.c` measures how quick each vehicle is and writes source/pace.h. Test builds: -DTESTLOT begins at the dealer with money, -DTESTCAR=n drives vehicle n. Saving in the emulator: `CARD=card.img tools/try.py ...` with an image from mkfatimg and a ROM without `dldipatch`.

Test 5: all 64 city races (tools/races.py), REDLINE parts and CHROMA paint, light in the wet streets (gleam() in main.arm.c), nine engines as 4-bit loops, the title. The vehicles' lists are in white and painted() mixes the colour in. TESTLOT takes a shop: -DTESTLOT=0, 1 or 2. The save holds the older layout in its first kilobyte and the new one after it.

Test 6: the highway joins the city without a transition. tools/highway.py (run by convert.py) makes its chunks, two link roads, heights, walls and ground; in_city() in streets.arm.c says which plan holds where. Textures, map and heights are LZ77, the heights lie in VRAM B. BlocksDS gives the program 3,670,016 bytes, 3,579,216 are used. 48 highway events (tools/races.py), holograms for every race of the set, story.h (campaign, cash, tips), police at the end of play.arm.c, the Street Cup, the garage and DIALED IN (tune.c of Street-Racing-64) in main.arm.c. The save is 2 x 2048 bytes from offset 2048; older ones are taken over. Tests: -DTESTAT=x,z,heading -DTESTGATE=n -DTESTRACE=n -DTESTDUEL -DTESTCHAPTER=n -DTESTWAIT (a chase) -DTESTWIN -DTESTLOT=n.

Test 7: nothing starts by driving through a hologram; SELECT or the button at the foot of the map does it (can_do(), act_draw() in main.arm.c).

Test 8: city and highway are two areas again. convert.py writes nitro/city.bin and nitro/highway.bin (in the .nds), data/world.bin keeps what is always needed. area_load() in main.arm.c reads one into area_mem; area_go() fades. Both share their coordinates and each has a little of the other at the gates, so a car keeps place and speed. files_open() finds the .nds on the card: argv, else every .nds down to two folders deep, checked by AREA_ID. About 940 KB of memory are free. The police have cars of their own (cop_think(), cop_drive() in play.arm.c): grip, walls, traffic, damage. Hiding bubbles in holograms(). Tests: -DTESTCOPS, -DTESTFLEE=event -DTESTPACE=.9f, -DTESTRAM with -DTESTWAIT.

Test 9: the ground under the last 30 m of both link roads is that of the road (beside in tools/highway.py); the highway's own plan used to win there and was up to 1.3 m lower.

Test 10: all shops for looks. tools/parts.py (run by convert.py) writes nitro/parts.bin (every part of every vehicle, rims, decal pictures) and nitro/radio.bin; source/looks.h puts the player's car together from them and holds what the shops sell, the camera for each part and the hydraulics.
