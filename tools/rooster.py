"""The Gallucci cockerel in the round, for the statue in the drift stadium. Unit height; it stands on y = 0 and looks along +z."""
import math

RED, WHITE, CREAM, YELLOW, GREEN, DARK, EYE = (214, 30, 40), (244, 240, 232), (226, 214, 196), (250, 180, 40), (20, 110, 84), (30, 54, 62), (16, 14, 18)
# along the back from the tail to the beak: z, y, half width, half height, colour
BODY = [(-.30, .50, .03, .04, CREAM), (-.24, .47, .12, .13, CREAM), (-.10, .42, .17, .17, WHITE), (.06, .42, .17, .17, WHITE), (.17, .50, .13, .14, WHITE), (.22, .62, .095, .10, WHITE), (.23, .74, .075, .08, WHITE), (.25, .84, .075, .075, WHITE), (.31, .86, .055, .055, WHITE), (.36, .85, .02, .02, YELLOW)]
# the tail's feathers: where each begins, bends and ends, (z, y), how wide, and its colour
TAIL = [((-.22, .46), (-.42, .74), (-.62, .62), .11, GREEN), ((-.20, .50), (-.33, .86), (-.54, .86), .11, DARK), ((-.17, .53), (-.22, .92), (-.38, 1.0), .10, GREEN)]
COMB = [(.17, .90), (.16, .99), (.205, .945), (.225, 1.03), (.265, .95), (.30, 1.01), (.325, .92), (.30, .88), (.20, .87)]

def rooster(sides=7):
    """quads as (four corners, colour, front only): corners counter-clockwise from the front"""
    out = []
    rings = []
    for k, (z, y, w, h, c) in enumerate(BODY):
        a, b = BODY[max(0, k - 1)], BODY[min(len(BODY) - 1, k + 1)]; dz, dy = b[0] - a[0], b[1] - a[1]; l = math.hypot(dz, dy); uz, uy = -dy / l, dz / l          # across the back, upwards
        rings.append([(w * math.sin(2 * math.pi * i / sides), y + uy * h * math.cos(2 * math.pi * i / sides), z + uz * h * math.cos(2 * math.pi * i / sides)) for i in range(sides)])
    for k in range(len(rings) - 1):
        for i in range(sides): j = (i + 1) % sides; out.append(((rings[k][i], rings[k + 1][i], rings[k + 1][j], rings[k][j]), BODY[k + (k > 0 and k < len(BODY) - 2 and 0)][4] if k < len(BODY) - 2 else YELLOW, True))
    for (a, b, c, w, col) in TAIL:                          # both feathers of a pair lean outwards
        for s in (1, -1):
            for p, q, o0, o1, t in ((a, b, .03, .07, 1.0), (b, c, .07, .11, .3)):
                n = (-(q[1] - p[1]), q[0] - p[0]); l = math.hypot(*n); n = (n[0] / l * w / 2, n[1] / l * w / 2); e = t if p == b else 1
                out.append((((s * o0, p[1] + n[1], p[0] + n[0]), (s * o0, p[1] - n[1], p[0] - n[0]), (s * o1, q[1] - n[1] * t, q[0] - n[0] * t), (s * o1, q[1] + n[1] * t, q[0] + n[0] * t)), col, False))
    for k in range(1, len(COMB) - 2, 2): out.append((tuple((0, y, z) for z, y in (COMB[k - 1], COMB[k], COMB[k + 1], COMB[-1] if k < 4 else COMB[-2])), RED, False))
    for s in (1, -1):
        out.append((((s * .03, .80, .29), (s * .03, .70, .27), (s * .02, .66, .31), (s * .02, .79, .34)), RED, False))                     # wattles
        out.append((((s * .078, .87, .245), (s * .078, .85, .245), (s * .07, .85, .275), (s * .07, .87, .275)), EYE, False))
        out.append((((s * .175, .50, .08), (s * .185, .38, .08), (s * .16, .36, -.20), (s * .15, .47, -.22)), CREAM, False))                 # a wing
        for a, b in (((.07, .30), (.08, .02)),): out.append((((s * a[0] - .018, a[1], .0), (s * a[0] + .018, a[1], .0), (s * b[0] + .018, b[1], .03), (s * b[0] - .018, b[1], .03)), YELLOW, False)); out.append((((s * a[0], a[1], -.018), (s * a[0], a[1], .018), (s * b[0], b[1], .048), (s * b[0], b[1], .012)), YELLOW, False))
        out.append((((s * .02 + s * .0, .012, .13), (s * .14, .012, .13), (s * .09, .012, -.05), (s * .07, .012, -.05)), YELLOW, False))
    return out

if __name__ == "__main__":
    # for the game: 64 units to the unit height's metre, corners in zigzag, light from above baked in
    import os
    Q = rooster(5); rows = []
    for c, col, _ in Q:
        u, v = [c[1][i] - c[0][i] for i in range(3)], [c[3][i] - c[0][i] for i in range(3)]; n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]); l = math.sqrt(sum(x * x for x in n)) or 1
        mid = [sum(p[i] for p in c) / 4 for i in range(3)]; up = n[1] / l * (1 if n[1] * (mid[1] - .45) > 0 else -1); f = .72 + .22 * up + .06 * abs(n[0] / l); rgb = [min(255, int(x * f)) for x in col]
        rows.append("{ { %s }, 0x%02X%02X%02XFF }" % (", ".join("{ %d, %d, %d }" % tuple(round(x * 1024) for x in c[i]) for i in (0, 1, 3, 2)), *rgb))
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/rooster.h"), "w").write("/* made by tools/rooster.py: the cockerel, 1024 units tall */\n#define ROOSTER_QUADS %d\nstatic const struct { int16_t v[4][3]; uint32_t c; } ROOSTER[ROOSTER_QUADS] = {\n    %s };\n" % (len(Q), ",\n    ".join(rows)))
