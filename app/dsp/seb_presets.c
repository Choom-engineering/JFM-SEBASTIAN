/* Sebastian FM-1 — factory presets: the plugin's ten (Source/dsp/Presets.h), by the same parameters */
#include "seb_presets.h"
#include "seb_engine.h"

typedef struct {
    uint8_t p;
    float v;
} pv_t;

#define END {255, 0}

static const pv_t INIT[] = {END};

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

static const struct {
    const char *name;
    const pv_t *v;
} FACTORY[SEB_FACTORY_COUNT] = {
    {"INIT", INIT}, {"BINAURAL PAD", PAD}, {"SUPER LEAD", LEAD}, {"LADDER BASS", BASS},
    {"VOWEL KEYS", VOWEL}, {"SYNC SCREAM", SYNC}, {"GLASS BELLS", BELLS}, {"X-MOD METAL", METAL},
    {"ORGAN BARS", ORGAN}, {"DRIFT SEQ", DRIFTSEQ}, {"BRADBURY", BRADBURY},
};

const char *seb_factory_name(int i) { return i >= 0 && i < SEB_FACTORY_COUNT ? FACTORY[i].name : ""; }

void seb_factory_load(int i)
{
    const pv_t *pv;
    if (i < 0 || i >= SEB_FACTORY_COUNT)
        return;
    seb_set_all_defaults();
    for (pv = FACTORY[i].v; pv->p != 255; pv++)
        seb_set(pv->p, pv->v);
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
