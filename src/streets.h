#ifndef SR_STREETS_H
#define SR_STREETS_H
/*
 * The street plan and what is solid in it. Plain C with no N64 calls, so tools/racesim.c
 * can run whole races on a PC. Metres.
 */
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int nx, nz; float *xs, *zs;                         /* street centre lines */
    float x0, z0;                                       /* the map's corner */
    int nrect, ncirc; float *rect, *circ;               /* solid boxes and round things */
    int qw, qh; uint16_t *qstart, *qlist;               /* which of them are in each 32 m square */
    int gw, gh; uint8_t *raised;                        /* the ground, 2 m squares */
} streets_t;
extern streets_t streets;

#define CITY_R 62.0f            /* ring road corner radius */

bool city_collide(float x, float z, float rad, float *nx, float *nz, float *depth);
int  city_ground(float x, float z);                 /* 0 road, 1 pavement, 2 grass */
float city_half_x(int i);                           /* half width of a north-south street */
float city_half_z(int j);
bool city_corner(int i, int j);

/* the traffic lights */
enum { SIGNAL_STOP, SIGNAL_AMBER, SIGNAL_GO };
extern float signal_time;                           /* seconds; the traffic winds it on */
int signal_at(int i, int j, bool alongx);           /* what drivers going that way see at a junction; always GO where there are none */
#endif
