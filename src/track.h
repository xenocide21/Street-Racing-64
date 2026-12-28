#ifndef SR_TRACK_H
#define SR_TRACK_H
/* Courses made of sections of road: the layouts of the raceway and of the rally park, and the races of the hillside, the highway and the airport, whose sections are their roads (roads.h). Which
   sections are used, and in which order. Plain C with no N64 calls. */
#include <stdbool.h>
enum { LAYOUT_CITY, LAYOUT_CLUB, LAYOUT_CLUB_BACK, LAYOUT_HILL, LAYOUT_HILL_BACK, LAYOUT_SWITCHBACK, LAYOUT_TOUR, LAYOUT_GRAND_PRIX,
       LAYOUT_CLIMB, LAYOUT_SHORE_RUN, LAYOUT_CANYON, LAYOUT_WHOLE_HILL, LAYOUT_BACK_DOWN, LAYOUT_VILLAGE, LAYOUT_LANTERNS, LAYOUT_HILL_TOUR, LAYOUT_WOODS, LAYOUT_WELLS, LAYOUT_SUMMIT, LAYOUT_SNAKE, LAYOUT_STACK, LAYOUT_TERRACE, LAYOUT_WOODS_BACK,
       LAYOUT_INNER_LOOP, LAYOUT_OUTER_LOOP, LAYOUT_BAY_RUN, LAYOUT_TUNNEL_RUN, LAYOUT_EXPRESS, LAYOUT_NORTHERN, LAYOUT_LONG_HAUL, LAYOUT_RUSH_HOUR,
       LAYOUT_OVAL, LAYOUT_INFIELD, LAYOUT_PERIMETER, LAYOUT_TAXI_LOOP, LAYOUT_AIR_TOUR, LAYOUT_STRIP, LAYOUT_STRIP_BACK, LAYOUT_RUNWAY, LAYOUT_RUNWAY_BACK, LAYOUT_WEST_SIDE, LAYOUT_EAST_SIDE,
       LAYOUT_GROUND_FLOOR, LAYOUT_TICKET, LAYOUT_ROOFTOP, LAYOUT_SHOWSTOPPER, LAYOUT_AVALANCHE, LAYOUT_NIGHT_SHIFT, LAYOUT_CENTRE_RING, LAYOUT_EIGHTS, LAYOUT_BIG_OVAL, LAYOUT_SNAKE_PIT, LAYOUT_RODEO, LAYOUT_EARTHQUAKE, LAYOUT_HARBOUR, LAYOUT_SERPENT_STACKS, LAYOUT_LOOSE_LOAD, LAYOUT_FORKLIFT, LAYOUT_BALLET,
       LAYOUT_CUTBANK, LAYOUT_CUTBANK_BACK, LAYOUT_PINES, LAYOUT_QUARRY, LAYOUT_SWITCHES, LAYOUT_SWITCHES_BACK, LAYOUT_BIG_DIRT, LAYOUT_BIG_DIRT_BACK, LAYOUT_RIDGE_STAGE, LAYOUT_TIMBER_STAGE, LAYOUT_WANDER, NUM_LAYOUTS };
typedef struct { const char *name, *about; signed char part[14]; bool hills, highway, airport, drift, rally, open; short line; } layout_t;     /* sections (TS_..., HS_..., HW_..., AP_..., DL_... or RS_..., + 1); negative when driven the other way. open: from one place to another. line: metres into the first section */
extern layout_t LAYOUTS[NUM_LAYOUTS];
const char *drift_place(int layout);                                    /* what the garage, the stadium or the yard is called */
int  layout_course(int layout);                                         /* which set of barriers it needs in the stadium, or -1 */
float layout_begins(int layout);                                        /* how high the start of a drift layout is */
int  layout_net(int layout);                                            /* the net its sections are roads of, see roads.h; -1 at the raceway and the rally park */
void layout_wander(float x, float z, float h, unsigned seed);            /* makes up LAYOUT_WANDER: down the road at this place, on the hillside or the highway, and on from there wherever it leads */
#define TRACK_LINE_X -196.0f            /* the start line, on the main straight */
#define TRACK_LINE_Z 230.0f
void layout_line(int layout, float *x, float *z);                        /* and where it is for a layout, at the raceway or the rally park; both straights run east */
int  track_points(int section);                                         /* a point every 4 m or so */
void track_point(int section, int k, float *x, float *z);
int  layout_points(int layout, int section);                            /* the same for the section of a layout, wherever it is */
void layout_point(int layout, int section, int k, float *x, float *z);
float layout_half(int layout, int section);                             /* half the road's width */
int  layout_sections(int layout);
bool track_uses(int layout, int section);
int  track_sections(void);
#endif
