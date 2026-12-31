#ifndef SR_DEMO_H
#define SR_DEMO_H
/* The chapter 1 demo for web browsers (web/README.md). In the game for the console DEMO is 0 and none of this is there.
   What it has: the city and the highway, chapter 1, tier C vehicles, the first level of parts and looks. Everything else can be seen, and asks for the full game. */
#include <stdbool.h>
#ifdef WEB_DEMO
#define DEMO 1
#else
#define DEMO 0
#endif

typedef enum { ASK_GAME, ASK_PARTS, ASK_CARS, ASK_LOOKS, ASK_RACEWAY, ASK_BOWL, ASK_CUP, ASK_DRIFT, ASK_QUICK, ASK_END } ask_t;
#define NOT_IN_DEMO 99                  /* chapters that would have to be won for the areas that are not in it */
#define DEMO_CASH 12                    /* of the hidden cash */
#define DEMO_SAYS "IN THE FULL GAME"
#define PAGE_DEMO 9                     /* of G_STORY: beside those in campaign.h */

bool demo_locked(int event);            /* a race that is not in it */
bool demo_place(int k);                 /* one of places[] that is not */
void demo_ask(ask_t what);              /* opens the page that says so, over whatever is there */
bool demo_step(bool a, bool b);         /* on that page; true: it was left */
void demo_draw(void);
static inline bool demo_cash(int k) { return k < 36 && k % 3 == 0; }
#endif
