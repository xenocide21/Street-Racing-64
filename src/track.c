#include <math.h>
#include "roads.h"
#include "streets.h"
#include "track.h"
#include "track_line.h"
#include "hill_names.h"
#include "highway_names.h"
#include "airport_names.h"
#include "drift_names.h"

#define T(n) (TS_##n + 1)
#define H(n) (HS_##n + 1)
#define W(n) (HW_##n + 1)
#define A(n) (AP_##n + 1)
#define D(n) (DL_##n + 1)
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
    [LAYOUT_INNER_LOOP] = { "INNER LOOP", "ALL THE WAY ROUND, CLOCKWISE", { W(BRIDGE_DOWNTOWN_IN), W(DOWNTOWN_IN), W(DOWNTOWN_AIRPORT_IN), W(AIRPORT_IN), W(AIRPORT_BRIDGE_IN), W(BRIDGE_IN) }, .highway = true, .open = false, .line = 420 },
    [LAYOUT_OUTER_LOOP] = { "OUTER LOOP", "ALL THE WAY ROUND, AGAINST THE CLOCK", { W(DOWNTOWN_BRIDGE_OUT), W(BRIDGE_OUT), W(BRIDGE_AIRPORT_OUT), W(AIRPORT_OUT), W(AIRPORT_DOWNTOWN_OUT), W(DOWNTOWN_OUT) }, .highway = true, .open = false, .line = 420 },
    [LAYOUT_BAY_RUN] = { "BAY RUN", "ALONG THE WATER, PAST THE RED BRIDGE", { W(DOWNTOWN_OUT), W(DOWNTOWN_BRIDGE_OUT) }, .highway = true, .open = true, .line = 60 },
    [LAYOUT_TUNNEL_RUN] = { "TUNNEL RUN", "THROUGH THE EASTERN HILLS", { W(AIRPORT_IN), W(AIRPORT_BRIDGE_IN), W(BRIDGE_IN) }, .highway = true, .open = true, .line = 60 },
    [LAYOUT_EXPRESS] = { "AIRPORT EXPRESS", "THE BAY, DOWNTOWN, THE RUNWAY", { W(BRIDGE_DOWNTOWN_IN), W(DOWNTOWN_IN), W(DOWNTOWN_AIRPORT_IN), W(AIRPORT_IN) }, .highway = true, .open = true, .line = 60 },
    [LAYOUT_NORTHERN] = { "NORTHERN SWEEP", "TUNNEL, RUNWAY, WESTERN CURVES", { W(BRIDGE_OUT), W(BRIDGE_AIRPORT_OUT), W(AIRPORT_OUT), W(AIRPORT_DOWNTOWN_OUT) }, .highway = true, .open = true, .line = 60 },
    [LAYOUT_LONG_HAUL] = { "LONG HAUL", "NEARLY THE WHOLE RING", { W(AIRPORT_DOWNTOWN_OUT), W(DOWNTOWN_OUT), W(DOWNTOWN_BRIDGE_OUT), W(BRIDGE_OUT), W(BRIDGE_AIRPORT_OUT) }, .highway = true, .open = true, .line = 60 },
    [LAYOUT_RUSH_HOUR] = { "RUSH HOUR", "TUNNEL FIRST, THEN THE BAY", { W(AIRPORT_BRIDGE_IN), W(BRIDGE_IN), W(BRIDGE_DOWNTOWN_IN) }, .highway = true, .open = true, .line = 60 },
    [LAYOUT_OVAL] = { "SPEEDWAY", "ONLY LEFT, AND ONLY FLAT OUT", { A(OVAL_0), A(OVAL_1), A(OVAL_2), A(OVAL_3) }, .airport = true, .line = 130 },
    [LAYOUT_INFIELD] = { "INFIELD", "HALF THE OVAL, THEN THE TWISTY BIT", { -A(OVAL_1), A(INFIELD), -A(OVAL_2) }, .airport = true, .line = 90 },
    [LAYOUT_PERIMETER] = { "PERIMETER", "ALL ALONG THE FENCE", { -A(KERBSIDE), A(RING_W_0), A(RING_W_1), A(RING_W_2), A(RING_E_0), A(RING_E_1), A(RING_E_2), A(RING_E_3) }, .airport = true, .line = 200 },
    [LAYOUT_TAXI_LOOP] = { "TAXI LOOP", "THE RUNWAY AND BACK PAST THE GATES", { A(RUNWAY_1), A(RUNWAY_2), A(CROSS_3), -A(TAXIWAY_2), -A(TAXIWAY_1), -A(CROSS_1) }, .airport = true, .line = 150 },
    [LAYOUT_AIR_TOUR] = { "GRAND DEPARTURE", "OVAL, FENCE, DRAG STRIP, RUNWAY", { A(OVAL_0), A(OVAL_1), A(OVAL_N), A(RING_W_2), A(TO_STRIP), A(STRIP_0), -A(RUNWAY_3), -A(RUNWAY_2), -A(RUNWAY_1), A(TO_OVAL) }, .airport = true, .line = 130 },
    [LAYOUT_STRIP] = { "DRAG STRIP", "ONE KILOMETRE, NO CORNERS", { A(STRIP_0), A(STRIP_1), A(STRIP_2) }, .airport = true, .open = true, .line = 70 },
    [LAYOUT_STRIP_BACK] = { "DRAG STRIP, NORTHBOUND", "ONE KILOMETRE, NO CORNERS", { -A(STRIP_2), -A(STRIP_1), -A(STRIP_0) }, .airport = true, .open = true, .line = 70 },
    [LAYOUT_RUNWAY] = { "RUNWAY 09", "AS FAST AS IT GOES", { A(RUNWAY_0), A(RUNWAY_1), A(RUNWAY_2), A(RUNWAY_3), A(RUNWAY_4) }, .airport = true, .open = true, .line = 48 },
    [LAYOUT_RUNWAY_BACK] = { "RUNWAY 27", "AS FAST AS IT GOES", { -A(RUNWAY_4), -A(RUNWAY_3), -A(RUNWAY_2), -A(RUNWAY_1), -A(RUNWAY_0) }, .airport = true, .open = true, .line = 48 },
    [LAYOUT_WEST_SIDE] = { "WEST FENCE", "ROUND THE SPEEDWAY'S BACK", { A(RING_W_0), A(RING_W_1), A(RING_W_2) }, .airport = true, .open = true, .line = 60 },
    [LAYOUT_EAST_SIDE] = { "EAST FENCE", "PAST BOTH ENDS OF THE RUNWAYS", { A(RING_E_0), A(RING_E_1), A(RING_E_2), A(RING_E_3), -A(KERBSIDE) }, .airport = true, .open = true, .line = 60 },
    [LAYOUT_GROUND_FLOOR] = { "FIRST FLOOR", "FIGURES OF EIGHT ROUND THE PARKED CARS", { D(GROUND_FLOOR) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_TICKET] = { "TICKET PLEASE", "UP THE RAMPS TO THE ROOF", { D(TICKET) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_ROOFTOP] = { "ROOFTOP", "UP THE SPIRAL, ALL THE WAY", { D(ROOFTOP) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_SHOWSTOPPER] = { "LAST CALL", "THREE TURNS DOWN THE SPIRAL", { D(SHOWSTOPPER) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_AVALANCHE] = { "AVALANCHE", "ROOF TO STREET, RAMP BY RAMP", { D(AVALANCHE) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_NIGHT_SHIFT] = { "NIGHT SHIFT", "ONE UP, ONE DOWN, AND ROUND AGAIN", { D(NIGHT_SHIFT) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_CENTRE_RING] = { "CENTRE RING", "ROUND AND ROUND THE GOLDEN ROOSTER", { D(CENTRE_RING) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_EIGHTS] = { "EIGHTS", "FROM TIRES TO TIRES, THREE TIMES", { D(EIGHTS) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_BIG_OVAL] = { "BIG OVAL", "ALONG THE STANDS, SIDEWAYS", { D(BIG_OVAL) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_SNAKE_PIT] = { "SNAKE PIT", "SWING LEFT, SWING RIGHT, NEVER STOP", { D(SNAKE_PIT) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_RODEO] = { "RODEO", "TIGHT RINGS, THEN THE WALL", { D(RODEO) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_EARTHQUAKE] = { "EARTHQUAKE", "LARGE EIGHTS IN FRONT OF EVERYBODY", { D(EARTHQUAKE) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_HARBOUR] = { "HARBOUR", "THE QUAY AND THE LANES BEHIND IT", { D(HARBOUR) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_SERPENT_STACKS] = { "SERPENT STACKS", "IN AND OUT BETWEEN THE STACKS", { D(SERPENT_STACKS) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_LOOSE_LOAD] = { "LOOSE LOAD", "WIDE RINGS UNDER THE CRANES", { D(LOOSE_LOAD) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_FORKLIFT] = { "FORKLIFT", "ROUND THE MAST AND ALONG THE QUAY", { D(FORKLIFT) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_BALLET] = { "BALLET", "EVERY CORNER OF THE YARD", { D(BALLET) }, .drift = true, .open = true, .line = 28 },
    [LAYOUT_BOWL] = { "DUST BOWL", "WIDE AND FAST, ONE KINK", { 1 }, .dirt = true },
    [LAYOUT_SWITCHES] = { "SWITCHBACK DIRT", "HAIRPINS, THERE AND BACK", { 2 }, .dirt = true },
    [LAYOUT_BADLANDS] = { "BADLANDS", "SHARP CORNERS ROUND THE MIDDLE", { 3 }, .dirt = true },
};

/* where a road goes at one of its ends, going away from there */
static float leaves(int road, bool from_a) { float x, z, h; road_at(road, from_a ? 6 : road_length(road) - 6, 0, &x, &z, &h); return from_a ? h : h + 3.14159f; }
void layout_wander(float x, float z, float h, unsigned seed)
{
    layout_t *l = &LAYOUTS[LAYOUT_WANDER]; const bool fast = streets.highway; *l = (layout_t){ "", "", .hills = !fast && !streets.airport, .highway = fast, .airport = streets.airport, .open = true };
    int road, a, b; float at, rx, rz, rh; road_snap(x, z, &road, &at); road_at(road, at, 0, &rx, &rz, &rh); road_ends(road, &a, &b);
    bool on = road_oneway(road) || cosf(h - rh) >= 0; int none[1]; if ((on ? b : a) == road_way_out() || !road_exits(on ? b : a, road, none, 1)) on = !on;
    const float len = road_length(road), gone = on ? at : len - at; l->line = fmaxf(48, fminf(gone + 12, len * .6f)); l->part[0] = on ? road + 1 : -road - 1;
    float total = len - l->line; int node = on ? b : a;
    for (int n = 1; n < 10 && total < (fast ? 2600 : 1150); n++) {
        int out[8], pick = -1; const int ways = road_exits(node, road, out, 8); const float came = leaves(road, node == (road_ends(road, &a, &b), a)) + 3.14159f; float best = -1;
        for (int k = 0; k < ways; k++) {
            road_ends(out[k], &a, &b); if (a == road_way_out() || b == road_way_out() || track_uses(LAYOUT_WANDER, out[k])) continue;
            seed = seed * 1664525u + 1013904223u; const float turn = cosf(leaves(out[k], a == node) - came), v = (seed >> 8) * (1.0f / 16777216.0f) + (turn < -.4f ? 0 : 1) + (fast && road_half(out[k]) > 7 ? 3 : 0);        /* hardly ever sharply back; and not off the highway */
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
int  layout_net(int l) { return LAYOUTS[l].hills ? NET_HILLS : LAYOUTS[l].highway ? NET_HIGHWAY : LAYOUTS[l].airport ? NET_AIRPORT : LAYOUTS[l].drift ? NET_DRIFT : -1; }
int  layout_course(int l) { const int s = LAYOUTS[l].drift ? LAYOUTS[l].part[0] - 1 : -1; return s >= DL_CENTRE_RING && s <= DL_EARTHQUAKE ? s - DL_CENTRE_RING : -1; }
const char *drift_place(int l) { const int s = LAYOUTS[l].part[0] - 1; return s <= DL_NIGHT_SHIFT ? "PARK 64" : s <= DL_EARTHQUAKE ? "SIDEWAYS DOME" : "PIER 9"; }
/* The rally courses on the arena's dirt: loops through these points, which are given in metres; the first is the start line. */
#define DIRT_COURSES 3
#define DIRT_POINTS 96
static const signed char DIRT[DIRT_COURSES][20][2] = {
    { { -10, -47 }, { 30, -47 }, { 58, -42 }, { 76, -20 }, { 76, 16 }, { 56, 40 }, { 30, 40 }, { 10, 20 }, { -10, 20 }, { -30, 40 }, { -56, 40 }, { -76, 16 }, { -76, -20 }, { -58, -42 } },
    { { -10, -48 }, { 30, -48 }, { 62, -45 }, { 76, -31 }, { 62, -17 }, { 25, -16 }, { 9, 0 }, { 25, 16 }, { 60, 17 }, { 75, 31 }, { 60, 45 }, { 0, 48 }, { -58, 44 }, { -76, 22 }, { -58, 6 }, { -40, -8 }, { -56, -20 }, { -72, -32 }, { -50, -47 } },
    { { -20, -48 }, { 15, -48 }, { 50, -44 }, { 74, -22 }, { 60, 0 }, { 30, -6 }, { 12, 12 }, { 34, 28 }, { 30, 46 }, { 0, 48 }, { -40, 46 }, { -74, 24 }, { -58, 2 }, { -26, 4 }, { -14, -12 }, { -34, -22 }, { -70, -22 }, { -64, -40 } } };
static void dirt_point(int s, int k, float *x, float *z)
{
    int n = 0; while (n < 20 && (DIRT[s][n][0] || DIRT[s][n][1])) n++;
    const float at = (float)(k % DIRT_POINTS) * n / DIRT_POINTS; const int i = at; const float t = at - i, t2 = t * t, t3 = t2 * t, w[4] = { -.5f * t3 + t2 - .5f * t, 1.5f * t3 - 2.5f * t2 + 1, -1.5f * t3 + 2 * t2 + .5f * t, .5f * t3 - .5f * t2 };
    *x = *z = 0; for (int q = 0; q < 4; q++) { const signed char *p = DIRT[s][(i + q + n - 1) % n]; *x += w[q] * p[0]; *z += w[q] * p[1]; }
}
/* a layout can be asked about from any area */
#define THERE(l, road, track) do { const int net = layout_net(l); if (net < 0) { track; } else { const int was = road_net(net); road; road_net(was); } } while (0)
float layout_begins(int l) { float y; THERE(l, y = road_begins(LAYOUTS[l].part[0] - 1), y = 0); return y; }
int  layout_points(int l, int s) { int n; if (LAYOUTS[l].dirt) return DIRT_POINTS + 1; THERE(l, n = road_points(s), n = track_points(s)); return n; }
void layout_point(int l, int s, int k, float *x, float *z) { if (LAYOUTS[l].dirt) { dirt_point(s, k, x, z); return; } THERE(l, road_point(s, k, x, z), track_point(s, k, x, z)); }
float layout_half(int l, int s) { float h; if (LAYOUTS[l].dirt) return 6.5f; THERE(l, h = road_half(s), h = 7); return h; }
int  layout_sections(int l) { int n; if (LAYOUTS[l].dirt) return DIRT_COURSES; THERE(l, n = road_count(), n = track_sections()); return n; }
