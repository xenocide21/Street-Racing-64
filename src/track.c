#include <math.h>
#include "roads.h"
#include "track.h"
#include "track_line.h"
#include "hill_names.h"

#define T(n) (TS_##n + 1)
#define H(n) (HS_##n + 1)
layout_t LAYOUTS[NUM_LAYOUTS] = {
    [LAYOUT_CLUB]       = { "CLUB",       "SHORT CUT, ROUNDABOUT, ESSES",     { T(STRAIGHT), T(FAST), T(SWEEPER), T(SHORT), T(INTO), T(ROUND1), T(ROUND2), T(ROUND3), T(SOUTH), T(LAST) } },
    [LAYOUT_CLUB_BACK]  = { "CLUB, REVERSED", "THE CLUB, THE WRONG WAY ROUND", { -T(STRAIGHT), -T(LAST), -T(SOUTH), -T(ROUND3), -T(ROUND2), -T(ROUND1), -T(INTO), -T(SHORT), -T(SWEEPER), -T(FAST) } },
    [LAYOUT_HILL]       = { "HILL",       "FAST, UP OVER THE NORTH HILL",     { T(STRAIGHT), T(FAST), T(SWEEPER), T(SHORT), T(INTO), T(ROUND1), T(NORTH), T(BACK), T(DOWN), T(LAST) } },
    [LAYOUT_HILL_BACK]  = { "HILL, REVERSED", "DOWN THE NORTH HILL, FLAT OUT", { -T(STRAIGHT), -T(LAST), -T(DOWN), -T(BACK), -T(NORTH), -T(ROUND1), -T(INTO), -T(SHORT), -T(SWEEPER), -T(CHICANE) } },
    [LAYOUT_SWITCHBACK] = { "SWITCHBACK", "ROUNDABOUT, THEN HAIRPINS",        { T(STRAIGHT), T(CHICANE), T(SWEEPER), T(SHORT), T(INTO), T(ROUND1), T(ROUND2), T(WEST), T(DOWN), T(LAST) } },
    [LAYOUT_TOUR]       = { "TOUR",       "LONG HAIRPIN, ROUNDABOUT, ESSES",  { T(STRAIGHT), T(FAST), T(SWEEPER), T(LONG), T(INTO), T(ROUND1), T(ROUND2), T(ROUND3), T(SOUTH), T(LAST) } },
    [LAYOUT_GRAND_PRIX] = { "GRAND PRIX", "CHICANE, HAIRPIN AND BOTH HILLS",  { T(STRAIGHT), T(CHICANE), T(SWEEPER), T(LONG), T(INTO), T(ROUND1), T(NORTH), T(BACK), T(DOWN), T(LAST) } },
    [LAYOUT_CLIMB] = { "HILL CLIMB", "UP THE HAIRPINS TO THE SUMMIT", { H(PLAZA_N), H(STACK), H(RIDGE) }, .hills = true, .open = true, .line = 48 },
    [LAYOUT_SHORE_RUN] = { "SUMMIT TO SHORE", "OVER THE RIDGE AND DOWN TO THE SEA", { -H(RIDGE), -H(NORTH_E), -H(NORTH_W), -H(SHORE_N) }, .hills = true, .open = true, .line = 48 },
    [LAYOUT_CANYON] = { "CANYON RUN", "WIDE CURVES DOWN, THEN THE WOODS", { H(CANYON), -H(WOODS_E), -H(WOODS_W) }, .hills = true, .open = true, .line = 48 },
    [LAYOUT_WHOLE_HILL] = { "THE WHOLE HILL", "SHORE, RIDGE AND CANYON", { H(SHORE_N), H(NORTH_W), H(NORTH_E), H(RIDGE), H(CANYON) }, .hills = true, .open = true, .line = 60 },
    [LAYOUT_BACK_DOWN] = { "WOODS TO WATER", "UP THE CANYON, OVER THE TOP", { H(WOODS_E), -H(CANYON), -H(RIDGE), -H(NORTH_E), -H(NORTH_W) }, .hills = true, .open = true, .line = 48 },
    [LAYOUT_VILLAGE] = { "VILLAGE LOOP", "NARROW LANES ROUND THE MILL", { H(HIGH_M), H(HIGH_E), -H(MILL_N), -H(MILL_W), -H(WELL_W) }, .hills = true, .open = false, .line = 50 },
    [LAYOUT_LANTERNS] = { "LANTERN LOOP", "UNDER THE LANTERNS", { H(CHAPEL), H(LANTERN), -H(PLAZA_N), -H(HIGH_E), -H(HIGH_M) }, .hills = true, .open = false, .line = 50 },
    [LAYOUT_HILL_TOUR] = { "GRAND HILL TOUR", "VALE, CANYON, RIDGE, HAIRPINS", { H(VALE_W), H(VALE_E), -H(CANYON), -H(RIDGE), -H(STACK), -H(PLAZA_N) }, .hills = true, .open = false, .line = 60 },
    [LAYOUT_WOODS] = { "WOODS AND VALE", "FAST CURVES, THEN THE MILL", { H(WOODS_E), -H(VALE_E), -H(VALE_W), -H(MILL_N), H(MILL_S) }, .hills = true, .open = false, .line = 60 },
    [LAYOUT_WELLS] = { "WELL STREET", "SHORE ROAD AND THE LOW VILLAGE", { H(SHORE_S), H(WELL_S), -H(WELL_W), -H(HIGH_W) }, .hills = true, .open = false, .line = 60 },
    [LAYOUT_SUMMIT] = { "SUMMIT RING", "THE TOP OF THE SNAKE, AND THE RIDGE", { -H(RIDGE), H(GOAT), H(SNAKE_B) }, .hills = true, .open = false, .line = 70 },
    [LAYOUT_SNAKE] = { "THE SNAKE", "DOWN FROM THE LOOKOUT", { -H(SNAKE_B), -H(SNAKE_A), -H(VALE_W) }, .hills = true, .open = true, .line = 48 },
    [LAYOUT_STACK] = { "THE HAIRPINS", "TOP TO BOTTOM, SIDEWAYS", { -H(GOAT), -H(STACK), -H(PLAZA_N) }, .hills = true, .open = true, .line = 48 },
    [LAYOUT_TERRACE] = { "THE TERRACES", "DOWN PAST THE VINES", { -H(TERRACE), H(STEPS), H(HIGH_E) }, .hills = true, .open = true, .line = 60 },
    [LAYOUT_WOODS_BACK] = { "CANYON CLIMB", "THE MILL, THE WOODS, THE CANYON", { H(MILL_S), H(WOODS_E), -H(CANYON), -H(SNAKE_B), -H(SNAKE_A) }, .hills = true, .open = true, .line = 48 },
};

/* where a road goes at one of its ends, going away from there */
static float leaves(int road, bool from_a) { float x, z, h; road_at(road, from_a ? 6 : road_length(road) - 6, 0, &x, &z, &h); return from_a ? h : h + 3.14159f; }
void layout_wander(float x, float z, float h, unsigned seed)
{
    layout_t *l = &LAYOUTS[LAYOUT_WANDER]; *l = (layout_t){ "", "", .hills = true, .open = true };
    int road, a, b; float at, rx, rz, rh; road_snap(x, z, &road, &at); road_at(road, at, 0, &rx, &rz, &rh); road_ends(road, &a, &b);
    bool on = cosf(h - rh) >= 0; if ((on ? b : a) == road_way_out()) on = !on;
    const float len = road_length(road), gone = on ? at : len - at; l->line = fmaxf(48, fminf(gone + 12, len * .6f)); l->part[0] = on ? road + 1 : -road - 1;
    float total = len - l->line; int node = on ? b : a;
    for (int n = 1; n < 10 && total < 1150; n++) {
        int out[8], pick = -1; const int ways = road_exits(node, road, out, 8); const float came = leaves(road, node == (road_ends(road, &a, &b), a)) + 3.14159f; float best = -1;
        for (int k = 0; k < ways; k++) {
            road_ends(out[k], &a, &b); if (a == road_way_out() || b == road_way_out() || track_uses(LAYOUT_WANDER, out[k])) continue;
            seed = seed * 1664525u + 1013904223u; const float turn = cosf(leaves(out[k], a == node) - came), v = (seed >> 8) * (1.0f / 16777216.0f) + (turn < -.4f ? 0 : 1);        /* hardly ever sharply back */
            if (v > best) { best = v; pick = out[k]; }
        }
        if (pick < 0) break;
        road_ends(pick, &a, &b); l->part[n] = a == node ? pick + 1 : -pick - 1; node = a == node ? b : a; road = pick; total += road_length(pick);
    }
}

int  track_sections(void) { return TRACK_SECTIONS; }
int  track_points(int s) { return TRACK_FROM[s + 1] - TRACK_FROM[s]; }
void track_point(int s, int k, float *x, float *z) { const short *p = TRACK_LINE[TRACK_FROM[s] + k]; *x = p[0] * 0.0625f; *z = p[1] * 0.0625f; }
bool track_uses(int l, int s) { for (int k = 0; k < 14; k++) { int p = LAYOUTS[l].part[k]; if (p == s + 1 || -p == s + 1) return true; } return false; }
int  layout_points(int l, int s) { return LAYOUTS[l].hills ? road_points(s) : track_points(s); }
void layout_point(int l, int s, int k, float *x, float *z) { if (LAYOUTS[l].hills) road_point(s, k, x, z); else track_point(s, k, x, z); }
float layout_half(int l, int s) { return LAYOUTS[l].hills ? road_half(s) : 7; }
int  layout_sections(int l) { return LAYOUTS[l].hills ? road_count() : track_sections(); }
