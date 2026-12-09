// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include "audio.h"

#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "miniaudio.h"

#define RATE 48000
#define QLEN 2048

typedef struct {
    Note q[QLEN];
    atomic_uint head, tail;  // producer: Forth thread, consumer: audio callback
    // playing note
    bool active;
    Note cur;
    uint64_t pos, len, gate_len, shape;
    double phase;
    uint32_t noise;
    // virtual clock when there is no device
    uint64_t virt_end_us;
} Voice;

static Voice voices[AUDIO_VOICES];
static ma_device device;
static atomic_int dev_state;  // 0 untried, 1 running, -1 unavailable
static atomic_int master = 70;
static pthread_mutex_t file_lock = PTHREAD_MUTEX_INITIALIZER;
static ma_decoder decoder;
static atomic_bool file_on;
static float filebuf[4096 * 2];

static uint64_t mono_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

static float oscillator(Voice *v) {
    double p = v->phase;
    float s;
    switch (v->cur.wave) {
        case WAVE_SINE: s = (float)sin(2.0 * M_PI * p); break;
        case WAVE_TRIANGLE: s = (float)(p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p); break;
        case WAVE_SAW: s = (float)(2.0 * p - 1.0); break;
        case WAVE_NOISE:
            v->noise ^= v->noise << 13;
            v->noise ^= v->noise >> 17;
            v->noise ^= v->noise << 5;
            s = (float)((double)(v->noise & 0xFFFF) / 32768.0 - 1.0);
            break;
        default: s = p < 0.5 ? 0.6f : -0.6f; break;  // square, a little softer
    }
    v->phase += v->cur.freq / RATE;
    if (v->phase >= 1.0) v->phase -= floor(v->phase);
    return s;
}

static bool next_note(Voice *v) {
    unsigned t = atomic_load(&v->tail), h = atomic_load(&v->head);
    if (t == h) return false;
    v->cur = v->q[t % QLEN];
    atomic_store(&v->tail, t + 1);
    v->len = (uint64_t)v->cur.ms * RATE / 1000;
    v->gate_len = v->len * (v->cur.gate ? v->cur.gate : 100) / 100;
    v->shape = (uint64_t)(v->cur.shape_ms ? v->cur.shape_ms : 4) * RATE / 1000;
    if (v->shape * 2 > v->gate_len) v->shape = v->gate_len / 2;
    v->pos = 0;
    v->active = true;
    if (!v->noise) v->noise = 0x12345678u;
    return true;
}

static void callback(ma_device *dev, void *out, const void *in, ma_uint32 frames) {
    (void)dev;
    (void)in;
    float *o = out;
    float vol = (float)atomic_load(&master) / 100.0f;
    for (ma_uint32 i = 0; i < frames; i++) {
        float mix = 0;
        for (int k = 0; k < AUDIO_VOICES; k++) {
            Voice *v = &voices[k];
            if (!v->active && !next_note(v)) continue;
            if (v->cur.freq > 0 && v->pos < v->gate_len) {
                float env = 1.0f;
                if (v->pos < v->shape)
                    env = 0.5f - 0.5f * cosf((float)M_PI * (float)v->pos / (float)v->shape);
                else if (v->pos > v->gate_len - v->shape)
                    env = 0.5f - 0.5f * cosf((float)M_PI * (float)(v->gate_len - v->pos) / (float)v->shape);
                mix += oscillator(v) * env * (float)v->cur.volume / 100.0f;
            }
            if (++v->pos >= v->len) v->active = false;
        }
        o[i] = mix * 0.35f * vol;
    }
    if (atomic_load(&file_on) && pthread_mutex_trylock(&file_lock) == 0) {
        ma_uint32 done = 0;
        while (done < frames) {
            ma_uint32 want = frames - done;
            if (want > 4096) want = 4096;
            ma_uint64 got = 0;
            ma_decoder_read_pcm_frames(&decoder, filebuf, want, &got);
            for (ma_uint64 j = 0; j < got; j++) o[done + j] += filebuf[j] * vol;
            done += (ma_uint32)got;
            if (got < want) {
                atomic_store(&file_on, false);
                break;
            }
        }
        pthread_mutex_unlock(&file_lock);
    }
    for (ma_uint32 i = 0; i < frames; i++) {
        if (o[i] > 1.0f) o[i] = 1.0f;
        if (o[i] < -1.0f) o[i] = -1.0f;
    }
}

static bool ensure_device(void) {
    int st = atomic_load(&dev_state);
    if (st) return st > 0;
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 1;
    cfg.sampleRate = RATE;
    cfg.dataCallback = callback;
    cfg.periodSizeInMilliseconds = 20;
    if (ma_device_init(NULL, &cfg, &device) != MA_SUCCESS) {
        atomic_store(&dev_state, -1);
        return false;
    }
    if (ma_device_start(&device) != MA_SUCCESS) {
        ma_device_uninit(&device);
        atomic_store(&dev_state, -1);
        return false;
    }
    atomic_store(&dev_state, 1);
    return true;
}

bool audio_available(void) { return ensure_device(); }

bool audio_queue(int voice, const Note *n) {
    if (voice < 0 || voice >= AUDIO_VOICES) voice = 0;
    Voice *v = &voices[voice];
    if (!ensure_device()) {
        uint64_t now = mono_us();
        if (v->virt_end_us < now) v->virt_end_us = now;
        v->virt_end_us += (uint64_t)n->ms * 1000u;
        return true;
    }
    unsigned h = atomic_load(&v->head), t = atomic_load(&v->tail);
    if (h - t >= QLEN) return false;
    v->q[h % QLEN] = *n;
    atomic_store(&v->head, h + 1);
    return true;
}

bool audio_busy(int voice) {
    for (int k = 0; k < AUDIO_VOICES; k++) {
        if (voice >= 0 && k != voice) continue;
        Voice *v = &voices[k];
        if (atomic_load(&dev_state) > 0) {
            if (v->active || atomic_load(&v->head) != atomic_load(&v->tail)) return true;
        } else if (v->virt_end_us > mono_us()) {
            return true;
        }
    }
    return false;
}

void audio_silence(void) {
    for (int k = 0; k < AUDIO_VOICES; k++) {
        Voice *v = &voices[k];
        atomic_store(&v->tail, atomic_load(&v->head));
        v->active = false;
        v->virt_end_us = 0;
    }
    if (atomic_load(&file_on)) {
        pthread_mutex_lock(&file_lock);
        atomic_store(&file_on, false);
        ma_decoder_uninit(&decoder);
        pthread_mutex_unlock(&file_lock);
    }
}

int audio_volume(int set) {
    if (set >= 0) atomic_store(&master, set > 100 ? 100 : set);
    return atomic_load(&master);
}

bool audio_play_file(const char *path, char *err, size_t errsz) {
    if (!ensure_device()) {
        snprintf(err, errsz, "no audio device");
        return false;
    }
    pthread_mutex_lock(&file_lock);
    if (atomic_load(&file_on)) {
        atomic_store(&file_on, false);
        ma_decoder_uninit(&decoder);
    }
    ma_decoder_config dc = ma_decoder_config_init(ma_format_f32, 1, RATE);
    bool ok = ma_decoder_init_file(path, &dc, &decoder) == MA_SUCCESS;
    if (ok)
        atomic_store(&file_on, true);
    else
        snprintf(err, errsz, "cannot play %s", path);
    pthread_mutex_unlock(&file_lock);
    return ok;
}

bool audio_file_playing(void) { return atomic_load(&file_on); }

void audio_shutdown(void) {
    if (atomic_load(&dev_state) > 0) {
        ma_device_uninit(&device);
        atomic_store(&dev_state, 0);
    }
}

// Volume keys: -1000 toggles mute.
static int saved_volume = 70;
int zf_audio_volume_step(int delta) {
    int v = audio_volume(-1);
    if (delta <= -1000) {
        if (v) {
            saved_volume = v;
            v = 0;
        } else {
            v = saved_volume;
        }
    } else {
        v += delta;
        if (v < 0) v = 0;
        if (v > 100) v = 100;
    }
    audio_volume(v);
    return v;
}

void zf_audio_shutdown(void) { audio_shutdown(); }
