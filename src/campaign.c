#include <string.h>
#include "campaign.h"
#include "demo.h"
#include "contest.h"
#include "game.h"
#include "hud.h"
#include "track.h"
#include "ui.h"

static campaign_t *const at = &me.story;
static uint8_t news;            /* goals the player has not been told of, one bit each */
static int slip = -1, slip_cash;        /* what the last boss lost to the player */

int campaign_chapter(void) { return at->chapter < CHAPTERS ? at->chapter : CHAPTERS - 1; }
bool campaign_won(void) { return at->chapter >= CHAPTERS; }

static bool counts(const goal_t *g, int e) { return e != BOSS && e != DUEL && g->types >> EVENTS[e].type & 1 && (!g->cls || EVENTS[e].cls == g->cls) && EVENTS[e].tier >= g->tier; }

static int have(const goal_t *g)
{
    const ride_t *r = &me.ride[me.cur]; int n = 0, low = MAX_LEVEL;
    switch (g->kind) {
    case GOAL_WIN: for (int e = 0; e < NUM_EVENTS; e++) if (counts(g, e) && *place_of(e) == 1) n++; return n;
    case GOAL_DUEL: return at->duels;
    case GOAL_DEAL: return campaign_deal_done();
    case GOAL_LEVELS: for (int k = 0; k < NUM_PARTS; k++) n += r->part[k]; return n;
    case GOAL_ALL: for (int k = 0; k < NUM_PARTS; k++) if (r->part[k] < low) low = r->part[k]; return low;
    case GOAL_LOOKS: return score_looks(r);
    case GOAL_PERF: return game_perf();
    case GOAL_RANK: return me.rank;
    case GOAL_STEREO: return r->stereo;
    case GOAL_OWN_HEAVY: for (int v = 0; v < NUM_VEHICLES; v++) if (me.ride[v].own && vehicle_class(v) == CLASS_HEAVY) n = 1; return n;
    case GOAL_PLUS: { carspec_t s = ride_spec(me.cur, r); bool plus; return tier_of(me.cur, &s, &plus) >= TIER_A && plus; }
    case GOAL_SPECIAL: if (g->types) return me.special[g->types - 1]; for (int k = 0; k < SP_KINDS; k++) n += me.special[k]; return n;
    default: return 0;
    }
}

unsigned campaign_wants(void)
{
    unsigned want = 0; if (campaign_won() || at->unseen) return 0;
    for (int k = 0; k < GOALS; k++) { const goal_t *g = &CHAPTER[at->chapter].goal[k]; if (g->kind == GOAL_SPECIAL && !(at->done >> k & 1) && g->types && g->types != SP_CUP + 1) want |= 1u << (g->types - 1); }
    return want;
}

bool campaign_goal(int k, int *now)
{
    const goal_t *g = &CHAPTER[campaign_chapter()].goal[k]; bool done = campaign_won() || at->done >> k & 1;
    int n = done ? g->n : have(g); if (now) *now = n < g->n ? n : g->n;
    return done;
}

int campaign_needs(venue_t v) { if (DEMO && (v == ON_HILLS || v == AT_RALLY || v == AT_AIRPORT)) return NOT_IN_DEMO; return v == ON_HILLS || v == AT_RALLY ? 2 : v == AT_AIRPORT ? 5 : 0; }
bool campaign_open(venue_t v) { return at->chapter >= campaign_needs(v); }

/* A goal can always be met with what the player drives: while it asks for more wins than there are open races left to win,
 * the next ones open early, those that need the least rep first. They stay open until they are won. Races in areas that are still closed do not count. */
bool campaign_opens(int e)
{
    if (campaign_won() || e == SPECIAL || e == BOSS || e == DUEL || *place_of(e) == 1 || !campaign_open(race_venue(e))) return false;
    for (int k = 0; k < GOALS; k++) {
        const goal_t *g = &CHAPTER[at->chapter].goal[k]; if (g->kind != GOAL_WIN || at->done >> k & 1 || !counts(g, e)) continue;
        int before = 0;         /* races left to win that open sooner than this one */
        for (int o = 0; o < NUM_EVENTS; o++) if (o != e && EVENTS[o].cls == EVENTS[e].cls && EVENTS[o].tier == EVENTS[e].tier && counts(g, o) && *place_of(o) != 1 && campaign_open(race_venue(o)) && (EVENTS[o].need < EVENTS[e].need || (EVENTS[o].need == EVENTS[e].need && o < e))) before++;
        if (before < g->n - have(g)) return true;
    }
    return false;
}

int campaign_goals(int *done)
{
    int n = 0, d = 0; for (int k = 0; k < GOALS; k++) if (CHAPTER[campaign_chapter()].goal[k].kind) { n++; d += campaign_goal(k, NULL); }
    if (done) *done = d;
    return n;
}

/* a goal that was met stays met, whatever the player drives next */
void campaign_check(void)
{
    if (campaign_won()) return;
    for (int k = 0; k < GOALS; k++) { const goal_t *g = &CHAPTER[at->chapter].goal[k]; if (g->kind && !(at->done >> k & 1) && have(g) >= g->n) { at->done |= 1 << k; news |= 1 << k; } }
}

bool campaign_news(char *note)
{
    if (at->unseen) return false;       /* the chapter's opening comes first, and shows them */
    for (int k = 0; k < GOALS; k++) if (news >> k & 1) { news &= ~(1 << k); sprintf(note, "DONE: %s", CHAPTER[campaign_chapter()].goal[k].text); return true; }
    return false;
}

bool campaign_boss(void) { if (DEMO && at->chapter) return false; int done, n = campaign_goals(&done); return done == n; }
bool campaign_boss_takes(int cls, int tier) { const chapter_t *c = &CHAPTER[campaign_chapter()]; return (!c->cls || c->cls == cls) && tier >= c->tier; }

void campaign_duel(unsigned seed)
{
    if (campaign_won()) return;
    const chapter_t *c = &CHAPTER[at->chapter]; EVENTS[DUEL].rival[0] = c->mate[seed >> 9 & 1];
}
void campaign_duel_won(void) { if (at->duels < 250) at->duels++; }

static int signed_for(void) { return at->deal | at->deal_high << 8; }          /* and one more */
int campaign_deal(void) { return signed_for() && !campaign_deal_done() ? signed_for() - 1 : -1; }
bool campaign_deal_done(void) { return at->paid; }
int campaign_deal_pays(int e) { int v = EVENTS[e].prize * DEAL_PAYS[(e - (e >= HILL_SPONSOR ? HILL_SPONSOR : TRACK_EVENT)) % SET_SPONSORS] / 10; return v - v % 100; }
bool campaign_sign(int e)
{
    if (at->paid || score_looks(&me.ride[me.cur]) < CHAPTER[campaign_chapter()].looks) return false;
    const int to = signed_for() == e + 1 ? 0 : e + 1; at->deal = to & 255; at->deal_high = to >> 8; return true;
}
int campaign_deal_won(int e)
{
    if (campaign_deal() != e) return 0;
    at->paid = 1; return campaign_deal_pays(e) - EVENTS[e].prize;
}

int campaign_beaten(void)
{
    const chapter_t *c = &CHAPTER[at->chapter]; slip = -1; slip_cash = 0;
    int v = c->slip[vehicle_class(me.cur) == CLASS_HEAVY];
    if (v && me.ride[v].own) { slip_cash = VEHICLES[v].price / 2; me.cash += slip_cash; }       /* has one: the boss buys it back */
    else if (v) { me.ride[v] = shop_fresh(v); slip = v; }
    *at = (campaign_t){ .chapter = at->chapter + 1, .unseen = 1 }; news = 0;
    if (campaign_won()) at->unseen = 0;
    return slip;
}

bool campaign_intro_due(void) { if (DEMO && at->chapter) return false; return at->unseen || (!at->chapter && !at->met); }
void campaign_intro_seen(void) { at->unseen = 0; at->met = 1; news = 0; }        /* its page showed what was done already */

/* ---------------------------------------------------------------- the pages */
static sprite_t *crews; void campaign_forget(void) { if (crews) sprite_free(crews); crews = NULL; }
static void emblem(int which, float x, float y)
{
    if (!crews) { if (!hud_room(40 << 10)) return; crews = sprite_load("rom:/gfx/crews.sprite"); }
    rdpq_set_mode_standard(); rdpq_mode_alphacompare(100);
    rdpq_sprite_blit(crews, x, y, &(rdpq_blitparms_t){ .s0 = which % 4 * 64, .t0 = which / 4 * 64, .width = 64, .height = 64 });
}

static const char *boss_race(const chapter_t *c)
{
    static const char *const T[] = { "SPRINT", "CIRCUIT", "DRAG", "DRIFT" }; static char b[64];
    sprintf(b, "%s: %s%s%s%s", c->boss, T[c->type], !c->layout ? "" : LAYOUTS[c->layout].drift ? " AT PARK 64" : " AT THE RACEWAY", c->cls == CLASS_HEAVY ? ", HEAVY" : "", c->tier == TIER_S ? ", TIER S" : c->tier == TIER_A ? ", TIER A OR UP" : c->tier == TIER_B ? ", TIER B OR UP" : ""); return b;
}

void campaign_draw(int page)
{
    if (DEMO && page == PAGE_DEMO) { demo_draw(); return; }
    char b[96], m[24]; const bool out = page == PAGE_OUTRO; int ch = out ? at->chapter - 1 : campaign_chapter(); if (ch < 0) ch = 0;
    const chapter_t *c = &CHAPTER[ch]; const color_t gold = { 255, 206, 70, 255 };
    hud_flat(); hud_box(0, 0, 320, 240, RGBA32(6, 8, 20, 232)); hud_box(0, 90, 320, 91, gold);
    emblem(ch, 18, 18);
    sprintf(b, "CHAPTER %d OF %d", ch + 1, CHAPTERS); hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 94, 28, b);
    hud_text(F_BIG, S_GOLD, ALIGN_LEFT, 94, 52, c->title);
    hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 94, 68, c->crew); sprintf(b, "BOSS: %s", c->boss); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 94, 79, out || campaign_won() ? "BEATEN" : b);
    for (int k = 0; k < 3; k++) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 104 + k * 10, out || campaign_won() ? c->outro[k] : c->intro[k]);
    if (out) {
        sprintf(b, "+%s   +%d REP", ui_money(m, c->cash), game.rep); hud_text(F_HEAD, S_GREEN, ALIGN_CENTER, 160, 152, b);
        if (slip >= 0) { ui_badge(VEHICLES[slip].make, 144, 160); sprintf(b, "%s %s IS YOURS. IT IS IN YOUR GARAGE", MAKE_NAME[VEHICLES[slip].make], VEHICLES[slip].model); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 204, b); }
        else if (slip_cash) { sprintf(b, "YOU HAVE ONE LIKE IT: %s INSTEAD", ui_money(m, slip_cash)); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 176, b); }
        if (campaign_won()) { hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 178, "KING OF THE CITY"); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 192, "EVERY RACE, VEHICLE AND PART STAYS OPEN."); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 202, "ONYX WILL ALWAYS WANT ANOTHER GO."); }
        for (venue_t a = IN_CITY; a <= AT_AIRPORT; a++) if (campaign_needs(a) == at->chapter) { hud_text(F_HEAD, S_BLUE, ALIGN_CENTER, 160, 217, a == ON_HILLS ? "THE HILLSIDE IS OPEN: OVER THE BRIDGE" : "THE AIRPORT IS OPEN: OFF THE HIGHWAY"); }
        hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 230, "A: CONTINUE"); return;
    }
    for (int k = 0, y = 141; k < GOALS && c->goal[k].kind; k++, y += c->goal[5].kind ? 10 : 12) {
        const goal_t *g = &c->goal[k]; int now; bool done = campaign_goal(k, &now);
        hud_flat(); hud_box(24, y - 7, 32, y + 1, done ? RGBA32(90, 230, 120, 255) : RGBA32(74, 84, 122, 255)); if (!done) hud_box(25, y - 6, 31, y, RGBA32(6, 8, 20, 255));
        hud_text(F_SMALL, done ? S_GREEN : S_WHITE, ALIGN_LEFT, 38, y, g->text);
        if (done) sprintf(b, "DONE"); else sprintf(b, "%d/%d", now, g->n);
        hud_text(F_SMALL, done ? S_GREEN : S_BLUE, ALIGN_RIGHT, 296, y, b);
    }
    hud_text(F_SMALL, campaign_boss() ? S_GOLD : S_DIM, ALIGN_LEFT, 24, 203, boss_race(c));
    int v = c->slip[vehicle_class(me.cur) == CLASS_HEAVY];
    if (campaign_won()) sprintf(b, "ALL %d CHAPTERS WON", CHAPTERS); else sprintf(b, "WIN %s%s%s", ui_money(m, c->cash), v ? " AND THE " : "", v ? VEHICLES[v].model : "");
    hud_text(F_SMALL, S_GREEN, ALIGN_LEFT, 24, 213, b);
    if (!campaign_won()) for (venue_t a = IN_CITY; a <= AT_AIRPORT; a++) if (campaign_needs(a) == ch + 1) hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 296, 213, a == ON_HILLS ? "OPENS THE HILLSIDE" : "OPENS THE AIRPORT");
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 230, page == PAGE_INTRO ? "A: START THE CHAPTER" : campaign_boss() && !campaign_won() ? "A: SHOW ME THE WAY TO THE BOSS    B: BACK" : "B: BACK");
}
