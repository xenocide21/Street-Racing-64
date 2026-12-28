#ifndef SR_NETPLAY_H
#define SR_NETPLAY_H
/*
 * Playing together over NetCart. The driver is netcart.c; here are the game's own packets.
 *
 * Every console drives its own car and tells the others 15 times a second where it is. In between they move it on
 * by themselves, so nobody's steering waits for the network.
 *
 * A session is for races from the lobby, or for the campaign in a shared city. In the city each console has its own
 * races, bots and rival, and the others see them drive past. The everyday traffic is run by one console and followed by
 * the rest; when that one goes indoors another takes over. Players who race each other do so under a leader: the host in
 * the lobby, in the city whoever asked. Bots in a shared race, and the cars of players who left it, are driven by the
 * lowest seat still in it.
 *
 * Money, missions and vehicles are never sent anywhere: they stay in each player's own save.
 */
#include <libdragon.h>
#include "netcart.h"
#include "race.h"
#include "render.h"
#include "traffic.h"

typedef enum { NM_NONE, NM_RACES, NM_CITY } netmode_t;
typedef enum { AT_NOWHERE, AT_CITY, AT_TRACK, AT_HILLS, AT_HIGHWAY, AT_AIR, AT_GROUNDS, AT_PARK } netwhere_t;              /* where others can see this player */

typedef struct { bool here, ready, racing, free; int veh; netwhere_t where; ride_t ride; char name[17]; } netplayer_t;       /* one seat, while a session runs */
typedef struct { uint8_t cls, tier, race; } netpick_t;          /* what the host has picked in the lobby */

typedef struct {
    bool on;                    /* a session runs: everyone is past NetCart's own lobby */
    bool host; int seat;
    netmode_t mode;             /* the host sets it before the session starts */
    netplayer_t player[NET_MAX_NODES];
    netpick_t pick;             /* the host writes it, the others read it */
    int veh; bool ready;        /* this player's; for the lobby to set */
    netwhere_t where; bool free;        /* this player's; free: driving about, open to a race */
    int chapters;               /* how many the host has won: the areas those open are open to everyone in the shared city */
    float sky;                  /* how far the host's weather is ahead of this console's */
    struct { bool on, paid, yes; int event, lead; } asked;                          /* somebody at a race marker wants this player along */
    struct { bool on, paid; int event; uint8_t with, yes, no; float left; } asking; /* this player asked these seats */
    int skill, room_skill;      /* the difficulty of a race with others, which its leader decides; and what the host of a lobby has set */
    int stage;                  /* and how far its leader is in the campaign, see race_stage */
    bool paid;                  /* the race under way with others is for money and rep: all vehicles are of its class and tier */
    char say[40]; float say_t;  /* news, and how long it stays */
} netplay_t;
extern netplay_t netplay;

void netplay_init(void);                /* before kernel_init */
void netplay_receive(float dt);         /* first thing in a frame */
void netplay_send(float dt, const car_t *car, const carinput_t *in, float weather);            /* last thing in a frame */

/* NetCart's own lobby. One command at a time; netplay.say tells when one failed */
void netplay_do(int command, uint32_t arg);
int  netplay_doing(void);               /* the command under way, 0 for none */

/* races with others. Once a leader starts one, netplay_begins is true once on every console in it */
bool netplay_all_ready(void);
void netplay_start(int event, unsigned seats);
bool netplay_begins(int *event);        /* race_field is set for race_begin */
void netplay_in_race(bool in);          /* this console has set the race up, or left it */
color_t netplay_color(int seat);
int  netplay_paint(int seat);           /* in the paint shop's list */
bool netplay_drives(int id);            /* the player with this number in race_field still drives their own car */
int  netplay_seat(int id);              /* whose car that is in race_field */

/* the shared city */
unsigned netplay_beside(const car_t *car);      /* the seats of free players near this car */
void netplay_ask(int event, unsigned seats);
void netplay_answer(bool yes);
void netplay_move(car_t *car, const carspec_t *spec, float dt);         /* drives the visitors on, and into this player's car */
int  netplay_meet(meet_t *out);         /* the visitors, for the traffic. Room for MAX_VISITORS */
int  netplay_cars(drawcar_t *out, float x, float z);     /* and to draw: those near enough */
#define MAX_VISITORS ((NET_MAX_NODES - 1) * RACERS)
const car_t *netplay_car(int seat);     /* the car of a player who can be seen from here, or NULL. Not of one in the same race: that is in race.r */
#endif
