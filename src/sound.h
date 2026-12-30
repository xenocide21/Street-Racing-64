#ifndef SR_SOUND_H
#define SR_SOUND_H
#include "car.h"
void sound_init(void);
void sound_car(const car_t *c, int vehicle, float throttle, bool paused);
enum { SND_COUNT, SND_GO, SND_CHECK, SND_MOVE, SND_NO, SND_BUY, SND_WIN, SND_LOSE, SND_GUN, SND_SCAN, NUM_SND };
void sound_play(int which);
/* music from the cartridge. MUSIC_FILM plays once, MUSIC_TITLE goes round; asking again for the one that plays changes nothing */
enum { MUSIC_NONE, MUSIC_FILM, MUSIC_TITLE };
void sound_music(int which);
bool sound_music_over(void);
float sound_film_time(void);           /* seconds into the film's music, as heard; below 0 when it is not playing */
void sound_hush(void);                   /* every engine and effect stops */
void sound_away(float volume, float pitch);      /* how sound_car comes across: 1, 1 at the wheel */
void sound_levels(float music, float effects);      /* the player's settings, 0 to 1 */
void sound_crash(float v, float far);    /* two others meet at v m/s, so far away */
void sound_land(float v);                /* coming down after a leap, at v m/s */
void sound_turbo(float boost, float psi, float flow);    /* boost 0..1 of psi; flow 0: the throttle is shut and it blows off */
void sound_siren(float volume, float side, float pitch);        /* of the police; 0 is off */
void sound_horn(int vehicle, bool on, float dt);        /* every maker has one of its own, a few vehicles too */
void sound_radio(float volume);         /* the car stereo; 0 is off */
void sound_rival(const car_t *rival, int vehicle, float dist, float side);      /* the nearest one's engine; NULL for none. side: +1 is right */
#endif
