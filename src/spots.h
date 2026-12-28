/* the hiding spots: x, z, height above the ground. Those of the city and the hillside come from the scripts that build them; at the airport there is room enough:
   in the hangar one can drive through, between the other hangars, behind the freight, in the corners by the terminal, among the parked cars and behind the stands */
#include "city_yards.h"
#include "hill_hides.h"
static const spot_t CITY_SPOTS[] = { YARD_SPOTS }, HILL_SPOTS[] = { HILL_HIDES };
static const spot_t AIR_SPOTS[] = { { 520, 240, 0 }, { -645, 120, 0 }, { -636, 250, 0 }, { 530, 173, 0 }, { 640, 364, 0 }, { -95, 230, 0 }, { 95, 230, 0 }, { 110, 416, 0 }, { -290, -644, 0 }, { -515, -232, 0 } };
