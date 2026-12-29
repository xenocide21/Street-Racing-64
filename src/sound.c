#include <libdragon.h>
#include <malloc.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "sound.h"
#include "city.h"
#include "garage.h"

enum { CH_ENGINE, CH_ENGINE_LAST = CH_ENGINE + 3, CH_SKID, CH_WIND, CH_NITRO, CH_HIT, CH_SHIFT, CH_RIVAL, CH_WHISTLE, CH_BLOW, CH_RADIO, CH_SIREN, CH_HORN, CH_UI, CH_MUSIC, CH_MUSIC_RIGHT, NUM_CH };
static wav64_t *wav[NUM_CH], *flutter, *pssh;
static const char *const NAME[NUM_CH] = { NULL, NULL, NULL, NULL, "skid", "wind", "nitro", "crash", "shift", NULL, "whistle", "blowoff", NULL, "siren", NULL, "move", NULL, NULL };        /* the engines are below */
static wav64_t *ui[NUM_SND];
static const char *const UI_NAME[NUM_SND] = { "count", "go", "check", "move", "no", "buy", "win", "lose", "gun", "scan" };
static float far_vol = 1, far_pitch = 1;
static float load, skid, nitro, music = 1, effects = 1;
static int gear = 1; static float hit;

void sound_levels(float m, float e) { music = m; effects = e; }
static void vol(int ch, float l, float r) { const float k = ch == CH_RADIO || ch == CH_MUSIC ? music : effects; mixer_ch_set_vol(ch, l * k, r * k); }

/* Sounds are kept in memory but handed to the mixer in pieces, like a stream. Letting the RSP read them straight from
   memory (wave.mem, what WAV64_STREAMING_NONE sets up) adds constant high-pitched pops to looping sounds. */
static void ram_read(void *ctx, samplebuffer_t *sbuf, int wpos, int wlen, bool seeking)
{
    const int16_t *src = ctx;
    while (wlen > 0) {
        int n = wlen < SAMPLEBUFFER_MARGIN_UNITS ? wlen : SAMPLEBUFFER_MARGIN_UNITS;
        memcpy(samplebuffer_append(sbuf, n), src + wpos, n * 2);
        wpos += n; wlen -= n;
    }
}
static wav64_t *load_ram(const char *f)
{
    wav64_t *w = wav64_load(f, &(wav64_loadparms_t){ .streaming_mode = WAV64_STREAMING_NONE });
    w->wave.ctx = (void *)w->wave.mem; w->wave.mem = NULL; w->wave.read = ram_read;
    return w;
}

/* Engines: tools/gen_engines.py makes four loops for each voice, from idle to near its red line, each at revs of its own (rpm). Those of the
   player's engine are in memory, and one of the nearest rival's; they are read again when the voice changes. */
#define LOOPS 4
enum { RIVAL_LOOP = 2, PIECE = 8192 };
static struct { uint32_t at, len, rpm; } loops[NUM_VOICES][LOOPS]; static int engine_file;
typedef struct { waveform_t w; int16_t *s; int voice, k; uint32_t have; } slot_t;     /* have: bytes read so far */
static slot_t mine[LOOPS], theirs;

static void slot_read(slot_t *l, uint32_t most)
{
    const uint32_t all = loops[l->voice][l->k].len * 2; uint32_t n = all - l->have; if (n > most) n = most; if (!n) return;
    dfs_seek(engine_file, sizeof loops + loops[l->voice][l->k].at * 2 + l->have, SEEK_SET); dfs_read((uint8_t *)l->s + l->have, 1, n, engine_file); l->have += n;
}
static bool slot_ready(const slot_t *l) { return l->voice >= 0 && l->have == loops[l->voice][l->k].len * 2; }
/* the channel must have stopped: the mixer reads from the memory that is written over */
static void slot_set(slot_t *l, int voice)
{
    const int n = loops[voice][l->k].len; l->voice = voice; l->have = 0;
    l->w = (waveform_t){ .name = "engine", .bits = 16, .channels = 1, .frequency = 22050, .len = n, .loop_len = n, .read = ram_read, .ctx = l->s };
}
static void engines_load(void)
{
    engine_file = dfs_open("/engines.bin"); assertf(engine_file >= 0, "no engines.bin"); dfs_read(loops, 1, sizeof loops, engine_file);
    for (int k = 0; k < LOOPS; k++) {
        uint32_t most = 0; for (int v = 0; v < NUM_VOICES; v++) if (loops[v][k].len > most) most = loops[v][k].len;
        mine[k] = (slot_t){ .s = memalign(16, 16 + most * 2), .voice = -1, .k = k };
        if (k == RIVAL_LOOP) theirs = (slot_t){ .s = memalign(16, 16 + most * 2), .voice = -1, .k = k };
    }
}

/* The radio's music takes half a megabyte, too much to keep: about a second of it is in memory, and each frame a piece follows straight from
   the cartridge while the game goes on (streaming it as a wav64 took 1 ms of every frame). RING and PART are samples, in whole cache lines */
enum { RING = 16384, PART = 1024 };
static struct { waveform_t w; pi_addr_t rom; int16_t *ring; int len, at, on_its_way; uint32_t from, to; } radio;       /* from, to: what is in the ring, counted on and on; at: where in the music `from` is */
static void radio_arrived(void) { if (radio.on_its_way) { dma_wait(); radio.to += radio.on_its_way; radio.on_its_way = 0; } }
static void radio_order(void)
{
    const int pos = (radio.at + (int)(radio.to - radio.from) + radio.len) % radio.len, slot = radio.to % RING; int n = PART; if (n > radio.len - pos) n = radio.len - pos; if (n > RING - slot) n = RING - slot;
    data_cache_hit_writeback_invalidate(radio.ring + slot, n * 2); dma_read_async(radio.ring + slot, radio.rom + pos * 2, n * 2); radio.on_its_way = n;
}
static void radio_read(void *ctx, samplebuffer_t *sbuf, int wpos, int wlen, bool seeking)
{
    if (wpos != radio.at) { radio_arrived(); radio.at = wpos; radio.from = wpos & 7; radio.to = 0; }        /* it starts anew */
    while (wlen > 0) {
        while ((int)(radio.to - radio.from) <= 0) { if (!radio.on_its_way) radio_order(); radio_arrived(); }          /* the ring has run dry */
        const int slot = radio.from % RING; int n = radio.to - radio.from; if (n > wlen) n = wlen; if (n > SAMPLEBUFFER_MARGIN_UNITS) n = SAMPLEBUFFER_MARGIN_UNITS; if (n > RING - slot) n = RING - slot; if (n > radio.len - radio.at) n = radio.len - radio.at;
        memcpy(samplebuffer_append(sbuf, n), radio.ring + slot, n * 2); radio.from += n; wlen -= n; radio.at += n; if (radio.at == radio.len) radio.at = 0;
    }
}
static void radio_fill(void) { if (!mixer_ch_playing(CH_RADIO)) return; radio_arrived(); if ((int)(radio.to - radio.from) < RING - 2 * PART) radio_order(); }
static void radio_load(void)
{
    const int f = dfs_open("/radio.bin"); assertf(f >= 0, "no radio.bin"); radio.len = dfs_size(f) / 2; dfs_close(f); radio.rom = dfs_rom_addr("/radio.bin"); radio.ring = memalign(16, RING * 2);
    radio.w = (waveform_t){ .name = "radio", .bits = 16, .channels = 1, .frequency = 14700, .len = radio.len, .loop_len = radio.len, .read = radio_read };
}

/* how loud each loop is at these revs: they fade into each other between their own, never more than two at a time */
static void engine_mix(int voice, float rpm, float w[LOOPS])
{
    float x = 0, sum = 0; for (int k = 0; k < LOOPS - 1; k++) x += CLAMP((rpm - loops[voice][k].rpm) / (float)(loops[voice][k + 1].rpm - loops[voice][k].rpm), 0, 1);
    for (int k = 0; k < LOOPS; k++) sum += w[k] = CLAMP((.72f - fabsf(x - k)) / .44f, 0, 1);
    for (int k = 0; k < LOOPS; k++) w[k] /= sum;
}
static void my_engine(int voice, const float w[LOOPS])
{
    if (voice != mine[0].voice) for (int k = 0; k < LOOPS; k++) { if (mixer_ch_playing(CH_ENGINE + k)) mixer_ch_stop(CH_ENGINE + k); slot_set(&mine[k], voice); }
    /* what is heard now at once, the rest a piece each frame */
    for (int k = 0; k < LOOPS; k++) if (w[k] > 0) slot_read(&mine[k], UINT32_MAX);
    for (int k = 0; k < LOOPS; k++) if (!slot_ready(&mine[k])) { slot_read(&mine[k], PIECE); break; }
}

/* every other sound stays in memory (about 1 MB): reading them from the cartridge as they play cost about 1 ms a frame each */
void sound_init(void)
{
    audio_init(26000, 4); mixer_init(NUM_CH);
    for (int k = 0; k < NUM_CH; k++) {
        mixer_ch_set_limits(k, 0, NAME[k] || k >= CH_MUSIC ? 32000 : 48000, 0); if (!NAME[k]) continue;
        char b[40]; sprintf(b, "rom:/audio/%s.wav64", NAME[k]); wav[k] = load_ram(b);
        if (k < CH_HIT || k == CH_WHISTLE || k == CH_SIREN) wav64_set_loop(wav[k], true);
    }
    engines_load(); radio_load(); flutter = load_ram("rom:/audio/flutter.wav64"); pssh = load_ram("rom:/audio/pssh.wav64");
    for (int k = 0; k < NUM_SND; k++) { char b[40]; sprintf(b, "rom:/audio/%s.wav64", UI_NAME[k]); ui[k] = load_ram(b); }
}

/* a loop at this volume and pitch; silent ones are stopped, since every channel costs mixing time */
static void loop_wave(waveform_t *w, int ch, float v, float freq)
{
    bool on = mixer_ch_playing(ch);
    if (v < 0.004f) { if (on) mixer_ch_stop(ch); return; }
    if (!on) mixer_ch_play(ch, w);
    vol(ch, v, v);
    if (freq > 0) mixer_ch_set_freq(ch, freq);
}

static void loop(int ch, float v, float freq) { loop_wave(&wav[ch]->wave, ch, v, freq); }

void sound_car(const car_t *c, int vehicle, float throttle, bool paused)
{
    const int voice = VOICE[vehicle]; float m = paused ? 0 : far_vol, w[LOOPS], r = c->rpm; engine_mix(voice, r, w); my_engine(voice, w);
    load += (throttle - load) * 0.25f;
    for (int k = 0; k < LOOPS; k++) {
        float v = sqrtf(w[k]) * (0.20f + 0.26f * load) * m;
        loop_wave(&mine[k].w, CH_ENGINE + k, v, CLAMP(22050.0f * far_pitch * r / loops[voice][k].rpm, 4000, 47000));
    }
    float want = c->slip * fminf(1, c->speed * 0.12f); if (want < 0.12f) want = 0;
    skid += (want - skid) * 0.3f; loop(CH_SKID, skid * .30f * m, 19000 + 3500 * skid + c->speed * 40);
    float wd = fminf(1, c->speed / 60); wd *= wd * .55f * m; loop(CH_WIND, wd, 0);
    nitro += ((c->nitro_on ? 1 : 0) - nitro) * 0.2f; loop(CH_NITRO, nitro * .34f * m, 0);
    static bool wrecked; if (c->wreck > 0 && !wrecked) { wav64_play(wav[CH_HIT], CH_HIT); mixer_ch_set_freq(CH_HIT, 9000); vol(CH_HIT, .8f * fminf(1, far_vol), .8f * fminf(1, far_vol)); }      /* long and deep */
    else if (c->wreck <= 0 && c->hit > hit + 1.5f) { float v = fminf(.68f, c->hit * .07f) * fminf(1, far_vol); wav64_play(wav[CH_HIT], CH_HIT); vol(CH_HIT, v, v); }
    hit = c->hit; wrecked = c->wreck > 0;
    if (c->gear != gear && c->gear > 1 && throttle > .3f) { wav64_play(wav[CH_SHIFT], CH_SHIFT); vol(CH_SHIFT, .30f * m, .30f * m); }
    gear = c->gear;
}

void sound_land(float v) { v = fminf(.5f, v * .06f); wav64_play(wav[CH_HIT], CH_HIT); mixer_ch_set_freq(CH_HIT, 13000); vol(CH_HIT, v, v); }

void sound_crash(float v, float far) { v = fminf(.55f, v * .05f) / (1 + far * .08f); if (v < .05f || mixer_ch_playing(CH_HIT)) return; wav64_play(wav[CH_HIT], CH_HIT); mixer_ch_set_freq(CH_HIT, 19000 + (int)(v * 9000)); vol(CH_HIT, v, v); }

void sound_play(int which) { wav64_play(ui[which], CH_UI); vol(CH_UI, .36f, .36f); }

void sound_rival(const car_t *r, int vehicle, float dist, float side)
{
    float v = r && dist < 60 ? .34f / (1 + dist * .10f) : 0;
    if (v > 0 && VOICE[vehicle] != theirs.voice) { if (mixer_ch_playing(CH_RIVAL)) mixer_ch_stop(CH_RIVAL); slot_set(&theirs, VOICE[vehicle]); }
    if (!slot_ready(&theirs)) { if (v > 0) slot_read(&theirs, PIECE); return; }      /* heard a few frames later */
    loop_wave(&theirs.w, CH_RIVAL, v, r ? CLAMP(22050.0f * r->rpm / loops[theirs.voice][RIVAL_LOOP].rpm, 4000, 47000) : 0);
    if (v > 0.004f) vol(CH_RIVAL, v * (1 - .6f * side), v * (1 + .6f * side));
}

/* A small turbo whistles high and lets go with a soft pssh, a middle one has a blow-off valve, and a big one spools deeper and flutters. */
void sound_turbo(float boost, float psi, float flow)
{
    static bool ready; const float big = CLAMP((psi - 6) / 12, 0, 1), away = fminf(1, far_vol);
    loop(CH_WHISTLE, psi > 0 && boost > .12f ? (boost - .12f) * (.094f + .106f * big) * away : 0, (8500 + 17500 * boost) * (1.22f - .32f * big));
    if (flow > .3f && boost > .4f) ready = true;
    if (ready && flow <= 0) {
        ready = false; const int size = psi < 8.2f ? 0 : psi < 15.5f ? 1 : 2; const float v = (float[]){ .28f, .48f, .62f }[size] * (.55f + .45f * boost) * away;
        wav64_play(size == 0 ? pssh : size == 1 ? wav[CH_BLOW] : flutter, CH_BLOW); mixer_ch_set_freq(CH_BLOW, 22050 * (.94f + .11f * (rand() & 255) / 255)); vol(CH_BLOW, v, v);
    }
}

void sound_siren(float v, float side, float pitch) { loop(CH_SIREN, v, 11025 * pitch); if (v >= .004f) vol(CH_SIREN, v * (1 - .5f * side), v * (1 + .5f * side)); }

/* The horn, one for each vehicle. A horn is two or three notes at once, made here as one short loop that is worked out when the vehicle changes;
   how often each note goes round in the loop sets the chord, the speed at which it plays the pitch. A tune plays that loop at several speeds. */
enum { HORN_LEN = 2048 };
#define COUNT(a) (int)(sizeof(a) / sizeof(a[0]))
typedef enum { STEADY, TWICE, HI_LO, AHOOGA, FANFARE, CAVALRY, TRUCK, RISING } tune_t;       /* those from FANFARE on, but TRUCK, are played to the end */
static const struct { uint8_t note[3]; uint16_t low; uint8_t edge, tune; } HORN[NUM_VEHICLES] = {         /* low: the first note in Hz; edge: how shrill, 0 to 9 */
    [V_TENSHI]     = { { 40, 50 }, 420, 4, STEADY },          [V_NORDEN]     = { { 42, 50 }, 335, 5, STEADY },           [V_ESTATE]     = { { 45, 60 }, 300, 4, STEADY },
    [V_RANCHER]    = { { 32, 40 }, 310, 7, STEADY },          [V_OUTLAW]     = { { 40, 50, 60 }, 262, 6, STEADY },        [V_RONIN]      = { { 40, 60 }, 494, 5, TWICE },
    [V_TERRANE]    = { { 40, 48 }, 370, 3, STEADY },          [V_HAULMASTER] = { { 24, 30, 36 }, 147, 6, TRUCK },         [V_PARCEL]     = { { 44 }, 392, 6, STEADY },
    [V_WASP]       = { { 60 }, 620, 8, TWICE },               [V_GRILLO]     = { { 48, 61 }, 555, 7, STEADY },            [V_ARASHI]     = { { 50, 60 }, 440, 6, TWICE },
    [V_N60]        = { { 40, 53 }, 330, 5, STEADY },          [V_VIGILANTE]  = { { 24, 30, 36 }, 233, 8, CAVALRY },      [V_KOMET]      = { { 40, 50 }, 466, 3, STEADY },
    [V_RAIJIN]     = { { 40, 50, 60 }, 415, 5, RISING },      [V_TANUKI]     = { { 56 }, 520, 5, TWICE },                 [V_RIDGEBACK]  = { { 30, 36, 45 }, 220, 7, STEADY },
    [V_COPPERHEAD] = { { 32, 40, 48 }, 277, 7, FANFARE },     [V_SANDSTORM]  = { { 30, 40 }, 247, 8, AHOOGA },            [V_KURIER]     = { { 45, 54 }, 370, 6, HI_LO },
    [V_IRONSIDE]   = { { 20, 25, 30 }, 117, 7, TRUCK },       [V_YAMA]       = { { 40, 47 }, 400, 4, TWICE },             [V_SIDEWINDER] = { { 34 }, 196, 9, AHOOGA },
    [V_GIPFEL]     = { { 40, 50 }, 350, 6, HI_LO },           [V_MASTINO]    = { { 30, 40, 50 }, 311, 6, HI_LO },         [V_FRECCIA]    = { { 50, 63 }, 587, 6, STEADY },
    [V_TEMPESTA]   = { { 60, 75, 90 }, 523, 6, FANFARE },     [V_COMET]      = { { 36, 45, 54 }, 294, 5, RISING },        [V_IMPERATORE] = { { 40, 50, 60 }, 392, 7, CAVALRY },
};
/* the tunes: how high each step is against the first note, and how long */
static const struct { float up, s; } FAN[] = { { 1, .13f }, { 1.26f, .13f }, { 1.5f, .13f }, { 2, .42f } }, CAV[] = { { .75f, .12f }, { 1, .12f }, { 1.26f, .12f }, { 1.5f, .24f }, { 1.26f, .12f }, { 1.5f, .46f } }, RISE[] = { { 1, .16f }, { 1.335f, .16f }, { 1.5f, .34f } };
static struct { waveform_t w; int16_t *s; int veh; float t, v; bool rests; } horn = { .veh = -1 };

/* For the mixer the loop goes round 64 times. One that fits into its buffer whole is kept there instead, and the wait for that, in the middle
   of a frame, stopped the game (RSP crash in rspq_highpri_sync): no loop here may be shorter than about 5000 samples. */
static void horn_read(void *ctx, samplebuffer_t *sbuf, int wpos, int wlen, bool seeking)
{
    while (wlen > 0) {
        const int p = wpos & (HORN_LEN - 1); int n = wlen < SAMPLEBUFFER_MARGIN_UNITS ? wlen : SAMPLEBUFFER_MARGIN_UNITS; if (n > HORN_LEN - p) n = HORN_LEN - p;
        memcpy(samplebuffer_append(sbuf, n), (const int16_t *)ctx + p, n * 2); wpos += n; wlen -= n;
    }
}
static void horn_make(int veh)
{
    float *x = calloc(HORN_LEN, sizeof *x), sine[HORN_LEN / 4 + 1], most = 0; const float first = HORN[veh].low, edge = HORN[veh].edge / 9.0f;
    for (int k = 0; k <= HORN_LEN / 4; k++) sine[k] = sinf(k * 6.2831853f / HORN_LEN);
    for (int q = 0; q < 3 && HORN[veh].note[q]; q++) for (int h = 1; h <= 24; h++) {
        const int turns = HORN[veh].note[q] * h; const float f = first * turns / HORN[veh].note[0], bell = (f - 2300) / 1000; if (f > 7000 || turns > HORN_LEN / 3) break;
        const float a = powf(h, -1.5f + .9f * edge) * (1 + 2.2f * edge * expf(-bell * bell)) * (h == 1 ? .8f : 1); int at = q * 331 + h * h * 97;       /* apart, so that they do not all peak at once */
        for (int k = 0; k < HORN_LEN; k++, at += turns) { const int p = at & (HORN_LEN - 1), m = p & (HORN_LEN / 2 - 1), z = m > HORN_LEN / 4 ? HORN_LEN / 2 - m : m; x[k] += p < HORN_LEN / 2 ? a * sine[z] : -a * sine[z]; }
    }
    for (int k = 0; k < HORN_LEN; k++) most = fmaxf(most, fabsf(x[k]));
    for (int k = 0; k < HORN_LEN; k++) horn.s[k] = x[k] / most * 30000;
    free(x); horn.veh = veh; horn.t = -1; horn.w = (waveform_t){ .name = "horn", .bits = 16, .channels = 1, .frequency = 22050, .len = HORN_LEN * 64, .loop_len = HORN_LEN * 64, .read = horn_read, .ctx = horn.s };
}

/* the horn of this vehicle while `on`; a short press still gives a whole beep, or the whole tune */
void sound_horn(int vehicle, bool on, float dt)
{
    if (!horn.s) horn.s = memalign(16, HORN_LEN * 2);
    if (horn.veh != vehicle) { if (mixer_ch_playing(CH_HORN)) mixer_ch_stop(CH_HORN); horn.v = 0; horn_make(vehicle); }        /* not at the first press: it takes about a frame */
    if (horn.t < 0) { if (!on) horn.rests = false; if (!on || horn.rests) return; horn.t = 0; } else horn.t += dt;
    const float t = horn.t; float up = 1, want = 1; bool over = !on && t > .14f;
    switch (HORN[vehicle].tune) {
        case TWICE: if (t > .10f && t < .17f) want = 0; over = !on && t > .30f; break;                      /* beep-beep, and held on after that */
        case HI_LO: up = fmodf(t, .7f) < .35f ? 1.26f : 1; over = !on && t > .7f; break;
        case AHOOGA: up = t < .22f ? .72f + 1.6f * t : t < .55f ? 1.55f : fmaxf(.62f, 1.55f - 2.6f * (t - .55f)); over = t > .95f; break;
        case TRUCK: up = .94f + .06f * fminf(1, t * 9); over = !on && t > .25f; break;                     /* the air has to build up */
        case FANFARE: case CAVALRY: case RISING: {
            const int n = HORN[vehicle].tune == FANFARE ? COUNT(FAN) : HORN[vehicle].tune == CAVALRY ? COUNT(CAV) : COUNT(RISE); float at = 0; over = true;
            for (int k = 0; k < n && over; k++) { const float s = HORN[vehicle].tune == FANFARE ? FAN[k].s : HORN[vehicle].tune == CAVALRY ? CAV[k].s : RISE[k].s; up = HORN[vehicle].tune == FANFARE ? FAN[k].up : HORN[vehicle].tune == CAVALRY ? CAV[k].up : RISE[k].up;
                over = t >= at + s && !(on && k == n - 1); if (!over && t > at + s - .025f && k < n - 1) want = 0; at += s; }         /* the last note is held as long as the button is */
        } break;
        default: break;
    }
    if (over) want = 0;
    horn.v += CLAMP(want - horn.v, -dt * 28, dt * 40);
    if (over && horn.v <= 0) { horn.t = -1; horn.rests = on; }          /* an old bulb horn needs a new squeeze */
    loop_wave(&horn.w, CH_HORN, fmaxf(horn.v * .30f, over ? 0 : .005f) * fminf(1, far_vol), HORN[vehicle].low * up * HORN_LEN / HORN[vehicle].note[0]);
}

void sound_radio(float v) { radio_fill(); loop_wave(&radio.w, CH_RADIO, v, 0); }

void sound_away(float v, float pitch) { far_vol = v; far_pitch = pitch; }
void sound_hush(void) { for (int k = 0; k < CH_MUSIC; k++) if (mixer_ch_playing(k)) mixer_ch_stop(k); skid = nitro = load = 0; }

static wav64_t *score[3]; static int playing;
void sound_music(int which)
{
    if (which == playing && (which != MUSIC_FILM)) { if (which) vol(CH_MUSIC, .62f, .62f); return; }
    if (mixer_ch_playing(CH_MUSIC)) mixer_ch_stop(CH_MUSIC);
    playing = which; if (!which) return;
    if (!score[which]) score[which] = wav64_load(which == MUSIC_FILM ? "rom:/audio/film.wav64" : "rom:/audio/title.wav64", NULL);
    wav64_play(score[which], CH_MUSIC); mixer_ch_set_freq(CH_MUSIC, audio_get_frequency());        /* sample for sample: resampling folds the cymbals down into a hiss */
    vol(CH_MUSIC, .62f, .62f);
}
float sound_film_time(void)
{
    if (playing != MUSIC_FILM || !mixer_ch_playing(CH_MUSIC)) return -1;
    return mixer_ch_get_pos(CH_MUSIC) / audio_get_frequency() - audio_get_buffer_length() * 3.5f / audio_get_frequency();          /* what is mixed waits in the queue first */
}
bool sound_music_over(void) { return !mixer_ch_playing(CH_MUSIC); }
