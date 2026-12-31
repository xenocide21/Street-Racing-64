/* What the chapter 1 demo does not have, and the page that says so. The rules are asked for in the game's own files (src/demo.h). */
#include <emscripten.h>
#include <libdragon.h>
#include "campaign.h"
#include "demo.h"
#include "game.h"
#include "hud.h"
#include "sound.h"

bool demo_locked(int e)
{
    if (e == DUEL && EVENTS[e].type != RT_DERBY) return false;
    if (e == SPECIAL) return false;
    if (e == BOSS) return campaign_chapter() > 0;
    const venue_t v = race_venue(e); return (v != IN_CITY && v != ON_HIGHWAY) || EVENTS[e].tier != TIER_C;
}

bool demo_place(int k)
{
    if (k == RACEWAY || k == DERBY_PLACE || k == CUP_PLACE || k == BRIDGE) return true;
    return places[k].event >= 0 && k != SPECIAL_PLACE && race_venue(places[k].event) == AT_DRIFT;
}

static const struct { const char *title, *say[3]; } PAGE[] = {
    [ASK_GAME]    = { "THE FULL GAME", { "ALL EIGHT CHAPTERS, FIVE AREAS AND THIRTY VEHICLES,", "MORE THAN 300 RACES, DERBIES, RALLIES AND CUPS,", "AND UP TO FOUR PLAYERS WITH NETCART." } },
    [ASK_PARTS]   = { "MORE POWER", { "THE DEMO FITS THE FIRST LEVEL OF EVERY PART.", "LEVELS TWO AND THREE, AND THE TIERS THEY LIFT", "YOUR VEHICLE INTO, ARE IN THE FULL GAME." } },
    [ASK_CARS]    = { "TIERS B, A AND S", { "THE DEMO SELLS EVERY VEHICLE OF TIER C.", "THE QUICK ONES, AND THE ONE EVERYBODY STARES AT,", "ARE IN THE FULL GAME." } },
    [ASK_LOOKS]   = { "MORE STYLE", { "THE DEMO HAS THE FIRST CHOICE OF EACH.", "WIDE BODIES, COLOUR SHIFT AND SHOW SYSTEMS", "ARE IN THE FULL GAME." } },
    [ASK_RACEWAY] = { "SR64 RACEWAY", { "SEVEN LAYOUTS, SPONSORS WITH A BONUS FOR YOUR", "FIRST WIN, AND A DEAL IN EVERY CHAPTER.", "THE GATES OPEN IN THE FULL GAME." } },
    [ASK_BOWL]    = { "THE RUST BOWL", { "EIGHT CARS IN A RING OF MUD.", "THE LAST ONE ROLLING WINS.", "THE DERBIES ARE IN THE FULL GAME." } },
    [ASK_CUP]     = { "THE STREET CUP", { "THREE TO FIVE RACES, ONE TABLE OF POINTS,", "AND A TROPHY FOR EVERY CLASS AND TIER.", "THE CUPS ARE IN THE FULL GAME." } },
    [ASK_DRIFT]   = { "DRIFT EVENTS", { "A PARKING GARAGE, A STADIUM AND A CONTAINER YARD,", "ALL MADE FOR GOING SIDEWAYS.", "THEY ARE IN THE FULL GAME." } },
    [ASK_QUICK]   = { "QUICKPLAY", { "THE DEMO HAS THE RACES OF TIER C", "IN THE CITY AND ON THE HIGHWAY.", "EVERY OTHER RACE IS IN THE FULL GAME." } },
    [ASK_END]     = { "CHAPTER 1 IS YOURS", { "KIRA AND THE SLIPSTREAM CLUB ARE WAITING,", "AND BEHIND THEM SIX MORE CREWS. THE STORY", "GOES ON IN THE FULL GAME." } },
};
static ask_t asked; static gmode_t back; static bool seen; static int under, shown;

/* The page around the picture lays a real link over the button, so it can be clicked; A opens it from here. */
EM_JS(void, js_offer, (int on), { Module.offer(!!on); });
EM_JS(void, js_download, (void), { Module.download(); });

void demo_ask(ask_t what) { asked = what; shown = 0; if (game.mode != G_STORY || game.page != PAGE_DEMO) back = game.mode; if (back == G_FRONT) under = game.page; game.mode = G_STORY; game.page = PAGE_DEMO; sound_play(SND_CHECK); }

bool demo_step(bool a, bool b)
{
    if (shown < 15) return false;          /* whoever hurries through the pages does not mean this button */
    if (a) { sound_play(SND_CHECK); js_download(); return false; }
    if (!b) return false;
    sound_play(SND_MOVE); game.mode = back; if (back == G_FRONT) game.page = under; return true;
}

void demo_draw(void)
{
    static sprite_t *logo; if (!logo) logo = sprite_load("rom:/gfx/logo.sprite");
    const color_t gold = { 255, 206, 70, 255 }; const bool end = asked == ASK_END; seen = true; shown++;
    hud_flat(); hud_box(0, 0, 320, 240, RGBA32(6, 8, 20, 236)); hud_box(0, 90, 320, 91, gold);
    rdpq_set_mode_standard(); rdpq_mode_alphacompare(40); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_sprite_blit(logo, 160 - logo->width * .3f, 12, &(rdpq_blitparms_t){ .scale_x = .6f, .scale_y = .6f });
    hud_text(F_BIG, S_GOLD, ALIGN_CENTER, 160, 116, PAGE[asked].title);
    for (int k = 0; k < 3; k++) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 134 + k * 11, PAGE[asked].say[k]);
    hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 173, "THE SAVE FILE BUTTON TAKES YOUR PROGRESS WITH YOU");
    hud_flat(); hud_box(74, 183, 246, 205, gold); hud_box(75, 184, 245, 204, RGBA32(120, 60, 10, 255)); hud_text(F_HEAD, S_WHITE, ALIGN_CENTER, 160, 199, "GET THE FULL GAME");
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 226, end ? "A: GET IT    B: KEEP DRIVING HERE" : "A: GET IT    B: BACK");
}

void demo_frame(void) { static bool was; if (seen != was) js_offer(was = seen); seen = false; }
