/* Sebastian FM-1 — the sound engine: 12 voice engines, binaural (6 voices x 2 engines, left and right) or mono
 * (12 voices x 1), DDS1 band-limited wavetables with a 7-oscillator Super stack, DDS2 PolyBLEP with sync, cross and
 * ring modulation, a 12 dB high-pass and a 24 dB ladder low-pass, two envelopes, two LFOs, drift, glide, Poly / Mono /
 * Unison, then drive, chorus, stereo delay and a soft limiter. 44.1 kHz, float (the FM-1's FPU is single precision). */
#pragma once
#include <stdint.h>
#include "seb_params.h"

#define SEB_SR 44100.0f
#define SEB_NUM_VOICES 12
#define SEB_MAX_BLOCK 256u
#define SEB_CTRL 16u                       /* control rate: envelopes, LFOs, pitch, cutoff every 16 samples */

/* one time, at boot: the wavetables (about 20 ms) and the state */
void seb_init(void);

/* parameters, in their real units (seb_params.h); any context: the render reads them once a block */
void seb_set(int p, float v);
float seb_get(int p);
void seb_set_all_defaults(void);

/* notes and performance. Call from the render's context (the audio interrupt) only: the app queues the panel's
 * notes and hands them over there (app.c) */
void seb_note_on(int note, float vel01);
void seb_note_off(int note);
void seb_all_notes_off(int hard);
void seb_pitch_bend(float bend);           /* -1 .. 1 */
void seb_mod_wheel(float v01);
void seb_sustain(int down);

/* render n (<= SEB_MAX_BLOCK) stereo frames, -1 .. 1, into l and r. cpu2_run / cpu2_wait: the second core (both may
 * be 0: one core); the engine splits its voices in two halves and gives one to the second core */
typedef int (*seb_cpu2_run_fn)(void (*fn)(uint32_t), uint32_t arg);
typedef int (*seb_cpu2_wait_fn)(void);
void seb_render(float *l, float *r, uint32_t n, seb_cpu2_run_fn run, seb_cpu2_wait_fn wait);

/* the most voices the render may use (the app lowers it when the CPU runs hot); 1 .. 12 */
void seb_voice_limit(int n);
int seb_active_voices(void);               /* sounding now */
int seb_polyphony(void);                   /* voices playable now: 6 binaural, 12 mono (or the limit) */
