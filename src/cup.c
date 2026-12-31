#include <math.h>
#include <stdio.h>
#include <string.h>
#include "campaign.h"
#include "cup.h"
#include "demo.h"
#include "extras.h"
#include "font.h"
#include "game.h"
#include "garage.h"
#include "hud.h"
#include "pads.h"
#include "sound.h"
#include "track.h"
#include "ui.h"

cup_t cup;
static const struct { const char *name; uint8_t pays, rep; color_t color; } CUP[CUP_CUPS] = {       /* tenths of BASE, and of the rep a tier gives */
    { "BRONZE CUP", 26, 20, { 222, 146, 84, 255 } }, { "SILVER CUP", 45, 34, { 200, 212, 230, 255 } }, { "GOLD CUP", 75, 55, { 255, 206, 70, 255 } } };
#define FIRST_WIN 8                     /* what the first win of a cup adds, tenths of its prize */
static const int BASE[5] = { 0, 1100, 2600, 6000, 14000 };
static const int8_t POINTS[RACERS] = { 10, 5, -2, -5 }; static const uint8_t SHARE[RACERS] = { 10, 5, 2, 0 };
static const char *const PLACE[] = { "", "1ST", "2ND", "3RD", "4TH" }, *const KIND[] = { [RT_SPRINT] = "SPRINT", [RT_CIRCUIT] = "CIRCUIT", [RT_DRAG] = "DRAG", [RT_DRIFT] = "DRIFT" };
static const char *const WHERE[] = { [IN_CITY] = "CITY", [AT_RACEWAY] = "RACEWAY", [ON_HILLS] = "HILLSIDE", [ON_HIGHWAY] = "HIGHWAY", [AT_AIRPORT] = "AIRPORT", [AT_DRIFT] = "DRIFT GROUNDS" };

const char *cup_name(int c) { return CUP[c].name; }
static int best_in(int set, int c) { return me.cups[set] >> 2 * c & 3; }
static int set_of(int v) { return race_set(vehicle_class(v), ride_tier(v, &me.ride[v])); }
static bool open_in(int set, int c) { return !c || best_in(set, c - 1) >= CUP_SECOND; }
static int won_in(int set) { int n = 0; for (int c = 0; c < CUP_CUPS; c++) n += best_in(set, c) == CUP_WON; return n; }
int cup_won(void) { return won_in(set_of(me.cur)); }
int cup_wins(void) { int n = 0; for (int s = 0; s < SETS; s++) n += won_in(s); return n; }
static void keep(int c, int best) { uint8_t *k = &me.cups[race_set(cup.plan.cls, cup.plan.tier)]; const int was = *k >> 2 * c & 3; if (best > was) *k += (best - was) << 2 * c; }
static int prize(int tier, int c) { return BASE[tier] * CUP[c].pays / 10; }
static int bonus(int tier, int c) { return prize(tier, c) * FIRST_WIN / 10 / 100 * 100; }

/* ---------------------------------------------------------------- the list */
static int veh;                 /* the vehicle on show, which would be entered */
static cup_plan_t plan;         /* and the races of the cup on show */

/* A cup that was won has other races the next time; until then it stays the same, so that one can learn it */
static void look(void)
{
    const int cls = vehicle_class(veh), tier = ride_tier(veh, &me.ride[veh]), set = race_set(cls, tier), c = game.pick; unsigned open = 0;
    for (venue_t v = IN_CITY; v <= AT_AIRPORT; v++) if (campaign_open(v)) open |= 1u << v;
    cup_plan(&plan, cls, tier, c, 1 + set * 31 + c * 7 + (best_in(set, c) == CUP_WON ? me.special[SP_CUP] * 101 : 0), open);
}
/* the first one that is not won yet */
static void next_one(void) { const int set = set_of(veh); game.pick = 0; while (game.pick < CUP_CUPS - 1 && best_in(set, game.pick) == CUP_WON) game.pick++; if (!open_in(set, game.pick)) game.pick--; }

void cup_open(void) { veh = me.cur; next_one(); look(); }

cup_does_t cup_step(joypad_buttons_t p, int dx, int dy)
{
    if (dy && game.pick + dy >= 0 && game.pick + dy < CUP_CUPS) { game.pick += dy; look(); sound_play(SND_MOVE); }
    if (dx) { const int was = veh; do veh = (veh + dx + NUM_VEHICLES) % NUM_VEHICLES; while (!me.ride[veh].own); if (veh != was) { next_one(); look(); sound_play(SND_MOVE); } }
    if (p.b || p.start) { sound_play(SND_MOVE); return CUP_LEAVE; }
    if (!p.a) return CUP_STAY;
    if (DEMO) { demo_ask(ASK_CUP); return CUP_STAY; }
    if (!open_in(set_of(veh), game.pick)) { sound_play(SND_NO); return CUP_STAY; }
    sound_play(SND_CHECK); cup = (cup_t){ .on = true, .plan = plan, .veh = veh, .order = { 0, 1, 2, 3 } }; return CUP_ENTER;
}

void cup_screen(void)
{
    static const char *const BEST[] = { "", "RACED", "2ND", "WON" }; static const uint8_t STYLE[] = { S_DIM, S_WHITE, S_BLUE, S_GREEN };
    char b[96], t[24]; const int set = set_of(veh), tier = plan.tier, pick = game.pick; int own = 0, nth = 0; for (int v = 0; v < NUM_VEHICLES; v++) if (me.ride[v].own) { own++; nth += v <= veh; }
    hud_flat(); hud_box(0, 0, 320, 240, RGBA32(6, 8, 20, 228));
    hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 18, 24, "THE STREET CUP"); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 24, ui_money(b, me.cash));
    /* what is entered */
    hud_flat(); hud_box(16, 31, 306, 46, RGBA32(30, 36, 62, 170)); sprintf(b, own > 1 ? "<  %s  >" : "%s", VEHICLES[veh].model); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 22, 41, b); HOT_PRESS(16, 31, 50, 46, PRESS_LEFT); HOT_PRESS(50, 31, 130, 46, PRESS_RIGHT);
    sprintf(b, "%s %s", plan.cls == CLASS_HEAVY ? "HEAVY" : "STREET", ride_tier_name(veh, &me.ride[veh])); hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 172, 41, b);
    if (own > 1) sprintf(b, "VEHICLE %d OF %d", nth, own); else strcpy(b, "YOUR ENTRY"); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 300, 41, b);
    for (int c = 0; c < CUP_CUPS; c++) {
        const int y = 64 + c * 28, best = best_in(set, c); const bool on = c == pick, open = open_in(set, c); const color_t q = CUP[c].color; HOT(16, y - 10, 148, y + 14, c, pick);
        hud_flat(); hud_box(16, y - 10, 148, y + 14, on ? RGBA32(q.r, q.g, q.b, 70) : RGBA32(30, 36, 62, 170)); hud_box(16, y - 10, on ? 20 : 18, y + 14, q);
        hud_text(F_SMALL, on ? S_GOLD : open ? S_WHITE : S_DIM, ALIGN_LEFT, 25, y, CUP[c].name); hud_text(F_SMALL, STYLE[best], ALIGN_RIGHT, 144, y, BEST[best]);
        sprintf(b, "%d RACES", (const int[]){ 3, 4, 5 }[c]); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 25, y + 10, open ? b : "CLOSED"); if (open) hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 144, y + 10, ui_money(t, prize(tier, c)));
    }
    sprintf(b, "WON %d OF %d CUPS", cup_wins(), SETS * CUP_CUPS); hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 18, 150, b);
    /* its races */
    hud_flat(); hud_box(154, 54, 306, 162, RGBA32(20, 26, 50, 200));
    for (int r = 0; r < plan.races; r++) {
        const int e = plan.race[r], y = 65 + r * 21; sprintf(b, "%d", r + 1); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 160, y, b); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 172, y, EVENTS[e].name);
        sprintf(b, "%s, %s", KIND[EVENTS[e].type], WHERE[race_venue(e)]); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 172, y + 9, b);
    }
    sprintf(b, "AGAINST %s, %s AND %s", plan.rival[0], plan.rival[1], plan.rival[2]); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 177, b);
    sprintf(b, "1ST %+d   2ND %+d   3RD %+d   4TH %+d POINTS", POINTS[0], POINTS[1], POINTS[2], POINTS[3]); hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 189, b);
    sprintf(b, "MOST POINTS TAKES THE CUP AND %s", ui_money(t, prize(tier, pick))); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 201, b);
    if (DEMO) hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 213, "THE STREET CUP IS " DEMO_SAYS);
    else if (!open_in(set, pick)) { sprintf(b, "COME FIRST OR SECOND IN THE %s", CUP[pick - 1].name); hud_text(F_SMALL, S_RED, ALIGN_CENTER, 160, 213, b); }
    else if (best_in(set, pick) == CUP_WON) hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 213, "YOU HOLD THIS CUP. OTHER RACES THIS TIME");
    else { sprintf(b, "BONUS FOR YOUR FIRST WIN: %s", ui_money(t, bonus(tier, pick))); hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 213, b); }
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 228, pads_text(own > 1 ? "A: ENTER   STICK: CUP AND VEHICLE   B: BACK" : "A: ENTER    STICK: CHOOSE    B: BACK", false));
}

/* ---------------------------------------------------------------- the races */
void cup_next(void)
{
    if (!cup.round && me.cur != cup.veh) { me.cur = cup.veh; game_changed(); }         /* it is what the player drives from now on */
    cup_race(&cup.plan, cup.round);
}

static bool ahead(int a, int b) { return cup.points[a] > cup.points[b] || (cup.points[a] == cup.points[b] && cup.got[a] > cup.got[b]); }        /* level on points: the latest race decides, and nobody is level in that */

void cup_finish(void)
{
    board_t row[RACERS]; const int rows = race_board(row); int place = 0; cup.came = race.r[0].place; cup.got[0] = POINTS[cup.came - 1];
    for (int q = 0; q < rows; q++) {
        if (!row[q].k) continue;
        if (++place == cup.came) place++;           /* the player's */
        for (int k = 0; k < RACERS - 1; k++) if (row[q].name == cup.plan.rival[k]) cup.got[k + 1] = POINTS[place - 1];
    }
    for (int k = 0; k < RACERS; k++) { cup.points[k] += cup.got[k]; cup.order[k] = k; }
    for (int a = 0; a < RACERS - 1; a++) for (int b = a + 1; b < RACERS; b++) if (ahead(cup.order[b], cup.order[a])) { const int q = cup.order[a]; cup.order[a] = cup.order[b]; cup.order[b] = q; }
    for (int k = 0; k < RACERS; k++) if (!cup.order[k]) cup.place = k + 1;
    game.prize = game.rep = game.bonus = 0; cup.over = ++cup.round >= cup.plan.races; if (!cup.over) return;
    /* the cup is decided */
    const int c = cup.plan.cup, tier = cup.plan.tier, set = race_set(cup.plan.cls, tier), was = best_in(set, c), share = SHARE[cup.place - 1];
    game.prize = prize(tier, c) * share / 10; game.rep = (10 + 8 * tier) * CUP[c].rep / 10 * share / 10 * (1 + score_looks(&me.ride[me.cur]) / 200.0f) + .5f;
    if (was == CUP_WON) game.rep = (game.rep + 2) / 4;           /* as with any race that was won before */
    if (cup.place == 1) { if (was != CUP_WON) game.bonus = bonus(tier, c); if (!extras && me.special[SP_CUP] < 250) me.special[SP_CUP]++; }
    keep(c, cup.place == 1 ? CUP_WON : cup.place == 2 ? CUP_SECOND : CUP_RACED);
    cup.opened = c + 1 < CUP_CUPS && was < CUP_SECOND && cup.place <= 2; if (cup.opened) sprintf(game.next_note, "THE %s IS OPEN NOW", CUP[c + 1].name);
}

void cup_left(void) { keep(cup.plan.cup, CUP_RACED); game.saved = save_store(); }

void cup_results(void)
{
    static const char *const TITLE[] = { "", "THE CUP IS YOURS!", "2ND IN THE CUP", "3RD IN THE CUP", "4TH IN THE CUP" };
    char b[96], m[24]; const int races = cup.plan.races; const color_t gold = { 255, 206, 70, 255 }, q = CUP[cup.plan.cup].color; const bool new = game.shown > .7f;          /* the points of this race go on top a moment later */
    hud_flat(); hud_box(42, 34, 278, 212, RGBA32(6, 8, 20, 225)); hud_box(42, 34, 278, 36, q);
    if (cup.over) hud_text(F_BIG, cup.place == 1 ? S_GOLD : S_WHITE, ALIGN_CENTER, 160, 60, TITLE[cup.place]); else hud_text(F_BIG, cup.came == 1 ? S_GOLD : S_WHITE, ALIGN_CENTER, 160, 60, cup.came == 1 ? "YOU WIN!" : PLACE[cup.came]);
    sprintf(b, cup.over ? "%s: ALL %d RACES DONE" : "%s: RACE %d OF %d", CUP[cup.plan.cup].name, cup.round, races); hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 73, b); hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 84, EVENTS[race.event].name);
    hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 208, 98, "THIS RACE"); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 264, 98, "POINTS");
    for (int k = 0; k < RACERS; k++) {
        const int who = cup.order[k], y = 112 + k * 13, st = who ? S_WHITE : S_GOLD; if (!who) { hud_flat(); hud_box(50, y - 9, 270, y + 3, RGBA32(gold.r, gold.g, gold.b, 45)); }
        hud_text(F_SMALL, st, ALIGN_LEFT, 56, y, PLACE[k + 1]); hud_text(F_SMALL, st, ALIGN_LEFT, 84, y, who ? cup.plan.rival[who - 1] : "YOU");
        sprintf(b, "%+d", cup.got[who]); hud_text(F_SMALL, cup.got[who] > 0 ? S_GREEN : S_RED, ALIGN_RIGHT, 208, y, b); sprintf(b, "%d", cup.points[who] - (new ? 0 : cup.got[who])); hud_text(F_SMALL, st, ALIGN_RIGHT, 264, y, b);
    }
    if (cup.over) {
        if (game.prize) { sprintf(b, "%s   +%d REP", ui_money(m, (game.prize + game.bonus) * fminf(1, game.shown * .8f)), game.rep); hud_text(F_HEAD, S_GREEN, ALIGN_CENTER, 160, 172, b); } else hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 170, "NO PRIZE FOR FOURTH PLACE");
        if (game.bonus) hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 184, "FIRST WIN BONUS INCLUDED");
        if (cup.opened) hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 194, game.next_note);
    } else {
        const event_t *e = &EVENTS[cup.plan.race[cup.round]]; sprintf(b, cup.round + 1 == races ? "THE LAST RACE: %s, %s" : "NEXT: %s, %s", KIND[e->type], WHERE[race_venue(cup.plan.race[cup.round])]); hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 172, b); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 184, e->name);
    }
    if (game.shown > 1) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 206, !game.saved ? "NOT SAVED: NO SAVE CHIP    A: CONTINUE" : cup.over ? "A: CONTINUE" : "A: NEXT RACE");
}
