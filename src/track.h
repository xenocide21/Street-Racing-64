#ifndef SR_TRACK_H
#define SR_TRACK_H
/* The raceway's layouts: which of its sections are open, and in which order. Plain C with no N64 calls. */
#include <stdbool.h>
enum { LAYOUT_CITY, LAYOUT_CLUB, LAYOUT_CLUB_BACK, LAYOUT_HILL, LAYOUT_HILL_BACK, LAYOUT_SWITCHBACK, LAYOUT_TOUR, LAYOUT_GRAND_PRIX, NUM_LAYOUTS };
typedef struct { const char *name, *about; signed char part[14]; } layout_t;     /* sections (TS_... + 1); negative when driven the other way */
extern const layout_t LAYOUTS[NUM_LAYOUTS];
#define TRACK_LINE_X -196.0f            /* the start line, on the main straight */
#define TRACK_LINE_Z 230.0f
int  track_points(int section);                                         /* a point every 4 m or so */
void track_point(int section, int k, float *x, float *z);
bool track_uses(int layout, int section);
int  track_sections(void);
#endif
