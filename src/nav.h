#ifndef SR_NAV_H
#define SR_NAV_H
/* Finds the way through the streets. Plain C with no N64 calls. */
#define NAV_MAX 260
typedef struct { int n; float p[NAV_MAX][2]; float left; } nav_t;     /* points 8 m apart from here to there; metres to go */
extern nav_t nav;
void nav_route(float x, float z, float h, float tx, float tz);
void nav_ahead(float metres, float *x, float *z);       /* the point this far along the way */
#endif
