# Version history

Newest first. The pause screen shows the version you are playing. Every version's ROM is in `builds/` at the commit named.
Dates are US Pacific time.

## Version for computers 1.0 (2026-12-31): Windows, Linux and Mac, without an emulator

The same game as the N64's 1.0, compiled for computers (`pc/`). The ROM is unchanged.

- Any resolution, wide screens, 30 to 120 pictures a second, smooth edges, supersampling, or the N64's own look. A quality that fits is chosen by itself
- Mouse in the menus, keys to change, gamepads with analog pedals
- Recording, quick clips and a page for the videos
- NetCart: plays with the N64 version in NetCart Desktop, and saves go both ways

## 1.0 (2026-12-30, 64a2fc9): the full game

The first full release: the whole campaign, five places, 30 vehicles, ten shops, 352 races. It is 0.26.0, which was only a test version, with what its test found:

- **No more "Out of memory" on the way back to the title screen**, or anywhere else we could find. The lists of what to draw in the city took half a megabyte more
  than they needed, small texts lay scattered through what was left, and a piece at the end could never be used. All three are cured, and every change
  of scene now gives back what can be made again. The title has about nine times as much room for its logo as before, and a missing picture no longer stops the game
- **Decals stay off the sunroof, the glass roof, the open top and all carbon fibre**, on all thirty vehicles, from near and from afar. Racing stripes, too
- The dark frame of a sunroof no longer flickers through its glass
- The Reset button of a console could have crashed the game instead of restarting it

## 0.26.0 (2026-12-30, 935bcce): ten shops full of new parts, police in street races, and finishes that do not stop you

- **Your save comes along.** Money, rep, vehicles, parts, tunes and results from every version so far, 0.1 to 0.25, are carried over the first time you
  play. The old save stays where it was, so an older version of the game still finds it
- **Every body kit comes in five styles**: APEX, NOMAD, CLUBMAN, RAZOR and VAPOR for the street, TITAN, SHOGUN, LEVIATHAN, HYDRA and OVERLORD for the wide body.
  Front bumper, rear bumper and side skirts are also sold one by one, to mix as you like. The kits you own stay as they are
- **Wide bodies grow out of the car.** The fenders swell from the vehicle's own sides and run into its doors, bumpers and shoulders, a shape of its own for each of the
  five styles. Stripes, side intakes and opening doors follow them
- **Lamps that belong to the car.** Headlights and tail lights follow the body and run round its corners, every bumper ends right under them, and the glow of the
  brake lights sits on the lenses, however the car leans or hops
- **Rounder wheels and wheel arches** on every vehicle, and they stand on what is drawn under them: no more wheels sunk into the floors of parking garages, or cars hovering over the grass beside a race track
- **New parts for all thirty vehicles**: six hoods with vents, bulges, cowls and scoops, three roof scoops, mirrors, nine spoilers, eight designs of wheels, exhaust tips
  and side pipes, headlights and tail lights in four designs each, headlights in other colours (the light on the road changes, too), window visors, a
  sunroof, a glass roof and an open top
- **The title music has a steady beat**: drums and bass strike together, the melody keeps one pattern from bar to bar, and it is twice as long, with a tune in its second half.
  The title screen holds 30 frames a second with a car full of shop parts
- **Dressed-up cars cost far less time to draw**: what the body hides is left out, and in a hurry the wet road reflects a car without its shop parts
- **Smoother in heavy traffic**: cars far down the road are drawn with simple models, and when time is short small things in the distance give way sooner
- **Several dressed-up cars together run smoother**: the nearest two are drawn as ever, those further ahead with simpler fenders, decals and wheels. Online with friends this shows most
- Your car stereo no longer plays quietly under the title music
- **Seventeen new decals** at CHROMA: hot rod and ghost flames, lightning, a thunderstorm, tribal and tribal blades, claw marks, tiger, camo, splatter, a checkered
  flag, shattered glass, a circuit board, stars, breakers, scallops and halftone. They run along both sides, over the doors and wide fenders, and across the hood, roof and
  trunk of all thirty vehicles, in any decal colour. Rivals wear them, too
- **Carbon fibre** for the hood, trunk, spoiler, scoops, mirrors or the whole kit
- **Four new shops, inside buildings.** Drive in as into a parking garage: BLACKWEAVE (hoods, scoops, mirrors, carbon), DEEP DISH (wheels, tyres, exhausts),
  HIGH BEAM (lights) and LOW SOCIETY (hydraulics). They are on the city map. No house was torn down for them
- **Hydraulics** in three tiers, for 40, 160 and 400 rep. Stand still, hold Z and move the stick: BASIC goes up and down, INTERMEDIATE lifts either end or
  side, ADVANCED each corner, and R makes it hop
- **Doors, hoods and trunks open in photo mode**, on the D-pad (or L, with the D-pad layout), with seats, an engine and your stereo inside; D-pad right poses the hydraulics
- **In a shop the camera goes to what you are changing**, and the hood or the trunk opens for engine parts and stereos
- **Window tint shows**: darker glass that still catches the light, and two more colours
- **A cleaner picture**: the glow of headlights is no longer cut in half by the nose, grilles have clean edges, and the dot pattern on smooth surfaces is gone
- Rivals wear the new parts as well
- **Street races are against the law now.** That is every race at a hologram in the city, on the highway and on the hillside, rivals met in the traffic, the
  bosses, and the special events Highway Speed Run and Outrun
  - If a patrol is near when the race starts, the scanner says STREET RACE REPORTED, you gain some heat, and patrols come looking for you with lights and
    sirens. Once one of them sees you, the chase is on. If nobody finds you within about half a minute, they stand down
  - The chase goes on after the finish: lose them as always. If they catch you before the line, the race is lost and there is the usual small fine
- **A street race ends without stopping you.** You keep the wheel, your rivals drive on down the road, the traffic comes back, and place, prize and rep show
  for eight seconds at the right, under your cash. After a boss, the story goes on once that is gone and nobody is after you
- **No police at the legal races**, which end with the results as before: the raceway, the airport, the rally park, the drift grounds, the Rust Bowl, endurance
  races, sponsor races everywhere, the Street Cup and the other special events. None either in races for pink slips, time trials, Quickplay and online
- As before, the police leave newcomers alone for their first two races, and POLICE in the options switches them off
- The highway runs more smoothly with several police cars around you: the dotted way on the small map took too long to work out
- **Patrols drive like everybody else until they are after you.** They stop behind a car that stands in the road and wait, where they used to ram it, and go
  round it only once you are out of sight. They no longer drive in circles at a corner they had cut
- **Landing on your roof in a chase is dangerous now.** The red bar fills while you roll if a police car that is still on its wheels is right there; it used to
  empty instead. If they have crashed too, or are not close yet, you get away as before
- **A horn**, on the left stick pressed in (L3), with a controller on an OPX. They are made from recordings of real horns: one
  for each maker, air horns for the Haulmaster and the Ironside, an old ahooga for the Rancher, and the Parcel van's trumpet plays a tune
- The overpass at the bridge: at both ends a wall stuck out into the street and could be seen from one side only
- The benchmark has a tenth scene, HIGHWAY, IN TRAFFIC: the heaviest stretch of the ring, with a race and full traffic. The other nine are unchanged
- **Faster on a real console, by our estimate.** The graphics chip used to stand still some sixty times a picture, at every change of material. Those
  changes now travel with the triangles. In an emulator that times the console's chips the heavy scenes gain 1.5 to 4 frames a second
- Reflections, small things and the distance now grow by themselves where there is time to spare. The game had measured its own work wrongly and kept them at
  the least on a console
- Walls, houses and fences that turn their backs to you or stand beside the picture are no longer worked on, and neighbouring surfaces share their set-up:
  up to one more frame a second in the heavy scenes, by the same estimate. The picture is the same
- Rivals are put back on the route only after six seconds off it in one go, not whenever such moments had added up to that
- The benchmark cannot be started during a police chase any more

## 0.25.0 (2026-12-28, 44ad3ab): police, a rally park, endurance races, the Street Cup and time trials

- **Mudhound Rally Park**, on the hillside: the raceway's idea on dirt. Drive in through the timber gate and pick a sponsor's race
  - Twelve sections that open and close: jumps, a quarry, a ridge, switchbacks, a creek crossing and more, with eleven jumps in all. Ten layouts,
    circuits and point to point stages, some of them run both ways
  - 32 sponsored rallies, four for every class and tier, with a bonus for the first win like at the raceway. The park is in Quickplay, too
  - Loose ground: cars slide more and brake later, wheels throw up dust, and all-wheel drive helps
- **The Dirt Rally event is held at the park.** When it opens, the arrow leads you there, from the city by way of the bridge, and you have eight
  minutes. It comes only once the hillside is open, and more often while you are there
- **Speed traps on the highway.** One race for each class and tier, eight in all: alone against four traps, among the traffic, and the speeds they
  show are added up. They are open from the start, and in Quickplay too.
- **Time trials.** D-pad down at the hologram of a sprint, circuit or drag race drives it alone on empty roads, against times for bronze, silver and gold;
  in the lists of sponsor races it is Z. That makes 280 races. Drift races and speed traps already have scores to beat, and rivals in the traffic, bosses,
  derbies and special events have none
  - The times on the left go dark when they are gone. At the checkpoints you see how far you are ahead of your best run or behind it, if you drove that
    since switching on. The pause menu starts the run again
  - A time from the race itself counts as well, so the best times already in your save have their medals
  - A new medal pays a part of what a win pays: 10, 15 and 25 percent. The map shows the medals and counts them
  - Two achievements: AGAINST THE CLOCK and GOLD STANDARD
- **The Street Cup has a home of its own**: a hall with a golden cup as big as a house on its roof, one block north of YOUR GARAGE, and always open. Go in,
  pick which of your vehicles to enter, and one of three cups for its class and tier: bronze with three races, silver with four, gold with five.
  All of them against the same three rivals, all over the map, and each cup harder than the last
  - Points for every race: 10 for first and 5 for second, but **third costs 2 and fourth costs 5**. If two are level, the last race decides
  - First or second place in a cup opens the next one. Prizes go to the first three; the first win of each cup pays a bonus. A cup you have won has other
    races the next time
  - Giving up on the way ends the cup without a prize
- The Street Cup no longer turns up as a random special event, which leaves thirteen kinds. Cups won there before still count, and the goal in chapter 8
  is now to win any cup at the hall
- One more achievement, TROPHY CABINET, for all 24 cups
- **Endurance races on the airport's banked speedway.** They have a place of their own: a gate next to the track, open at any time. Sixteen
  sponsored races, a short one of about five minutes and a long one of about ten for every class and tier
  - **Tires wear and fuel burns.** Two gauges at the bottom of the screen show what is left. Worn tires slide, and an empty tank only crawls.
    Turns, slides and spinning wheels eat tread; the pedal and nitrous drink fuel
  - **A pit lane inside the straight, with a crew of your own.** They call you when it is time. Drive in, let go of the gas and the car stops at
    the gold light. Four new tires take about six seconds, a full tank eight: press the gas to leave early with less fuel. In the lane the
    car keeps to 80 km/h by itself
  - **The rivals stop, too,** each on a plan of its own, so who leads changes with the stops. Anyone can be lapped; once the winner is home,
    everybody finishes the lap they are on
  - They are in Quickplay as well, for who plays alone
- **The police.** Four patrol cars drive about wherever you are, and the maps show them. Speed or hit things where one can see you and the heat bar over the small
  map fills; when it is red they come after you, with lights and siren
  - **Getting away.** The heat stays up while anybody sees you. Out of sight it cools slowly, in a hiding spot rapidly, and when the bar is empty you got away
  - **Hiding spots** under small domes of light: four parking garages and eight alleys in the city, ten tracks into the trees on the hillside, ten places at the
    airport. The highway has none: get far ahead, take an exit, or fight. A dome only hides you once they lost sight of you, and rests for a while afterwards.
    During a chase the arrow and both maps show the spots
  - **Police cars can be knocked out.** It takes several hits. Yours count, and so do the walls and the traffic they are forced into. Your own car takes no damage.
    Another one comes after a few seconds: that is the time to hide
  - The longer it lasts, the more of them come, up to three on EASY and five on HARD and EXTREME. A patrol you pass on the way joins in
  - They make for where you are heading, call in cars ahead of you, and on the highway one in front closes the door
  - **The traffic makes way** for a siren and slows down
  - **A scanner** says when they have spotted you, when backup comes, when they lost you and when they see you again
  - Getting away pays rep, more for a longer chase and most for every police car knocked out. Being caught costs a small fine, never a car
  - They leave you alone in races, events, Quickplay and a shared city, and until you have driven two races. Shops and races are closed while they are after you
  - POLICE in the options turns them off
- The city is quicker to draw where many holograms stand, and so is the airfield away from its roads
- The stereo's music comes straight from the cartridge, which leaves more memory for the game
- **Roofs hold.** A car that flies off one of the city's hills onto a house, a shop, the Rust Bowl, the tunnel or the freeway lands on the roof, can drive
  about up there and drop back down to the street. Before, the tunnel's roof let cars through and the houses were invisible walls up to the sky
- The gaps between the houses are covered with roofs too, so no car can drop into one and be stuck
- **BACK ON THE ROAD in the pause menu**: puts you on the nearest road, at no cost. Whoever leaves the map gets there without asking, and whoever keeps
  pushing without moving is told about it
- The parking garage of the drift grounds: a fast car no longer gets through its outer walls or the wall of the spiral
- A sudden step in the ground no longer throws a car hundreds of metres up
- NetCart: this version does not meet 0.24.0 online, because the races differ. Saves carry over

## 0.24.0 (2026-12-26, bf3212d): special events, pink slips, a demolition derby and smarter rivals

- **Special events.** Every few minutes something is going on somewhere: a marker, an icon on the map, and a few minutes to get there. The first comes
  after about a minute of driving. Fourteen kinds:
  - **Midnight Highway Showdown**: four rear-wheel drive cars of B+ or better on the SR64 Express Way in heavy traffic, for pink slips. Win and one
    of the other three cars is yours, at random; now and then one of them is from tier S. Anything but first and your car is gone, and you go
    home in your first car, which can't enter. The game warns you twice before it starts, and this one is rare
  - **Street Cup**: three races against the same three rivals, 10, 6, 3 and 1 points, some for one kind of drivetrain only
  - **Drift or Die**: down the hillside for drift points, with rails that don't hold. Hit one hard where the ground falls away and you go over the
    edge: last place at once, and back to the top
  - **Quarter Mile Test**: reaction, 0-60, 0-100, eighth and quarter mile, with a light to wait for. Your records are kept
  - **Autocross**: cones through the parking garage, the container yard and other tight places. A cone costs a second, a missed gate two
  - **Outrun**: no route and no finish. Get in front and then far enough away; how far depends on the area
  - **Highway Speed Run**, **Dirt Rally** (all-wheel drive and heavy vehicles) and the **Demolition Derby** below
  - **Car Show** (three judges, a theme each night), **Dyno Contest**, **Courier Run**, **Near Miss Hunt**, and the **Barn Find**: a forgotten car
    somewhere near, and only "warmer" and "colder" to go by. Find it and it is yours
- **RIVAL PINK SLIPS in the options**, off by default: rivals in the traffic then race you for your car instead of money. Never in your first car.
  A card shows what is at stake before the race, and leaving the race is losing it
- **FWD, RWD and AWD.** Every vehicle has its drivetrain and drives like it; MOTOR ROW shows which
- **New steps for upgrades.** Your first car goes from C to C+, B and B+, the other Cs stop at B; a B goes to B+, A and A+, an A to A+, and an S to S+, where parts help
  less and less. An A at A+ still beats a B that got there, and the top exotic fully tuned stays the fastest of all
- 20 new achievements for the events, 67 in all, and one more goal in every chapter
- **A clear view over the car.** Tips, prompts and messages stand small in the top left corner, drift scores at the right, and the arrow is
  smaller and higher. In a race the countdown and calls moved up
- Traffic further off thins out a little sooner where there is a lot of it
- Saves carry over. A vehicle's tier can change with the new steps

### Rivals and difficulty

- **Rivals plan ahead.** Ten times a second each one weighs up eleven ways past everything on the road: the other racers, you, the traffic
  and the walls, by where all that will be when it gets there. If nothing is free it slows down behind the car instead of running into
  it. Knocked off the road it looks for a way round what stands between
- **DIFFICULTY in the options**, on the title screen and in the pause menu: EASY, NORMAL, HARD and EXTREME. It is about how rivals drive:
  how close they pass, how much room they leave you, whether they move over to keep you behind them, when they use nitrous, how good
  their start is in a drag race, how long they wait for you and how hard they come back. On EXTREME they lean on you
  - What they drive, the prizes and the rep are the same on every level. The scores to beat in drift and speed trap events do change
  - It counts from the next race. In a race over NetCart the console that leads the race decides, in a lobby the host
- Measured in thousands of races on a PC, NORMAL against 0.23.2: about half as many knocks between racers in the city, a third fewer at the
  raceway, half as many knocks into other cars on a full highway and fewer walls. NORMAL is about as hard to beat as before
- New traffic no longer appears right in front of a rival who is out of your sight
- Saves carry over and start on NORMAL. NetCart: this version does not meet earlier ones, as the rivals drive differently
- As fast as 0.23.2: 30 pictures a second in the benchmark, 29.7 in the hairpins

### Demolition derby

- **The Rust Bowl**, a dirt arena with stands, floodlights and a scrapyard. Eight vehicles of one class and tier in a ring of concrete
  barriers, until only one still runs
- Every vehicle has health and armor. Health comes from its weight and tier; armor from what kind of vehicle it is, body kits, wide wheels
  and suspension parts. Weight reduction makes a vehicle easier to break
- What a hit costs depends on how fast the two meet, how heavy the other one is, and where it lands: doors are weak, the tail takes the
  most, and whoever does the ramming loses less than whoever is rammed
- Damage shows and counts: ends are crushed, paint is scorched, at half health the engine smokes and loses power, near the end it burns
- Hiding does not work: 20 seconds without a hit bring a warning, 30 put you out
- The other seven pick targets, cut off their way, ram in reverse and back out for another run. How many go for you at once depends on the difficulty
- **The Rust Bowl has its own gate in the city**, in the block between REDLINE and YOUR GARAGE, with an icon on the map. It is always open:
  drive up and pick a derby, as at the raceway. There are four for every class and tier, each harder than the one before, 32 in all: OPENING NIGHT,
  SCRAPYARD SHUFFLE, METAL MAYHEM and KING OF THE BOWL. Finish in the top three to open the next. The first win of each pays a bonus, and
  the crowd pays for every car you wreck
- It still turns up as a special event now and then, and a win at the Rust Bowl counts where a chapter or an achievement asks for a derby
- In Quickplay it is the last entry under RACE, for one player
- Tyres hold less well on dirt, and throw up dust

### Controllers

- With an OPX (protocol 0.2, NetCart Desktop 0.5.0), the game knows which controller is in use and names its buttons as they are printed
  on it, in every hint and on the CONTROLS page: CROSS, R2 and OPTIONS on a PlayStation 5 controller, ZR and PLUS on a Switch one, WHITE and
  BLACK on an original Xbox one, MENU on an Xbox One. Controllers that OPX does not know are named like an Xbox 360's, as before
- On Nintendo's controllers A chooses and B goes back in menus, where those letters are on them
- The CONTROLS page no longer says "by pressure" for triggers that are only on or off
- Without an OPX the hints are as they were
- NetCart: a Quickplay sprint, a drift race and a race in a shared city, each with two linked consoles in the emulator, ended with the same
  places and times on both

## 0.23.2 (2026-12-26, 13c8fdb): analog pedals and rumble through an OPX

- With an Orion Peripheral Expansion (OPX, github.com/xenocide21/Orion-Peripheral-Expansion) in the EXT port, the game changes to a
  layout of its own for the first controller on it: gas on the right trigger, brake on the left one, as far as they are pulled. LB is the
  handbrake, and the shift in drag races; RB is nitrous, A goes into places and challenges rivals, X or Back opens the map, Y is the
  camera, B looks back. In menus A and B are A and B. The hints on the screen name these buttons
- On controllers whose buttons measure pressure, A and X are pedals as well, by how hard they are pressed. There the right stick goes into
  places and Back opens the map. Pressure is never made up for the others
- Steering reads the stick's full resolution
- Rumble: crashes, landings, slides and nitrous
- The pause menu's CONTROLS page shows this layout, the controller's name, and how far gas and brake are down
- The tip about getting back on the route named a button that does not do it
- **How to use it:** NetCart Desktop 0.4.0 has a virtual OPX; choose it in the launcher. There is no OPX hardware yet
- Without an OPX, and with a normal controller next to one, nothing changes. Same driving, same saves, and NetCart meets 0.22.1 to 0.23.1
- As fast as 0.23.1: 30 pictures a second in the benchmark, 29.6 in the hairpins, with and without an OPX.
  Reading it takes at most 0.2 of the 33 ms a picture has
- Played with a real Xbox 360 controller through NetCart Desktop: the triggers work well. Buttons that measure pressure (original Xbox
  controllers) are tested with pretend controllers only. Steering wheels are not supported yet

## 0.23.1 (2026-12-26, dd044e4): runs on a real Nintendo 64

- A player ran hardware test 2 on a PAL N64, thank you! The film stopped in every part but two: without sound, and with each picture
  finished before the next one begins. So the scene is not to blame: with sound on, the console's graphics chip could be given
  the next picture before it was through with the last one, and then it stops for good
- The library that hands over the pictures now waits until the last one is certainly finished, in races as well
  (tools/libdragon-syncfull.patch), and the film draws one picture at a time
- **Confirmed on a real console:** the same player's PAL N64 with a SummerCart64 now plays the opening film to its end. A third
  hardware test, with only the library's change, came back all OK as well
- A console that skips the film since it stopped there tries it once more with this version
- NetCart: 0.23.1 also meets 0.22.1 to 0.23.0

## 0.23.0 (2026-12-26, 6e58d2d): drive with the D-pad, new engine sounds

- **Two controller layouts**, in the options at the title and in the pause menu, and on the pause menu's CONTROLS page. STANDARD is as
  before. D-PAD steers with the D-pad and makes L a second Z: handbrake, and shift up in drag races. A tap is a small correction,
  holding it gives full lock. The stick still steers too. A player asked for this on YouTube, thank you
- The stereo and the frame counter can also be switched in the pause menu's options, as the D-pad layout uses their buttons
- All nine engines sound new. They are worked out from each cylinder's exhaust pulse on its way through its own pipes, with intake and
  gas noise, and measured against recordings of real cars. Each has four loops now, at revs of its own, instead of three
- The turbo: a whistle that rises and gets deeper with a bigger turbo, a soft pssh at level 1, a blow-off valve at level 2 and a flutter
  that slows down at level 3
- **Real consoles, still open:** players reported that the opening film freezes a real N64, and found that START gets past it.
  Thank you for that! A first test ROM showed that it stops just after the film cuts to the garage. The cause is not known yet.
  A second one, `builds/street_racer_64_hardware_test_2.z64`, takes that scene apart; the itch.io page says how to run it
- Until it is cured: a console that stopped in the film once goes straight to the title from then on, also after an update
- Saves carry on. NetCart: 0.23.0 also meets 0.22.1 to 0.22.3
- Uses 55 KB less memory than before; the benchmark is as fast as it was

## 0.22.3 (2026-12-25, 20c1e4a): playable on consoles that stop in the opening film

- The change in 0.22.2 did not cure the freeze: a player's PAL N64 now starts the opening film but still stops somewhere in it.
  The cause is not known yet
- When the console's graphics chip stops, the game now says so in plain words, with a short line to send us. If it was in the
  opening film, that is noted on the save chip, and from the next start on the game goes straight to the title, without holding
  START. Saved games are not touched. Each new version tries the film again
- NetCart: 0.22.3 also meets 0.22.1 and 0.22.2

## 0.22.2 (2026-12-25, d1a1a10): the opening film on a real console

- The opening film is drawn in a different way. Players reported that it freezes a real N64, and that pressing START before it
  gets round that. What only the film did is gone: it no longer limits drawing to the picture between its black bars, and paints
  the bars over it instead. Not confirmed on a console yet
- NetCart: 0.22.2 also meets 0.22.1

## 0.22.1 (2026-12-25, 832a24c): barriers in the stadium

- The stadium has barriers now, set up differently for each of its six races: tight lanes, rings and hairpins instead of one open floor.
  They are solid, and hitting one costs you the slide you are in
- Bull in the Ring has a new, longer route, so its targets are higher
- You can no longer drive through the stands on the south side of the stadium
- Tight rings on the drift grounds: the race no longer skips ahead where a route crosses itself
- NetCart: 0.22.1 only meets 0.22.1

## 0.22.0 (2026-12-25, 2570f99): built for drifting

- Three new places made for drifting: a parking garage with four levels, ramps and a spiral, a drift stadium with grandstands and
  screens, and a container yard. Every drift event of the city is on them now, each with a route of its own, and so is the first
  drift boss. The events have new names and targets, so their best scores start again; your wins stay
- Achievements: 47 of them in five groups, most in four steps, 183 steps in all, from the title and the pause menu. Every step
  pays a little cash and rep. What your save already holds counts at once, the rest starts from zero
- 64 new sponsor races: Summit Clubhouse on the hillside and VIP Lounge at the airport have four for every class and tier, with
  bonuses and deals like the raceway
- Rivals spend their money, too: with every chapter you win they bring more upgrades, up to the limit of the race's tier
- Rep comes slower: a race you have won before pays a quarter of its rep, a rival in the traffic half. Vehicles of tier A
  open at 600 to 880 rep, tier S at 1,400 to 2,000, the best parts at 200. You keep the rep you have and all that you own
- Saves of older versions go on as they are. NetCart: 0.22.0 only meets 0.22.0

## 0.21.0 (2026-12-25, bdee266): heavy crashes

- Heavy crashes: ram somebody at a crazy speed, or slam straight into a wall at more than about 115 km/h, and the car is thrown about,
  the hardest ones roll it over once or twice. You see it from outside, in slow motion at first, and have no control until it is
  back on its wheels, about two seconds of the race later. Rivals wreck the same way. Taps, brushing a car and scraping along a wall
  are as before. Over NetCart there is no slow motion, because the others drive on, and everyone sees the car roll
- Photo mode in the pause menu: a camera that flies about freely near your car, with zoom and without a HUD
- Every shop in the city stands on level ground with a level lot, and banks lead up or down to the streets around it. The dyno and the
  car on it at DIALED IN sit flat now
- The hillside end of the bridge has a floor on both sides of the road, up to the barriers
- The two corners of the ring road at the bay had a gap beside the corner building that led behind the houses, where there was no floor
- Dyno: no reflection of the car through the platform, the fan no longer gets in front of the camera, and the legend of the result is
  readable
- Texts that ran into each other: hints and reward notes in the shops, and the benchmark's own
- The benchmark moved from the pause menu into the options, which the title screen has too
- All players need this version

## 0.20.1 (2026-12-25, b40c993): shops no longer crash

- Pressing C right at a shop while still rolling could crash the game ("Floating point integer cast overflow"): if the car left the
  hologram before the screen was black, the game no longer knew which shop it was. It now remembers the one you chose
- Saves are not affected. Plays with 0.20.0 over NetCart

## 0.20.0 (2026-12-24, d0505b8): real sizes

- Collisions: every vehicle has its own real width and length, and a street kit or wide body adds to it. Before, all 30 bumped as one
  and the same size, so wide cars and trucks went into each other. The same goes for traffic, for walls and for other players
- Front fenders reach over the outer edge of the tires: the IMPERATORE, and also the TEMPESTA, COMET, FRECCIA and RAIJIN, where the
  gap was small
- See-through places closed in all areas: the underside of the city's freeway, backs of billboards and boards, building fronts above
  the ground, the airliners, the grandstands, the highway's parapets, and missing ground at the airport, the raceway and the highway
- `tools/check_world.py` looks for such places from 12,000 spots in every area. What it still finds are hairline cracks at road edges
- Vehicles' models are loaded when one comes near. About 600 KB of memory are free at the worst moment, 200 before
- Rivals that get wedged after a crash find their way out: they back off farther each time and turn another way
- All players need this version

## 0.19.2 (2026-12-24, ff8c951): solid cars

- All 30 vehicles are closed from below: a black floor from sill to sill, real wheel arches, and axles under the high ones
- Tires: their tread was inside out and never drawn, so one saw through them. They also have a side towards the car now
- Body kits, wings and mirrors have an underside, wide-body arches a back, and scoops sit on the body of every vehicle
- Closed the slits under some cabins and along the front and rear edge of the roofs
- `tools/check_car.py` looks at every vehicle and kit from 48 sides and finds such holes: about 14 percent of a vehicle before, less
  than 0.2 now. The models take no more memory than before
- Plays with 0.19.1 over NetCart

## 0.19.1 (2026-12-24, 0655660): nobody gets thrown out

- NetCart: when the connection breaks in a race, you finish it, against bots in the cars of the others, and get what you win. Before,
  Quickplay sent you straight back to the menu. In the campaign you drive on alone after it
- NetCart: a player who leaves a race, or is not heard of for two seconds, gets a bot at the wheel, and you are told. Who comes back
  gets the car back
- NetCart: a race starts and keeps its clock when the one who set it up has gone
- Fixed: the tunnel by DIALED IN had no walls or roof on the outside
- All players need this version
- The first version for itch.io, with a manual (`manual/`). The game is the same as in the commit above

## 0.19.0 (2026-12-24, 270868e): roads to earn

- The HILLSIDE opens when you beat KIRA, the boss of chapter 2, and the AIRPORT when you beat ENZA, the boss of chapter 5. Until then
  a red fence of light stands across the bridge and the airport's gate. The highway is open from the start, and Quickplay has every race
- The map, the whole map and the campaign's pages show what is still closed and who opens it
- Races ask for more rep in every tier: up to 160 in C, 400 in B, 900 in A and 1,600 in S. Some races in every tier are always
  open, and so are the races your chapter asks for
- In a shared city over NetCart everyone can go where the host can
- Older saves keep working, wins and all; an area can be closed again until its boss is beaten. All players need this version

## 0.18.0 (2026-12-24, ec91d75): the airport

- A fourth area: the AIRPORT, through the gate in the north of the highway, which is open now. A main runway, a drag strip on the
  second runway, a banked speedway with grandstands and a road course inside, taxiways past the parked airliners, a terminal, hangars
  you can drive through, and a road along the fence. Now and then an airliner comes in low over the runway
- Forty new races there, five for each class and tier: quarter mile and half mile drag races, 500s on the speedway, road courses, and
  a new kind, SPEED TRAPS: alone and flat out, and the speeds the traps show are added up
- THE WHOLE MAP: press Z on the map to see all areas joined at their gates, where you are, and how many races you have won in each
- Much faster: the processor no longer waits for the graphics chip while it draws. Its work for a picture is about halved, and races
  with four cars and the raceway's hairpins are back at 30 pictures a second
- Quickplay, the map and NetCart know the airport as well
- Older saves keep working. All players need this version

## 0.17.0 (2026-12-24, 04d1cef): the highway

- A third area: the HIGHWAY, a five kilometer ring around the city with three lanes each way, on-ramps and off-ramps, a tunnel
  through the hill, a stretch along the bay, and the skyline in the middle
- Two ways between it and the city, one close to the bridge and one on the other side of town. Look for the HIGHWAY signs at the edge
  of the city. You keep your speed. The gate to the airport stands too, but is still closed
- Forty new races on it, five for each class and tier: long sprints and laps around the whole ring, among fast traffic
- Quickplay, the map and NetCart know the highway as well
- The bridge: the rails join up at both ends, and the houses there stand on the ground
- Fixed: a crash that could leave some builds black at the start in ares and the ares core, depending on nothing but luck
- More memory left after the opening film
- Older saves keep working. All players need this version

## 0.16.0 (2026-12-24, e6d6ce9): over the bridge, the hillside

- A second area: the HILLSIDE, a neighborhood of timbered houses with an old town in the middle, switchbacks up the slopes, wide
  curves round the outside and narrow lanes in between
- A real bridge takes you there. It starts two blocks inside the city, passes over the next street and the ring road and goes out
  over the bay; a ramp at the edge of the city loops up to it from the ring road. You keep your speed when the area changes
- Forty new races on the hillside, five for each class and tier: sprints, circuits and drift. They count for chapter goals, and
  Quickplay and NetCart have them too
- Six new shops, the HILLSIDE GARAGE, 24 more cash holograms, and rivals of its own in the traffic
- NetCart campaign: players can be in different areas; each area has its own traffic, and you see everybody who is in yours
- Only the area you are in is in memory. The map shows the area you are in, with the way to the bridge
- Everything is open for now; the hillside gets locked behind the campaign later
- Older saves are taken over. All players need this version

## 0.15.0 (2026-12-24, 8c8bf95): the campaign together, and SAVE GAME

- NetCart campaign: the host picks CAMPAIGN on the players' page, and everyone drives in the host's city, each from their own save:
  own vehicles, money, rep, chapter, garage and shops
- You see each other everywhere in the city, with names over the cars and markers on the maps, in the same traffic
- Meet at a race marker or at the raceway, and C RIGHT asks the others there to race. They join or say no; bots fill the grid
- If everybody's vehicle is of the race's class and tier, it is for money and rep, and each player is paid into their own save. Any
  other mix can still race: that is a FRIENDLY RACE, for fun only
- Stories, rivals and bosses stay your own. Nobody's pause stops the others; in a menu your car rolls to a stop
- If the host leaves or the connection drops, you drive on alone and keep everything
- SAVE GAME in the pause menu. The game still saves by itself after races, purchases, finds and deals, and now also when you go to
  the title screen
- All players need this version

## 0.14.0 (2026-12-24, 72e83a2): racing together

- With a NetCart plugged in, the title menu has NETCART: host a game or find one, up to four players
- The host picks the race, everyone picks a stock vehicle in a colour of their own, and bots take the empty places
- The countdown waits until every console is ready. All consoles agree on places and times
- Each player's NetCart name hovers over their car, and is on the board and the results
- Leave a race and your car drives on without you. Pausing does not stop the others
- In a drift event everyone slides at once, for points; cars pass through each other so nobody can spoil a drift
- No everyday traffic in NetCart races yet
- Without a NetCart nothing changes

## 0.13.2 (2026-12-24, 781c82c): memory

- Out of memory at the first nitrous after watching the whole opening film, for example in the benchmark: fixed. 0.13.1 kept a second
  copy of the blur for the film's black bars

## 0.13.1 (2026-12-24, 9551e2a): lighter film, clean music, runs in ares

- Starts in ares. It used to hang on a black screen there, and probably would have on a console: libdragon's kernel slept through a
  wait for the cartridge that no interrupt ends
- The opening film is much lighter to emulate, by a third to a half in the heavy scenes: real black bars instead of painted ones,
  and the city is drawn only as far as each shot needs
- The static behind the title music and the film's music is gone: the music now plays at exactly the rate the game mixes at
- Options: the label of the effects volume no longer runs into its bars

## 0.13.0 (2026-12-24, a07a055): After Midnight

- The game is called Street Racer 64
- Opening film: 75 seconds, played live by the game with its own cars, streets and physics, to its own music. START skips it
- Title screen. Leave it alone for 30 seconds and it shows three races, then the film again
- Title menu: continue, new game (asks before it replaces a save), Quickplay, options
- Quickplay: pick class, tier, race and a stock vehicle from a menu, race, and come back to the lobby. It never touches your save
- Options: music, engines and effects, km/h or mph. The pause menu has them too, and a way back to the title
- New in the city, and all of it can be driven: a tunnel, an elevated freeway and a suspension bridge along the bay
- Rain showers pass over the city
- The boost gauge moved to the bottom of the rev counter. Sparks fall like sparks
- The roller doors in the garage no longer flicker
- When a chapter asks for wins, there is always a race open that counts: lose one and it stays open, and the next opens early if
  the chapter needs it, whatever your rep
- Saves from every earlier version still load

## 0.12.0 (2026-12-24, 3f8ae1e): the campaign

- Eight chapters, each with a crew, an emblem, four or five goals and a boss. The goals ask for all of it: races of every kind,
  parts, looks, sound, driver rank, a heavy vehicle, an A+ build
- Meet the goals and the boss waits in the city under a crown. Bosses race in a vehicle of your class and tier, and get harder.
  Three of them put a vehicle on the line
- One sponsor deal a chapter: sign with R at the raceway, then win that race for 2 to 3 times the prize. Later chapters want to see looks first
- Rivals in the traffic belong to the chapter's crew
- The city map opens the campaign page with R. Races won in older saves count towards the goals

## 0.11.0 (2026-12-24, 4e213ea): races for every class and tier

- What you drive decides which races are in the city. Street and heavy class each have sets for tiers C, B, A and S: 80 city races
  (sprints, circuits, drags, drifts) and 32 sponsor races, of which you see ten and four at a time
- Rivals in races and in the traffic are always of your class and tier
- Parts move a vehicle up a tier: C to B, B to A. A and S earn a plus. The TENSHI can get to B+. The parts shop warns before a part does it
- Eighth-mile drag races
- Nine engine sounds: 4-cylinder, boxer, rotary, V8, 6-cylinder, V10, V12, V-twin and diesel. Hold R at the dealer or in your garage to hear one
- With a turbo: a boost gauge beside the rev counter, its whistle, and the blow-off valve when you lift or shift
- Results of races from older saves are kept

## 0.10.0 (2026-12-24, d9f22f6): your garage

- A garage of your own beside the start. Inside is a hall with room for all thirty vehicles: every one you own stands there as you built it
- Look along the row, see how each one compares, take one and drive out in it
- The Gallucci cockerel hangs on its walls

## 0.9.0 (2026-12-24, 582b045): things to find

- 48 cash holograms in the city: 36 along the streets, 12 worth more and harder to spot. A bonus for the last one
- 24 tips as light bulb holograms, the most useful ones near the start
- Each is there once: drive over it and it is gone for good, also after switching off. Saves of 0.7.0 and 0.8.0 carry on
- The city map shows how many you have found

## 0.8.0 (2026-12-23, 290a055): thirty vehicles

- Twenty new vehicles, thirty in all, from ten makers with their own badges, Gallucci of Italy among them
- Five classes (cars, light trucks, medium trucks, SUVs, exotics), each with tiers C, B, A and S. S is hardly quicker than A and costs a fortune
- The dealer lists one class at a time. Races up to the middle of the game are closed to the highest tiers
- The T3 three-wheeler is an exotic now and races in the street class; the S4 is now called N40
- Racers park after the finish instead of driving in circles
- A rival's car no longer shows its inside when it stops on top of the camera
- More kinds of vehicles in the traffic

## 0.7.0 (2026-12-23, 0f8a890): tuning shop and dyno

- New shop DIALED IN: AUTO, STREET, CIRCUIT, SPRINT, DRAG and DRIFT setups, and a CUSTOM one saved with each vehicle
- 23 settings for suspension, brakes, engine, turbo, gears and nitrous; better parts open more of them
- ABS and traction control, from brake levels 2 and 3, each can be switched off
- Dyno with your vehicle on the rollers, a live power and torque graph and a results sheet
- Fixed: "Out of memory" crash after some minutes of racing. Text that had left the screen was never freed
- Older saves are carried over
- The pause screen shows the version

## 0.6.0 (2026-12-23, 1bc6fc8): the raceway

- One racetrack whose sections open and close: seven layouts, eight sponsor races, a bonus for each first win
- The benchmark has a ninth scene in the hairpins
- Known fault: runs out of memory after some minutes of racing (fixed in 0.7.0)

## 0.5.0 (2026-12-23, 8520303): hills

- The city rises 46 m; vehicles climb, leap and land

## 0.4.1 (2026-12-23, d44e753): drifting

- Turning alone no longer starts a drift; tighter turning
- Any impact drops the drift score at once

## 0.4.0 (2026-12-23, da3f2ab): vehicles, shops and rivals

- Ten vehicles, five shops, twelve races of five kinds, rivals in the traffic, traffic lights, rep and driver rank

## 0.3.2 (2026-12-23, dcfba55)

- Fixed: high-pitched pops in looping sounds

## 0.3.1 (2026-12-23, f9ba983)

- Races take less time per frame
- Fixed: the benchmark ROM stayed black

## 0.3.0 (2026-12-23, 2611587): races

- Sprint races, rivals, the city map with an arrow, the performance shop and saving

## 0.2.0 (2026-12-23, 919323a)

- A ROM that starts with the benchmark; lighter to emulate; steadier camera against walls
- Fixed: the minimap missed two of the ring roads

## 0.1.0 (2026-12-23, 43111db): driving prototype

- One car, a night city with traffic, drifting and nitrous
