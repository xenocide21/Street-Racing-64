#include <libdragon.h>
#include <malloc.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "sound.h"
#include "city.h"
#include "garage.h"

enum { CH_ENGINE, CH_ENGINE_LAST = CH_ENGINE + 3, CH_SKID, CH_WIND, CH_NITRO, CH_HIT, CH_SHIFT, CH_RIVAL, CH_WHISTLE, CH_BLOW, CH_RADIO, CH_SIREN, CH_HORN, CH_HORN_END, CH_UI, CH_MUSIC, CH_MUSIC_RIGHT, NUM_CH };
static wav64_t *wav[NUM_CH], *flutter, *pssh;
static const char *const NAME[NUM_CH] = { NULL, NULL, NULL, NULL, "skid", "wind", "nitro", "crash", "shift", NULL, "whistle", "blowoff", NULL, "siren", NULL, NULL, "move", NULL, NULL };        /* the engines are below */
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

/* Every other sound stays in memory: reading them from the cartridge as they play cost about 1 ms a frame each. The jingles, signals and
   blow-off valves, which sound now and then, do come from there: in memory they took 330 KB, and after the whole film the title ran out of it. */
void sound_init(void)
{
    audio_init(26000, 4); mixer_init(NUM_CH);
    for (int k = 0; k < NUM_CH; k++) {
        mixer_ch_set_limits(k, 0, NAME[k] || k >= CH_MUSIC ? 32000 : k == CH_HORN || k == CH_HORN_END ? 38000 : 48000, 0); if (!NAME[k]) continue;
        char b[40]; sprintf(b, "rom:/audio/%s.wav64", NAME[k]); wav[k] = k == CH_BLOW ? wav64_load(b, NULL) : load_ram(b);
        if (k < CH_HIT || k == CH_WHISTLE || k == CH_SIREN) wav64_set_loop(wav[k], true);
    }
    engines_load(); radio_load(); flutter = wav64_load("rom:/audio/flutter.wav64", NULL); pssh = wav64_load("rom:/audio/pssh.wav64", NULL);
    for (int k = 0; k < NUM_SND; k++) { char b[40]; sprintf(b, "rom:/audio/%s.wav64", UI_NAME[k]); ui[k] = k == SND_CHECK || k == SND_MOVE ? load_ram(b) : wav64_load(b, NULL); }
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
    load += (throttle - load) * 0.25f * THIRTIETHS;
    for (int k = 0; k < LOOPS; k++) {
        float v = sqrtf(w[k]) * (0.20f + 0.26f * load) * m;
        loop_wave(&mine[k].w, CH_ENGINE + k, v, CLAMP(22050.0f * far_pitch * r / loops[voice][k].rpm, 4000, 47000));
    }
    float want = c->slip * fminf(1, c->speed * 0.12f); if (want < 0.12f) want = 0;
    skid += (want - skid) * 0.3f * THIRTIETHS; loop(CH_SKID, skid * .30f * m, 19000 + 3500 * skid + c->speed * 40);
    float wd = fminf(1, c->speed / 60); wd *= wd * .55f * m; loop(CH_WIND, wd, 0);
    nitro += ((c->nitro_on ? 1 : 0) - nitro) * 0.2f * THIRTIETHS; loop(CH_NITRO, nitro * .34f * m, 0);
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

/* The horn, from recordings of real ones: tools/gen_horns.py. A maker fits the same one to all of its vehicles, but a truck has an air horn, the old pickup
   a hand-me-down that goes ahooga and the van a trumpet that plays a tune. Each is its start, a loop while the button is held, and its end with the echo;
   the one of the player's vehicle is in memory. The loop must stay longer than the mixer's buffer (some 6000 samples): one that fits in whole is kept
   there instead, and the wait for that, in the middle of a frame, stops the game (RSP crash in rspq_highpri_sync). */
#define COUNT(a) (int)(sizeof(a) / sizeof(a[0]))
enum { HORN_KAZE, HORN_NORDEN, HORN_BRANNOCK, HORN_ORYX, HORN_HALCYON, HORN_WASP, HORN_ALBARO, HORN_HOSHU, HORN_STRAUBEN, HORN_GALLUCCI, HORN_TRUCK, HORN_BIG, HORN_AHOOGA, HORN_TRUMPET, NUM_HORNS };
static const uint8_t HORN[NUM_MAKES] = { [MAKE_KAZE] = HORN_KAZE, [MAKE_NORDEN] = HORN_NORDEN, [MAKE_BRANNOCK] = HORN_BRANNOCK, [MAKE_ORYX] = HORN_ORYX, [MAKE_HALCYON] = HORN_HALCYON,
    [MAKE_WASP] = HORN_WASP, [MAKE_ALBARO] = HORN_ALBARO, [MAKE_HOSHU] = HORN_HOSHU, [MAKE_STRAUBEN] = HORN_STRAUBEN, [MAKE_GALLUCCI] = HORN_GALLUCCI };
static int horn_of(int v) { return v == V_HAULMASTER ? HORN_TRUCK : v == V_IRONSIDE ? HORN_BIG : v == V_RANCHER ? HORN_AHOOGA : v == V_PARCEL ? HORN_TRUMPET : HORN[VEHICLES[v].make]; }
static const struct { float up, s; } TUNE[] = { { 1, .13f }, { 1, .13f }, { 1, .13f }, { 1.335f, .30f }, { 1.682f, .22f }, { 1, .13f }, { 1, .13f }, { 1, .13f }, { 1.335f, .30f }, { 1.682f, .30f } };         /* up: against the trumpet's own note */
static struct { uint32_t at, len, loop, tail; } horns[NUM_HORNS]; static struct { waveform_t w, end; int16_t *s; int file, which, note; float t, v; bool rests; } horn = { .which = -1, .t = -1 };

static void horn_load(int which)
{
    if (!horn.s) {
        horn.file = dfs_open("/horns.bin"); assertf(horn.file >= 0, "no horns.bin"); dfs_read(horns, 1, sizeof horns, horn.file);
        uint32_t most = 0; for (int k = 0; k < NUM_HORNS; k++) if (horns[k].len + horns[k].tail > most) most = horns[k].len + horns[k].tail;
        horn.s = memalign(16, 16 + most * 2);
    }
    for (int k = CH_HORN; k <= CH_HORN_END; k++) if (mixer_ch_playing(k)) mixer_ch_stop(k);         /* the mixer reads from the memory that is written over */
    dfs_seek(horn.file, sizeof horns + horns[which].at * 2, SEEK_SET); dfs_read(horn.s, 1, (horns[which].len + horns[which].tail) * 2, horn.file); horn.which = which; horn.t = -1;
    horn.w = (waveform_t){ .name = "horn", .bits = 16, .channels = 1, .frequency = 22050, .len = horns[which].len, .loop_len = horns[which].loop, .read = ram_read, .ctx = horn.s };
    horn.end = (waveform_t){ .name = "horn's end", .bits = 16, .channels = 1, .frequency = 22050, .len = horns[which].tail, .read = ram_read, .ctx = horn.s + horns[which].len };
}

/* the horn of this vehicle while `on`; a short press still gives a whole beep, or the whole tune */
void sound_horn(int vehicle, bool on, float dt)
{
    const int which = horn_of(vehicle); const float loud = .48f * fminf(1, far_vol); if (horn.which != which) horn_load(which);          /* not at the first press: it takes a few ms */
    if (horn.t < 0) {
        if (!on) horn.rests = false;
        if (!on || horn.rests) return;
        horn.t = 0; horn.note = 0; horn.v = 1; if (mixer_ch_playing(CH_HORN)) mixer_ch_stop(CH_HORN); mixer_ch_play(CH_HORN, &horn.w); mixer_ch_set_freq(CH_HORN, 22050); vol(CH_HORN, loud, loud); return;
    }
    horn.t += dt;
    if (which == HORN_AHOOGA) { if (!mixer_ch_playing(CH_HORN)) { horn.t = -1; horn.rests = on; } else vol(CH_HORN, loud, loud); return; }        /* it needs a new push */
    bool over = !on && horn.t > .11f;
    if (which == HORN_TRUMPET) {
        over = false;
        if (horn.t >= TUNE[horn.note].s && !(on && horn.note == COUNT(TUNE) - 1)) {
            if (horn.note == COUNT(TUNE) - 1) over = true;
            else { horn.t -= TUNE[horn.note++].s; mixer_ch_stop(CH_HORN); mixer_ch_play(CH_HORN, &horn.w); mixer_ch_set_freq(CH_HORN, 22050 * TUNE[horn.note].up); }
        }
    }
    if (over && horn.v == 1) { mixer_ch_play(CH_HORN_END, &horn.end); mixer_ch_set_freq(CH_HORN_END, 22050 * (which == HORN_TRUMPET ? TUNE[horn.note].up : 1)); vol(CH_HORN_END, loud, loud); }       /* it takes over within a frame or two */
    if (over || horn.v < 1) horn.v -= dt * 20;
    if (horn.v <= 0) { mixer_ch_stop(CH_HORN); horn.t = -1; horn.rests = on; } else vol(CH_HORN, loud * horn.v, loud * horn.v);
}

void sound_radio(float v) { radio_fill(); loop_wave(&radio.w, CH_RADIO, v, 0); }

void sound_away(float v, float pitch) { far_vol = v; far_pitch = pitch; }
void sound_hush(void) { for (int k = 0; k < CH_MUSIC; k++) if (mixer_ch_playing(k)) mixer_ch_stop(k); skid = nitro = load = 0; }

static wav64_t *score[3]; static int playing;
void sound_music(int which)
{
    if (which == playing && (which != MUSIC_FILM)) { if (which) vol(CH_MUSIC, .62f, .62f); return; }
    if (mixer_ch_playing(CH_MUSIC)) mixer_ch_stop(CH_MUSIC);
    if (score[MUSIC_FILM] && which != MUSIC_FILM) { wav64_close(score[MUSIC_FILM]); score[MUSIC_FILM] = NULL; }         /* seen once, as a rule */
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
