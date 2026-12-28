#include "chapters.h"
#include "contest.h"
#include "track.h"

const uint8_t DEAL_PAYS[SET_SPONSORS] = { 20, 25, 25, 30 };

const chapter_t CHAPTER[CHAPTERS] = {
    { "NEW IN TOWN", "SIDE STREET KIDS", "JINX", { "SPARK", "ECHO" },
      { "ONE TIRED TENSHI AND NO NAME. THE SIDE STREET KIDS", "RUN THE BLOCKS AROUND YOUR GARAGE.", "SHOW THEM SOMEBODY NEW IS HERE." }, "THAT THING STILL RUNS? PROVE IT.",
      { "JINX HANDS YOU A ROLL OF BILLS AND LAUGHS.", "\"NOT BAD. BUT CAN YOU GO SIDEWAYS?", "THERE IS SOMEBODY YOU SHOULD MEET.\"" },
      { { GOAL_WIN, 1, "WIN A SPRINT", OF(RT_SPRINT) }, { GOAL_WIN, 1, "WIN A CIRCUIT", OF(RT_CIRCUIT) }, { GOAL_LEVELS, 3, "FIT 3 LEVELS OF PARTS AT REDLINE" }, { GOAL_DUEL, 1, "BEAT A RIVAL IN THE TRAFFIC" }, { GOAL_SPECIAL, 1, "WIN ANY SPECIAL EVENT" } },
      0, TIER_C, RT_SPRINT, 6, { { 5, 4 }, { 2, 4 }, { 2, 2 }, { 4, 2 }, { 4, 1 }, { 6, 1 } }, .hard = .55f, .pick = 0, .cash = 2500, .rep = 25 },
    { "SIDEWAYS", "THE SLIPSTREAM CLUB", "KIRA", { "TAO", "MIKO" },
      { "THE SLIPSTREAM CLUB DOES NOT CARE HOW FAST YOU ARE.", "THEY CARE HOW YOU LOOK GETTING THERE.", "SPONSORS ARE WATCHING TOO." }, "SMOKE FIRST, TALK LATER.",
      { "KIRA THROWS YOU A SET OF KEYS.", "\"TIER B. IT WAS TOO EASY FOR ME ANYWAY.", "THE ROYALS WILL WANT TO SEE IT.\"" },
      { { GOAL_WIN, 2, "WIN 2 DRIFT EVENTS", OF(RT_DRIFT) }, { GOAL_LOOKS, 25, "REACH 25 LOOKS" }, { GOAL_DEAL, 1, "SIGN A SPONSOR AND WIN FOR THEM" }, { GOAL_DUEL, 2, "BEAT 2 RIVALS IN THE TRAFFIC" }, { GOAL_SPECIAL, 1, "WIN A CAR SHOW", SP_SHOW + 1 } },
      0, TIER_C, RT_DRIFT, 8, { { 2, 1 }, { 2, 3 }, { 3, 3 }, { 3, 2 }, { 4, 2 }, { 4, 4 }, { 5, 4 }, { 5, 5 } }, .layout = LAYOUT_NIGHT_SHIFT, .hard = .7f, .cash = 4000, .rep = 35, .slip = { V_ARASHI, V_YAMA } },
    { "QUARTER MILE", "REDLINE ROYALS", "COLT", { "DUKE", "TORCH" },
      { "FOR THE ROYALS A RACE LASTS TWELVE SECONDS", "AND THE REST IS EXCUSES.", "BRING POWER, AND SHIFT LIKE YOU MEAN IT." }, "BLINK AND YOU MISS ME.",
      { "COLT STARES AT THE LIGHTS LONG AFTER THE RACE.", "\"FINE. STRAIGHT LINES ARE YOURS.", "TRY IT WITH THREE TONS UNDER YOU.\"" },
      { { GOAL_WIN, 2, "WIN 2 DRAG RACES IN TIER B OR UP", OF(RT_DRAG), 0, TIER_B }, { GOAL_PERF, 165, "REACH 165 PERFORMANCE" }, { GOAL_DEAL, 1, "SIGN A SPONSOR AND WIN FOR THEM" }, { GOAL_DUEL, 2, "BEAT 2 RIVALS IN THE TRAFFIC" }, { GOAL_SPECIAL, 1, "DOWN THE HILLSIDE: WIN A DRIFT OR DIE", SP_DOWNHILL + 1 } },
      0, TIER_B, RT_DRAG, 2, { { 2, 6 }, { 2, 0 } }, .hard = .8f, .pick = 0, .cash = 8000, .rep = 45, .looks = 15 },
    { "BIG IRON", "THE HAULERS", "BRUNO", { "ANVIL", "BERTHA" },
      { "THE HAULERS OWN THE DOCKS, THE DEPOTS", "AND EVERYTHING OVER TWO TONS.", "THEY DO NOT RACE CARS. FIND SOMETHING HEAVY." }, "YOU WILL NEED A BIGGER TRUCK.",
      { "BRUNO CRUSHES YOUR HAND IN HIS.", "\"YOU DRIVE LIKE A FREIGHT TRAIN, FRIEND.", "THE ITALIANS AT THE RACEWAY WILL HATE YOU.\"" },
      { { GOAL_OWN_HEAVY, 1, "OWN AN SUV OR A MEDIUM TRUCK" }, { GOAL_WIN, 4, "WIN 4 HEAVY RACES", OF_ANY, CLASS_HEAVY }, { GOAL_STEREO, 2, "FIT A SUBWOOFER AT BASSLINE" }, { GOAL_DEAL, 1, "SIGN A SPONSOR AND WIN FOR THEM" }, { GOAL_SPECIAL, 1, "WIN A DIRT RALLY", SP_RALLY + 1 } },
      CLASS_HEAVY, TIER_B, RT_CIRCUIT, 4, { { 3, 1 }, { 5, 1 }, { 5, 3 }, { 3, 3 } }, .laps = 2, .hard = .6f, .pick = 0, .cash = 12000, .rep = 50, .looks = 15 },
    { "LAP RECORD", "SCUDERIA NOVE", "ENZA", { "MARCO", "LUCA" },
      { "SCUDERIA NOVE LIVES AT THE RACEWAY AND COUNTS", "IN HUNDREDTHS. A LAP NEEDS IT ALL: ENGINE,", "TYRES, BRAKES, SUSPENSION, AND A CLEAN LINE." }, "THE STOPWATCH DOES NOT LIE.",
      { "ENZA RUNS THE NUMBERS TWICE, THEN SIGNS", "OVER THE SPARE CAR. \"IT IS TIER A.", "PLEASE, DO NOT EMBARRASS IT.\"" },
      { { GOAL_WIN, 4, "WIN 4 CIRCUITS IN TIER B OR UP", OF(RT_CIRCUIT), 0, TIER_B }, { GOAL_ALL, 2, "FIT ALL 8 PARTS AT LEVEL 2 OR UP" }, { GOAL_RANK, 60, "REACH A DRIVER RANK OF 60" }, { GOAL_DEAL, 1, "SIGN A SPONSOR AND WIN FOR THEM" }, { GOAL_SPECIAL, 1, "WIN AN AUTOCROSS", SP_CONES + 1 } },
      0, TIER_B, RT_CIRCUIT, .layout = LAYOUT_HILL, .laps = 2, .hard = .8f, .pick = 4, .cash = 15000, .rep = 60, .slip = { V_RONIN, V_KURIER }, .looks = 25 },
    { "SHOWTIME", "VELVET SMOKE", "KAI", { "SUKI", "LUX" },
      { "VELVET SMOKE SELLS OUT THE RACEWAY EVERY WEEK.", "NEON, CHROME, BASS, AND TYRES THAT LAST ONE NIGHT.", "TO GET ON THEIR BILL YOU MUST BE A SHOW YOURSELF." }, "MAKE THEM SCREAM, OR GO HOME.",
      { "THE CROWD IS CHANTING YOUR NAME.", "KAI TURNS THE MUSIC DOWN. \"SOMEBODY ELSE HEARD IT.", "SHE ONLY COMES OUT AFTER MIDNIGHT.\"" },
      { { GOAL_LOOKS, 90, "REACH 90 LOOKS" }, { GOAL_STEREO, 3, "FIT A SHOW SYSTEM AT BASSLINE" }, { GOAL_WIN, 2, "WIN 2 DRIFT EVENTS IN TIER A OR UP", OF(RT_DRIFT), 0, TIER_A }, { GOAL_DUEL, 3, "BEAT 3 RIVALS IN THE TRAFFIC" }, { GOAL_DEAL, 1, "SIGN A SPONSOR AND WIN FOR THEM" }, { GOAL_SPECIAL, 1, "AT THE LIGHTS: WIN A QUARTER MILE TEST", SP_STRIP + 1 } },
      0, TIER_A, RT_DRIFT, .layout = LAYOUT_SWITCHBACK, .laps = 1, .hard = .8f, .cash = 30000, .rep = 70, .looks = 50 },
    { "AFTER MIDNIGHT", "THE NIGHT RING", "RAVEN", { "GHOST", "SABLE" },
      { "NOBODY HAS PASSED RAVEN ON THE RING ROAD", "SINCE IT WAS BUILT. NO LIGHTS, NO CROWD, NO RULES.", "THE KEYS TO HER OWN CAR HANG ON THE MIRROR." }, "KEEP MY TAIL LIGHTS IN SIGHT. TRY.",
      { "RAVEN PARKS, GETS OUT, AND WALKS HOME.", "THE KEYS ARE ON THE SEAT. TIER S.", "ONLY ONE DRIVER IN THIS CITY IS LEFT." },
      { { GOAL_PLUS, 1, "BUILD AN A+ VEHICLE" }, { GOAL_WIN, 3, "WIN 3 SPRINTS IN TIER A OR UP", OF(RT_SPRINT), 0, TIER_A }, { GOAL_WIN, 2, "WIN 2 DRAG RACES IN TIER A OR UP", OF(RT_DRAG), 0, TIER_A }, { GOAL_RANK, 72, "REACH A DRIVER RANK OF 72" }, { GOAL_DEAL, 1, "SIGN A SPONSOR AND WIN FOR THEM" }, { GOAL_SPECIAL, 1, "ON THE HIGHWAY: WIN A SPEED RUN", SP_SPEED + 1 } },
      0, TIER_A, RT_SPRINT, 5, { { 0, 4 }, { 0, 0 }, { 6, 0 }, { 6, 5 }, { 2, 5 } }, .hard = .9f, .pick = 4, .cash = 50000, .rep = 80, .slip = { V_RAIJIN, V_IRONSIDE }, .looks = 50 },
    { "NINE YEARS", "THE CROWN", "ONYX", { "ZERO", "VEGA" },
      { "ONYX HAS HELD THIS CITY FOR NINE YEARS.", "THREE LAPS OF THE GRAND PRIX COURSE, ONE CROWN.", "COME WITH THE BEST YOU CAN BUILD." }, "NINE YEARS. YOU ARE JUST TONIGHT.",
      { "THREE LAPS LATER THE RACEWAY IS SILENT. THEN IT ROARS.", "ONYX SETS THE CROWN ON YOUR HOOD.", "THE CITY IS YOURS." },
      { { GOAL_WIN, 4, "WIN 4 RACES IN TIER S", OF_ANY, 0, TIER_S }, { GOAL_ALL, 3, "FIT ALL 8 PARTS AT LEVEL 3" }, { GOAL_LOOKS, 100, "REACH 100 LOOKS" }, { GOAL_RANK, 80, "REACH A DRIVER RANK OF 80" }, { GOAL_DEAL, 1, "SIGN A SPONSOR AND WIN FOR THEM" }, { GOAL_SPECIAL, 1, "AT THE STREET CUP: WIN ANY CUP", SP_CUP + 1 } },
      0, TIER_S, RT_CIRCUIT, .layout = LAYOUT_GRAND_PRIX, .laps = 3, .hard = 1, .pick = 2, .cash = 250000, .rep = 120, .looks = 60 },
};

void race_boss(int chapter, int cls, int tier, bool again)
{
    static const short DRIFT[5] = { 0, 1800, 2100, 2650, 3150 }; static const int AGAIN[5] = { 0, 2000, 5000, 12000, 32000 };
    const chapter_t *c = &CHAPTER[chapter]; event_t *e = &EVENTS[BOSS];
    *e = (event_t){ .name = c->crew, .rival = { c->boss, "", "" }, .type = c->type, .cls = cls, .tier = tier, .n = c->n, .prize = again ? AGAIN[tier] : c->cash, .hard = c->hard, .rep = again ? 10 : c->rep, .laps = c->laps, .layout = c->layout };
    for (int k = 0; k < 8; k++) { e->at[k][0] = c->at[k][0]; e->at[k][1] = c->at[k][1]; }
    e->veh[0] = race_vehicle(cls, tier, c->pick);
    if (c->type == RT_DRIFT) {        /* the mates have a go too */
        float t = DRIFT[tier] * (c->layout && !LAYOUTS[c->layout].drift ? 2.4f : 1) * (cls == CLASS_HEAVY ? .85f : 1); static const float SHARE[3] = { 1, .7f, .4f };
        for (int k = 0; k < 3; k++) { e->target[k] = (int)(t * SHARE[k] / 50 + .5f) * 50; e->rival[k] = k ? c->mate[k - 1] : c->boss; }
    }
}

void boss_spot(int chapter, float *x, float *z, float *h)
{
    /* those who race at the raceway wait down the road from its gate */
    const int l = CHAPTER[chapter].layout; if (l && !LAYOUTS[l].drift) { *x = 374; *z = 46; *h = 3.14159f; return; }
    const event_t was = EVENTS[BOSS]; race_boss(chapter, CLASS_STREET, TIER_C, false); race_start_spot(BOSS, x, z, h); EVENTS[BOSS] = was;
}
