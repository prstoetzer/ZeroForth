// SPDX-License-Identifier: MIT
//
// Sound words: SOUND TONE BEEP PLAY (music macro language) MORSE PLAY-FILE.
#define _GNU_SOURCE
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../hw/audio.h"
#include "zf.h"

static int cur_voice;
static int cur_wave = WAVE_SQUARE;
static int note_volume = 80;
static int wpm = 20, farnsworth = 0, cw_pitch = 700;

static void queue(int voice, double freq, double ms, int vol, int gate, int shape) {
    if (ms < 1) ms = 1;
    if (ms > 60000) ms = 60000;
    Note n = {(float)freq, (uint32_t)lround(ms), (uint8_t)cur_wave, (uint8_t)vol, (uint8_t)gate, (uint8_t)shape};
    while (!audio_queue(voice, &n)) {
        // Queue full: let it drain a little.
        struct timespec ts = {0, 5000000};
        nanosleep(&ts, NULL);
        if (vm.irq) return;
    }
}

static void w_sound(void) {
    NEED(2);
    cell ms = DPOP(), hz = DPOP();
    queue(cur_voice, (double)hz, (double)ms, note_volume, 100, 4);
}

static void w_voice(void) {
    NEED(1);
    cell v = DPOP();
    if (v < 0 || v >= AUDIO_VOICES) THROW(-24);
    cur_voice = (int)v;
}

static void w_waveform(void) {
    NEED(1);
    cell w = DPOP();
    if (w < 0 || w > WAVE_NOISE) THROW(-24);
    cur_wave = (int)w;
}

static void w_volume(void) {
    NEED(1);
    cell v = DPOP();
    audio_volume(v < 0 ? 0 : v > 100 ? 100 : (int)v);
}
static void w_volume_fetch(void) { DPUSH(audio_volume(-1)); }
static void w_loudness(void) {
    NEED(1);
    cell v = DPOP();
    note_volume = v < 0 ? 0 : v > 100 ? 100 : (int)v;
}
static void w_silence(void) { audio_silence(); }
static void w_sound_busy(void) { DPUSH(audio_busy(-1) ? -1 : 0); }
static void w_sound_q(void) { DPUSH(audio_available() ? -1 : 0); }

// ---------------------------------------------------------------- music macro language
static int read_num(const char *s, cell n, cell *i, int def) {
    if (*i >= n || !isdigit((unsigned char)s[*i])) return def;
    int v = 0;
    while (*i < n && isdigit((unsigned char)s[*i])) v = v * 10 + (s[(*i)++] - '0');
    return v;
}

static void w_play(void) {
    NEED(2);
    cell n = DPOP();
    const char *s = (const char *)DPOP();
    static int octave = 4, deflen = 4, tempo = 120, vol = 12, gate = 87;
    for (cell i = 0; i < n;) {
        char c = (char)toupper((unsigned char)s[i++]);
        if (isspace((unsigned char)c) || c == '|' || c == ',') continue;
        if ((c >= 'A' && c <= 'G') || c == 'R' || c == 'P' || c == 'N') {
            int semis = -1;
            if (c >= 'A' && c <= 'G') {
                static const int st[7] = {9, 11, 0, 2, 4, 5, 7};  // A..G
                semis = st[c - 'A'];
                if (i < n && (s[i] == '#' || s[i] == '+')) semis++, i++;
                else if (i < n && s[i] == '-') semis--, i++;
            }
            int note_num = -1;
            if (c == 'N') note_num = read_num(s, n, &i, 0);
            int len = c == 'N' ? deflen : read_num(s, n, &i, deflen);
            if (len < 1) len = 1;
            double ms = 240000.0 / tempo / len, add = ms / 2;
            while (i < n && s[i] == '.') {
                ms += add;
                add /= 2;
                i++;
            }
            double freq = 0;
            if (semis >= -1 && c != 'R' && c != 'P' && c != 'N') {
                int num = octave * 12 + semis;
                freq = 440.0 * pow(2.0, (num - 57) / 12.0);
            } else if (c == 'N' && note_num > 0) {
                freq = 440.0 * pow(2.0, (note_num - 57) / 12.0);
            }
            queue(cur_voice, freq, ms, vol * 100 / 15, gate, 4);
            continue;
        }
        switch (c) {
            case 'O': octave = read_num(s, n, &i, 4); if (octave > 8) octave = 8; break;
            case '<': if (octave > 0) octave--; break;
            case '>': if (octave < 8) octave++; break;
            case 'L': deflen = read_num(s, n, &i, 4); if (deflen < 1) deflen = 1; break;
            case 'T': tempo = read_num(s, n, &i, 120); if (tempo < 20) tempo = 20; if (tempo > 400) tempo = 400; break;
            case 'V': vol = read_num(s, n, &i, 12); if (vol > 15) vol = 15; break;
            case 'W': {
                int w = read_num(s, n, &i, 0);
                if (w >= 0 && w <= WAVE_NOISE) cur_wave = w;
                break;
            }
            case 'M':
                if (i < n) {
                    char m = (char)toupper((unsigned char)s[i++]);
                    gate = m == 'L' ? 100 : m == 'S' ? 70 : 87;
                }
                break;
            default: break;
        }
    }
}

// ---------------------------------------------------------------- Morse code
static const char *morse_of(int c) {
    static const char *const letters[26] = {".-",   "-...", "-.-.", "-..",  ".",    "..-.", "--.",  "....", "..",
                                            ".---", "-.-",  ".-..", "--",   "-.",   "---",  ".--.", "--.-", ".-.",
                                            "...",  "-",    "..-",  "...-", ".--",  "-..-", "-.--", "--.."};
    static const char *const digits[10] = {"-----", ".----", "..---", "...--", "....-",
                                           ".....", "-....", "--...", "---..", "----."};
    c = toupper(c);
    if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
    if (c >= '0' && c <= '9') return digits[c - '0'];
    switch (c) {
        case '.': return ".-.-.-";
        case ',': return "--..--";
        case '?': return "..--..";
        case '/': return "-..-.";
        case '=': return "-...-";
        case '+': return ".-.-.";
        case '-': return "-....-";
        case '@': return ".--.-.";
        case '\'': return ".----.";
        case '"': return ".-..-.";
        case '!': return "-.-.--";
        case '&': return ".-...";
        case '(': return "-.--.";
        case ')': return "-.--.-";
        case ':': return "---...";
        case ';': return "-.-.-.";
        case '_': return "..--.-";
        case '$': return "...-..-";
        default: return NULL;
    }
}

static void w_morse(void) {
    NEED(2);
    cell n = DPOP();
    const char *s = (const char *)DPOP();
    double dit = 1200.0 / (wpm > 0 ? wpm : 20);
    double unit_gap = dit;
    if (farnsworth > 0 && farnsworth < wpm) unit_gap = ((60.0 / farnsworth) - (31.0 * dit / 1000.0)) / 19.0 * 1000.0;
    double char_gap = 3 * unit_gap, word_gap = 7 * unit_gap;
    bool prosign = false, pending_char_gap = false;
    int saved_wave = cur_wave;
    cur_wave = WAVE_SINE;
    for (cell i = 0; i < n; i++) {
        int c = (unsigned char)s[i];
        if (c == '<') {
            prosign = true;
            continue;
        }
        if (c == '>') {
            prosign = false;
            continue;
        }
        if (c == ' ' || c == '\n' || c == '\t') {
            if (pending_char_gap) queue(cur_voice, 0, word_gap - dit, 0, 100, 0);
            pending_char_gap = false;
            continue;
        }
        const char *code = morse_of(c);
        if (!code) continue;
        if (pending_char_gap && !prosign) queue(cur_voice, 0, char_gap - dit, 0, 100, 0);
        for (const char *p = code; *p; p++) {
            queue(cur_voice, cw_pitch, *p == '.' ? dit : 3 * dit, note_volume, 100, 5);
            queue(cur_voice, 0, dit, 0, 100, 0);
        }
        pending_char_gap = true;
    }
    cur_wave = saved_wave;
}

static void w_wpm(void) {
    NEED(1);
    cell v = DPOP();
    wpm = v < 5 ? 5 : v > 60 ? 60 : (int)v;
}
static void w_wpm_fetch(void) { DPUSH(wpm); }
static void w_farnsworth(void) {
    NEED(1);
    cell v = DPOP();
    farnsworth = v < 0 ? 0 : (int)v;
}
static void w_cw_pitch(void) {
    NEED(1);
    cell v = DPOP();
    cw_pitch = v < 200 ? 200 : v > 2000 ? 2000 : (int)v;
}
static void w_morse_code(void) {
    // ( char -- c-addr u ) dots and dashes, or 0 0
    NEED(1);
    const char *m = morse_of((int)DS(0));
    DS(0) = (cell)(m ? m : "");
    DPUSH(m ? strlen(m) : 0);
}

static void w_play_file(void) {
    NEED(2);
    cell u = DPOP();
    char *a = (char *)DPOP();
    char path[PATH_MAX];
    if (!zf_resolve_file(a, (size_t)u, path, sizeof path)) snprintf(path, sizeof path, "%.*s", (int)u, a);
    char err[200];
    if (!audio_play_file(path, err, sizeof err)) {
        snprintf(zf_err_detail, sizeof zf_err_detail, "%s", path);
        THROW(-2050);
    }
}
static void w_file_playing(void) { DPUSH(audio_file_playing() ? -1 : 0); }

static const CWord sound_words[] = {
    {"SOUND", w_sound, 0},
    {"VOICE", w_voice, 0},
    {"WAVEFORM", w_waveform, 0},
    {"VOLUME", w_volume, 0},
    {"VOLUME@", w_volume_fetch, 0},
    {"LOUDNESS", w_loudness, 0},
    {"SILENCE", w_silence, 0},
    {"SOUND-BUSY?", w_sound_busy, 0},
    {"SOUND?", w_sound_q, 0},
    {"PLAY", w_play, 0},
    {"MORSE", w_morse, 0},
    {"WPM", w_wpm, 0},
    {"WPM@", w_wpm_fetch, 0},
    {"FARNSWORTH", w_farnsworth, 0},
    {"CW-PITCH", w_cw_pitch, 0},
    {"MORSE-CODE", w_morse_code, 0},
    {"PLAY-FILE", w_play_file, 0},
    {"FILE-PLAYING?", w_file_playing, 0},
};

void words_sound_init(void) {
    VM_REGISTER(sound_words);
    vm_define_constant("SQUARE-WAVE", WAVE_SQUARE);
    vm_define_constant("SINE-WAVE", WAVE_SINE);
    vm_define_constant("TRIANGLE-WAVE", WAVE_TRIANGLE);
    vm_define_constant("SAWTOOTH-WAVE", WAVE_SAW);
    vm_define_constant("NOISE-WAVE", WAVE_NOISE);
}
