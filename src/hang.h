#ifndef SR_HANG_H
#define SR_HANG_H
/* What happens when the RDP stops for good. Some consoles do that in the opening film, and nothing but the power switch gets
 * the RDP going again. So the crash is noted on the save chip, and the next start leaves out what caused it. */
#include <stdbool.h>
#include <stdint.h>

enum { HANG_FILM = 1, HANG_DEMO = 2 };
extern uint8_t hang_seen;       /* which of them stopped this console before, since the film last changed, see FILM_TRY */
void hang_load(bool chip);      /* before the kernel, like save_detect; chip: the cartridge can save */
#endif
