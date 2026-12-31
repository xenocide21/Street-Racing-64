/* libdragon's mixer, as far as src/sound.c uses it. Sound is mixed at the console's rate, 26000 a second, and page/audio.js plays it. */
#include <libdragon.h>
#include <emscripten.h>
#include "utils.h"
#include <string.h>

#define RATE 26000
#define AHEAD 2600              /* samples that wait to be heard: a tenth of a second */
#define CHANNELS 32
#define HELD 4096               /* samples of a wave at hand, for each channel */
#define PIECE 256

EM_JS(int, js_audio_waiting, (void), { return Module.audio.waiting(); });
EM_JS(void, js_audio_push, (const float *p, int n), { Module.audio.push(HEAPF32.subarray(p >> 2, (p >> 2) + n * 2), n); });

typedef struct { waveform_t *w; double pos; float freq, l, r, now_l, now_r; int64_t from, to; int next; bool begun; int16_t *held; } channel_t;      /* pos counts on through the loops; from, to: what is held */
static channel_t ch[CHANNELS]; static float mix[PIECE * 2];

void audio_init(const int f, float latency) { }
int audio_get_frequency(void) { return RATE; }
int audio_get_buffer_length(void) { return AHEAD / 3.5f; }          /* sound_film_time() takes three and a half of these for what is mixed and not yet heard */
void mixer_init(int n) { for (int k = 0; k < CHANNELS; k++) { ch[k].held = malloc(HELD * 2 * 2); ch[k].l = ch[k].r = 1; } }
void mixer_ch_set_limits(int c, int bits, float f, int size) { }
void mixer_ch_play(int c, waveform_t *w) { channel_t *o = &ch[c]; o->w = w; o->pos = 0; o->from = o->to = 0; o->next = 0; o->begun = false; o->freq = w->frequency; }
void mixer_ch_stop(int c) { ch[c].w = NULL; }
bool mixer_ch_playing(int c) { return ch[c].w != NULL; }
void mixer_ch_set_freq(int c, float f) { ch[c].freq = f; }
void mixer_ch_set_vol(int c, float l, float r) { ch[c].l = l; ch[c].r = r; }
double mixer_ch_get_pos(int c) { return ch[c].pos; }

/* waves hand over their samples here, as they do to the console's mixer */
static int16_t *sink;
void *samplebuffer_append(samplebuffer_t *b, int n) { int16_t *p = sink; sink += n; return p; }

static void hold(channel_t *c, int64_t until)
{
    const int k = c->w->channels; const int64_t keep = (int64_t)c->pos - 1;
    if (c->from < keep) { const int64_t drop = keep > c->to ? c->to - c->from : keep - c->from; memmove(c->held, c->held + drop * k, (c->to - c->from - drop) * k * 2); c->from += drop; }
    while (c->to < until) {
        const int room = HELD - (int)(c->to - c->from); int n = MIN(room, (int)(until - c->to) + 64), left = c->w->len - c->next; int16_t *at = c->held + (c->to - c->from) * k;
        if (left <= 0) { if (c->w->loop_len > 0) { c->next = c->w->len - c->w->loop_len; continue; } memset(at, 0, n * k * 2); c->to += n; continue; }
        if (n > left) n = left;
        if (c->w->read) { sink = at; c->w->read(c->w->ctx, NULL, c->next, n, !c->begun); c->begun = true; } else memcpy(at, (const int16_t *)c->w->mem + c->next * k, n * k * 2);
        c->next += n; c->to += n;
    }
}
static void piece(int n)
{
    memset(mix, 0, sizeof mix);
    for (channel_t *c = ch; c < ch + CHANNELS; c++) {
        if (!c->w) { c->now_l = c->now_r = 0; continue; }
        const double step = c->freq / RATE; const int k = c->w->channels; hold(c, (int64_t)(c->pos + step * n) + 3);
        if (!c->now_l && !c->now_r) { c->now_l = c->l; c->now_r = c->r; }
        const float dl = (c->l - c->now_l) / n, dr = (c->r - c->now_r) / n; float l = c->now_l, r = c->now_r; double p = c->pos - c->from;
        for (int i = 0; i < n; i++, p += step, l += dl, r += dr) {
            const int at = p; const float t = p - at; const int16_t *s = c->held + at * k;
            #define WAVE(o) ({ const float a = at ? s[(o) - k] : s[o], b = s[o], d = s[(o) + k], e = s[(o) + 2 * k]; b + .5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a))); })
            const float x = WAVE(0), y = k == 2 ? WAVE(1) : x; mix[i * 2] += x * l; mix[i * 2 + 1] += y * r;
        }
        c->now_l = c->l; c->now_r = c->r; c->pos += step * n; if (!c->w->loop_len && c->pos >= c->w->len) c->w = NULL;
    }
    for (int i = 0; i < n * 2; i++) mix[i] = CLAMP(mix[i] / 32768, -1, 1);
}
void mixer_try_play(void) { for (int n = js_audio_waiting(); n < AHEAD; n += PIECE) { piece(PIECE); js_audio_push(mix, PIECE); } }

/* ---------------------------------------------------------------- sound files. web/build.js packs the short ones as plain samples: "PCM ", rate, length. The music is as in the cartridge, VADPCM */
const void *web_file(const char *f, int *n);
static int be16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }
static int be32(const uint8_t *p) { return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void unpack(waveform_t *w, const uint8_t *f)
{
    const int channels = f[6], len = be32(f + 12); const uint8_t *data = f + be32(f + 24), *head = f + 32; const int order = head[1], frames = (len + 31) / 32 * 2; assertf(!(be16(head + 2) & 1) && order == 2 && (head[6] == 0 || head[6] == 4), "music of another kind");
    int16_t *to = malloc(frames * 16 * channels * 2); *w = (waveform_t){ .bits = 16, .channels = channels, .frequency = be32(f + 8), .len = len, .loop_len = be32(f + 16), .mem = to, .ctx = to };
    for (int c = 0; c < channels; c++) {
        const uint8_t *book = head + 96 + 136 * c; int state[8] = { 0 };
        for (int i = 0; i < frames; i++) {
            const int block = i / 128, size = MIN(128, frames - block * 128); const uint8_t *q = data + 9 * (block * 128 * channels + c * size + i % 128), *pre = book + 32 * (q[0] & 15); const int scale = 1 << (q[0] >> 4);
            for (int v = 0; v < 2; v++) {
                int acc[8]; for (int k = 0; k < 8; k++) acc[k] = state[6] * be16(pre + k * 2) + state[7] * be16(pre + 16 + k * 2);
                for (int k = 0; k < 8; k++) {
                    const int b = q[1 + 4 * v + k / 2], res = ((int8_t)(k & 1 ? b << 4 : b & 0xf0) >> 4) * scale;
                    acc[k] += res * 2048; for (int j = k + 1; j < 8; j++) acc[j] += res * be16(pre + 16 + (j - k - 1) * 2);
                }
                for (int k = 0; k < 8; k++) { state[k] = CLAMP(acc[k] >> 11, -32768, 32767); to[(i * 16 + v * 8 + k) * channels + c] = state[k]; }
            }
        }
    }
}
wav64_t *wav64_load(const char *fn, wav64_loadparms_t *p)
{
    wav64_t *w = calloc(1, sizeof *w); const uint8_t *f = web_file(fn, NULL); if (!memcmp(f, "WV64", 4)) { unpack(&w->wave, f); return w; }
    int rate, len; memcpy(&rate, f + 4, 4); memcpy(&len, f + 8, 4); w->wave = (waveform_t){ .bits = 16, .channels = 1, .frequency = rate, .len = len, .mem = f + 12 }; return w;
}
void wav64_close(wav64_t *w)
{
    for (int c = 0; c < (int)(sizeof ch / sizeof ch[0]); c++) if (ch[c].w == &w->wave) ch[c].w = NULL;
    if (w->wave.ctx && w->wave.ctx == w->wave.mem) free(w->wave.ctx);          /* unpacked here, see unpack() */
    free(w);
}
void wav64_set_loop(wav64_t *w, bool on) { w->wave.loop_len = on ? w->wave.len : 0; }
void wav64_play(wav64_t *w, int c) { mixer_ch_play(c, &w->wave); }
