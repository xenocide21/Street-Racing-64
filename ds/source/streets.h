#ifndef SR_STREETS_H
#define SR_STREETS_H
/*
 * The street plan and what is solid in it. Plain C with no N64 calls, so tools/racesim.c
 * can run whole races on a PC. Metres.
 */
#include <stdbool.h>
#include <stdint.h>
#include "car.h"

typedef struct {
    int nx, nz; float *xs, *zs;                         /* street centre lines */
    float x0, z0;                                       /* the map's corner */ const uint16_t *gidx; const uint8_t *gblk; int gbw; const uint16_t *widx; const int8_t *wblk; int wbw;       /* on the DS ground and walls are kept in blocks, see tools/highway.py */
    int nrect, ncirc; float *rect, *circ;               /* solid boxes and round things */
    int16_t *top;                                       /* the city has this: where each box has its roof, see roof_of() in streets.c. Without it they are endless */
    int qw, qh; uint16_t *qstart, *qlist;               /* which of them are in each 32 m square */
    int gw, gh; uint8_t *raised;                        /* the ground, 2 m squares; a bit each in a world with a wall */
    int hw, hh; int16_t *ht;                            /* how high it is, in 1/128 m, */
    float fine;                                         /* and how many of those a metre: 1/8, or 1/4 in the hills */
    bool highway;                                       /* its bridges come from highway_deck.h */
    bool airport;
    bool floors;                                        /* the drift grounds: a garage with storeys, see drift_deck.h */
    bool dirt;                                          /* the arena: ground of kind 3, and the ring of the derby, see derby_ring.h */
    bool rally;                                         /* the rally park: its roads are dirt */
    int ww, wh; int8_t *wall;                           /* the track has this: metres to the wall, every 4 m, in 1/4 m */
} streets_t;
extern streets_t streets; extern streets_t plan_city, plan_highway; void streets_at(float x, float z); bool in_city(float x, float z);
#define MAP_M (streets.highway || streets.airport ? 6 : streets.dirt ? 2 : 3)        /* metres to a pixel of the world's map */
#define STREETS_FINE(head) ((head)[18] * 3 > (head)[14] ? 0.25f : 0.125f)      /* from a world file: the height grid's width beside that of the ground */

#define CITY_R 62.0f            /* ring road corner radius */

/* roads can lie above each other: y is how high whoever asks is, or ON_GROUND */
#define ON_GROUND (-99.0f)
bool city_collide(float x, float y, float z, float rad, float *nx, float *nz, float *depth);
int  city_ground(float x, float z);                 /* 0 road, 1 pavement, 2 grass, 3 dirt */
float ground_grip(int kind);                        /* how well tyres hold on it */
bool on_road(int kind);                             /* that is what the roads are made of here: in the rally park, dirt */
bool solid_collide(float x, float y, float z, float rad, float *nx, float *nz, float *depth);         /* the same, and the barriers of a course; for cars. A camera looks over them */
void course_use(int k);                             /* sets the stadium's barriers up for its race k, or puts them away: -1 */
void ring_use(bool on);                             /* the same for the ring of the derby and the scrap round it */
void edge_open(bool on);                            /* the hillside no longer holds a car on its roads */
bool course_away(int chunk);                        /* this piece of the drift grounds is of another course, or of the derby */
float city_ceiling(float x, float y, float z);      /* how high one can be there: under the next floor of the garage, or anywhere */
float city_floor(float y);                          /* the storey of the garage that is under something at this height */
ground_t drift_surface(float x, float y, float z);  /* city_surface() of the drift grounds; needs no world in memory */
float city_height(float x, float z);                /* of the road, without the kerb */
float grass_below(float x, float z);                /* how much lower than city_surface() the grass beside a race track is drawn */
bool city_aloft(float x, float y, float z);         /* up on a roof of the city, or in the air as high as one */
void street_near(float x, float z, float *sx, float *sz, float *h);  /* the nearest place on a street of the city, in the right-hand lane, and the way it goes */
ground_t city_surface(float x, float y, float z);   /* what a car stands on */
void place_car(car_t *c, float x, float z, float h);     /* on the ground */
void place_car_at(car_t *c, float x, float y, float z, float h);
float city_half_x(int i);                           /* half width of a north-south street */
float city_half_z(int j);
bool city_corner(int i, int j);

/* the traffic lights */
enum { SIGNAL_STOP, SIGNAL_AMBER, SIGNAL_GO };
extern float signal_time;                           /* seconds; the traffic winds it on */
int signal_at(int i, int j, bool alongx);           /* what drivers going that way see at a junction; always GO where there are none */
#endif
