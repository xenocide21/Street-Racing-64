#include <math.h>
#include "lowride.h"
#include "sound.h"

/* the four corners of the body, front left, front right, rear left, rear right: metres above the usual height */
static float up[4], speed[4], air, fall;
static const float HIGH[4] = { 0, .17f, .23f, .33f }, LOW[4] = { 0, -.08f, -.10f, -.12f }, QUICK[4] = { 0, 5, 8, 12 };
static int open_want; static float opened[3];

static void corners(int level, const float *want, float dt)
{
    const float w = level ? QUICK[level] : 8, bounce = level == 3 ? .45f : level == 2 ? .7f : 1;       /* a spring and a damper; the best pumps overshoot */
    const int n = dt / .012f + 1; const float h = dt / n;
    for (int k = 0; k < n; k++) {
        for (int i = 0; i < 4; i++) { speed[i] += ((want[i] - up[i]) * w * w - 2 * bounce * w * speed[i]) * h; up[i] += speed[i] * h; }
        if (air > 0 || fall > 0) { fall -= 9.8f * h; air += fall * h; if (air <= 0) { air = fall = 0; for (int i = 0; i < 4; i++) speed[i] -= 1.1f; } }
    }
}

static void lean(int level, float x, float y, float *want)
{
    const float hi = HIGH[level], lo = LOW[level];
    for (int i = 0; i < 4; i++) {
        /* the first tier has one pump: all of it goes up or down. The others raise the end or side that the stick points to */
        const float t = level == 1 ? y : (i < 2 ? y : -y) + (i & 1 ? x : -x), most = level == 3 ? 1.15f : 1;
        want[i] = t > 0 ? fminf(t, most) * hi : -fmaxf(t, -1) * lo;
    }
}

void hydro_drive(int level, bool held, float x, float y, bool hop, float dt)
{
    float want[4] = { 0 }; static bool was; if (held && !was && level) sound_play(SND_MOVE); was = held;
    if (held && level) {
        lean(level, x, y, want);
        if (hop && level == 1) for (int i = 0; i < 4; i++) want[i] = HIGH[1];
        else if (hop && level == 2) for (int i = 0; i < 4; i++) want[i] = fmaxf(want[i], 0) * .3f + HIGH[2] * .8f;
        else if (hop && air <= 0) { fall = 1.9f; air = .001f; for (int i = 0; i < 4; i++) speed[i] += 1.4f; sound_play(SND_MOVE); }
    }
    corners(level, want, dt);
}

void hydro_show(int level, float time, float dt)
{
    const float t = fmodf(time, 8); float x = 0, y = 0; bool hop = false;
    if (level == 1) y = sinf(time * 1.6f) > 0 ? 1 : -1;
    else if (t < 1.5f) y = 1; else if (t < 3) y = -1; else if (t < 4.2f) x = 1; else if (t < 5.4f) x = -1;
    else if (level == 3) { if (t < 6.4f) x = y = .7f; else hop = true; } else hop = t < 7;
    float want[4] = { 0 }; if (level) { lean(level, x, y, want); if (hop && level == 2) for (int i = 0; i < 4; i++) want[i] = HIGH[2]; if (hop && level == 3 && air <= 0) { fall = 1.9f; air = .001f; } }
    corners(level, want, dt);
}

void hydro_hold(int level, int pose, float dt)
{
    static const float AT[NUM_POSES][2] = { { 0, 0 }, { 0, 1 }, { 0, 1 }, { 1, 0 }, { .7f, .7f } }; float want[4] = { 0 };
    if (level == 1) pose = pose ? POSE_UP : 0; else if (level == 2 && pose == POSE_CORNER) pose = POSE_SIDE;
    if (level && pose == POSE_UP) for (int i = 0; i < 4; i++) want[i] = HIGH[level]; else if (level && pose) lean(level, AT[pose][0], AT[pose][1], want);
    corners(level, want, dt);
}

bool hydro_up(void) { float most = air; for (int i = 0; i < 4; i++) most = fmaxf(most, fabsf(up[i])); return most > .004f; }

void open_set(int which) { open_want = which; }
void open_step(float dt)
{
    for (int k = 0; k < 3; k++) {
        const bool want = open_want >> k & 1; const float to = want ? 1 : 0, was = opened[k];
        opened[k] += (to - opened[k]) * fminf(1, 5 * dt); if (fabsf(to - opened[k]) < .01f) opened[k] = to;
        if (!want && was > .01f && opened[k] == 0) sound_play(SND_COUNT);
    }
}

void lowride_pose(drawcar_t *d)
{
    for (int k = 0; k < 3; k++) { d->opened[k] = opened[k]; if (opened[k] > 0) d->open |= 1 << k; }
    if (!hydro_up()) return;
    d->lift += (up[0] + up[1] + up[2] + up[3]) * .25f; d->y += air;
    d->pitch -= (up[0] + up[1] - up[2] - up[3]) * .5f / 2.6f; d->roll += (up[0] + up[2] - up[1] - up[3]) * .5f / 1.6f;
}
