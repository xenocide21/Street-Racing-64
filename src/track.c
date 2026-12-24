#include "hills.h"
#include "track.h"
#include "track_line.h"
#include "hill_names.h"

#define T(n) (TS_##n + 1)
#define H(n) (HS_##n + 1)
const layout_t LAYOUTS[NUM_LAYOUTS] = {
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

int  track_sections(void) { return TRACK_SECTIONS; }
int  track_points(int s) { return TRACK_FROM[s + 1] - TRACK_FROM[s]; }
void track_point(int s, int k, float *x, float *z) { const short *p = TRACK_LINE[TRACK_FROM[s] + k]; *x = p[0] * 0.0625f; *z = p[1] * 0.0625f; }
bool track_uses(int l, int s) { for (int k = 0; k < 14; k++) { int p = LAYOUTS[l].part[k]; if (p == s + 1 || -p == s + 1) return true; } return false; }
int  layout_points(int l, int s) { return LAYOUTS[l].hills ? hill_points(s) : track_points(s); }
void layout_point(int l, int s, int k, float *x, float *z) { if (LAYOUTS[l].hills) hill_point(s, k, x, z); else track_point(s, k, x, z); }
float layout_half(int l, int s) { return LAYOUTS[l].hills ? hill_half(s) : 7; }
int  layout_sections(int l) { return LAYOUTS[l].hills ? hill_roads() : track_sections(); }
