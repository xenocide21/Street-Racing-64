#!/usr/bin/env python3
"""The manual: python3 manual/build.py  ->  manual/StreetRacer64-Manual.pdf (A5). The vehicles come from src/garage.c, the settings from src/tune.c.
Needs a Chrome or Chromium: CHROME=/path/to/chrome, or what Playwright has."""
import base64, io, os, re, subprocess, tempfile
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
read = lambda p: open(os.path.join(ROOT, p), encoding="utf8").read()
VERSION = re.search(r'VERSION\s+"([^"]+)"', read("src/hud.h")).group(1)


def pic(path, w=None):
    i = Image.open(os.path.join(ROOT, path)).convert("RGB")
    if w and i.width > w: i = i.resize((w, i.height * w // i.width), Image.LANCZOS)
    b = io.BytesIO(); i.save(b, "JPEG", quality=88, subsampling=0); return "data:image/jpeg;base64," + base64.b64encode(b.getvalue()).decode()


def cell(path, size, per, k, up):
    i = Image.open(os.path.join(ROOT, path)).convert("RGBA").crop((k % per * size, k // per * size, k % per * size + size, k // per * size + size)).resize((size * up,) * 2, Image.NEAREST)
    b = io.BytesIO(); i.save(b, "PNG"); return "data:image/png;base64," + base64.b64encode(b.getvalue()).decode()


shot = lambda n, cap="", cls="": f'<figure class="{cls}"><img src="{pic(n, 900)}"><figcaption>{cap}</figcaption></figure>'
itch = lambda n: "itch/images/" + n + ".png"

# ---- from the game's own tables
g = read("src/garage.c"); MAKES = re.findall(r'"([^"]+)"', re.search(r"MAKE_NAME\[NUM_MAKES\] = \{(.*?)\}", g).group(1))
VOICES = re.findall(r'"([^"]+)"', re.search(r"VOICE_NAME\[NUM_VOICES\] = \{(.*?)\}", g).group(1))
VOICE_AT = dict(zip("FOUR BOXER ROTARY V8 SIX TWELVE DIESEL TEN TWIN".split(), VOICES)); voice = dict(re.findall(r"\[V_(\w+)\] = VOICE_(\w+)", g))
cars = [dict(zip(("id", "make", "model", "body", "kind", "tier", "price", "rep"), m)) for m in re.findall(r'\[V_(\w+)\]\s*= \{ MAKE_(\w+),\s*"([^"]+)",\s*"([^"]+)",\s*KIND_(\w+),\s*TIER_(\w),\s*(\d+),\s*(\d+)', g)]
assert len(cars) == 30
drive = dict(re.findall(r"\[V_(\w+)\] = DRIVE_(\w+)", g))           # the others are rear-wheel drive
def vehicles(heavy):
    rows = ""
    for t in "CBAS":
        for c in sorted((c for c in cars if c["tier"] == t and (c["kind"] in ("MEDIUM", "SUV")) == heavy), key=lambda c: int(c["price"])):
            rows += f'<tr><td class="t t{t}">{t}</td><td><img class="badge" src="{cell("assets/gfx/badges.rgba16.png", 32, 5, MAKES.index(c["make"]), 3)}"></td><td><b>{c["model"]}</b><i>{c["make"]}</i></td><td>{c["body"].capitalize().replace("suv", "SUV").replace("Suv", "SUV")}</td><td>{VOICE_AT[voice.get(c["id"], "FOUR")]}</td><td>{dict(FRONT="FWD", ALL="AWD").get(drive.get(c["id"]), "RWD")}</td><td class="n">{"yours" if c["price"] == "0" else "$" + format(int(c["price"]), ",")}</td><td class="n">{c["rep"] if c["rep"] != "0" else ""}</td></tr>'
    return f'<table class="cars"><tr><th></th><th></th><th>Model</th><th>Body</th><th>Engine</th><th>Drive</th><th class="n">Price</th><th class="n">Rep</th></tr>{rows}</table>'

CREWS = [("New in Town", "Side Street Kids", "JINX", "Win a sprint and a circuit, fit three levels of parts, beat a rival. Any special event.", "$2,500"),
         ("Sideways", "The Slipstream Club", "KIRA", "Drift, look good, sign your first sponsor. A car show.", "$4,000 and a tier B vehicle. Opens the HILLSIDE"),
         ("Quarter Mile", "Redline Royals", "COLT", "Drag races in tier B, and 165 performance. A Drift or Die.", "$8,000"),
         ("Big Iron", "The Haulers", "BRUNO", "Get something heavy and win with it. A dirt rally.", "Cash"),
         ("Lap Record", "Scuderia Nove", "ENZA", "Circuits, every part at level 2, driver rank 60. An autocross.", "$15,000 and a tier A vehicle. Opens the AIRPORT"),
         ("Showtime", "Velvet Smoke", "KAI", "90 looks, a show system, tier A drifts. A quarter mile test.", "Cash"),
         ("After Midnight", "The Night Ring", "RAVEN", "Build an A+ vehicle. Sprints and drags in tier A. A speed run.", "$50,000 and a tier S vehicle"),
         ("Nine Years", "The Crown", "ONYX", "Win in tier S, every part at level 3, 100 looks. A Street Cup.", "$250,000 and the city")]
ch = re.findall(r"\.cash = (\d+)", read("src/chapters.c")); assert len(ch) == 8
crews = "".join(f'<div class="crew"><img src="{cell("assets/gfx/crews.ci8.png", 64, 4, k, 3)}"><div><h3>{k + 1}. {n}</h3><p><b>{c}</b>, led by {b}. {w}</p><p class="gold">Prize: {p.replace("Cash", "$" + format(int(ch[k]), ","))}</p></div></div>' for k, (n, c, b, w, p) in enumerate(CREWS))

PAGES = []
def page(title, body, cls=""): PAGES.append((title, body, cls))
keys = lambda *r: '<table class="keys"><tr><th>N64</th><th>What it does</th><th>Keyboard</th><th>Gamepad</th></tr>' + "".join(f'<tr><td><kbd>{a}</kbd></td><td>{b}</td><td>{c}</td><td>{d}</td></tr>' for a, b, c, d in r) + "</table>"

page("Welcome to the night", f'''<p class="lead">It is past midnight. The shops are lit, the streets are wet, and all you have is a tired Tenshi and no name. Eight crews own this city. Take it from them.</p>
{shot(itch("04-bridge"))}
<p>Street Racer 64 is an open-world racer for the Nintendo 64. Drive where you like, race where the holograms glow, spend what you win on parts, paint and thirty vehicles, and follow a campaign of eight chapters. With NetCart, up to four players share one city.</p>
<div class="box"><h3>Drive safely</h3><p>These streets, crews and brands are invented, and so is the way people drive here. On real roads keep to the limit, wear your belt and leave the racing to tracks.</p></div>''')

page("Getting started", shot(itch("03-title"), "", "half") + '''<h3>On a PC, with NetCart Desktop</h3><ol><li>Unzip the download and start <b>Play Street Racer 64.bat</b> (Windows) or <b>play.sh</b> (Linux).</li><li>NetCart Desktop opens with the game chosen. Pick <b>Play offline</b>, or host or join an online game, and press Start.</li><li><b>Esc</b> opens the emulator's own menu, <b>F11</b> is full screen.</li></ol>
<p>The app picks its fastest core, ares, by itself. That one needs a graphics card with Vulkan; without it the app plays on Mupen64Plus. Intel Mac: see the itch.io page.</p>
<h3>On another emulator</h3><p>Use the ROM, <b>street_racing_64.z64</b>. It needs the <b>Expansion Pak</b> (8 MB of memory), and saves to the cartridge's <b>SRAM, 256 kbit</b>. It runs in the ares emulator. </p><h3>On a real N64</h3><p>Put the ROM on a flash cart, set the save type to <b>SRAM, 256 kbit</b>, and fit the <b>Expansion Pak</b>. A player confirmed it on a European (PAL) N64 with a SummerCart64. If the game ever stops there, it shows a short line: send it to us in a comment on the itch.io page.</p>
<h3>The title screen</h3><p>START skips the opening film. Then pick <b>NEW GAME</b> or <b>CONTINUE</b> for the campaign, <b>QUICKPLAY</b> for any race right away, <b>NETCART</b> to play with others (when a NetCart is there), <b>ACHIEVEMENTS</b>, or <b>OPTIONS</b> for the volumes, KM/H or MPH, the controls and the <b>DIFFICULTY</b>: how hard rivals drive, from EASY, where they give you room, to EXTREME, where they shove. Prizes are the same on every level.</p>
<h3>Saving</h3><p>The game saves by itself after races, purchases and finds. <b>START, SAVE GAME</b> saves whenever you like. There is one save; NEW GAME asks before it replaces it.</p>
<h3>Analog triggers and rumble: OPX</h3><p>In NetCart Desktop, set <b>OPX in the expansion port</b> to <b>With your gamepads</b>. Then the <b>right and left trigger</b> are gas and brake, by how far you pull them, <b>LB</b> is the handbrake and shifts up in drag races, <b>RB</b> is nitrous, <b>A</b> enters places, <b>X</b> or <b>Back</b> opens the map, <b>Y</b> changes the camera, <b>B</b> looks back and the left stick, pressed in, is the <b>horn</b>. OPX is an open design for an N64 adapter, without hardware yet.</p>''')

page("Controls", keys(("Stick", "Steer", "A D", "Left stick"), ("A", "Gas. In menus: choose", "U", "A"), ("B", "Brake, then reverse. In menus: back", "O", "X"), ("Z", "Handbrake. In drag races: shift up", "Space", "Left trigger"),
     ("R", "Nitrous", "E", "RB or right trigger"), ("C left", "City map", "J", "Right stick left"), ("C right", "Enter a race or shop, challenge a rival", "L", "Right stick right"), ("C up", "Change the camera", "I", "Y"), ("C down", "Look back", "K", "B"),
     ("D-pad up", "Stereo on or off, once you own one", "Arrow up", "D-pad up"), ("L", "Frame counter. D-PAD layout: handbrake", "Q", "LB"), ("Start", "Pause", "Enter", "Start")) + '''
<p>Keyboard and gamepad are NetCart Desktop's; the gamepad names are an Xbox controller's. Hold left Shift to steer gently with the keyboard. Menus take the D-pad (arrow keys) or the stick.</p>
<h3>The D-PAD layout</h3><p>Set <b>CONTROLS</b> to <b>D-PAD</b> in the options, and the D-pad steers and <b>L</b> does what Z does. Tap for small corrections, hold for full lock. The stereo and the frame counter are then in the pause menu's options.</p>
<h3>Drifting</h3><ol><li>Come to the corner with some speed and start to turn.</li><li><b>Tap Z.</b> The tail steps out. Turning alone never starts a slide.</li><li>Hold the gas and steer to shape it.</li><li>Straighten up. The points count when the slide ends cleanly; touch anything and they are gone.</li></ol>
<h3>Nitrous</h3><p>Hold R with your foot on the gas. The bottle fills up by itself, and much faster while you slide.</p>''')

marks = [(18, 7, 1), (33, 21, 2), (56, 12, 3), (73, 7, 4), (14, 63, 5), (85, 60, 6), (72, 95, 7)]
page("On the screen", f'<div class="hud"><img src="{pic(itch("01-street-race"), 1100)}">' + "".join(f'<span style="left:{x}%;top:{y}%">{n}</span>' for x, y, n in marks) + '''</div>
<table class="list"><tr><td>1</td><td><b>Your place</b> in the race</td></tr><tr><td>2</td><td><b>The board:</b> who is where, and the gaps in seconds. In a drift event, the scores</td></tr><tr><td>3</td><td><b>The arrow</b> points along the route. Follow it, in races and to places you pick on the map</td></tr><tr><td>4</td><td><b>Time</b>, and the distance to go</td></tr><tr><td>5</td><td><b>Small map.</b> A red square is a rival</td></tr><tr><td>6</td><td><b>Rev counter</b> with gear and speed. A turbo adds a boost gauge</td></tr><tr><td>7</td><td><b>Nitrous</b> left in the bottle</td></tr></table>
<h3>Rep, looks, performance, rank</h3><p><b>Rep</b> opens races, parts and vehicles; you earn it by racing. <b>Looks</b> come from paint, kits, neon and the rest, and make rep come faster. <b>Performance</b> comes from parts. <b>Driver rank</b> is how your races go, the latest counting most. Looks, performance and rank each pay a cash reward three times on the way up.</p>''')

page("Your first night", f'''{shot("manual/img/drive.png")}<ol><li>Press <b>C left</b> for the map. Move the marker to a race and press A. An arrow now shows the way.</li><li>Drive into the hologram and press <b>C right</b>. Win, or come close: second and third pay too.</li><li>Go to <b>REDLINE</b>, the red shop with the wrench, and buy your first parts. Tyres help in every corner.</li><li>Look for a <b>red square</b> on the small map: a rival. Pull up close, press C right, and beat them.</li><li>On the map press <b>R</b> for your chapter's goals. When all are met, the boss waits under a crown.</li></ol>
<div class="box"><h3>Out there</h3><p><b>Green holograms</b> are cash: 48 of them, half in the city and half on the hillside. <b>Light bulbs</b> are tips. A marker that comes with a clock is a <b>special event</b>: see page 12. Each can be picked up once, and the map counts them. Stuck? START has <b>BACK ON THE ROAD</b>, and in a race BACK ON THE ROUTE. Both are free.</p></div>''')

page("The map", f'''<div class="two">{shot(itch("15-city-map"), "The city map: C left")}{shot("manual/img/worldmap.png", "The whole map: Z on the map")}</div>
<table class="list"><tr><td>A</td><td>Set the arrow to the place under the marker, or take it off</td></tr><tr><td>Z</td><td>The whole map: every area, where you are, and how many races you have won in each</td></tr><tr><td>R</td><td>Your campaign: chapter, goals and boss</td></tr><tr><td>B</td><td>Back to the road</td></tr></table>
<p>The line under the map says what the race is, what it pays, your best result, and how much rep it asks for if it is still closed. You always see the races for the vehicle you are driving: <b>change vehicle and the city changes too.</b></p>
<h3>Class and tier</h3><p>There are two classes. <b>Street</b> is cars, light trucks and exotics. <b>Heavy</b> is SUVs and medium trucks. Each has its own races in tiers C, B, A and S, and you only ever meet rivals of your own class and tier.</p>
<p>Parts lift a vehicle step by step. A C goes to C+ and B, a B to B+, A and A+, an A to A+, and an S to S+. The Tenshi you start with can go one further, to B+. The shop warns you before a part moves you up a tier.</p>''')

page("Races", f'''<div class="two">{shot(itch("14-campaign"))}{shot(itch("11-drag-race"))}</div>
<table class="list wide"><tr><td>Sprint</td><td>From here to there, through the traffic. First one home</td></tr><tr><td>Circuit</td><td>Laps. Brakes and grip win these</td></tr><tr><td>Drag</td><td>An eighth, a quarter or half a mile, and you shift. Hold the revs in the green until GO, then press Z each time the bar reaches the green: PERFECT</td></tr><tr><td>Drift</td><td>On the drift grounds. Points for sliding, against the clock and three scores to beat. Hitting anything loses the slide you are in</td></tr><tr><td>Speed traps</td><td>At the airport and on the highway, there among the traffic. Alone and flat out: the speeds the traps show are added up</td></tr><tr><td>Sponsor race</td><td>At the raceway on seven layouts, at Mudhound Rally Park, at Summit Clubhouse on the hillside and VIP Lounge at the airport. Each sponsor pays a bonus for your first win</td></tr><tr><td>Rival</td><td>One on one, right where you meet, for half the rep of a race. For pink slips instead, if you turn that on</td></tr></table>
<p>Turn arrows are light: drive right through them. So are the checkpoints, and they come after the turns. There are <b>352 races</b>, 44 for each class and tier: ten in the city, five each on the hillside and at the airport, six on the highway, sixteen for sponsors and two endurance races. Winning one again pays a quarter of its rep.</p>
<div class="box"><h3>Sponsor deals</h3><p>Once a chapter, a sponsor offers you a deal. Go to that race, press <b>R</b> to sign, then win that race for two to three times the prize. Later sponsors want to see looks first.</p></div>''')

page("The world", f'<img class="map" src="{pic("manual/img/map.jpg")}">', "full")
page("Five places to drive", f'''<div class="two">{shot(itch("06-hillside"))}{shot(itch("08-highway"))}</div><div class="two">{shot(itch("09-airport"))}{shot(itch("10-raceway"))}</div>
<table class="list wide"><tr><td>City</td><td>Seven by seven streets over hills. Fast cars leave the ground on the crests: land straight. A tunnel, an elevated freeway, and a flat, fast road along the bay</td></tr><tr><td>Hillside</td><td>Over the red bridge. Switchbacks, wide curves, and narrow lanes through the old town. Opens when you beat KIRA (chapter 2)</td></tr><tr><td>Highway</td><td>A five kilometer ring, three lanes each way, among fast traffic. Two ways in from the city. Open from the start</td></tr><tr><td>Airport</td><td>Through the gate in the north of the highway. Two runways, a banked speedway, hangars you can drive through. Opens when you beat ENZA (chapter 5)</td></tr><tr><td>Raceway</td><td>One circuit whose sections open and close. Red fences of light show which roads are shut</td></tr></table>''')

page("Drift grounds", f'''{shot(itch("02-drift"), "", "wide3")}<div class="two">{shot(itch("16-parking-garage"))}{shot(itch("17-container-yard"))}</div>
<p>Three places made for sliding. Every drift event of the city takes you to one of them, each on a route of its own. Follow the arrow and the signs.</p>
<table class="list wide"><tr><td>Parking garage</td><td>Four levels with ramps, pillars, parked cars and a spiral</td></tr><tr><td>Stadium</td><td>Full stands, screens, and barriers that are set up differently for each event: tight lanes, rings and hairpins. They are solid</td></tr><tr><td>Container yard</td><td>Alleys between stacks of containers, under the cranes, along the water</td></tr></table>
<h3>Heavy crashes</h3><p>Hit someone or a wall really hard, and the car is thrown about, even over its roof. You have no control until it is back on its wheels, about two seconds later. Rivals crash the same way. Taps and scrapes never do this.</p>''')

EVENTS = [("Midnight Highway Showdown", "Four rear-wheel drive cars of B+ or better on the highway, in heavy traffic, for pink slips"), ("Drift or Die", "Down the hillside for drift points. The rails don't hold: over the edge is out"),
          ("Quarter Mile Test", "Wait for the light, launch, shift. Your records are kept"), ("Autocross", "Gates of cones. A cone costs a second, a missed gate two"), ("Outrun", "No route: get in front of your rival, then get away"), ("Highway Speed Run", "Four speed traps among the traffic"),
          ("Dirt Rally", "Held at the rally park, for all-wheel drive and heavy vehicles. You have eight minutes to get there"), ("Demolition Derby", "The last car rolling wins"), ("Car Show", "Three judges look at your style and tonight's theme"), ("Dyno Contest", "Press A where the power peaks"),
          ("Courier Run", "A parcel, a clock, and every knock costs pay"), ("Near Miss Hunt", "Pass the traffic as close as you dare, above 80 km/h"), ("Barn Find", "A forgotten car, and only WARMER and COLDER to go by. Find it and it is yours")]
page("Special events", f'''<div class="two">{shot("manual/img/event.png")}{shot(itch("22-autocross"))}</div>
<p>Every few minutes something is going on somewhere. A marker and an icon on the map show where, and a clock how long it waits. Drive there, press <b>C right</b> and read the card; you can still leave. The first one comes after about a minute of driving. In a shared online city there are none.</p>
<table class="list wide small events">''' + "".join(f"<tr><td>{a}</td><td>{b}</td></tr>" for a, b in EVENTS) + "</table>")

page("Pink slips and the Rust Bowl", f'''<div class="two tight">{shot("manual/img/pinks.png")}{shot(itch("21-midnight-showdown"))}</div>
<p>At the <b>Midnight Highway Showdown</b> everybody brings a pink slip. Win, and one of the other three is yours, at random; now and then a tier S car is among them. Anything but first, and <b>your car is gone with every part on it.</b> Leaving the race is losing it. The game warns you twice before you start.</p>
<p>Want more of that? Set <b>RIVAL PINK SLIPS</b> in the options, and rivals in the traffic race you for your car instead of money. It is off until you turn it on. Your first car is never at stake, and it always takes you home.</p>
<div class="two tight">{shot(itch("19-rust-bowl"))}{shot(itch("20-demolition-derby"))}</div>
<h3>The Rust Bowl</h3><p>Demolition derbies, any time, behind the gate between REDLINE and YOUR GARAGE. Eight vehicles of your class and tier in a ring, until one still runs. There are four derbies for each class and tier, each harder than the last. Finish in the top three to open the next one. The first win of each pays a bonus, and the crowd pays for every wreck.</p>
<ul><li><b>Health</b> comes from weight and tier. <b>Armor</b> comes from the kind of vehicle, body kits, wide tyres and suspension parts.</li><li>Ram with your tail, and aim for doors. Save your nose: at half health the engine loses power.</li><li>Don't hide. 30 seconds without a hit and you are out. Repairs are free.</li></ul>''')

page("The police", f'''<div class="two tight">{shot(itch("23-police-chase"))}{shot(itch("24-police-highway"))}</div>
<p>Four patrol cars are always on the road, and the maps show them. Speed or crash where one sees you, and the <b>heat bar</b> over the small map fills. When it is red, they come after you. They leave you alone until you have driven two races.</p>
<h3>Getting away</h3><ul><li>The heat stays up while anybody sees you. Out of sight it cools slowly, in a <b>hiding spot</b> rapidly. When the bar is empty, you got away.</li><li>Hiding spots stand under small domes of light: parking garages and alleys in the city, tracks into the trees on the hillside, hangars and corners at the airport. In a chase the arrow and the maps show them. One only hides you <b>once they have lost sight of you</b>, and rests for a while afterwards.</li><li>The highway has none. Get far ahead, take an exit, or fight.</li></ul>
<h3>Fighting back</h3><p>Police cars take damage, yours does not. Ram them, or lead them into walls and traffic. It takes several hits. When one is out, another comes a few seconds later: that is the time to hide.</p>
<h3>What to expect</h3><ul><li>The longer it lasts, the more of them come: up to three on EASY, four on NORMAL, five above that. A patrol you pass joins in, and the traffic makes way for their sirens.</li><li>Your <b>scanner</b> says when they spot you, call for backup, lose you and find you again.</li><li>Stand still next to them, or land on your roof there, and you are <b>busted</b>. That costs a small fine, never a car. Getting away pays rep, and more for each police car you knocked out.</li><li>Shops and races stay closed until you have lost them. <b>POLICE</b> in the options turns them off.</li></ul>''')

page("Street races and the law", f'''{shot(itch("33-street-race-police"), "", "wide2")}
<p>Racing in the street is <b>illegal</b>: every race at a hologram in the city, on the highway and on the hillside, rivals in the traffic, bosses, and the events Highway Speed Run and Outrun.</p>
<ul><li>If a patrol is near the start, your scanner says <b>STREET RACE REPORTED</b>. You gain some heat, and patrols come looking for you with lights and sirens.</li><li>Once one of them sees you, the chase is on. If nobody finds you within about half a minute, they stand down.</li><li>Caught before the line, you lose the race and pay the usual small fine.</li><li>The chase goes on after the finish. Lose them as always.</li></ul>
<h3>The finish</h3><p>A street race ends without stopping you. You keep the wheel, your rivals drive on, the traffic comes back, and place, prize and rep show at the right for eight seconds.</p>
<h3>Legal races</h3><p>No police at the raceway, the airport, the rally park, the drift grounds and the Rust Bowl, in endurance races, sponsor races, the Street Cup and the other special events. None either in races for pink slips, time trials, Quickplay and online.</p>''')

page("Dirt, distance and time", f'''<div class="two">{shot(itch("25-rally-park"))}{shot(itch("26-pit-stop"))}</div>
<h3>Mudhound Rally Park</h3><p>On the hillside, through the timber gate. Twelve sections of dirt open and close into ten layouts, with jumps, a quarry and a creek crossing, for 32 sponsored rallies. Loose ground makes cars slide more and brake later: slow down before the bend, not in it. All-wheel drive helps.</p>
<h3>The Speedway: endurance races</h3><p>At the gate next to the airport's banked track, any time. Every class and tier has a short race of about five minutes and a long one of about ten.</p>
<ul><li><b>TIRES</b> and <b>FUEL</b> at the bottom of the screen show what is left. Turns, slides and spinning wheels eat tread; the pedal and nitrous drink fuel. Worn tyres slide, and an empty tank only crawls.</li><li>Your crew calls when it is time. The <b>pit lane</b> is on the left of the straight. Drive in and let go of the gas: the car keeps to 80 km/h by itself and stops at the gold light.</li><li>Four tyres take about six seconds, a full tank eight. Press the gas to leave early with less fuel.</li><li>Rivals stop too, each on a plan of its own. When the winner is home, everybody finishes the lap they are on.</li></ul>
<h3>Speed traps on the highway</h3><p>One race for each class and tier, alone against four traps among the traffic. The speeds they show are added up.</p>
<h3>Time trials</h3><p>Press <b>D-pad down</b> at a sprint, circuit or drag race, or <b>Z</b> in a list of sponsor races, to drive it alone on empty roads against times for bronze, silver and gold. Each new medal pays. A time from the race itself counts, too.</p>''')

page("Achievements and photos", f'''{shot(itch("18-achievements"), "", "wide2")}<h3>Achievements</h3><p>There are 70, in six groups: collection, tuning, racing, driving, exploring and special events. Most have three or four steps, which makes 260 in all, and every step pays cash and rep. Find them on the title screen or in the pause menu; left and right change the group. What your save already holds counts at once.</p>
<h3>Photo mode</h3><p>START, <b>PHOTO MODE</b> stops the world and lets the camera fly around your vehicle, with nothing else on the screen.</p>
<table class="list wide"><tr><td>Stick</td><td>Look around</td></tr><tr><td>C buttons</td><td>Fly forward, back and sideways</td></tr><tr><td>R, Z</td><td>Up and down</td></tr><tr><td>A</td><td>Zoom</td></tr><tr><td>D-pad</td><td>Left: open the doors. Up: the hood. Down: the trunk. Right: pose the hydraulics</td></tr><tr><td>L</td><td>Goes through doors, hood and trunk one by one</td></tr><tr><td>B</td><td>Back to the pause menu</td></tr></table>''')

page("Shops and the Street Cup", f'''<div class="two">{shot("manual/img/dealer.png")}{shot(itch("12-paint-shop"))}</div>
<table class="list wide"><tr><td>REDLINE</td><td>Performance parts: engine, turbo, tyres, brakes, weight, nitrous, gearbox, suspension. Three levels each; level 2 asks for 40 rep, level 3 for 200</td></tr><tr><td>MOTOR ROW</td><td>Thirty vehicles. Hold R to hear the engine</td></tr><tr><td>WIDEBODY</td><td>Body kits, bumpers, skirts, spoilers, wider tyres</td></tr><tr><td>CHROMA</td><td>Sixteen colors, pearl and color shift, twenty decals</td></tr><tr><td>BASSLINE</td><td>Tinted glass, visors, sunroofs, neon, and a stereo for the road</td></tr><tr><td>Four more</td><td>In buildings: see the next page</td></tr><tr><td>DIALED IN</td><td>Tuning and the dyno</td></tr><tr><td>YOUR GARAGE</td><td>Every vehicle you own. Pick the one to drive</td></tr></table>
{shot(itch("07-garage"), "", "half")}<p>The hillside has shops and a garage of its own, so you need not drive back.</p>
<h3>The Street Cup</h3><p>Tournaments, any time, in the hall with the golden cup on its roof, one block north of YOUR GARAGE. Choose a vehicle and a cup of its class and tier: bronze has three races, silver four, gold five, always against the same three rivals. <b>First is worth 10 points and second 5. Third costs 2 and fourth 5.</b> The most points take the cup; first or second place opens the next one.</p>''')

page("Build your own", f'''<div class="two tight">{shot(itch("28-wide-body"))}{shot(itch("29-carbon-hood"))}</div>
<p>Four shops are <b>inside buildings</b>. Drive in as into a parking garage; the city map shows them. In every shop the camera goes to the part you are changing.</p>
<table class="list wide"><tr><td>WIDEBODY</td><td>Five street kits and five wide ones. Front bumper, rear bumper and side skirts are also sold one by one, to mix as you like. Nine spoilers</td></tr><tr><td>CHROMA</td><td>Stripes, flames, lightning, tribal, claw marks, camo, a checkered flag and more, over the sides, hood and roof, in any color</td></tr><tr><td>BLACKWEAVE</td><td>Hoods with vents, bulges and scoops, roof scoops, mirrors, and carbon fibre for almost everything</td></tr><tr><td>DEEP DISH</td><td>Eight designs of rims, wide tyres, exhaust tips and side pipes</td></tr><tr><td>HIGH BEAM</td><td>Four designs each of headlights and tail lights, and headlights in other colors</td></tr></table>
<div class="two tight">{shot(itch("32-hydraulics"))}{shot(itch("31-open-doors"))}</div>
<h3>LOW SOCIETY: hydraulics</h3><p>Stand still, hold <b>Z</b> and move the stick. <b>BASIC</b> goes up and down, <b>INTERMEDIATE</b> also lifts either end or side, <b>ADVANCED</b> each corner, and <b>R</b> makes it hop. They ask for 40, 160 and 400 rep.</p>''')

page("Tuning and the dyno", f'''<div class="two">{shot("manual/img/tuning.png")}{shot(itch("13-dyno"))}</div>
<p><b>DIALED IN</b> keeps a setup for every kind of race: STREET, CIRCUIT, SPRINT, DRAG and DRIFT. <b>AUTO</b> picks the best one for the race you enter. <b>CUSTOM</b> is yours, saved with the vehicle.</p>
<table class="list wide small"><tr><th>Part</th><th>Level 1 opens</th><th>Level 2</th><th>Level 3</th></tr><tr><td>Suspension</td><td>Ride height, camber</td><td>Sway bars</td><td>Caster, stiffness</td></tr><tr><td>Brakes</td><td>Brake bias</td><td>ABS</td><td>Traction control</td></tr><tr><td>Engine</td><td>Timing</td><td>Fuel mix</td><td>Rev limit</td></tr><tr><td>Turbo</td><td>Boost</td><td>Turbo size</td><td></td></tr><tr><td>Gearbox</td><td>Final drive</td><td>Gear spread</td><td>Every gear</td></tr><tr><td>Nitrous</td><td>Flow</td><td>Bottle heat</td><td></td></tr></table>
<h3>Reading the dyno</h3><p>It runs your vehicle on rollers and draws power (gold) and torque (blue) as the revs climb. The result shows the peaks, the power band, the air to fuel mix and more, next to the run before.</p>
<p><b>KNOCK</b> means too much timing for this boost: take some off. <b>LEAN</b> means it wants more fuel, <b>RICH</b> less. When it says <b>TUNED SPOT ON</b>, leave it alone.</p>
<div class="box"><p><b>Traction control stops every drift.</b> For drift events use the DRIFT setup, or switch it off.</p></div>''')

page("Street class", '<p>Cars, light trucks and exotics. S is hardly quicker than A. You pay for the stares.</p>' + vehicles(False))
page("Heavy class", '<p>SUVs and medium trucks. You will need one in chapter 4.</p>' + vehicles(True) + shot("manual/img/truck.png", "", "wide1") )
page("The campaign", '<p>Meet a chapter\'s goals and its boss waits in the city, in a vehicle of your class and tier. Goals count wins in different races, and there is always a race open that counts. The last goal of each chapter is to win a special event.</p>' + crews)

page("Quickplay and NetCart", f'''{shot("manual/img/quickplay.png", "", "half")}<h3>Quickplay</h3><p>Pick class, tier, race and a stock vehicle, and go. Everything is open, and your save is left alone. The last entry under RACE is a demolition derby, for one player.</p>
<h3 class="clear">NetCart: up to four players</h3><p>NetCart is an adapter for the N64's cartridge slot that links consoles. The hardware is still in development; NetCart Desktop has it built in and plays over the internet.</p>
<ol><li>One player picks <b>Host online game</b> in NetCart Desktop. The others pick <b>Join online game</b> and type the host's address. Over the internet the host forwards UDP port 6464 on the router.</li><li>In the game, everyone picks <b>NETCART</b>. The host takes HOST A GAME, the others FIND A GAME.</li><li>The host picks <b>QUICK RACES</b> or <b>CAMPAIGN</b>.</li></ol>
<p><b>Quick races:</b> the host picks the race, everyone their vehicle. Bots take the empty places.</p>
<p><b>Campaign:</b> you all drive in the host's city, each from your own save. Names hover over the cars. Meet at a race and press C right to ask the others in. If everyone's vehicle fits the race's class and tier it pays money and rep; any other mix is a friendly race.</p>
<p>If someone leaves or the line drops, a bot takes their wheel and your race goes on. Everyone needs the same version of the game. Special events, derbies and the police are for one player.</p>{shot(itch("05-four-players"), "Four consoles in one race", "mid")}''')

page("Street wisdom", '''<ul><li>Big brakes win circuits. Power and long gears win on the ring road.</li><li>Grass is slippery. Keep your wheels on the road when it counts.</li><li>Level 2 brakes bring ABS, level 3 traction control. Turn both off to drift.</li><li>Water on one side means you are on the south ring. It is flat, and good for speed.</li><li>A race you lost stays open. Come back with better tyres.</li><li>Hold C down before you change lanes.</li></ul>
<h3>If something is wrong</h3><table class="list wide"><tr><td>Windows warns about the app</td><td>NetCart Desktop is not code-signed. Click More info, then Run anyway</td></tr><tr><td>It asks for the Expansion Pak</td><td>Set the emulator to 8 MB of memory. NetCart Desktop does so by itself</td></tr><tr><td>NO SAVE CHIP</td><td>Set the save type to SRAM, 256 kbit</td></tr><tr><td>Nobody finds your game</td><td>Allow NetCart Desktop in the firewall, forward UDP port 6464, and check that all have the same version</td></tr><tr><td>It runs slowly</td><td>Update the graphics driver so the ares core can run, and plug the laptop in</td></tr></table>
<h3>Credits</h3><p>Game and NetCart by <b>Xenocide21</b>, built with AI assistance (Claude), which made the code, art, vehicles, music and sounds. Made with libdragon and Tiny3D. Fonts: Saira Stencil One and Silkscreen, SIL Open Font License.</p>
<p>All vehicle makes, brands, shops and people are invented. Not made, licensed or endorsed by Nintendo. Nintendo 64 is a trademark of Nintendo.</p>
<p>Source: <a href="https://github.com/xenocide21/Street-Racing-64">github.com/xenocide21/Street-Racing-64</a><br>NetCart: <a href="https://github.com/xenocide21/N64-NetCart">github.com/xenocide21/N64-NetCart</a></p>''')

CSS = '''@font-face{font-family:Head;src:url(FONTS/SairaStencilOne-Regular.ttf)}@font-face{font-family:Pix;src:url(FONTS/Silkscreen-Regular.ttf)}
@page{size:148mm 210mm;margin:0}*{box-sizing:border-box;margin:0;padding:0}body{font:8.6pt/1.42 Inter,"Segoe UI",Helvetica,Arial,sans-serif;color:#e4e2f2;-webkit-print-color-adjust:exact}
section{width:148mm;height:210mm;overflow:hidden;position:relative;break-after:page;background:linear-gradient(#1a1036,#0d0920 38%);padding:25mm 11mm 14mm}section:last-child{break-after:auto}
h1{position:absolute;left:0;right:0;top:0;height:18mm;padding:5.6mm 11mm 0;font:400 19pt/1 Head;color:#fff;background:linear-gradient(90deg,#33135c,#1a1036 85%);border-bottom:.8mm solid #ffce46}
footer{position:absolute;left:11mm;right:11mm;bottom:6mm;font:6.2pt Pix;color:#8d86b5;display:flex;justify-content:space-between}
h3{font:400 11.5pt/1.2 Head;color:#5ac8ff;margin:3mm 0 1mm}p{margin:0 0 1.8mm}.lead{font-size:10.6pt;color:#fff;line-height:1.45;margin-bottom:3mm}a{color:#5ac8ff;text-decoration:none}ol,ul{margin:0 0 2mm 5mm}li{margin-bottom:1mm}li::marker{color:#ffce46;font-weight:700}
b{color:#fff}.gold{color:#ffce46}figure{margin:0 0 2.6mm}figure img{display:block;width:100%;border:.3mm solid #4a3b80}figcaption:empty{display:none}figcaption{font:6.2pt Pix;color:#a9a2cf;margin-top:1mm}
.two{display:flex;gap:3mm}.two figure{flex:1}.half{width:46%;float:right;margin:0 0 2mm 4mm}.mid{width:44%;margin:1mm auto 0}.wide1{width:86%;margin:4mm auto 0}.wide3{width:62%;margin:0 auto 2.6mm}.wide2{width:78%;margin:0 auto 2mm}.clear{clear:both;padding-top:1mm}.box{border-left:1mm solid #ff3c8c;background:#2a1748;padding:2.4mm 3.4mm 1mm;margin:3mm 0;clear:both}.box h3{margin-top:0;color:#ff7db4}
table{border-collapse:collapse;width:100%;margin-bottom:2.4mm}td,th{text-align:left;vertical-align:top;padding:1.05mm 1.6mm;border-bottom:.2mm solid #35285f}th{font:6.2pt Pix;color:#a9a2cf}.list td:first-child{color:#ffce46;font:400 9pt/1.3 Head;width:9mm;white-space:nowrap}.wide td:first-child{width:27mm;white-space:normal}.small{font-size:8pt}.events td{padding:.8mm 1.6mm}.events td:first-child{width:44mm;font-size:8.4pt}.tight{width:88%;margin:0 auto}.tight figure{margin-bottom:1.6mm}.tight+p,.tight~ul{font-size:8.2pt}.tight~ul li{margin-bottom:.3mm}
.keys{font-size:8pt}.keys td{padding:.85mm 1.6mm}kbd{font:7pt Pix;color:#140c28;background:#ffce46;border-radius:.8mm;padding:.5mm 1.4mm;white-space:nowrap}
.cars{font-size:7.8pt}.cars td{vertical-align:middle;padding:.72mm 1.3mm}.cars i{font:5.6pt Pix;color:#a9a2cf;margin-left:1.6mm}.cars .badge{width:6mm;display:block;image-rendering:pixelated}.n{text-align:right}.t{font:400 11pt Head;text-align:center}.tC{color:#9fe08a}.tB{color:#5ac8ff}.tA{color:#ffce46}.tS{color:#ff5c9e}
.hud{position:relative;margin-bottom:3mm}.hud img{width:100%;display:block;border:.3mm solid #4a3b80}.hud span{position:absolute;transform:translate(-50%,-50%);width:6mm;height:6mm;border-radius:50%;background:#ffce46;color:#140c28;font:400 10pt/6mm Head;text-align:center;box-shadow:0 0 0 .5mm #140c28}
.crew{display:flex;gap:3.4mm;align-items:center;border-bottom:.2mm solid #35285f;padding:1.35mm 0}.crew img{width:14.5mm;image-rendering:pixelated}.crew h3{margin:0 0 .4mm;color:#fff}.crew p{margin:0;font-size:8pt}
.full{padding:0}.full h1,.full footer{display:none}.map{position:absolute;inset:0;width:100%;height:100%;object-fit:cover}
.cover{padding:0;background:#0d0920}.cover img.c{position:absolute;inset:0;width:100%;height:100%;object-fit:cover;object-position:96% 50%}.cover img.l{position:absolute;left:7%;width:86%;top:11mm}.cover:after{content:"";position:absolute;inset:0;background:linear-gradient(#0d0920e8,#0d092000 42%,#0d092000 62%,#0d0920f2 88%)}.cover img.l,.cover div{z-index:2}
.cover div{position:absolute;left:0;right:0;bottom:15mm;text-align:center;font:400 21pt/1.3 Head;color:#ffce46}.cover small{display:block;font:7.4pt Pix;color:#b8e4ff;margin-top:1.4mm}.toc{column-count:2;column-gap:7mm}.toc p{display:flex;justify-content:space-between;border-bottom:.2mm solid #35285f;padding:1mm 0;margin:0;break-inside:avoid}.toc span{color:#ffce46}'''


def main():
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(["python3", ROOT + "/tools/trailer/logo.py", d + "/logo.png"], check=True); Image.open(d + "/logo.png").resize((1000, 1000 * Image.open(d + "/logo.png").height // Image.open(d + "/logo.png").width), Image.LANCZOS).save(d + "/l.png")
        toc = '<h3>In this manual</h3><div class="toc">' + "".join(f"<p>{t}<span>{k + 2}</span></p>" for k, (t, _, _) in enumerate(PAGES) if k) + "</div>"
        PAGES[0] = (PAGES[0][0], PAGES[0][1].replace("<figure class=\"\">", '<figure class="half">'), ""); PAGES[0] = (PAGES[0][0], PAGES[0][1] + toc, "")
        html = f'<!doctype html><html lang="en"><meta charset="utf8"><title>Street Racer 64 Manual</title><style>{CSS.replace("FONTS", "file://" + ROOT + "/assets/fonts")}</style><section class="cover"><img class="c" src="{pic("itch/cover-scene.jpg")}"><img class="l" src="file://{d}/l.png"><div>INSTRUCTION MANUAL<small>FOR NINTENDO 64 - EXPANSION PAK REQUIRED</small><small>VERSION {VERSION}</small></div></section>'
        html += "".join(f'<section class="{c}"><h1>{t}</h1>{b}<footer><span>STREET RACER 64</span><span>{k + 2}</span></footer></section>' for k, (t, b, c) in enumerate(PAGES)) + "</html>"
        open(d + "/m.html", "w", encoding="utf8").write(html)
        chrome = os.environ.get("CHROME") or subprocess.run(["node", "-e", "console.log(require('playwright').chromium.executablePath())"], capture_output=True, text=True, check=True).stdout.strip()
        subprocess.run([chrome, "--headless", "--no-sandbox", "--disable-gpu", "--no-pdf-header-footer", "--allow-file-access-from-files", "--virtual-time-budget=8000", "--print-to-pdf=" + HERE + "/StreetRacer64-Manual.pdf", "file://" + d + "/m.html"], check=True, stderr=subprocess.DEVNULL)


if __name__ == "__main__":
    main()
