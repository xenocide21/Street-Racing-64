#include <libdragon.h>
#include <math.h>
#include <string.h>
#include "derby_show.h"
#include "game.h"
#include "save.h"
#include "shop.h"
#include "sound.h"
#include "city.h"

static look_t looks[DERBY_CARS], worn[DERBY_CARS];
static float chance(void) { return (rand() & 1023) * (1 / 1024.0f); }
static float health(const derby_car_t *q) { return q->hp / q->t.health; }

void derby_dress_up(void)
{
    const ride_t *r = &me.ride[me.cur]; derby_dress(0, r->kit % 3, r->wide % 3, r->part[PART_SUSPENSION]);
    for (int k = 1; k < DERBY_CARS; k++) { look_random(&looks[k], derby.seed + k * 977, EVENTS[race.event].tier > 2 ? 3 : EVENTS[race.event].tier); looks[k].neon.a = 0; derby_dress(k, looks[k].kit, looks[k].wide, 0); }
}

/* paint gets scratched and sooty, what was hit is pushed in, and a car that is out sits on broken axles */
void derby_worn(drawcar_t *d, int k)
{
    const derby_car_t *q = &derby.car[k]; const float bad = 1 - health(q), dull = 1 - .52f * bad; look_t *l = &worn[k]; *l = *d->look;
    #define DULL(c) c = RGBA32(c.r * dull + 26 * bad, c.g * dull + 20 * bad, c.b * dull + 16 * bad, 255)
    DULL(l->paint); DULL(l->paint2); d->look = l;
    d->crush_front = .26f * q->front; d->crush_rear = .26f * q->rear;
    d->roll += .055f * q->bent; d->pitch += .035f * (q->front - q->rear); d->lift -= .05f * bad;
    if (q->out) { d->camber = .30f; d->lift -= .07f; d->dark = true; d->brake = false; } else if (q->front > .75f) d->dark = true;
}

int derby_cars(drawcar_t *to)
{
    for (int k = 1; k < DERBY_CARS; k++) {
        const derby_car_t *q = &derby.car[k]; const car_t *c = q->c; drawcar_t *d = &to[k - 1];
        *d = (drawcar_t){ .veh = q->veh, .look = &looks[k], .x = c->x, .y = c->y, .z = c->z, .h = c->h, .pitch = c->pitch, .roll = c->roll, .tpitch = c->tpitch, .troll = c->troll, .steer = c->steer, .spin_f = c->spin_f, .spin_r = c->spin_r,
                          .brake = q->in.brake > 0 || q->in.handbrake, .nitro = c->nitro_on, .beam = q->out ? 0 : .3f };
        car_flipped(c, &d->x, &d->y, &d->z, &d->troll); derby_worn(d, k);
    }
    return DERBY_CARS - 1;
}

void derby_effects(float dt)
{
    static float due[DERBY_CARS]; const car_t *me_ = derby.car[0].c;
    for (int k = 0; k < DERBY_CARS; k++) {
        const derby_car_t *q = &derby.car[k]; const car_t *c = q->c; const float left = health(q), s = sinf(c->h), o = cosf(c->h), dx = c->x - me_->x, dz = c->z - me_->z, far = dx * dx + dz * dz;
        /* tyres throw up dirt; the player's do that in main.c */
        if (k && far < 45 * 45 && c->speed > 5 && chance() < dt * (3 + 10 * c->slip) * rstats.detail) fx_smoke(c->x - s * 1.6f, c->y + .1f, c->z - o * 1.6f, c->vx * .2f, .7f, c->vz * .2f, .55f, .8f, RGBA32(172, 132, 94, 130));
        /* the radiator goes at half health, black smoke at a quarter, and a car that is out burns for a while */
        const float since = q->out ? race.clock - q->out : 0, rate = q->out ? since < 9 ? 7 : since < 40 ? 1.6f : 0 : left < .25f ? 6 : left < .5f ? 3 : 0;
        if ((due[k] += dt * rate * rstats.detail) > 1) {
            due[k] = 0; const int g = q->out || left < .25f ? 34 : 190; const float n = q->now.nose * .72f, a = chance() - .5f;
            fx_smoke(c->x + s * n + o * a, c->y + .85f, c->z + o * n - s * a, c->vx * .35f + a, 1.3f, c->vz * .35f, .42f, 1.1f, RGBA32(g, g, g + 6, q->out ? 190 : 150));
            if (q->out ? since < 9 : left < .12f) fx_smoke(c->x + s * n - o * a, c->y + .75f, c->z + o * n + s * a, c->vx * .5f, 1.6f, c->vz * .5f, .34f, .34f, RGBA32(255, 150, 50, 255));
        }
    }
    for (int h = 0; h < derby.hits; h++) {
        const derby_hit_t *q = &derby.hit[h]; const float dx = q->x - me_->x, dz = q->z - me_->z, far = sqrtf(dx * dx + dz * dz); if (q->power < 3 || far > 55) continue;
        const int n = q->b < 0 ? 1 : 1 + (int)fminf(5, q->power * .35f);
        for (int k = 0; k < n; k++) { const float a = chance() * 6.28f, v = 2 + chance() * q->power * .5f; fx_smoke(q->x, q->y + .2f, q->z, sinf(a) * v, 1.5f + 3 * chance(), cosf(a) * v, k & 1 ? .13f : .08f, .30f + .25f * chance(), k & 1 ? RGBA32(70, 66, 74, 255) : RGBA32(255, 205, 100, 255)); }
        if (q->a && q->b && q->b > 0) sound_crash(q->power, far);
    }
}

/* ---------------------------------------------------------------- on the screen */
static color_t shade(float left) { return left > .5f ? RGBA32(90, 230, 110, 255) : left > .25f ? RGBA32(255, 196, 50, 255) : RGBA32(255, 70, 60, 255); }
static void bar(float x, float y, float wide, float high, float left)
{
    hud_box(x - 1, y - 1, x + wide + 1, y + high + 1, RGBA32(8, 10, 24, 200)); if (left > 0) hud_box(x, y, x + fmaxf(1, wide * left), y + high, shade(left));
}
static const char *NTH[] = { "", "1ST", "2ND", "3RD", "4TH", "5TH", "6TH", "7TH", "8TH" };

void derby_info(void)
{
    char b[64]; const derby_car_t *p = &derby.car[0];
    /* over each car that still runs, what is left of it; a name over the nearest one ahead */
    int who = -1; float best = 26; float at[DERBY_CARS][2]; bool seen[DERBY_CARS] = { false };
    for (int k = 1; k < DERBY_CARS; k++) {
        const derby_car_t *q = &derby.car[k]; float far; if (q->out || !render_spot(q->c->x, q->c->y + 2.0f, q->c->z, &at[k][0], &at[k][1], &far) || far > 60) continue;
        if (at[k][0] < 24 || at[k][0] > 296 || at[k][1] < 60 || at[k][1] > 150) continue;
        seen[k] = true; if (far < best) { best = far; who = k; }
    }
    hud_flat(); for (int k = 1; k < DERBY_CARS; k++) if (seen[k]) bar((int)at[k][0] - 11, (int)at[k][1], 22, 3, health(&derby.car[k]));
    if (who > 0) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, (int)CLAMP(at[who][0], 20 + 3 * strlen(derby.car[who].name), 300 - 3 * strlen(derby.car[who].name)), (int)at[who][1] - 4, derby.car[who].name);

    sprintf(b, "%d", derby.left); hud_text(F_BIG, S_GOLD, ALIGN_LEFT, 18, 34, b); hud_text(F_HEAD, S_DIM, ALIGN_LEFT, 33, 34, "LEFT");
    if (p->kills && race.state != RACE_DONE) { sprintf(b, "WRECKED BY YOU: %d", p->kills); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 18, 46, b); }
    const int d = fmaxf(0, race.clock) * 10; sprintf(b, "%d:%02d.%d", d / 600, d / 10 % 60, d % 10); hud_text(F_HEAD, S_WHITE, ALIGN_RIGHT, 302, 28, b);

    const float left = health(p); hud_flat(); bar(97, 213, 124, 7, left);
    sprintf(b, "HEALTH %d", (int)ceilf(p->hp)); hud_text(F_SMALL, left > .25f ? S_WHITE : S_RED, ALIGN_LEFT, 97, 209, b); sprintf(b, "ARMOR %d%%", (int)(p->t.armor * 100 + .5f)); hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 221, 209, b);

    /* news: who is out, for a moment */
    static int told; static float until; if (derby.nfell < told) told = derby.nfell; if (derby.nfell > told) { told = derby.nfell; until = race.clock + 2.6f; }
    if (race.state == RACE_GRID) {
        const int n = ceilf(-race.clock); until = -9; if (n > 3) { hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 58, EVENTS[race.event].name); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 70, "THE LAST CAR ROLLING WINS"); } else { sprintf(b, "%d", n); hud_text(F_BIG, S_GOLD, ALIGN_CENTER, 160, 70, b); }
    } else if (race.state == RACE_DONE) {
        if (p->out) {
            hud_text(F_BIG, S_RED, ALIGN_CENTER, 160, 58, p->late ? "DISQUALIFIED" : "WRECKED!");
            if (p->late) sprintf(b, "NO HIT FOR %d SECONDS", (int)DERBY_LATE); else if (p->last > 0) sprintf(b, "BY %s", derby.car[p->last].name); else strcpy(b, "BY YOUR OWN DRIVING"); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 70, b);
        }
        else hud_text(F_BIG, S_GOLD, ALIGN_CENTER, 160, 58, "LAST CAR ROLLING!");
    } else if (race.clock < 1) hud_text(F_BIG, S_GREEN, ALIGN_CENTER, 160, 70, "WRECK THEM!");
    else if (p->quiet > DERBY_WARN && !p->out) { sprintf(b, "HIT SOMEBODY! %d", (int)ceilf(DERBY_LATE - p->quiet)); hud_text(F_HEAD, S_RED, ALIGN_CENTER, 160, 58, b); }
    else if (told && race.clock < until) {
        const derby_car_t *q = &derby.car[derby.fell[told - 1]];
        if (q->late) sprintf(b, "%s: OUT FOR HIDING", q->name); else if (q->last == 0) sprintf(b, "YOU WRECKED %s", q->name); else if (q->last > 0) sprintf(b, "%s WRECKED %s", derby.car[q->last].name, q == p ? "YOU" : q->name); else sprintf(b, "%s IS OUT", q->name);
        hud_text(F_SMALL, q->last == 0 && !q->late ? S_GREEN : S_GOLD, ALIGN_CENTER, 160, 70, b);
    }
}

void derby_results(void)
{
    /* those who still run first, then the others, last out first */
    int order[DERBY_CARS], n = 0; for (int k = 0; k < DERBY_CARS; k++) if (!derby.car[k].out) order[n++] = k; for (int k = derby.nfell; k-- > 0; ) order[n++] = derby.fell[k];
    char b[64]; for (int x = 156; x < 280; x += 114) hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, x, 88, "WRECKS");
    for (int q = 0; q < DERBY_CARS; q++) {
        const derby_car_t *r = &derby.car[order[q]]; const int x = q < 4 ? 50 : 164, y = 99 + q % 4 * 12, st = order[q] ? S_WHITE : S_GOLD; const bool runs = !r->out && derby.left > 1;
        hud_text(F_SMALL, st, ALIGN_LEFT, x, y, runs ? "--" : NTH[q + 1]); hud_text(F_SMALL, st, ALIGN_LEFT, x + 22, y, r->name);
        if (r->kills) { sprintf(b, "%d", r->kills); hud_text(F_SMALL, S_RED, ALIGN_RIGHT, x + 106, y, b); }
    }
}
