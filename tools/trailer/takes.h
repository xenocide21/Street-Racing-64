/* The takes of the trailer: make DEFS="-DTRAILER" plays them one after the other instead of the opening film, and
   tools/trailer/rec.js records them. Written like the shots in src/cine.c. RACED ones are real races with the computer at
   every wheel; their keys are metres to the left, up and ahead of a racer, or with .ahead from a place by the road. */
#include "shop.h"
#include "hero.h"
#define ON_TRACK(k) (TRACK_EVENT + (k))
#define ON_HILL(k)  (HILL_EVENT + (k))
#define ON_HWAY(k)  (HWAY_EVENT + (k))
#define ON_AIR(k)   (AIR_EVENT + (k))
#define ME(veh, look) .act = { { DRIVES, veh, look } }
#define FILMED_(w) .kind = FILMED, .world = w, .on = -1, .at = -1
#define RACED_(w, e) .kind = RACED, .world = w, .event = e, .on = 0, .at = 0, .hear = 0
static shot_t TAKES[] = {
    /* 0 to 3: the hook */
    { .len = 3.4f, FILMED_(WORLD_HALL), .act = { { STANDS, V_IMPERATORE, L_BLACK, 0, -4, 0, .dark = true, .cue = { { LIGHTS, 1.35f, 9 }, { REV, 1.9f, 2.3f, 5200 }, { REV, 2.6f, 3.2f, 6400 } } } }, KEYS({ 0, 0, .62f, 7.4f, 0, .62f, 0, .62f }, { 3.4f, 0, .55f, 5.6f, 0, .62f, 0, .60f }), .on = 0, .at = 0, .dim = .45f, .flare = 1.6f, .hear = 0 },
    { .len = 2.4f, FILMED_(WORLD_CITY), .reach = 370, KEYS({ 0, 196, 58, 190, 110, 30, 20, .95f }, { 2.4f, 176, 50, 160, 110, 30, 10, .95f }), .sight = DOWNTOWN, .nsight = 11, .rain = .7f, .hear = -1 },
    { .len = 1.8f, .kind = GAUGE, .world = WORLD_CITY, .on = 0, .at = 0, .reach = 60, .act = { { STANDS, V_RAIJIN, L_WIDE, 104, 143.2f, EAST, .cue = { { REV, .1f, 9, 8000 } } } }, KEYS({ 0, 1.5f, .5f, 2, 0, .5f, 0 }), .dim = .8f, .hear = 0, .event = 1 },
    { .len = 2.0f, FILMED_(WORLD_CITY), .act = { { STANDS, V_VIGILANTE, L_BLACK, 104, 146.8f, EAST, .cue = { { BURNOUT, 0, 9 }, { REV, 0, 9, 6300 } } }, { STANDS, V_KOMET, L_WHITE, 104, 143.2f, EAST }, { STANDS, V_ARASHI, L_DEMO, 104, 150.4f, EAST, .cue = { { BURNOUT, .5f, 9 }, { REV, .5f, 9, 6300 } } } }, KEYS({ 0, 98.4f, .4f, 149.6f, 104, .7f, 146.4f, .9f }, { 2, 98.8f, .5f, 148.4f, 104, .7f, 146.4f, .9f }), .rain = .3f, .hear = 0, .shake = .3f },
    /* 4 to 13: the city */
    { .len = 2.4f, RACED_(WORLD_CITY, 24), ME(V_TEMPESTA, L_EXOTIC), .skip = 60, .v = 46, .ahead = 62, KEYS({ 0, 4.0f, .6f, 0, 0, .6f, 0, .95f }, { 2.4f, 3.8f, .6f, 0, 0, .6f, 0, .7f }), .shake = .2f, .traffic = 5, .clear = 60 },
    { .len = 2.4f, RACED_(WORLD_CITY, 24), ME(V_TEMPESTA, L_EXOTIC), .skip = 180, .lead = 17, .v = 50, KEYS({ 0, -2.6f, .7f, 5.4f, 0, .6f, 0, .95f }, { 2.4f, 1.8f, .55f, 5.8f, 0, .6f, 0, .95f }), .shake = .3f, .traffic = 5, .clear = 60 },
    { .len = 2.4f, FILMED_(WORLD_CITY), .on = 0, .act = { { DRIVES, V_RONIN, L_TUNER, -112, 23.4f, EAST, 47, 95, WAY({ -30, 23.4f }, { 20, 20.5f }, { 200, 19.5f }), .cue = { { NITRO, .3f, 3 } } }, { DRIVES, V_COPPERHEAD, L_MUSCLE, -100, 18, EAST, 46, 50, WAY({ 240, 18 }) }, { DRIVES, V_COMET, L_DEMO, -84, 26.4f, EAST, 46, 50, WAY({ 240, 26.4f }) } }, KEYS({ 0, 1.6f, 1.0f, -5.0f, 0, .9f, 6, 1.0f }, { .6f, 1.2f, .9f, -5.8f, 0, .9f, 6, 1.3f }, { 2.4f, -1.2f, 1.1f, -5.6f, .2f, .9f, 6, 1.3f }), .hear = 0, .shake = .4f },
    { .len = 2.8f, FILMED_(WORLD_CITY), .at = 0, .act = { { DRIVES, V_RONIN, L_PURPLE, 253, 208, 0, 23, 27, WAY({ 253, 246 }, { 272, 253 }, { 340, 253 }), .cue = { { SLIDE, .85f, 1.7f, 1 }, { STEER, 1.7f, 2.1f, .55f } } } }, KEYS({ 0, 264.6f, .45f, 246.4f, 0, .5f, 0, .9f }, { 2.8f, 266.8f, .5f, 244.6f, 0, .5f, 0, .8f }), .hear = 0, .shake = .2f },
    { .len = 2.0f, RACED_(WORLD_CITY, 33), ME(V_RAIJIN, L_WIDE), .corner = 2, .run = 60, .v = 34, KEYS({ 0, 2.15f, .55f, -1.5f, .9f, .5f, 3.2f, 1.05f }), .shake = .3f },
    { .len = 2.0f, RACED_(WORLD_CITY, 30), ME(V_IMPERATORE, L_EXOTIC), .skip = 60, .v = 52, KEYS({ 0, 0, 15, -7, 0, 0, 5, .95f }, { 2, 0, 10, -5, 0, 0, 4, .95f }), .traffic = 6, .clear = 40 },
    { .len = 2.6f, RACED_(WORLD_CITY, 73), ME(V_IRONSIDE, L_MUSCLE), .skip = 60, .v = 36, .ahead = 48, KEYS({ 0, -5.2f, .8f, 0, 0, 1.0f, 0, .95f }, { 2.6f, -5, .9f, 0, 0, 1.0f, 0, .7f }), .shake = .3f },
    { .len = 2.6f, RACED_(WORLD_CITY, 73), ME(V_IRONSIDE, L_MUSCLE), .skip = 140, .lead = 17, .v = 38, KEYS({ 0, 3.4f, 1.0f, 6.4f, 0, 1.0f, 0, .95f }, { 2.6f, -2.8f, .9f, 6.8f, 0, 1.0f, 0, .95f }), .shake = .3f },
    { .len = 2.4f, RACED_(WORLD_CITY, 26), ME(V_VIGILANTE, L_MUSCLE), .skip = 60, .v = 40, .on = 0, KEYS({ 0, -5.0f, .7f, 2.2f, 1.2f, .7f, 0, .95f }, { 2.4f, -4.0f, .6f, 3.6f, 1.2f, .7f, 0, .95f }), .shake = .3f },
    { .len = 2.4f, RACED_(WORLD_CITY, 31), ME(V_KOMET, L_WHITE), .skip = 260, .v = 46, KEYS({ 0, 0, 2.1f, -6.6f, 0, .9f, 5, 1.1f }), .shake = .3f, .traffic = 10, .clear = 40 },
    /* 14 to 17: the hillside */
    { .len = 4.0f, RACED_(WORLD_HILLS, ON_HILL(20)), ME(V_TENSHI, L_TUNER), .skip = 420, .v = 26, KEYS({ 0, 9, 11, -15, 0, 0, 7, .95f }, { 4, -7, 7, -11, 0, 0, 7, .95f }) },
    { .len = 2.6f, RACED_(WORLD_HILLS, ON_HILL(12)), ME(V_RONIN, L_PURPLE), .corner = 1, .run = 34, .v = 22, .ahead = 40, KEYS({ 0, -6.5f, .8f, 0, 0, .6f, 0, .95f }, { 2.6f, -6.5f, .8f, 0, 0, .6f, 0, .85f }), .shake = .2f },
    { .len = 2.6f, RACED_(WORLD_HILLS, ON_HILL(18)), ME(V_ARASHI, L_DEMO), .skip = 300, .lead = 17, .v = 32, KEYS({ 0, -2.4f, .7f, 5.4f, 0, .6f, 0, 1.0f }, { 2.6f, 1.6f, .7f, 5.4f, 0, .6f, 0, 1.0f }), .shake = .3f },
    { .len = 2.6f, RACED_(WORLD_HILLS, ON_HILL(19)), ME(V_RAIJIN, L_WIDE), .skip = 900, .v = 34, KEYS({ 0, .8f, 1.6f, -6.2f, 0, .9f, 6, 1.1f }), .shake = .3f },
    /* 18 to 21: the highway */
    { .len = 4.0f, RACED_(WORLD_HIGHWAY, ON_HWAY(16)), ME(V_IMPERATORE, L_EXOTIC), .skip = 700, .v = 68, KEYS({ 0, 7, 10, -16, 0, 0, 9, .95f }, { 4, -5, 5, -10, 0, 0, 9, 1.0f }), .traffic = 8, .clear = 60 },
    { .len = 2.6f, RACED_(WORLD_HIGHWAY, ON_HWAY(16)), ME(V_IMPERATORE, L_EXOTIC), .skip = 2300, .v = 72, .ahead = 90, KEYS({ 0, 5.6f, .8f, 0, 0, .6f, 0, .85f }, { 2.6f, 5.6f, .8f, 0, 0, .6f, 0, .6f }), .shake = .4f },
    { .len = 2.6f, RACED_(WORLD_HIGHWAY, ON_HWAY(10)), ME(V_COMET, L_WHITE), .skip = 500, .lead = 17, .v = 66, KEYS({ 0, -2.6f, .6f, 5.2f, 0, .6f, 0, 1.0f }, { 2.6f, 1.4f, .5f, 5.8f, 0, .6f, 0, 1.0f }), .shake = .4f, .traffic = 6, .clear = 60 },
    { .len = 2.6f, RACED_(WORLD_HIGHWAY, ON_HWAY(15)), ME(V_RONIN, L_TUNER), .skip = 900, .lead = 9, .v = 70, KEYS({ 0, -2.1f, .5f, -1.4f, -.9f, .5f, 3.4f, 1.1f }), .shake = .5f, .traffic = 8, .clear = 40 },
    /* 22 to 25: the airport */
    { .len = 4.0f, RACED_(WORLD_AIRPORT, ON_AIR(3)), ME(V_COMET, L_DEMO), .skip = 260, .v = 36, KEYS({ 0, 8, 12, -18, 0, 0, 9, .95f }, { 4, -5, 6, -11, 0, 0, 9, .95f }) },
    { .len = 3.4f, RACED_(WORLD_AIRPORT, ON_AIR(14)), ME(V_VIGILANTE, L_MUSCLE), .skip = 300, .v = 66, .plane = -130, KEYS({ 0, 1.6f, .9f, 7.0f, 0, 1.6f, 0, 1.0f }, { 3.4f, -1.6f, .8f, 7.4f, 0, 1.9f, 0, 1.0f }), .shake = .3f },
    { .len = 2.6f, RACED_(WORLD_AIRPORT, ON_AIR(13)), ME(V_VIGILANTE, L_MUSCLE), .skip = 700, .v = 44, .ahead = 62, KEYS({ 0, -5, .8f, 0, 0, .6f, 0, .85f }, { 2.6f, -5, .8f, 0, 0, .6f, 0, .6f }), .shake = .4f },
    { .len = 2.6f, RACED_(WORLD_AIRPORT, ON_AIR(3)), ME(V_TEMPESTA, L_WHITE), .skip = 900, .v = 38, KEYS({ 0, 0, 1.9f, -6.4f, 0, .9f, 6, 1.15f }), .shake = .4f },
    /* 26 to 28: the raceway */
    { .len = 4.0f, RACED_(WORLD_TRACK, ON_TRACK(15)), ME(V_KOMET, L_WIDE), .skip = 60, .v = 44, KEYS({ 0, 8, 10, -15, 0, 0, 7, .95f }, { 4, -5, 5, -10, 0, 0, 7, .95f }) },
    { .len = 2.6f, RACED_(WORLD_TRACK, ON_TRACK(15)), ME(V_KOMET, L_WIDE), .corner = 2, .run = 60, .v = 34, .ahead = 62, KEYS({ 0, 4.6f, .7f, 0, 0, .6f, 0, .95f }, { 2.6f, 4.6f, .7f, 0, 0, .6f, 0, .75f }), .shake = .2f },
    { .len = 2.6f, RACED_(WORLD_TRACK, ON_TRACK(13)), ME(V_ARASHI, L_WHITE), .skip = 500, .lead = 17, .v = 30, KEYS({ 0, -2.6f, .8f, 5.6f, 0, .6f, 0, .95f }, { 2.6f, 2.0f, .7f, 5.4f, 0, .6f, 0, .95f }), .shake = .3f },
    /* 29 to 32: from the driver's seat, with the dials */
    { .len = 4.6f, RACED_(WORLD_CITY, 21), ME(V_VIGILANTE, L_MUSCLE), .skip = 60, .v = 34, .hud = true, .traffic = 6, .clear = 60 },
    { .len = 12.0f, RACED_(WORLD_DRIFT, 29), ME(V_RONIN, L_PURPLE), .corner = 1, .run = 60, .v = 26, .hud = true, .pad = true },
    { .len = 3.6f, RACED_(WORLD_CITY, 31), ME(V_RAIJIN, L_WIDE), .skip = 200, .v = 40, .hud = true, .traffic = 5, .clear = 60 },
    { .len = 3.6f, RACED_(WORLD_CITY, 36), ME(V_VIGILANTE, L_BLACK), .skip = 4, .v = 12, .hud = true },
    /* 33 to 38: what stands in the garage */
    #define CARS_(a, la, b, lb, c, lc) .act = { { STANDS, a, la, -3.4f, -9.3f, 0 }, { STANDS, b, lb, 0, -9.3f, 0 }, { STANDS, c, lc, 3.4f, -9.3f, 0 } }
    #define PAN_ KEYS({ 0, 2.3f, .7f, 4.6f, 0, .55f, .4f, .85f }, { 1.4f, .7f, .55f, 5.0f, 0, .55f, .4f, .85f }), .on = 1, .at = 1, .flare = .5f, .hear = -1
    #define PAN2_ KEYS({ 0, -2.6f, .6f, 4.4f, 0, .55f, .4f, .85f }, { 1.4f, -1.2f, .8f, 5.0f, 0, .55f, .4f, .85f }), .on = 1, .at = 1, .flare = .5f, .hear = -1
    { .len = 1.4f, FILMED_(WORLD_HALL), CARS_(V_GRILLO, L_DEMO, V_TENSHI, L_TUNER, V_NORDEN, L_SEDAN), PAN_ },
    { .len = 1.4f, FILMED_(WORLD_HALL), CARS_(V_OUTLAW, L_WIDE, V_VIGILANTE, L_MUSCLE, V_COPPERHEAD, L_BLACK), PAN2_ },
    { .len = 1.4f, FILMED_(WORLD_HALL), CARS_(V_FRECCIA, L_MUSCLE, V_WASP, L_DEMO, V_TANUKI, L_WHITE), PAN_ },
    { .len = 1.4f, FILMED_(WORLD_HALL), CARS_(V_KURIER, L_WHITE, V_IRONSIDE, L_WIDE, V_HAULMASTER, L_SEDAN), PAN2_ },
    { .len = 1.4f, FILMED_(WORLD_HALL), CARS_(V_GIPFEL, L_BLACK, V_MASTINO, L_PURPLE, V_SIDEWINDER, L_DEMO), PAN_ },
    { .len = 1.4f, FILMED_(WORLD_HALL), CARS_(V_TEMPESTA, L_WHITE, V_IMPERATORE, L_EXOTIC, V_COMET, L_TUNER), PAN2_ },
    /* 39: one of them being built */
    { .len = 9.4f, .kind = REVOLVES, .world = WORLD_HALL, .on = -1, .at = -1, .act = { { STANDS, V_TENSHI, L_STOCK, 0, 0, 0, .dark = true, .cue = { { LIGHTS, 7.97f, 99 }, { REV, 8.1f, 8.45f, 6800 }, { REV, 8.65f, 9.2f, 7300 } } } }, .hear = 0, .flare = .9f },
    /* 40 to 47: the finale */
    { .len = 2.4f, FILMED_(WORLD_CITY), .on = 1, .reach = 300, .act = { { DRIVES, V_TEMPESTA, L_EXOTIC, -108, 348, EAST, 62, 90, WAY({ 200, 348 }), .cue = { { NITRO, .8f, 9 } } }, { DRIVES, V_RONIN, L_TUNER, -112, 352.3f, EAST, 62, 90, WAY({ 200, 352.3f }), .cue = { { NITRO, .5f, 9 } } } }, KEYS({ 0, 2.0f, .8f, -5.8f, 1.6f, 1.4f, 6, 1.1f }, { 2.4f, 2.0f, 1.0f, -5.4f, 1.6f, 1.4f, 6, 1.3f }), .hear = 1, .shake = .5f },
    { .len = 2.4f, FILMED_(WORLD_CITY), .on = 0, .act = { { DRIVES, V_TEMPESTA, L_EXOTIC, -80, 348.2f, EAST, 64, 72, WAY({ 200, 348.2f }) }, { DRIVES, V_RONIN, L_TUNER, -80.2f, 351.6f, EAST, 64.4f, 72, WAY({ 200, 351.6f }) } }, KEYS({ 0, 5.0f, .5f, 4.6f, 1.6f, .65f, 0, .95f }, { 2.4f, .4f, .5f, 5.4f, 1.6f, .65f, 0, .95f }), .hear = 0, .shake = .4f, .flare = .7f },
    { .len = 2.4f, FILMED_(WORLD_CITY), .on = 0, .act = { { DRIVES, V_KOMET, L_WHITE, -409.4f, 100, NORTH, 42, 52, WAY({ -415.5f, 84 }, { -416, -60 }), .cue = { { GRIND, .3f, 1.6f } } }, { DRIVES, V_VIGILANTE, L_MUSCLE, -406.2f, 104, NORTH, 43, 53, WAY({ -407.5f, 78 }, { -409.5f, -60 }) } }, KEYS({ 0, -2.6f, .8f, 5.6f, .5f, .6f, -.4f, 1.0f }, { 2.0f, -.4f, .7f, 5.0f, .6f, .6f, -.8f, 1.0f }), .hear = 0, .shake = .5f },
    { .len = 2.4f, RACED_(WORLD_HIGHWAY, ON_HWAY(16)), ME(V_RAIJIN, L_BLACK), .skip = 2100, .lead = 15, .v = 76, KEYS({ 0, 1.2f, 1.0f, 6.0f, 0, .7f, -4, 1.05f }), .shake = .5f },
    { .len = 2.4f, RACED_(WORLD_HILLS, ON_HILL(17)), ME(V_RONIN, L_PURPLE), .corner = 2, .run = 26, .v = 20, KEYS({ 0, 4.6f, 1.2f, 1.0f, 0, .5f, 0, 1.0f }, { 2.4f, 4.0f, .8f, 3.0f, 0, .5f, 0, 1.0f }), .shake = .3f },
    { .len = 2.4f, RACED_(WORLD_CITY, 36), ME(V_IMPERATORE, L_MUSCLE), .skip = 120, .v = 60, KEYS({ 0, 0, 1.5f, -5.6f, 0, .9f, 6, 1.35f }), .shake = .6f },
    { .len = 2.4f, RACED_(WORLD_CITY, 34), ME(V_TEMPESTA, L_EXOTIC), .corner = 1, .run = 50, .v = 38, .ahead = 46, KEYS({ 0, 6, .6f, 0, 0, .5f, 0, .95f }, { 2.4f, 6, .6f, 0, 0, .5f, 0, .75f }), .shake = .3f },
    { .len = 2.4f, FILMED_(WORLD_CITY), .act = { { DRIVES, V_TEMPESTA, L_EXOTIC, -30, 347.9f, EAST, 74, 92, WAY({ 200, 347.9f }), .cue = { { NITRO, 0, 9 } } }, { DRIVES, V_RONIN, L_TUNER, -30.4f, 352.1f, EAST, 74.4f, 92, WAY({ 200, 352.1f }), .cue = { { NITRO, 0, 9 } } } }, KEYS({ 0, 101, .42f, 350, 30, 1.0f, 350, .6f }, { 2.4f, 101, .42f, 350, 30, 1.0f, 350, .95f }), .hear = 0, .shake = .3f, .flare = 2.2f },
    /* 48: the picture behind the title */
    { .len = 11, FILMED_(WORLD_CITY), .reach = 370, .act = { { STANDS, V_TEMPESTA, L_EXOTIC, 104, 146.8f, EAST }, { STANDS, V_RONIN, L_TUNER, 104, 143.2f, EAST }, { STANDS, V_VIGILANTE, L_MUSCLE, 104, 150.4f, EAST } }, KEYS({ 0, 112.4f, .5f, 150.6f, 104, 1.5f, 147, .95f }, { 11, 111.6f, .5f, 143.6f, 104, 1.5f, 146.6f, .95f }), .rain = .4f, .hear = -1, .flare = 1.0f },
    /* 49 to 58: more of the city */
    { .len = 2.6f, RACED_(WORLD_CITY, 32), ME(V_IMPERATORE, L_BLACK), .skip = 120, .v = 48, KEYS({ 0, 2.4f, .45f, -4.6f, .2f, .6f, 4, .95f }, { 2.6f, -1.8f, .5f, -5.0f, 0, .6f, 5, 1.05f }), .shake = .4f, .traffic = 6, .clear = 40 },
    { .len = 2.6f, RACED_(WORLD_CITY, 34), ME(V_RAIJIN, L_WHITE), .corner = 2, .run = 56, .v = 34, .ahead = 50, KEYS({ 0, -5.5f, .5f, 0, 0, .5f, 0, 1.0f }, { 2.6f, -5.5f, .5f, 0, 0, .5f, 0, .75f }), .shake = .3f },
    { .len = 2.6f, RACED_(WORLD_CITY, 35), ME(V_TEMPESTA, L_WHITE), .skip = 200, .v = 50, KEYS({ 0, 1.75f, .42f, -2.6f, .8f, .4f, 2.4f, 1.1f }), .shake = .4f, .traffic = 5, .clear = 60 },
    { .len = 3.0f, RACED_(WORLD_CITY, 15), ME(V_ARASHI, L_TUNER), .skip = 330, .lead = 8, .v = 44, KEYS({ 0, 5.4f, .7f, 1.0f, 0, .7f, 0, .95f }, { 3, 4.6f, .7f, 3.4f, 0, .7f, 0, .95f }), .shake = .3f },
    { .len = 2.8f, RACED_(WORLD_CITY, 22), ME(V_COPPERHEAD, L_MUSCLE), .skip = 100, .v = 44, KEYS({ 0, 0, 9, -11, 0, 0, 8, .95f }, { 2.8f, 0, 4, -7.5f, 0, .5f, 8, 1.05f }), .traffic = 12, .clear = 30 },
    { .len = 2.6f, RACED_(WORLD_CITY, 74), ME(V_HAULMASTER, L_WIDE), .skip = 160, .lead = 14, .v = 36, KEYS({ 0, -3.4f, .8f, 7.0f, 0, 1.2f, 0, .95f }, { 2.6f, 2.4f, .7f, 7.4f, 0, 1.2f, 0, .95f }), .shake = .4f },
    { .len = 2.7f, FILMED_(WORLD_CITY), .on = -1, .at = -1, .act = { { DRIVES, V_VIGILANTE, L_MUSCLE, 119.4f, 44, NORTH, 58, 60, WAY({ 119.4f, -200 }) }, { DRIVES, V_COPPERHEAD, L_WHITE, 120.1f, -72, 0, 40, 40, WAY({ 120.1f, 200 }) } }, KEYS({ 0, 113.2f, .8f, -9, 119.6f, 1.1f, -24, 1.0f }, { 1.1f, 113.0f, .9f, -9, 119.8f, 1.6f, -24, .9f }, { 1.7f, 112.8f, 1.1f, -9, 121, 3.0f, -23, .75f }, { 2.7f, 112.8f, 1.2f, -9, 121.8f, 2.6f, -22, .75f }), .reach = 260, .hear = 0, .shake = .4f },
    { .len = 2.7f, FILMED_(WORLD_CITY), .on = -1, .at = -1, .act = { { DRIVES, V_TENSHI, L_TUNER, 119.4f, 44, NORTH, 58, 60, WAY({ 119.4f, -200 }) }, { DRIVES, V_ARASHI, L_EXOTIC, 120.1f, -72, 0, 40, 40, WAY({ 120.1f, 200 }) } }, KEYS({ 0, 123.4f, .6f, -44, 119.6f, 1.0f, -28, 1.0f }, { 2.7f, 123.0f, 1.2f, -41, 119.6f, 1.2f, -28, .9f }), .reach = 260, .hear = 0, .shake = .4f },
    { .len = 2.6f, RACED_(WORLD_CITY, 30), ME(V_COMET, L_EXOTIC), .skip = 330, .lead = 15, .v = 50, KEYS({ 0, 2.8f, .5f, 5.8f, 0, .6f, 0, 1.0f }, { 2.6f, -1.4f, .5f, 6.4f, 0, .6f, 0, 1.0f }), .shake = .4f, .traffic = 5, .clear = 60 },
    { .len = 2.8f, FILMED_(WORLD_CITY), .on = 0, .rain = .8f, .act = { { DRIVES, V_RAIJIN, L_BLACK, 117.6f, 128, NORTH, 38, 62, WAY({ 117.6f, 20 }, { 118.4f, -100 }, { 118, -220 }) }, { DRIVES, V_N60, L_DEMO, 121.6f, 126, NORTH, 38, 61, WAY({ 121.9f, 60 }, { 120.9f, -10 }, { 121.4f, -100 }, { 121, -220 }) } }, KEYS({ 0, -3.6f, .75f, 6.0f, -1.7f, .7f, 0, .95f }, { 2.8f, .6f, .7f, 6.4f, -1.7f, .7f, 0, .95f }), .hear = 0, .shake = .3f, .flare = .7f },
    /* 59 to 66: the other places, seen anew */
    { .len = 3.6f, RACED_(WORLD_HILLS, ON_HILL(15)), ME(V_ARASHI, L_WIDE), .skip = 300, .v = 28, KEYS({ 0, -8, 9, -13, 0, 0, 7, .95f }, { 3.6f, 5, 4, -9, 0, 0, 7, 1.0f }) },
    { .len = 2.6f, RACED_(WORLD_HILLS, 245), ME(V_KOMET, L_EXOTIC), .corner = 2, .run = 44, .v = 26, .ahead = 40, KEYS({ 0, 6, .7f, 0, 0, .6f, 0, .95f }, { 2.6f, 6, .7f, 0, 0, .6f, 0, .75f }), .shake = .2f },
    { .len = 3.6f, RACED_(WORLD_HIGHWAY, ON_HWAY(10)), ME(V_IMPERATORE, L_WHITE), .skip = 900, .v = 74, KEYS({ 0, 3.0f, .6f, 6.4f, 0, .6f, 0, 1.0f }, { 3.6f, -3.0f, 1.4f, 6.8f, 0, .6f, 0, 1.05f }), .shake = .4f, .traffic = 8, .clear = 60 },
    { .len = 2.6f, RACED_(WORLD_HIGHWAY, ON_HWAY(17)), ME(V_TEMPESTA, L_WIDE), .skip = 1500, .v = 72, KEYS({ 0, 0, 1.4f, -5.8f, 0, .9f, 6, 1.25f }), .shake = .6f, .traffic = 10, .clear = 40 },
    { .len = 3.6f, RACED_(WORLD_AIRPORT, 280), ME(V_IMPERATORE, L_EXOTIC), .skip = 240, .lead = 19, .v = 60, .plane = -110, KEYS({ 0, -1.8f, .7f, 7.0f, 0, 1.7f, 0, 1.0f }, { 3.6f, 1.6f, .7f, 7.4f, 0, 1.9f, 0, 1.0f }), .shake = .3f },
    { .len = 2.6f, RACED_(WORLD_AIRPORT, 270), ME(V_COPPERHEAD, L_TUNER), .skip = 700, .v = 52, KEYS({ 0, 6, 5, -9, 0, 0, 6, 1.0f }, { 2.6f, 1.6f, 1.2f, -6, 0, .7f, 6, 1.1f }), .shake = .4f },
    { .len = 3.6f, RACED_(WORLD_TRACK, 95), ME(V_MASTINO, L_MUSCLE), .skip = 100, .v = 54, KEYS({ 0, -7, 8, -14, 0, 0, 7, .95f }, { 3.6f, 3, 2, -8, 0, .5f, 7, 1.05f }) },
    { .len = 2.6f, RACED_(WORLD_TRACK, 92), ME(V_RAIJIN, L_DEMO), .corner = 1, .run = 50, .v = 36, .ahead = 54, KEYS({ 0, -5, .6f, 0, 0, .5f, 0, .95f }, { 2.6f, -5, .6f, 0, 0, .5f, 0, .75f }), .shake = .3f },
    /* 67 to 75: the drift grounds: garage, container yard, stadium */
    { .len = 4.2f, RACED_(WORLD_DRIFT, 9), ME(V_RONIN, L_TUNER), .corner = 1, .run = 40, .v = 20, KEYS({ 0, 3.4f, 1.3f, -5.4f, 0, .5f, 3, 1.05f }, { 4.2f, -3.0f, 1.5f, -5.6f, 0, .5f, 3, 1.05f }) },
    { .len = 4.2f, RACED_(WORLD_DRIFT, 28), ME(V_TENSHI, L_PURPLE), .corner = 2, .run = 36, .v = 19, KEYS({ 0, 4.4f, .9f, 3.0f, 0, .5f, 0, 1.0f }, { 4.2f, 4.0f, .8f, -2.6f, 0, .5f, 0, 1.0f }) },
    { .len = 4.2f, RACED_(WORLD_DRIFT, 29), ME(V_ARASHI, L_EXOTIC), .corner = 1, .run = 40, .v = 21, KEYS({ 0, 5, 5, -8, 0, 0, 3, 1.0f }, { 4.2f, -4, 3, -7, 0, 0, 3, 1.0f }) },
    { .len = 4.2f, RACED_(WORLD_DRIFT, 49), ME(V_IRONSIDE, L_WIDE), .corner = 2, .run = 36, .v = 18, KEYS({ 0, -4.8f, .9f, 3.4f, 0, .8f, 0, 1.0f }, { 4.2f, -4.2f, 1.0f, -2.6f, 0, .8f, 0, 1.0f }) },
    { .len = 4.2f, RACED_(WORLD_DRIFT, 19), ME(V_KOMET, L_WHITE), .corner = 1, .run = 40, .v = 20, KEYS({ 0, 4.6f, .7f, 2.4f, 0, .5f, 0, 1.0f }, { 4.2f, 4.0f, 1.2f, -4.0f, 0, .5f, 0, 1.0f }) },
    { .len = 4.2f, RACED_(WORLD_DRIFT, 39), ME(V_VIGILANTE, L_MUSCLE), .corner = 1, .run = 40, .v = 21, KEYS({ 0, -6, 6, -9, 0, 0, 3, 1.0f }, { 4.2f, 5, 4, -8, 0, 0, 3, 1.05f }) },
    { .len = 4.2f, RACED_(WORLD_DRIFT, 39), ME(V_TEMPESTA, L_TUNER), .corner = 3, .run = 36, .v = 20, KEYS({ 0, 4.6f, .7f, 2.6f, 0, .5f, 0, 1.0f }, { 4.2f, 4.0f, .9f, -3.4f, 0, .5f, 0, 1.0f }) },
    { .len = 4.2f, RACED_(WORLD_DRIFT, 68), ME(V_COPPERHEAD, L_DEMO), .corner = 2, .run = 36, .v = 20, KEYS({ 0, -4.4f, 1.0f, -4.2f, 0, .5f, 2, 1.05f }, { 4.2f, 3.0f, 1.6f, -5.6f, 0, .5f, 2, 1.05f }) },
    { .len = 6.0f, RACED_(WORLD_DRIFT, 39), ME(V_RONIN, L_PURPLE), .corner = 1, .run = 50, .v = 22, .hud = true, .pad = true },
    /* 76 to 84: nine engines, each alone on the road and flat out through the gears */
    #define ALONE(w, e, veh, look, sk, v_, ...) { .len = 3.6f, RACED_(w, e), ME(veh, look), .skip = sk, .lead = 90, .v = v_, KEYS(__VA_ARGS__), .shake = .3f }
    ALONE(WORLD_HILLS, ON_HILL(0), V_WASP, L_DEMO, 60, 9, { 0, -2.6f, .7f, 3.6f, 0, .5f, 0, .95f }, { 3.6f, -3.4f, .5f, .6f, 0, .5f, 0, .95f }),
    ALONE(WORLD_CITY, 21, V_TENSHI, L_TUNER, 60, 11, { 0, 2.8f, .6f, -4.4f, 0, .6f, 2, .95f }, { 3.6f, 3.4f, .5f, -1.0f, 0, .6f, 1, .95f }),
    ALONE(WORLD_CITY, 31, V_ARASHI, L_WIDE, 60, 12, { 0, -2.4f, .6f, 4.8f, 0, .6f, 0, .95f }, { 3.6f, 1.6f, .5f, 5.2f, 0, .6f, 0, .95f }),
    ALONE(WORLD_TRACK, 84, V_RONIN, L_PURPLE, 60, 12, { 0, 3.4f, .6f, 2.4f, 0, .5f, 0, .95f }, { 3.6f, 3.2f, .6f, -2.6f, 0, .5f, 0, .95f }),
    ALONE(WORLD_CITY, 23, V_RAIJIN, L_BLACK, 60, 13, { 0, 0, .7f, -5.4f, 0, .7f, 4, 1.05f }, { 3.6f, 2.2f, .5f, -4.6f, 0, .6f, 3, 1.05f }),
    ALONE(WORLD_HIGHWAY, ON_HWAY(20), V_HAULMASTER, L_MUSCLE, 300, 11, { 0, -3.4f, .8f, 6.0f, 0, 1.1f, 0, .95f }, { 3.6f, -4.2f, .8f, 2.0f, 0, 1.0f, 0, .95f }),
    ALONE(WORLD_CITY, 26, V_VIGILANTE, L_WHITE, 60, 13, { 0, 2.2f, .5f, 5.0f, 0, .6f, 0, .95f }, { 3.6f, -2.0f, .5f, 5.2f, 0, .6f, 0, .95f }),
    ALONE(WORLD_HIGHWAY, ON_HWAY(15), V_TEMPESTA, L_EXOTIC, 500, 16, { 0, 3.6f, .6f, 1.4f, 0, .5f, 0, .95f }, { 3.6f, 2.0f, .5f, 5.4f, 0, .5f, 0, .95f }),
    ALONE(WORLD_AIRPORT, 280, V_IMPERATORE, L_WHITE, 240, 18, { 0, -2.0f, .5f, 5.6f, 0, .5f, 0, .95f }, { 3.6f, 2.0f, .6f, 5.2f, 0, .5f, 0, .95f }),
    /* 85: three wake up in the dark */
    { .len = 6.0f, FILMED_(WORLD_HALL), .act = { { STANDS, V_VIGILANTE, L_MUSCLE, -3.4f, -5, 0, .dark = true, .cue = { { LIGHTS, .5f, 9 }, { REV, .8f, 1.15f, 5200 }, { REV, 3.6f, 9, 5800 } } }, { STANDS, V_IMPERATORE, L_EXOTIC, 0, -4, 0, .dark = true, .cue = { { LIGHTS, 1.45f, 9 }, { REV, 1.7f, 2.1f, 7600 }, { REV, 3.6f, 9, 8200 } } }, { STANDS, V_RONIN, L_TUNER, 3.4f, -5, 0, .dark = true, .cue = { { LIGHTS, 2.35f, 9 }, { REV, 2.6f, 3.0f, 7200 }, { REV, 3.6f, 9, 8000 } } } }, KEYS({ 0, 0, .8f, 5.6f, 0, .7f, -4, .95f }, { 6, 0, .55f, 2.6f, 0, .7f, -4, .95f }), .dim = .35f, .flare = 1.6f, .hear = 1 },
    /* 86 to 88: the finale begins: a first car, just as it is sold, in the rain */
    #define FIRST_ V_TENSHI, L_STOCK, -1.5f, 70, NORTH
    { .len = 6.4f, FILMED_(WORLD_CITY), .on = 0, .at = 0, .rain = .8f, .act = { { STANDS, FIRST_, .dark = true, .cue = { { LIGHTS, 4.8f, 9 }, { REV, 5.0f, 5.5f, 4300 } } } }, KEYS({ 0, -7.2f, 1.9f, 5.6f, 0, .9f, 0, .75f }, { 6.4f, -3.6f, .6f, 4.4f, 0, .6f, 0, .75f }), .hear = 0, .flare = .35f },
    { .len = 3.2f, FILMED_(WORLD_CITY), .on = 0, .at = 0, .rain = .8f, .act = { { STANDS, FIRST_, .cue = { { REV, .2f, .8f, 5200 }, { REV, 1.2f, 9, 6900 } } } }, KEYS({ 0, -2.7f, .35f, -4.4f, 0, .5f, -1, .7f }, { 3.2f, -2.2f, .35f, -3.6f, 0, .5f, -1, .7f }), .hear = 0, .flare = .3f },
    { .len = 3.2f, FILMED_(WORLD_CITY), .on = -1, .at = 0, .rain = .8f, .reach = 260, .act = { { DRIVES, V_TENSHI, L_STOCK, -1.5f, 70, NORTH, 1, 60, WAY({ -1.0f, 20 }, { 1.0f, -200 }), .cue = { { BURNOUT, 0, 1.0f } } } }, KEYS({ 0, 2.4f, .5f, 77, 0, .6f, 0, .85f }, { 3.2f, 2.0f, .7f, 75, 0, .6f, 0, .6f }), .hear = 0, .flare = .35f, .shake = .2f },
    /* 89 to 96: the same car and the same camera in every place there is */
    #define TOUR_(w, e, sk, v_) { .len = 2.6f, RACED_(w, e), ME(V_TENSHI, L_HERO), .skip = sk, .lead = 13, .v = v_, KEYS({ 0, 2.3f, .62f, 5.0f, 0, .6f, 0, .92f }, { 2.6f, 1.5f, .55f, 4.7f, 0, .6f, 0, .92f }), .shake = .3f, .traffic = 0, .clear = 60 }
    TOUR_(WORLD_CITY, 21, 60, 44), TOUR_(WORLD_HILLS, ON_HILL(18), 300, 30), TOUR_(WORLD_HIGHWAY, ON_HWAY(10), 500, 62), TOUR_(WORLD_AIRPORT, 280, 260, 58), TOUR_(WORLD_TRACK, 95, 100, 46), TOUR_(WORLD_DRIFT, 29, 40, 18), TOUR_(WORLD_RALLY, 313, 200, 26), TOUR_(WORLD_DRIFT, 9, 40, 16),
    /* 97 to 101: the last race, over the bridge */
    #define GOLD_ V_TENSHI, L_HERO
    #define FOE_  V_IMPERATORE, L_RIVAL
    { .len = 3.2f, FILMED_(WORLD_CITY), .on = -1, .at = -1, .reach = 370, .act = { { DRIVES, GOLD_, -196, 347.6f, EAST, 50, 58, WAY({ 200, 347.6f }) }, { DRIVES, FOE_, -197, 352.2f, EAST, 50.4f, 58, WAY({ 200, 352.2f }) } }, KEYS({ 0, -196, 27, 432, -150, 12, 330, 1.05f }, { 1.6f, -120, 20, 420, -110, 9, 330, 1.05f }, { 3.2f, -42, 12, 402, -72, 7, 330, 1.05f }), BAY, 10, .hear = 0 },
    { .len = 2.4f, FILMED_(WORLD_CITY), .on = 0, .act = { { DRIVES, GOLD_, -92, 348.2f, EAST, 62, 72, WAY({ 200, 348.2f }) }, { DRIVES, FOE_, -91.8f, 351.6f, EAST, 62.4f, 72, WAY({ 200, 351.6f }) } }, KEYS({ 0, 3.4f, .5f, 4.8f, -1.2f, .65f, 0, .95f }, { 2.4f, -1.4f, .45f, 5.4f, -1.6f, .65f, 0, .95f }), .hear = 0, .shake = .4f, .flare = .7f },
    { .len = 2.4f, FILMED_(WORLD_CITY), .on = 0, .reach = 300, .act = { { DRIVES, GOLD_, -70, 348, EAST, 64, 92, WAY({ 200, 348 }), .cue = { { NITRO, .8f, 9 } } }, { DRIVES, FOE_, -68, 352, EAST, 64, 84, WAY({ 200, 352 }), .cue = { { NITRO, .3f, 9 } } } }, KEYS({ 0, -2.0f, .9f, -4.8f, -1.9f, .8f, 6, 1.0f }, { .8f, -2.0f, .8f, -4.8f, -1.9f, .8f, 6, 1.05f }, { 2.4f, -1.6f, .7f, -5.8f, -1.6f, .8f, 6, 1.35f }), .hear = 0, .shake = .6f },
    { .len = 2.4f, FILMED_(WORLD_CITY), .on = -1, .at = -1, .act = { { DRIVES, GOLD_, -28, 347.9f, EAST, 74, 92, WAY({ 200, 347.9f }), .cue = { { NITRO, 0, 9 } } }, { DRIVES, FOE_, -31, 352.1f, EAST, 74, 92, WAY({ 200, 352.1f }), .cue = { { NITRO, 0, 9 } } } }, KEYS({ 0, 82, .42f, 350, 40, 1.2f, 350, .70f }, { 2.4f, 82, .42f, 350, 40, 1.2f, 350, .92f }), .hear = 0, .shake = .3f, .flare = 2.2f, .finish = true },
    { .len = 2.4f, FILMED_(WORLD_CITY), .on = -1, .at = -1, .rain = .8f, .reach = 370, .traffic = 12, .clear = 10, KEYS({ 0, 196, 62, 196, 110, 30, 20, .95f }, { 2.4f, 170, 48, 150, 110, 28, 10, .95f }), .sight = DOWNTOWN, .nsight = 11, .hear = -1 },
    { 0 }, { 0 }
};
/* the shops have more on their shelves since these looks were made */
static void trailer_looks(void)
{
    #define MORE(k, ...) { static const struct { uint8_t style, hood, wing, head, tail, rim, exhaust, carbon, decal; } m = { __VA_ARGS__ }; look_t *l = &LOOK[k]; l->style = m.style; l->hood = m.hood; if (m.wing) l->wing = m.wing; l->head = m.head; l->tail = m.tail; l->rim = m.rim; l->exhaust = m.exhaust; l->carbon = m.carbon; if (m.decal) l->decal = m.decal; if (m.hood) l->scoop = 0; }
    MORE(L_PURPLE, 1, 1, 6, 2, 3, 3, 2, 0, 9) MORE(L_SEDAN, 2, 0, 4, 0, 1, 1, 1, 0, 18) MORE(L_MUSCLE, 0, 6, 3, 0, 2, 2, 5, 0, 4) MORE(L_WIDE, 3, 5, 7, 4, 4, 7, 4, CARBON_HOOD, 7) MORE(L_EXOTIC, 4, 0, 6, 0, 3, 8, 4, 0, 19)
    MORE(L_TUNER, 2, 2, 5, 3, 3, 5, 3, CARBON_HOOD | CARBON_WING, 16) MORE(L_BLACK, 3, 4, 7, 4, 4, 6, 4, 0, 10) MORE(L_WHITE, 1, 1, 7, 3, 3, 8, 2, CARBON_HOOD, 13) MORE(L_DEMO, 4, 5, 9, 1, 1, 4, 1, 0, 11)
    ride_t q = { 0 }, *r = &q; HERO; look_of(&LOOK[L_HERO], r); ride_t foe = { .paint = 6, .finish = 2, .kit = 2, .style = 4, .wide = 2, .wing = 6, .hood = 3, .rim = 8, .rims = 3, .neon = 6, .tint = 2, .tail = 4, .head_col = 4, .decal = 10, .decal_col = 7 }; look_of(&LOOK[L_RIVAL], &foe);
}
