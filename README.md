# Street Racer 64

![Street Racer 64](itch/images/cover.png)

An open-world night-time street racer for the Nintendo 64, built with libdragon and Tiny3D.
Drive round a night city, enter races at the holograms, challenge rivals you meet in the traffic, and spend what you win
at ten shops. The Expansion Pak is required. Progress is saved in the cartridge's SRAM (256 kbit).

**[Trailer](https://www.youtube.com/watch?v=owLewSaHIzU)** ([the first one](https://www.youtube.com/watch?v=tFgTnHNGQLE)) · **[Manual (PDF)](manual/StreetRacer64-Manual.pdf)** · **[ROM](builds/street_racing_64.z64)** · [Version history](CHANGELOG.md)

| | | |
|---|---|---|
| ![A street race](itch/images/01-street-race.png) | ![Drifting](itch/images/02-drift.png) | ![The bridge](itch/images/04-bridge.png) |
| ![The hillside](itch/images/06-hillside.png) | ![The garage](itch/images/07-garage.png) | ![Four players](itch/images/05-four-players.png) |

On Windows, Linux and Mac the game runs without an emulator: downloads on [itch.io](https://xenocide21.itch.io/street-racer-64), source in [pc/](pc/README.md).
The N64 version plays in [NetCart Desktop](https://github.com/xenocide21/N64-NetCart/releases) or ares, with the ROM from `builds/`.

- **City**: 7 by 7 streets over hills up to 46 m high; fast cars leave the ground on the crests. There is a tunnel, an elevated
  freeway and a suspension bridge, and showers pass over now and then.
- **Opening film**: "After Midnight", 75 seconds, played by the game itself. START skips it. The title screen shows races when
  it is left alone.
- **Quickplay**: any race with any stock vehicle, picked from a menu, away from the campaign and its save.
- **NetCart**: with a [NetCart](https://github.com/xenocide21/N64-NetCart) plugged in, up to four players race each other from the
  title menu, or drive the campaign together in the host's city, each from their own save. Bots take the empty places.
- **Hillside**: a bridge leads out of the city to a neighborhood with switchbacks, wide curves and narrow lanes, with its own
  races, shops and garage. Only the area you are in is in memory.
- **Highway**: a five kilometer ring around the city, three lanes each way, with ramps, a tunnel and a stretch along the bay.
  Two ways lead there from the city, one of them near the bridge.
- **Airport**: through the gate in the north of the highway. A main runway 1.7 km long, a second one for drag races, a banked
  speedway with a road course in its infield, taxiways, a terminal, hangars to drive through and a road along the fence.
- **The whole map**: Z on the map shows all areas at once, joined at their gates, with where you are and what you have won.
- **Raceway**: one circuit whose sections open and close (roundabout, hairpins, chicane, esses, hill, straights), so the
  sponsor races run on seven layouts of 1.8 to 2.4 km. Closed roads get a red holographic fence. Each sponsor pays a bonus for
  your first win.
- **Mudhound Rally Park**: the raceway's idea on dirt, behind a timber gate on the hillside. Twelve sections (jumps, a quarry, a ridge, switchbacks, a
  creek and more) open and close for ten layouts of circuits and point to point stages, and sponsors run 32 rallies there, four for every class and tier.
- **Drift grounds**: a parking garage with four levels, ramps and a spiral, a stadium with grandstands and barriers that stand differently for every race, and a container yard. The
  drift events of the city are held there, on 17 routes.
- **Races**: what you drive decides which are there. The street class (cars, light trucks and exotics) and the heavy class
  (SUVs and medium trucks) each have a set for tiers C, B, A and S: ten races in the city (three sprints, three circuits, two
  drag races with manual gears, two drift runs against scores), five on the hillside, six on the
  highway, five at the airport and four sponsor races each at the raceway, on the hillside, at the airport and at the rally park. With the two endurance races of every set at the speedway, that makes 352. At the airport and on the highway there are speed traps too: alone against
  the clocks, and the speeds are added up. The rivals, also those in the traffic, are of the same class and tier. One of each kind is open from the start, the rest ask for rep.
  With every chapter you win, the rivals bring more upgrades.
- **The Speedway**: endurance races at any time, behind a gate next to the airport's banked track. A short one of about five minutes and a long one of
  about ten for every class and tier. Tires wear and fuel runs out, so watch both gauges: worn tires slide, an empty tank crawls. Your pit crew
  calls you in, changes four tires and fills up; leave early if you dare. The rivals have to stop, too.
- **Difficulty**: EASY, NORMAL, HARD or EXTREME, in the options. It sets how rivals drive (how close they pass, whether they block or
  shove, how they use nitrous), not what they drive or what a race pays. Rivals look for a way past each other, you and the traffic.
- **Campaign**: eight chapters. Each has a crew, goals that ask for a bit of everything (races, parts, looks, sound, rank) and a
  boss who turns up in the city once they are met. Sponsors offer one deal a chapter, for two to three times the prize.
  Beating the bosses of chapters 2 and 5 opens the hillside and the airport.
- **Special events**: every few minutes one of thirteen kinds opens somewhere for a few minutes: the Midnight Highway Showdown for pink slips,
  autocross, outruns, a downhill where one can fall off the road, dirt rallies at the rally park, quarter mile tests, car shows, a barn find, a demolition derby and more.
- **The Street Cup**: tournaments at any time, in the hall with the golden cup on its roof, one block north of YOUR GARAGE. Pick one of your vehicles and
  the bronze, silver or gold cup of its class and tier: three, four or five races against the same three rivals. First place is worth 10 points and
  second 5, third costs 2 and fourth 5. The most points at the end take the cup.
- **The Rust Bowl**: demolition derbies at any time, behind a gate in the city between REDLINE and YOUR GARAGE. Eight cars, one keeps rolling;
  four derbies for every class and tier, each harder than the one before.
- **Street races are illegal**: hologram races in the city, on the highway and on the hillside, duels, bosses, Highway Speed Run and Outrun. Patrols near the start hear of them and come looking, a chase goes on after the finish, and the race ends without a stop: the reward shows at the right while you drive on. Sponsor races, purpose-built tracks, the Street Cup and pink-slip races have no police and end with the results panel (`in_the_street()` in `src/game.c` decides).
- **Police**: speed where one of the four patrols sees it and a chase begins. The traffic makes way for their sirens, and patrols you pass join in. Lose them, then sit under the dome of a hiding spot (parking garages, alleys, forest tracks,
  hangars) until the heat bar is empty, or wreck their cars: they take damage, yours does not. More come the longer it lasts. Getting away pays rep, being
  caught costs a fine. It can be turned off in the options.
- **Pink slips**: at the Showdown, and in races against rivals in the traffic if you turn that on in the options. Lose and the car is gone; your
  first car is never at stake.
- **Time trials**: every sprint, circuit and drag race, 280 in all, can be driven alone on empty roads, for a bronze, silver or gold time. A time from
  the race itself counts too. Each new medal pays, the map shows them, and at the checkpoints you see how far you are off your best run.
- **Achievements**: 70 in six groups, most in four steps. Every step pays a little cash and rep.
- **Vehicles**: thirty from ten makers, all invented, sold at MOTOR ROW: cars, light and medium trucks, SUVs and exotics in tiers
  C, B, A and S, with front, rear or all-wheel drive. Fully tuned, a vehicle is about level with one a tier up. S is about status: hardly quicker than A, and very expensive.
  Parts take a C to C+ and B (the first car on to B+), a B to B+, A and A+, an A to A+ and an S to S+.
- **Sound**: nine kinds of engine, from a V-twin to a V12. A turbo brings a whistle, a blow-off valve and a boost gauge.
- **Shops**: REDLINE (eight performance parts), WIDEBODY (ten body kits, bumpers, skirts, spoilers, tyres), CHROMA (paint, effects, decals,
  rims), BASSLINE (tint, window visors, sunroofs, neon and a stereo that plays music as you drive), MOTOR ROW and DIALED IN. Four more
  are inside buildings, which you drive into like a parking garage: BLACKWEAVE (hoods, scoops, mirrors, carbon fibre), DEEP DISH (wheels, tyres,
  exhausts), HIGH BEAM (head and tail lights) and LOW SOCIETY (hydraulics).
- **Tuning**: DIALED IN sets a vehicle up for each kind of race or your own way. AUTO picks the best setup for the parts you
  own and the race you enter; CUSTOM is yours and is saved with the vehicle. Better parts open more settings: suspension
  (camber, ride height, then sway bars, then caster and stiffness), brakes (bias, then ABS, then traction control, each
  can be switched off), engine, turbo boost, gear ratios and nitrous.
- **Dyno**: runs the vehicle on rollers and draws power and torque as the revs climb, then gives the peaks, the redline and
  more, next to the run before.
- **Scores**: looks, performance and driver rank (how your races go, the latest counting most) each pay rewards on the way up.
  Good looks also earn rep faster.
- **Rivals**: one drives about in the traffic, marked in red. Pull up near it and press C right.

A ready-to-run ROM is in `builds/`; [CHANGELOG.md](CHANGELOG.md) says what each version changed. The pause screen shows the version.

**Real consoles:** it runs on a real Nintendo 64, confirmed by a player with a European (PAL) console and a SummerCart64. Set the save type
to SRAM 256 kbit. Up to 0.23.0 the opening film froze it; 0.23.1 fixed that. Reports from NTSC consoles and other flash carts are welcome.

## Controls

| | |
|---|---|
| Stick | Steer. With the D-PAD layout (START, OPTIONS, CONTROLS) the D-pad steers too |
| A / B | Gas / brake, then reverse |
| Z (D-PAD layout: also L) | Handbrake: tap it while turning to start a drift, then hold the gas and steer to shape it. Turning alone never starts one. In a drag race: shift up |
| R | Nitrous |
| Standing still, hold Z and move the stick | Hydraulics, once fitted. R with it: all the way up, with the ADVANCED set it hops |
| In photo mode, D-pad | Left: doors, up: hood, down: trunk, right: hydraulics. L goes through them one by one |
| C up / C down | Change camera / look back |
| D-pad up | Stereo on or off, once you have bought one. With the D-PAD layout: in the pause menu's options |
| L | Frame counter. With the D-PAD layout: in the pause menu's options |
| C left | City map: pick a race or a shop and an arrow shows the way. R there opens the campaign |
| C right | Enter the race or shop you are standing at, or challenge the rival next to you |
| D-pad down | At a race's hologram: its time trial. In a list of sponsor races it is Z |
| Start | Pause: save game, photo mode, controls, options (with the difficulty and the benchmark), back on the road (from wherever you are), back to the start, title screen; in a race, back on the route or leave it |

With an [OPX](https://github.com/xenocide21/Orion-Peripheral-Expansion) (so far the virtual one in NetCart Desktop 0.4.0 and later) a
modern controller has a layout of its own. Without an OPX it is always the one above. The code is in `src/pads.c`.

| | |
|---|---|
| Right / left trigger | Gas / brake, then reverse, by how far they are pulled |
| Left stick | Steer |
| LB / RB | Handbrake, in a drag race shift up / nitrous |
| Left stick, pressed in | Horn: one for each maker, a few vehicles have their own |
| A | Enter the race or shop you are standing at, or challenge a rival |
| X or Back | City map |
| Y / B | Change camera / look back |

If the controller measures how hard A and X are pressed (an original Xbox one does), they are gas and brake too; then the right stick
pushed right enters, and Back opens the map.

YOUR GARAGE, beside the start, holds every vehicle you own: pick the one to drive there.

Green holograms in the city are cash and light bulbs are tips. Each can be picked up once; the map counts them.

In a drag race, hold the revs in the green part of the bar until GO, then shift each time the bar reaches the green again.
A slide counts when it ends cleanly; hitting anything loses it at once.

## Benchmark

It drives the same ten scenes every time (about 50 seconds), the last ones in the raceway's hairpins and in the traffic on the highway's west side, and shows, for each one, the frame rate and the
average and longest CPU and graphics time in milliseconds. A frame has 33.3 ms. Graphics time covers the RSP and
RDP together, from the start of a frame until its last pixel. If it goes over budget the game lowers its detail by
itself; the frame counter (L) shows by how much.

The reference emulator runs the real RSP code but does not time how long the RDP takes to fill pixels, so its
graphics times are lower than a console's.

It is in the options, on the title screen and in the pause menu.
`make clean && make BENCH=1` builds a ROM that starts with the benchmark; one is in `builds/`.

What is still planned is in [TODO.md](TODO.md).

## Roofs, and places without a way out

A car can come down on every roof in the city that is low enough to reach, drive about there and drive off again. `TOPS` in `tools/gen_city.py` has the
height of each box's roof; a box that is not in it is a wall without end. `yards()` puts a flat roof over whatever is closed in between the houses.
`OVER` in `src/streets.c` has the tunnel and the freeway, which are not boxes. After any change to a map, its walls or its roofs run
`tools/check_stuck.c` (the command is at its top): it looks for places without a way back to the road, then sends thousands of cars through the map
at full throttle. It must say "0 spots without" and "0 went wrong".

## Building

1. libdragon: github.com/xenocide21/libdragon, branch `preview` at commit `73df9c6` or later, installed at `$N64_INST`. Since that commit the RSP
   waits until the CPU has handled the end of a picture before it gives the RDP the next one. Without that a PAL console stopped in the opening
   film; no emulator does. The Makefile refuses a libdragon that lacks it. An older checkout or another fork needs
   `git apply <this repo>/tools/libdragon-syncfull.patch` before `make install`; the fork as it is now has it already
2. Tiny3D: github.com/HailToDodongo/tiny3d (tested with commit `f81bd5b`), `make clean && make && make install` with the same `$N64_INST`, after libdragon: it has that code built in
3. `make`

`make TRAFFIC=20` changes the number of cars about. `make assets` rebuilds the city, the hillside, the highway, the airport, the raceway, the rally park, cars, textures, music and sounds from
the scripts in `tools/` (needs Python 3 with numpy and Pillow).

## Checking without a console

- `node tools/run.js <n64.js> street_racing_64.z64 <output folder> <script.json>` plays a ROM in NetCart's reference
  emulator with scripted input, saves screenshots and prints live numbers from the game. `OPX=<NetCart>/desktop/opx/host.js` gives it a
  gamepad on a virtual OPX, for the script's `opx` buttons.
- `python3 tools/gen_horns.py listen.wav` makes the horns from the recordings in `tools/horns`, which are in the public domain (CC0), by Joseph Sardin, [BigSoundBank](https://bigsoundbank.com),
  and a file with all of them to listen to.
- `tools/handling.c` measures the driving model on a PC:
  `cc -O2 -Isrc tools/handling.c src/car.c -lm -o handling && ./handling`

- `make DEFS="-DSPECIAL_AT=SP_RALLY"` puts that special event (`SP_...` in `src/contest.h`) right at the car, `99` all of them one after the other: leave
  a card with B for the next. With `-DSPECIAL_THERE` it opens where it belongs instead, as the Dirt Rally at the rally park. `tools/contestsim.c` runs the events on a PC and prints how they end
- `tools/copsim.c` runs whole police chases on a PC, in any area, with a robot that runs, rams, stops or hides, and prints how they end; its `spots` measures the
  room at every hiding spot. `make DEFS="-DCOPS_NOW"` starts a chase at once, `-DCOPS_NOW=5` with that many cars; with `-DAUTOPILOT` the computer drives
  away from them, with `-DCOPS_RAM=1` at them. Its `race` drives every street race of an area with the police about (`NOCOPS=1` without, to compare), its `park` leaves the car standing on the road and counts the patrols that hit it or drive in circles, its `flip` puts the player on the roof whenever they are near, and in the ROM `-DCOPS_AFTER=0 -DCOPS_EAR=2000` with `-DSTART_RACE` has every street race reported. The rules are in `src/police.c`, what one sees and hears in `src/police_show.c`; `CUTS` in `tools/gen_city.py`
  has the garages and alleys, `HIDES` in `tools/hill_plan.py` the forest tracks, `src/spots.h` the places at the airport
- `tools/derbysim.c` runs whole demolition derbies on a PC and prints how long they last, who wins and why
- `tools/racesim.c` runs every race on a PC with every vehicle and level of parts its tier allows and prints times, places
  and knocks into walls, racers and traffic, on any difficulty: run it before and after a change to how rivals drive; the command is at the top of the file. `tools/gen_races.py` makes the races.
  With `MEDALS=src/medal_table.h` it works out the times for the medals (about ten seconds): do that after adding races or changing how vehicles drive
- `tools/check_saves.c` loads a save of every older version and compares all that was in it: run it after any change to `src/save.h` or `ride_t`
- `tools/look_car.py` draws any vehicle with any parts on a PC. The parts are in `tools/car_parts.py`, the bodies in `tools/car_body.py`
- `python3 tools/check_car.py` and `python3 tools/check_world.py` look for see-through places in the vehicles and in the areas; run
  them after a change to a `tools/gen_*.py`
- `make DEFS="-DCINE_AT=29.5"` begins the opening film there; `-DNO_FILM` goes straight to the title
- `make DEFS="-DCHAPTER_AT=6 -DGOALS_MET=31"` starts in chapter 7 with its goals met and the boss waiting; `-DALWAYS_WIN` wins every race
- `make DEFS="-DSTART_AT=0 -DCASH=9000 -DREP=300 -DRIDE=4 -DAUTOPILOT"` starts at the first place on the map with that much money and
  rep, in vehicle 4, and lets the computer drive it in races. `-DTEXT_CHECK` notes every text that
  runs into another or off the screen, and `TEXTS=1 node tools/run.js` lists them at the end; `-DSPEED=60` with `-DSPOT` starts
  at 60 m/s, for crashes. `-DDUEL_ANYWHERE` offers a duel without finding the rival, `-DSTART_RACE=13 -DSKIP=1300` goes straight into a race, that far down the route. `-DSTART_PITS=.3f` starts an endurance race with that much tread and fuel. `-DSTART_PARTS=2` fits every part at level 2, and `-DHEAP` puts the memory in use (KB) in the fifteenth number `run.js` prints. `-DSTART_AIRPORT`, `-DSTART_HIGHWAY` and `-DSTART_HILLS` start in those areas, and `-DTOUR=60` stops at each of their roads for that many frames. `SRAM=file` makes `run.js` keep the save between runs.

## Release

`manual/build.py` makes the manual, `itch/package.sh` the downloads for Windows and Linux, `itch/cover.py` the cover.
[itch/PAGE.md](itch/PAGE.md) has the page's text and settings, and the steps for a new version. `tools/trailer` made the trailer.

## Where things are

`front.c` is the title, its menus, the Quickplay lobby and the pause menu, `special.c` the special events (when, where, their cards, what is won and lost) and `contest.c` the rules of their races, `derby.c` the demolition derby and its drivers, `derby_show.c` what is seen and heard of it, `bowl.c` the derbies on offer at its gate in the city, `cup.c` the Street Cup: its list, points and pay (`contest.c` picks the races), `pits.c` tires, fuel and pit stops, `pits_show.c` the crews and gauges, `enduro.c` the races on offer at the speedway's gate, `crew.py` the figures of the crew, `cine.c` the opening film and the demo races: a table of
shots with vehicles, cues and camera splines. `game.c` decides what is going on (city, map, shop, race, results), `race.c` has the events, their routes and the
rivals, `chapters.c` the campaign's chapters and bosses, `campaign.c` how far the player is, `garage.c` the vehicles and what each part does, `tune.c` the settings and profiles, `tuner.c` the tuning shop and the dyno, `shop.c` what is for sale and how it looks, `nav.c` finds
the way through the streets, `save.c` the profile, `ui.c` those screens and `hud.c` the dials. `streets.c` is the ground and the walls,
`track.c` the sections and layouts of the raceway and the rally park, `roads.c` the roads of the hillside, the highway and the airport, `sound.c` every sound, `gen_audio.py` and `gen_engines.py` what they are made of, `gen_hills.py` the hillside, `gen_rally.py` the rally park (`python3 tools/gen_rally.py plan.png` draws its plan), `gen_highway.py` and `highway_plan.py` the highway, `gen_airport.py` and `airport_plan.py` the airport, `gen_decals.py` the pictures among the decals (it needs scipy; `car_parts.py` lays them over the cars), `gen_drift.py` and `drift_plan.py` the drift grounds, `awards.c` the achievements, `world_map.py` the map of everything, `deck_plan.py` the bridge out of the city, and `tools/world.py` bakes them all. `streets.c`, `track.c`, `car.c`, `garage.c`,
`race.c`, `pits.c`, `chapters.c` and `nav.c` make no N64 calls, so they can be tested on a PC.

## Notes for whoever changes the renderer

- Finish every batch of triangles with a sync (`t3d_tri_draw_strip_and_sync`) before loading more vertices. Clipping
  swaps its code in over Tiny3D's vertex loader until the next sync; without it the RSP crashes near the camera.
- Call `t3d_init` before recording any block that contains Tiny3D commands.
- The RDP's colour sums wrap round above 1.5, so the car's reflection texture stays under half brightness.
- Free a recorded display list some frames after its last use (`hud_text` does), not with `rdpq_call_deferred`, and never call
  `rspq_wait` during the game: NetCart's emulator can count two signals from the RSP as one, so such calls never finish.
- With the kernel running, no CPU writes to the cartridge bus (`io_write`, `sram_detect`, `debugf` to an ISViewer): libdragon then
  sleeps until an interrupt that never comes. ares and a console hang on it, NetCart's emulator does not, so try a release in both.
- The same goes for NetCart's registers: `src/netcart.c` waits for the bus after every write.
- NetCart races (`src/netplay.c`): each console drives its own car and sends it 15 times a second; the others move it on in between.
  Raise `GAME_VER` there with any change to the packets, the races or how vehicles drive, so different versions do not meet.
  `make DEFS="-DAUTOPILOT -DNETCHECK"` drives by itself and also sends where it shows every car, to compare consoles.
  In the shared city one console runs the traffic and sends it to the others; when it leaves the city another takes over.
  `-DCITY_AT=0` begins a shared city at that place on the map, `-DGUESTS_RIDE=V_HAULMASTER` gives the guests that vehicle.
- Music is made at the mixer's own rate and played sample for sample; resampling folds cymbals into hiss.
- `kernel_init` is there for a reason: waiting then happens in an idle loop that emulators skip, which makes the
  game about 13% cheaper to emulate.

## Credits

Fonts: Saira Stencil One and Silkscreen, both under the SIL Open Font License (texts in `assets/fonts`).
Horn recordings: Joseph Sardin, [BigSoundBank](https://bigsoundbank.com), in the public domain (CC0).
All car makes, brands and shops are invented.

## License

MIT, see [LICENSE](LICENSE). The fonts and the horn recordings named above are not covered by it; they keep their own terms.
