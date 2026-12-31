#include <string.h>
#include <math.h>
#include <stddef.h>
#include "pads.h"
#include "city.h"
#include "demo.h"
#include "game.h"
#include "hud.h"
#include "shop.h"
#include "sound.h"
#include "tuner.h"
#include "ui.h"
#include "car_parts.h"

/* tools/gen_city.py builds them and prints these places */
const shop_t SHOPS[NUM_SHOPS] = {
    [SHOP_PERF]   = { "REDLINE",   "PERFORMANCE SHOP", "PARTS THAT CHANGE HOW IT DRIVES", ICON_WRENCH, -212.5f, 197, { 255, 80, 60, 255 } },
    [SHOP_DEALER] = { "MOTOR ROW", "VEHICLE DEALER",   "THIRTY VEHICLES, TIERS C TO S",    ICON_CAR, 187.5f, -168, { 110, 180, 255, 255 } },
    [SHOP_BODY]   = { "WIDEBODY",  "BODY SHOP",        "KITS, BUMPERS, SKIRTS, SPOILERS", ICON_WING, 315.75f, 83.75f, { 255, 110, 210, 255 } },
    [SHOP_PAINT]  = { "CHROMA",    "PAINT SHOP",       "COLOURS, EFFECTS AND DECALS",     ICON_BRUSH, -340.75f, -47.25f, { 100, 255, 180, 255 } },
    [SHOP_AUDIO]  = { "BASSLINE",  "TINT AND AUDIO",   "TINT, SUNROOFS, NEON, STEREO",        ICON_SPEAKER, 61.75f, 297.0f, { 175, 120, 255, 255 } },
    [SHOP_TUNE]   = { "DIALED IN", "TUNING AND DYNO",  "SET UP YOUR VEHICLE, THEN TEST IT", ICON_GAUGE, -71.75f, -168, { 255, 170, 50, 255 } },
    [SHOP_CARBON] = { "BLACKWEAVE", "HOODS AND CARBON", "HOODS, SCOOPS, MIRRORS, CARBON",  ICON_WEAVE, 0, 0, { 190, 200, 220, 255 } },
    [SHOP_WHEELS] = { "DEEP DISH",  "WHEELS AND PIPES", "RIMS, TYRES AND EXHAUST TIPS",    ICON_RIM, 0, 0, { 255, 214, 120, 255 } },
    [SHOP_LIGHTS] = { "HIGH BEAM",  "LIGHTS",           "HEADLIGHTS AND TAIL LIGHTS",      ICON_LAMP, 0, 0, { 130, 230, 255, 255 } },
    [SHOP_HYDRO]  = { "LOW SOCIETY", "HYDRAULICS",      "MAKE IT BOW, LEAN AND HOP",       ICON_HOP, 0, 0, { 150, 255, 90, 255 } },
};

/* ---------------------------------------------------------------- how it looks */
typedef struct { const char *name; color_t c; } shade_t;
static const shade_t PAINT[] = { { "SUNSET ORANGE", { 235, 70, 20, 255 } }, { "HARBOUR BLUE", { 30, 90, 230, 255 } }, { "PEARL", { 225, 228, 236, 255 } }, { "ULTRAVIOLET", { 120, 20, 190, 255 } }, { "SIGNAL YELLOW", { 250, 200, 20, 255 } }, { "JADE", { 20, 170, 110, 255 } }, { "MIDNIGHT", { 28, 30, 40, 255 } },
    { "RALLY RED", { 215, 16, 24, 255 } }, { "ICE", { 120, 210, 245, 255 } }, { "HOT PINK", { 245, 50, 140, 255 } }, { "ACID GREEN", { 140, 230, 30, 255 } }, { "GUNMETAL", { 92, 98, 112, 255 } }, { "BURGUNDY", { 96, 10, 34, 255 } }, { "BRONZE", { 160, 96, 44, 255 } }, { "DEEP TEAL", { 8, 92, 104, 255 } }, { "SAND", { 206, 180, 130, 255 } } };
static const shade_t RIM[] = { { "SILVER", { 255, 255, 255, 255 } }, { "BLACK", { 80, 80, 90, 255 } }, { "GOLD", { 255, 196, 84, 255 } }, { "RED", { 255, 70, 60, 255 } }, { "BLUE", { 90, 150, 255, 255 } }, { "PINK", { 255, 120, 200, 255 } } };
/* the colour of the glass, and how much it mirrors */
static const shade_t TINT[] = { { "CLEAR", { 104, 128, 150, 200 } }, { "SMOKE", { 40, 42, 50, 150 } }, { "LIMO", { 3, 3, 6, 70 } }, { "BLUE CHROME", { 24, 96, 235, 255 } }, { "GOLD CHROME", { 226, 150, 24, 255 } }, { "PURPLE", { 140, 30, 225, 255 } }, { "RED CHROME", { 215, 20, 34, 255 } }, { "GREEN CHROME", { 20, 175, 80, 255 } } };
static const shade_t LAMP[] = { { "STANDARD", { 0, 0, 0, 0 } }, { "ICE WHITE", { 225, 240, 255, 255 } }, { "XENON BLUE", { 110, 160, 255, 255 } }, { "AMBER", { 255, 176, 50, 255 } }, { "RED", { 255, 60, 50, 255 } }, { "GREEN", { 90, 255, 120, 255 } }, { "PINK", { 255, 100, 200, 255 } }, { "PURPLE", { 180, 90, 255, 255 } } };
static const shade_t NEON[] = { { "NONE", { 0, 0, 0, 0 } }, { "BLUE", { 40, 110, 255, 255 } }, { "PINK", { 255, 40, 170, 255 } }, { "GREEN", { 40, 255, 110, 255 } }, { "PURPLE", { 160, 50, 255, 255 } }, { "ORANGE", { 255, 130, 20, 255 } }, { "RED", { 255, 30, 30, 255 } }, { "WHITE", { 225, 235, 255, 255 } } };
#define COUNT(a) (int)(sizeof(a) / sizeof(a[0]))
#define PICK(a, i) a[(i) % COUNT(a)].c

void look_of(look_t *l, const ride_t *r)
{
    *l = (look_t){ .paint = PICK(PAINT, r->paint), .decal_col = PICK(PAINT, r->decal_col), .rims = PICK(RIM, r->rims), .tint = PICK(TINT, r->tint), .neon = PICK(NEON, r->neon), .decal = r->decal % DECAL_KINDS, .kit = r->kit % 3, .wing = r->wing % 3, .scoop = r->scoop & 1, .wide = r->wide % 3, .stereo = r->stereo & 3, .head_col = PICK(LAMP, r->head_col), .carbon = r->carbon };
    l->wing = r->wing % 10; l->style = r->style % 5; l->front = r->front % 12; l->rear = r->rear % 12; l->skirt = r->skirt % 12; l->hood = r->hood % 7; l->trunk = r->trunk & 1; l->roof = r->roof % 7; l->mirror = r->mirror % 4; l->head = r->head % 5; l->tail = r->tail % 5;
    l->exhaust = r->exhaust % 6; l->visor = r->visor % 3; l->rim = r->rim % 9;
    color_t c = l->paint; l->paint2 = c;
    if (r->finish == 1) l->paint2 = RGBA32(255 - (255 - c.r) * 2 / 5, 255 - (255 - c.g) * 2 / 5, 255 - (255 - c.b) / 3, 255);      /* pearl: towards white */
    if (r->finish == 2) l->paint2 = RGBA32((c.b * 3 + 160) / 4, (c.r * 3 + 60) / 4, (c.g * 3 + 200) / 4, 255);                     /* another colour altogether */
}

void look_random(look_t *l, unsigned seed, int style)
{
    #define R(n) (seed = seed * 1664525u + 1013904223u, (int)((seed >> 10) % (n)))
    ride_t r = { .paint = R(COUNT(PAINT)) };
#ifdef BARE
    style = 0;
#endif
    if (style) { r.decal = R(4); if (r.decal && seed >> 5 & 3) r.decal = DECAL_PICTURE + (seed >> 9) % (DECAL_KINDS - DECAL_PICTURE); r.decal_col = R(COUNT(PAINT)); if (r.decal_col == r.paint) r.decal = 0; r.rims = R(COUNT(RIM)); r.tint = R(3); r.wide = R(style + 1) % 3; r.wing = R(3) ? 1 + R(3 + style * 2) : 0; r.kit = style > 1 ? 1 + R(2) : R(2); r.scoop = !R(3); r.neon = R(3) < style ? 1 + R(COUNT(NEON) - 1) : 0; r.finish = style == 3 ? R(3) : 0;
        r.style = R(5); if (!R(3)) r.front = 2 + R(5) + 5 * (r.kit == 2); if (!R(3)) r.rear = 2 + R(5) + 5 * (r.kit == 2); if (r.kit && !R(4)) r.skirt = 2 + R(5) + 5 * (r.kit == 2);
        if (R(4) < style) { r.hood = 1 + R(6); r.scoop = 0; } if (R(5) < style) r.carbon |= CARBON_HOOD; if (R(8) < style) r.carbon |= CARBON_TRUNK; if (R(6) < style) r.carbon |= CARBON_WING; if (R(12) < style) r.carbon |= CARBON_KIT;
        r.rim = R(9); if (R(6) < style) r.head_col = 1 + R(COUNT(LAMP) - 1); r.tail = R(5); r.exhaust = R(6); if (!R(4)) r.roof = 1 + R(4); if (!R(4)) r.mirror = 1 + R(3); }
    #undef R
    look_of(l, &r);
}

/* ---------------------------------------------------------------- what is for sale */
typedef struct { const char *name; uint8_t v; int price; short rep; } opt_t;       /* v: what goes into the save */
/* where the camera looks from */
enum { SEE_ALL, SEE_FRONT, SEE_REAR, SEE_SIDE, SEE_WHEEL, SEE_HOOD, SEE_ROOF, SEE_HEAD, SEE_TAIL, SEE_GLASS, SEE_NEON, SEE_MIRROR, SEE_WING, SEE_EXHAUST, SEE_ENGINE, SEE_STEREO, SEE_PIPES, SEE_DECAL };
typedef struct {
    const char *name, *line; uint8_t field, see;    /* where it goes in a ride_t */
    const opt_t *opt; const shade_t *shade; int n, price, rep;       /* named choices, or colours, which all cost the same but the first */
    uint8_t bit, fit;                               /* one bit of the field; it is for vehicles that have this FIT_..., plus 1 */
} row_t;
#define F(f) offsetof(ride_t, f)
#define OPT(o) .opt = o, .n = COUNT(o)
#define SHADES(o, p, r) .shade = o, .n = COUNT(o), .price = p, .rep = r
/* The kits: the tier and the style in one number, tier * 8 + style. The first of either tier is the one there always was */
static const opt_t KITS[] = { { "STOCK", 0, 0, 0 }, { "STREET 1: APEX", 8, 1400, 0 }, { "STREET 2: NOMAD", 9, 1500, 0 }, { "STREET 3: CLUBMAN", 10, 1700, 10 }, { "STREET 4: RAZOR", 11, 2000, 25 }, { "STREET 5: VAPOR", 12, 2300, 45 },
    { "WIDE 1: TITAN", 16, 5200, 80 }, { "WIDE 2: SHOGUN", 17, 5600, 100 }, { "WIDE 3: LEVIATHAN", 18, 6200, 130 }, { "WIDE 4: HYDRA", 19, 6900, 170 }, { "WIDE 5: OVERLORD", 20, 7800, 220 } };
#define TEN_STYLES(p) { "AS THE KIT", 0, 0, 0 }, { "FACTORY", 1, 0, 0 }, { "APEX", 2, p, 0 }, { "NOMAD", 3, p, 0 }, { "CLUBMAN", 4, p, 10 }, { "RAZOR", 5, (p) * 5 / 4, 25 }, { "VAPOR", 6, (p) * 5 / 4, 45 }, { "TITAN", 7, (p) * 2, 80 }, { "SHOGUN", 8, (p) * 2, 100 }, { "LEVIATHAN", 9, (p) * 9 / 4, 130 }, { "HYDRA", 10, (p) * 5 / 2, 170 }, { "OVERLORD", 11, (p) * 11 / 4, 220 }
static const opt_t BUMPERS[] = { TEN_STYLES(600) }, SKIRTS[] = { TEN_STYLES(400) };
static const opt_t WINGS[] = { { "NONE", 0, 0, 0 }, { "LIP", 1, 500, 0 }, { "DUCKTAIL", 3, 650, 0 }, { "ROOF SPOILER", 8, 700, 0 }, { "STREET WING", 4, 950, 10 }, { "SHARK FINS", 9, 1200, 25 }, { "GT WING", 2, 1800, 40 }, { "DRAG WING", 5, 2200, 70 }, { "DOUBLE DECK", 6, 2900, 110 }, { "GT PRO", 7, 3800, 180 } };
static const opt_t TYRES[] = { { "STOCK", 0, 0, 0 }, { "WIDE", 1, 900, 0 }, { "SUPER WIDE", 2, 2600, 60 } };
static const opt_t EFFECTS[] = { { "GLOSS", 0, 0, 0 }, { "PEARL", 1, 1600, 30 }, { "COLOUR SHIFT", 2, 4200, 100 } }, DECALS[] = { { "NONE", 0, 0, 0 }, { "RACING STRIPES", 1, 400, 0 }, { "SIDE FLASH", 2, 700, 10 }, { "TWO TONE", 3, 900, 20 },
    /* pictures, in the order of DECAL_FILE in src/render.c */
    { "SCALLOPS", 19, 900, 0 }, { "HOT ROD FLAMES", 4, 1200, 0 }, { "GHOST FLAMES", 5, 1300, 15 }, { "LIGHTNING", 6, 1200, 0 }, { "THUNDERSTORM", 7, 1400, 20 }, { "TRIBAL", 8, 1200, 0 }, { "TRIBAL BLADES", 9, 1400, 25 }, { "CLAW MARKS", 10, 1100, 10 },
    { "TIGER", 11, 1300, 30 }, { "SPLATTER", 12, 1000, 0 }, { "CHECKERED FLAG", 13, 1200, 15 }, { "SHATTERED", 14, 1500, 40 }, { "CAMO", 15, 1300, 30 }, { "CIRCUIT BOARD", 16, 1600, 50 }, { "STARS", 17, 1000, 0 }, { "BREAKERS", 18, 1500, 40 }, { "HALFTONE", 20, 1400, 35 } };
static const opt_t STEREOS[] = { { "NONE", 0, 0, 0 }, { "SPEAKERS", 1, 600, 0 }, { "SUBWOOFER", 2, 1700, 20 }, { "SHOW SYSTEM", 3, 4500, 90 } }, VISORS[] = { { "NONE", 0, 0, 0 }, { "DARK", 1, 180, 0 }, { "SMOKED", 2, 180, 0 } };
static const opt_t SUNROOFS[] = { { "NONE", 0, 0, 0 }, { "SUNROOF", 4, 800, 0 }, { "PANORAMA", 5, 1700, 30 }, { "OPEN TOP", 6, 1300, 15 } }, ROOF_SCOOPS[] = { { "NONE", 0, 0, 0 }, { "RALLY", 1, 650, 0 }, { "LOW", 2, 650, 0 }, { "TWIN", 3, 1100, 40 } };
static const opt_t HOODS[] = { { "FACTORY", 0, 0, 0 }, { "VENTED", 1, 700, 0 }, { "COWL", 2, 900, 0 }, { "POWER BULGE", 3, 950, 10 }, { "RAM AIR", 4, 1300, 25 }, { "EXTRACTOR", 5, 1700, 50 }, { "SHAKER", 6, 2400, 90 } };
static const opt_t ONOFF_[] = { { "NONE", 0, 0, 0 }, { "FITTED", 1, 700, 0 } }, MIRRORS[] = { { "FACTORY", 0, 0, 0 }, { "SPORT", 1, 250, 0 }, { "RACING", 2, 350, 0 }, { "CAMERA", 3, 900, 50 } };
#define CARBON(name, p, r) static const opt_t name[] = { { "PAINTED", 0, 0, 0 }, { "CARBON FIBRE", 1, p, r } }
CARBON(C_HOOD, 1200, 20); CARBON(C_TRUNK, 1000, 20); CARBON(C_WING, 900, 30); CARBON(C_SMALL, 400, 10); CARBON(C_KIT, 4800, 150);
static const opt_t RIMS[] = { { "FACTORY", 0, 0, 0 }, { "MONSOON", 1, 700, 0 }, { "TURBINE", 2, 750, 0 }, { "HALO", 3, 850, 5 }, { "CLEAVER", 4, 950, 15 }, { "LATTICE", 5, 1200, 30 }, { "SOLID DISH", 6, 1400, 50 }, { "RAZORWIRE", 7, 1900, 80 }, { "MONARCH", 8, 2600, 130 } };
static const opt_t PIPES[] = { { "FACTORY", 0, 0, 0 }, { "BIG BORE", 1, 300, 0 }, { "TWIN", 2, 400, 0 }, { "TRIPLE", 3, 650, 15 }, { "CENTRE", 4, 700, 25 }, { "SIDE PIPES", 5, 1100, 50 } };
static const opt_t HEADS[] = { { "FACTORY", 0, 0, 0 }, { "TWIN ROUND", 1, 450, 0 }, { "PROJECTOR", 2, 700, 10 }, { "BLADE", 3, 950, 30 }, { "HALO RINGS", 4, 1500, 70 } }, TAILS[] = { { "FACTORY", 0, 0, 0 }, { "ROUND", 1, 400, 0 }, { "CLEAR", 2, 550, 10 }, { "LED BAR", 3, 900, 30 }, { "SEGMENTS", 4, 1300, 70 } };
static const opt_t HYDROS[] = { { "NONE", 0, 0, 0 }, { "BASIC", 1, 2500, 40 }, { "INTERMEDIATE", 2, 6500, 160 }, { "ADVANCED", 3, 14000, 400 } };
#define FOR(what) .fit = FIT_##what + 1
static const row_t BODY[] = {
    { "BODY KIT", "THE WHOLE LOOK IN ONE GO", F(kit), SEE_ALL, OPT(KITS) },
    { "FRONT BUMPER", "OR MIX STYLES AS YOU LIKE", F(front), SEE_FRONT, OPT(BUMPERS) },
    { "REAR BUMPER", "OR MIX STYLES AS YOU LIKE", F(rear), SEE_REAR, OPT(BUMPERS) },
    { "SIDE SKIRTS", "OR MIX STYLES AS YOU LIKE", F(skirt), SEE_SIDE, OPT(SKIRTS) },
    { "SPOILER", "FOR THE LOOK OF IT", F(wing), SEE_WING, OPT(WINGS) },
    { "TYRE WIDTH", "WIDER GRIPS A LITTLE MORE", F(wide), SEE_WHEEL, OPT(TYRES) },
}, PAINTS[] = {
    { "PAINT", "SIXTEEN COLOURS", F(paint), SEE_ALL, SHADES(PAINT, 250, 0) },
    { "EFFECT", "PAINT THAT CATCHES LIGHT", F(finish), SEE_ALL, OPT(EFFECTS) },
    { "DECAL", "CUT TO FIT YOUR VEHICLE", F(decal), SEE_DECAL, OPT(DECALS) },
    { "DECAL COLOUR", "", F(decal_col), SEE_DECAL, SHADES(PAINT, 100, 0) },
    { "RIM COLOUR", "WHEELS IN ANOTHER COLOUR", F(rims), SEE_WHEEL, SHADES(RIM, 450, 0) },
}, AUDIO[] = {
    { "WINDOW TINT", "GLASS IN ANOTHER COLOUR", F(tint), SEE_GLASS, SHADES(TINT, 350, 0) },
    { "WINDOW VISORS", "KEEP THE WIND AND RAIN OUT", F(visor), SEE_GLASS, OPT(VISORS) },
    { "SUNROOF", "INSTEAD OF A ROOF SCOOP", F(roof), SEE_ROOF, OPT(SUNROOFS) },
    { "NEON", "LIGHTS THE ROAD UNDER YOU", F(neon), SEE_NEON, SHADES(NEON, 1500, 25) },
    { "STEREO", "D-PAD UP: ON AND OFF", F(stereo), SEE_STEREO, OPT(STEREOS) },
}, WEAVES[] = {
    { "HOOD", "VENTS, BULGES AND SCOOPS", F(hood), SEE_HOOD, OPT(HOODS), FOR(HOOD) },
    { "BOLT-ON SCOOP", "BIG AIR FOR A BIG ENGINE", F(scoop), SEE_HOOD, OPT(ONOFF_) },
    { "ROOF SCOOP", "INSTEAD OF A SUNROOF", F(roof), SEE_ROOF, OPT(ROOF_SCOOPS) },
    { "SIDE MIRRORS", "OBJECTS ARE FURTHER BEHIND", F(mirror), SEE_MIRROR, OPT(MIRRORS) },
    { "HOOD SKIN", "LIGHT, AND IT LOOKS IT", F(carbon), SEE_HOOD, OPT(C_HOOD), .bit = CARBON_HOOD, FOR(HOOD) },
    { "TRUNK SKIN", "A PICKUP GETS A BED COVER", F(carbon), SEE_TAIL, OPT(C_TRUNK), .bit = CARBON_TRUNK, FOR(TRUNK) },
    { "SPOILER SKIN", "FOR THE ONE YOU HAVE FITTED", F(carbon), SEE_WING, OPT(C_WING), .bit = CARBON_WING },
    { "SCOOP SKIN", "FOR THOSE ON HOOD AND ROOF", F(carbon), SEE_ROOF, OPT(C_SMALL), .bit = CARBON_SCOOP },
    { "MIRROR SKIN", "FOR THE ONES YOU HAVE FITTED", F(carbon), SEE_MIRROR, OPT(C_SMALL), .bit = CARBON_MIRROR },
    { "KIT SKIN", "BUMPERS, SKIRTS AND FLARES", F(carbon), SEE_ALL, OPT(C_KIT), .bit = CARBON_KIT },
}, WHEELS[] = {
    { "RIMS", "EIGHT DESIGNS", F(rim), SEE_WHEEL, OPT(RIMS) },
    { "RIM COLOUR", "WHEELS IN ANOTHER COLOUR", F(rims), SEE_WHEEL, SHADES(RIM, 450, 0) },
    { "TYRE WIDTH", "WIDER GRIPS A LITTLE MORE", F(wide), SEE_WHEEL, OPT(TYRES) },
    { "EXHAUST TIPS", "LOUD TO LOOK AT", F(exhaust), SEE_EXHAUST, OPT(PIPES) },
}, LIGHTS[] = {
    { "HEADLIGHTS", "FOUR DESIGNS", F(head), SEE_HEAD, OPT(HEADS) },
    { "HEADLIGHT COLOUR", "COLOURS THE ROAD AHEAD", F(head_col), SEE_HEAD, SHADES(LAMP, 500, 0) },
    { "TAIL LIGHTS", "THE PART RIVALS SEE MOST", F(tail), SEE_TAIL, OPT(TAILS) },
}, HYDRO[] = {
    { "HYDRAULICS", "PARKED, HOLD Z, MOVE STICK", F(hydro), SEE_ALL, OPT(HYDROS) },
};
static const struct { const row_t *r; int n; } ROWS[NUM_SHOPS] = { [SHOP_BODY] = { BODY, COUNT(BODY) }, [SHOP_PAINT] = { PAINTS, COUNT(PAINTS) }, [SHOP_AUDIO] = { AUDIO, COUNT(AUDIO) }, [SHOP_CARBON] = { WEAVES, COUNT(WEAVES) }, [SHOP_WHEELS] = { WHEELS, COUNT(WHEELS) }, [SHOP_LIGHTS] = { LIGHTS, COUNT(LIGHTS) }, [SHOP_HYDRO] = { HYDRO, 1 } };
static const struct { const char *name, *line; int price[MAX_LEVEL]; } PARTS[NUM_PARTS] = {
    [PART_ENGINE]  = { "ENGINE",  "MORE POWER AND MORE REVS",      { 1000, 2600, 6000 } }, [PART_TURBO]   = { "TURBO",   "POWER AND TOP SPEED",  { 1200, 3000, 7000 } },
    [PART_TYRES]   = { "TYRES",   "FASTER IN EVERY CORNER",   { 800, 2200, 5000 } },       [PART_BRAKES]  = { "BRAKES",  "BRAKE LATER. ABS TUNING", { 500, 1400, 3200 } },
    [PART_WEIGHT]  = { "WEIGHT",  "LIGHTER DOES IT ALL BETTER", { 700, 1900, 4400 } },     [PART_NITROUS] = { "NITROUS", "A HARDER KICK",                 { 900, 2400, 5200 } },
    [PART_GEARBOX] = { "GEARBOX", "QUICKER GEAR CHANGES",       { 600, 1700, 3900 } },     [PART_SUSPENSION] = { "SUSPENSION", "FLATTER, WITH MORE GRIP", { 600, 1600, 3800 } },
};
static const int PART_REP[MAX_LEVEL] = { 0, 40, 200 };

static int shop, row, option; static bool pulled; static const char *message; static float message_t;
static ride_t *mine(void) { return &me.ride[me.cur]; }
static const row_t *rows(int *n) { *n = ROWS[shop].n; return ROWS[shop].r; }
static int price_of(const row_t *w, int o) { return w->shade ? o ? w->price : 0 : w->opt[o].price; }
static int rep_of(const row_t *w, int o) { return w->shade ? o ? w->rep : 0 : w->opt[o].rep; }
static const char *name_of(const row_t *w, int o) { return w->shade ? w->shade[o].name : w->opt[o].name; }
static bool fits(const row_t *w, int v) { return !w->fit || vehicle_fits(v, w->fit - 1); }
/* which of a row's choices a vehicle has */
static int have(const ride_t *r, const row_t *w)
{
    const uint8_t f = ((const uint8_t *)r)[w->field]; const int v = w->bit ? (f & w->bit) != 0 : w->field == F(kit) ? f % 3 * 8 + (f ? r->style % 5 : 0) : f;
    if (w->shade) return v % w->n;
    for (int o = 0; o < w->n; o++) if (w->opt[o].v == v) return o;
    return 0;
}
static void fit(ride_t *r, int veh, const row_t *w, int o)
{
    uint8_t *f = (uint8_t *)r + w->field; const int v = w->shade ? o : w->opt[o].v;
    if (w->bit) { *f = v ? *f | w->bit : *f & ~w->bit; if (w->bit == CARBON_TRUNK && vehicle_back(veh) == 2) r->trunk = v; }
    else if (w->field == F(kit)) { r->kit = v >> 3; r->style = v & 7; }
    else *f = v;
    if (w->field == F(decal) && v && r->decal_col % COUNT(PAINT) == r->paint % COUNT(PAINT)) r->decal_col = r->paint % COUNT(PAINT) == 4 ? 0 : 4;          /* in the paint's own colour nobody would see it */
}

float shop_to100(const carspec_t *s)
{
    car_t c; carinput_t in = { .throttle = 1 }; float t = 0; car_reset(&c, 0, 0, 0);
    for (; t < 14 && c.speed < 27.78f; t += 1 / 30.0f) car_step(&c, s, &in, 1, NULL, NULL, 1 / 30.0f);
    return t;
}
/* the dealer's vehicles of one kind, C first and the cheapest first; returns how many, and where the cursor is among them */
static int lot(int kind, int *list, int *at)
{
    int n = 0; *at = 0;
    for (int v = 0; v < NUM_VEHICLES; v++) {
        if (VEHICLES[v].kind != kind) continue;
        int k = n++; for (; k && VEHICLES[list[k - 1]].tier * 1000000 + VEHICLES[list[k - 1]].price > VEHICLES[v].tier * 1000000 + VEHICLES[v].price; k--) list[k] = list[k - 1];
        list[k] = v;
    }
    for (int k = 0; k < n; k++) if (list[k] == row) *at = k;
    return n;
}
static float seen_t;
static carspec_t now, next; static float now100, next100;
ride_t shop_fresh(int v) { return (ride_t){ .own = 1, .paint = (v * 5 + 7) % COUNT(PAINT) }; }

static void look(void)          /* works out what the choice under the cursor would do */
{
    int v; ride_t r; now = ride_spec(me.cur, mine()); shop_preview(&v, &r); next = ride_spec(v, &r); next100 = shop_to100(&next);
}

/* ---- the camera goes to what is being changed */
typedef struct { float turn, dist, up, at[3], fov; } sight_t;     /* round the vehicle from its nose, how far from what it looks at, how much higher; that, in halves and lengths of the vehicle: left, up in metres, forward */
static const sight_t SIGHT[] = {
    [SEE_DECAL] = { .85f, 7.4f, 2.1f, { 0, .62f, .12f }, .95f },         /* a side and the hood */
    [SEE_ALL] = { .55f, 9.0f, 1.5f, { 0, .72f, 0 }, .95f }, [SEE_FRONT] = { .5f, 4.6f, .7f, { 0, .42f, .95f }, .9f }, [SEE_REAR] = { 2.65f, 4.8f, .75f, { 0, .48f, -.95f }, .9f }, [SEE_SIDE] = { 1.2f, 8.2f, .9f, { .6f, .45f, 0 }, .95f },
    [SEE_WHEEL] = { 1.05f, 2.7f, .30f, { 1, .34f, .62f }, .9f }, [SEE_HOOD] = { .4f, 4.4f, 1.8f, { 0, .85f, .55f }, .9f }, [SEE_ROOF] = { .6f, 5.0f, 2.2f, { 0, 1.25f, 0 }, .9f }, [SEE_HEAD] = { .42f, 3.0f, .35f, { .25f, .55f, .97f }, .85f },
    [SEE_TAIL] = { 2.75f, 3.5f, .75f, { 0, .75f, -.95f }, .85f }, [SEE_GLASS] = { 1.0f, 5.6f, .7f, { .5f, .95f, -.05f }, .9f }, [SEE_NEON] = { .9f, 8.4f, 1.6f, { 0, .25f, 0 }, .95f }, [SEE_MIRROR] = { .75f, 2.8f, .45f, { .9f, 1.0f, .3f }, .8f },
    [SEE_WING] = { 2.45f, 5.2f, 1.15f, { 0, 1.0f, -.85f }, .9f }, [SEE_EXHAUST] = { 2.75f, 3.3f, .35f, { 0, .28f, -.97f }, .85f }, [SEE_ENGINE] = { .4f, 3.9f, 2.2f, { 0, .75f, .6f }, .9f }, [SEE_STEREO] = { 2.8f, 3.7f, 2.3f, { 0, .85f, -.7f }, .9f }, [SEE_PIPES] = { 2.0f, 5.4f, .5f, { .5f, .4f, -.6f }, .9f },
};
static int sees(void)
{
    static const uint8_t PART_SEE[NUM_PARTS] = { [PART_ENGINE] = SEE_ENGINE, [PART_TURBO] = SEE_ENGINE, [PART_TYRES] = SEE_WHEEL, [PART_BRAKES] = SEE_WHEEL, [PART_WEIGHT] = SEE_ALL, [PART_NITROUS] = SEE_REAR, [PART_GEARBOX] = SEE_SIDE, [PART_SUSPENSION] = SEE_WHEEL };
    int n; return shop == SHOP_DEALER || shop == SHOP_TUNE ? SEE_ALL : shop == SHOP_PERF ? PART_SEE[row] : rows(&n)[row].see;
}
/* what is opened to show it */
int shop_opens(void)
{
    const int at = sees(), v = me.cur; if (at != SEE_ENGINE && at != SEE_STEREO) return 0;
    return (at == SEE_ENGINE) != vehicle_rear_engine(v) ? OPEN_HOOD : OPEN_TRUNK;
}
/* to choose a design of lamp, the lamps are off */
bool shop_lamps_off(void) { int n; if (shop != SHOP_LIGHTS) return false; const int f = rows(&n)[row].field; return f == F(head) || f == F(tail); }
bool shop_shows_hydro(void) { return shop == SHOP_HYDRO; }

void shop_camera(const car_t *car, int veh, float time, float dt, camera_t *cam)
{
    static float turn, dist, up, at[3], fov; int see = sees(); if (vehicle_rear_engine(veh) && see == SEE_ENGINE) see = SEE_STEREO; else if (vehicle_rear_engine(veh) && see == SEE_STEREO) see = SEE_ENGINE;
    const sight_t *q = &SIGHT[see]; const carspec_t s = ride_spec(veh, &me.ride[veh]); const bool tall = VEHICLES[veh].kind == KIND_MEDIUM || VEHICLES[veh].kind == KIND_SUV; const float big = tall ? 1.18f : 1, k = seen_t == 0 ? 1 : 1 - expf(-5 * dt); seen_t += dt;
    const float want[3] = { q->at[0] * s.half, q->at[1] * (tall ? 1.3f : 1), q->at[2] * (q->at[2] > 0 ? s.nose : s.tail) };
    turn += (q->turn + (see == SEE_ALL ? .38f : .13f) * sinf(time * (see == SEE_ALL ? .3f : .45f)) - turn) * k; dist += (q->dist * big - dist) * k; up += (q->up * big + .05f * sinf(time * .31f) - up) * k; fov += (q->fov - fov) * k; for (int i = 0; i < 3; i++) at[i] += (want[i] - at[i]) * k;
    const float hs = sinf(car->h), hc = cosf(car->h), a = car->h + turn, sa = sinf(a), ca = cosf(a), tx = car->x + hc * at[0] + hs * at[2], ty = car->y + at[1], tz = car->z - hs * at[0] + hc * at[2];        /* aim beside it: the menu is on the left */
    float x = tx + sa * dist, z = tz + ca * dist, y = ty + up, nx, nz, d;
    for (int i = 0; i < 2; i++) if (city_collide(x, car->y, z, .4f, &nx, &nz, &d)) { x += nx * d; z += nz * d; }
    y = fminf(fmaxf(y, city_surface(x, car->y, z).y + .25f), city_ceiling(x, car->y, z) - .35f);
    const float side = hypotf(x - tx, z - tz) * tanf(fov * .5f) * .67f;
    *cam = (camera_t){ x, y, z, tx - ca * side, ty, tz + sa * side, fov, 0 };
}

bool shop_tuning(void) { return shop == SHOP_TUNE; }

void shop_open(int s)
{
    if (s == SHOP_TUNE) { shop = s; tuner_open(); return; }
    shop = s; row = s == SHOP_DEALER ? me.cur : 0; pulled = false; message = NULL; int n;
    if (s != SHOP_PERF && s != SHOP_DEALER) option = have(mine(), rows(&n)); seen_t = 0;
    now = ride_spec(me.cur, mine()); now100 = shop_to100(&now); look();
}

void shop_preview(int *v, ride_t *r)
{
    *v = me.cur; *r = *mine(); if (shop == SHOP_TUNE) return;
    if (shop == SHOP_DEALER) { *v = row; *r = me.ride[row].own ? me.ride[row] : shop_fresh(row); return; }
    if (shop == SHOP_PERF) { if (r->part[row] < MAX_LEVEL) r->part[row]++; return; }
    int n; const row_t *w = &rows(&n)[row]; if (fits(w, *v)) fit(r, *v, w, option);
    if (w->field == F(decal_col) && !r->decal) r->decal = 1;       /* something to see the colour on */
    if (w->bit && !option) return;
    if (w->bit == CARBON_WING && !r->wing) r->wing = 4;
    if (w->bit == CARBON_SCOOP && !r->scoop && !(r->roof >= 1 && r->roof <= 3)) r->roof = 1;
    if (w->bit == CARBON_MIRROR && !r->mirror) r->mirror = 1;
    if (w->bit == CARBON_KIT && !r->kit && r->front < 2 && r->rear < 2 && r->skirt < 2) r->kit = 1;
}

/* the demo sells the first level of everything, and the vehicles of tier C */
static bool not_here(int k, int o) { int n; return DEMO && (shop == SHOP_PERF ? o >= 1 : shop == SHOP_DEALER ? !me.ride[k].own && VEHICLES[k].tier != TIER_C : !rows(&n)[k].shade && o > 1); }

static bool pay(int cost, int rep)
{
    message = me.rep < rep ? "YOU NEED MORE REP" : me.cash < cost ? "NOT ENOUGH MONEY" : NULL; message_t = 2;
    if (message) { sound_play(SND_NO); return false; }
    me.cash -= cost; sound_play(SND_BUY); return true;
}

/* a skin is for a part that is there */
static const char *needs(const ride_t *r, const row_t *w, int o)
{
    if (!o) return NULL;
    if (w->bit == CARBON_WING && !r->wing) return "FIT A SPOILER FIRST";
    if (w->bit == CARBON_SCOOP && !r->scoop && !(r->roof >= 1 && r->roof <= 3)) return "FIT A SCOOP FIRST";
    if (w->bit == CARBON_MIRROR && !r->mirror) return "FIT OTHER MIRRORS FIRST";
    if (w->bit == CARBON_KIT && !r->kit && r->front < 2 && r->rear < 2 && r->skirt < 2) return "FIT A KIT FIRST";
    return NULL;
}

bool shop_step(joypad_buttons_t p, bool nitrous, int dx, int dy, float dt)
{
    if (shop == SHOP_TUNE) return tuner_step(p, nitrous, dx, dy, dt);
    int n = shop == SHOP_PERF ? NUM_PARTS : NUM_VEHICLES; const row_t *w = NULL;
    if (shop != SHOP_PERF && shop != SHOP_DEALER) w = rows(&n);
    if (message && (message_t -= THIRTIETHS / 30) <= 0) message = NULL;
    if (shop == SHOP_DEALER && (dx || dy)) {
        int list[NUM_VEHICLES], at, kind = VEHICLES[row].kind, count = lot(kind, list, &at);
        if (dx) { lot((kind + dx + NUM_KINDS) % NUM_KINDS, list, &at); row = list[0]; } else row = list[(at + dy + count) % count];
        sound_play(SND_MOVE); look();
    } else if (dy) { row = (row + dy + n) % n; if (w) option = have(mine(), &w[row]); sound_play(SND_MOVE); look(); }
    if (w && dx && fits(&w[row], me.cur)) { option = (option + dx + w[row].n) % w[row].n; sound_play(SND_MOVE); look(); }
    if (p.a) {
        bool done = false;
        if (not_here(row, shop == SHOP_PERF ? mine()->part[row] : option)) demo_ask(shop == SHOP_PERF ? ASK_PARTS : shop == SHOP_DEALER ? ASK_CARS : ASK_LOOKS);
        else if (shop == SHOP_PERF) {
            int l = mine()->part[row]; if (l >= MAX_LEVEL) sound_play(SND_NO); else if (pay(PARTS[row].price[l], PART_REP[l])) { mine()->part[row]++; done = true; }
        } else if (shop == SHOP_DEALER) {
            if (row == me.cur) sound_play(SND_NO);
            else if (me.ride[row].own) { me.cur = row; done = true; sound_play(SND_CHECK); }
            else if (pay(VEHICLES[row].price, VEHICLES[row].rep)) { me.ride[row] = shop_fresh(row); me.cur = row; done = true; }
        } else if (!fits(&w[row], me.cur) || have(mine(), &w[row]) == option) sound_play(SND_NO);
        else if (needs(mine(), &w[row], option)) { message = needs(mine(), &w[row], option); message_t = 2; sound_play(SND_NO); }
        else if (pay(price_of(&w[row], option), rep_of(&w[row], option))) { fit(mine(), me.cur, &w[row], option); if (w[row].field == F(stereo)) me.radio = option > 0; if (w[row].field == F(decal_col) && !mine()->decal) mine()->decal = 1; done = true; }
        if (done) { game_changed(); now = ride_spec(me.cur, mine()); now100 = shop_to100(&now); look(); }
    }
    return p.b || p.start;
}

bool shop_can_afford_something(void) { return me.cash >= PARTS[PART_BRAKES].price[0]; }

/* ---------------------------------------------------------------- the menus */
static const color_t CYAN = { 90, 200, 255, 255 }, GOLD = { 255, 206, 70, 255 };
static void bar(float y, const char *name, float a, float b, float lo, float hi)
{
    hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 20, y + 6, name); hud_flat();
    a = CLAMP((a - lo) / (hi - lo), 0, 1); b = CLAMP((b - lo) / (hi - lo), 0, 1);
    hud_box(72, y, 160, y + 5, RGBA32(40, 46, 70, 255)); if (b > a) hud_box(72, y, 72 + 88 * b, y + 5, GOLD); hud_box(72, y, 72 + 88 * a, y + 5, CYAN);
}

static void stats(float y, const carspec_t *a, const carspec_t *b)
{
    char t[64];
    bar(y, "POWER", a->torque * a->redline / a->mass, b->torque * b->redline / b->mass, 500, 3300); bar(y + 9, "GRIP", a->mu, b->mu, .8f, 2.0f); bar(y + 18, "BRAKES", a->brake, b->brake, .7f, 1.65f);
    bar(y + 27, "NITROUS", a->nitro / a->mass, b->nitro / b->mass, 1, 5.4f);
    if (next100 < now100 - .04f && a != b) sprintf(t, "0-100 KM/H  %.1f > %.1f S", now100, next100); else sprintf(t, "0-100 KM/H  %.1f S", next100);
    hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 20, y + 44, t);
}

void shop_draw(void)
{
    if (shop == SHOP_TUNE) { tuner_draw(); return; }
    char b[80], m[24]; const shop_t *s = &SHOPS[shop]; hud_flat(); hud_box(12, 12, 168, 230, RGBA32(6, 8, 20, 215)); hud_box(12, 12, 168, 14, s->color);
    hud_text(F_HEAD, S_WHITE, ALIGN_LEFT, 20, 29, places[SHOP_PLACE + shop].name); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 29, ui_money(b, me.cash)); sprintf(b, "REP %ld", (long)me.rep); hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 302, 40, b);
    const char *line = "", *act = "A: BUY    B: LEAVE";
    if (shop == SHOP_PERF) {
        for (int k = 0; k < NUM_PARTS; k++) {
            int y = 36 + k * 14, l = mine()->part[k]; bool sel = k == row; HOT(16, y, 164, y + 14, k, row); hud_flat(); if (sel) hud_box(16, y, 164, y + 12, RGBA32(60, 90, 160, 255));
            for (int q = 0; q < MAX_LEVEL; q++) hud_box((DEMO ? 82 : 86) + q * 9, y + 4, (DEMO ? 89 : 93) + q * 9, y + 9, q < l ? CYAN : RGBA32(70, 76, 100, 255));
            hud_text(F_SMALL, sel ? S_WHITE : S_DIM, ALIGN_LEFT, 20, y + 9, PARTS[k].name);
            bool open = l < MAX_LEVEL && me.rep >= PART_REP[l]; if (not_here(k, l)) sprintf(b, "FULL GAME"); else if (l < MAX_LEVEL && !open) sprintf(b, "REP %d", PART_REP[l]); else if (l < MAX_LEVEL) ui_money(b, PARTS[k].price[l]); else sprintf(b, "MAX");
            hud_text(F_SMALL, not_here(k, l) ? S_GOLD : l == MAX_LEVEL ? S_BLUE : open && me.cash >= PARTS[k].price[l] ? S_GREEN : S_RED, ALIGN_RIGHT, 161, y + 9, b);
        }
        line = PARTS[row].line; stats(162, &now, &next);
        /* a part can carry the vehicle into the next tier, and there is no way back */
        int v; ride_t r; shop_preview(&v, &r); bool moves = ride_tier(v, &r) != ride_tier(me.cur, mine()), steps = ride_grade(v, &r) != ride_grade(me.cur, mine());
        sprintf(b, "TIER %s", ride_tier_name(me.cur, mine())); if (steps) { strcat(b, " > "); strcat(b, ride_tier_name(v, &r)); }
        hud_text(F_SMALL, moves ? S_RED : steps ? S_GREEN : S_WHITE, ALIGN_RIGHT, 161, 28, b);
    } else if (shop == SHOP_DEALER) {
        static const uint8_t TINT_[] = { S_WHITE, S_WHITE, S_GREEN, S_BLUE, S_GOLD };
        const vehicle_t *v = &VEHICLES[row]; int list[NUM_VEHICLES], at, n = lot(v->kind, list, &at), top = CLAMP(at - 3, 0, n > 7 ? n - 7 : 0);
        sprintf(b, "< %s >", KIND_NAME[v->kind]); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 20, 42, b); HOT_PRESS(16, 33, 45, 46, PRESS_LEFT); HOT_PRESS(45, 33, 120, 46, PRESS_RIGHT); sprintf(b, "%d OF %d", at + 1, n); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 161, 42, b);
        for (int q = 0; q < 7 && top + q < n; q++) {
            int k = list[top + q], y = 47 + q * 11; const vehicle_t *w = &VEHICLES[k]; bool sel = k == row; PC_ONLY(pc_hot(16, y, 164, y + 11, HOT_DOWN, top + q, at, false);) hud_flat(); if (sel) hud_box(16, y, 164, y + 11, RGBA32(60, 90, 160, 255));
            const ride_t *r = &me.ride[k], stock = { 0 }; if (!r->own) r = &stock;
            hud_text(F_SMALL, TINT_[ride_tier(k, r)], ALIGN_LEFT, 20, y + 8, ride_tier_name(k, r)); hud_text(F_SMALL, sel ? S_WHITE : S_DIM, ALIGN_LEFT, 33, y + 8, w->model);
            if (k == me.cur) sprintf(b, "YOURS"); else if (me.ride[k].own) sprintf(b, "OWNED"); else if (not_here(k, 0)) sprintf(b, "FULL GAME"); else if (me.rep < w->rep) sprintf(b, "REP %d", w->rep); else ui_money(b, w->price);
            hud_text(F_SMALL, not_here(k, 0) ? S_GOLD : me.ride[k].own ? S_BLUE : me.rep >= w->rep && me.cash >= w->price ? S_GREEN : S_RED, ALIGN_RIGHT, 161, y + 8, b);
        }
        ui_badge(v->make, 20, 128); hud_text(F_HEAD, S_WHITE, ALIGN_LEFT, 58, 139, MAKE_NAME[v->make]); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 58, 149, v->body);
        bool heavy = vehicle_class(row) == CLASS_HEAVY; hud_text(F_SMALL, heavy ? S_RED : S_BLUE, ALIGN_LEFT, 58, 158, heavy ? "HEAVY" : "STREET"); hud_text(F_SMALL, S_GREEN, ALIGN_LEFT, 96, 158, drive_name(vehicle_drive(row))); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 161, 158, VOICE_NAME[VOICE[row]]);
        hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 302, 51, pads_text("HOLD R: HEAR IT", false));
        stats(168, &next, &next); if (me.ride[row].own) act = row == me.cur ? "B: LEAVE" : "A: DRIVE IT    B: LEAVE"; else act = "A: BUY  < >: CLASS  B: LEAVE";
    } else {
        int n; const row_t *w = rows(&n);
        const int top = CLAMP(row - 3, 0, n > 5 ? n - 5 : 0);
        if (n > 5) { sprintf(b, "%d OF %d", row + 1, n); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 161, 28, b); }
        for (int k = top; k < n && k < top + 5; k++) {
            const bool can = fits(&w[k], me.cur); int y = 36 + (k - top) * 25, had = have(mine(), &w[k]), o = k == row ? option : had; bool sel = k == row; HOT_VALUE(16, y, 164, y + 25, k, row); hud_flat(); if (sel) hud_box(16, y, 164, y + 23, RGBA32(60, 90, 160, 255));
            hud_text(F_SMALL, sel ? S_WHITE : S_DIM, ALIGN_LEFT, 20, y + 9, w[k].name);
            if (!can) { hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 20, y + 19, "NOT FOR THIS VEHICLE"); continue; }
            if (w[k].shade && w[k].shade[o].c.a) { hud_flat(); hud_box(20, y + 13, 30, y + 20, w[k].shade[o].c); }
            sprintf(b, sel ? "< %s >" : "%s", name_of(&w[k], o)); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, w[k].shade ? 35 : 20, y + 19, b);
            if (sel && o != had) { int r = rep_of(&w[k], o), c = price_of(&w[k], o); if (me.rep < r) sprintf(b, "REP %d", r); else if (c) ui_money(b, c); else sprintf(b, "FREE"); hud_text(F_SMALL, me.rep >= r && me.cash >= c ? S_GREEN : S_RED, ALIGN_RIGHT, 161, y + 9, b); }
            else if (sel) hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 161, y + 9, "FITTED");
        }
        line = w[row].line; int v; ride_t r; shop_preview(&v, &r); int a = score_looks(mine()), c = score_looks(&r);
        if (a != c) sprintf(b, "LOOKS  %d > %d", a, c); else sprintf(b, "LOOKS  %d", a); hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 20, 190, b); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 20, 201, "GOOD LOOKS EARN REP FASTER"); act = "< >: LOOK   A: BUY   B: LEAVE";
    }
    (void)m; hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 20, shop == SHOP_PERF ? 156 : 172, shop == SHOP_DEALER ? "" : shop == SHOP_HYDRO ? pads_text(line, true) : line);
    hud_text(F_SMALL, message ? S_RED : game.saved ? S_WHITE : S_RED, ALIGN_LEFT, 20, 224, message ? message : game.saved ? act : "NOT SAVED: NO SAVE CHIP");
}
