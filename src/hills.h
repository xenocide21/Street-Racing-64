#ifndef SR_HILLS_H
#define SR_HILLS_H
/* The hillside's roads as a net: junctions, and the roads that wind between them. The city's streets are a grid (streets.h); these are
   not, so the way to somewhere and the traffic go by this here. Plain C with no N64 calls. The numbers come from tools/hill_plan.py. */
#include <stdbool.h>
enum { PAD_PEAK, PAD_VISTA, PAD_VINE, PAD_LACQUER, PAD_OWL, PAD_BARN, PAD_HOME, HILL_PADS };     /* the forecourts */

int   hill_roads(void);
int   hill_nodes(void);
int   hill_bridge(void);                                                 /* the junction in the middle of the bridge: the way out */
void  hill_ends(int road, int *a, int *b);                              /* the junctions it joins */
float hill_length(int road);
float hill_half(int road);                                              /* half its width */
void  hill_at(int road, float along, float right, float *x, float *z, float *h);  /* a place so far along and to the right of the middle, and the way the road runs there */
float hill_bend(int road, float along);                                 /* how sharp it is: radians a metre */
void  hill_snap(float x, float z, int *road, float *along);             /* the nearest place on any road */
int   hill_points(int road);                                            /* the centre line, a point every 4 m or so */
void  hill_point(int road, int k, float *x, float *z);
void  hill_pad(int pad, float *x, float *z, float *h);
int   hill_exits(int node, int from, int *road, int max);               /* the roads that leave a junction, but for the one that was come by */
#endif
