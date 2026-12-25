/* The takes of the trailer: make DEFS="-DTRAILER" plays them one after the other instead of the opening film, and
   tools/trailer/rec.js records them. Written like the shots in src/cine.c. RACED ones are real races with the computer at
   every wheel; their keys are metres to the left, up and ahead of a racer, or with .ahead from a place by the road. */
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
    { .len = 12.0f, RACED_(WORLD_CITY, 28), ME(V_RONIN, L_PURPLE), .corner = 1, .run = 60, .v = 26, .hud = true },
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
    { 0 }, { 0 }
};
