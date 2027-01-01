# nitro/parts.bin: what the player's own car is made of, its body and everything the shops bolt on, for all thirty vehicles. Run by convert.py.
# It starts with where each piece begins: PIECES for each vehicle in the order of src/car_parts.h of the N64 game, then eight rims, then the pictures for its sides. A piece is so many
# lists, each with what it is made of, which part of the car it belongs to and its polygons, then the list. All in white: the game mixes the colours in
import wave as _w
CP = open(SRC + "/src/car_parts.h").read(); PIECES = int(re.search(r"PIECES = (\d+)", CP)[1]); KINDS = {"paint": 0, "window": 1, "parts": 2, "lamps": 3, "stripe": 4, "graphic": 5, "rimsa": 2, "rimsb": 2}
TEX["graphic"] = TEX["decal"]
def part(M):
    out = b""; n = 0
    for key, m in M.items():
        if not m.patches: continue
        name, tag = key if isinstance(key, tuple) else (key, 0); tag &= 31; L = List()
        L.material("-" if name in ("paint", "window", "stripe") else name, attr("car", False, name == "window") & ~((63 << 24) if name == "graphic" else 0) | ((8 << 24) if name == "graphic" else 0))
        for verts, strips in m.patches:
            for s in strips:
                v = []
                for i in s:
                    q = verts[i]; nn = q[6] if len(q) > 6 else (0, 1, 0)
                    if name == "window": c = (22 + 50 * max(0, nn[1]), 26 + 56 * max(0, nn[1]), 44 + 70 * max(0, nn[1]))
                    elif name in ("paint", "stripe", "graphic"): c = shade([a * b / 255 for a, b in zip(WHITE, q[5])], nn)
                    else: c = q[5][:3]
                    v.append((*[int(round(a * 1024)) for a in q[:3]], int(q[3] * 16), int(q[4] * 16), col(c)))
                L.strip(v)
        out += struct.pack("<I", KINDS[name] | tag << 8 | L.npoly << 16) + L.words(); n += 1
    return struct.pack("<I", n) + out if n else b"", sum(1 for _ in M)
from multiprocessing import Pool
def one(n):
    q = G.VEHICLES[n]; r = [part(G.car(q, True))[0]]
    for g, k, b in G.car_parts.parts(q): r.append(b"" if g in ("SHOW", "FLAREFAR", "GRAPHICFAR") else part(b.meshes())[0])
    return r
with Pool() as pool: made_ = pool.map(one, KEYS, chunksize=1)
assert all(len(m) == PIECES for m in made_), (len(made_[0]), PIECES)
pics = re.findall(r'"(\w+)"', re.search(r"DECAL_FILE\[\] = \{(.*?)\}", open(SRC + "/src/render.c").read())[1])
rims_ = [part(G.rim(k, 10))[0] for k in range(8)] + [part(G.wheel(10))[0]]
pictures = [((np.array(Image.open(f"{SRC}/assets/gfx/d_{n}.i4.png").convert("L").resize((128, 64))) >> 3) << 3).astype(np.uint8).tobytes() for n in pics]
flat = [x for m in made_ for x in m] + rims_ + pictures; at_ = 4 * (len(flat) + 1); wh_ = [at_]
for x in flat: at_ += len(x); wh_.append(at_)
open(OUT + "/../nitro/parts.bin", "wb").write(struct.pack("<%dI" % len(wh_), *wh_) + b"".join(flat)); big = max(len(x) for x in flat[: len(made_) * PIECES + 8])
# the radio: one loop of music
q_ = np.frombuffer(open(SRC + "/assets/data/radio.bin", "rb").read(), ">i2"); z_ = adpcm(q_[: len(q_) & ~7]); open(OUT + "/../nitro/radio.bin", "wb").write(z_)
def polys_(x):
    n = struct.unpack_from("<I", x)[0] if x else 0; k = 4; t = 0
    for _ in range(n): h_, w_ = struct.unpack_from("<2I", x, k); t += h_ >> 16; k += 8 + 4 * w_
    return t
near_ = [polys_(m[0]) for m in made_]; first_ = dict(re.findall(r"PIECE_(\w+) = (\d+)", CP)); first_["NEAR"] = 0
print("parts:", at_ // 1024, "KB, largest", big, "bytes, bodies", max(len(m[0]) for m in made_), "; radio", len(z_) // 1024, "KB; polygons of the bodies", near_); print("  polygons of the TENSHI's parts", {k: [polys_(x) for x in made_[0][int(v): int(v) + 5]] for k, v in first_.items() if k != "NEAR"})
LOOKS_H = "#define RIMS_AT %d\n#define PICTURES_AT %d\n#define PARTS_ALL %d\n#define PIECE_MOST %d\n#define RADIO_SIZE %d\n" % (30 * PIECES, 30 * PIECES + 9, len(flat), big + 3 & ~3, len(z_))
