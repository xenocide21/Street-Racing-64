#include <libdragon.h>
#include <math.h>
#include "sound.h"
#include "city.h"

enum { CH_LO, CH_MID, CH_HI, CH_SKID, CH_WIND, CH_NITRO, CH_HIT, CH_SHIFT, CH_RIVAL, CH_RADIO, CH_UI, NUM_CH };
static wav64_t *wav[NUM_CH];
static const char *const NAME[NUM_CH] = { "engine_lo", "engine_mid", "engine_hi", "skid", "wind", "nitro", "crash", "shift", "engine_mid", "radio", "move" };
static wav64_t *ui[NUM_SND];
static const char *const UI_NAME[NUM_SND] = { "count", "go", "check", "move", "no", "buy", "win", "lose" };
static const float BASE[3] = { 1600, 3400, 6200 };     /* rpm each engine loop was made at */
static float load, skid, nitro;
static int gear = 1; static float hit;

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

/* every sound stays in memory (about 1 MB): reading them from the cartridge as they play cost about 1 ms a frame each */
void sound_init(void)
{
    audio_init(26000, 4); mixer_init(NUM_CH);
    for (int k = 0; k < NUM_CH; k++) {
        char b[40]; sprintf(b, "rom:/audio/%s.wav64", NAME[k]); wav[k] = load_ram(b);
        mixer_ch_set_limits(k, 0, k <= CH_HI || k == CH_RIVAL ? 48000 : 32000, 0);
        if (k < CH_HIT || k == CH_RIVAL || k == CH_RADIO) wav64_set_loop(wav[k], true);
    }
    for (int k = 0; k < NUM_SND; k++) { char b[40]; sprintf(b, "rom:/audio/%s.wav64", UI_NAME[k]); ui[k] = load_ram(b); }
}

/* a loop at this volume and pitch; silent ones are stopped, since every channel costs mixing time */
static void loop(int ch, float vol, float freq)
{
    bool on = mixer_ch_playing(ch);
    if (vol < 0.004f) { if (on) mixer_ch_stop(ch); return; }
    if (!on) wav64_play(wav[ch], ch);
    mixer_ch_set_vol(ch, vol, vol);
    if (freq > 0) mixer_ch_set_freq(ch, freq);
}

void sound_car(const car_t *c, const carspec_t *s, float throttle, bool paused)
{
    float m = paused ? 0 : 1;
    load += (throttle - load) * 0.25f;
    /* three recordings cross-faded, each kept near its own pitch */
    float w[3], r = c->rpm;
    w[0] = 1 - (r - 1900) / 1100; w[2] = (r - 4300) / 1400;
    w[0] = CLAMP(w[0], 0, 1); w[2] = CLAMP(w[2], 0, 1); w[1] = 1 - fmaxf(w[0], w[2]);
    for (int k = 0; k < 3; k++) {
        float v = sqrtf(w[k]) * (0.20f + 0.26f * load) * m;
        loop(k, v, CLAMP(22050.0f * r / BASE[k], 4000, 47000));
    }
    float want = c->slip * fminf(1, c->speed * 0.12f); if (want < 0.12f) want = 0;
    skid += (want - skid) * 0.3f; loop(CH_SKID, skid * .30f * m, 19000 + 3500 * skid + c->speed * 40);
    float wd = fminf(1, c->speed / 60); wd *= wd * .55f * m; loop(CH_WIND, wd, 0);
    nitro += ((c->nitro_on ? 1 : 0) - nitro) * 0.2f; loop(CH_NITRO, nitro * .34f * m, 0);
    if (c->hit > hit + 1.5f) { float v = fminf(.68f, c->hit * .07f); wav64_play(wav[CH_HIT], CH_HIT); mixer_ch_set_vol(CH_HIT, v, v); }
    hit = c->hit;
    if (c->gear != gear && c->gear > 1 && throttle > .3f) { wav64_play(wav[CH_SHIFT], CH_SHIFT); mixer_ch_set_vol(CH_SHIFT, .30f * m, .30f * m); }
    gear = c->gear;
}

void sound_land(float v) { v = fminf(.5f, v * .06f); wav64_play(wav[CH_HIT], CH_HIT); mixer_ch_set_freq(CH_HIT, 13000); mixer_ch_set_vol(CH_HIT, v, v); }

void sound_play(int which) { wav64_play(ui[which], CH_UI); mixer_ch_set_vol(CH_UI, .36f, .36f); }

void sound_rival(const car_t *r, float dist, float side)
{
    float v = r && dist < 60 ? .34f / (1 + dist * .10f) : 0;
    loop(CH_RIVAL, v, r ? CLAMP(22050.0f * r->rpm / BASE[1], 4000, 47000) : 0);
    if (v > 0.004f) mixer_ch_set_vol(CH_RIVAL, v * (1 - .6f * side), v * (1 + .6f * side));
}

void sound_radio(float v) { loop(CH_RADIO, v, 0); }
