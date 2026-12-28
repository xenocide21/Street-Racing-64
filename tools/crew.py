#!/usr/bin/env python3
"""The pit crew of the endurance races, made of a few boxes each. Writes src/crew.h: 256 units to the metre, feet at y = 0, looking along +z,
corners in zigzag. A colour of 0 is the crew's own; the light from above is baked in as a brightness in the lowest byte."""
import math, os

SUIT, DARK, VISOR, STEEL, RUBBER, RIM, CAN, SIGN = None, (58, 60, 78), (24, 30, 46), (170, 176, 190), (30, 30, 34), (150, 154, 168), (214, 44, 36), (250, 250, 250)

def box(lo, hi, col, tilt=0, about=(0, 0), skip=()):
    """tilt: turned forward by so many degrees about a (y, z)"""
    (x0, y0, z0), (x1, y1, z1) = lo, hi; a = math.radians(tilt); s, c = math.sin(a), math.cos(a)
    def p(x, y, z): y, z = y - about[0], z - about[1]; return (x, about[0] + y * c - z * s, about[1] + z * c + y * s)
    F = dict(front=((x0, y0, z1), (x1, y0, z1), (x0, y1, z1), (x1, y1, z1)), back=((x1, y0, z0), (x0, y0, z0), (x1, y1, z0), (x0, y1, z0)), left=((x1, y0, z1), (x1, y0, z0), (x1, y1, z1), (x1, y1, z0)),
             right=((x0, y0, z0), (x0, y0, z1), (x0, y1, z0), (x0, y1, z1)), top=((x0, y1, z1), (x1, y1, z1), (x0, y1, z0), (x1, y1, z0)))
    return [([p(*q) for q in F[k]], col, dict(front=.92, back=.78, left=.80, right=.80, top=1)[k]) for k in F if k not in skip]
def head(y, z): return box((-.13, y, z - .14), (.13, y + .27, z + .13), SUIT) + box((-.10, y + .08, z + .131), (.10, y + .19, z + .14), VISOR, skip=("back", "left", "right", "top"))
def standing(lean=0): return box((-.19, 0, -.08), (-.03, .84, .09), DARK, skip=("top",)) + box((.03, 0, -.08), (.19, .84, .09), DARK, skip=("top",)) + box((-.23, .82, -.12), (.23, 1.42, .12), SUIT, lean, (.82, 0))
def wheel(y, z): return box((-.31, y - .31, z - .11), (.31, y + .31, z + .11), RUBBER) + box((-.17, y - .17, z + .111), (.17, y + .17, z + .12), RIM, skip=("back", "left", "right", "top"))
POSES = dict(
    KNEEL=box((-.20, 0, -.42), (-.03, .20, .10), DARK) + box((.03, 0, -.06), (.20, .46, .22), DARK) + box((-.22, .30, -.20), (.22, .86, .06), SUIT, 22, (.3, -.1)) + box((-.30, .46, .02), (-.19, .60, .52), SUIT) + box((.19, .46, .02), (.30, .60, .52), SUIT) + box((-.09, .38, .46), (.09, .56, .78), STEEL) + head(.88, .16),
    FUEL=standing(12) + box((-.34, 1.06, .02), (-.23, 1.18, .62), SUIT) + box((.23, 1.06, .02), (.34, 1.18, .62), SUIT) + box((-.17, .98, .34), (.17, 1.52, .70), CAN) + box((-.05, .84, .60), (.05, .98, 1.02), STEEL) + head(1.44, .15),
    SIGN=standing() + box((-.34, .84, -.06), (-.23, 1.36, .06), SUIT) + box((.23, 1.22, .0), (.34, 1.34, .52), SUIT) + box((.26, 1.0, .46), (.31, 2.1, .51), STEEL, skip=("top",)) + box((-.02, 2.0, .44), (.60, 2.62, .53), SIGN) + head(1.44, 0),
    CARRY=standing(6) + box((-.36, .92, .02), (-.23, 1.05, .34), SUIT) + box((.23, .92, .02), (.36, 1.05, .34), SUIT) + wheel(1.0, .30) + head(1.44, .06))

if __name__ == "__main__":
    out = []; at = []
    for name, quads in POSES.items():
        at.append(len(out))
        for c, col, lit in quads: r, g, b = [int(v * lit) for v in col] if col else (0, 0, 0); out.append("{ { %s }, 0x%02X%02X%02X%02X }" % (", ".join("{ %d, %d, %d }" % tuple(round(v * 256) for v in p) for p in c), r, g, b, 255 if col else int(lit * 200)))
    at.append(len(out))
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/crew.h"), "w").write("/* made by tools/crew.py: the pit crew, 256 units to the metre. Alpha below 255: how bright the crew's own colour is, in 1/200 */\nenum { %s, CREW_POSES };\nstatic const uint8_t CREW_AT[CREW_POSES + 1] = { %s };\nstatic const struct { int16_t v[4][3]; uint32_t c; } CREW[%d] = {\n    %s };\n" % (", ".join("CREW_" + n for n in POSES), ", ".join(map(str, at)), len(out), ",\n    ".join(out)))
    print(at)
