#ifndef SR_EXTRAS_H
#define SR_EXTRAS_H
/* What the title screen does not tell. While any of it is on nothing is saved, and the player's own game waits untouched. */
#include <stdbool.h>

enum { EXTRA_MOON, EXTRA_NITROUS, EXTRA_GLASS, EXTRA_RICH, EXTRA_OPEN, EXTRA_RAINBOW, EXTRA_FOWL, NUM_EXTRAS };
extern unsigned extras;                     /* one bit each */
static inline bool extra_on(int k) { return extras >> k & 1; }
extern const char *const EXTRA_NAME[NUM_EXTRAS][2];

void extras_switch(int k);
void extras_off(void);                      /* all of them; the player's own game is back */
void extras_forget(void);                   /* the same for a new game: the old one does not come back */
#endif
