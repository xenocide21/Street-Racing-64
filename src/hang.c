#include <libdragon.h>
#include <stdarg.h>
#include <string.h>
#include "cine.h"
#include "hang.h"
#include "hud.h"

#define NOTE_AT 2048            /* between the old saves and today's, see save.c */
typedef struct { uint32_t magic; char version[8]; uint8_t seen, spare[3]; } note_t;
#define NOTE_MAGIC 0x53524847
/* The version that last changed the film to cure the freeze. A note from it counts until then: raise this to VERSION with the next
   attempt, so that every console tries the film again. */
#define FILM_TRY "0.22.3"
_Static_assert(sizeof(note_t) == 16 && sizeof FILM_TRY <= 8, "one DMA");

uint8_t hang_seen;
static note_t note __attribute__((aligned(16)));
static bool can_note;

void hang_load(bool chip)
{
    can_note = chip; if (!chip) return;
    sram_read(&note, NOTE_AT, sizeof note);
    if (note.magic == NOTE_MAGIC && !strncmp(note.version, FILM_TRY, sizeof note.version)) hang_seen = note.seen;
}

/* with interrupts off and the kernel out of reach, so straight to the registers. The chip's timings are set since save_detect */
static void hang_store(uint8_t seen)
{
    note = (note_t){ .magic = NOTE_MAGIC, .version = FILM_TRY, .seen = seen }; data_cache_hit_writeback(&note, sizeof note);
    volatile uint32_t *PI = (volatile uint32_t *)0xA4600000;
    while (PI[4] & 3) { }
    PI[0] = PhysicalAddr(&note); PI[1] = 0x08000000 + NOTE_AT; PI[2] = sizeof note - 1;
    while (PI[4] & 3) { }
}

/* Takes the place of libdragon's crash screen (linked with --wrap). It keeps that one for everything but an RDP that stopped */
__attribute__((noreturn)) void __real___rsp_crash(const char *file, int line, const char *func, const char *msg, ...);
__attribute__((noreturn)) void __wrap___rsp_crash(const char *file, int line, const char *func, const char *msg, ...)
{
    static char why[96]; if (msg) { va_list a; va_start(a, msg); vsnprintf(why, sizeof why, msg, a); va_end(a); }
    volatile uint32_t *DP = (volatile uint32_t *)0xA4100000;
    disable_interrupts();
    /* it stopped if it is busy and fetches nothing more in a tenth of a second */
    const uint32_t at = DP[2]; bool moved = false; for (int k = 0; k < 20 && !moved; k++) { wait_ms(5); moved = DP[2] != at; }
    if (moved || !(DP[3] & DP_STATUS_BUSY)) { enable_interrupts(); __real___rsp_crash(file, line, func, msg ? "%s" : NULL, why); }

    const bool film = cine_on(), demo = cine_demo(); if (film && can_note) hang_store(hang_seen | (demo ? HANG_DEMO : HANG_FILM));
    char where[24]; cine_where(where, sizeof where);
    console_init(); console_set_debug(false); console_set_render_mode(RENDER_MANUAL);
    printf("\n\n  STREET RACER 64 HAS STOPPED\n\n  The console's graphics chip no longer\n  answers. Your saved game is safe.\n\n");
    if (film && can_note) printf("  Please switch the console off and on.\n  The game will then start without the\n  %s.\n", demo ? "demonstration" : "opening film");
    else if (film) printf("  Please switch the console off and on,\n  and hold START until the title shows.\n");
    else printf("  Please switch the console off and on.\n");
    printf("\n  If you want to help us repair this,\n  send us this line:\n\n  %s TV%d %s %06lX %04lX\n", VERSION, (int)get_tv_type(), film ? where : "GAME", DP[2] & 0xFFFFFF, DP[3] & 0xFFFF);
    console_render();
    for (;;) { }
}
