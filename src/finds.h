#ifndef SR_FINDS_H
#define SR_FINDS_H
/* Things to find in the city: cash, and tips. Each is there once and then gone for good. */
#include "car.h"
#include "render.h"

#define NUM_CASH 48
#define NUM_TIPS 24
extern const char *const TIPS[NUM_TIPS][2];

int finds_cash(void);           /* how many the player has */
int finds_tips(void);
#define NUM_HILL_CASH 24
int finds_hill_cash(void);      /* the same on the hillside */
bool finds_step(const car_t *car, float dt);            /* driving about; true when something was found, and the save has news */
int finds_holos(const car_t *car, holo_t *h, int max);  /* those near the car; returns how many */
#endif
