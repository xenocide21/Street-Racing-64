#ifndef SR_FRONT_H
#define SR_FRONT_H
/* Everything in front of the game: the title, its menu, the Quickplay lobby, the options and the pause menu. */
#include <libdragon.h>
#include "car.h"
#include "render.h"

enum { FRONT_TITLE, FRONT_MENU, FRONT_ERASE, FRONT_OPTIONS, FRONT_LOBBY, FRONT_NET, FRONT_SEATS, FRONT_AWARDS, FRONT_EXTRAS };      /* game.page while game.mode is G_FRONT */
typedef enum { FRONT_STAY, FRONT_PLAY, FRONT_NEW, FRONT_RACE, FRONT_LEAVE_LOBBY, FRONT_ENTER_LOBBY, FRONT_BENCH } front_does_t;

void front_place(car_t *car);               /* where the vehicle on show stands */
front_does_t front_step(joypad_buttons_t press, int dx, int dy, float dt);      /* what game.c has to do about it */
void front_camera(const car_t *car, float time, camera_t *cam);
void front_draw(void);
void front_forget(void);         /* the logo, see hud_forget */
void front_frame(void);          /* once a frame: puts away what the menus no longer need */
bool front_has_game(void);                  /* a game was begun before */
void front_reveal(bool film);               /* to the title: the logo's entrance after the film, or straight there */
bool front_skipped(void);                   /* the title came without the film's end */
float front_idle(void);                     /* seconds the title has been left alone */
void front_lobby(void);                     /* arrived in the lobby, or left it */
int  front_race(void), front_vehicle(void);         /* what the lobby has picked */

typedef enum { PAUSE_STAY, PAUSE_RESUME, PAUSE_ROUTE, PAUSE_LEAVE, PAUSE_START, PAUSE_BENCH, PAUSE_TITLE, PAUSE_PHOTO, PAUSE_AGAIN, PAUSE_ROAD } pause_does_t;
extern bool front_perf;                     /* the frame counter is shown */
void pause_open(void);
pause_does_t pause_step(joypad_buttons_t press, int dx, int dy, bool racing);
void pause_draw(bool racing);
#endif
