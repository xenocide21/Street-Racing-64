#include "track.h"
#include "track_line.h"

#define T(n) (TS_##n + 1)
const layout_t LAYOUTS[NUM_LAYOUTS] = {
    [LAYOUT_CLUB]       = { "CLUB",       "SHORT CUT, ROUNDABOUT, ESSES",     { T(STRAIGHT), T(FAST), T(SWEEPER), T(SHORT), T(INTO), T(ROUND1), T(ROUND2), T(ROUND3), T(SOUTH), T(LAST) } },
    [LAYOUT_CLUB_BACK]  = { "CLUB, REVERSED", "THE CLUB, THE WRONG WAY ROUND", { -T(STRAIGHT), -T(LAST), -T(SOUTH), -T(ROUND3), -T(ROUND2), -T(ROUND1), -T(INTO), -T(SHORT), -T(SWEEPER), -T(FAST) } },
    [LAYOUT_HILL]       = { "HILL",       "FAST, UP OVER THE NORTH HILL",     { T(STRAIGHT), T(FAST), T(SWEEPER), T(SHORT), T(INTO), T(ROUND1), T(NORTH), T(BACK), T(DOWN), T(LAST) } },
    [LAYOUT_HILL_BACK]  = { "HILL, REVERSED", "DOWN THE NORTH HILL, FLAT OUT", { -T(STRAIGHT), -T(LAST), -T(DOWN), -T(BACK), -T(NORTH), -T(ROUND1), -T(INTO), -T(SHORT), -T(SWEEPER), -T(CHICANE) } },
    [LAYOUT_SWITCHBACK] = { "SWITCHBACK", "ROUNDABOUT, THEN HAIRPINS",        { T(STRAIGHT), T(CHICANE), T(SWEEPER), T(SHORT), T(INTO), T(ROUND1), T(ROUND2), T(WEST), T(DOWN), T(LAST) } },
    [LAYOUT_TOUR]       = { "TOUR",       "LONG HAIRPIN, ROUNDABOUT, ESSES",  { T(STRAIGHT), T(FAST), T(SWEEPER), T(LONG), T(INTO), T(ROUND1), T(ROUND2), T(ROUND3), T(SOUTH), T(LAST) } },
    [LAYOUT_GRAND_PRIX] = { "GRAND PRIX", "CHICANE, HAIRPIN AND BOTH HILLS",  { T(STRAIGHT), T(CHICANE), T(SWEEPER), T(LONG), T(INTO), T(ROUND1), T(NORTH), T(BACK), T(DOWN), T(LAST) } },
};

int  track_sections(void) { return TRACK_SECTIONS; }
int  track_points(int s) { return TRACK_FROM[s + 1] - TRACK_FROM[s]; }
void track_point(int s, int k, float *x, float *z) { const short *p = TRACK_LINE[TRACK_FROM[s] + k]; *x = p[0] * 0.0625f; *z = p[1] * 0.0625f; }
bool track_uses(int l, int s) { for (int k = 0; k < 14; k++) { int p = LAYOUTS[l].part[k]; if (p == s + 1 || -p == s + 1) return true; } return false; }
