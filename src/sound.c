#include <libdragon.h>
#include <malloc.h>
#include <math.h>
#include "sound.h"
#include "city.h"
#include "garage.h"

enum { CH_LO, CH_MID, CH_HI, CH_SKID, CH_WIND, CH_NITRO, CH_HIT, CH_SHIFT, CH_RIVAL, CH_WHISTLE, CH_BLOW, CH_RADIO, CH_UI, CH_MUSIC, CH_MUSIC_RIGHT, NUM_CH };
static wav64_t *wav[NUM_CH], *flutter;
static const char *const NAME[NUM_CH] = { NULL, NULL, NULL, "skid", "wind", "nitro", "crash", "shift", NULL, "whistle", "blowoff", "radio", "move", NULL, NULL };        /* the engines are below */
static wav64_t *ui[NUM_SND];
static const char *const UI_NAME[NUM_SND] = { "count", "go", "check", "move", "no", "buy", "win", "lose" };
static const float BASE[3] = { 1600, 3400, 6200 };     /* rpm each engine loop was made at */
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

/* Engines: tools/gen_audio.py makes three loops for each voice, for low, middle and high revs. The middle ones all stay in
   memory, since any rival may come near; the other two only for the player's engine. */
static struct { waveform_t w[3]; int voice; } mine = { .voice = -1 };
static waveform_t mid[NUM_VOICES];
static struct { uint32_t at, len; } loops[NUM_VOICES][3]; static int engine_file; static int16_t *low, *high;

static void read_loop(int16_t *to, int voice, int k) { dfs_seek(engine_file, sizeof loops + loops[voice][k].at * 2, SEEK_SET); dfs_read(to, 1, loops[voice][k].len * 2, engine_file); }
static waveform_t loop_of(int16_t *s, int voice, int k) { int n = loops[voice][k].len; return (waveform_t){ .name = "engine", .bits = 16, .channels = 1, .frequency = 22050, .len = n, .loop_len = n, .read = ram_read, .ctx = s }; }
static void engines_load(void)
{
    engine_file = dfs_open("/engines.bin"); assertf(engine_file >= 0, "no engines.bin"); dfs_read(loops, 1, sizeof loops, engine_file);
    uint32_t most = 0; for (int v = 0; v < NUM_VOICES; v++) for (int k = 0; k < 3; k += 2) if (loops[v][k].len > most) most = loops[v][k].len;
    low = memalign(16, 16 + most * 2); high = memalign(16, 16 + most * 2);
    for (int v = 0; v < NUM_VOICES; v++) { int16_t *s = memalign(16, 16 + loops[v][1].len * 2); read_loop(s, v, 1); mid[v] = loop_of(s, v, 1); }
}
static void my_engine(int voice)
{
    if (voice == mine.voice) return;
    for (int k = CH_LO; k <= CH_HI; k++) if (mixer_ch_playing(k)) mixer_ch_stop(k);
    mine.voice = voice; read_loop(low, voice, 0); read_loop(high, voice, 2);
    mine.w[0] = loop_of(low, voice, 0); mine.w[1] = mid[voice]; mine.w[2] = loop_of(high, voice, 2);
}

/* every other sound stays in memory (about 1 MB): reading them from the cartridge as they play cost about 1 ms a frame each */
void sound_init(void)
{
    audio_init(26000, 4); mixer_init(NUM_CH);
    for (int k = 0; k < NUM_CH; k++) {
        mixer_ch_set_limits(k, 0, NAME[k] || k >= CH_MUSIC ? 32000 : 48000, 0); if (!NAME[k]) continue;
        char b[40]; sprintf(b, "rom:/audio/%s.wav64", NAME[k]); wav[k] = load_ram(b);
        if (k < CH_HIT || k == CH_WHISTLE || k == CH_RADIO) wav64_set_loop(wav[k], true);
    }
    engines_load(); flutter = load_ram("rom:/audio/flutter.wav64");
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
    float m = paused ? 0 : far_vol; my_engine(VOICE[vehicle]);
    load += (throttle - load) * 0.25f;
    /* three recordings cross-faded, each kept near its own pitch */
    float w[3], r = c->rpm;
    w[0] = 1 - (r - 1900) / 1100; w[2] = (r - 4300) / 1400;
    w[0] = CLAMP(w[0], 0, 1); w[2] = CLAMP(w[2], 0, 1); w[1] = 1 - fmaxf(w[0], w[2]);
    for (int k = 0; k < 3; k++) {
        float v = sqrtf(w[k]) * (0.20f + 0.26f * load) * m;
        loop_wave(&mine.w[k], k, v, CLAMP(22050.0f * far_pitch * r / BASE[k], 4000, 47000));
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

void sound_play(int which) { wav64_play(ui[which], CH_UI); vol(CH_UI, .36f, .36f); }

void sound_rival(const car_t *r, int vehicle, float dist, float side)
{
    static int voice; if (r && VOICE[vehicle] != voice) { voice = VOICE[vehicle]; if (mixer_ch_playing(CH_RIVAL)) mixer_ch_stop(CH_RIVAL); }
    float v = r && dist < 60 ? .34f / (1 + dist * .10f) : 0;
    loop_wave(&mid[voice], CH_RIVAL, v, r ? CLAMP(22050.0f * r->rpm / BASE[1], 4000, 47000) : 0);
    if (v > 0.004f) vol(CH_RIVAL, v * (1 - .6f * side), v * (1 + .6f * side));
}

void sound_turbo(float boost, float psi, float flow)
{
    static bool ready; const float much = psi / 20;
    /* Keep the air layer clear but under the engine; both release variants now end in a soft whiffle. */
    loop(CH_WHISTLE, boost > .25f ? (boost - .25f) * .18f * CLAMP(much, 0, 1) : 0, 13000 + 11000 * boost);
    if (flow > .3f && boost > .4f) ready = true;
    if (ready && flow <= 0) { ready = false; float v = fminf(.28f, .08f + .20f * boost * CLAMP(much, 0, 1.25f)); wav64_play(psi > 17 ? flutter : wav[CH_BLOW], CH_BLOW); vol(CH_BLOW, v, v); }
}

void sound_radio(float v) { loop(CH_RADIO, v, 0); }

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
