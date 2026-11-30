/* Sebastian FM-1 — factory presets: the plugin's ten (Source/dsp/Presets.h), by the same parameters */
#include "seb_presets.h"
#include "seb_engine.h"

typedef struct {
    uint8_t p;
    float v;
} pv_t;

#define END {255, 0}

static const pv_t INIT[] = {END};

/* RBATTY: a wide, slow pad in the manner of the 80s film scores, on what makes BRADBURY drift: the two ears' filters
 * far apart, a fast shimmer on the filter, a lot of drift, a long fed-back delay and a little drive; a triangle an
 * octave up for the ice on top, the wave slowly turning, and the open VANGEL 2 chord, strummed */
static const pv_t RBATTY[] = {
    {P_DDS1_WAVE, 2}, {P_DDS1_SUPER, 1}, {P_DDS1_SDET, 0.45f}, {P_DDS1_SMIX, 0.8f}, {P_DDS1_LVL, 0.8f},
    {P_L2SHAPE, 1}, {P_L2RATE, 0.12f}, {P_L2MORPH, 0.25f},
    {P_DDS2_SHAPE, 2}, {P_DDS2_OCT, 1}, {P_DDS2_LVL, 0.3f}, {P_DDS2_FINE, 7},
    {P_HPF, 140}, {P_CUTOFF, 1900}, {P_RES, 0.15f}, {P_ENVAMT, 0.45f}, {P_KEYTRK, 0.6f}, {P_SAT, 0.2f},
    {P_VCFVEL, 0.3f},
    {P_E1A, 0.9f}, {P_E1D, 2.5f}, {P_E1S, 0.4f}, {P_E1R, 2.5f},
    {P_E2A, 0.7f}, {P_E2D, 1.2f}, {P_E2S, 0.9f}, {P_E2R, 3.5f}, {P_VCAVEL, 0.4f},
    {P_L1RATE, 7.0f}, {P_L1FILT, 0.15f}, {P_L1FADE, 1.5f},
    {P_BIN, 1}, {P_BINDET, 0.4f}, {P_BINFILT, 0.8f}, {P_BINLFO, 0.46f}, {P_DRIFT, 0.6f}, {P_BEND, 2},
    {P_DRIVE, 0.3f}, {P_CHORUS, 1}, {P_DTIME, 420}, {P_DFB, 0.75f}, {P_DTONE, 4000}, {P_DPP, 1}, {P_DMIX, 0.3f},
    {P_MASTER, -7}, END};

/* GAFF: a lead that wanders: vowel morphing, a fifth above, vibrato in opposite phase in each ear, glide */
static const pv_t GAFF[] = {
    {P_DDS1_WAVE, 9}, {P_DDS1_MORPH, 0.4f}, {P_L2MORPH, 0.5f}, {P_L2RATE, 0.3f}, {P_L2SHAPE, 1},
    {P_DDS2_SHAPE, 0}, {P_DDS2_LVL, 0.45f}, {P_DDS2_COARSE, 7}, {P_DDS2_FINE, 5}, {P_XMOD, 0.15f},
    {P_CUTOFF, 2200}, {P_RES, 0.35f}, {P_ENVAMT, 0.35f}, {P_KEYTRK, 0.6f}, {P_SAT, 0.35f},
    {P_E1A, 0.02f}, {P_E1D, 0.8f}, {P_E1S, 0.5f}, {P_E1R, 0.6f},
    {P_E2A, 0.02f}, {P_E2D, 0.5f}, {P_E2S, 0.9f}, {P_E2R, 0.7f},
    {P_L1RATE, 5.8f}, {P_L1PITCH, 0.22f}, {P_L1DELAY, 0.35f}, {P_L1FADE, 0.6f},
    {P_MODE, 1}, {P_GLIDE, 0.25f}, {P_BIN, 1}, {P_BINDET, 0.5f}, {P_BINLFO, 0.5f}, {P_DRIFT, 0.35f},
    {P_DRIVE, 0.15f}, {P_CHORUS, 2}, {P_DTIME, 375}, {P_DFB, 0.55f}, {P_DPP, 1}, {P_DMIX, 0.35f}, END};

/* KOWALSKI: a short, hard bass, arpeggiated root and octave in sixteenths */
static const pv_t KOWALSKI[] = {
    {P_DDS1_WAVE, 2}, {P_DDS1_OCT, -1}, {P_DDS1_LVL, 0.9f},
    {P_DDS2_SHAPE, 1}, {P_DDS2_PW, 0.35f}, {P_DDS2_OCT, -1}, {P_DDS2_LVL, 0.5f}, {P_DDS2_FINE, -6},
    {P_CUTOFF, 260}, {P_RES, 0.5f}, {P_ENVAMT, 0.75f}, {P_KEYTRK, 0.3f}, {P_SAT, 0.6f}, {P_VCFVEL, 0.4f},
    {P_E1A, 0.001f}, {P_E1D, 0.16f}, {P_E1S, 0.05f}, {P_E1R, 0.08f},
    {P_E2A, 0.001f}, {P_E2D, 0.22f}, {P_E2S, 0.0f}, {P_E2R, 0.06f},
    {P_BIN, 0}, {P_DRIFT, 0.15f}, {P_DRIVE, 0.35f}, {P_DTIME, 250}, {P_DFB, 0.25f}, {P_DMIX, 0.12f}, END};

/* RACHAEL: a bright, soft pad: vowels drifting from A to O, an octave of triangle, a gentle filter breathing */
static const pv_t RACHAEL[] = {
    {P_DDS1_WAVE, 8}, {P_DDS1_MORPH, 0.35f}, {P_L2MORPH, 0.35f}, {P_L2RATE, 0.15f}, {P_L2SHAPE, 1},
    {P_DDS1_SUPER, 1}, {P_DDS1_SDET, 0.25f}, {P_DDS1_SMIX, 0.45f},
    {P_DDS2_SHAPE, 2}, {P_DDS2_OCT, 1}, {P_DDS2_LVL, 0.35f},
    {P_HPF, 120}, {P_CUTOFF, 3200}, {P_RES, 0.08f}, {P_ENVAMT, 0.25f}, {P_KEYTRK, 0.5f}, {P_SAT, 0.1f},
    {P_E1A, 1.0f}, {P_E1D, 2.0f}, {P_E1S, 0.7f}, {P_E1R, 2.5f},
    {P_E2A, 1.2f}, {P_E2D, 1.5f}, {P_E2S, 0.95f}, {P_E2R, 3.0f}, {P_VCAVEL, 0.3f},
    {P_L1RATE, 0.25f}, {P_L1FILT, 0.12f}, {P_L1FADE, 2.0f},
    {P_BIN, 1}, {P_BINDET, 0.3f}, {P_BINFILT, 0.2f}, {P_BINLFO, 0.5f}, {P_DRIFT, 0.2f},
    {P_CHORUS, 1}, {P_DTIME, 460}, {P_DFB, 0.45f}, {P_DTONE, 6000}, {P_DPP, 1}, {P_DMIX, 0.22f}, END};

/* CHEW: cold and crystalline, never harsh: glass and sine shimmering at random, a soft ring, a long icy delay */
static const pv_t CHEW[] = {
    {P_DDS1_WAVE, 15}, {P_DDS1_MORPH, 0.5f}, {P_L2SHAPE, 5}, {P_L2RATE, 7.0f}, {P_L2MORPH, 0.4f},
    {P_DDS2_SHAPE, 2}, {P_DDS2_OCT, 1}, {P_DDS2_LVL, 0.3f}, {P_RING, 0.35f},
    {P_HPF, 250}, {P_CUTOFF, 7000}, {P_RES, 0.25f}, {P_ENVAMT, 0.2f}, {P_KEYTRK, 0.8f},
    {P_E1A, 0.4f}, {P_E1D, 3.0f}, {P_E1S, 0.6f}, {P_E1R, 4.0f},
    {P_E2A, 0.6f}, {P_E2D, 2.0f}, {P_E2S, 0.8f}, {P_E2R, 5.0f},
    {P_L1SHAPE, 6}, {P_L1RATE, 4.0f}, {P_L1FILT, 0.12f}, {P_L1PITCH, 0.05f},
    {P_BIN, 1}, {P_BINDET, 0.8f}, {P_BINFILT, 0.4f}, {P_BINLFO, 0.75f}, {P_DRIFT, 0.5f},
    {P_CHORUS, 3}, {P_DTIME, 560}, {P_DFB, 0.7f}, {P_DTONE, 5000}, {P_DPP, 1}, {P_DMIX, 0.4f}, {P_MASTER, -8}, END};

/* PRIS: a lead worn down: hollow and dark, a late slow vibrato, the pitch sagging like old tape, a long delay */
static const pv_t PRIS[] = {
    {P_DDS1_WAVE, 11}, {P_DDS2_SHAPE, 0}, {P_DDS2_LVL, 0.35f}, {P_DDS2_FINE, -10},
    {P_CUTOFF, 1100}, {P_RES, 0.3f}, {P_ENVAMT, 0.3f}, {P_KEYTRK, 0.5f}, {P_SAT, 0.3f},
    {P_E1A, 0.08f}, {P_E1D, 1.5f}, {P_E1S, 0.4f}, {P_E1R, 1.2f},
    {P_E2A, 0.12f}, {P_E2D, 1.0f}, {P_E2S, 0.85f}, {P_E2R, 1.4f},
    {P_L1RATE, 4.2f}, {P_L1PITCH, 0.15f}, {P_L1DELAY, 0.7f}, {P_L1FADE, 1.2f},
    {P_L2SHAPE, 6}, {P_L2RATE, 0.2f}, {P_L2PITCH, 0.05f},
    {P_MODE, 1}, {P_GLIDE, 0.35f}, {P_BIN, 1}, {P_BINDET, 0.25f}, {P_DRIFT, 0.6f},
    {P_CHORUS, 1}, {P_DTIME, 600}, {P_DFB, 0.6f}, {P_DTONE, 2500}, {P_DPP, 1}, {P_DMIX, 0.35f}, END};

/* TYRELL: a lead bass that drives: Super saw over a pulse below, a snapping filter, arpeggiated up and down in minor */
static const pv_t TYRELL[] = {
    {P_DDS1_WAVE, 2}, {P_DDS1_SUPER, 1}, {P_DDS1_SDET, 0.15f}, {P_DDS1_SMIX, 0.35f},
    {P_DDS2_SHAPE, 1}, {P_DDS2_OCT, -1}, {P_DDS2_LVL, 0.55f}, {P_DDS2_PW, 0.45f},
    {P_CUTOFF, 700}, {P_RES, 0.4f}, {P_ENVAMT, 0.6f}, {P_KEYTRK, 0.5f}, {P_SAT, 0.5f}, {P_VCFVEL, 0.5f},
    {P_E1A, 0.002f}, {P_E1D, 0.3f}, {P_E1S, 0.2f}, {P_E1R, 0.2f},
    {P_E2A, 0.002f}, {P_E2D, 0.35f}, {P_E2S, 0.4f}, {P_E2R, 0.25f},
    {P_BIN, 1}, {P_BINDET, 0.2f}, {P_BINFILT, 0.2f}, {P_DRIFT, 0.25f},
    {P_DRIVE, 0.3f}, {P_CHORUS, 1}, {P_DTIME, 375}, {P_DFB, 0.35f}, {P_DMIX, 0.2f}, END};

/* BRASS 80: the swelling saw brass of the same scores, mono-timbral and played as chords */
static const pv_t BRASS[] = {
    {P_DDS1_WAVE, 2}, {P_DDS1_SUPER, 1}, {P_DDS1_SDET, 0.2f}, {P_DDS1_SMIX, 0.4f},
    {P_DDS2_SHAPE, 0}, {P_DDS2_LVL, 0.5f}, {P_DDS2_FINE, -8},
    {P_CUTOFF, 500}, {P_RES, 0.12f}, {P_ENVAMT, 0.75f}, {P_KEYTRK, 0.6f}, {P_SAT, 0.45f}, {P_VCFVEL, 0.7f},
    {P_E1A, 0.25f}, {P_E1D, 1.2f}, {P_E1S, 0.4f}, {P_E1R, 0.6f},
    {P_E2A, 0.08f}, {P_E2D, 0.8f}, {P_E2S, 0.85f}, {P_E2R, 0.6f}, {P_VCAVEL, 0.6f},
    {P_L1RATE, 5.5f}, {P_L1PITCH, 0.1f}, {P_L1DELAY, 0.4f}, {P_L1FADE, 0.8f},
    {P_BIN, 1}, {P_BINDET, 0.25f}, {P_BINFILT, 0.15f}, {P_DRIFT, 0.35f},
    {P_DRIVE, 0.2f}, {P_CHORUS, 1}, {P_DTIME, 360}, {P_DFB, 0.3f}, {P_DMIX, 0.15f}, END};

/* RAINFALL: glass plucks in open fifths, struck and left to ring in the delay */
static const pv_t RAIN[] = {
    {P_DDS1_WAVE, 15}, {P_DDS1_MORPH, 0.2f}, {P_DDS2_SHAPE, 2}, {P_DDS2_OCT, 1}, {P_DDS2_LVL, 0.35f},
    {P_CUTOFF, 4500}, {P_RES, 0.15f}, {P_ENVAMT, 0.4f}, {P_KEYTRK, 0.8f}, {P_VCFVEL, 0.6f},
    {P_E1A, 0.001f}, {P_E1D, 0.9f}, {P_E1S, 0.1f}, {P_E1R, 1.5f},
    {P_E2A, 0.001f}, {P_E2D, 1.8f}, {P_E2S, 0.0f}, {P_E2R, 2.0f}, {P_VCAVEL, 0.8f},
    {P_BIN, 1}, {P_BINDET, 0.5f}, {P_BINFILT, 0.35f}, {P_DRIFT, 0.3f},
    {P_CHORUS, 1}, {P_DTIME, 540}, {P_DFB, 0.6f}, {P_DTONE, 2500}, {P_DPP, 1}, {P_DMIX, 0.4f}, END};

static const pv_t PAD[] = {
    {P_DDS1_WAVE, 2}, {P_DDS1_SUPER, 1}, {P_DDS1_SDET, 0.45f}, {P_DDS1_SMIX, 0.8f},
    {P_DDS2_SHAPE, 0}, {P_DDS2_LVL, 0.25f}, {P_DDS2_FINE, 7}, {P_DDS2_OCT, -1},
    {P_CUTOFF, 1400}, {P_RES, 0.15f}, {P_ENVAMT, 0.45f}, {P_KEYTRK, 0.6f},
    {P_E1A, 0.9f}, {P_E1D, 2.5f}, {P_E1S, 0.35f}, {P_E1R, 2.0f},
    {P_E2A, 0.6f}, {P_E2D, 1.0f}, {P_E2S, 0.9f}, {P_E2R, 2.5f},
    {P_L1RATE, 0.35f}, {P_L1FILT, 0.15f}, {P_L1FADE, 1.5f},
    {P_BIN, 1}, {P_BINDET, 0.4f}, {P_BINFILT, 0.25f}, {P_BINLFO, 0.5f},
    {P_CHORUS, 1}, {P_DMIX, 0.2f}, {P_DTIME, 420}, {P_DFB, 0.4f}, END};

static const pv_t LEAD[] = {
    {P_DDS1_WAVE, 2}, {P_DDS1_SUPER, 1}, {P_DDS1_SDET, 0.6f}, {P_DDS1_SMIX, 0.9f},
    {P_DDS2_SHAPE, 1}, {P_DDS2_LVL, 0.3f}, {P_DDS2_PW, 0.3f}, {P_L1PW, 0.2f}, {P_L1RATE, 0.8f},
    {P_CUTOFF, 5000}, {P_RES, 0.1f}, {P_ENVAMT, 0.3f},
    {P_E1A, 0.005f}, {P_E1D, 0.6f}, {P_E1S, 0.5f}, {P_E1R, 0.4f},
    {P_E2A, 0.003f}, {P_E2D, 0.3f}, {P_E2S, 1.0f}, {P_E2R, 0.4f},
    {P_MODE, 0}, {P_BIN, 1}, {P_BINDET, 0.5f}, {P_DRIVE, 0.25f},
    {P_CHORUS, 2}, {P_DMIX, 0.3f}, {P_DTIME, 375}, {P_DFB, 0.45f}, END};

static const pv_t BASS[] = {
    {P_DDS1_WAVE, 2}, {P_DDS1_OCT, -1}, {P_DDS2_SHAPE, 1}, {P_DDS2_OCT, -2}, {P_DDS2_PW, 0.5f},
    {P_DDS2_LVL, 0.6f}, {P_DDS1_LVL, 0.9f},
    {P_CUTOFF, 180}, {P_RES, 0.45f}, {P_ENVAMT, 0.7f}, {P_SAT, 0.6f}, {P_KEYTRK, 0.2f},
    {P_E1A, 0.002f}, {P_E1D, 0.25f}, {P_E1S, 0.1f}, {P_E1R, 0.15f},
    {P_E2A, 0.002f}, {P_E2D, 0.4f}, {P_E2S, 0.7f}, {P_E2R, 0.12f},
    {P_MODE, 1}, {P_BIN, 0}, {P_GLIDE, 0.2f}, {P_DRIVE, 0.35f}, END};

static const pv_t VOWEL[] = {
    {P_DDS1_WAVE, 8}, {P_DDS1_MORPH, 0.3f}, {P_L2MORPH, 0.6f}, {P_L2RATE, 0.25f},
    {P_DDS2_SHAPE, 2}, {P_DDS2_LVL, 0.3f}, {P_DDS2_OCT, -1},
    {P_CUTOFF, 3200}, {P_RES, 0.3f}, {P_ENVAMT, 0.35f}, {P_VCFVEL, 0.6f},
    {P_E1A, 0.01f}, {P_E1D, 1.2f}, {P_E1S, 0.2f}, {P_E1R, 0.6f},
    {P_E2A, 0.004f}, {P_E2D, 1.5f}, {P_E2S, 0.4f}, {P_E2R, 0.7f}, {P_VCAVEL, 0.7f},
    {P_BIN, 1}, {P_BINDET, 0.25f}, {P_CHORUS, 3}, END};

static const pv_t SYNC[] = {
    {P_DDS1_WAVE, 2}, {P_DDS1_LVL, 0.3f}, {P_DDS2_SHAPE, 0}, {P_DDS2_SYNC, 1}, {P_DDS2_LVL, 0.9f},
    {P_DDS2_COARSE, 7}, {P_E1PITCH, 0.6f},
    {P_CUTOFF, 6000}, {P_RES, 0.2f}, {P_ENVAMT, 0.2f}, {P_SAT, 0.4f},
    {P_E1A, 0.002f}, {P_E1D, 0.8f}, {P_E1S, 0.0f}, {P_E1R, 0.3f},
    {P_E2A, 0.002f}, {P_E2D, 0.5f}, {P_E2S, 0.8f}, {P_E2R, 0.3f},
    {P_MODE, 3}, {P_UNIDET, 0.15f}, {P_BIN, 0}, {P_DRIVE, 0.4f}, {P_DMIX, 0.25f}, END};

static const pv_t BELLS[] = {
    {P_DDS1_WAVE, 15}, {P_DDS2_SHAPE, 2}, {P_DDS2_LVL, 0.5f}, {P_DDS2_COARSE, 7}, {P_RING, 0.8f},
    {P_DDS1_LVL, 0.5f}, {P_CUTOFF, 9000}, {P_RES, 0.05f}, {P_ENVAMT, 0.3f}, {P_KEYTRK, 1.0f},
    {P_E1A, 0.001f}, {P_E1D, 1.5f}, {P_E1S, 0.0f}, {P_E1R, 2.0f},
    {P_E2A, 0.001f}, {P_E2D, 2.5f}, {P_E2S, 0.0f}, {P_E2R, 3.0f}, {P_VCAVEL, 0.8f},
    {P_BIN, 1}, {P_BINDET, 0.6f}, {P_BINFILT, 0.4f},
    {P_CHORUS, 1}, {P_DMIX, 0.35f}, {P_DTIME, 500}, {P_DFB, 0.5f}, END};

static const pv_t METAL[] = {
    {P_DDS1_WAVE, 13}, {P_DDS2_SHAPE, 0}, {P_DDS2_COARSE, 5}, {P_DDS2_LVL, 0.0f}, {P_XMOD, 0.55f},
    {P_CUTOFF, 2500}, {P_RES, 0.4f}, {P_ENVAMT, 0.6f}, {P_SAT, 0.5f},
    {P_E1A, 0.003f}, {P_E1D, 0.7f}, {P_E1S, 0.15f}, {P_E1R, 0.5f},
    {P_E2A, 0.003f}, {P_E2D, 0.9f}, {P_E2S, 0.3f}, {P_E2R, 0.6f},
    {P_BIN, 1}, {P_BINDET, 0.3f}, {P_L1RATE, 5.5f}, {P_L1FILT, 0.1f}, {P_L1FADE, 0.8f},
    {P_CHORUS, 2}, END};

static const pv_t ORGAN[] = {
    {P_DDS1_WAVE, 7}, {P_DDS2_SHAPE, 2}, {P_DDS2_OCT, 1}, {P_DDS2_LVL, 0.2f},
    {P_CUTOFF, 7000}, {P_RES, 0.0f}, {P_ENVAMT, 0.0f},
    {P_E1S, 1.0f}, {P_E2A, 0.003f}, {P_E2D, 0.1f}, {P_E2S, 1.0f}, {P_E2R, 0.08f}, {P_VCAVEL, 0.1f},
    {P_L1RATE, 6.2f}, {P_L1PITCH, 0.12f}, {P_BIN, 1}, {P_BINDET, 0.2f}, {P_BINLFO, 0.5f},
    {P_CHORUS, 3}, {P_DRIVE, 0.2f}, END};

static const pv_t DRIFTSEQ[] = {
    {P_DDS1_WAVE, 3}, {P_DDS2_SHAPE, 1}, {P_DDS2_PW, 0.2f}, {P_DDS2_LVL, 0.5f}, {P_DDS2_OCT, -1},
    {P_L2SHAPE, 5}, {P_L2RATE, 6.0f}, {P_L2PW, 0.4f},
    {P_CUTOFF, 900}, {P_RES, 0.65f}, {P_ENVAMT, 0.5f}, {P_L1SHAPE, 5}, {P_L1RATE, 3.0f}, {P_L1FILT, 0.35f},
    {P_E1A, 0.002f}, {P_E1D, 0.18f}, {P_E1S, 0.0f}, {P_E1R, 0.1f},
    {P_E2A, 0.002f}, {P_E2D, 0.25f}, {P_E2S, 0.0f}, {P_E2R, 0.1f},
    {P_BIN, 1}, {P_BINFILT, 0.5f}, {P_DMIX, 0.3f}, {P_DTIME, 250}, {P_DFB, 0.55f}, END};

static const pv_t BRADBURY[] = {   /* the plugin preset "Bradbury" (Bradbury.sebastian), every parameter */
    {P_BEND, 8}, {P_BINDET, 0.4f}, {P_BINFILT, 0.8118f}, {P_BINLFO, 0.4573f}, {P_BIN, 1}, {P_CHORUS, 1},
    {P_DDS1_LVL, 0.8f}, {P_DDS1_MORPH, 0}, {P_DDS1_OCT, 0}, {P_DDS1_SUPER, 1}, {P_DDS1_SDET, 0.45f},
    {P_DDS1_SMIX, 0.8f}, {P_DDS1_WAVE, 2}, {P_DDS2_COARSE, 0}, {P_DDS2_FINE, 7}, {P_DDS2_LVL, 0.25f},
    {P_DDS2_OCT, -1}, {P_DDS2_PW, 0.5f}, {P_DDS2_SHAPE, 0}, {P_DDS2_SYNC, 0}, {P_DFB, 0.7791f}, {P_DMIX, 0.3006f},
    {P_DPP, 1}, {P_DTIME, 420}, {P_DTONE, 3999.9998f}, {P_DRIFT, 0.6162f}, {P_DRIVE, 0.3034f}, {P_E1A, 0.9f},
    {P_E1D, 2.5f}, {P_E1R, 2}, {P_E1S, 0.35f}, {P_E1PITCH, 0}, {P_E2A, 0.6f}, {P_E2D, 1}, {P_E2R, 2.5f},
    {P_E2S, 0.9f}, {P_HPF, 10}, {P_L1DELAY, 0}, {P_L1FADE, 1.5f}, {P_L1SYNC, 0}, {P_L1RATE, 7.067f}, {P_L1SHAPE, 0},
    {P_L1FILT, 0.15f}, {P_L1PW, 0}, {P_L1PITCH, 0}, {P_L2RATE, 0.5f}, {P_L2SHAPE, 1}, {P_L2MORPH, 0}, {P_L2PW, 0},
    {P_L2PITCH, 0}, {P_MASTER, -6.3119f}, {P_GLIDE, 0}, {P_RING, 0}, {P_UNIDET, 0.3138f}, {P_VCAVEL, 0.5f},
    {P_CUTOFF, 1644.1133f}, {P_ENVAMT, 0.45f}, {P_KEYTRK, 0.6f}, {P_RES, 0.15f}, {P_SAT, 0.2f}, {P_VCFVEL, 0.3f},
    {P_MODE, 0}, {P_XMOD, 0}, END};

/* a sound's arpeggio: mode (0 UP, 1 DOWN, 2 UP-DN, 3 RANDOM, 4 ORDER), rate (0 1/4 .. 3 1/16 .. 5 1/32), gate %,
 * octaves; ARP_OFF: the arpeggiator off with this sound */
#define ARP(mode, rate, gate, oct) (SEB_ARP_SET | SEB_ARP_ON | (rate) << 3 | (mode)), gate, oct
#define ARP_OFF SEB_ARP_SET, 60, 1

static const struct {
    const char *name;
    const pv_t *v;
    uint8_t chord, strum, arp, arp_gate, arp_oct;
} FACTORY[SEB_FACTORY_COUNT] = {
    {"RBATTY", RBATTY, CH_VANGEL2, 14, ARP(2, 1, 85, 1)},   /* its chord arpeggiated up and down in eighths */
    {"RACHAEL", RACHAEL, CH_ADD9, 25, ARP_OFF},
    {"GAFF", GAFF, CH_OFF, 0, ARP_OFF},
    {"PRIS", PRIS, CH_OFF, 0, ARP_OFF},
    {"TYRELL", TYRELL, CH_MIN, 0, ARP(2, 3, 55, 2)},
    {"KOWALSKI", KOWALSKI, CH_OCT, 0, ARP(0, 3, 35, 1)},
    {"CHEW", CHEW, CH_SUS2, 60, ARP_OFF},
    {"BRADBURY", BRADBURY, CH_VANGELIS, 14, ARP_OFF},
    {"BRASS 80", BRASS, CH_SUS4, 6, ARP_OFF},
    {"RAINFALL", RAIN, CH_OCT5, 25, ARP_OFF},
    {"BINAURAL PAD", PAD, CH_OFF, 0, ARP_OFF},
    {"SUPER LEAD", LEAD, CH_OFF, 0, ARP_OFF},
    {"LADDER BASS", BASS, CH_OFF, 0, ARP_OFF},
    {"VOWEL KEYS", VOWEL, CH_OFF, 0, ARP_OFF},
    {"SYNC SCREAM", SYNC, CH_OFF, 0, ARP_OFF},
    {"GLASS BELLS", BELLS, CH_OFF, 0, ARP_OFF},
    {"X-MOD METAL", METAL, CH_OFF, 0, ARP_OFF},
    {"ORGAN BARS", ORGAN, CH_OFF, 0, ARP_OFF},
    {"DRIFT SEQ", DRIFTSEQ, CH_OFF, 0, ARP_OFF},
    {"INIT", INIT, CH_OFF, 0, ARP_OFF},
};

const char *const SEB_CHORD_NAMES[CH_COUNT] = {"OFF", "5TH", "OCT+5", "SUS2", "SUS4", "MAJ", "MIN", "MAJ7", "MIN7",
                                               "MIN9", "ADD9", "VANGELIS", "USER", "VANGEL 2", "OCT"};
const uint8_t SEB_CHORD_ORDER[CH_COUNT] = {CH_OFF, CH_OCT, CH_5TH, CH_OCT5, CH_SUS2, CH_SUS4, CH_MAJ, CH_MIN,
                                           CH_MAJ7, CH_MIN7, CH_MIN9, CH_ADD9, CH_VANGELIS, CH_VANGEL2, CH_USER};
/* the voicings, from the root, in semitones. VANGELIS is open: root, fifth, ninth, tenth, twelfth. VANGEL 2 is the
 * sweeter one: root, fifth, octave, tenth and thirteenth (C G C E A: an open major sixth, nothing rubbing) */
static const int8_t VOICINGS[CH_COUNT][SEB_CHORD_MAX + 1] = {
    {1, 0}, {2, 0, 7}, {3, 0, 7, 12}, {3, 0, 2, 7}, {3, 0, 5, 7}, {3, 0, 4, 7}, {3, 0, 3, 7}, {4, 0, 4, 7, 11},
    {4, 0, 3, 7, 10}, {5, 0, 3, 7, 10, 14}, {4, 0, 4, 7, 14}, {5, 0, 7, 14, 16, 19}, {1, 0},
    {5, 0, 7, 12, 16, 21}, {2, 0, 12},
};

int seb_chord_notes(const seb_chord_t *c, int root, int *out)
{
    int i, n = 0, t = c ? c->type : CH_OFF;
    if (t == CH_USER && c->n > 0) {
        for (i = 0; i < c->n && i < SEB_CHORD_MAX; i++)
            if (root + c->iv[i] >= 0 && root + c->iv[i] <= 127)
                out[n++] = root + c->iv[i];
        return n;
    }
    if (t < 0 || t >= CH_COUNT || t == CH_USER)
        t = CH_OFF;
    for (i = 0; i < VOICINGS[t][0]; i++)
        if (root + VOICINGS[t][1 + i] <= 127)
            out[n++] = root + VOICINGS[t][1 + i];
    return n;
}

const char *seb_factory_name(int i) { return i >= 0 && i < SEB_FACTORY_COUNT ? FACTORY[i].name : ""; }

void seb_factory_load(int i, seb_chord_t *chord)
{
    const pv_t *pv;
    if (i < 0 || i >= SEB_FACTORY_COUNT)
        return;
    seb_set_all_defaults();
    for (pv = FACTORY[i].v; pv->p != 255; pv++)
        seb_set(pv->p, pv->v);
    if (chord) {
        uint8_t k;
        chord->type = FACTORY[i].chord;
        chord->strum = FACTORY[i].strum;
        chord->n = 0;
        chord->arp = FACTORY[i].arp;
        chord->arp_gate = FACTORY[i].arp_gate;
        chord->arp_oct = FACTORY[i].arp_oct;
        for (k = 0; k < SEB_CHORD_MAX; k++)
            chord->iv[k] = 0;
    }
}

void seb_preset_pack(seb_preset_t *pr)
{
    int i;
    pr->magic = SEB_PRESET_MAGIC;
    pr->count = P_COUNT;
    for (i = 0; i < P_COUNT; i++)
        pr->v[i] = (uint16_t)(seb_param_to_norm(i, seb_get(i)) * 65535.0f + 0.5f);
    for (; i < SEB_PRESET_SLOTS; i++)
        pr->v[i] = 0;
}

int seb_preset_unpack(const seb_preset_t *pr)
{
    int i;
    if (pr->magic != SEB_PRESET_MAGIC || pr->count == 0 || pr->count > SEB_PRESET_SLOTS)
        return -1;
    seb_set_all_defaults();
    for (i = 0; i < pr->count && i < P_COUNT; i++)
        seb_set(i, seb_param_from_norm(i, (float)pr->v[i] / 65535.0f));
    return 0;
}
