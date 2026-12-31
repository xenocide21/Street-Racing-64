#include <stdio.h>
#include "bowl.h"
#include "demo.h"
#include "derby.h"
#include "extras.h"
#include "font.h"
#include "game.h"
#include "garage.h"
#include "hud.h"
#include "opx.h"
#include "pads.h"
#include "special.h"
#include "ui.h"

static const struct { const char *name, *about; float hard; uint8_t pays, bonus, rep; } BOWL[BOWL_DERBIES] = {       /* pays: tenths of BASE; bonus: for the first win, tenths of the prize; rep: tenths */
    { "OPENING NIGHT",    "WORN OUT CARS THAT HAVE NEVER SEEN A SHOP",     .1f, 10, 8, 10 },
    { "SCRAPYARD SHUFFLE", "THEY KNOW WHERE YOUR RADIATOR IS",             .4f, 15, 8, 13 },
    { "METAL MAYHEM",     "TUNED ENGINES, STRONGER FRAMES, NO MANNERS",    .7f, 22, 9, 16 },
    { "KING OF THE BOWL", "EVERYTHING IS BOLTED ON, AND IT IS ALL FOR YOU", 1, 30, 9, 22 },
};
static const int BASE[5] = { 0, 1100, 2600, 6000, 14000 };

static int cls(void) { return vehicle_class(me.cur); }
static int tier(void) { return ride_tier(me.cur, &me.ride[me.cur]); }
static uint8_t *kept(void) { return &me.derby[race_set(cls(), tier())]; }
int bowl_best(int k) { return *kept() >> 2 * k & 3; }
int bowl_won(void) { int n = 0; for (int k = 0; k < BOWL_DERBIES; k++) n += bowl_best(k) == BOWL_WON; return n; }
bool bowl_open(int k) { return !k || bowl_best(k - 1) >= BOWL_TOP; }
int bowl_wins(void) { int n = 0; for (int s = 0; s < SETS; s++) for (int k = 0; k < BOWL_DERBIES; k++) n += (me.derby[s] >> 2 * k & 3) == BOWL_WON; return n; }

void bowl_event(int k)
{
    event_t *e = &EVENTS[DUEL]; const int t = tier(); derby_event(e, cls(), t, BOWL[k].hard);
    e->name = BOWL[k].name; e->prize = BASE[t] * BOWL[k].pays / 10; e->bonus = e->prize * BOWL[k].bonus / 10; e->rep = (10 + 8 * t) * BOWL[k].rep / 10;
}

void bowl_finish(int k, int place)
{
    const int was = bowl_best(k), now = place == 1 ? BOWL_WON : place <= 3 ? BOWL_TOP : BOWL_RACED;
    if (was == BOWL_WON) game.rep = (game.rep + 2) / 4;           /* as with any race that was won before */
    game.bonus = BASE[EVENTS[DUEL].tier] * derby.car[0].kills / 20 + (now == BOWL_WON && was != BOWL_WON ? EVENTS[DUEL].bonus : 0);        /* the crowd pays for every wreck */
    if (now == BOWL_WON && !extras && me.special[SP_DERBY] < 250) me.special[SP_DERBY]++;         /* a chapter may ask for one */
    if (now > was) *kept() += (now - was) << 2 * k;
    if (now >= BOWL_TOP && was < BOWL_TOP && k + 1 < BOWL_DERBIES) sprintf(game.next_note, "%s IS OPEN NOW", BOWL[k + 1].name);
}

void bowl_screen(void)
{
    static const char *const BEST[] = { "", "RACED", "TOP 3", "WON" }; static const uint8_t STYLE[] = { S_DIM, S_WHITE, S_BLUE, S_GREEN };
    char b[80], t[24]; const color_t rust = RGBA32(255, 130, 50, 255); hud_flat(); hud_box(0, 0, 320, 240, RGBA32(6, 8, 20, 228));
    hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 18, 24, "THE RUST BOWL"); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 24, ui_money(b, me.cash));
    sprintf(b, "DERBIES FOR %s %c   WON %d OF %d", cls() == CLASS_HEAVY ? "HEAVY" : "STREET", " CBAS"[tier()], bowl_won(), BOWL_DERBIES); hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 18, 42, b);
    const int pick = game.pick; const event_t *e = &EVENTS[DUEL];
    for (int k = 0; k < BOWL_DERBIES; k++) {
        const int y = 60 + k * 28, best = bowl_best(k); const bool on = k == pick, open = bowl_open(k); bowl_event(k); HOT(16, y - 10, 158, y + 14, k, pick);
        hud_flat(); hud_box(16, y - 10, 158, y + 14, on ? RGBA32(255, 130, 50, 80) : RGBA32(30, 36, 62, 170)); if (on) hud_box(16, y - 10, 18, y + 14, rust);
        hud_text(F_SMALL, on ? S_GOLD : open ? S_WHITE : S_DIM, ALIGN_LEFT, 22, y, e->name); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 22, y + 10, open ? ui_money(t, e->prize) : "CLOSED"); hud_text(F_SMALL, STYLE[best], ALIGN_RIGHT, 155, y + 10, BEST[best]);
    }
    bowl_event(pick);
    /* what the player brings along */
    const ride_t *r = &me.ride[me.cur]; const tough_t q = derby_tough(me.cur, &game.spec, r->kit % 3, r->wide % 3, r->part[PART_SUSPENSION] / (float)MAX_LEVEL); const vehicle_t *v = &VEHICLES[me.cur];
    hud_flat(); hud_box(164, 50, 306, 158, RGBA32(20, 26, 50, 200)); ui_badge(v->make, 170, 56); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 210, 68, "YOU BRING"); hud_text(F_HEAD, S_WHITE, ALIGN_LEFT, 210, 82, v->model);
    static const char *const N[2] = { "HEALTH", "ARMOR" }; const float full[2] = { q.health / 280, q.armor / .5f };
    for (int k = 0; k < 2; k++) {
        const int y = 104 + k * 22; if (k) sprintf(b, "%d%%", (int)(q.armor * 100 + .5f)); else sprintf(b, "%d", (int)ceilf(q.health));
        hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 172, y, N[k]); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 298, y, b);
        hud_flat(); hud_box(172, y + 3, 298, y + 8, RGBA32(6, 8, 20, 255)); hud_box(172, y + 3, 172 + 126 * fminf(1, full[k]), y + 8, k ? RGBA32(90, 170, 255, 255) : RGBA32(90, 230, 110, 255));
    }
    hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 172, 148, "REPAIRS ARE FREE");
    hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 177, BOWL[pick].about); sprintf(b, "EIGHT CARS, ONE KEEPS ROLLING   WIN %s", ui_money(t, e->prize)); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 189, b);
    if (DEMO) hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 201, "THE DERBIES ARE " DEMO_SAYS);
    else if (!bowl_open(pick)) { sprintf(b, "MAKE THE TOP THREE OF %s FIRST", BOWL[pick - 1].name); hud_text(F_SMALL, S_RED, ALIGN_CENTER, 160, 201, b); }
    else if (bowl_best(pick) == BOWL_WON) hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 201, "FIRST WIN BONUS PAID");
    else { sprintf(b, "BONUS FOR YOUR FIRST WIN: %s", ui_money(t, e->bonus)); hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 201, b); }
    sprintf(b, "THE CROWD PAYS %s FOR EVERY WRECK", ui_money(t, BASE[tier()] / 20)); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 213, b);
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 228, pads_text("A: INTO THE RING    STICK: CHOOSE    B: BACK", false));
}
