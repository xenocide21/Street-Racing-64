#ifndef SR_TRACK_H
#define SR_TRACK_H
/* Courses made of sections of road: the raceway's layouts, and the hillside's races, whose sections are its roads (roads.h). Which
   sections are used, and in which order. Plain C with no N64 calls. */
#include <stdbool.h>
enum { LAYOUT_CITY, LAYOUT_CLUB, LAYOUT_CLUB_BACK, LAYOUT_HILL, LAYOUT_HILL_BACK, LAYOUT_SWITCHBACK, LAYOUT_TOUR, LAYOUT_GRAND_PRIX,
       LAYOUT_CLIMB, LAYOUT_SHORE_RUN, LAYOUT_CANYON, LAYOUT_WHOLE_HILL, LAYOUT_BACK_DOWN, LAYOUT_VILLAGE, LAYOUT_LANTERNS, LAYOUT_HILL_TOUR, LAYOUT_WOODS, LAYOUT_WELLS, LAYOUT_SUMMIT, LAYOUT_SNAKE, LAYOUT_STACK, LAYOUT_TERRACE, LAYOUT_WOODS_BACK, LAYOUT_WANDER, NUM_LAYOUTS };
typedef struct { const char *name, *about; signed char part[14]; bool hills, open; short line; } layout_t;     /* sections (TS_... or HS_..., + 1); negative when driven the other way. open: from one place to another. line: metres into the first section */
extern layout_t LAYOUTS[NUM_LAYOUTS];
void layout_wander(float x, float z, float h, unsigned seed);            /* makes up LAYOUT_WANDER: down the hillside road at this place, and on from there wherever it leads */
#define TRACK_LINE_X -196.0f            /* the start line, on the main straight */
#define TRACK_LINE_Z 230.0f
int  track_points(int section);                                         /* a point every 4 m or so */
void track_point(int section, int k, float *x, float *z);
int  layout_points(int layout, int section);                            /* the same for the section of a layout, there or on the hillside */
void layout_point(int layout, int section, int k, float *x, float *z);
float layout_half(int layout, int section);                             /* half the road's width */
int  layout_sections(int layout);
bool track_uses(int layout, int section);
int  track_sections(void);
#endif
