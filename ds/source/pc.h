#ifndef SR_PC_H
#define SR_PC_H
/*
 * What the version for computers (pc/README.md) needs to know from the game's own files. On the console SR_PC is not
 * defined, all of this comes to nothing, and the ROM is byte for byte what it is without it.
 */
#ifdef SR_PC
#include <stdbool.h>
#define PC 1
#define PC_ONLY(...) __VA_ARGS__
#define PICK(here, console) (here)

/* How many thirtieths of a second a picture lasts: 1 on the console, a half at 60 pictures a second. For what counts pictures instead of time */
extern float THIRTIETHS;
float pc_time(float dt);        /* the time since the last picture, without the clock's trembling */
float pc_step(float dt);        /* how long a step of the car is, so that a whole number of them makes a picture: about 1/120 s */
/* counts thirtieths; fresh: this picture begins a new one */
#define COUNT_TURNS(turn, fresh) static float beats; const int turn_was = beats, turn = beats = fmodf(beats + THIRTIETHS, 9600); const bool fresh = turn != turn_was

/* The mouse. While a menu is drawn it says where its lines are: line k of a list whose line now is chosen. Pointing at one moves the choice there
   as the stick would, one line at a time, and a click is A. down: the lines stand below each other, not side by side */
enum { HOT_DOWN, HOT_ACROSS };
void pc_hot(float x0, float y0, float x1, float y1, int way, int k, int now, bool click);
#define HOT(x0, y0, x1, y1, k, now) pc_hot(x0, y0, x1, y1, HOT_DOWN, k, now, true)
#define HOT_BESIDE(x0, y0, x1, y1, k, now) pc_hot(x0, y0, x1, y1, HOT_ACROSS, k, now, true)
/* a line whose value the stick changes to the left and right: a click on its left or right third does that, and one in the middle to the right */
void pc_hot_value(float x0, float y0, float x1, float y1, int k, int now);
#define HOT_VALUE(x0, y0, x1, y1, k, now) pc_hot_value(x0, y0, x1, y1, k, now)
/* a click there is a button; which: one of PRESS_... */
enum { PRESS_A = 1, PRESS_B, PRESS_START, PRESS_LEFT, PRESS_RIGHT, PRESS_UP, PRESS_DOWN, PRESS_R, PRESS_Z, PRESS_C_UP, PRESS_C_LEFT, PRESS_C_RIGHT };
void pc_hot_press(float x0, float y0, float x1, float y1, int which);
#define HOT_PRESS(x0, y0, x1, y1, which) pc_hot_press(x0, y0, x1, y1, which)
/* a spot on a map: pointing at it sets *to */
void pc_hot_spot(float x, float y, float r, int *to, int value);
#define HOT_SPOT(x, y, r, to, value) pc_hot_spot(x, y, r, to, value)
/* a line of text as it is drawn: "A: CHOOSE    B: BACK" can be clicked */
void pc_hot_text(int font, int align, float x, float y, const char *s);
#define HOT_TEXT(font, align, x, y, s) pc_hot_text(font, align, x, y, s)

/* a wide picture: while one drives, what stands at the left or right goes there. pc_beside: what follows is drawn round this x */
void pc_sides(bool on);
void pc_beside(float x);

/* the pages of the computer version over the game: picture, sound, recordings, the connection for NetCart */
enum { PAGE_PC_SETTINGS, PAGE_PC_RECORDINGS, PAGE_PC_NETCART };
void pc_page(int which);
void pc_quit(void);
bool pc_connected(void);        /* there is somebody to play with: this computer hosts, or is connected to one that does */
float web_margin(void);         /* a wide picture shows this much more to the left and to the right of the console's 320 */
int  pc_detail(void);           /* how much is drawn, in hundredths of what the console draws at its best */
#else
#define PC 0
#define PC_ONLY(...)
#define PICK(here, console) (console)
#define pc_detail() 0
#define web_margin() 0
#define THIRTIETHS 1.0f
#define pc_step(dt) 0
#define COUNT_TURNS(turn, fresh) static int turn; turn++; enum { fresh = 1 }
#define HOT(...) ((void)0)
#define HOT_BESIDE(...) ((void)0)
#define HOT_VALUE(...) ((void)0)
#define HOT_PRESS(...) ((void)0)
#define HOT_SPOT(...) ((void)0)
#define HOT_TEXT(...) ((void)0)
#endif
#endif
