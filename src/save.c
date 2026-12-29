#include <libdragon.h>
#include <string.h>
#include "race.h"
#include "extras.h"
#include "hang.h"
#include "race.h"
#include "save.h"
#include "track.h"

/* Two copies, written in turn: if the power goes during one, the other still loads. */
#define MAGIC 0x53523634
#define SAVE_VERSION 8
#define SLOT(k) (12288 + (k) * 8192)
#define MID_SLOT(k) (4096 + (k) * 4096) /* where versions 3 to 7 were. That save stays there as it was, for an older copy of the game */
#define OLD_SLOT(k) ((k) * 512)         /* where versions 1 and 2 were */

/* version 1, from when there was one car */
typedef struct {
    uint32_t magic; uint16_t version, size; uint32_t turn; int32_t cash, rep; uint16_t races, wins;
    uint8_t part[8], paint, pad[3]; float best[16]; uint8_t place[16], spare[152]; uint32_t sum;
} old_t;
_Static_assert(sizeof(old_t) == 272, "version 1 is what it is");

/* version 2: ten vehicles, before tuning */
typedef struct { uint8_t own, rest[23]; } old_ride_t;
typedef struct {
    uint32_t magic; uint16_t version, size; uint32_t turn; int32_t cash, rep; uint16_t races, wins; uint8_t cur, radio; uint16_t rewards; float rank;
    old_ride_t ride[12]; float best[16]; uint8_t place[16]; float tbest[8]; uint8_t tplace[8], spare[36]; uint32_t sum;
} old2_t;
_Static_assert(sizeof(old2_t) == 480, "and so is version 2");

typedef struct { uint8_t all[48]; } mid_ride_t;         /* a vehicle in versions 3 to 7: how today's begins */
#define HEAD uint32_t magic; uint16_t version, size; uint32_t turn; int32_t cash, rep; uint16_t races, wins; uint8_t cur, radio; uint16_t rewards; float rank

/* version 3: twelve races in the city and eight at the raceway. It was where version 4 is */
typedef struct {
    HEAD;
    mid_ride_t ride[MAX_RIDES]; float best[16]; uint8_t place[16]; float tbest[8]; uint8_t tplace[8], cash_found[8], tips_found[4], spare[52]; uint32_t sum;
} old3_t;
/* version 4: before the hillside, with room for 128 races */
typedef struct {
    HEAD;
    mid_ride_t ride[MAX_RIDES]; float best[128]; uint8_t place[128], cash_found[8], tips_found[4]; campaign_t story; settings_t set; uint8_t spare[41]; uint32_t sum;
} old4_t;
/* version 5: before the sponsors of the hillside and the airport, with room for 240 races */
typedef struct {
    HEAD;
    mid_ride_t ride[MAX_RIDES]; float best[240]; uint8_t place[240], cash_found[8], tips_found[4]; campaign_t story; settings_t set; uint8_t hill_cash[4], spare[37]; uint32_t sum;
} old5_t;
/* version 6: before the rally park, with room for 320 races. What follows them has not changed */
#define REST (offsetof(profile_t, spare) + 4 - offsetof(profile_t, cash_found))
typedef struct {
    HEAD;
    mid_ride_t ride[MAX_RIDES]; float best[320]; uint8_t place[320], rest[REST]; uint32_t sum;
} old6_t;
/* version 7: before the parts of 0.26.0. It has the races of today */
typedef struct { HEAD; mid_ride_t ride[MAX_RIDES]; float best[368]; uint8_t place[368], rest[REST]; uint32_t sum; } old7_t;
_Static_assert(sizeof(mid_ride_t) == 48 && offsetof(ride_t, style) == 48 && sizeof(old7_t) == 3948 && MAX_EVENTS == 368, "what was version 7 does not change");
_Static_assert(sizeof(old6_t) == 3708, "nor does version 6 change");
_Static_assert(sizeof(old5_t) == 3220, "and version 5 stays, too");
_Static_assert(sizeof(old4_t) == 2660 && sizeof(profile_t) <= 8192, "nor does version 4 change, and a save fits its slot");
_Static_assert(sizeof(old3_t) == 2140 && NUM_EVENTS <= MAX_EVENTS, "nor does version 3 change");

profile_t me;
static bool chip; static int slot;
static profile_t io __attribute__((aligned(16)));

static uint32_t checksum(const void *p, size_t n)
{
    const uint8_t *b = p; uint32_t s = 2166136261u;
    for (size_t k = 0; k < n; k++) s = (s ^ b[k]) * 16777619u;
    return s;
}

static bool good(const profile_t *p) { return p->version == SAVE_VERSION && p->size == sizeof *p && p->sum == checksum(p, offsetof(profile_t, sum)); }

/* results go where those races are now */
static void results(profile_t *p, const float *best, const uint8_t *place, const float *tbest, const uint8_t *tplace)
{
    for (int k = 0; k < 20; k++) { bool track = k >= 12; if (track && !tbest) break; p->best[OLD_EVENT[k]] = track ? tbest[k - 12] : best[k]; p->place[OLD_EVENT[k]] = track ? tplace[k - 12] : place[k]; }
}

/* an older save becomes one of today's; a version 1 save's car and parts are the first of the garage */
static bool convert(profile_t *p)
{
    static union { old7_t y; old6_t x; old5_t w; old4_t v; old3_t s; } all; memcpy(&all, p, sizeof all);
    #define RIDES(o) for (int k = 0; k < MAX_RIDES; k++) memcpy(&p->ride[k], &o.ride[k], sizeof o.ride[k])
    #define y all.y
    if (y.version == 7 && y.size == sizeof y && y.sum == checksum(&y, offsetof(old7_t, sum))) {
        *p = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof *p, .turn = y.turn, .cash = y.cash, .rep = y.rep, .races = y.races, .wins = y.wins, .cur = y.cur, .radio = y.radio, .rewards = y.rewards, .rank = y.rank };
        RIDES(y); memcpy(p->best, y.best, sizeof y.best); memcpy(p->place, y.place, sizeof y.place); memcpy(p->cash_found, y.rest, REST); return true;
    }
    #undef y
    #define x all.x
    if (x.version == 6 && x.size == sizeof x && x.sum == checksum(&x, offsetof(old6_t, sum))) {
        *p = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof *p, .turn = x.turn, .cash = x.cash, .rep = x.rep, .races = x.races, .wins = x.wins, .cur = x.cur, .radio = x.radio, .rewards = x.rewards, .rank = x.rank };
        RIDES(x); memcpy(p->best, x.best, sizeof x.best); memcpy(p->place, x.place, sizeof x.place); memcpy(p->cash_found, x.rest, REST); return true;
    }
    #undef x
    #define w all.w
    if (w.version == 5 && w.size == sizeof w && w.sum == checksum(&w, offsetof(old5_t, sum))) {
        *p = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof *p, .turn = w.turn, .cash = w.cash, .rep = w.rep, .races = w.races, .wins = w.wins, .cur = w.cur, .radio = w.radio, .rewards = w.rewards, .rank = w.rank, .story = w.story, .set = w.set };
        RIDES(w); memcpy(p->best, w.best, sizeof w.best); memcpy(p->place, w.place, sizeof w.place); memcpy(p->cash_found, w.cash_found, sizeof w.cash_found); memcpy(p->tips_found, w.tips_found, sizeof w.tips_found); memcpy(p->hill_cash, w.hill_cash, sizeof w.hill_cash);
        for (int e = 0; e < BOSS; e++) if (LAYOUTS[EVENTS[e].layout].drift) p->best[e] = 0;          /* these were run through the streets before, for other scores */
        p->story.deal_high = 0; return true;
    }
    #undef w
    #define v all.v
    if (v.version == 4 && v.size == sizeof v && v.sum == checksum(&v, offsetof(old4_t, sum))) {
        *p = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof *p, .turn = v.turn, .cash = v.cash, .rep = v.rep, .races = v.races, .wins = v.wins, .cur = v.cur, .radio = v.radio, .rewards = v.rewards, .rank = v.rank, .story = v.story, .set = v.set };
        RIDES(v); memcpy(p->best, v.best, sizeof v.best); memcpy(p->place, v.place, sizeof v.place); memcpy(p->cash_found, v.cash_found, sizeof v.cash_found); memcpy(p->tips_found, v.tips_found, sizeof v.tips_found); return true;
    }
    #undef v
    #define s all.s
    if (s.version == 3 && s.size == sizeof s && s.sum == checksum(&s, offsetof(old3_t, sum))) {
        *p = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof *p, .turn = s.turn, .cash = s.cash, .rep = s.rep, .races = s.races, .wins = s.wins, .cur = s.cur, .radio = s.radio, .rewards = s.rewards, .rank = s.rank };
        RIDES(s); memcpy(p->cash_found, s.cash_found, sizeof s.cash_found); memcpy(p->tips_found, s.tips_found, sizeof s.tips_found);
        results(p, s.best, s.place, s.tbest, s.tplace); return true;
    }
    #undef s
    old2_t t; memcpy(&t, p, sizeof t);
    if (t.version == 2 && t.size == sizeof t && t.sum == checksum(&t, offsetof(old2_t, sum))) {
        *p = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof *p, .turn = t.turn, .cash = t.cash, .rep = t.rep, .races = t.races, .wins = t.wins, .cur = t.cur, .radio = t.radio, .rewards = t.rewards, .rank = t.rank };
        for (int k = 0; k < 12; k++) memcpy(&p->ride[k], &t.ride[k], sizeof t.ride[k]);
        results(p, t.best, t.place, t.tbest, t.tplace);
        return true;
    }
    old_t o; memcpy(&o, p, sizeof o);
    if (o.version != 1 || o.size != sizeof o || o.sum != checksum(&o, offsetof(old_t, sum))) return false;
    *p = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof *p, .turn = o.turn, .cash = o.cash, .rep = o.rep, .races = o.races, .wins = o.wins, .rank = o.races ? 100.0f * o.wins / o.races * .6f : 0 };
    p->ride[0].own = 1; memcpy(p->ride[0].part, o.part, 6); p->ride[0].paint = o.paint;
    results(p, o.best, o.place, NULL, NULL);
    return true;
}

/* Looks for the save chip by writing to it with the CPU. With the kernel running, libdragon then sleeps until the cartridge
 * bus raises an interrupt, which only happens after a DMA: on hardware, and in emulators that time the bus (ares), it never
 * wakes up. So this runs before kernel_init, and leaves the bus idle. */
void save_detect(void)
{
    sram_init(); chip = sram_detect() >= SLOT(2);
    hang_load(chip);
    while (*(volatile uint32_t *)0xA4600010 & 3) { }
}

bool save_load(void)
{
    bool found = false, now = false; memset(&me, 0, sizeof me); slot = 0;
    for (int k = 0; k < 2 && chip; k++) {
        sram_read(&io, SLOT(k), sizeof io);
        if (io.magic != MAGIC || !good(&io)) continue;
        if (!found || io.turn > me.turn) { me = io; slot = k ^ 1; found = now = true; }
    }
    /* none in this version's place: is there one from before? The newer of two copies counts */
    for (int k = 0; k < 4 && chip && !(k == 2 && found); k++) {
        sram_read(&io, k < 2 ? MID_SLOT(k) : OLD_SLOT(k - 2), sizeof(old7_t));
        if (!now && io.magic == MAGIC && convert(&io) && (!found || io.turn > me.turn)) { me = io; found = true; }
    }
    if (!found) me = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof me };
    me.ride[0].own = 1; if (me.cur >= NUM_VEHICLES || !me.ride[me.cur].own) me.cur = 0;
    for (int v = 0; v < NUM_VEHICLES; v++) for (int k = 0; k < NUM_PARTS; k++) if (me.ride[v].part[k] > MAX_LEVEL) me.ride[v].part[k] = MAX_LEVEL;
    return found;
}

void save_new(void) { const settings_t set = me.set; const uint32_t turn = me.turn; me = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof me, .turn = turn, .set = set }; me.ride[0].own = 1; }

static profile_t real; static bool quick;
void save_quick(bool on)
{
    if (on == quick) return;
    const settings_t set = me.set; if (on) { real = me; save_new(); } else me = real;
    me.set = set; quick = on;
}

bool save_store(void)
{
    if (extras) return false;           /* the save is of the player's own game */
    if (quick) { const settings_t set = me.set; if (!memcmp(&real.set, &set, sizeof set)) return true; profile_t now = me; me = real; me.set = set; quick = false; bool ok = save_store(); real = me; me = now; quick = true; return ok; }      /* only the settings */
    if (!chip) return false;
    me.turn++; me.sum = checksum(&me, offsetof(profile_t, sum)); io = me;
    sram_write(&io, SLOT(slot), sizeof io); slot ^= 1;
    return true;
}
