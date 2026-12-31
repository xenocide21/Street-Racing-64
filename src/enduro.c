#include <stdio.h>
#include "enduro.h"
#include "campaign.h"
#include "font.h"
#include "game.h"
#include "garage.h"
#include "hud.h"
#include "pads.h"
#include "pits.h"
#include "track.h"
#include "ui.h"

int enduro_event(int k) { return ENDURO_EVENT + game.set * SET_ENDURO + k; }
int enduro_minutes(int k) { return k ? 10 : 5; }

void enduro_screen(void)
{
    static const char *const PLACE[] = { "", "1ST", "2ND", "3RD", "4TH" };
    char b[80], t[24], c[24]; const color_t gold = RGBA32(255, 206, 70, 255); hud_flat(); hud_box(0, 0, 320, 240, RGBA32(6, 8, 20, 228));
    hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 18, 24, "THE SPEEDWAY"); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 24, ui_money(b, me.cash));
    const int pick = game.pick; sprintf(b, "RACES FOR %s", race_rule(enduro_event(0))); hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 18, 42, b);
    for (int k = 0; k < SET_ENDURO; k++) {
        const int id = enduro_event(k), place = *place_of(id), y = 60 + k * 28; const event_t *e = &EVENTS[id]; const bool on = k == pick, open = game_may_enter(id); HOT(16, y - 10, 158, y + 14, k, pick);
        hud_flat(); hud_box(16, y - 10, 158, y + 14, on ? RGBA32(255, 206, 70, 70) : RGBA32(30, 36, 62, 170)); if (on) hud_box(16, y - 10, 18, y + 14, gold);
        hud_text(F_SMALL, on ? S_GOLD : open ? S_WHITE : S_DIM, ALIGN_LEFT, 22, y, e->name); if (open) sprintf(b, "%d LAPS   %s", e->laps, ui_money(t, e->prize)); else sprintf(b, "OPENS AT %d REP", e->need);
        hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 22, y + 10, b); if (place) hud_text(F_SMALL, place == 1 ? S_GREEN : S_BLUE, ALIGN_RIGHT, 155, y + 10, PLACE[place]);
    }
    /* how it works, for who has never made a stop */
    static const char *const HOW[] = { "TIRES AND FUEL RUN DOWN.", "YOUR CREW CALLS YOU IN.", "THE PIT LANE IS ON THE LEFT", "OF THE STRAIGHT. STOP AT THE", "GOLD LIGHT." };
    hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 18, 118, "PIT STOPS"); for (int k = 0; k < 5; k++) hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 18, 129 + k * 9, HOW[k]);
    const int id = enduro_event(pick); const event_t *e = &EVENTS[id]; const layout_t *l = &LAYOUTS[e->layout];
    hud_flat(); hud_box(168, 35, 306, 162, RGBA32(20, 26, 50, 200)); ui_layout(e->layout, 237, 98, .178f); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 237, 46, l->name);
    sprintf(b, "%d LAPS, ABOUT %d MINUTES   WIN %s", e->laps, enduro_minutes(pick), ui_money(t, e->prize)); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 180, b);
    if (me.rep < e->need && !campaign_opens(id)) { sprintf(b, "OPENS AT %d REP. YOU HAVE %ld", e->need, (long)me.rep); hud_text(F_SMALL, S_RED, ALIGN_CENTER, 160, 192, b); }
    else if (*place_of(id) == 1) { sprintf(b, "SPONSOR BONUS PAID   BEST %s", ui_clock(c, *best_of(id))); hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 192, b); }
    else { sprintf(b, "SPONSOR BONUS FOR YOUR FIRST WIN: %s", ui_money(t, e->bonus)); hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 192, b); }
    hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 206, "THE BANKS HOLD YOU, BUT SLIDING EATS YOUR TIRES");
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 228, pads_text("A: RACE    STICK: CHOOSE    B: BACK", false));
}
