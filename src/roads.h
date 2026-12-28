#ifndef SR_ROADS_H
#define SR_ROADS_H
/* The roads of the hillside, the highway and the airport as nets: junctions, and the roads that wind between them. The city's streets are a grid
   (streets.h); these are not, so the way to somewhere and the traffic go by this here. Plain C with no N64 calls. The numbers come from
   tools/hill_plan.py, tools/highway_plan.py and tools/airport_plan.py. One net is in use at a time. */
#include <stdbool.h>
enum { PAD_PEAK, PAD_VISTA, PAD_VINE, PAD_LACQUER, PAD_OWL, PAD_BARN, PAD_HOME, PAD_RALLY, HILL_PADS };     /* the hillside's forecourts */
enum { NET_HILLS, NET_HIGHWAY, NET_AIRPORT, NET_DRIFT, NETS_ };
enum { ROAD_ONEWAY = 1, ROAD_CLOSED = 2 };        /* only from a to b; no traffic: runways, taxiways, the speedway */
typedef struct { unsigned char a, b, kind; float half; } net_road_t;

int   road_net(int which);                                              /* the net all the others are about; returns the one before */
int   road_net_now(void);
int   road_count(void);
int   road_nodes(void);
int   road_way_out(void);                                               /* the junction where traffic comes and goes, in the middle of the hillside's bridge or at the airport's gate; or -1 */
void  road_ends(int road, int *a, int *b);                              /* the junctions it joins */
float road_begins(int road);                                            /* how high it is where it begins; on the drift grounds, whose roads are the routes of the races */
bool  road_oneway(int road);                                            /* only from the first to the second */
bool  road_closed(int road);                                             /* to traffic */
float road_length(int road);
float road_half(int road);                                              /* half its width */
void  road_at(int road, float along, float right, float *x, float *z, float *h);  /* a place so far along and to the right of the middle, and the way the road runs there */
float road_bend(int road, float along);                                 /* how sharp it is: radians a metre */
void  road_snap(float x, float z, int *road, float *along);             /* the nearest place on any road */
int   road_points(int road);                                            /* the centre line, points a few metres apart */
void  road_point(int road, int k, float *x, float *z);
void  road_pad(int pad, float *x, float *z, float *h);
int   road_exits(int node, int from, int *road, int max);               /* the roads that leave a junction, but for the one that was come by */
#endif
