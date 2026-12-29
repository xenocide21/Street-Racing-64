/* Does every older save still load, with all that was in it?
 *   cc -O1 -w -Itools/pc -Isrc tools/check_saves.c src/contest.c src/derby.c src/pits.c src/race.c src/traffic.c src/streets.c src/track.c src/roads.c src/car.c src/garage.c src/tune.c src/chapters.c -lm -o /tmp/check_saves && /tmp/check_saves
 * Writes a save of each version 1 to 7 as that version laid it out, into both of its places, with the newer one first or second, and compares
 * what src/save.c makes of it, before and after it was stored and loaded again. The older save must be left as it was. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
static uint8_t chip_ram[32768];
static void sram_init(void) { }
static int sram_detect(void) { return sizeof chip_ram; }
static void sram_read(void *to, int at, int n) { if (at < 0 || at + n > (int)sizeof chip_ram) { printf("reads outside the chip\n"); exit(1); } memcpy(to, chip_ram + at, n); }
static void sram_write(const void *from, int at, int n) { if (at < 0 || at + n > (int)sizeof chip_ram) { printf("writes outside the chip\n"); exit(1); } memcpy(chip_ram + at, from, n); }

uint8_t hang_seen; void hang_load(bool c) { } unsigned extras; void look_random(void) { }
#include "../src/save.c"

static int wrong; static void must(bool ok, int version, const char *what) { if (!ok) { printf("version %d: %s\n", version, what); wrong++; } }
#define FILL(o, ver) memset(&o, 0, sizeof o); for (size_t q = 0; q < sizeof o; q++) ((uint8_t *)&o)[q] = 1 + (q * 7 + ver) % 3; o.magic = MAGIC; o.version = ver; o.size = sizeof o; o.cash = 1000 * ver + 7; o.rep = 100 * ver + 3; o.races = 40 + ver; o.wins = 20 + ver
#define SEAL(o, t) (o.turn = t, o.sum = checksum(&o, offsetof(typeof(o), sum)))
#define SAME(o) must(me.cash == o.cash && me.rep == o.rep && me.races == o.races && me.wins == o.wins, ver, "money, rep or races are lost")
#define PUT(o, at, gap) for (int first = 0; first < 2; first++)  { memset(chip_ram, 0, sizeof chip_ram); o.cash -= 5; SEAL(o, 10); memcpy(chip_ram + (at) + (first ? gap : 0), &o, sizeof o); o.cash += 5; SEAL(o, 11); memcpy(chip_ram + (at) + (first ? 0 : gap), &o, sizeof o); \
    uint8_t old[32768]; memcpy(old, chip_ram, sizeof old); must(save_load(), ver, "is not found"); test(&o, ver); for (int turn = 0; turn < 3; turn++) { me.cash += 1; me.ride[3].hydro = 2; save_store(); me.cash -= 1; const profile_t had = me; must(save_load() && me.ride[3].hydro == 2 && me.cash == had.cash + 1, ver, "is not stored again"); me.cash -= 1; test(&o, ver); } \
    must(!memcmp(old, chip_ram, 12288), ver, "the older save was touched"); }
#define RIDES_SAME(o, n, len) for (int k = 0; k < n; k++) { must(!memcmp((uint8_t *)&me.ride[k] + 1, (uint8_t *)&o->ride[k] + 1, (len) - 1), ver, "a vehicle has changed"); static const uint8_t none[24]; ride_t r = me.ride[k]; if (k == 3) r.hydro = 0; must(!memcmp((uint8_t *)&r + 48, none, 24), ver, "a vehicle has parts nobody bought"); }

static void t7(old7_t *o, int ver) { SAME((*o)); RIDES_SAME(o, MAX_RIDES, 48); must(!memcmp(me.best, o->best, sizeof o->best) && !memcmp(me.place, o->place, sizeof o->place) && !memcmp(me.cash_found, o->rest, REST) && me.cur == o->cur && me.rank == o->rank && me.rewards == o->rewards && me.radio == o->radio, ver, "results"); }
static void t6(old6_t *o, int ver) { SAME((*o)); RIDES_SAME(o, MAX_RIDES, 48); must(!memcmp(me.best, o->best, sizeof o->best) && !memcmp(me.place, o->place, sizeof o->place) && !memcmp(me.cash_found, o->rest, REST) && me.cur == o->cur, ver, "results"); }
static void t5(old5_t *o, int ver) { SAME((*o)); RIDES_SAME(o, MAX_RIDES, 48); must(!memcmp(me.place, o->place, sizeof o->place) && !memcmp(me.cash_found, o->cash_found, 8) && !memcmp(me.tips_found, o->tips_found, 4) && !memcmp(&me.story, &o->story, sizeof o->story - 1) && !memcmp(&me.set, &o->set, sizeof o->set) && !memcmp(me.hill_cash, o->hill_cash, 4), ver, "results"); }
static void t4(old4_t *o, int ver) { SAME((*o)); RIDES_SAME(o, MAX_RIDES, 48); must(!memcmp(me.best, o->best, sizeof o->best) && !memcmp(me.place, o->place, sizeof o->place) && !memcmp(me.cash_found, o->cash_found, 8) && !memcmp(&me.set, &o->set, sizeof o->set), ver, "results"); }
static void t3(old3_t *o, int ver) { SAME((*o)); RIDES_SAME(o, MAX_RIDES, 48); must(!memcmp(me.cash_found, o->cash_found, 8) && me.place[OLD_EVENT[3]] == o->place[3] && me.place[OLD_EVENT[14]] == o->tplace[2], ver, "results"); }
static void t2(old2_t *o, int ver) { SAME((*o)); RIDES_SAME(o, 12, 24); must(me.place[OLD_EVENT[3]] == o->place[3] && me.place[OLD_EVENT[14]] == o->tplace[2], ver, "results"); }
static void t1(old_t *o, int ver) { SAME((*o)); must(!memcmp(me.ride[0].part, o->part, 6) && me.ride[0].paint == o->paint && me.place[OLD_EVENT[3]] == o->place[3], ver, "results"); }
int main(void)
{
    chip = true; int ver;
    #define RUN(type, v, test_, at, gap) { type o; ver = v; FILL(o, v); void (*test)(type *, int) = test_; PUT(o, at, gap) }
    old7_t a; (void)a;
    { old7_t o; ver = 7; FILL(o, 7); o.cur = 3; for (int k = 0; k < MAX_RIDES; k++) o.ride[k].all[0] = 1; void (*test)(old7_t *, int) = t7; PUT(o, 4096, 4096) }
    { old6_t o; ver = 6; FILL(o, 6); o.cur = 3; for (int k = 0; k < MAX_RIDES; k++) o.ride[k].all[0] = 1; void (*test)(old6_t *, int) = t6; PUT(o, 4096, 4096) }
    RUN(old5_t, 5, t5, 4096, 4096) RUN(old4_t, 4, t4, 4096, 4096) RUN(old3_t, 3, t3, 4096, 4096) RUN(old2_t, 2, t2, 0, 512) RUN(old_t, 1, t1, 0, 512)
    /* an empty chip, and one full of rubbish, start a new game */
    memset(chip_ram, 0xff, sizeof chip_ram); must(!save_load() && me.cash == 0, 0, "rubbish loads"); memset(chip_ram, 0, sizeof chip_ram); must(!save_load(), 0, "nothing loads");
    printf(wrong ? "%d WRONG\n" : "all 7 older versions load whole, both copies, and stay as they were\n", wrong); return wrong != 0;
}
