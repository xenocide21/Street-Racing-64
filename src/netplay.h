#ifndef SR_NETPLAY_H
#define SR_NETPLAY_H
/*
 * Playing together over NetCart. The driver is netcart.c; here are the game's own packets.
 *
 * Every console drives its own car and tells the others 15 times a second where it is. In between they move it on
 * by themselves, so nobody's steering waits for the network. The bots, and the cars of players who left the race, are
 * driven by one console: that of the lowest seat still racing. Nothing here happens without a NetCart.
 */
#include <libdragon.h>
#include "netcart.h"
#include "race.h"

typedef struct { bool here, ready, racing; int veh; char name[17]; } netplayer_t;       /* one seat, while a session runs */
typedef struct { uint8_t cls, tier, race; } netpick_t;          /* what the host has picked in the lobby */

typedef struct {
    bool on;                    /* a session runs: everyone is past NetCart's own lobby */
    bool host; int seat;
    netplayer_t player[NET_MAX_NODES];
    netpick_t pick;             /* the host writes it, the others read it */
    int veh; bool ready;        /* this player's; for the lobby to set */
    char say[40]; float say_t;  /* news, and how long it stays */
} netplay_t;
extern netplay_t netplay;

void netplay_init(void);                /* before kernel_init */
void netplay_receive(float dt);         /* first thing in a frame */
void netplay_send(float dt);            /* last thing in a frame */

/* NetCart's own lobby. One command at a time; netplay.say tells when one failed */
void netplay_do(int command, uint32_t arg);
int  netplay_doing(void);               /* the command under way, 0 for none */

/* races. The host starts one once everybody is ready; then netplay_begins is true once on every console */
bool netplay_all_ready(void);
void netplay_start(int event);
bool netplay_begins(int *event);        /* race_field is set for race_begin */
void netplay_in_race(bool in);          /* this console has set the race up, or left it */
color_t netplay_color(int seat);
int  netplay_paint(int seat);           /* in the paint shop's list */
int  netplay_seat(int id);              /* whose car that is in race_field */
#endif
