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

/* tools/gen_city.py builds them and prints these places */
const shop_t SHOPS[NUM_SHOPS] = {
    [SHOP_PERF]   = { "REDLINE",   "PERFORMANCE SHOP", "PARTS THAT CHANGE HOW IT DRIVES", ICON_WRENCH, -212.5f, 197, { 255, 80, 60, 255 } },
    [SHOP_DEALER] = { "MOTOR ROW", "VEHICLE DEALER",   "THIRTY VEHICLES, TIERS C TO S",    ICON_CAR, 187.5f, -168, { 110, 180, 255, 255 } },
    [SHOP_BODY]   = { "WIDEBODY",  "BODY SHOP",        "KITS, WINGS, SCOOPS, WIDE TYRES", ICON_WING, 315.75f, 83.75f, { 255, 110, 210, 255 } },
    [SHOP_PAINT]  = { "CHROMA",    "PAINT SHOP",       "COLOURS, EFFECTS AND DECALS",     ICON_BRUSH, -340.75f, -47.25f, { 100, 255, 180, 255 } },
    [SHOP_AUDIO]  = { "BASSLINE",  "TINT AND AUDIO",   "GLASS, NEON AND A STEREO",        ICON_SPEAKER, 61.75f, 297.0f, { 175, 120, 255, 255 } },
    [SHOP_TUNE]   = { "DIALED IN", "TUNING AND DYNO",  "SET UP YOUR VEHICLE, THEN TEST IT", ICON_GAUGE, -71.75f, -168, { 255, 170, 50, 255 } },
};

/* ---------------------------------------------------------------- how it looks */
typedef struct { const char *name; color_t c; } shade_t;
static const shade_t PAINT[] = { { "SUNSET ORANGE", { 235, 70, 20, 255 } }, { "HARBOUR BLUE", { 30, 90, 230, 255 } }, { "PEARL", { 225, 228, 236, 255 } }, { "ULTRAVIOLET", { 120, 20, 190, 255 } }, { "SIGNAL YELLOW", { 250, 200, 20, 255 } }, { "JADE", { 20, 170, 110, 255 } }, { "MIDNIGHT", { 28, 30, 40, 255 } },
    { "RALLY RED", { 215, 16, 24, 255 } }, { "ICE", { 120, 210, 245, 255 } }, { "HOT PINK", { 245, 50, 140, 255 } }, { "ACID GREEN", { 140, 230, 30, 255 } }, { "GUNMETAL", { 92, 98, 112, 255 } }, { "BURGUNDY", { 96, 10, 34, 255 } }, { "BRONZE", { 160, 96, 44, 255 } }, { "DEEP TEAL", { 8, 92, 104, 255 } }, { "SAND", { 206, 180, 130, 255 } } };
static const shade_t RIM[] = { { "SILVER", { 255, 255, 255, 255 } }, { "BLACK", { 80, 80, 90, 255 } }, { "GOLD", { 255, 196, 84, 255 } }, { "RED", { 255, 70, 60, 255 } }, { "BLUE", { 90, 150, 255, 255 } }, { "PINK", { 255, 120, 200, 255 } } };
static const shade_t TINT[] = { { "CLEAR", { 255, 255, 255, 255 } }, { "SMOKE", { 150, 150, 160, 255 } }, { "LIMO", { 70, 70, 80, 255 } }, { "BLUE CHROME", { 90, 150, 255, 255 } }, { "GOLD CHROME", { 255, 190, 70, 255 } }, { "PURPLE", { 180, 80, 255, 255 } } };
static const shade_t NEON[] = { { "NONE", { 0, 0, 0, 0 } }, { "BLUE", { 40, 110, 255, 255 } }, { "PINK", { 255, 40, 170, 255 } }, { "GREEN", { 40, 255, 110, 255 } }, { "PURPLE", { 160, 50, 255, 255 } }, { "ORANGE", { 255, 130, 20, 255 } }, { "RED", { 255, 30, 30, 255 } }, { "WHITE", { 225, 235, 255, 255 } } };
#define COUNT(a) (int)(sizeof(a) / sizeof(a[0]))
#define PICK(a, i) a[(i) % COUNT(a)].c

void look_of(look_t *l, const ride_t *r)
{
    *l = (look_t){ .paint = PICK(PAINT, r->paint), .decal_col = PICK(PAINT, r->decal_col), .rims = PICK(RIM, r->rims), .tint = PICK(TINT, r->tint), .neon = PICK(NEON, r->neon), .decal = r->decal & 3, .kit = r->kit % 3, .wing = r->wing % 3, .scoop = r->scoop & 1, .wide = r->wide % 3 };
    color_t c = l->paint; l->paint2 = c;
    if (r->finish == 1) l->paint2 = RGBA32(255 - (255 - c.r) * 2 / 5, 255 - (255 - c.g) * 2 / 5, 255 - (255 - c.b) / 3, 255);      /* pearl: towards white */
    if (r->finish == 2) l->paint2 = RGBA32((c.b * 3 + 160) / 4, (c.r * 3 + 60) / 4, (c.g * 3 + 200) / 4, 255);                     /* another colour altogether */
}

void look_random(look_t *l, unsigned seed, int style)
{
    #define R(n) (seed = seed * 1664525u + 1013904223u, (int)((seed >> 10) % (n)))
    ride_t r = { .paint = R(COUNT(PAINT)) };
    if (style) { r.decal = R(4); r.decal_col = R(COUNT(PAINT)); if (r.decal_col == r.paint) r.decal = 0; r.rims = R(COUNT(RIM)); r.tint = R(3); r.wide = R(style + 1) % 3; r.wing = R(3); r.kit = style > 1 ? 1 + R(2) : R(2); r.scoop = R(2); r.neon = R(3) < style ? 1 + R(COUNT(NEON) - 1) : 0; r.finish = style == 3 ? R(3) : 0; }
    #undef R
    look_of(l, &r);
}

/* ---------------------------------------------------------------- what is for sale */
#define OPTS 4
typedef struct {
    const char *name, *line; int field;         /* where it goes in a ride_t */
    const char *opt[OPTS]; const shade_t *shade; int n;    /* named choices, or colours */
    int price[OPTS], rep[OPTS];                 /* of each choice; colours all cost price[1] */
} row_t;
#define F(f) offsetof(ride_t, f)
static const row_t BODY[] = {
    { "BODY KIT", "FLARES AND WIDER WHEELS", F(kit), { "STOCK", "STREET KIT", "WIDE BODY" }, NULL, 3, { 0, 1400, 5200 }, { 0, 0, 80 } },
    { "WING", "FOR THE LOOK OF IT", F(wing), { "NONE", "LIP", "GT WING" }, NULL, 3, { 0, 500, 1800 }, { 0, 0, 40 } },
    { "SCOOP", "BIG AIR FOR A BIG ENGINE", F(scoop), { "NONE", "FITTED" }, NULL, 2, { 0, 700 }, { 0, 0 } },
    { "TYRE WIDTH", "WIDER GRIPS A LITTLE MORE", F(wide), { "STOCK", "WIDE", "SUPER WIDE" }, NULL, 3, { 0, 900, 2600 }, { 0, 0, 60 } },
}, PAINTS[] = {
    { "PAINT", "SIXTEEN COLOURS", F(paint), { 0 }, PAINT, COUNT(PAINT), { 250, 250 }, { 0, 0 } },
    { "EFFECT", "PAINT THAT CATCHES LIGHT", F(finish), { "GLOSS", "PEARL", "COLOUR SHIFT" }, NULL, 3, { 0, 1600, 4200 }, { 0, 30, 100 } },
    { "DECAL", "CUT TO FIT YOUR VEHICLE", F(decal), { "NONE", "RACING STRIPES", "SIDE FLASH", "TWO TONE" }, NULL, 4, { 0, 400, 700, 900 }, { 0, 0, 10, 20 } },
    { "DECAL COLOUR", "", F(decal_col), { 0 }, PAINT, COUNT(PAINT), { 100, 100 }, { 0, 0 } },
    { "RIMS", "WHEELS IN ANOTHER COLOUR", F(rims), { 0 }, RIM, COUNT(RIM), { 0, 450 }, { 0, 0 } },
}, AUDIO[] = {
    { "WINDOW TINT", "", F(tint), { 0 }, TINT, COUNT(TINT), { 0, 350 }, { 0, 0 } },
    { "NEON", "LIGHTS THE ROAD UNDER YOU", F(neon), { 0 }, NEON, COUNT(NEON), { 0, 1500 }, { 0, 25 } },
    { "STEREO", "D-PAD UP OR OPTIONS: ON OR OFF", F(stereo), { "NONE", "SPEAKERS", "SUBWOOFER", "SHOW SYSTEM" }, NULL, 4, { 0, 600, 1700, 4500 }, { 0, 0, 20, 90 } },
};
static const struct { const char *name, *line; int price[MAX_LEVEL]; } PARTS[NUM_PARTS] = {
    [PART_ENGINE]  = { "ENGINE",  "MORE POWER AND MORE REVS",      { 1000, 2600, 6000 } }, [PART_TURBO]   = { "TURBO",   "POWER AND TOP SPEED",  { 1200, 3000, 7000 } },
    [PART_TYRES]   = { "TYRES",   "FASTER IN EVERY CORNER",   { 800, 2200, 5000 } },       [PART_BRAKES]  = { "BRAKES",  "BRAKE LATER. ABS TUNING", { 500, 1400, 3200 } },
    [PART_WEIGHT]  = { "WEIGHT",  "LIGHTER DOES IT ALL BETTER", { 700, 1900, 4400 } },     [PART_NITROUS] = { "NITROUS", "A HARDER KICK",                 { 900, 2400, 5200 } },
    [PART_GEARBOX] = { "GEARBOX", "QUICKER GEAR CHANGES",       { 600, 1700, 3900 } },     [PART_SUSPENSION] = { "SUSPENSION", "FLATTER, WITH MORE GRIP", { 600, 1600, 3800 } },
};
static const int PART_REP[MAX_LEVEL] = { 0, 40, 200 };

static int shop, row, option; static bool pulled; static const char *message; static float message_t;
static ride_t *mine(void) { return &me.ride[me.cur]; }
static const row_t *rows(int *n) { *n = shop == SHOP_BODY ? COUNT(BODY) : shop == SHOP_PAINT ? COUNT(PAINTS) : COUNT(AUDIO); return shop == SHOP_BODY ? BODY : shop == SHOP_PAINT ? PAINTS : AUDIO; }
static uint8_t *field(ride_t *r, const row_t *w) { return (uint8_t *)r + w->field; }
static int price_of(const row_t *w, int o) { return w->shade ? w->price[o > 0] : w->price[o]; }
static int rep_of(const row_t *w, int o) { return w->shade ? w->rep[o > 0] : w->rep[o]; }
static const char *name_of(const row_t *w, int o) { return w->shade ? w->shade[o].name : w->opt[o]; }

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
static carspec_t now, next; static float now100, next100;
ride_t shop_fresh(int v) { return (ride_t){ .own = 1, .paint = (v * 5 + 7) % COUNT(PAINT) }; }

static void look(void)          /* works out what the choice under the cursor would do */
{
    int v; ride_t r; now = ride_spec(me.cur, mine()); shop_preview(&v, &r); next = ride_spec(v, &r); next100 = shop_to100(&next);
}

bool shop_tuning(void) { return shop == SHOP_TUNE; }

void shop_open(int s)
{
    if (s == SHOP_TUNE) { shop = s; tuner_open(); return; }
    shop = s; row = s == SHOP_DEALER ? me.cur : 0; pulled = false; message = NULL; int n;
    if (s != SHOP_PERF && s != SHOP_DEALER) option = *field(mine(), rows(&n));
    now = ride_spec(me.cur, mine()); now100 = shop_to100(&now); look();
}

void shop_preview(int *v, ride_t *r)
{
    *v = me.cur; *r = *mine(); if (shop == SHOP_TUNE) return;
    if (shop == SHOP_DEALER) { *v = row; *r = me.ride[row].own ? me.ride[row] : shop_fresh(row); return; }
    if (shop == SHOP_PERF) { if (r->part[row] < MAX_LEVEL) r->part[row]++; return; }
    int n; const row_t *w = &rows(&n)[row]; *field(r, w) = option;
    if (w->field == F(decal_col) && !r->decal) r->decal = 1;       /* something to see the colour on */
}

/* the demo sells the first level of everything, and the vehicles of tier C */
static bool not_here(int k, int o) { int n; return DEMO && (shop == SHOP_PERF ? o >= 1 : shop == SHOP_DEALER ? !me.ride[k].own && VEHICLES[k].tier != TIER_C : !rows(&n)[k].shade && o > 1); }

static bool pay(int cost, int rep)
{
    message = me.rep < rep ? "YOU NEED MORE REP" : me.cash < cost ? "NOT ENOUGH MONEY" : NULL; message_t = 2;
    if (message) { sound_play(SND_NO); return false; }
    me.cash -= cost; sound_play(SND_BUY); return true;
}

bool shop_step(joypad_buttons_t p, bool nitrous, int dx, int dy, float dt)
{
    if (shop == SHOP_TUNE) return tuner_step(p, nitrous, dx, dy, dt);
    int n = shop == SHOP_PERF ? NUM_PARTS : NUM_VEHICLES; const row_t *w = NULL;
    if (shop != SHOP_PERF && shop != SHOP_DEALER) w = rows(&n);
    if (message && (message_t -= 1 / 30.0f) <= 0) message = NULL;
    if (shop == SHOP_DEALER && (dx || dy)) {
        int list[NUM_VEHICLES], at, kind = VEHICLES[row].kind, count = lot(kind, list, &at);
        if (dx) { lot((kind + dx + NUM_KINDS) % NUM_KINDS, list, &at); row = list[0]; } else row = list[(at + dy + count) % count];
        sound_play(SND_MOVE); look();
    } else if (dy) { row = (row + dy + n) % n; if (w) option = *field(mine(), &w[row]); sound_play(SND_MOVE); look(); }
    if (w && dx) { option = (option + dx + w[row].n) % w[row].n; sound_play(SND_MOVE); look(); }
    if (p.a) {
        bool done = false;
        if (not_here(row, shop == SHOP_PERF ? mine()->part[row] : option)) demo_ask(shop == SHOP_PERF ? ASK_PARTS : shop == SHOP_DEALER ? ASK_CARS : ASK_LOOKS);
        else if (shop == SHOP_PERF) {
            int l = mine()->part[row]; if (l >= MAX_LEVEL) sound_play(SND_NO); else if (pay(PARTS[row].price[l], PART_REP[l])) { mine()->part[row]++; done = true; }
        } else if (shop == SHOP_DEALER) {
            if (row == me.cur) sound_play(SND_NO);
            else if (me.ride[row].own) { me.cur = row; done = true; sound_play(SND_CHECK); }
            else if (pay(VEHICLES[row].price, VEHICLES[row].rep)) { me.ride[row] = shop_fresh(row); me.cur = row; done = true; }
        } else if (*field(mine(), &w[row]) == option) sound_play(SND_NO);
        else if (pay(price_of(&w[row], option), rep_of(&w[row], option))) { *field(mine(), &w[row]) = option; if (w[row].field == F(stereo)) me.radio = option > 0; if (w[row].field == F(decal_col) && !mine()->decal) mine()->decal = 1; done = true; }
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
            int y = 36 + k * 14, l = mine()->part[k]; bool sel = k == row; hud_flat(); if (sel) hud_box(16, y, 164, y + 12, RGBA32(60, 90, 160, 255));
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
        sprintf(b, "< %s >", KIND_NAME[v->kind]); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 20, 42, b); sprintf(b, "%d OF %d", at + 1, n); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 161, 42, b);
        for (int q = 0; q < 7 && top + q < n; q++) {
            int k = list[top + q], y = 47 + q * 11; const vehicle_t *w = &VEHICLES[k]; bool sel = k == row; hud_flat(); if (sel) hud_box(16, y, 164, y + 11, RGBA32(60, 90, 160, 255));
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
        for (int k = 0; k < n; k++) {
            int y = 36 + k * 25, have = *field(mine(), &w[k]), o = k == row ? option : have; bool sel = k == row; hud_flat(); if (sel) hud_box(16, y, 164, y + 23, RGBA32(60, 90, 160, 255));
            hud_text(F_SMALL, sel ? S_WHITE : S_DIM, ALIGN_LEFT, 20, y + 9, w[k].name);
            if (w[k].shade && w[k].shade[o].c.a) { hud_flat(); hud_box(20, y + 13, 30, y + 20, w[k].shade[o].c); }
            sprintf(b, sel ? "< %s >" : "%s", name_of(&w[k], o)); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, w[k].shade ? 35 : 20, y + 19, b);
            if (sel && o != have) { int r = rep_of(&w[k], o), c = price_of(&w[k], o); if (not_here(k, o)) sprintf(b, "FULL GAME"); else if (me.rep < r) sprintf(b, "REP %d", r); else if (c) ui_money(b, c); else sprintf(b, "FREE"); hud_text(F_SMALL, not_here(k, o) ? S_GOLD : me.rep >= r && me.cash >= c ? S_GREEN : S_RED, ALIGN_RIGHT, 161, y + 9, b); }
            else if (sel) hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 161, y + 9, "FITTED");
        }
        line = w[row].line; int v; ride_t r; shop_preview(&v, &r); int a = score_looks(mine()), c = score_looks(&r);
        if (a != c) sprintf(b, "LOOKS  %d > %d", a, c); else sprintf(b, "LOOKS  %d", a); hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 20, 190, b); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 20, 201, "GOOD LOOKS EARN REP FASTER"); act = "< >: LOOK   A: BUY   B: LEAVE";
    }
    (void)m; hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 20, shop == SHOP_PERF ? 156 : 172, shop == SHOP_DEALER ? "" : line);
    hud_text(F_SMALL, message ? S_RED : game.saved ? S_WHITE : S_RED, ALIGN_LEFT, 20, 224, message ? message : game.saved ? act : "NOT SAVED: NO SAVE CHIP");
}
