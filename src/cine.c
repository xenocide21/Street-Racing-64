#include <libdragon.h>
#include <math.h>
#include <string.h>
#include "cine.h"
#include "hang.h"
#include "city.h"
#include "game.h"
#include "hud.h"
#include "race.h"
#include "sound.h"
#include "traffic.h"

/* ================================================================ how a shot is written down */
#define BEAT .46875f                            /* 128 a minute: tools/gen_music.py counts in the same bars */
#define BAR(n) (8 + (n) * 4 * BEAT)
#define ACTORS 5
#ifndef REACH
#define REACH 185
#define REACH_WET 60
#define REACH_SMALL 60
#endif
#ifndef BARS
#define BARS 28
#endif
#define PI 3.14159265f
#define EAST (PI / 2)
#define WEST (-PI / 2)
#define NORTH PI

/* what a vehicle does: stands, rolls along at its speed, or is driven, with the game's physics, along a line of points */
typedef enum { NOBODY, STANDS, ROLLS, DRIVES } does_t;
/* and what happens to it on the way, from second a to second b of the shot */
typedef enum { NOTHING, NITRO, SLIDE, BRAKE, STEER, GAS, REV, BURNOUT, LIGHTS, SHOVE, WAIT, GRIND } cue_kind_t;       /* v: the stick for SLIDE and STEER, the revs for REV, the blow for SHOVE */
typedef struct { cue_kind_t what; float a, b, v; } cue_t;
typedef struct { does_t does; uint8_t veh, look; float x, z, h, v, top; const float (*way)[2]; int nway; cue_t cue[4]; bool dark; } actor_t;

/* The camera and what it looks at go through these points on a spline. Heights are above the ground there. When it goes along
 * with a vehicle they are metres to its left, up, and ahead of it. */
typedef struct { float t, x, y, z, tx, ty, tz, fov, roll; } camkey_t;
enum { FILMED, RACED, GAUGE, REVOLVES, NIGHT };        /* RACED: a real race with the computer in the player's seat; GAUGE: the needle fills the screen; REVOLVES: the vehicle being built; NIGHT: only the lights that come nearer */
typedef struct {
    float from; uint8_t kind, world; int8_t on, at;      /* the vehicle the camera goes along with, and the one it looks at; -1 for neither */
    actor_t act[ACTORS]; camkey_t key[5]; int nkey;
    const float (*sight)[2]; int nsight;
    float rain, dim, flicker, shake, flare;
    float reach;                                /* how far the city is drawn, if not REACH */
    int traffic; float clear;
    int event, skip; bool hud;                  /* of a race */
    bool flash, close;                          /* begins with a flash; ends in the dark */
    bool level;                                 /* nobody leaves the ground */
    bool finish;                                /* the gate stands across the bridge */
    int hear;                                   /* whose engine is the loudest */
#ifdef TRAILER                                  /* tools/trailer/takes.h */
    float len, v;                               /* seconds; how fast the field of a race is going */
    int corner; float run;                      /* begins this many metres before that corner, counted from 1, and not at skip */
    float lead;                                 /* the first racer is this far before the others */
    float plane;                                /* at the airport: how far along the runway its airliner is from the first racer */
    bool pad;                                   /* steered with the D-pad */
    float ahead;                                /* the camera stands by the road, this far down the route: its keys are metres left, up and on from there */
#endif
} shot_t;

enum { L_STOCK, L_PURPLE, L_SEDAN, L_MUSCLE, L_WIDE, L_EXOTIC, L_TUNER, L_BLACK, L_WHITE, L_DEMO, NUM_LOOKS };
#ifdef TRAILER
#define NUM_LOOKS 12
enum { L_HERO = 10, L_RIVAL };
static look_t LOOK[NUM_LOOKS] = {
#else
static const look_t LOOK[NUM_LOOKS] = {
#endif
    #define C(r, g, b) { r, g, b, 255 }
    [L_STOCK]  = { .paint = C(150, 154, 164), .paint2 = C(150, 154, 164), .decal_col = C(255, 255, 255), .rims = C(150, 150, 160), .tint = { 104, 128, 150, 200 } },
    [L_PURPLE] = { .paint = C(70, 34, 150), .paint2 = C(210, 60, 190), .decal_col = C(230, 230, 245), .rims = C(255, 255, 255), .tint = { 27, 22, 44, 150 }, .neon = C(170, 40, 255), .decal = 2, .kit = 1, .wing = 2, .wide = 1 },
    [L_SEDAN]  = { .paint = C(28, 60, 130), .paint2 = C(70, 130, 220), .decal_col = C(255, 255, 255), .rims = C(210, 215, 230), .tint = { 22, 22, 31, 150 }, .kit = 1, .wing = 1, .wide = 1 },
    [L_MUSCLE] = { .paint = C(190, 18, 24), .paint2 = C(190, 18, 24), .decal_col = C(245, 245, 245), .rims = C(230, 230, 235), .tint = { 20, 20, 26, 150 }, .decal = 1, .scoop = 1, .wide = 2 },
    [L_WIDE]   = { .paint = C(238, 116, 18), .paint2 = C(255, 190, 60), .decal_col = C(20, 20, 26), .rims = C(70, 70, 80), .tint = { 17, 17, 25, 150 }, .neon = C(255, 110, 20), .decal = 3, .kit = 2, .wing = 2, .scoop = 1, .wide = 2 },
    [L_EXOTIC] = { .paint = C(225, 186, 22), .paint2 = C(255, 220, 80), .decal_col = C(20, 20, 26), .rims = C(60, 60, 70), .tint = { 15, 15, 22, 150 }, .wing = 1, .wide = 1 },
    [L_TUNER]  = { .paint = C(20, 170, 205), .paint2 = C(120, 70, 230), .decal_col = C(250, 250, 255), .rims = C(255, 255, 255), .tint = { 25, 30, 51, 150 }, .neon = C(30, 190, 255), .decal = 3, .kit = 2, .wing = 2, .scoop = 1, .wide = 2 },
    [L_BLACK]  = { .paint = C(26, 27, 36), .paint2 = C(70, 40, 100), .decal_col = C(220, 24, 40), .rims = C(255, 70, 60), .tint = { 15, 15, 21, 150 }, .neon = C(255, 30, 50), .decal = 2, .kit = 2, .wing = 2, .wide = 2 },
    [L_WHITE]  = { .paint = C(225, 228, 238), .paint2 = C(170, 200, 255), .decal_col = C(225, 30, 60), .rims = C(255, 196, 84), .tint = { 17, 17, 25, 150 }, .neon = C(60, 120, 255), .decal = 1, .kit = 1, .wing = 2, .wide = 1 },
    [L_DEMO]   = { .paint = C(110, 215, 40), .paint2 = C(40, 200, 160), .decal_col = C(24, 24, 34), .rims = C(80, 80, 90), .tint = { 20, 20, 28, 150 }, .neon = C(60, 255, 90), .decal = 2, .kit = 1, .wing = 1, .wide = 1 },
};

/* ================================================================ the film: After Midnight */
static const float DOWNTOWN[][2] = { { 120, 90 }, { 120, 20 }, { 60, 20 }, { 190, 20 }, { 120, -40 }, { 120, -90 }, { 120, -170 }, { 60, -110 }, { 180, -110 }, { 255, -60 }, { 0, -60 } };
static const float BAY[][2] = { { -230, 350 }, { -140, 350 }, { -60, 350 }, { 0, 350 }, { 60, 350 }, { 120, 350 }, { 200, 350 }, { 0, 300 }, { -140, 300 }, { 120, 300 } };
#define WAY(...) .way = (const float[][2]){ __VA_ARGS__ }, .nway = sizeof((const float[][2]){ __VA_ARGS__ }) / 8
#define KEYS(...) .key = { __VA_ARGS__ }, .nkey = sizeof((camkey_t[]){ __VA_ARGS__ }) / sizeof(camkey_t)
/* the five in the garage */
#define TUNER_  { STANDS, V_TENSHI, L_PURPLE, -9.2f, -9.3f, 0 }
#define SEDAN_  { STANDS, V_N60, L_SEDAN, -4.6f, -9.3f, 0 }
#define MUSCLE_ { STANDS, V_VIGILANTE, L_MUSCLE, 0, -9.3f, 0 }
#define WIDE_   { STANDS, V_RAIJIN, L_WIDE, 4.6f, -9.3f, 0 }
#define EXOTIC_ { STANDS, V_IMPERATORE, L_EXOTIC, 9.2f, -9.3f, 0, .dark = true }
/* and the four on the line */
#define LINE_ { STANDS, V_VIGILANTE, L_MUSCLE, 104, 146.8f, EAST }, { STANDS, V_RAIJIN, L_WIDE, 104, 143.2f, EAST }, { STANDS, V_TENSHI, L_PURPLE, 104, 150.4f, EAST }, { STANDS, V_N60, L_SEDAN, 104, 139.6f, EAST }

static const shot_t FILM[] = {
    /* ---- 1. the city sleeps */
    { 0, FILMED, WORLD_CITY, -1, -1, .reach = 370, .act = { { DRIVES, V_RAIJIN, L_WIDE, 116.9f, -205, 0, 50, 56, WAY({ 116.9f, -60 }, { 116.9f, 40 }), .cue = { { WAIT, 0, 5.23f } } }, { DRIVES, V_VIGILANTE, L_BLACK, 122.9f, -216, 0, 51, 57, WAY({ 122.9f, -60 }, { 122.9f, 40 }), .cue = { { WAIT, 0, 5.10f } } } },
      KEYS({ 1.0f, 20, 92, 165, 125, 26, -40, 1.05f }, { 3.4f, 66, 70, 104, 124, 18, -80, 1.05f }, { 5.2f, 117, 30, 34, 120, 8, -120, 1.05f }, { 6.5f, 120, 5, -34, 120, 3, -140, 1.0f }, { 7.7f, 119.9f, .95f, -62, 119.9f, 1.5f, -130, .95f }),
      DOWNTOWN, 11, .rain = 1, .flare = 3.2f, .traffic = 6, .clear = 30, .hear = 1 },
    /* ---- 2. the gathering */
    { BAR(0), FILMED, WORLD_HALL, -1, -1, .act = { TUNER_, SEDAN_, MUSCLE_, WIDE_, EXOTIC_ }, KEYS({ 0, -17, 1.0f, 1.5f, -9, .7f, -9 }, { 2.4f, -5, 1.25f, -.5f, -1, .6f, -9 }), .dim = .30f, .flicker = 1, .hear = -1 },
    { BAR(1.25), FILMED, WORLD_HALL, 0, 0, .act = { TUNER_, SEDAN_, MUSCLE_, WIDE_, EXOTIC_ }, KEYS({ 0, 2.6f, .38f, 3.9f, .1f, .5f, .6f, .8f }, { 1.9f, .9f, .50f, 4.7f, .1f, .55f, .6f, .8f }), .dim = .22f, .flicker = .5f, .hear = -1 },
    { BAR(2.25), FILMED, WORLD_HALL, 1, 1, .act = { TUNER_, SEDAN_, MUSCLE_, WIDE_, EXOTIC_ }, KEYS({ 0, 2.45f, .5f, 2.9f, .75f, .36f, 1.35f, .75f }, { 1.9f, 2.3f, .36f, 2.2f, .75f, .36f, 1.0f, .75f }), .dim = .15f, .flicker = .4f, .hear = -1 },
    { BAR(3.25), FILMED, WORLD_HALL, 2, 2, .act = { MUSCLE_, SEDAN_, { STANDS, V_VIGILANTE, L_MUSCLE, 0, -9.3f, 0, .cue = { { REV, .25f, .62f, 6200 }, { REV, .85f, 1.2f, 6500 } } }, WIDE_, EXOTIC_ }, KEYS({ 0, 1.5f, 1.55f, 3.9f, .1f, .8f, .7f, .8f }, { 1.45f, -.7f, 1.30f, 4.1f, .1f, .8f, .7f, .8f }), .dim = .12f, .flicker = .3f, .hear = 2 },
    { BAR(4), FILMED, WORLD_HALL, 3, 3, .act = { TUNER_, SEDAN_, MUSCLE_, { STANDS, V_RAIJIN, L_WIDE, 4.6f, -9.3f, 0, .cue = { { REV, .2f, .5f, 5200 }, { REV, .8f, 1.3f, 7400 }, { BRAKE, .75f, 1.5f } } }, EXOTIC_ }, KEYS({ 0, -1.5f, .75f, -3.3f, .2f, .62f, -1.4f, .95f }, { 1.45f, -.6f, .6f, -3.6f, .35f, .5f, -1.6f, .95f }), .dim = .12f, .flicker = .3f, .hear = 3 },
    { BAR(4.75), FILMED, WORLD_HALL, 4, 4, .act = { TUNER_, SEDAN_, MUSCLE_, WIDE_, { STANDS, V_IMPERATORE, L_EXOTIC, 9.2f, -9.3f, 0, .dark = true, .cue = { { LIGHTS, .47f, 9 }, { REV, .5f, .95f, 7600 } } } }, KEYS({ 0, -1.7f, .55f, 5.2f, 0, .5f, .8f, .8f }, { 1.2f, -1.0f, .5f, 4.6f, 0, .5f, .8f, .8f }), .dim = .62f, .flare = 1.1f, .hear = 4 },
    { BAR(5.35), FILMED, WORLD_HALL, -1, 2, .act = { { ROLLS, V_TENSHI, L_PURPLE, 8, 1.2f, EAST, 6, 9 }, { ROLLS, V_N60, L_SEDAN, 1, -1.2f, EAST, 6, 9 }, { ROLLS, V_VIGILANTE, L_MUSCLE, -6, 1.1f, EAST, 6, 9 }, { ROLLS, V_RAIJIN, L_WIDE, -13, -1.2f, EAST, 6, 9 }, { STANDS, V_IMPERATORE, L_EXOTIC, 9.2f, -9.3f, 0 } }, KEYS({ 0, -21, .8f, -.2f, 0, .8f, 0 }, { 1.3f, -15, 1.2f, .2f, 0, .8f, 0 }), .dim = .14f, .flicker = .3f, .hear = 3, .close = true },
    /* ---- 3. the starting line */
    { BAR(6), FILMED, WORLD_CITY, -1, -1, .reach = 130, .act = { LINE_ }, KEYS({ 0, 109.2f, .44f, 152.6f, 104, .62f, 147, .95f }, { 2.0f, 108.5f, .36f, 146.4f, 103.6f, .66f, 144.5f, .95f }, { 3.75f, 108.8f, .42f, 139.6f, 104, .62f, 143, .95f }), .rain = .35f, .hear = 0, .flare = .5f, .traffic = 0 },
    { BAR(8), GAUGE, WORLD_CITY, 0, 0, .reach = 60, .act = { { STANDS, V_VIGILANTE, L_MUSCLE, 104, 146.8f, EAST, .cue = { { REV, 0, .9f, 5600 } } } }, KEYS({ 0, 1.5f, .5f, 2, 0, .5f, 0 }), .dim = .8f, .hear = 0 },
    { BAR(8.5), FILMED, WORLD_CITY, 0, 0, .reach = 130, .act = { { STANDS, V_VIGILANTE, L_MUSCLE, 104, 146.8f, EAST, .cue = { { BURNOUT, 0, 9 }, { REV, 0, 9, 6100 } } }, { STANDS, V_RAIJIN, L_WIDE, 104, 143.2f, EAST }, { STANDS, V_TENSHI, L_PURPLE, 104, 150.4f, EAST } }, KEYS({ 0, 2.3f, .36f, -3.0f, .55f, .36f, -1.0f, .85f }, { .95f, 2.0f, .30f, -2.4f, .55f, .36f, -1.0f, .85f }), .rain = .3f, .hear = 0, .shake = .3f },
    { BAR(9), GAUGE, WORLD_CITY, 1, 1, .reach = 60, .act = { { STANDS, V_RAIJIN, L_WIDE, 104, 143.2f, EAST, .cue = { { REV, 0, .9f, 7600 } } } }, KEYS({ 0, 1.5f, .5f, 2, 0, .5f, 0 }), .dim = .8f, .hear = 0, .event = 1 },
    { BAR(9.25), FILMED, WORLD_CITY, 1, 1, .reach = 130, .act = { { STANDS, V_VIGILANTE, L_MUSCLE, 104, 146.8f, EAST }, { STANDS, V_RAIJIN, L_WIDE, 104, 143.2f, EAST, .cue = { { BRAKE, .16f, 9 }, { REV, 0, 9, 5000 } } }, { STANDS, V_TENSHI, L_PURPLE, 104, 150.4f, EAST }, { STANDS, V_N60, L_SEDAN, 104, 139.6f, EAST, .cue = { { BRAKE, .28f, 9 } } } }, KEYS({ 0, .9f, .55f, -4.6f, 0, .6f, -1.8f, .8f }, { .5f, .6f, .5f, -4.3f, 0, .6f, -1.8f, .8f }), .rain = .3f, .hear = 1 },
    { BAR(9.5), FILMED, WORLD_CITY, -1, -1, .reach = 130, .act = { LINE_ }, KEYS({ 0, 117, 2.6f, 142, 128.1f, 4.4f, 136.9f, .62f }, { 1, 118.2f, 2.8f, 141.6f, 128.1f, 4.4f, 136.9f, .56f }), .rain = .4f, .hear = 0 },
    { BAR(10), FILMED, WORLD_CITY, -1, -1, .reach = 130, .act = { { STANDS, V_VIGILANTE, L_MUSCLE, 104, 146.8f, EAST, .cue = { { REV, 0, 9, 6200 } } }, { STANDS, V_RAIJIN, L_WIDE, 104, 143.2f, EAST, .cue = { { REV, 0, 9, 7700 } } }, { STANDS, V_TENSHI, L_PURPLE, 104, 150.4f, EAST }, { STANDS, V_N60, L_SEDAN, 104, 139.6f, EAST } }, KEYS({ 0, 97.5f, 1.1f, 145.1f, 128, 3.4f, 146, .85f }, { .95f, 98.6f, 1.0f, 145.1f, 128, 3.2f, 146, .80f }), .rain = .4f, .hear = 1, .shake = .15f },
    { BAR(10.375), FILMED, WORLD_CITY, -1, -1, .reach = 130, .act = { LINE_ }, KEYS({ 0, 122.6f, 3.6f, 139.6f, 128.1f, 4.4f, 136.9f, .60f }, { .5f, 122.9f, 3.7f, 139.5f, 128.1f, 4.4f, 136.9f, .56f }), .rain = .4f, .hear = 0, .shake = .2f },
    { BAR(10.625), FILMED, WORLD_CITY, -1, -1, .act = { { DRIVES, V_VIGILANTE, L_MUSCLE, 104, 146.8f, EAST, 4, 90, WAY({ 250, 146.8f }), .cue = { { BURNOUT, 0, 1.1f }, { NITRO, .5f, 3 } } }, { DRIVES, V_RAIJIN, L_WIDE, 104, 143.2f, EAST, 5, 90, WAY({ 250, 143.2f }), .cue = { { BURNOUT, 0, 1.0f }, { NITRO, .3f, 3 } } }, { DRIVES, V_TENSHI, L_PURPLE, 104, 150.4f, EAST, 4, 90, WAY({ 250, 149.9f }), .cue = { { BURNOUT, 0, 1.0f }, { NITRO, .3f, 3 } } }, { DRIVES, V_N60, L_SEDAN, 104, 139.6f, EAST, 4, 90, WAY({ 250, 140.1f }), .cue = { { BURNOUT, 0, 1.0f }, { NITRO, .4f, 3 } } } },
      KEYS({ 0, 119.5f, .45f, 145.0f, 102, 1.3f, 145.2f, .80f }, { 1.6f, 119.7f, .55f, 145.0f, 102, 1.4f, 145.2f, .92f }), .rain = .3f, .hear = 1, .shake = .5f, .flare = .8f },
    /* ---- 4. own the streets */
    { BAR(11.5), RACED, WORLD_CITY, 0, 0, .reach = 150, .act = { { DRIVES, V_TENSHI, L_PURPLE } }, .event = 11, .skip = 330, .hud = true, .traffic = 5, .clear = 26, .flash = true },
    { BAR(12.75), FILMED, WORLD_CITY, 0, -1, .act = { { DRIVES, V_RAIJIN, L_WIDE, 117.6f, 128, NORTH, 38, 62, WAY({ 117.6f, 20 }, { 118.4f, -100 }, { 118, -220 }) }, { DRIVES, V_N60, L_SEDAN, 121.6f, 126, NORTH, 38, 61, WAY({ 121.9f, 60 }, { 120.9f, -10 }, { 121.4f, -100 }, { 121, -220 }) } }, KEYS({ 0, -3.6f, .75f, 6.0f, -1.7f, .7f, 0, 1.0f }, { 1.0f, -.6f, .55f, 6.6f, -1.7f, .7f, 0, 1.0f }, { 1.9f, 1.4f, .9f, 5.6f, -1.8f, .7f, 0, 1.0f }), .hear = 0, .shake = .35f },
    { BAR(13.75), FILMED, WORLD_CITY, -1, 0, .act = { { DRIVES, V_VIGILANTE, L_MUSCLE, 253, 208, 0, 21, 24, WAY({ 253, 246 }, { 272, 253 }, { 340, 253 }), .cue = { { SLIDE, .95f, 1.7f, 1 }, { STEER, 1.7f, 2.1f, .55f } } } }, KEYS({ 0, 262.4f, .6f, 246, 0, .6f, 0, 1.0f }, { 2.4f, 266.5f, .7f, 242.8f, 0, .6f, 0, .92f }), .hear = 0, .shake = .15f, .rain = .3f },
    { BAR(15), FILMED, WORLD_CITY, 0, -1, .act = { { DRIVES, V_TENSHI, L_TUNER, -112, 23.4f, EAST, 47, 90, WAY({ -30, 23.4f }, { 20, 20.5f }, { 200, 19.5f }), .cue = { { NITRO, .25f, 3 } } }, { DRIVES, V_VIGILANTE, L_BLACK, -98, 18, EAST, 46, 50, WAY({ 240, 18 }) }, { DRIVES, V_KOMET, L_WHITE, -86, 26.4f, EAST, 46, 50, WAY({ 240, 26.4f }) } }, KEYS({ 0, .3f, 1.7f, -5.6f, 0, .9f, 6, 1.05f }, { .5f, .3f, 1.5f, -6.4f, 0, .9f, 6, 1.25f }, { 2.4f, -1.6f, 1.2f, -6.0f, .4f, .9f, 6, 1.25f }), .hear = 0, .shake = .3f },
    { BAR(16.25), RACED, WORLD_TRACK, 0, 0, .act = { { DRIVES, V_ARASHI, L_WHITE } }, .event = 87, .skip = 1330, .key = { { 0 } } },
    { BAR(17.5), FILMED, WORLD_CITY, 1, -1, .act = { { DRIVES, V_KOMET, L_WHITE, 3, 300, NORTH, 52, 58, WAY({ 3, 180 }, { -1.5f, 90 }, { 2, 0 }, { 2, -200 }) }, { DRIVES, V_TENSHI, L_TUNER, 3, 306.2f, NORTH, 52, 58, WAY({ 3, 180 }, { -1.5f, 90 }, { 2, 0 }, { 2, -200 }) } }, KEYS({ 0, 0, .52f, 2.5f, 0, .75f, 12, 1.15f }), .hear = 1, .shake = .4f },
    { BAR(18.25), FILMED, WORLD_CITY, 0, 0, .act = { { DRIVES, V_VIGILANTE, L_BLACK, -409.4f, 100, NORTH, 42, 52, WAY({ -415.5f, 84 }, { -416, -60 }), .cue = { { GRIND, .3f, 1.25f } } }, { DRIVES, V_RAIJIN, L_WIDE, -406.2f, 104, NORTH, 43, 53, WAY({ -407.5f, 78 }, { -409.5f, -60 }) } }, KEYS({ 0, -2.6f, .8f, 5.6f, .5f, .6f, -.4f, 1.0f }, { 1.5f, -.4f, .7f, 5.0f, .6f, .6f, -.8f, 1.0f }), .hear = 0, .shake = .5f, .rain = .3f },
    { BAR(19), FILMED, WORLD_CITY, 1, -1, .act = { { DRIVES, V_N60, L_SEDAN, 1.5f, -40, NORTH, 40, 46, WAY({ 1.5f, -220 }), .cue = { { SHOVE, .42f, .45f, 6.5f }, { SLIDE, .42f, 1.5f, 1 } } }, { DRIVES, V_TENSHI, L_PURPLE, -3.0f, -26, NORTH, 41, 48, WAY({ -3, -90 }, { -6.6f, -120 }, { -6.6f, -220 }) } }, KEYS({ 0, -.8f, 1.7f, -5.6f, -2, .9f, 6, 1.05f }, { 2, -.4f, 1.5f, -5.8f, -2, .9f, 6, 1.1f }), .hear = 1, .shake = .3f },
    { BAR(20), FILMED, WORLD_CITY, 0, 0, .act = { { DRIVES, V_TENSHI, L_TUNER, -112, -226.8f, EAST, 44, 60, WAY({ 0, -226.8f }, { 100, -227 }) }, { DRIVES, V_IMPERATORE, L_EXOTIC, -119, -223, EAST, 45, 62, WAY({ 0, -222.6f }, { 100, -223 }) } }, .level = true, KEYS({ 0, 2.6f, .6f, 5.4f, 1.0f, .6f, -1, 1.05f }, { 1.5f, -.6f, .5f, 6.2f, 1.2f, .6f, -1, 1.05f }), .hear = 1, .shake = .3f, .flare = 1.0f },
    { BAR(20.75), FILMED, WORLD_CITY, 1, -1, .act = { { DRIVES, V_IMPERATORE, L_EXOTIC, -84, -223, EAST, 56, 74, WAY({ 0, -222.6f }, { 100, -223 }), .cue = { { NITRO, .1f, 3 } } }, { DRIVES, V_TENSHI, L_TUNER, -94, -226.8f, EAST, 55, 74, WAY({ 0, -226.8f }, { 100, -227 }), .cue = { { NITRO, .4f, 3 } } } }, .level = true, KEYS({ 0, .8f, 1.5f, -6.2f, .8f, .9f, 6, 1.15f }, { 1.5f, .8f, 1.0f, -5.2f, .8f, .9f, 6, 1.35f }), .hear = 1, .shake = .4f },
    /* ---- 5. built to win */
    { BAR(21.5), REVOLVES, WORLD_HALL, -1, -1, .act = { { STANDS, V_TENSHI, L_STOCK, 0, 0, 0, .dark = true, .cue = { { LIGHTS, 7.97f, 99 }, { REV, 8.1f, 8.45f, 6800 }, { REV, 8.65f, 9.2f, 7300 } } } }, .flash = true, .hear = 0, .close = true, .flare = .9f },
    /* ---- 6. one last race */
    #define RED_  V_RAIJIN, L_BLACK
    #define BLUE_ V_TENSHI, L_TUNER
    { BAR(26.5), FILMED, WORLD_CITY, -1, -1, .reach = 370, .act = { { DRIVES, RED_, -196, 347.6f, EAST, 50, 58, WAY({ 200, 347.6f }) }, { DRIVES, BLUE_, -197, 352.2f, EAST, 50.4f, 58, WAY({ 200, 352.2f }) } }, KEYS({ 0, -196, 27, 432, -150, 12, 330, 1.05f }, { 1.2f, -120, 20, 420, -110, 9, 330, 1.05f }, { 2.5f, -42, 12, 402, -72, 7, 330, 1.05f }), BAY, 10, .hear = 0, .flash = true, .rain = .5f },
    { BAR(27.75), FILMED, WORLD_CITY, 1, -1, .act = { { DRIVES, RED_, -170, 347.9f, EAST, 55, 64, WAY({ 200, 347.9f }) }, { DRIVES, BLUE_, -170.5f, 351.9f, EAST, 55, 64, WAY({ 200, 351.9f }) } }, KEYS({ 0, -3.0f, .36f, -.3f, .6f, .5f, 1.4f, 1.0f }, { 1.45f, -2.7f, .34f, .9f, .6f, .5f, 1.5f, 1.0f }), .hear = 1, .shake = .4f },
    { BAR(28.5), FILMED, WORLD_CITY, -1, 0, .reach = 260, .act = { { DRIVES, RED_, -92, 349, EAST, 58, 66, WAY({ 200, 348.6f }) }, { DRIVES, BLUE_, -90, 353.4f, EAST, 57, 66, WAY({ 200, 352.8f }) } }, KEYS({ 0, -36, .7f, 361.6f, 0, .6f, 1, .9f }, { 1.5f, -35, .7f, 361.6f, 0, .6f, 1, .72f }), .hear = 1, .shake = .25f, .rain = .3f, .flare = .8f },
    { BAR(29.25), FILMED, WORLD_CITY, 0, -1, .act = { { DRIVES, RED_, -60, 348, EAST, 60, 68, WAY({ 0, 349.2f }, { 200, 348 }) }, { DRIVES, BLUE_, -61.5f, 352.6f, EAST, 60, 68, WAY({ 0, 351.4f }, { 200, 352.4f }) } }, KEYS({ 0, -1.8f, 14, -4, -1.8f, 0, 1.6f, 1.0f }, { 1.45f, -1.8f, 10, -3, -1.8f, 0, 1.2f, 1.0f }), BAY, 10, .hear = 0, .shake = .2f },
    { BAR(30), FILMED, WORLD_CITY, 1, -1, .reach = 300, .act = { { DRIVES, RED_, -108, 348, EAST, 62, 70, WAY({ 200, 348 }) }, { DRIVES, BLUE_, -112, 352.3f, EAST, 62, 70, WAY({ 200, 352.3f }) } }, KEYS({ 0, 2.0f, .8f, -5.8f, 1.6f, 1.9f, 6, 1.15f }, { 1.45f, 2.0f, 1.2f, -5.4f, 1.6f, 2.1f, 6, 1.15f }), .hear = 1, .shake = .35f },
    { BAR(30.75), FILMED, WORLD_CITY, 0, -1, .reach = 260, .act = { { DRIVES, RED_, -80, 348.2f, EAST, 64, 72, WAY({ 200, 348.2f }) }, { DRIVES, BLUE_, -80.2f, 351.6f, EAST, 64.4f, 72, WAY({ 200, 351.6f }) } }, KEYS({ 0, -3.6f, .5f, 4.6f, -1.6f, .65f, 0, .95f }, { .95f, -.4f, .5f, 4.9f, -1.6f, .65f, 0, .95f }), .hear = 0, .shake = .4f, .flare = .7f },
    { BAR(31.25), FILMED, WORLD_CITY, 1, -1, .reach = 300, .act = { { DRIVES, RED_, -70, 348, EAST, 64, 92, WAY({ 200, 348 }), .cue = { { NITRO, .2f, 9 } } }, { DRIVES, BLUE_, -70.8f, 352, EAST, 64, 92, WAY({ 200, 352 }), .cue = { { NITRO, .14f, 9 } } } }, KEYS({ 0, 1.9f, .9f, -4.4f, 1.9f, .8f, 6, 1.1f }, { .95f, 1.9f, .7f, -5.6f, 1.9f, .8f, 6, 1.4f }), .hear = 1, .shake = .6f },
    { BAR(31.75), FILMED, WORLD_CITY, -1, -1, .act = { { DRIVES, RED_, 10, 347.9f, EAST, 74, 92, WAY({ 200, 347.9f }), .cue = { { NITRO, 0, 9 } } }, { DRIVES, BLUE_, 9.6f, 352.1f, EAST, 74.4f, 92, WAY({ 200, 352.1f }), .cue = { { NITRO, 0, 9 } } } }, KEYS({ 0, 82, .42f, 350, 40, 1.2f, 350, .80f }, { .94f, 82, .42f, 350, 40, 1.2f, 350, .92f }), .hear = 0, .shake = .3f, .flare = 2.6f, .finish = true },
    { BAR(32.25), NIGHT, WORLD_CITY, -1, -1, .key = { { 0, 3, 1, 180, 3, 1, 150 } }, .nkey = 1, .dim = 1, .hear = -1 },
    { BAR(34) },            /* the title takes over from here: src/front.c */
};
/* ---- attract mode: three races as anybody would drive them, then the film again */
static const shot_t DEMO[] = {
    { 0, RACED, WORLD_CITY, 0, 0, .act = { { DRIVES, V_VIGILANTE, L_MUSCLE } }, .event = 21, .skip = 60, .hud = true, .traffic = 6, .clear = 60 },
    { 13, RACED, WORLD_TRACK, 0, 0, .act = { { DRIVES, V_RAIJIN, L_WIDE } }, .event = 88, .skip = 700, .hud = true },
    { 26, RACED, WORLD_CITY, 0, 0, .act = { { DRIVES, V_ARASHI, L_DEMO } }, .event = 13, .skip = 200, .hud = true, .traffic = 6, .clear = 60 },
    { 39 },
};

#ifdef TRAILER
#include "../tools/trailer/takes.h"
#endif

/* ================================================================ playing it */
#ifndef CINE_AT
#define CINE_AT 0
#endif
static const shot_t *reel; static int shot; static bool on; static float now, clock_, acc; static uint32_t began;
static struct { car_t c; carspec_t spec; carinput_t in; int wp; float puff, smoke, gas, spark; } act[ACTORS];

bool cine_on(void) { return on; }
bool cine_demo(void) { return on && reel == DEMO; }
void cine_where(char *to, int size) { snprintf(to, size, "%c%d-%d", reel == DEMO ? 'D' : 'F', shot, (int)(now * 10)); }
void cine_stop(void) { on = false; render_alone(false); race_quit(); render_sight(NULL, 0); render_rain(0); sound_away(1, 1); sound_hush(); }

void cine_start(int which)
{
    reel = which == CINE_DEMO ? DEMO : FILM; shot = -1;
#ifdef TRAILER
    trailer_looks(); reel = TAKES; { float at = 0; for (shot_t *s = TAKES; s->len; s++) { s->from = at; at += s->len; s[1].from = at; } }
#endif
    on = true; render_alone(true); now = 0; began = get_ticks_us(); race_quit();
    if (reel == FILM) now = CINE_AT;         /* for tests: seconds into the film */
    for (const shot_t *s = reel; s[1].from; s++) if (s->kind == RACED && s->world == WORLD_TRACK) race_prepare(s->event);        /* while the screen is black */
    hud_forget(); if (reel == FILM) sound_music(MUSIC_FILM);
}

static const cue_t *cue(const actor_t *a, cue_kind_t what, float t) { for (int k = 0; k < 4; k++) if (a->cue[k].what == what && t >= a->cue[k].a && t < a->cue[k].b) return &a->cue[k]; return NULL; }

static void set_going(car_t *c, const carspec_t *s, float v)
{
    c->speed = v; c->vx = sinf(c->h) * v; c->vz = cosf(c->h) * v; c->gear = 1; c->nitro = 1;
    while (c->gear < 6 && v / .31f * car_ratio(s, c->gear) * 9.549f > s->redline * .86f) c->gear++;
    c->rpm = CLAMP(v / .31f * car_ratio(s, c->gear) * 9.549f, 900, s->redline);
}

static float pseudo(int k) { k = k * 1103515245 + 12345; k ^= k >> 13; return (k * 69069u >> 16 & 1023) / 1023.0f; }

#ifdef TRAILER
static float base_at;
#endif
static void open_shot(const shot_t *s)
{
#ifdef TRAILER
    if (s->world == WORLD_DRIFT) game.heading = EVENTS[s->event].layout;          /* which of the drift grounds: its name is shown on the way there */
#endif
    if (world_now != s->world) render_world(s->world);
    for (int k = 0; k < ACTORS; k++) {
        const actor_t *a = &s->act[k]; if (!a->does) continue;
        memset(&act[k], 0, sizeof act[k]); act[k].spec = level_spec(a->veh, 1, 0); if (s->kind != RACED) { place_car(&act[k].c, a->x, a->z, a->h); set_going(&act[k].c, &act[k].spec, a->v); }
        act[k].c.spin_f = act[k].c.spin_r = k * .7f; if (a->does == STANDS) act[k].c.rpm = 900 + 60 * k;
    }
    race_quit(); game.arrow = false;
    if (s->kind == RACED) { act[0].spec = level_spec(s->act[0].veh, .9f, 0); race_skill = SKILL_NORMAL; race_begin(s->event, &act[0].c, &act[0].spec); race_skip(s->skip); race.clock = .001f; race.state = RACE_ON; }
#ifdef TRAILER
    if (s->kind == RACED) {
        if (s->corner) race_skip(race.turn[s->corner - 1].at - s->run - race.r[0].at);
        if (s->lead) { racer_t *r = &race.r[0]; float x, z, h; r->at += s->lead; race_point(r->at, &x, &z, &h); place_car(r->c, x, z, h); }
        if (s->v) for (int k = 0; k < race.nr; k++) set_going(race.r[k].c, race.r[k].spec, s->v);
        base_at = race.r[0].at;
    }
#endif
    traffic_rival(-1, NULL); 
    traffic_init(s->traffic, s->clear); acc = 0; clock_ = 0;
    /* the light is red until bar 10.5: its cycle begins with green, and the lights at this junction are 45 s into it */
    if (reel == FILM && s->from >= BAR(9.4f) && s->from < BAR(11)) signal_time = 54 - 45 + (s->from - BAR(10.5f));
    if (reel == FILM && s->from >= BAR(11)) signal_time = 9.5f;
}

/* drives toward its next point, keeping to its line */
static void drive(int k, const actor_t *a, float t)
{
    car_t *c = &act[k].c; carinput_t *in = &act[k].in; *in = (carinput_t){ 0 };
    if (act[k].wp < a->nway) {
        const float *q = a->way[act[k].wp], px = act[k].wp ? a->way[act[k].wp - 1][0] : a->x, pz = act[k].wp ? a->way[act[k].wp - 1][1] : a->z; float ux = q[0] - px, uz = q[1] - pz, l = sqrtf(ux * ux + uz * uz) + .01f, ahead = 7 + c->speed * .38f;
        ux /= l; uz /= l; float done = (c->x - px) * ux + (c->z - pz) * uz, at = fminf(l, done + ahead), gx = px + ux * at, gz = pz + uz * at;
        if (done + ahead * .7f > l && act[k].wp + 1 < a->nway) act[k].wp++;
        if (done > l - 1 && act[k].wp + 1 == a->nway) act[k].wp++;
        float e = atan2f(gx - c->x, gz - c->z) - c->h - c->beta * .6f; while (e > PI) e -= 2 * PI; while (e < -PI) e += 2 * PI;
        in->steer = CLAMP(e * 3.2f, -1, 1);
    }
    in->throttle = c->speed < a->top ? 1 : 0; const cue_t *q;
    if ((q = cue(a, SLIDE, t))) { in->handbrake = t < q->a + .42f; in->steer = q->v; in->throttle = 1; }
    if ((q = cue(a, STEER, t))) in->steer = q->v;
    if (cue(a, BRAKE, t)) { in->brake = 1; in->throttle = 0; }
    if (cue(a, NITRO, t)) { in->nitro = true; in->throttle = 1; }
}

static void effects(int k, const actor_t *a, float t, float dt)
{
    car_t *c = &act[k].c; const float s = sinf(c->h), co = cosf(c->h); static int seed; const bool burn = cue(a, BURNOUT, t) != NULL; float slip = burn ? 1 : c->slip;
    if (k == 0) for (int w = 0; w < 2; w++) { float o = w ? -.72f : .72f; fx_skid(w, c->x - s * 1.24f + co * o, c->y, c->z - co * 1.24f - s * o, co, -s, slip > .25f ? fmaxf(slip, .6f) : 0); }
    if (slip > .3f) for (act[k].smoke += dt * (burn ? 26 : 22) * slip; act[k].smoke > 1; act[k].smoke -= 1) {
        float o = seed++ & 1 ? .74f : -.74f, q = pseudo(seed) - .5f, back = burn ? -2.4f : 0; fx_smoke(c->x - s * 1.5f + co * o, c->y + .12f, c->z - co * 1.5f - s * o, c->vx * .22f + q * 1.8f + s * back, .5f + pseudo(seed + 7) * .7f, c->vz * .22f - q * 1.8f + co * back, .42f, .9f + pseudo(seed + 3) * .5f, RGBA32(186, 180, 200, 165));
    }
    if (c->speed < 12 && !burn) for (act[k].puff += dt * (3 + act[k].c.rpm * .0012f); act[k].puff > 1; act[k].puff -= 1) {      /* what comes out of the exhaust hangs in the cold air */
        float q = pseudo(seed++) - .5f; fx_smoke(c->x - s * 2.25f + co * .45f, c->y + .24f, c->z - co * 2.25f - s * .45f, -s * 1.1f + q * .3f, .16f, -co * 1.1f - q * .3f, .10f, 1.2f, RGBA32(200, 205, 225, 64));
    }
    if (cue(a, GRIND, t)) for (act[k].spark += dt * 150; act[k].spark > 1; act[k].spark -= 1) {      /* along the barrier, on its left */
        const float q = pseudo(seed++), r = pseudo(seed++), u = pseudo(seed++), l = 2.0f * q; fx_smoke(c->x + s * l + co * .98f, c->y + .3f + r * .5f, c->z + co * l - s * .98f, c->vx * (.80f + u * .3f) - co * r * 5, .8f + u * 5, c->vz * (.80f + u * .3f) + s * r * 5, (.09f + r * .12f), .3f + r * .35f, RGBA32(255, 170 + 80 * u, 60 + 110 * u, 255));
    }
    if (c->hit > 2) for (int n = 0; n < 4; n++) { float q = pseudo(seed++) - .5f, r = pseudo(seed++), u = pseudo(seed++); fx_smoke(c->hx, c->y + .35f + u * .4f, c->hz, c->vx * (.35f + u * .5f) + q * 7, 1.5f + r * 4, c->vz * (.35f + r * .5f) + q * 7, .07f, .34f, RGBA32(255, 196, 84, 255)); }
}

/* a point of the spline through the keys: Catmull-Rom, with the times taken as they come */
static void along(const camkey_t *key, int n, float t, float *out)
{
    int k = 0; while (k < n - 2 && t >= key[k + 1].t) k++;
    if (n == 1) { memcpy(out, &key[0].x, 8 * sizeof(float)); return; }
    const camkey_t *b = &key[k], *c = &key[k + 1], *a = k ? b - 1 : b, *d = k + 2 < n ? c + 1 : c; const float h = c->t - b->t, u = CLAMP((t - b->t) / h, 0, 1), u2 = u * u, u3 = u2 * u;
    for (int i = 0; i < 8; i++) {
        const float p = (&b->x)[i], q = (&c->x)[i], m = (q - (&a->x)[i]) / fmaxf(.01f, c->t - a->t) * h, w = ((&d->x)[i] - p) / fmaxf(.01f, d->t - b->t) * h;
        out[i] = (2 * u3 - 3 * u2 + 1) * p + (u3 - 2 * u2 + u) * m + (3 * u2 - 2 * u3) * q + (u3 - u2) * w;
    }
}

#ifdef TRAILER
static float side_h;
#endif
static float grip_h;            /* the way the camera behind a car faces: it lags */
static void from_car(const car_t *c, float h, const float *v, float *o) { const float s = sinf(h), co = cosf(h), rise = -tanf(c->tpitch); o[0] = c->x + s * v[2] + co * v[0]; o[1] = c->y + v[1] + rise * v[2]; o[2] = c->z + co * v[2] - s * v[0]; }

static void camera(const shot_t *s, float t, float dt, camera_t *cam)
{
    float v[8] = { 0 }, e[3], q[3];
    if (s->kind == RACED) {
        const car_t *c = &act[0].c; float want = c->h + (fabsf(c->beta) < 1.5f ? c->beta * .5f : 0) - grip_h; while (want > PI) want -= 2 * PI; while (want < -PI) want += 2 * PI; grip_h = clock_ <= dt * 1.5f ? c->h : grip_h + want * fminf(1, 6.5f * dt);
        if (s->hud) { from_car(c, grip_h, (float[]){ 0, 1.95f, -5.9f }, e); from_car(c, grip_h, (float[]){ 0, .95f, 4.5f }, q); v[6] = 1.02f + c->speed * .0042f + c->nitro_on * .15f; }
#ifdef TRAILER
        else if (s->nkey) {
            along(s->key, s->nkey, t, v); if (v[6] < .1f) v[6] = 1;
            const car_t *look = race.r[s->at < 0 ? 0 : s->at].c;
            if (s->ahead) { float x, z, h; race_point(base_at + s->ahead + v[2], &x, &z, &h); e[0] = x + cosf(h) * v[0]; e[2] = z - sinf(h) * v[0]; e[1] = city_surface(e[0], look->y, e[2]).y + v[1]; from_car(look, look->h, v + 3, q); }
            else { c = race.r[s->on < 0 ? 0 : s->on].c; if (s->on > 0) { float w = c->h - side_h; while (w > PI) w -= 2 * PI; while (w < -PI) w += 2 * PI; side_h = clock_ <= dt * 1.5f ? c->h : side_h + w * fminf(1, 9 * dt); } const float h = s->on > 0 ? side_h : grip_h; from_car(c, h, v, e); from_car(c, h, v + 3, q); e[1] = fmaxf(e[1], city_surface(e[0], c->y, e[2]).y + .2f); }
            const float sh = s->shake * .05f + (s->ahead ? 0 : fminf(.08f, c->hit * .012f) + c->nitro_on * .02f); const int n = now * 60; const float jx = (pseudo(n) - .5f) * sh, jy = (pseudo(n + 99) - .5f) * sh;
            *cam = (camera_t){ e[0] + jx, e[1] + jy, e[2], q[0] + jx * 2, q[1] + jy * 2, q[2], v[6], v[7] }; return;
        }
#endif
        else { from_car(c, grip_h * .3f + 1.2f, (float[]){ 5.0f - t * 2, 8.5f - t * 1.5f, -13 + t * 1.5f }, e); from_car(c, c->h, (float[]){ 0, .4f, 2 }, q); v[6] = 1.0f; }      /* from a helicopter over the hill */
        e[1] = fmaxf(e[1], city_height(e[0], e[2]) + .9f);
    } else if (s->kind == REVOLVES) {
        const float a = .75f + t * .67f, r = 5.5f - .10f * t; e[0] = sinf(a) * r; e[2] = cosf(a) * r; e[1] = 1.55f - .09f * t; q[0] = q[2] = 0; q[1] = .55f; v[6] = .92f;
    } else {
        along(s->key, s->nkey, s->from == 0 ? now : t, v); if (v[6] < .1f) v[6] = 1;
        if (s->on >= 0 && s->act[s->on].does) from_car(&act[s->on].c, act[s->on].c.h - (s->act[s->on].does == DRIVES && fabsf(act[s->on].c.beta) < 1 ? 0 : 0), v, e); else { e[0] = v[0]; e[2] = v[2]; e[1] = v[1] + city_height(v[0], v[2]); }
        if (s->at >= 0) from_car(&act[s->at].c, act[s->at].c.h, v + 3, q); else if (s->on >= 0) from_car(&act[s->on].c, act[s->on].c.h, v + 3, q); else { q[0] = v[3]; q[2] = v[5]; q[1] = v[4] + city_height(v[3], v[5]); }
        if (s->on >= 0) e[1] = fmaxf(e[1], city_height(e[0], e[2]) + .2f);
    }
    float sh = s->shake * .05f; if (s->on >= 0) sh += fminf(.10f, act[s->on].c.hit * .012f) + act[s->on].c.nitro_on * .02f; else if (s->shake) { float near = 99; for (int k = 0; k < ACTORS; k++) if (s->act[k].does) near = fminf(near, hypotf(act[k].c.x - e[0], act[k].c.z - e[2])); sh *= 14 / (4 + near); }
    int n = now * 60; float jx = (pseudo(n) - .5f) * sh, jy = (pseudo(n + 99) - .5f) * sh;
    *cam = (camera_t){ e[0] + jx, e[1] + jy, e[2], q[0] + jx * 2, q[1] + jy * 2, q[2], v[6], v[7] };
}

/* ---------------------------------------------------------------- what is put on the vehicle that is being built, two beats apart */
#define PARTS_ 8
static const char *const FITTED[PARTS_] = { "RIMS", "LOWERED", "BODY KIT", "GT WING", "PAINT", "VINYL", "NEON", "PERFORMANCE" };
static int fitted(float t) { int n = t / (2 * BEAT); return n > PARTS_ ? PARTS_ : n; }
static void build(look_t *l, float *lift, float t)
{
    const int n = fitted(t); *l = LOOK[L_STOCK]; const look_t *to = &LOOK[L_TUNER];
    if (n > 0) { l->rims = to->rims; l->wide = to->wide; } if (n > 2) l->kit = to->kit; if (n > 3) l->wing = to->wing; if (n > 4) { l->paint = to->paint; l->paint2 = to->paint2; l->tint = to->tint; } if (n > 5) { l->decal = to->decal; l->decal_col = to->decal_col; }
    if (n > 6) l->neon = to->neon; if (n > 7) l->scoop = 1;
    /* it goes up for its springs, and comes down on them for good at the end */
    const float drop = 8.5f * 2 * BEAT, up = CLAMP((t - 7.2f * 2 * BEAT) * 2, 0, 1); *lift = n > 1 ? -.045f : 0;
    if (t < drop) *lift += up * .15f; else { float q = t - drop; *lift += q < .16f ? .15f * (1 - q * q / .0256f) : -.06f * expf(-(q - .16f) * 7) * sinf((q - .16f) * 24); }
}

static int edge;           /* lines of black bar above and below */
static void level(color_t c, float a) { if (a > .01f) { hud_flat(); hud_box(0, edge, 320, 240 - edge, RGBA32(c.r, c.g, c.b, (int)(fminf(1, a) * 255))); } }

bool cine_frame(float dt)
{
    /* The film keeps time with its music, and glides back when the two drift apart: a console's sound and processor run on
     * different clocks, and in an emulator they can differ by seconds over the length of the film. */
    const uint32_t tick = get_ticks_us(); float step = (tick - began) * 1e-6f; began = tick; if (PC && THIRTIETHS < .75f && fabsf(step - THIRTIETHS / 30) < .004f) step = THIRTIETHS / 30;
    const float heard = reel == FILM ? sound_film_time() : -1; if (heard >= 0) { const float off = heard + CINE_AT - now - step; step = fabsf(off) > .4f ? step + off : step + off * .08f; }
#ifdef TRAILER
    step = 1 / 30.0f;                           /* a picture is a thirtieth of a second, however long it took */
    static bool asked; if (!asked) { asked = true; const joypad_buttons_t h = joypad_get_buttons_held(JOYPAD_PORT_1); now = TAKES[h.d_up | h.d_left << 1 | h.c_left << 2 | h.c_right << 3 | h.z << 4 | h.a << 5 | h.b << 6].from; }      /* the take to begin with, on the pad */
#endif
#ifdef TRAILER
    {   /* a crash is seen in slow motion, as in the game */
        static float since; const shot_t *w = shot >= 0 ? &reel[shot] : NULL; float worst = 0; if (w) for (int q = 0; q < ACTORS; q++) if (w->act[q].does) worst = fmaxf(worst, act[q].c.wreck);
        since = worst > 0 ? since + 1 / 30.0f : 0; if (worst > 0) step *= since < 2.2f ? .30f : fminf(1, .30f + (since - 2.2f) * 1.2f);
    }
#endif
    step = fmaxf(0, step); now += step; dt = fminf(step, .1f); int k = fmaxf(0, shot);
    while (reel[k + 1].from && now >= reel[k + 1].from) k++;
    if (!reel[k + 1].from) { if (reel == DEMO && !(hang_seen & HANG_FILM)) { cine_stop(); cine_start(CINE_FILM); k = 0; now = 0; } else { on = false; render_alone(false); race_quit(); render_sight(NULL, 0); render_rain(0); sound_away(1, 1); return false; } }
    const shot_t *s = &reel[k]; const bool cut = k != shot; if (cut) { shot = k; open_shot(s); dt = fminf(.2f, now - s->from); }
    const float t = now - s->from; clock_ += dt;

    /* ---- the vehicles, in the same small steps as in the game */
    static obstacle_t others[MAX_TRAFFIC]; int nother = 0; meet_t who[ACTORS]; int nwho = 0;
    if (s->kind == RACED) {
#ifdef TRAILER
        const bool sliding = EVENTS[s->event].type == RT_DRIFT; static float tap; static int into; if (cut) { tap = 0; into = -1; }
#endif
        race_autopilot(&act[0].in); act[0].in.nitro |= s->hud && clock_ > 1 && fmodf(clock_, 7) < 2.4f && act[0].c.nitro > .1f && fabsf(act[0].in.steer) < .3f;
#ifdef TRAILER
        if (sliding) {          /* in a drift event it goes round the corners as a player would: the handbrake, and the throttle through the slide */
            const float at = race.r[0].at; carinput_t *in = &act[0].in; in->nitro = false;
            for (int q = 0; q < race.nturn; q++) if (at > race.turn[q].at - 15 && at < race.turn[q].at && q != into && act[0].c.speed > 14) { into = q; tap = .45f; }
            if (into >= 0 && at < race.turn[into].at + 22) {
                float x, z, h, k; race_point(race.turn[into].at - 24, &x, &z, &k); race_point(race.turn[into].at + 26, &x, &z, &h); float turn = h - k, left = h - act[0].c.h; while (turn > PI) turn -= 2 * PI; while (turn < -PI) turn += 2 * PI; while (left > PI) left -= 2 * PI; while (left < -PI) left += 2 * PI;
                const float way = turn > 0 ? 1 : -1; in->brake = 0; in->throttle = 1; in->handbrake = tap > 0; if (left * way > .30f) in->steer = way * (tap > 0 ? 1 : .75f);
            }
            tap -= dt;
        }
        if (s->pad) { static float eased; static int dir; if (cut) eased = dir = 0; const float w = act[0].in.steer; dir = w > (dir > 0 ? .22f : .32f) ? 1 : w < (dir < 0 ? -.22f : -.32f) ? -1 : 0; act[0].in.steer = eased = dpad_steer(eased, dir, dt); }
#endif
        for (acc += dt; acc >= 1 / 120.0f; acc -= 1 / 120.0f) { ground_t g = city_surface(act[0].c.x, act[0].c.y, act[0].c.z); car_step(&act[0].c, &act[0].spec, &act[0].in, 1, &g, city_collide, 1 / 120.0f); }
        traffic_obstacles(others, &nother); race_step(dt, others, nother);
        for (int q = 0; q < race.nr; q++) { who[nwho] = (meet_t){ race.r[q].c, race.r[q].spec, true, !nwho }; nwho++; }
    } else {
        for (acc += dt; acc >= 1 / 120.0f; acc -= 1 / 120.0f) {
            const float at = t - acc;
            for (int q = 0; q < ACTORS; q++) if (s->act[q].does == DRIVES && !cue(&s->act[q], WAIT, at)) {
                const actor_t *a = &s->act[q]; car_t *c = &act[q].c; drive(q, a, at); const cue_t *b = cue(a, SHOVE, at); if (b && at - b->a < 1 / 100.0f) { c->r += b->v; c->hit = 9; c->hx = c->x; c->hz = c->z; c->vx += cosf(c->h) * 2; c->vz -= sinf(c->h) * 2; }
                ground_t g = city_surface(c->x, c->y, c->z); car_step(c, &act[q].spec, &act[q].in, 1, &g, city_collide, 1 / 120.0f); if (s->level) { c->y = g.y; c->vy = c->vx * g.gx + c->vz * g.gz; c->air = 0; }
            }
            if (s->act[0].does == DRIVES && s->act[1].does == DRIVES) car_bump(&act[0].c, &act[0].spec, &act[1].c, &act[1].spec);
        }
        for (int q = 0; q < ACTORS; q++) {
            const actor_t *a = &s->act[q]; car_t *c = &act[q].c; if (!a->does) continue;
            if (a->does != DRIVES) {
                const cue_t *r = cue(a, REV, t); float want = r ? r->v : 900; c->rpm += (want - c->rpm) * fminf(1, (r ? 5.5f : 4) * dt); act[q].in.throttle = act[q].gas = r != NULL;
                act[q].in.brake = cue(a, BRAKE, t) != NULL; c->roll = .006f * sinf(now * 57 + q) * (.4f + c->rpm / 6000); c->pitch = .003f * sinf(now * 49 + q * 2) * (.4f + c->rpm / 6000); if (cue(a, BURNOUT, t)) c->spin_r = fmodf(c->spin_r + 70 * dt, 2 * PI);
            }
            if (a->does == ROLLS) { c->speed = fminf(a->top, c->speed + 2.6f * dt); c->x += sinf(c->h) * c->speed * dt; c->z += cosf(c->h) * c->speed * dt; c->spin_f = c->spin_r = fmodf(c->spin_f + c->speed * dt / .31f, 2 * PI); c->rpm = 2200 + c->speed * 260; }
            if (!cue(a, WAIT, t)) effects(q, a, t, dt); who[nwho] = (meet_t){ c, &act[q].spec, true, !nwho }; nwho++;
        }
    }
    if (nwho) traffic_step(who, nwho, nwho > 1, dt);
    fx_step(dt);

    /* ---- the camera, and the picture */
    edge = reel == FILM && s->kind != NIGHT ? BARS : 0;            /* the black bars */
    camera_t cam; camera(s, t, dt, &cam); render_sight(s->sight, s->nsight);
#ifdef TRAILER
    static float road[24][2]; if (s->kind == RACED && s->nkey && !s->nsight) { for (int q = 0; q < 24; q++) { float h; race_point(race.r[0].at + (q - 6) * 14, &road[q][0], &road[q][1], &h); } render_sight(road, s->key[0].y > 6 ? 24 : 0); }
#endif
 render_rain(s->rain); render_reach(s->reach ? s->reach : REACH, REACH_WET, REACH_SMALL); render_bars(edge); if (cut) render_cut();
    static drawcar_t cars[ACTORS + RACERS + MAX_TRAFFIC]; static look_t built, theirs[RACERS]; int n = 0; float lift = 0; if (s->kind == REVOLVES) build(&built, &lift, t);
    #define SHOW(c_) .x = (c_)->x, .y = (c_)->y, .z = (c_)->z, .h = (c_)->h, .pitch = (c_)->pitch, .roll = (c_)->roll, .tpitch = (c_)->tpitch, .troll = (c_)->troll, .steer = (c_)->steer, .spin_f = (c_)->spin_f, .spin_r = (c_)->spin_r, .nitro = (c_)->nitro_on
    if (s->kind == RACED) for (int q = 0; q < race.nr; q++) {
        if (cut && q) look_random(&theirs[q], s->event * 131 + q * 977, 3); const carinput_t *in = q ? &race.r[q].in : &act[0].in;
        cars[n++] = (drawcar_t){ .veh = q ? race.r[q].veh : s->act[0].veh, .look = q ? &theirs[q] : &LOOK[s->act[0].look], SHOW(race.r[q].c), .brake = in->brake > 0 || in->handbrake, .player = !q, .keep = true, .beam = q ? .45f : .62f };
    } else for (int q = 0; q < ACTORS; q++) {
        const actor_t *a = &s->act[q]; if (!a->does || cue(a, WAIT, t)) continue; const bool dark = a->dark && !cue(a, LIGHTS, t); const float far = hypotf(act[q].c.x - cam.x, act[q].c.z - cam.z), glare = fmaxf(0, 1 - far / 90);
        cars[n++] = (drawcar_t){ .veh = a->veh, .look = s->kind == REVOLVES ? &built : &LOOK[a->look], SHOW(&act[q].c), .brake = act[q].in.brake > 0 || act[q].in.handbrake, .player = q == (s->on >= 0 ? s->on : 0), .keep = true, .dark = dark, .beam = dark ? 0 : .6f, .flare = s->flare * (.35f + glare * glare), .lift = lift };
    }
    if ((s->world == WORLD_CITY || reel != FILM) && s->traffic) n += traffic_draw(cars + n);
    static holo_t holo[48]; int nh = 0;
    if (s->finish) holo[nh++] = (holo_t){ HOLO_GATE, ICON_CHEQUERS, 84, 350, EAST, 11, .r = 255, .g = 225, .b = 120 };
    if (s->kind == RACED && s->hud) nh = game_race_holos(holo);
    render_holos(holo, nh);
    const car_t *ear = s->hear >= 0 ? &act[s->hear].c : NULL; const bool fast = s->on >= 0 && act[s->on].c.nitro_on;
    static float blur; blur = cut ? 0 : blur + ((fast ? .9f : s->on >= 0 && act[s->on].c.speed > 45 ? .3f : 0) - blur) * fminf(1, 7 * dt);
    if (s->kind != NIGHT) {
        float sky = now;
#ifdef TRAILER
        static float over; if (cut) over = s->plane ? (act[0].c.x + s->plane + 1968) / 82 : 24 + 24; sky = over + t;
#endif
        render_scene(&cam, cars, n, sky, blur);
    }
    else render_blank();
    render_sight(NULL, 0); render_rain(0); render_reach(370, 115, 105); render_bars_draw(); render_bars(0);

    /* ---- over it: the dials of a race, the lights going, captions */
    hud_frame();
    float dim = s->dim; if (s->flicker) { int f = now * 15; float p = pseudo(f); if (p > .72f) dim += s->flicker * (.25f + .35f * pseudo(f + 5)); if (s->from == BAR(0) && t < .5f) dim = p > .5f ? .95f : .3f; }
    if (s->kind == RACED && s->hud) {
#ifdef TRAILER
        const float shown = 1;
#else
        const float shown = cine_demo() ? 1 : t > .25f && t < 2.0f;
#endif
        if (shown) { const gmode_t was = game.mode; game.mode = G_RACE; game.fade = 0; game_race_aim(&act[0].c, dt); hudinfo_t hi = { 0 }; hud_draw(&act[0].c, &act[0].spec, &hi); game.mode = was; }
    }
    if (s->from == 0 && reel == FILM) {         /* out of the black, with lightning */
        dim = fmaxf(0, 1 - fmaxf(0, now - 1.2f) / 1.6f); float bolt = now < 1.2f ? 0 : 0; const float B[] = { .30f, .44f, 4.0f, 4.12f }; for (int i = 0; i < 4; i++) if (now > B[i]) bolt = fmaxf(bolt, (i < 2 ? .5f : .30f) * expf(-(now - B[i]) * 13));
        level(RGBA32(0, 0, 0, 0), dim); level(RGBA32(190, 205, 255, 0), bolt);
        if (now > 7.74f) level(RGBA32(255, 250, 236, 0), .9f * (now - 7.74f) / .26f);         /* the headlights are all there is */
        if (now > 2.4f && now < 5.6f) hud_text(F_HEAD, S_WHITE, ALIGN_LEFT, 22, 202, "12:47 AM");
    } else level(RGBA32(4, 4, 12, 0), dim);
    if (s->kind == GAUGE) hud_gauge(s->event, 160, 120, act[0].c.rpm / 1000, act[0].spec.redline / 1000);
    if (s->kind == REVOLVES) {
        const int q = fitted(t); const float since = t - q * 2 * BEAT; if (q && since < .22f) level(RGBA32(255, 255, 255, 0), .55f * (1 - since / .22f));
        if (q && t < 8.9f * 2 * BEAT) { hud_flat(); hud_box(18, 188, 21, 206, RGBA32(255, 206, 70, 255)); hud_text(F_HEAD, S_WHITE, ALIGN_LEFT, 28, 202, FITTED[q - 1]); } else if (!q) hud_text(F_HEAD, S_DIM, ALIGN_LEFT, 28, 202, "STOCK");
    }
    if (s->kind == NIGHT) hud_headlights(CLAMP((now - 69.75f) / (BAR(34) - 69.75f), 0, 1));
    if (s->flash && t < .3f) level(RGBA32(255, 250, 240, 0), .8f * (1 - t / .3f));
    const float left = reel[k + 1].from - now; if (s->close && left < .28f) level(RGBA32(0, 0, 0, 0), 1 - left / .28f);
    if (cine_demo()) { if (fmodf(now, 1.1f) < .7f) hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 222, "PRESS START"); if (t < .3f) level(RGBA32(0, 0, 0, 0), 1 - t / .3f); if (left < .3f) level(RGBA32(0, 0, 0, 0), 1 - left / .3f); }
#ifdef TRAILER
    {   /* what the recorder has to know, in the top lines of the picture: the take, the frame, and what the driver's hands do */
        const carinput_t *in = &act[0].in; static int f; f = cut ? 1 : f + 1; const int st = CLAMP((int)(in->steer * 7.4f), -7, 7) + 8;
        const uint32_t code = 1u << 31 | (uint32_t)k << 23 | (uint32_t)f << 13 | st << 9 | (in->throttle > 0) << 8 | (in->brake > 0) << 7 | in->handbrake << 6 | in->nitro << 5 | in->up << 4 | 5;
        hud_flat(); hud_box(0, 0, 320, 4, RGBA32(0, 0, 0, 255)); for (int b = 0; b < 32; b++) if (code >> (31 - b) & 1) hud_box(32 + b * 8, 0, 40 + b * 8, 4, RGBA32(255, 255, 255, 255));
    }
#endif

    /* ---- what it sounds like from where the camera is */
    const bool moving = ear && !cue(&s->act[s->hear], WAIT, t);
    if (moving) {
        float dx = ear->x - cam.x, dz = ear->z - cam.z, d = hypotf(dx, dz) + .1f, off = (s->on >= 0) ? 0 : (ear->vx * dx + ear->vz * dz) / d;       /* going away: lower */
        sound_away(cine_demo() ? .9f : 1.05f / (1 + fmaxf(0, d - 5) * .06f), 343 / (343 + off)); sound_car(ear, s->act[s->hear].veh, s->act[s->hear].does == DRIVES ? act[s->hear].in.throttle : act[s->hear].gas, false);
        float p = act[s->hear].in.throttle * CLAMP(ear->rpm / 6500, 0, 1); sound_turbo(p, 18, act[s->hear].in.throttle);
    } else { static car_t still; still.gear = 1; sound_car(&still, V_TENSHI, 0, true); sound_turbo(0, 18, 1); }
    const car_t *next = NULL; int nv = 0; float nd = 60; const int nc = s->kind == RACED ? race.nr : ACTORS;
    for (int q = 0; q < nc; q++) { const car_t *c = s->kind == RACED ? race.r[q].c : &act[q].c; if (c == ear || (s->kind != RACED && (!s->act[q].does || (s->act[q].does == STANDS && c->rpm < 1500) || cue(&s->act[q], WAIT, t)))) continue; float d = hypotf(c->x - cam.x, c->z - cam.z); if (d < nd) { nd = d; next = c; nv = s->kind == RACED ? race.r[q].veh : s->act[q].veh; } }
    { const float fx = cam.tx - cam.x, fz = cam.tz - cam.z, fl = hypotf(fx, fz) + .01f; sound_rival(next, nv, nd, next ? CLAMP((-(next->x - cam.x) * fz + (next->z - cam.z) * fx) / (fl * (nd + 4)), -1, 1) : 0); }
    return true;
}
