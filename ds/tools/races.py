"""Every city race of Street Racer 64's src/race_table.h: python3 tools/races.py <its folder>. Sprints, circuits and drag races; the first twelve keep their places, old saves count on it"""
import re, sys, os, math
src = sys.argv[1] + "/src/"; KEYS = re.findall(r"V_(\w+)", re.search(r"enum \{ (V_TENSHI.*?)NUM_VEHICLES", open(src + "garage.h").read(), re.S)[1])
first, rest = [], []
for l in open(src + "race_table.h"):
    if not re.search(r"RT_(SPRINT|CIRCUIT|DRAG)", l) or ".layout" in l or "TIER_" not in l: continue
    G = lambda p, d=None: (lambda m: m[1] if m else d)(re.search(p, l)); at = G(r"TIER_\w, \d+, \{ (.*?) \}, \.prize"); kind, cls, tier = G(r"RT_(\w+)"), G(r"CLASS_(\w+)"), "CBAS".index(G(r"TIER_(\w)")) + 1
    veh = [KEYS.index(v) for v in re.findall(r"V_(\w+)", G(r"\.veh = \{(.*?)\}"))]
    row = '    { "%s", { %s }, %s, %d, %d, %d, { %s }, %s, %d, %sf, %s, %s, %s, { %s } },' % (G(r'"([^"]+)"'), G(r'\{ ("\w+", "\w+", "\w+") \}'), kind, 1 if cls == "STREET" else 2, tier, at.count("{"), at, G(r"\.laps = (\d)", 0), int(G(r"\.dist = (\d+)", 402)) if kind == "DRAG" else 0, G(r"\.hard = ([\d.]+)"), G(r"\.prize = (\d+)"), G(r"\.need = (\d+)"), G(r"\.rep = (\d+)"), ", ".join(map(str, veh)))
    (first if cls == "STREET" and tier < 3 and kind != "DRAG" else rest).append(row)
# the highway's: 40 races and 8 speed traps. Their crossings are left out; dist is the way from the line to the finish
HW = re.findall(r"HW_(\w+)", re.search(r"enum \{ (HW_.*?)HIGHWAY_SECTIONS", open(src + "highway_names.h").read())[1]); hl = open(src + "highway_line.h").read(); FR = [int(v) for v in re.search(r"FROM\[\] = \{(.*?)\}", hl)[1].split(",")]; PT = [(int(a) / 16, int(b) / 16) for a, b in re.findall(r"\{ (-?\d+), (-?\d+) \}", hl[hl.index("HIGHWAY_LINE[]"):])]
LAY = {}
for m in re.finditer(r"\[LAYOUT_(\w+)\] = \{ (\".*?\", \".*?\"), \{(.*?)\}, \.highway = true, \.open = (\w+), \.line = (\d+)", open(src + "track.c").read()):
    s = [HW.index(w) for w in re.findall(r"W\((\w+)\)", m[3])]; p = [q for r in s for q in PT[FR[r]:FR[r + 1]]]; LAY[m[1]] = (len(LAY) + 1, s, m[4] == "true", int(m[5]), sum(math.dist(a, b) for a, b in zip(p, p[1:] + ([] if m[4] == "true" else p[:1]))))
race, trap, km = [], [], []
for l in open(src + "race_table.h"):
    m = re.search(r"\.layout = LAYOUT_(\w+)", l)
    if not m or m[1] not in LAY or not re.search(r"RT_(SPRINT|CIRCUIT|SPEED)", l): continue
    G = lambda p, d=None: (lambda m: m[1] if m else d)(re.search(p, l)); kind, cls, tier = G(r"RT_(\w+)"), G(r"CLASS_(\w+)"), "CBAS".index(G(r"TIER_(\w)")) + 1; n, s, opn, line, long = LAY[m[1]]; laps = int(G(r"\.laps = (\d)", 0)); d = long * laps if not opn else long - line - 300
    veh = [KEYS.index(v) for v in re.findall(r"V_(\w+)", G(r"\.veh = \{(.*?)\}", ""))] or [0, 0, 0]
    (trap if kind == "SPEED" else race).append('    { "%s", { %s }, %s, %d, %d, 0, { { 0 } }, %d, %d, %sf, %s, %s, %s, { %s }, %d, { %s } },' % (G(r'"([^"]+)"'), G(r'\{ ("\w+", "\w+", "\w+") \}'), kind, 1 if cls == "STREET" else 2, tier, laps, d, G(r"\.hard = ([\d.]+)"), G(r"\.prize = (\d+)"), G(r"\.need = (\d+)", 0), G(r"\.rep = (\d+)"), ", ".join(map(str, veh)), n, G(r"\.target = \{(.*?)\}", "0")))
print(len(race), "on the highway,", len(trap), "speed traps", {k: round(v[4]) for k, v in LAY.items()}); rest += race + trap
LAYS = "/* the highway's routes: how many roads, which, whether they end, where the line is */\nstatic const struct { uint8_t n, road[6]; bool open; short line; } WAY[] = { { 0 }, " + ", ".join("{ %d, { %s }, %d, %d }" % (len(s), ", ".join(map(str, s)), o, ln) for _, s, o, ln, _ in LAY.values()) + " };\n"
open(os.path.dirname(os.path.abspath(__file__)) + "/../source/races.h", "w").write("/* made by tools/races.py: name, rivals, kind, class, tier, crossings, laps, a drag race's metres, hard, prize, the rep it needs, the rep it pays, what the rivals drive */\nevent_t EVENT[EVENTS + 3] = {\n" + "\n".join(first + rest) + "\n};\n" + LAYS); print(len(first), len(rest), max(r.count("}") for r in first + rest))
