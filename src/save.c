#include <libdragon.h>
#include <string.h>
#include "save.h"

/* Two copies, written in turn: if the power goes during one, the other still loads. */
#define MAGIC 0x53523634
#define SAVE_VERSION 3
#define SLOT(k) (4096 + (k) * 4096)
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

/* a version 1 save: its car and parts are now the first of the garage */
static bool convert(profile_t *p)
{
    old2_t t; memcpy(&t, p, sizeof t);
    if (t.version == 2 && t.size == sizeof t && t.sum == checksum(&t, offsetof(old2_t, sum))) {
        *p = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof *p, .turn = t.turn, .cash = t.cash, .rep = t.rep, .races = t.races, .wins = t.wins, .cur = t.cur, .radio = t.radio, .rewards = t.rewards, .rank = t.rank };
        for (int k = 0; k < 12; k++) memcpy(&p->ride[k], &t.ride[k], sizeof t.ride[k]);
        memcpy(p->best, t.best, sizeof t.best); memcpy(p->place, t.place, sizeof t.place); memcpy(p->tbest, t.tbest, sizeof t.tbest); memcpy(p->tplace, t.tplace, sizeof t.tplace);
        return true;
    }
    old_t o; memcpy(&o, p, sizeof o);
    if (o.version != 1 || o.size != sizeof o || o.sum != checksum(&o, offsetof(old_t, sum))) return false;
    *p = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof *p, .turn = o.turn, .cash = o.cash, .rep = o.rep, .races = o.races, .wins = o.wins, .rank = o.races ? 100.0f * o.wins / o.races * .6f : 0 };
    p->ride[0].own = 1; memcpy(p->ride[0].part, o.part, 6); p->ride[0].paint = o.paint;
    memcpy(p->best, o.best, sizeof p->best); memcpy(p->place, o.place, sizeof p->place);
    return true;
}

bool save_load(void)
{
    sram_init(); chip = sram_detect() >= SLOT(2);
    bool found = false; memset(&me, 0, sizeof me); slot = 0;
    for (int k = 0; k < 2 && chip; k++) {
        sram_read(&io, SLOT(k), sizeof io);
        if (io.magic != MAGIC || !good(&io)) continue;
        if (!found || io.turn > me.turn) { me = io; slot = k ^ 1; found = true; }
    }
    /* none in this version's place: is there one from before? */
    for (int k = 0; k < 2 && chip && !found; k++) {
        static profile_t best; static bool any;
        sram_read(&io, OLD_SLOT(k), sizeof io);
        if (io.magic == MAGIC && convert(&io) && (!any || io.turn > best.turn)) { best = io; any = true; }
        if (k == 1 && any) { me = best; found = true; }
    }
    if (!found) me = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof me };
    me.ride[0].own = 1; if (me.cur >= NUM_VEHICLES || !me.ride[me.cur].own) me.cur = 0;
    for (int v = 0; v < NUM_VEHICLES; v++) for (int k = 0; k < NUM_PARTS; k++) if (me.ride[v].part[k] > MAX_LEVEL) me.ride[v].part[k] = MAX_LEVEL;
    return found;
}

bool save_store(void)
{
    if (!chip) return false;
    me.turn++; me.sum = checksum(&me, offsetof(profile_t, sum)); io = me;
    sram_write(&io, SLOT(slot), sizeof io); slot ^= 1;
    return true;
}
