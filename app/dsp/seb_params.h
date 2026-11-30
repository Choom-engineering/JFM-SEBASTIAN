/* Sebastian FM-1 — the parameter table, shared by the engine, the UI and the presets.
 * Same identifiers, ranges and defaults as the Sebastian plugin (Source/dsp/Params.h), so a sound made in one
 * reads the same in the other; only the delay is shorter here (the FM-1 has no external RAM). */
#pragma once
#include <stdint.h>

enum {
    /* DDS 1 */
    P_DDS1_WAVE, P_DDS1_MORPH, P_DDS1_OCT, P_DDS1_SUPER, P_DDS1_SDET, P_DDS1_SMIX, P_DDS1_LVL,
    /* DDS 2 */
    P_DDS2_SHAPE, P_DDS2_OCT, P_DDS2_COARSE, P_DDS2_FINE, P_DDS2_PW, P_DDS2_SYNC, P_DDS2_LVL, P_XMOD, P_RING,
    /* filters */
    P_HPF, P_CUTOFF, P_RES, P_ENVAMT, P_KEYTRK, P_SAT, P_VCFVEL,
    /* envelopes */
    P_E1A, P_E1D, P_E1S, P_E1R, P_E1PITCH,
    P_E2A, P_E2D, P_E2S, P_E2R, P_VCAVEL,
    /* LFO 1 (per voice) */
    P_L1RATE, P_L1SHAPE, P_L1DELAY, P_L1FADE, P_L1PITCH, P_L1FILT, P_L1PW, P_L1SYNC,
    /* LFO 2 (global) */
    P_L2RATE, P_L2SHAPE, P_L2PITCH, P_L2MORPH, P_L2PW,
    /* voice */
    P_BIN, P_BINDET, P_BINFILT, P_BINLFO, P_MODE, P_UNIDET, P_GLIDE, P_DRIFT, P_BEND,
    /* effects */
    P_DRIVE, P_CHORUS, P_DTIME, P_DFB, P_DTONE, P_DPP, P_DMIX, P_MASTER,
    P_COUNT
};

enum { PT_FLOAT, PT_CHOICE, PT_BOOL };
enum { U_NONE, U_HZ, U_S, U_MS, U_DB, U_OCT, U_ST, U_CT, U_PCT, U_BPM, U_INT };

typedef struct {
    const char *id;        /* the plugin's parameter id (presets) */
    const char *label;     /* on the FM-1's screen: 8 characters at most */
    uint8_t type, unit;
    float min, max, def, skew;   /* skew < 1: more resolution low (as JUCE's NormalisableRange) */
    const char *const *choices;
} seb_param_t;

extern const seb_param_t SEB_PARAMS[P_COUNT];
extern const char *const SEB_WAVE_NAMES[16];

/* the same, for any parameter's definition (the app's own settings use seb_param_t too) */
float seb_def_to_norm(const seb_param_t *d, float v);
float seb_def_from_norm(const seb_param_t *d, float n);
float seb_def_clamp(const seb_param_t *d, float v);
void seb_def_text(const seb_param_t *d, float v, char *b);

/* real value <-> 0..1 position, as the plugin's ranges */
float seb_param_to_norm(int p, float v);
float seb_param_from_norm(int p, float n);
float seb_param_clamp(int p, float v);
int seb_param_count_choices(int p);
/* the value as the screen shows it ("1.4k", "250ms", "SAW"), into b (12 bytes) */
void seb_param_text(int p, float v, char *b);
int seb_param_index(const char *id);
