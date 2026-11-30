/* Sebastian FM-1 — the parameter table and its conversions (no libc: the firmware links none) */
#include "seb_params.h"
#include "fastmath.h"

const char *const SEB_WAVE_NAMES[16] = {"SINE", "TRI", "SAW", "SQUARE", "PULSE25", "PULSE12", "DUALSAW", "ORGAN",
                                        "VOWEL A", "VOWEL O", "BELL", "HOLLOW", "BUZZ", "METAL", "GRAIN", "GLASS"};
static const char *const DDS2_NAMES[] = {"SAW", "PULSE", "TRI", "NOISE"};
static const char *const LFO_NAMES[] = {"SINE", "TRI", "SAW UP", "SAW DN", "SQUARE", "S&H", "RANDOM"};
static const char *const MODE_NAMES[] = {"POLY", "MONO", "UNI 2", "UNI 4", "UNI 6"};
static const char *const CHORUS_NAMES[] = {"OFF", "I", "II", "I+II"};
static const char *const ONOFF[] = {"OFF", "ON"};

#define F(id, l, u, mn, mx, d, sk) {id, l, PT_FLOAT, u, mn, mx, d, sk, 0}
#define C(id, l, mx, d, names) {id, l, PT_CHOICE, U_NONE, 0, mx, d, 1, names}
#define B(id, l, d) {id, l, PT_BOOL, U_NONE, 0, 1, d, 1, ONOFF}

const seb_param_t SEB_PARAMS[P_COUNT] = {
    C("dds1Wave", "WAVE", 15, 2, SEB_WAVE_NAMES),
    F("dds1Morph", "MORPH", U_NONE, 0, 1, 0, 1),
    F("dds1Octave", "OCTAVE", U_OCT, -2, 2, 0, 1),
    B("dds1Super", "SUPER", 0),
    F("dds1SuperDetune", "S.DETUNE", U_NONE, 0, 1, 0.35f, 1),
    F("dds1SuperMix", "S.MIX", U_NONE, 0, 1, 0.7f, 1),
    F("dds1Level", "LEVEL 1", U_NONE, 0, 1, 0.8f, 1),

    C("dds2Shape", "SHAPE", 3, 0, DDS2_NAMES),
    F("dds2Octave", "OCTAVE", U_OCT, -2, 2, 0, 1),
    F("dds2Coarse", "COARSE", U_ST, -12, 12, 0, 1),
    F("dds2Fine", "FINE", U_CT, -100, 100, 0, 1),
    F("dds2PW", "PW", U_NONE, 0.05f, 0.95f, 0.5f, 1),
    B("dds2Sync", "SYNC", 0),
    F("dds2Level", "LEVEL 2", U_NONE, 0, 1, 0, 1),
    F("xmodDepth", "X-MOD", U_NONE, 0, 1, 0, 1),
    F("ringMod", "RING", U_NONE, 0, 1, 0, 1),

    F("hpfCutoff", "HPF", U_HZ, 10, 4000, 10, 0.3f),
    F("vcfCutoff", "CUTOFF", U_HZ, 20, 18000, 8000, 0.25f),
    F("vcfRes", "RESO", U_NONE, 0, 1.1f, 0.1f, 1),
    F("vcfEnvAmt", "ENV AMT", U_NONE, -1, 1, 0.4f, 1),
    F("vcfKeyTrack", "KEY TRK", U_NONE, 0, 1, 0.5f, 1),
    F("vcfSat", "SAT", U_NONE, 0, 1, 0.2f, 1),
    F("vcfVel", "VEL>VCF", U_NONE, 0, 1, 0.3f, 1),

    F("env1A", "ATTACK", U_S, 0.001f, 10, 0.01f, 0.3f),
    F("env1D", "DECAY", U_S, 0.001f, 10, 0.4f, 0.3f),
    F("env1S", "SUSTAIN", U_NONE, 0, 1, 0.3f, 1),
    F("env1R", "RELEASE", U_S, 0.001f, 10, 0.3f, 0.3f),
    F("env1ToPitch", "E1>DDS2", U_NONE, -1, 1, 0, 1),

    F("env2A", "ATTACK", U_S, 0.001f, 10, 0.005f, 0.3f),
    F("env2D", "DECAY", U_S, 0.001f, 10, 0.5f, 0.3f),
    F("env2S", "SUSTAIN", U_NONE, 0, 1, 0.8f, 1),
    F("env2R", "RELEASE", U_S, 0.001f, 10, 0.3f, 0.3f),
    F("vcaVel", "VEL>VCA", U_NONE, 0, 1, 0.5f, 1),

    F("lfo1Rate", "RATE", U_HZ, 0.02f, 30, 4, 0.3f),
    C("lfo1Shape", "SHAPE", 6, 0, LFO_NAMES),
    F("lfo1Delay", "DELAY", U_S, 0, 4, 0, 0.5f),
    F("lfo1Fade", "FADE", U_S, 0, 4, 0, 0.5f),
    F("lfo1ToPitch", ">PITCH", U_NONE, 0, 1, 0, 1),
    F("lfo1ToFilter", ">FILTER", U_NONE, -1, 1, 0, 1),
    F("lfo1ToPW", ">PW", U_NONE, 0, 1, 0, 1),
    B("lfo1KeySync", "KEY SYNC", 0),

    F("lfo2Rate", "RATE", U_HZ, 0.02f, 60, 0.5f, 0.3f),
    C("lfo2Shape", "SHAPE", 6, 1, LFO_NAMES),
    F("lfo2ToPitch", ">DDS1", U_NONE, 0, 1, 0, 1),
    F("lfo2ToMorph", ">MORPH", U_NONE, 0, 1, 0, 1),
    F("lfo2ToPW", ">PW", U_NONE, 0, 1, 0, 1),

    B("binaural", "BINAURAL", 1),
    F("binDetune", "BIN.DET", U_NONE, 0, 1, 0.3f, 1),
    F("binFilterOffset", "BIN.FILT", U_NONE, -1, 1, 0.15f, 1),
    F("binLfoPhase", "BIN.LFO", U_NONE, 0, 1, 0.25f, 1),
    C("voiceMode", "MODE", 4, 0, MODE_NAMES),
    F("unisonDetune", "UNI.DET", U_NONE, 0, 1, 0.2f, 1),
    F("portamento", "GLIDE", U_NONE, 0, 1, 0, 1),
    F("drift", "DRIFT", U_NONE, 0, 1, 0.25f, 1),
    F("bendRange", "BEND", U_ST, 0, 24, 2, 1),

    F("drive", "DRIVE", U_NONE, 0, 1, 0, 1),
    C("chorusMode", "CHORUS", 3, 0, CHORUS_NAMES),
    F("delayTime", "TIME", U_MS, 10, 600, 380, 0.5f),
    F("delayFeedback", "FEEDBACK", U_NONE, 0, 0.95f, 0.35f, 1),
    F("delayTone", "TONE", U_HZ, 500, 12000, 4000, 0.3f),
    B("delayPingPong", "PINGPONG", 1),
    F("delayMix", "DLY MIX", U_NONE, 0, 1, 0, 1),
    F("masterVolume", "VOLUME", U_DB, -40, 6, -6, 1),
};

static int streq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

int seb_param_index(const char *id)
{
    int i;
    for (i = 0; i < P_COUNT; i++)
        if (streq(SEB_PARAMS[i].id, id))
            return i;
    return -1;
}

int seb_param_count_choices(int p) { return (int)SEB_PARAMS[p].max + 1; }

static int is_integer(const seb_param_t *d)
{
    return d->type != PT_FLOAT || d->unit == U_OCT || d->unit == U_ST || d->unit == U_INT || d->unit == U_BPM;
}

float seb_def_clamp(const seb_param_t *d, float v)
{
    v = fm_clampf(v, d->min, d->max);
    if (is_integer(d))
        v = fm_floorf(v + 0.5f);
    return v;
}
float seb_param_clamp(int p, float v) { return seb_def_clamp(&SEB_PARAMS[p], v); }

float seb_param_to_norm(int p, float v) { return seb_def_to_norm(&SEB_PARAMS[p], v); }
float seb_param_from_norm(int p, float n) { return seb_def_from_norm(&SEB_PARAMS[p], n); }
void seb_param_text(int p, float v, char *b) { seb_def_text(&SEB_PARAMS[p], v, b); }

float seb_def_to_norm(const seb_param_t *d, float v)
{
    float n = (fm_clampf(v, d->min, d->max) - d->min) / (d->max - d->min);
    if (d->skew != 1.0f && n > 0.0f)
        n = fm_powf(n, d->skew);
    return n;
}

float seb_def_from_norm(const seb_param_t *d, float n)
{
    n = fm_clampf(n, 0.0f, 1.0f);
    if (d->skew != 1.0f && n > 0.0f)
        n = fm_powf(n, 1.0f / d->skew);
    return seb_def_clamp(d, d->min + (d->max - d->min) * n);
}

/* --------------------------------------------------------------------------- text, without printf */
static char *put_str(char *b, const char *s)
{
    while (*s)
        *b++ = *s++;
    *b = 0;
    return b;
}

static char *put_int(char *b, int32_t v)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}

/* v with `dec` decimals (0..2), rounded */
static char *put_fixed(char *b, float v, int dec)
{
    int32_t scale = dec == 2 ? 100 : dec == 1 ? 10 : 1, i;
    int32_t q = (int32_t)(fm_fabsf(v) * (float)scale + 0.5f);
    if (v < 0.0f && q)
        *b++ = '-';
    b = put_int(b, q / scale);
    if (dec) {
        *b++ = '.';
        i = q % scale;
        if (dec == 2 && i < 10)
            *b++ = '0';
        b = put_int(b, i);
    }
    return b;
}

void seb_def_text(const seb_param_t *d, float v, char *b)
{
    if (d->type != PT_FLOAT) {
        int i = (int)(v + 0.5f);
        if (i < 0)
            i = 0;
        if (i > (int)d->max)
            i = (int)d->max;
        put_str(b, d->choices[i]);
        return;
    }
    switch (d->unit) {
    case U_HZ:
        if (v >= 1000.0f)
            put_str(put_fixed(b, v / 1000.0f, v >= 10000.0f ? 1 : 2), "k");
        else
            put_str(put_fixed(b, v, v < 10.0f ? 2 : 0), "Hz");
        break;
    case U_S:
        if (v < 1.0f)
            put_str(put_int(b, (int32_t)(v * 1000.0f + 0.5f)), "ms");
        else
            put_str(put_fixed(b, v, 2), "s");
        break;
    case U_MS:
        put_str(put_int(b, (int32_t)(v + 0.5f)), "ms");
        break;
    case U_DB:
        put_str(put_fixed(b, v, 1), "dB");
        break;
    case U_OCT:
    case U_ST:
        if (v > 0.0f)
            *b++ = '+';
        put_int(b, (int32_t)(v < 0.0f ? v - 0.5f : v + 0.5f));
        break;
    case U_CT:
        if (v > 0.0f)
            *b++ = '+';
        put_str(put_int(b, (int32_t)(v < 0.0f ? v - 0.5f : v + 0.5f)), "ct");
        break;
    case U_PCT:
        put_str(put_int(b, (int32_t)(v + 0.5f)), "%");
        break;
    case U_BPM:
    case U_INT:
        put_int(b, (int32_t)(v + 0.5f));
        break;
    default:
        if (d->min < 0.0f && v > 0.004f)
            *b++ = '+';
        put_fixed(b, v, 2);
        break;
    }
}
