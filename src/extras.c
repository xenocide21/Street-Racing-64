#include "extras.h"
#include "car.h"
#include "save.h"

unsigned extras;
const char *const EXTRA_NAME[NUM_EXTRAS][2] = {
    { "MOON GRAVITY", "HILLS ARE RAMPS NOW" }, { "ENDLESS NITROUS", "THE BOTTLE NEVER EMPTIES" }, { "GLASS CARS", "EVERY KNOCK IS A BIG ONE" }, { "RICH", "TEN MILLION TO SPEND" },
    { "EVERYTHING OPEN", "EVERY RACE, EVERY AREA" }, { "RAINBOW PAINT", "ALL THE COLOURS AT ONCE" }, { "FOWL PLAY", "BY ORDER OF GALLUCCI" },
};
static profile_t own;           /* the player's, from before the first was switched on */

static void apply(void)
{
    const settings_t set = me.set; me = own; me.set = set;
    if (extra_on(EXTRA_RICH)) me.cash += 10000000;
    if (extra_on(EXTRA_OPEN)) { if (me.rep < 9999) me.rep = 9999; me.story.chapter = 8; me.story.unseen = 0; me.story.met = 1; }
    car_gravity = extra_on(EXTRA_MOON) ? .17f : 1; car_tough = extra_on(EXTRA_GLASS) ? .3f : 1;
}
void extras_switch(int k) { if (!extras) own = me; extras ^= 1u << k; apply(); }
void extras_off(void) { if (extras) { extras = 0; apply(); } }
void extras_forget(void) { extras = 0; car_gravity = car_tough = 1; }
