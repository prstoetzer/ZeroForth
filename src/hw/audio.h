// SPDX-License-Identifier: MIT
//
// Sound: a four-voice synthesiser (square, sine, triangle, sawtooth, noise)
// fed by per-voice note queues, plus audio-file playback.  Uses miniaudio
// (ALSA on the CardputerZero).  Without an audio device the queues still run
// on a virtual clock so timing is kept.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { WAVE_SQUARE, WAVE_SINE, WAVE_TRIANGLE, WAVE_SAW, WAVE_NOISE };

#define AUDIO_VOICES 4

typedef struct Note {
    float freq;        // 0 = rest
    uint32_t ms;       // duration
    uint8_t wave;
    uint8_t volume;    // 0..100
    uint8_t gate;      // percent of the duration that sounds (articulation)
    uint8_t shape_ms;  // attack/release time
} Note;

bool audio_queue(int voice, const Note *n);   // false if the queue is full
bool audio_busy(int voice);                   // voice -1: any
void audio_silence(void);
int audio_volume(int set);                    // set < 0: just read
bool audio_play_file(const char *path, char *err, size_t errsz);
bool audio_file_playing(void);
bool audio_available(void);
void audio_shutdown(void);
