#include <math.h>
#include "car.h"

#define G 9.81f
#define LF 1.22f            /* centre of mass to each axle */
#define LR 1.32f
#define WHEEL_R 0.31f
#define PI 3.14159265f
#define SIDE 1.30f          /* extra grip sideways: city corners are tight */

const carspec_t CAR_TUNES[NUM_TUNES] = {
    /*  name      mass  torque redline final  mu    brake drag  nitro shift stiff */
    { "STOCK",   1180,  182,   7200,  4.30f, 1.16f, 0.98f, 0.44f, 2300, 0.17f, 1.0f },
    { "STREET",  1130,  245,   7800,  4.15f, 1.38f, 1.18f, 0.42f, 3400, 0.12f, 1.4f },
    { "MAX",     1060,  335,   8600,  4.00f, 1.66f, 1.42f, 0.42f, 4800, 0.07f, 2.0f },
};
static const float GEARS[] = { -3.2f, 3.10f, 2.02f, 1.46f, 1.12f, 0.89f, 0.72f };
#define TOP_GEAR 6

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float approach(float v, float to, float step) { return v < to ? fminf(v + step, to) : fmaxf(v - step, to); }

void car_reset(car_t *c, float x, float z, float h)
{
    *c = (car_t){ .x = x, .z = z, .h = h, .gear = 1, .load = 1, .rpm = 900, .nitro = 1, .drift_end = 9 };
}

void car_tilt(const ground_t *g, float h, float *pitch, float *roll)
{
    float s = sinf(h), c = cosf(h), f = g->gx * s + g->gz * c, l = g->gx * c - g->gz * s;       /* the rise ahead and to the left */
    *pitch = -atanf(f); *roll = atanf(l / sqrtf(1 + f * f));
}

void car_call(car_t *c, int call) { c->call = call; c->call_t = 0; if (call == CALL_PERFECT) c->boost = 0.55f; }

/* torque against rpm, 0..1: strong from 3500, fading at the red line */
static float curve(float t)
{
    if (t < 0.12f) return 0.60f;
    float v = 0.66f + 1.05f * t - 0.80f * t * t * t;
    return t > 1.0f ? 0.0f : fminf(v, 1.0f);
}

float car_boost(const carspec_t *s, float rpm)
{
    float a = s->spool - 0.22f, t = clampf((rpm / s->redline - a) / 0.22f, 0, 1);
    return s->turbo > 0 ? t * t * (3 - 2 * t) : 0;
}

float car_torque(const carspec_t *s, float rpm)
{
    float t = rpm / s->redline * (1 + s->over);
    float f = t > 1 && s->over > 0 && rpm <= s->redline ? 0.66f + 1.05f * t - 0.80f * t * t * t : curve(t);
    return s->torque * f * (1 + s->tilt * (t - 0.72f)) * (1 - s->turbo * (1 - car_boost(s, rpm)));
}

float car_ratio(const carspec_t *s, int g) { return GEARS[g] * s->final * (g > 0 ? 1 + s->gear[g - 1] : 1); }

/* lateral tyre force for a slip angle, as a share of the grip: peaks near 9 degrees, then falls away gently */
static float tyre(float a) { return sinf(1.45f * atanf(8.2f * a)); }

void car_impulse(car_t *c, const carspec_t *s, float px, float pz, float jx, float jz)
{
    float rx = px - c->x, rz = pz - c->z;
    c->vx += jx / s->mass; c->vz += jz / s->mass;
    c->r += (rz * jx - rx * jz) / (s->mass * 1.9f);
    c->r = clampf(c->r, -4.0f, 4.0f);
}

/* touching anything ends a drift, and its points are gone */
void car_knock(car_t *c) { if (c->drift_score > 0) c->lost = true; c->drift_score = c->drift_time = 0; c->drift_end = 9; }

static void collide(car_t *c, const carspec_t *s, car_collide_fn hit)
{
    for (int k = 0; k < 2; k++) {
        float sh = sinf(c->h), ch = cosf(c->h), o = k ? -CAR_DISC_Z : CAR_DISC_Z;
        float px = c->x + sh * o, pz = c->z + ch * o, nx, nz, d;
        if (!hit(px, c->y, pz, CAR_DISC, &nx, &nz, &d)) continue;
        c->x += nx * d; c->z += nz * d;
        float rx = px - c->x - nx * CAR_DISC, rz = pz - c->z - nz * CAR_DISC;
        float vx = c->vx + c->r * rz, vz = c->vz - c->r * rx, vn = vx * nx + vz * nz;
        if (vn >= 0) continue;
        /* bounce a little, scrape along the wall, and let the nose be turned along it */
        float cr = rz * nx - rx * nz, im = 1.0f / s->mass, ii = 1.0f / (s->mass * 1.9f);
        float j = -1.22f * vn / (im + cr * cr * ii), tx = -nz, tz = nx, vt = vx * tx + vz * tz;
        float f = clampf(-vt / (im * 2.5f), -0.10f * j, 0.10f * j);
        car_impulse(c, s, px - nx * CAR_DISC, pz - nz * CAR_DISC, nx * j + tx * f, nz * j + tz * f);
        c->r *= 0.80f;
        if (-vn > 0.6f) car_knock(c);
        if (-vn > c->hit) { c->hit = -vn; c->hx = px - nx * CAR_DISC; c->hz = pz - nz * CAR_DISC; }
    }
}

void car_step(car_t *c, const carspec_t *s, const carinput_t *in, float grip, const ground_t *ground, car_collide_fn hit, float dt)
{
    float sh = sinf(c->h), ch = cosf(c->h);
    float u = c->vx * sh + c->vz * ch;              /* forward */
    float v = c->vx * ch - c->vz * sh;              /* to the left */
    float au = fabsf(u);
    c->speed = sqrtf(u * u + v * v);
    c->beta = c->speed > 3.0f ? atan2f(v, au) : 0.0f;
    static const ground_t FLAT; if (!ground) ground = &FLAT;
    /* no weight on the tyres, no grip. Low and stiff is quick on a smooth road and skips over bumps and crests */
    float bump = clampf((fabsf(c->y - ground->y) - 0.006f) * 14, 0, 1);
    float mu = s->mu * grip * fmaxf(c->load, 0.02f) * (1 + 0.020f * s->low + 0.012f * s->firm - bump * (0.10f * s->low + 0.08f * s->firm));
    if (ground->banked) mu *= 1 + 3.4f * fabsf(ground->gx * cosf(c->h) - ground->gz * sinf(c->h));        /* the turns of a speedway press it down */
    const float side = SIDE * (1 + 0.035f * s->camber), flat = 1 - 0.05f * s->camber;       /* leaning tyres hold a corner better, and brake and pull worse */

    /* ---- steering: full lock asks for just past the best slip angle at any speed,
     * and the wheels turn into a slide by themselves so it can be held */
    float lim = fminf(0.62f, atanf((LF + LR) * mu * side * G / fmaxf(u * u, 1.0f)) + 0.125f - 0.02f * s->caster);
    float want = in->steer * lim;
    /* ---- drifting: yank the handbrake (or get knocked well sideways) and the car goes into a slide whose
     * angle the stick then sets; throttle keeps it going, letting go of the stick straightens it */
    bool kick = in->handbrake && fabsf(in->steer) > 0.25f && u > 8.0f;
    if (kick) c->drift = fminf(1, c->drift + (5.0f + 40 * fmaxf(0, -s->rear)) * dt);
    else if (u < 6.0f || (fabsf(c->beta) < 0.13f && fabsf(in->steer) < 0.5f) || (fabsf(c->beta) < 0.06f)) c->drift = fmaxf(0, c->drift - 3.0f * dt);
    else if (fabsf(c->beta) > 0.24f && (c->drift > 0 || fabsf(c->beta) > 0.60f)) c->drift = fminf(1, c->drift + 2.0f * dt);
    if (s->tc > 0) c->drift = fminf(c->drift, 0.25f);         /* it catches every slide, wanted or not */
    if (u > 5.0f) want += clampf(c->beta * (0.88f - 0.25f * c->drift), -0.62f, 0.62f) * clampf((u - 5.0f) * 0.2f, 0, 1);
    c->steer = approach(c->steer, clampf(want, -0.80f, 0.80f), (2.6f + 0.5f * s->firm + 3.4f * (fabsf(want) < fabsf(c->steer))) * dt);

    /* ---- engine and gearbox */
    float ratio = car_ratio(s, c->gear), wheel = u / WHEEL_R;
    float rpm = fabsf(wheel * ratio) * 9.549f, drive = 0, brake = in->brake, thr = in->throttle;
    if (c->gear == 0) { thr = in->brake; brake = u < -0.3f ? in->throttle : 0; if (in->throttle > 0.1f && u > -0.8f) c->gear = 1; }
    else if (in->brake > 0.1f && u < 0.6f && in->throttle < 0.1f) { c->gear = 0; }
    if (c->gear == 1 && thr > 0.1f) rpm = fmaxf(rpm, 2600.0f + 1500.0f * thr);       /* clutch slip off the line */
    if (c->shift > 0) c->shift -= dt;
    else if (c->gear > 0) {
        float slide = fabsf(c->beta);
        if (in->manual && in->up && c->gear < TOP_GEAR && au > 3.0f) {
            float t = rpm / s->redline; car_call(c, t < 0.86f ? CALL_EARLY : t > 0.975f ? CALL_LATE : CALL_PERFECT);
            c->gear++; c->shift = s->shift;
        }
        else if (!in->manual && rpm > s->redline * 0.965f && c->gear < TOP_GEAR && slide < 0.35f) { c->gear++; c->shift = s->shift; }
        else if (c->gear > 1 && (!in->manual || rpm < s->redline * 0.35f)) {
            float down = rpm * car_ratio(s, c->gear - 1) / car_ratio(s, c->gear);
            if (down < s->redline * (thr > 0.6f ? 0.80f : 0.50f)) { c->gear--; c->shift = 0.10f; }
        }
        drive = 0;
    }
    if (c->shift <= 0) {
        ratio = car_ratio(s, c->gear);
        drive = car_torque(s, rpm) * thr * ratio * (c->boost > 0 ? 1.12f : 0.90f) / WHEEL_R;
        if (thr < 0.05f && au > 1.0f) drive = -(u > 0 ? 1 : -1) * 0.035f * s->mass * G * fminf(rpm / 4000.0f, 1.2f);
    }
    c->nitro_on = in->nitro && c->nitro > 0.01f && thr > 0.1f && c->gear > 0;
    if (c->nitro_on) { drive += s->nitro; c->nitro -= dt / 5.5f * (1 + s->bottle); }
    else c->nitro = fminf(1.0f, c->nitro + dt * (0.018f + 0.10f * c->slip * (c->speed > 9.0f)) * (1 + s->heat));

    /* ---- loads: braking tips weight onto the nose, power onto the tail */
    float W = s->mass * G, bf = brake * s->brake * (1 + 0.04f * s->abs) * flat * W * clampf(au, 0, 1);
    float acc = clampf((drive - (u > 0 ? bf : -bf)) / s->mass, -12.0f, 9.0f);
    float shiftw = s->mass * acc * 0.20f;
    float Nf = W * 0.5f - shiftw, Nr = W * 0.5f + shiftw, held = 1.0f - c->drift;
    /* cornering: more than real tyres could, and until a drift is asked for the tail stays planted whatever the pedals do */
    float Sf = mu * side * (1 + s->front) * (1 - 0.14f * brake * (1 + s->bias * 3) * (1 - s->abs)) * (Nf + (W * 0.5f - Nf) * 0.7f * held), Sr = mu * side * (1 + s->rear) * (Nr + (W * 0.55f - Nr) * held);

    /* ---- tyres */
    float eps = 1.6f, sg = u >= 0 ? 1.0f : -1.0f;
    float af = atan2f(v + LF * c->r, au + eps) - c->steer * sg, ar = atan2f(v - LR * c->r, au + eps);
    const float nose = 0.64f + s->bias; float cap = mu * flat * Nr * 1.06f + 1; if (s->tc > 0 && !in->handbrake) drive = fminf(drive, cap * 0.97f);
    float Fxr = drive - sg * bf * (1 - nose), Fxf = -sg * bf * nose;
    float rear = 1.0f;
    if (in->handbrake) { rear = 0.34f; Fxr = -sg * 0.42f * cap * clampf(au, 0, 1); }
    float spin = fabsf(Fxr) / cap;
    if (spin > 1.0f) { Fxr /= spin; rear *= 0.62f; }
    else rear *= sqrtf(1.0f - 0.55f * spin * spin);
    /* once the tail is out the tyre keeps sliding until it is nearly straight again; throttle keeps it there */
    float slide = clampf((fabsf(ar) - 0.13f) * 4.5f, 0, 1);
    rear *= 1.0f - slide * (0.07f + 0.15f * thr) * c->drift;
    if (!in->handbrake) rear = fmaxf(rear, (0.92f + 0.05f * s->tc) * held);
    float Ff = -Sf * 0.98f * tyre(af), Fr = -Sr * 1.10f * rear * tyre(ar);
    c->slip = clampf(fmaxf(slide, spin > 1.0f ? fminf(1.0f, spin - 0.8f) : 0) * fminf(1, (c->speed + 3 * thr) * 0.2f), 0, 1);

    float cs = cosf(c->steer), ss = sinf(c->steer);
    float Fu = Fxr + Fxf * cs - Ff * ss * 0.45f * sg - s->drag * u * au - 14.0f * u;   /* 0.45: slides cost less speed than they should */
    float Fv = Fr + Ff * cs + Fxf * ss;
    if (slide > 0 && thr > 0.3f && !in->handbrake) Fu += slide * thr * 0.25f * W;       /* and power still pulls you out of them */
    if (u > 6.0f) Fv += c->drift * in->steer * (0.10f + 0.16f * thr) * W * mu;          /* the stick bends the path of a drift too, not only its angle */
    float yaw = LF * Ff * cs - LR * Fr;
    if (c->drift > 0 && u > 4.0f) {
        float hold = -in->steer * (1.45f - 0.45f * fabsf(in->steer)) * (0.16f + 0.50f * thr + 0.25f * in->handbrake), path = Fv / (s->mass * fmaxf(u, 8.0f));
        float help = ((c->beta - hold) * 13.0f - (c->r - path) * 4.6f) * s->mass * 1.62f;
        yaw += (help - yaw) * 0.80f * c->drift;
    }
    if (u > 5.0f) yaw += c->beta * s->mass * 16.0f * held;
    yaw -= c->r * s->mass * (1.05f + 0.55f * s->caster + 3 * s->bias * brake) * held;                                                 /* steadies the tail */
    /* past about 50 degrees, help the nose back round */
    if (fabsf(c->beta) > 0.85f && u > 4.0f) yaw += (c->beta - copysignf(0.85f, c->beta)) * s->mass * 26.0f;

    /* standing still means standing still */
    if (c->speed < 0.6f && thr < 0.05f) { c->vx *= 1 - 6 * dt; c->vz *= 1 - 6 * dt; c->r *= 1 - 8 * dt; }
    if (au < 5.0f) {                                        /* roll without scrubbing at parking speeds */
        float k = (5.0f - au) * 0.2f, rt = u * tanf(c->steer) / (LF + LR);
        if (!in->handbrake) { c->r += (rt - c->r) * fminf(1, k * 9.0f * dt); float dv = -(v - rt * LR) * fminf(1, k * 9.0f * dt); c->vx += ch * dv; c->vz -= sh * dv; }
        yaw *= 1 - k; Fv *= 1 - k;
    }

    float ax = Fu / s->mass, ay = Fv / s->mass;
    c->vx += (ax * sh + ay * ch) * dt; c->vz += (ax * ch - ay * sh) * dt;
    /* hills pull it down, unless it is parked on one */
    if (c->speed > 1.2f || thr > 0.05f) { float pull = 0.8f * G * fminf(c->load, 1); c->vx -= pull * ground->gx * dt; c->vz -= pull * ground->gz * dt; }
    c->r += yaw / (s->mass * 1.62f) * dt;
    c->x += c->vx * dt; c->z += c->vz * dt; c->h += c->r * dt;
    if (c->h > PI) c->h -= 2 * PI; else if (c->h < -PI) c->h += 2 * PI;

    /* ---- what the player sees and hears */
    float rwheel = in->handbrake ? 0 : wheel * (spin > 1.0f ? 1.0f + fminf(1.2f, spin - 1.0f) : 1.0f);
    c->spin_f = fmodf(c->spin_f + wheel * dt, 2 * PI); c->spin_r = fmodf(c->spin_r + rwheel * dt, 2 * PI);
    float show = rpm * (1.0f + 0.22f * c->slip * thr); if (c->shift > 0 && thr > 0.1f) show *= 0.82f;
    c->rpm += (clampf(show, 900.0f + 60.0f * sinf(c->x * 7 + c->rpm), s->redline * 1.02f) - c->rpm) * fminf(1, 13 * dt);
    float tp = clampf(-ax * 0.0062f, -0.055f, 0.055f), tr = clampf(ay * 0.0075f / (s->stiff * (1 + 0.4f * s->firm)), -0.085f, 0.085f);
    c->vpitch += ((tp - c->pitch) * 150 - c->vpitch * 13) * dt; c->pitch += c->vpitch * dt;
    c->vroll += ((tr - c->roll) * 130 - c->vroll * 11) * dt; c->roll += c->vroll * dt;

    /* ---- up and down: springs hold the wheels to the ground, but nothing pulls down harder than gravity, so it leaps off a crest */
    float up = c->vx * ground->gx + c->vz * ground->gz, gap = c->y - ground->y;
    c->vy += fmaxf(-G * 1.25f, -420 * gap - 26 * (c->vy - up)) * dt; c->y += c->vy * dt;
    if (c->y < ground->y - 0.09f) { c->y = ground->y - 0.09f; c->vy = fmaxf(c->vy, up); }
    if (gap < 0.05f) { if (c->air > 0.18f) c->land = fmaxf(c->land, up - c->vy); c->air = 0; } else c->air += dt;
    c->load += (clampf(1 - (gap - 0.13f) * 6, 0, 1) + clampf(-gap * 3, 0, 0.25f) - c->load) * fminf(1, 18 * dt);
    float gp, gr; car_tilt(ground, c->h, &gp, &gr);
    if (c->air > 0.12f) { gp = -atanf(c->vy / fmaxf(au, 6)) * 0.7f; gr = c->troll; }                /* the nose follows the leap */
    c->tpitch += (gp - c->tpitch) * fminf(1, (c->air > 0.12f ? 3 : 14) * dt); c->troll += (gr - c->troll) * fminf(1, 14 * dt);

    c->boost = fmaxf(0, c->boost - dt); c->call_t += dt;

    /* ---- drift score */
    c->drift_end += dt;
    if (c->drift > 0.3f && fabsf(c->beta) > 0.20f && c->speed > 9.0f && u > 0) { c->drift_time += dt; if (c->drift_time > 0.35f) c->drift_score += fabsf(c->beta) * c->speed * 22.0f * dt; c->drift_end = 0; }
    else if (c->drift_end > 0.9f) { c->drift_time = 0; if (c->drift_end > 3.0f) c->drift_score = 0; }

    c->hit = fmaxf(0, c->hit - 40 * dt);
    if (hit) collide(c, s, hit);
}

float car_bump(car_t *a, const carspec_t *sa, car_t *b, const carspec_t *sb)
{
    float dx = a->x - b->x, dz = a->z - b->z, worst = 0;
    if (dx * dx + dz * dz > 4.3f * 4.3f || fabsf(a->y - b->y) > 1.3f) return 0;
    float as = sinf(a->h) * CAR_DISC_Z, ac = cosf(a->h) * CAR_DISC_Z, bs = sinf(b->h) * CAR_DISC_Z, bc = cosf(b->h) * CAR_DISC_Z;
    for (int i = -1; i <= 1; i += 2) for (int k = -1; k <= 1; k += 2) {
        float nx = a->x + as * i - b->x - bs * k, nz = a->z + ac * i - b->z - bc * k, d = sqrtf(nx * nx + nz * nz) + 1e-4f, pen = (2 * CAR_DISC - d) * 0.5f;
        if (pen <= 0) continue;
        nx /= d; nz /= d; a->x += nx * pen; a->z += nz * pen; b->x -= nx * pen; b->z -= nz * pen;
        float ax = as * i - nx * CAR_DISC, az = ac * i - nz * CAR_DISC, bx = bs * k + nx * CAR_DISC, bz = bc * k + nz * CAR_DISC;
        float vn = (a->vx + a->r * az - b->vx - b->r * bz) * nx + (a->vz - a->r * ax - b->vz + b->r * bx) * nz;
        if (vn >= 0) continue;
        float j = -1.25f * vn / (1 / sa->mass + 1 / sb->mass), px = a->x + ax, pz = a->z + az;
        /* a soft touch only shoves; it takes a real hit to turn a car round */
        float turn = clampf(-vn * 0.12f, 0.15f, 0.8f), ra = a->r, rb = b->r;
        car_impulse(a, sa, px, pz, nx * j, nz * j); car_impulse(b, sb, px, pz, -nx * j, -nz * j);
        a->r = ra + (a->r - ra) * turn; b->r = rb + (b->r - rb) * turn;
        if (-vn > 0.6f) { car_knock(a); car_knock(b); }
        if (-vn > a->hit) { a->hit = -vn; a->hx = px; a->hz = pz; }
        if (-vn > b->hit) { b->hit = -vn; b->hx = px; b->hz = pz; }
        worst = fmaxf(worst, -vn);
    }
    return worst;
}
