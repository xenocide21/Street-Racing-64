#ifndef SR_CAMPAIGN_H
#define SR_CAMPAIGN_H
/* The player's way through the campaign: which goals are done, the sponsor's deal, the boss, and the pages that tell of it. */
#include <libdragon.h>
#include "chapters.h"

int  campaign_chapter(void);                /* 0 to 7; stays at the last one after the end */
bool campaign_won(void);                    /* all of it */
bool campaign_goal(int k, int *have);       /* done? and how far along */
int  campaign_goals(int *done);             /* how many this chapter has */
bool campaign_boss(void);                   /* the boss is waiting in the city */
bool campaign_boss_takes(int cls, int tier);        /* and would race a vehicle like this */
void campaign_check(void);                  /* after anything that may have met a goal */
bool campaign_news(char *note);             /* a goal was met that the player has not heard of */
void campaign_duel(unsigned seed);          /* gives the rival in EVENTS[DUEL] a name from the crew */
void campaign_duel_won(void);

/* the deal: one a chapter, with one of the sponsors at the raceway. It can be moved to another until it is won */
int  campaign_deal(void);                   /* the event it is for, or -1 */
bool campaign_deal_done(void);
bool campaign_sign(int event);              /* false: they want a vehicle that looks better, or this chapter's is done */
int  campaign_deal_pays(int event);         /* what a win under the deal pays */
int  campaign_needs(venue_t v);           /* how many chapters have to be won before the ways into that area open; 0: it always is */
bool campaign_open(venue_t v);            /* they are, in this player's own story */
bool campaign_opens(int event);             /* the chapter asks for a win here, so the race is open whatever the player's rep */
int  campaign_deal_won(int event);          /* a race was won: what the deal pays on top, 0 if there is none */

int  campaign_beaten(void);                 /* the boss was: hands out the rewards, starts the next chapter, returns the vehicle won or -1 */
void campaign_forget(void);                 /* its pictures, see hud_forget */
void campaign_draw(int page);               /* PAGE_GOALS, PAGE_INTRO, PAGE_OUTRO */
enum { PAGE_GOALS, PAGE_INTRO, PAGE_OUTRO };
unsigned campaign_wants(void);              /* the kinds of special events the chapter still asks for, a bit each; not the cup, which is there at any time */
bool campaign_intro_due(void);              /* this chapter's opening was not shown yet */
void campaign_intro_seen(void);
#endif
