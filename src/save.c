#include <libdragon.h>
#include <string.h>
#include "save.h"

/* Two copies, written in turn: if the power goes during one, the other still loads. */
#define MAGIC 0x53523634
#define SAVE_VERSION 1
#define SLOT(k) ((k) * 512)

profile_t me;
static bool chip; static int slot;
static profile_t io __attribute__((aligned(16)));

static uint32_t checksum(const profile_t *p)
{
    const uint8_t *b = (const uint8_t *)p; uint32_t s = 2166136261u;
    for (size_t k = 0; k < offsetof(profile_t, sum); k++) s = (s ^ b[k]) * 16777619u;
    return s;
}

bool save_load(void)
{
    sram_init(); chip = sram_detect() >= 1024;
    bool found = false; memset(&me, 0, sizeof me); slot = 0;
    for (int k = 0; k < 2 && chip; k++) {
        sram_read(&io, SLOT(k), sizeof io);
        if (io.magic != MAGIC || io.version != SAVE_VERSION || io.size != sizeof io || io.sum != checksum(&io)) continue;
        if (!found || io.turn > me.turn) { me = io; slot = k ^ 1; found = true; }
    }
    if (!found) me = (profile_t){ .magic = MAGIC, .version = SAVE_VERSION, .size = sizeof me };
    for (int k = 0; k < NUM_PARTS; k++) if (me.part[k] > MAX_LEVEL) me.part[k] = MAX_LEVEL;
    return found;
}

bool save_store(void)
{
    if (!chip) return false;
    me.turn++; me.sum = checksum(&me); io = me;
    sram_write(&io, SLOT(slot), sizeof io); slot ^= 1;
    return true;
}
