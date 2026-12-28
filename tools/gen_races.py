#!/usr/bin/env python3
"""Makes src/race_table.h: every race of the city, the raceway, the hillside, the highway and the airport. Two classes of four tiers, eight sets; a set is ten races
in the city (three sprints, three circuits, two drags, two drifts) and four sponsors' races. The game shows the set of the
vehicle being driven. Names and a few routes are written here; the other routes are looked for, by the same dice each time.
tools/racesim.c drives them all: put a route that gives trouble in AGAIN to have another one looked for."""
import math, os, random, re

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
XS = [-400, -285, -140, 0, 120, 255, 380]; ZS = [-340, -225, -110, 20, 145, 250, 350]
SETS = [("STREET", t) for t in "CBAS"] + [("HEAVY", t) for t in "CBAS"]
VEH = {("STREET", "C"): "TENSHI NORDEN GRILLO TANUKI ESTATE RANCHER WASP", ("STREET", "B"): "OUTLAW ARASHI N60 RIDGEBACK FRECCIA", ("STREET", "A"): "RONIN VIGILANTE KOMET COPPERHEAD COMET TEMPESTA", ("STREET", "S"): "RAIJIN SANDSTORM IMPERATORE",
       ("HEAVY", "C"): "PARCEL TERRANE", ("HEAVY", "B"): "HAULMASTER YAMA SIDEWINDER", ("HEAVY", "A"): "KURIER GIPFEL", ("HEAVY", "S"): "IRONSIDE MASTINO"}
# how hard each of a set's ten races is, 0 to 1
SLOTS = [("SPRINT", 0), ("SPRINT", .4), ("SPRINT", .8), ("CIRCUIT", .1), ("CIRCUIT", .5), ("CIRCUIT", .9), ("DRAG", .15), ("DRAG", .65), ("DRIFT", .2), ("DRIFT", .7)]
NAMES = {
    ("STREET", "C"): "DOWNTOWN DASH|RING RUNNER|SIDE STREET SCRAMBLE|MARKET LOOP|NOODLE ROW LAPS|STATION SQUARE|AVENUE QUARTER|HARBOUR EIGHTH|HARBOUR SLIDE|BACK ALLEY SWING",
    ("STREET", "B"): "MIDNIGHT EXPRESS|UPTOWN BOLT|NEON ZIGZAG|ARCADE LAPS|SKYLINE LOOP|THREE HILLS|SOUTHBOUND QUARTER|NORTH RING EIGHTH|HILLSIDE SLIDE|NEON SLIDE",
    ("STREET", "A"): "GLASS TOWER RUN|CREST TO COAST|NIGHT COURIER|HIGH STREET LAPS|GRAND LOOP|FOUR CORNERS|TOP END|WEST RING EIGHTH|SUMMIT SWING|SERPENT STREET",
    ("STREET", "S"): "THE LONG WAY DOWN|CITY LIMITS|LAST TRAIN HOME|CROWN CIRCUIT|HALO LAPS|KINGMAKER|MILLION DOLLAR MILE|EAST RING EIGHTH|SILK AND SMOKE|SHOWSTOPPER",
    ("HEAVY", "C"): "HEAVY HAUL|LOADING BAY RUN|NIGHT SHIFT|DEPOT LAPS|DELIVERY ROUND|WAREHOUSE LOOP|TONNAGE|DOCKSIDE EIGHTH|LOOSE LOAD|FORKLIFT TANGO",
    ("HEAVY", "B"): "FREIGHT TRAIN|HILL CLIMBER|OVERTIME|BIG RIG RING|QUARRY LAPS|ROADWORKS|HEAVYWEIGHT QUARTER|BALLAST EIGHTH|MUD AND NEON|SWINGING TAILGATE",
    ("HEAVY", "A"): "STEEL PARADE|MOUNTAIN MOVER|BLACK CONVOY|FOUNDRY LAPS|HAMMER LOOP|IRON CROWN|FULL BOOST QUARTER|RAMPART EIGHTH|BULL IN THE CITY|AVALANCHE",
    ("HEAVY", "S"): "COLOSSUS|SKYFALL FREIGHT|THE LAST HAUL|TITAN CIRCUIT|GOLIATH LAPS|KING OF THE HILL|THUNDER QUARTER|LEVIATHAN EIGHTH|WRECKING BALLET|EARTHQUAKE"}
# the drift races of the city are run on the drift grounds (tools/drift_plan.py): what each was called before, is called now, and its route. In the city is only the place to enter it
GROUNDS = {"HARBOUR SLIDE": "HARBOUR SLIDE:HARBOUR", "BACK ALLEY SWING": "GROUND FLOOR SWING:GROUND_FLOOR", "HILLSIDE SLIDE": "TICKET TO SLIDE:TICKET", "NEON SLIDE": "NEON SLIDE:CENTRE_RING", "SUMMIT SWING": "ROOFTOP SWING:ROOFTOP", "SERPENT STREET": "SERPENT STACKS:SERPENT_STACKS",
           "SILK AND SMOKE": "SILK AND SMOKE:SNAKE_PIT", "SHOWSTOPPER": "SHOWSTOPPER:SHOWSTOPPER", "LOOSE LOAD": "LOOSE LOAD:LOOSE_LOAD", "FORKLIFT TANGO": "FORKLIFT TANGO:FORKLIFT", "MUD AND NEON": "MUD AND NEON:BIG_OVAL", "SWINGING TAILGATE": "SWINGING TAILGATE:EIGHTS",
           "BULL IN THE CITY": "BULL IN THE RING:RODEO", "AVALANCHE": "AVALANCHE:AVALANCHE", "WRECKING BALLET": "WRECKING BALLET:BALLET", "EARTHQUAKE": "EARTHQUAKE:EARTHQUAKE"}
_l = open(ROOT + "/src/drift_line.h").read(); _f = [int(v) for v in re.search(r"DRIFT_FROM\[\] = \{ ([^}]*)\}", _l)[1].split(",")]; METRES = {n[3:]: (_f[k + 1] - _f[k] - 1) * 4 for k, n in enumerate(re.findall(r"DL_\w+", open(ROOT + "/src/drift_names.h").read()))}
PER_METRE = {"C": 1.9, "B": 2.2, "A": 2.6, "S": 3.0}            # what the best rival makes of a metre there
# junctions: where it starts, turns and ends; a circuit's corners, from the first after the line
FIXED = {"DOWNTOWN DASH": [(3, 4), (3, 2), (1, 2), (1, 5), (4, 5)], "RING RUNNER": [(0, 5), (0, 0), (6, 0), (6, 4)], "NEON ZIGZAG": [(5, 5), (5, 4), (3, 4), (3, 2), (2, 2), (2, 1), (5, 1)],
         "MARKET LOOP": [(1, 2), (3, 2), (3, 4), (1, 4)], "GRAND LOOP": [(4, 2), (6, 2), (6, 5), (4, 5)], "HEAVY HAUL": [(5, 2), (5, 0), (2, 0), (2, 3)], "BIG RIG RING": [(0, 1), (0, 4), (2, 4), (2, 1)],
         "HARBOUR SLIDE": [(4, 6), (2, 6), (2, 5), (1, 5), (1, 4), (3, 4), (3, 3), (1, 3)], "NEON SLIDE": [(4, 3), (4, 4), (5, 4), (5, 3), (3, 3), (3, 2), (4, 2), (4, 0)],
         "AVENUE QUARTER": [(3, 6), (3, 0)], "SOUTHBOUND QUARTER": [(3, 0), (3, 6)], "TOP END": [(0, 3), (6, 3)], "MILLION DOLLAR MILE": [(6, 3), (0, 3)], "TONNAGE": [(6, 3), (0, 3)], "HEAVYWEIGHT QUARTER": [(0, 3), (6, 3)], "FULL BOOST QUARTER": [(6, 3), (0, 3)], "THUNDER QUARTER": [(0, 3), (6, 3)],
         "HARBOUR EIGHTH": [(5, 6), (1, 6)], "NORTH RING EIGHTH": [(1, 0), (5, 0)], "WEST RING EIGHTH": [(0, 5), (0, 1)], "EAST RING EIGHTH": [(6, 5), (6, 1)], "DOCKSIDE EIGHTH": [(1, 6), (5, 6)], "BALLAST EIGHTH": [(6, 1), (6, 5)], "RAMPART EIGHTH": [(5, 0), (1, 0)], "LEVIATHAN EIGHTH": [(0, 1), (0, 5)]}
AGAIN = {"STATION SQUARE": 1, "THREE HILLS": 1, "HIGH STREET LAPS": 1, "QUARRY LAPS": 1, "HAMMER LOOP": 2, "FOUR CORNERS": 1, "MOUNTAIN MOVER": 1}                              # name: how many routes to pass over
RIVALS = "VEGA ROOK DELTA NOVA KNOX SABLE JINX ONYX BLAZE PIKE WREN MOSS ACE RAVEN DUKE BOLT TORCH HEX VAPOR GHOST ZERO COLT IVY RUSH ENZA MARCO LUCA MIRA KENJI HANA OTTO GRETA DASH FOXX REMY SOL".split()
BRUTES = "TANK OAK BRICK MASON GRIT STONE ANVIL DOZER TITAN BRUNO MAMMOTH BERTHA DIESEL BOULDER HILDA CRANE MOOSE RHINO".split(); DRIFTERS = "KIRA TAO LUX SAGE MIKO SUKI REN YUKI JIN KAI".split()
SPONSORS = {                            # name, type, layout, laps
    ("STREET", "C"): [("BRISKO COLA CUP", "CIRCUIT", "CLUB", 2), ("KUROGAI TIRE SLIDE", "DRIFT", "SWITCHBACK", 1), ("KIKO SNACKS SPRINT", "CIRCUIT", "HILL", 1), ("MAGPIE MOBILE TROPHY", "CIRCUIT", "TOUR", 2)],
    ("STREET", "B"): [("ZENKA AUDIO NIGHT", "CIRCUIT", "HILL", 2), ("PIXELHAUS DRIFT SHOW", "DRIFT", "CLUB", 1), ("GRIPWORKS CHALLENGE", "CIRCUIT", "SWITCHBACK", 2), ("HEXALUBE OIL CUP", "CIRCUIT", "HILL_BACK", 2)],
    ("STREET", "A"): [("NITRONIX 200", "CIRCUIT", "HILL_BACK", 2), ("TURBINA COFFEE SLIDE", "DRIFT", "TOUR", 1), ("NOVALUX NIGHT RACE", "CIRCUIT", "CLUB_BACK", 3), ("GALLUCCI TROPHY", "CIRCUIT", "TOUR", 2)],
    ("STREET", "S"): [("AURELIO WATCHES CUP", "CIRCUIT", "HILL", 3), ("VELOURIA SMOKE GALA", "DRIFT", "GRAND_PRIX", 1), ("SR64 MASTERS", "CIRCUIT", "SWITCHBACK", 3), ("RACEWAY GRAND PRIX", "CIRCUIT", "GRAND_PRIX", 3)],
    ("HEAVY", "C"): [("DUSTBOWL BBQ BASH", "CIRCUIT", "CLUB", 2), ("SOGGY WAFFLE SLIDE", "DRIFT", "HILL", 1), ("TIMBERJAW TOOLS CUP", "CIRCUIT", "CLUB_BACK", 2), ("STEELHIDE BOOTS 100", "CIRCUIT", "HILL", 2)],
    ("HEAVY", "B"): [("OKTANIA TRUCK TROPHY", "CIRCUIT", "CLUB_BACK", 2), ("AXLEGRIND SKID NIGHT", "DRIFT", "SWITCHBACK", 1), ("CRANKSHAFT RADIO CUP", "CIRCUIT", "HILL_BACK", 2), ("MAMMOTH FREIGHT 150", "CIRCUIT", "TOUR", 2)],
    ("HEAVY", "A"): [("IRONMAW GYM CLASH", "CIRCUIT", "HILL", 2), ("BLACK ANVIL BURNOUT", "DRIFT", "CLUB_BACK", 1), ("GRANITE BANK CUP", "CIRCUIT", "SWITCHBACK", 2), ("STRAUBEN HEAVY 200", "CIRCUIT", "GRAND_PRIX", 2)],
    ("HEAVY", "S"): [("GOLDEN OX CUP", "CIRCUIT", "TOUR", 2), ("SEISMO SLIDE GALA", "DRIFT", "GRAND_PRIX", 1), ("BRANNOCK BIG 300", "CIRCUIT", "HILL_BACK", 3), ("RACEWAY COLOSSEUM", "CIRCUIT", "GRAND_PRIX", 3)]}
# the hillside's, five a set: name and course (src/track.c), in the order of HILL_SLOTS
HILLS = {("STREET", "C"): "COBBLE DASH:CANYON|LANTERN LAPS:LANTERNS|VINE STREET SLIDE:TERRACE|FIRST SWITCHBACK:CLIMB|WELL STREET LAPS:WELLS", ("STREET", "B"): "SHORELINE:SHORE_RUN|MILL LANE LAPS:VILLAGE|SNAKE CHARMER:SNAKE|PINE BARREN BOLT:BACK_DOWN|SUMMIT RING:SUMMIT",
         ("STREET", "A"): "OVER THE TOP:WHOLE_HILL|WOODS AND VALE:WOODS|HAIRPIN HAIKU:STACK|CANYON FEVER:WOODS_BACK|MOONLIGHT TOUR:HILL_TOUR", ("STREET", "S"): "SKYLINE PLUNGE:SHORE_RUN|CHAPEL BELLS:LANTERNS|SERPENT KING:SNAKE|THE WHOLE HILL:WHOLE_HILL|GRAND HILL TOUR:HILL_TOUR",
         ("HEAVY", "C"): "WINE TRUCK RUN:CANYON|LOW ROAD LAPS:WELLS|BARREL ROLL:TERRACE|TIMBER TRAIL:SHORE_RUN|MILLSTONE LAPS:WOODS", ("HEAVY", "B"): "BRAKE CHECK:SHORE_RUN|LUMBER LAPS:WOODS|LOOSE GRAVEL:STACK|LOW GEAR:CLIMB|RIDGE RUNNERS:SUMMIT",
         ("HEAVY", "A"): "ROCKSLIDE:CANYON|QUIET VILLAGE:VILLAGE|HEAVY SNAKE:SNAKE|SKY HAULER:BACK_DOWN|TOUR DE FORCE:HILL_TOUR", ("HEAVY", "S"): "LANDSLIDE:WHOLE_HILL|THUNDER VALE:WOODS|TITAN TANGO:STACK|SUMMIT OR NOTHING:WOODS_BACK|HILL COLOSSEUM:HILL_TOUR"}
HILL_SLOTS = [("SPRINT", .1), ("CIRCUIT", .35), ("DRIFT", .45), ("SPRINT", .7), ("CIRCUIT", .95)]
LAPS = {"LANTERNS": {"C": 2, "S": 4}, "VILLAGE": {"B": 3, "A": 3}, "WELLS": {"C": 3}, "SUMMIT": {"B": 3}, "WOODS": {"C": 2, "B": 2, "A": 2, "S": 3}, "HILL_TOUR": {"A": 1, "S": 2}}
# the highway's, five a set as well: long sprints, and laps of the whole ring
HWAY = {("STREET", "C"): "FIRST EXIT:TUNNEL_RUN|RING ROAD ROOKIES:INNER_LOOP|BAY BREEZE:BAY_RUN|COMMUTER CUP:RUSH_HOUR|ONCE AROUND:OUTER_LOOP", ("STREET", "B"): "HARBOUR LIGHTS:BAY_RUN|FIVE K:OUTER_LOOP|NO SHOULDER:RUSH_HOUR|WESTERN CURVES:NORTHERN|LOOP THE LOOP:INNER_LOOP",
        ("STREET", "A"): "TUNNEL VISION:TUNNEL_RUN|CITY IN THE MIRROR:INNER_LOOP|LAST CALL FOR BOARDING:EXPRESS|NORTHERN LIGHTS:NORTHERN|ORBIT:OUTER_LOOP", ("STREET", "S"): "SOUND BARRIER:BAY_RUN|THREE HUNDRED CLUB:OUTER_LOOP|RED EYE EXPRESS:EXPRESS|MIDNIGHT TO DAWN:LONG_HAUL|THE BIG LOOP:INNER_LOOP",
        ("HEAVY", "C"): "WIDE LOAD:BAY_RUN|TOLL ROAD:OUTER_LOOP|EIGHTEEN GEARS:TUNNEL_RUN|AIR FREIGHT:EXPRESS|MILES AND MILES:INNER_LOOP", ("HEAVY", "B"): "CONVOY:TUNNEL_RUN|TRUCK STOP TROPHY:INNER_LOOP|OVERSIZE:NORTHERN|LONG HAUL:LONG_HAUL|RING OF DIESEL:OUTER_LOOP",
        ("HEAVY", "A"): "STEEL TIDE:BAY_RUN|HEAVY ORBIT:OUTER_LOOP|CARGO HOLD:EXPRESS|JACKKNIFE:RUSH_HOUR|GRAVITY WELL:INNER_LOOP", ("HEAVY", "S"): "BATTERING RAM:NORTHERN|THE GREAT WHEEL:INNER_LOOP|RUNWAY GIANTS:EXPRESS|LEVIATHAN ROAD:LONG_HAUL|END OF THE ROAD:OUTER_LOOP"}
HWAY_SLOTS = [("SPRINT", .1), ("CIRCUIT", .35), ("SPRINT", .5), ("SPRINT", .7), ("CIRCUIT", .95)]; HWAY_LAPS = {.35: {"S": 2}, .95: {"B": 2, "A": 2, "S": 2}}      # a lap is five kilometres
# the airport's: a drag race, the speedway, speed traps, a road course and a half mile. AIR_TARGET is what the speed traps have to add up to, km/h: a bit above what a car with half its parts does (tools/racesim.c)
AIR = {("STREET", "C"): "WHEELS UP:STRIP|STUDENT PILOT 500:OVAL|CLEARED FOR TAKEOFF:WEST_SIDE|HOLDING PATTERN:TAXI_LOOP|HALF MILE HIGH:RUNWAY", ("STREET", "B"): "STANDBY PASSENGERS:STRIP_BACK|LEFT TURN CLUB:OVAL|FLIGHT LEVEL ONE:RUNWAY|INFIELD OF DREAMS:INFIELD|TAILWIND:RUNWAY_BACK",
       ("STREET", "A"): "FIRST CLASS:STRIP|FULL THROTTLE 500:OVAL|JET LAG:EAST_SIDE|FINAL APPROACH:PERIMETER|HEADWIND:RUNWAY", ("STREET", "S"): "SUPERSONIC:STRIP_BACK|THE STREET RACER 500:OVAL|MACH ONE:RUNWAY_BACK|GRAND DEPARTURE:AIR_TOUR|AFTERBURNER:RUNWAY",
       ("HEAVY", "C"): "EXCESS BAGGAGE:STRIP_BACK|TUG OF WAR 500:OVAL|GROUND CREW:EAST_SIDE|BAGGAGE CLAIM:TAXI_LOOP|HEAVY LIFT:RUNWAY_BACK", ("HEAVY", "B"): "CARGO DOOR:STRIP|FUEL TRUCK 500:OVAL|LONG RUNWAY:RUNWAY_BACK|LAYOVER:INFIELD|BLACK BOX:RUNWAY",
       ("HEAVY", "A"): "JUMBO:STRIP_BACK|THUNDERBOWL 500:OVAL|WIDE BODY:WEST_SIDE|FENCE TO FENCE:PERIMETER|FOUR ENGINES:RUNWAY_BACK", ("HEAVY", "S"): "TERMINAL VELOCITY:STRIP|THE HEAVY 500:OVAL|TOUCHDOWN:RUNWAY|WORLD TOUR:AIR_TOUR|LAST DEPARTURE:RUNWAY_BACK"}
AIR_SLOTS = [("DRAG", .1), ("CIRCUIT", .35), ("SPEED", .5), ("CIRCUIT", .7), ("DRAG", .95)]; AIR_LAPS = {"OVAL": {"C": 3, "B": 3, "A": 4, "S": 5}, "TAXI_LOOP": {"C": 2}, "INFIELD": {"B": 2}}
AIR_TARGET = dict(enumerate((730, 930, 900, 1090, 710, 900, 910, 1000)))
# the sponsors of the hillside and the airport, four a set as at the raceway: name, type, course, laps
HILL_SPONSORS = {
    ("STREET", "C"): "MILLBROOK DAIRY DASH:SPRINT:SHORE_RUN|OLD TOWN BAKERY CUP:CIRCUIT:VILLAGE:2|LEMONCELLO SLIDE:DRIFT:SNAKE|COPPER KETTLE TROPHY:CIRCUIT:SUMMIT:2", ("STREET", "B"): "PINECONE OUTFITTERS RUN:SPRINT:CANYON|LANTERN FESTIVAL CUP:CIRCUIT:LANTERNS:3|VINTNER'S DRIFT:DRIFT:TERRACE|CLOUDBERRY CLASSIC:CIRCUIT:WOODS:2",
    ("STREET", "A"): "ALPENGLOW SPRINT:SPRINT:BACK_DOWN|STRAUBEN HILL TROPHY:CIRCUIT:SUMMIT:4|SAFFRON SMOKE NIGHT:DRIFT:SNAKE|GOLDEN GOAT CUP:CIRCUIT:WOODS:3", ("STREET", "S"): "OBSERVATORY PRIZE:SPRINT:WHOLE_HILL|GRAND CRU MASTERS:CIRCUIT:VILLAGE:5|VELVET VINE GALA:DRIFT:STACK|GALLUCCI HILL CLASSIC:CIRCUIT:HILL_TOUR:2",
    ("HEAVY", "C"): "HAYBALE HUSTLE:SPRINT:CLIMB|TRACTOR SUPPLY CUP:CIRCUIT:VILLAGE:2|MUDDY BOOTS SLIDE:DRIFT:STACK|GRANDPA'S CIDER 100:CIRCUIT:SUMMIT:2", ("HEAVY", "B"): "SAWMILL SCRAMBLE:SPRINT:CANYON|QUARRY STONE CUP:CIRCUIT:VILLAGE:3|BOULDER BEER DRIFT:DRIFT:SNAKE|ORYX MOUNTAIN TROPHY:CIRCUIT:LANTERNS:3",
    ("HEAVY", "A"): "AVALANCHE RESCUE RUN:SPRINT:WHOLE_HILL|BLACKSMITH CUP:CIRCUIT:WOODS:2|BIG BARREL BURNOUT:DRIFT:TERRACE|SUMMIT STEEL TROPHY:CIRCUIT:SUMMIT:4", ("HEAVY", "S"): "MOUNTAIN KING PRIZE:SPRINT:BACK_DOWN|IRON VINEYARD CUP:CIRCUIT:SUMMIT:5|THUNDERHEAD GALA:DRIFT:SNAKE|BRANNOCK HILL GIANT:CIRCUIT:HILL_TOUR:2"}
AIR_SPONSORS = {
    ("STREET", "C"): "SKYBITE SNACKS 400:CIRCUIT:OVAL:3|LOST LUGGAGE LAPS:CIRCUIT:INFIELD:2|DUTY FREE DASH:SPRINT:EAST_SIDE|WINDSOCK TROPHY:CIRCUIT:TAXI_LOOP:2", ("STREET", "B"): "JETSTREAM COLA 500:CIRCUIT:OVAL:4|AISLE SEAT CUP:CIRCUIT:TAXI_LOOP:3|WINDOW SEAT SPRINT:SPRINT:WEST_SIDE|KAZE AVIATION TROPHY:CIRCUIT:PERIMETER:1",
    ("STREET", "A"): "ZENKA SPEED WEEK:CIRCUIT:OVAL:5|SONIC LOUNGE CUP:CIRCUIT:INFIELD:3|RED EYE COFFEE RUN:SPRINT:EAST_SIDE|HALCYON ENDURANCE:CIRCUIT:PERIMETER:2", ("STREET", "S"): "NITRONIX 600:CIRCUIT:OVAL:6|PLATINUM WINGS CUP:CIRCUIT:TAXI_LOOP:4|PRIVATE JET SPRINT:SPRINT:WEST_SIDE|WORLD TERMINAL GRAND PRIX:CIRCUIT:AIR_TOUR:2",
    ("HEAVY", "C"): "FORKLIFT KINGS 300:CIRCUIT:OVAL:3|CARGO CULT CUP:CIRCUIT:TAXI_LOOP:2|CATERING VAN SPRINT:SPRINT:WEST_SIDE|DE-ICER TROPHY:CIRCUIT:INFIELD:2", ("HEAVY", "B"): "OKTANIA TANKER 400:CIRCUIT:OVAL:4|RUNWAY SWEEPERS CUP:CIRCUIT:INFIELD:2|TOW BAR SPRINT:SPRINT:EAST_SIDE|HOSHU LOGISTICS TROPHY:CIRCUIT:PERIMETER:1",
    ("HEAVY", "A"): "MAMMOTH AIR 500:CIRCUIT:OVAL:5|HANGAR DOORS CUP:CIRCUIT:TAXI_LOOP:3|FIRE TRUCK SPRINT:SPRINT:WEST_SIDE|NORDEN FREIGHT TROPHY:CIRCUIT:PERIMETER:2", ("HEAVY", "S"): "IRONSIDE 600:CIRCUIT:OVAL:6|HEAVY WEATHER CUP:CIRCUIT:INFIELD:4|MAXIMUM TAKEOFF WEIGHT:SPRINT:EAST_SIDE|AIRPORT COLOSSUS:CIRCUIT:AIR_TOUR:2"}
# the speed traps on the highway, one a set, on a course none of the set's other races there takes; HWAY_TARGET as AIR_TARGET, with TRAFFIC=6
HWAY_SPEED = dict(zip(SETS, "CAUGHT ON CAMERA:NORTHERN|SMILE FOR THE FLASH:EXPRESS|NO SPEED LIMIT:RUSH_HOUR|OFF THE CLOCK:TUNNEL_RUN|OVER THE LIMIT:NORTHERN|RUNAWAY TRUCK:EXPRESS|BRAKES ARE OPTIONAL:TUNNEL_RUN|MASS TIMES VELOCITY:BAY_RUN".split("|")))
HWAY_TARGET = dict(enumerate((740, 830, 840, 870, 730, 790, 820, 910)))
# and those at the rally park, which are all races: MUDHOUND OFF-ROAD owns the place, the others put their names on the banks
RALLY_SPONSORS = {
    ("STREET", "C"): "MUDHOUND PUPPY CUP:CIRCUIT:CUTBANK:1|GRITTY'S GRANOLA CUP:CIRCUIT:CUTBANK_BACK:2|TIMBERLINE TENTS STAGE:SPRINT:RIDGE_STAGE|MUDHOUND ROOKIE TROPHY:CIRCUIT:PINES:2", ("STREET", "B"): "LUGNUT TIRES STAGE:SPRINT:TIMBER_STAGE|PINE TAR SOAP CUP:CIRCUIT:PINES:2|ROOSTERTAIL RADIO CUP:CIRCUIT:QUARRY:2|MUDHOUND TROPHY:CIRCUIT:SWITCHES:2",
    ("STREET", "A"): "FLAP AND SKID CUP:CIRCUIT:CUTBANK:3|HIGH BANK LUMBER STAGE:SPRINT:RIDGE_STAGE|DUSTDEVIL FILTERS CUP:CIRCUIT:SWITCHES_BACK:2|MUDHOUND MASTERS:CIRCUIT:BIG_DIRT:2", ("STREET", "S"): "SIDEWAYS SPRINGS STAGE:SPRINT:TIMBER_STAGE|GRAVEL PIT GRAND PRIX:CIRCUIT:QUARRY:3|MIDNIGHT PINES CUP:CIRCUIT:SWITCHES:3|MUDHOUND WORLD FINAL:CIRCUIT:BIG_DIRT_BACK:2",
    ("HEAVY", "C"): "MUDHOUND BIG PUP CUP:CIRCUIT:CUTBANK_BACK:1|STUMP PULLER CUP:CIRCUIT:CUTBANK:2|PORTABLE SAWMILL STAGE:SPRINT:RIDGE_STAGE|MUDHOUND HAULERS TROPHY:CIRCUIT:QUARRY:2", ("HEAVY", "B"): "TOW STRAP STAGE:SPRINT:TIMBER_STAGE|BEDROCK LINERS CUP:CIRCUIT:QUARRY:2|CAMP STOVE CHILI CUP:CIRCUIT:PINES:2|MUDHOUND TITAN TROPHY:CIRCUIT:SWITCHES_BACK:2",
    ("HEAVY", "A"): "LOGJAM LAGER CUP:CIRCUIT:CUTBANK_BACK:3|LOW RANGE GEAR STAGE:SPRINT:RIDGE_STAGE|DIGGER RENTALS CUP:CIRCUIT:SWITCHES:2|MUDHOUND MAMMOTHS:CIRCUIT:BIG_DIRT_BACK:2", ("HEAVY", "S"): "LANDSLIDE LIFTS STAGE:SPRINT:TIMBER_STAGE|IRON SHOVEL GRAND PRIX:CIRCUIT:QUARRY:3|MONSTER MUD CUP:CIRCUIT:SWITCHES_BACK:3|MUDHOUND TOP DOG:CIRCUIT:BIG_DIRT:2"}
# the endurance races on the speedway, with pit stops: a short one of about five minutes and a long one of about ten. Name and laps, which tools/racesim.c helps to choose
ENDURO = {("STREET", "C"): "SLOW ROASTED 7:7|MIDNIGHT NOODLE 13:13", ("STREET", "B"): "PIT CREW PIZZA 8:8|THERMOS KING 15:15", ("STREET", "A"): "GRIPWORKS HALF DISTANCE:9|EVERGLOW BATTERY 500:17", ("STREET", "S"): "KUROGAI TIRE SPRINT:10|THE LONG LEFT TURN:18",
          ("HEAVY", "C"): "TRUCK STOP BREAKFAST:6|ALL YOU CAN HAUL:13", ("HEAVY", "B"): "BIG RIG BUFFET:7|OVERTIME PAY 400:14", ("HEAVY", "A"): "TIMBERJAW TWO TANKER:8|MIDNIGHT FREIGHT 500:16", ("HEAVY", "S"): "STEELHIDE STAMPEDE:9|LAST TRUCK STANDING:16"}
SHARD = [.2, .45, .65, 1.0]             # how hard the four are
PRIZE = {"C": (1400, 3200), "B": (3500, 7500), "A": (8500, 17000), "S": (20000, 48000)}; REP = {"C": (12, 20), "B": (20, 32), "A": (30, 45), "S": (45, 65)}
NEED = {"C": (0, 160), "B": (120, 400), "A": (400, 900), "S": (900, 1600)}         # rep that opens the easiest and the hardest; one of each kind is always open
LENGTH = {"SPRINT": {"C": (1000, 1700), "B": (1400, 2100), "A": (1800, 2700), "S": (2200, 3300)}, "CIRCUIT": {"C": (700, 1000), "B": (800, 1200), "A": (900, 1500), "S": (1000, 1800)}, "DRIFT": {t: (1500, 2300) for t in "CBAS"}}
TARGET = {"C": 1700, "B": 2000, "A": 2500, "S": 3000}

here = lambda p: (XS[p[0]], ZS[p[1]]); corner = lambda p: p[0] in (0, 6) and p[1] in (0, 6)
def length(r, closed=False): r = r + r[:1] if closed else r; return sum(math.dist(here(a), here(b)) for a, b in zip(r, r[1:]))
def start(r): a, b = here(r[0]), here(r[1]); d = math.dist(a, b); return tuple(p + (q - p) / d * 44 for p, q in zip(a, b))
src = open(ROOT + "/src/finds.c").read(); FINDS = [tuple(map(int, m)) for m in re.findall(r"\{ (-?\d+), (-?\d+) \}", src)]
SHOPS = [(float(a), float(b)) for a, b in re.findall(r"ICON_\w+, (-?[\d.]+)f?, (-?[\d.]+)f?, \{", open(ROOT + "/src/shop.c").read())]; assert len(SHOPS) == 6
KEEP = [(374, 82), (4, 196)]            # the raceway's gate, and where the player starts
def edges(r): return [frozenset((a, b)) for a, b in steps(r)]
def steps(r):
    for a, b in zip(r, r[1:]):
        d = ((b[0] > a[0]) - (b[0] < a[0]), (b[1] > a[1]) - (b[1] < a[1])); p = a
        while p != b: q = (p[0] + d[0], p[1] + d[1]); yield p, q; p = q

def walk(rng, legs, loop):
    p = (rng.randrange(7), rng.randrange(7)); r = [p]; along = rng.random() < .5
    for _ in range(legs):
        axis = 0 if along else 1; to = [k for k in range(7) if k != p[axis] and abs(k - p[axis]) <= 4]; k = rng.choice(to); p = (k, p[1]) if along else (p[0], k); r.append(p); along = not along
    if loop:
        if r[-1] != r[0] or legs % 2: return None
        r = r[:-1]
    e = edges(r + r[:1] if loop else r); return None if len(set(e)) < len(e) else r

used, table, taken = set(), [], {}
def find(name, kind, s, taken):
    rng = random.Random(name); skip = AGAIN.get(name, 0); lo, hi = LENGTH[kind][s[1]]; loop = kind == "CIRCUIT"
    while True:
        r = walk(rng, 7 if kind == "DRIFT" else rng.choice((4, 4, 6, 6, 8)) if loop else rng.choice((4, 5, 6, 7)), loop)
        if not r or not lo <= length(r, loop) <= hi or tuple(r) in used: continue
        if math.dist(here(r[0]), here(r[1])) < 100 or (not loop and corner(r[0])) or (not loop and corner(r[-1])) or (loop and corner(r[0])): continue        # room for the grid, and to stop
        if any(corner(p) for p in r) and kind == "DRIFT": continue
        q = start(r)
        if any(math.dist(q, o) < 75 for o in taken) or any(math.dist(q, o) < 22 for o in KEEP) or any(math.dist(q, o) < 50 for o in SHOPS) or any(math.dist(q, o) < 9 for o in FINDS): continue
        if skip: skip -= 1; continue
        return r
def mix(a, d): return a[0] + (a[1] - a[0]) * d
def money(v): return int(round(v / 100) * 100) if v < 10000 else int(round(v / 500) * 500)

rows, sponsors, hills, hway, air, more, ids = [], [], [], [], [], ([], []), {}
for n, s in enumerate(SETS):
    cls, t = s; names = NAMES[s].split("|"); assert len(names) == 10; veh = VEH[s].split(); spots = []; r_ = random.Random(cls + t)
    who = lambda kind: r_.sample(DRIFTERS, 3) if kind == "DRIFT" else r_.sample(BRUTES if cls == "HEAVY" else RIVALS, 3)
    def drives(k): v = veh * 3; return ", ".join("V_" + v[(k + i) % len(veh)] for i in range(3))
    for name in names:
        if name in FIXED: spots.append(start(FIXED[name])); used.add(tuple(FIXED[name]))
    for k, (name, (kind, d)) in enumerate(zip(names, SLOTS)):
        if name not in FIXED: FIXED[name] = find(name, kind, s, spots); spots.append(start(FIXED[name])); used.add(tuple(FIXED[name]))
        r = FIXED[name]; L = length(r, True); laps = 0
        if kind == "CIRCUIT": want = {"C": 1900, "B": 2500, "A": 3100, "S": 3800}[t]; laps = max(2, min(4, round(want / L)))
        pay = mix(PRIZE[t], d) * {"DRAG": .7, "DRIFT": .9}.get(kind, 1); rep = round(mix(REP[t], d)); need = 0 if d <= .2 else int(round(mix(NEED[t], d) / 5) * 5)
        extra = f", .laps = {laps}" if laps else ""
        if kind == "DRIFT": q = TARGET[t] * (.9 + .25 * d) * (.85 if cls == "HEAVY" else 1); extra += ", .target = { %d, %d, %d }" % tuple(int(round(q * f / 50) * 50) for f in (1, .65, .35))
        if kind == "DRAG" and "EIGHTH" in name: extra += ", .dist = 201"
        if name in GROUNDS: name, lay = GROUNDS[name].split(":"); q = METRES[lay] * PER_METRE[t] * (.95 + .2 * d) * (.85 if cls == "HEAVY" else 1); extra = ", .layout = LAYOUT_%s, .target = { %d, %d, %d }" % (lay, *(int(round(q * f / 50) * 50) for f in (1, .65, .35)))
        w = who(kind); ids[name] = n * 10 + k
        rows.append('    { "%s", { "%s", "%s", "%s" }, RT_%s, CLASS_%s, TIER_%s, %d, { %s }, .prize = %d, .hard = %.2ff, .need = %d, .rep = %d%s%s },' % (name, *w, kind, cls, t, len(r), ", ".join("{ %d, %d }" % p for p in r), money(pay), d, need, rep, "" if kind == "DRIFT" else ", .veh = { %s }" % drives(k), extra))
    for k, ((name, kind, lay, laps), d) in enumerate(zip(SPONSORS[s], SHARD)):
        pay = mix(PRIZE[t], d) * 1.25; rep = round(mix(REP[t], d) * 1.6); need = int(round(mix(NEED[t], d * .9 + .1) / 5) * 5); extra = ""
        if kind == "DRIFT": q = TARGET[t] * 2.4 * (.85 if cls == "HEAVY" else 1); extra = ", .target = { %d, %d, %d }" % tuple(int(round(q * f / 100) * 100) for f in (1, .7, .42))
        ids[name] = 81 + n * 4 + k; w = ("ENZA", "MARCO", "LUCA") if "GALLUCCI" in name else who(kind)
        sponsors.append('    { "%s", { "%s", "%s", "%s" }, RT_%s, CLASS_%s, TIER_%s, .prize = %d, .hard = %.2ff, .need = %d, .rep = %d, .laps = %d, .layout = LAYOUT_%s, .bonus = %d%s%s },' % (name, *w, kind, cls, t, money(pay), d, need, rep, laps, lay, money(pay * .9), "" if kind == "DRIFT" else ", .veh = { %s }" % drives(k + 1), extra))
    for k, (pair, (kind, d)) in enumerate(zip(HILLS[s].split("|"), HILL_SLOTS)):
        name, lay = pair.split(":"); pay = mix(PRIZE[t], d) * 1.1 * {"DRIFT": .9}.get(kind, 1); rep = round(mix(REP[t], d) * 1.2); need = 0 if d <= .1 else int(round(mix(NEED[t], d) / 5) * 5); extra = ""
        if kind == "CIRCUIT": extra = ", .laps = %d" % (LAPS[lay][t] if not (lay == "HILL_TOUR" and cls == "HEAVY") else 1)
        if kind == "DRIFT": q = TARGET[t] * .75 * (.85 if cls == "HEAVY" else 1); extra = ", .target = { %d, %d, %d }" % tuple(int(round(q * f / 50) * 50) for f in (1, .65, .35))
        w = who(kind); ids[name] = 114 + n * 5 + k
        hills.append('    { "%s", { "%s", "%s", "%s" }, RT_%s, CLASS_%s, TIER_%s, .prize = %d, .hard = %.2ff, .need = %d, .rep = %d, .layout = LAYOUT_%s%s%s },' % (name, *w, kind, cls, t, money(pay), d, need, rep, lay, "" if kind == "DRIFT" else ", .veh = { %s }" % drives(k + 2), extra))
    for k, (pair, (kind, d)) in enumerate(zip(HWAY[s].split("|"), HWAY_SLOTS)):
        name, lay = pair.split(":"); pay = mix(PRIZE[t], d) * 1.2; rep = round(mix(REP[t], d) * 1.3); need = 0 if d <= .1 else int(round(mix(NEED[t], d) / 5) * 5); extra = ", .laps = %d" % HWAY_LAPS[d].get(t, 1) if kind == "CIRCUIT" else ""
        w = who(kind); ids[name] = 154 + n * 5 + k
        hway.append('    { "%s", { "%s", "%s", "%s" }, RT_%s, CLASS_%s, TIER_%s, .prize = %d, .hard = %.2ff, .need = %d, .rep = %d, .layout = LAYOUT_%s, .veh = { %s }%s },' % (name, *w, kind, cls, t, money(pay), d, need, rep, lay, drives(k + 1), extra))
    for k, (pair, (kind, d)) in enumerate(zip(AIR[s].split("|"), AIR_SLOTS)):
        name, lay = pair.split(":"); pay = mix(PRIZE[t], d) * 1.2 * {"DRAG": .8}.get(kind, 1); rep = round(mix(REP[t], d) * 1.3); need = 0 if d <= .1 or kind == "SPEED" else int(round(mix(NEED[t], d) / 5) * 5); extra = ""
        if kind == "CIRCUIT": extra = ", .laps = %d" % AIR_LAPS.get(lay, {}).get(t, 1)
        if kind == "SPEED": extra = ", .target = { %d, %d, %d }" % tuple(int(round(AIR_TARGET[n] * f / 10) * 10) for f in (1, .92, .82))
        if kind == "DRAG" and d > .5: extra = ", .dist = 804"; d = .5         # the strength of the engines is all there is to it
        w = who(kind); ids[name] = 194 + n * 5 + k
        air.append('    { "%s", { "%s", "%s", "%s" }, RT_%s, CLASS_%s, TIER_%s, .prize = %d, .hard = %.2ff, .need = %d, .rep = %d, .layout = LAYOUT_%s%s%s },' % (name, *w, kind, cls, t, money(pay), d, need, rep, lay, "" if kind == "SPEED" else ", .veh = { %s }" % drives(k), extra))
# made last, with dice of their own, so that the other races stay as they are
for n, s in enumerate(SETS):
    cls, t = s; veh = VEH[s].split(); r_ = random.Random("sponsors" + cls + t)
    for far, (table_, venue) in enumerate(((HILL_SPONSORS, 1.1), (AIR_SPONSORS, 1.2))):
        for k, (one, d) in enumerate(zip(table_[s].split("|"), SHARD)):
            name, kind, lay, *laps = one.split(":"); w = ("ENZA", "MARCO", "LUCA") if "GALLUCCI" in name else r_.sample(DRIFTERS if kind == "DRIFT" else BRUTES if cls == "HEAVY" else RIVALS, 3); pay = mix(PRIZE[t], d) * 1.25 * venue; rep = round(mix(REP[t], d) * 1.6); need = int(round(mix(NEED[t], d * .9 + .1) / 5) * 5)
            extra = ", .laps = " + laps[0] if laps else ""
            if kind == "DRIFT": q = TARGET[t] * .8 * (.85 if cls == "HEAVY" else 1); extra = ", .target = { %d, %d, %d }" % tuple(int(round(q * f / 50) * 50) for f in (1, .7, .42))
            ids[name] = 234 + far * 32 + n * 4 + k
            more[far].append('    { "%s", { "%s", "%s", "%s" }, RT_%s, CLASS_%s, TIER_%s, .prize = %d, .hard = %.2ff, .need = %d, .rep = %d, .layout = LAYOUT_%s, .bonus = %d%s%s },' % (name, *w, kind, cls, t, money(pay), d, need, rep, lay, money(pay * .9), "" if kind == "DRIFT" else ", .veh = { %s }" % ", ".join("V_" + (veh * 3)[(k + far + i) % len(veh)] for i in range(3)), extra))
traps = []
for n, s in enumerate(SETS):
    cls, t = s; name, lay = HWAY_SPEED[s].split(":"); assert lay not in HWAY[s]; w = random.Random("traps" + cls + t).sample(BRUTES if cls == "HEAVY" else RIVALS, 3); ids[name] = 298 + n
    traps.append('    { "%s", { "%s", "%s", "%s" }, RT_SPEED, CLASS_%s, TIER_%s, .prize = %d, .hard = .5f, .rep = %d, .layout = LAYOUT_%s, .target = { %d, %d, %d } },' % (name, *w, cls, t, money(mix(PRIZE[t], .5) * 1.2), round(mix(REP[t], .5) * 1.3), lay, *(int(round(HWAY_TARGET[n] * f / 10) * 10) for f in (1, .92, .82))))
rally = []
for n, s in enumerate(SETS):
    cls, t = s; veh = VEH[s].split(); r_ = random.Random("rally" + cls + t)
    for k, (one, d) in enumerate(zip(RALLY_SPONSORS[s].split("|"), SHARD)):
        name, kind, lay, *laps = one.split(":"); w = r_.sample(BRUTES if cls == "HEAVY" else RIVALS, 3); pay = mix(PRIZE[t], d) * 1.25 * 1.15; rep = round(mix(REP[t], d) * 1.6); need = int(round(mix(NEED[t], d * .9 + .1) / 5) * 5); ids[name] = 306 + n * 4 + k
        rally.append('    { "%s", { "%s", "%s", "%s" }, RT_%s, CLASS_%s, TIER_%s, .prize = %d, .hard = %.2ff, .need = %d, .rep = %d, .layout = LAYOUT_%s, .bonus = %d, .veh = { %s }%s },' % (name, *w, kind, cls, t, money(pay), d, need, rep, lay, money(pay * .9), ", ".join("V_" + (veh * 3)[(k + 1 + i) % len(veh)] for i in range(3)), ", .laps = " + laps[0] if laps else ""))
lasting = []
for n, s in enumerate(SETS):
    cls, t = s; veh = VEH[s].split(); r_ = random.Random("endurance" + cls + t)
    for k, (one, d, worth) in enumerate(zip(ENDURO[s].split("|"), (.35, .75), (1.9, 3.4))):
        name, laps = one.split(":"); w = r_.sample(BRUTES if cls == "HEAVY" else RIVALS, 3); pay = mix(PRIZE[t], d) * worth; rep = round(mix(REP[t], d) * (1.6 + k * .9)); need = int(round(mix(NEED[t], d * .8) / 5) * 5); ids[name] = 338 + n * 2 + k
        lasting.append('    { "%s", { "%s", "%s", "%s" }, RT_CIRCUIT, CLASS_%s, TIER_%s, .prize = %d, .hard = %.2ff, .need = %d, .rep = %d, .layout = LAYOUT_OVAL, .bonus = %d, .veh = { %s }, .laps = %s, .pits = true },' % (name, *w, cls, t, money(pay), d, need, rep, money(pay * .5), ", ".join("V_" + (veh * 3)[(k + i) % len(veh)] for i in range(3)), laps))
assert len(ids) == 352, "two races share a name"
OLD = ["DOWNTOWN DASH", "RING RUNNER", "NEON ZIGZAG", "MARKET LOOP", "GRAND LOOP", "AVENUE QUARTER", "TOP END", "HARBOUR SLIDE", "NEON SLIDE", "HEAVY HAUL", "BIG RIG RING", "TONNAGE"]
OLDT = ["BRISKO COLA CUP", "KUROGAI TIRE SLIDE", "OKTANIA TRUCK TROPHY", "ZENKA AUDIO NIGHT", "GRIPWORKS CHALLENGE", "NITRONIX 200", "GALLUCCI TROPHY", "RACEWAY GRAND PRIX"]
with open(ROOT + "/src/race_table.h", "w") as f:
    f.write("/* made by tools/gen_races.py */\nevent_t EVENTS[NUM_EVENTS + 1] = {\n    /* street class C, B, A, S, then heavy class; ten each */\n" + "\n".join(rows) + '\n    { "STREET DUEL", { "RIVAL", "", "" }, RT_DUEL, CLASS_ANY },\n    /* the sponsors, four a set */\n' + "\n".join(sponsors) + '\n    { "BOSS", { "", "", "" }, RT_SPRINT },\n    /* the hillside, five a set */\n' + "\n".join(hills) + "\n    /* the highway, five a set */\n" + "\n".join(hway) + "\n    /* and the airport, five a set */\n" + "\n".join(air) + "\n    /* the sponsors of the hillside, four a set, and of the airport */\n" + "\n".join(more[0] + more[1]) + "\n    /* the speed traps on the highway, one a set */\n" + "\n".join(traps) + "\n    /* and the sponsors of the rally park */\n" + "\n".join(rally) + "\n    /* the endurance races, a short one and a long one a set */\n" + "\n".join(lasting) + "\n};\n")
    f.write("/* where the races of saves before version 4 are now: the city's, then the raceway's */\nconst uint8_t OLD_EVENT[20] = { " + ", ".join(str(ids[n]) for n in OLD + OLDT) + " };\n")
for r in rows: print(r[5:42], r[r.index("CLASS_") + 6:r.index(", .prize")][:110])
