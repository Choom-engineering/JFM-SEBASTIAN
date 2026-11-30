/* Sebastian FM-1 — the sound engine (see seb_engine.h). Compiled at -O2 as its own unit (fm1.toml o2).
 *
 * Budget on the FM-1 (fm1-base): 44.1 kHz, 256-frame blocks, two cores at 360 MHz with a single-precision FPU,
 * 96 KB of RAM and a 336 KB pool for big buffers, no external RAM. So, against the plugin:
 *  - wavetables: 16 waves x 8 mips x 512 points, int16, built at boot in the pool (131 KB; the plugin's are 1.3 MB);
 *  - the ladder is a zero-delay-feedback (TPT) 4-pole with its saturation at the input, at 1x (the plugin's is a
 *    Huovilainen model at 2x): the same response, a fraction of the cost;
 *  - envelopes, LFOs, pitch and cutoff run at a control rate of 16 samples, the VCA interpolated per sample;
 *  - the delay is 600 ms, int16, in the pool (106 KB); the chorus 46 ms, float.
 * Everything a voice writes is its own: the two cores render two halves of the voices without sharing. */
#include "seb_engine.h"
#include "fastmath.h"
#include "plat.h"                               /* PLAT_POOL */

#define NWAVES 16u
#define NMIPS 8u
#define WT_BITS 9u
#define WT_SIZE (1u << WT_BITS)                 /* 512 */
#define WT_MAXH (WT_SIZE / 2u)                  /* 256 harmonics in mip 0 */
#define NSUPER 7u
#define INV16 (1.0f / 32768.0f)
#define PH2F (1.0f / 4294967296.0f)
#define F2PH 4294967296.0f
#define NSUB (SEB_MAX_BLOCK / SEB_CTRL)

static int16_t wt[NWAVES][NMIPS][WT_SIZE + 1] PLAT_POOL;   /* +1: the guard point for the interpolation */

/* ------------------------------------------------------------------------------------------------ helpers */
#define AI static inline __attribute__((always_inline))   /* RAM code may call only RAM code: helpers inlined, always */
AI float sat(float x)                           /* tanh, Pade 3/2, bounded at +-1 */
{
    float x2;
    if (x < -3.0f)
        return -1.0f;
    if (x > 3.0f)
        return 1.0f;
    x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
AI float lerpf(float a, float b, float t) { return a + (b - a) * t; }
/* no denormals: a value that decays toward 0 is set to 0 well before (they cost many times a normal operation) */
AI float absf(float x) { return x < 0.0f ? -x : x; }
AI float flush(float x) { return absf(x) < 1e-15f ? 0.0f : x; }
/* a smoother: one step toward target, landing on it when close */
AI float glide_to(float z, float target, float a)
{
    z += (target - z) * a;
    return absf(target - z) < 1e-6f * (absf(target) + 1e-3f) ? target : z;
}
AI uint32_t xorshift(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}
AI float rnd_bi(uint32_t *s) { return (float)(int32_t)xorshift(s) * (1.0f / 2147483648.0f); }
static inline float rnd_uni(uint32_t *s) { return (float)(xorshift(s) >> 8) * (1.0f / 16777216.0f); }
static inline float midi_hz(float note) { return 440.0f * fm_exp2f((note - 69.0f) * (1.0f / 12.0f)); }

/* --------------------------------------------------------------------------------------------- parameters */
static volatile float par[P_COUNT];             /* written by the UI or presets, read once a block */

void seb_set(int p, float v)
{
    if (p >= 0 && p < P_COUNT)
        par[p] = seb_param_clamp(p, v);
}
float seb_get(int p) { return p >= 0 && p < P_COUNT ? par[p] : 0.0f; }
void seb_set_all_defaults(void)
{
    int i;
    for (i = 0; i < P_COUNT; i++)
        par[i] = SEB_PARAMS[i].def;
}

/* ------------------------------------------------------------------------------------------- wavetables */
/* harmonic h (1..256) of wave w: amplitude, and its phase in *ph (radians) */
static float spectrum(uint32_t w, uint32_t h, float *ph)
{
    float x = (float)h;
    *ph = 0.0f;
    switch (w) {
    case 0: return h == 1 ? 1.0f : 0.0f;                                      /* sine */
    case 1: return (h & 1u) ? (((h / 2u) & 1u) ? -1.0f : 1.0f) / (x * x) : 0.0f;   /* triangle */
    case 2: return 1.0f / x;                                                  /* saw */
    case 3: return (h & 1u) ? 1.0f / x : 0.0f;                               /* square */
    case 4: *ph = FM_PI * 0.5f; return 2.0f / (FM_PI * x) * fm_sinf(FM_PI * x * 0.25f);    /* pulse 25 % */
    case 5: *ph = FM_PI * 0.5f; return 2.0f / (FM_PI * x) * fm_sinf(FM_PI * x * 0.125f);   /* pulse 12.5 % */
    case 6: return 1.0f / x + ((h & 1u) ? 0.0f : 0.7f / (float)(h / 2u));   /* dual saw (octave) */
    case 7:                                                                   /* organ: drawbars */
        switch (h) {
        case 1: return 1.0f; case 2: return 0.8f; case 3: return 0.6f; case 4: return 0.5f;
        case 6: return 0.3f; case 8: return 0.25f; case 12: return 0.1f; case 16: return 0.08f;
        default: return 0.0f;
        }
    case 8:                                                                   /* vowels: formant bumps */
    case 9: {
        float f1 = w == 8 ? 6.0f : 4.0f, f2 = w == 8 ? 11.0f : 8.0f, f3 = w == 8 ? 24.0f : 22.0f;
        float bw = w == 8 ? 2.5f : 1.8f, d1 = (x - f1) / bw, d2 = (x - f2) / bw, d3 = (x - f3) / bw;
        float env = fm_expf(-d1 * d1) + 0.6f * fm_expf(-d2 * d2) + 0.35f * fm_expf(-d3 * d3);
        return (1.0f / x) * (0.15f + env);
    }
    case 10:                                                                  /* bell */
        *ph = 0.3f * x;
        switch (h) {
        case 1: return 1.0f; case 3: return 0.6f; case 5: return 0.45f; case 9: return 0.3f;
        case 14: return 0.2f; case 19: return 0.12f;
        default: return 0.0f;
        }
    case 11: return (h & 1u) ? 1.0f / fm_powf(x, 1.6f) : 0.0f;              /* hollow */
    case 12: return h <= 24u ? 1.0f / (1.0f + 0.05f * x) : 240.0f / (x * x);   /* buzz */
    case 13: *ph = 0.7f * x; return (h % 7u == 1u || h % 7u == 3u) ? 1.0f / fm_powf(x, 0.85f) : 0.0f;   /* metal */
    case 14: {                                                                /* grain: pseudo-random spectrum */
        uint32_t s = 0xC0FFEEu + h * 2654435761u;
        xorshift(&s);
        *ph = rnd_uni(&s) * FM_TWO_PI;
        return (0.4f + 0.6f * rnd_uni(&s)) / x;
    }
    default:                                                                  /* glass */
        return (h == 1 || h == 2 || h == 4 || h == 7 || h == 11 || h == 16 || h == 23) ? 1.0f / fm_sqrtf(x) : 0.0f;
    }
}

static void build_tables(void)
{
    static float sn[WT_SIZE], acc[WT_SIZE], sp[WT_MAXH + 1], cp[WT_MAXH + 1];
    uint32_t w, m, h, i;
    for (i = 0; i < WT_SIZE; i++)
        sn[i] = fm_sinf(FM_TWO_PI * (float)i / (float)WT_SIZE);
    for (w = 0; w < NWAVES; w++) {
        float norm = 1.0f;
        for (h = 1; h <= WT_MAXH; h++) {        /* a sin(t + ph) = a cos(ph) sin t + a sin(ph) cos t */
            float ph, a = spectrum(w, h, &ph);
            sp[h] = a * fm_cosf(ph);
            cp[h] = a * fm_sinf(ph);
        }
        for (m = 0; m < NMIPS; m++) {
            uint32_t maxh = WT_MAXH >> m;
            for (i = 0; i < WT_SIZE; i++)
                acc[i] = 0.0f;
            for (h = 1; h <= maxh; h++) {
                float s = sp[h], c = cp[h];
                if (s == 0.0f && c == 0.0f)
                    continue;
                for (i = 0; i < WT_SIZE; i++) {
                    uint32_t k = (h * i) & (WT_SIZE - 1u);
                    acc[i] += s * sn[k] + c * sn[(k + WT_SIZE / 4u) & (WT_SIZE - 1u)];
                }
            }
            if (m == 0) {                       /* one gain for every mip: no step in level across the keyboard */
                float pk = 0.0f;
                for (i = 0; i < WT_SIZE; i++)
                    pk = fm_maxf(pk, fm_fabsf(acc[i]));
                norm = pk > 1e-6f ? 32000.0f / pk : 0.0f;
            }
            for (i = 0; i < WT_SIZE; i++) {
                float v = fm_clampf(acc[i] * norm, -32767.0f, 32767.0f);
                wt[w][m][i] = (int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f);
            }
            wt[w][m][WT_SIZE] = wt[w][m][0];
        }
    }
}

static inline uint32_t mip_for(uint32_t inc)    /* the mip whose harmonics all stay below Nyquist */
{
    float allowed = 0.5f / ((float)inc * PH2F + 1e-9f);
    uint32_t m = 0;
    while (m < NMIPS - 1u && (float)(WT_MAXH >> m) > allowed)
        m++;
    return m;
}

AI float wt_read(const int16_t *t, uint32_t ph)
{
    uint32_t i = ph >> (32u - WT_BITS);
    float f = (float)(ph & ((1u << (32u - WT_BITS)) - 1u)) * (1.0f / (float)(1u << (32u - WT_BITS)));
    float a = (float)t[i];
    return a + ((float)t[i + 1u] - a) * f;
}

/* -------------------------------------------------------------------------------------------- the voices */
enum { ST_IDLE, ST_ATT, ST_DEC, ST_SUS, ST_REL };

typedef struct {
    uint32_t ph[NSUPER], ph2;                   /* DDS1's stack and DDS2's phase */
    uint32_t rng;
    float tri, last2;                           /* DDS2: triangle integrator, last output (cross-mod) */
    float s1, s2, s3, s4;                       /* ladder */
    float h1, h2;                               /* high-pass */
    float lfo_ph, lfo_a, lfo_b, lfo_fade, lfo_wait;
    float drift, drift_off;
    float cut_prev;                             /* the last control step's cutoff (Hz), for a smooth sweep */
} engine_t;

typedef struct {
    engine_t e[2];
    int8_t note, sustained, released_by_pedal;
    uint8_t n_eng, st1, st2;
    float vel, cur, tgt, uni_cents, pan, lv1, lv2, vca;
    uint32_t age;
    /* a voice taken while it sounds: it fades out over a few control steps first (no click), then plays this note */
    uint8_t steal, steal_released;
    int8_t steal_note;
    float steal_vel;
} voice_t;
#define STEAL_STEPS 5u                          /* 5 x 16 samples: 1.8 ms */

static voice_t voices[SEB_NUM_VOICES];
static uint32_t age_ctr, seed = 0xD3E7u;
static int8_t held[32];
static int nheld;
static int voice_limit = SEB_NUM_VOICES;
static float bend_n, mod_wheel;
static int sustain_down;

/* what a block's voices read: computed once by the first core before the voices are shared out */
typedef struct {
    uint32_t n, nsub;
    /* per control step, smoothed */
    float cutoff[NSUB], res[NSUB], morph[NSUB], lvl1[NSUB], lvl2[NSUB], pw[NSUB], xmod[NSUB], ring[NSUB];
    float smix[NSUB], envamt[NSUB], lfo2[NSUB], xf[NSUB];
    float hg_a1[NSUB], hg_a2[NSUB], hg_a3[NSUB], hg_k[NSUB];   /* the high-pass's coefficients */
    /* per block */
    int wave_a, wave_b, old_a, old_b, super, sync, binaural;
    int dds2_shape, lfo1_shape;
    float dds1_semis, dds2_semis, sdet_ratio[NSUPER], snorm;
    float keytrk, satur, vcf_vel, e1pitch, vca_vel, lfo1_rate, lfo1_pitch, lfo1_filt, lfo1_pw, lfo2_pitch,
        lfo2_pw, bin_det, bin_filt, glide, drift, bend;
    float e1a, e1d, e1s, e1r, e2a, e2d, e2s, e2r;   /* control-step coefficients */
    float lfo1_delay, lfo1_fade;
} block_t;
static block_t B;

/* smoothed copies of the continuous parameters, advanced per control step */
static float sm_cut, sm_res, sm_morph, sm_l1, sm_l2, sm_pw, sm_xmod, sm_ring, sm_smix, sm_env, sm_hpf;
static int sm_ready;
static int wave_now = -1, wave_old = 0;
static float xf_left;                           /* wavetable change: the old table's share, 1 .. 0 */
static float lfo2_ph, lfo2_a, lfo2_b;
static uint32_t lfo2_rng = 0x1234567u;

static float lfo_value(int shape, float ph, float a, float b)
{
    switch (shape) {
    case 0: return fm_sinf(FM_TWO_PI * ph);
    case 1: return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    case 2: return 2.0f * ph - 1.0f;
    case 3: return 1.0f - 2.0f * ph;
    case 4: return ph < 0.5f ? 1.0f : -1.0f;
    case 5: return a;
    default: return lerpf(a, b, 0.5f - 0.5f * fm_cosf(FM_PI * ph));
    }
}

static float step_coef(float seconds)           /* exp(-step / (t * sr)) for a control step */
{
    if (seconds < 0.0005f)
        seconds = 0.0005f;
    return fm_expf(-(float)SEB_CTRL / (seconds * SEB_SR));
}

static void prepare_block(uint32_t n)
{
    uint32_t s, k;
    float a = 0.07f;                            /* ~5 ms per control step of 0.36 ms */
    static const float DET[NSUPER] = {0.0f, -0.111f, 0.111f, -0.279f, 0.279f, -0.5f, 0.5f};
    int w = (int)par[P_DDS1_WAVE];

    B.n = n;
    B.nsub = (n + SEB_CTRL - 1u) / SEB_CTRL;
    if (!sm_ready) {
        sm_cut = par[P_CUTOFF]; sm_res = par[P_RES]; sm_morph = par[P_DDS1_MORPH]; sm_l1 = par[P_DDS1_LVL];
        sm_l2 = par[P_DDS2_LVL]; sm_pw = par[P_DDS2_PW]; sm_xmod = par[P_XMOD]; sm_ring = par[P_RING];
        sm_smix = par[P_DDS1_SMIX]; sm_env = par[P_ENVAMT]; sm_hpf = par[P_HPF];
        sm_ready = 1;
    }
    /* a new wave: the old one fades out over ~15 ms (no click) */
    if (wave_now < 0)
        wave_now = w;
    if (w != wave_now) {
        wave_old = wave_now;
        wave_now = w;
        xf_left = 1.0f;
    }
    B.wave_a = wave_now;
    B.wave_b = (wave_now + 1) % (int)NWAVES;
    B.old_a = wave_old;
    B.old_b = (wave_old + 1) % (int)NWAVES;

    for (s = 0; s < B.nsub; s++) {
        float hg, hk = 1.0f / 0.707f;
        sm_cut = glide_to(sm_cut, par[P_CUTOFF], a);
        sm_res = glide_to(sm_res, par[P_RES], a);
        sm_morph = glide_to(sm_morph, par[P_DDS1_MORPH], a);
        sm_l1 = glide_to(sm_l1, par[P_DDS1_LVL], a);
        sm_l2 = glide_to(sm_l2, par[P_DDS2_LVL], a);
        sm_pw = glide_to(sm_pw, par[P_DDS2_PW], a);
        sm_xmod = glide_to(sm_xmod, par[P_XMOD], a);
        sm_ring = glide_to(sm_ring, par[P_RING], a);
        sm_smix = glide_to(sm_smix, par[P_DDS1_SMIX], a);
        sm_env = glide_to(sm_env, par[P_ENVAMT], a);
        sm_hpf = glide_to(sm_hpf, par[P_HPF], a);
        B.cutoff[s] = sm_cut; B.res[s] = sm_res; B.morph[s] = sm_morph; B.lvl1[s] = sm_l1;
        B.lvl2[s] = sm_l2; B.pw[s] = sm_pw; B.xmod[s] = sm_xmod * sm_xmod * 0.25f; B.ring[s] = sm_ring;
        B.smix[s] = sm_smix; B.envamt[s] = sm_env;
        /* LFO 2: global, one value per control step */
        B.lfo2[s] = lfo_value((int)par[P_L2SHAPE], lfo2_ph, lfo2_a, lfo2_b);
        lfo2_ph += par[P_L2RATE] * (float)SEB_CTRL / SEB_SR;
        if (lfo2_ph >= 1.0f) {
            lfo2_ph -= 1.0f;
            lfo2_a = (int)par[P_L2SHAPE] == 6 ? lfo2_b : rnd_bi(&lfo2_rng);
            lfo2_b = rnd_bi(&lfo2_rng);
        }
        B.xf[s] = xf_left;
        xf_left = xf_left > 1.0f / 41.0f ? xf_left - 1.0f / 41.0f : 0.0f;   /* 41 steps of 16 = 15 ms */
        /* high-pass: TPT state-variable filter */
        hg = fm_tanf(FM_PI * fm_clampf(sm_hpf, 5.0f, SEB_SR * 0.45f) / SEB_SR);
        B.hg_a1[s] = 1.0f / (1.0f + hg * (hg + hk));
        B.hg_a2[s] = hg * B.hg_a1[s];
        B.hg_a3[s] = hg * B.hg_a2[s];
        B.hg_k[s] = hk;
    }

    B.super = par[P_DDS1_SUPER] > 0.5f;
    B.sync = par[P_DDS2_SYNC] > 0.5f;
    B.binaural = par[P_BIN] > 0.5f;
    B.dds2_shape = (int)par[P_DDS2_SHAPE];
    B.lfo1_shape = (int)par[P_L1SHAPE];
    B.dds1_semis = 12.0f * par[P_DDS1_OCT];
    B.dds2_semis = 12.0f * par[P_DDS2_OCT] + par[P_DDS2_COARSE] + par[P_DDS2_FINE] * 0.01f;
    for (k = 0; k < NSUPER; k++)
        B.sdet_ratio[k] = fm_exp2f(50.0f * par[P_DDS1_SDET] * DET[k] * (1.0f / 1200.0f));
    B.snorm = 1.0f;                              /* the stack's level, set per step from the smoothed mix */
    B.keytrk = par[P_KEYTRK];
    B.satur = par[P_SAT];
    B.vcf_vel = par[P_VCFVEL];
    B.e1pitch = par[P_E1PITCH];
    B.vca_vel = par[P_VCAVEL];
    B.lfo1_rate = par[P_L1RATE];
    B.lfo1_pitch = par[P_L1PITCH] * par[P_L1PITCH] * 12.0f + mod_wheel * 0.5f;
    B.lfo1_filt = par[P_L1FILT];
    B.lfo1_pw = par[P_L1PW];
    B.lfo2_pitch = par[P_L2PITCH];
    B.lfo2_pw = par[P_L2PW];
    B.bin_det = par[P_BINDET] * 12.0f;           /* +-12 cents between the ears */
    B.bin_filt = par[P_BINFILT] * 0.5f;          /* +-1/2 octave */
    B.glide = par[P_GLIDE] <= 0.001f ? 0.0f : step_coef(par[P_GLIDE] * par[P_GLIDE] * 2.5f);
    B.drift = par[P_DRIFT];
    B.bend = bend_n * par[P_BEND];
    /* decay and release: a time constant of a third of the time shown, so the sound is gone (-60 dB) about 2.3
     * times the time shown after the key, not 7 (the plugin's v0.3 used the time itself) */
    B.e1a = step_coef(par[P_E1A] * 0.6f); B.e1d = step_coef(par[P_E1D] * 0.333f); B.e1s = par[P_E1S];
    B.e1r = step_coef(par[P_E1R] * 0.333f);
    B.e2a = step_coef(par[P_E2A] * 0.6f); B.e2d = step_coef(par[P_E2D] * 0.333f); B.e2s = par[P_E2S];
    B.e2r = step_coef(par[P_E2R] * 0.333f);
    B.lfo1_delay = par[P_L1DELAY] * SEB_SR / (float)SEB_CTRL;   /* in control steps */
    B.lfo1_fade = par[P_L1FADE] <= 0.001f ? 1.0f : (float)SEB_CTRL / (par[P_L1FADE] * SEB_SR);
}

/* an envelope's control step: the level at the step's end */
static inline float env_step(uint8_t *st, float *lv, float att, float dec, float sus, float rel)
{
    switch (*st) {
    case ST_ATT:
        *lv = 1.25f + att * (*lv - 1.25f);
        if (*lv >= 1.0f) {
            *lv = 1.0f;
            *st = ST_DEC;
        }
        break;
    case ST_DEC:
        *lv = sus + dec * (*lv - sus);
        if (*lv - sus < 0.0005f) {
            *lv = sus;
            *st = ST_SUS;
        }
        break;
    case ST_SUS:
        *lv = sus;
        break;
    case ST_REL:
        *lv *= rel;
        if (*lv < 0.001f) {
            *lv = 0.0f;
            *st = ST_IDLE;
        }
        break;
    default:
        *lv = 0.0f;
    }
    return *lv;
}

/* what one control step of one engine needs, sample by sample: worked out in the flash, played from the RAM */
typedef struct {
    uint32_t inc[NSUPER], inc2;
    const int16_t *ta, *tb, *oa, *ob;
    float dt2, pw, morph, xf, lvl1, lvl2, ring, pmd, smix, mixs;
    float a1, a2, a3, hk;                       /* high-pass */
    float G, G2, G3, G4, beta, kk, inv, comp, drive, idrive;   /* ladder */
    float vca0, dvca, gl, gr;
    int super, sync, shape;
} step_t;

/* the samples of one control step: DDS 1, DDS 2, high-pass, ladder, VCA. In RAM, out of the XIP cache's way; it calls
 * nothing (its helpers are always inlined: fm1-base's tools/ramcode.py checks it at every build) */
PLAT_RAM_CODE __attribute__((noinline)) void seb_samples(engine_t *E, const step_t *c, float *out, float *out2,
                                                         uint32_t m)
{
    uint32_t i, k;
    float dt2 = c->dt2, pw = c->pw, morph = c->morph, xf = c->xf, pmd = c->pmd;
    for (i = 0; i < m; i++) {
        uint32_t p0 = E->ph[0], pm = (uint32_t)(int32_t)(E->last2 * pmd * F2PH * 0.999f), q;
        float d1, d2, x, hp, S, y4, u, vv, y1, y2, y3, t;
        int wrapped;
        /* DDS 1 */
        q = p0 + pm;
        d1 = wt_read(c->ta, q);
        if (morph > 0.0f)
            d1 = lerpf(d1, wt_read(c->tb, q), morph);
        if (xf > 0.0f)
            d1 = lerpf(d1, morph > 0.0f ? lerpf(wt_read(c->oa, q), wt_read(c->ob, q), morph) : wt_read(c->oa, q), xf);
        E->ph[0] = p0 + c->inc[0];
        wrapped = E->ph[0] < p0;
        if (c->super) {
            float side = 0.0f;
            for (k = 1; k < NSUPER; k++) {
                uint32_t pk = E->ph[k] + pm;
                float sk = wt_read(c->ta, pk);
                if (morph > 0.0f)
                    sk = lerpf(sk, wt_read(c->tb, pk), morph);
                side += sk;
                E->ph[k] += c->inc[k];
            }
            d1 = (d1 + side * c->smix) * c->mixs;
        }
        d1 *= INV16;
        /* DDS 2 (PolyBLEP) */
        if (c->sync && wrapped)
            E->ph2 = 0;
        t = (float)E->ph2 * PH2F;
        switch (c->shape) {
        case 0:
            d2 = 2.0f * t - 1.0f;
            if (t < dt2) { float r = t / dt2; d2 -= r + r - r * r - 1.0f; }
            else if (t > 1.0f - dt2) { float r = (t - 1.0f) / dt2; d2 -= r * r + r + r + 1.0f; }
            break;
        case 1: {
            float t2 = t - pw;
            d2 = t < pw ? 1.0f : -1.0f;
            if (t < dt2) { float r = t / dt2; d2 += r + r - r * r - 1.0f; }
            else if (t > 1.0f - dt2) { float r = (t - 1.0f) / dt2; d2 += r * r + r + r + 1.0f; }
            if (t2 < 0.0f) t2 += 1.0f;
            if (t2 < dt2) { float r = t2 / dt2; d2 -= r + r - r * r - 1.0f; }
            else if (t2 > 1.0f - dt2) { float r = (t2 - 1.0f) / dt2; d2 -= r * r + r + r + 1.0f; }
            break;
        }
        case 2: {
            float sq = t < 0.5f ? 1.0f : -1.0f, t2 = t - 0.5f;
            if (t < dt2) { float r = t / dt2; sq += r + r - r * r - 1.0f; }
            else if (t > 1.0f - dt2) { float r = (t - 1.0f) / dt2; sq += r * r + r + r + 1.0f; }
            if (t2 < 0.0f) t2 += 1.0f;
            if (t2 < dt2) { float r = t2 / dt2; sq -= r + r - r * r - 1.0f; }
            else if (t2 > 1.0f - dt2) { float r = (t2 - 1.0f) / dt2; sq -= r * r + r + r + 1.0f; }
            E->tri = E->tri * (1.0f - dt2 * 0.05f) + sq * 4.0f * dt2;
            d2 = E->tri;
            break;
        }
        default:
            d2 = rnd_bi(&E->rng);
        }
        E->ph2 += c->inc2;
        E->last2 = d2;
        x = d1 * c->lvl1 + d2 * c->lvl2 + c->ring * d1 * d2;
        /* high-pass 12 dB */
        {
            float v3 = x - E->h2, v1 = c->a1 * E->h1 + c->a2 * v3, v2 = E->h2 + c->a2 * E->h1 + c->a3 * v3;
            E->h1 = 2.0f * v1 - E->h1;
            E->h2 = 2.0f * v2 - E->h2;
            hp = x - c->hk * v1 - v2;
        }
        /* ladder 24 dB: the linear solution for the feedback, then the saturation at the input */
        S = c->G3 * c->beta * E->s1 + c->G2 * c->beta * E->s2 + c->G * c->beta * E->s3 + c->beta * E->s4;
        y4 = (c->G4 * hp + S) * c->inv;
        u = sat((hp - c->kk * y4) * c->drive) * c->idrive;
        vv = (u - E->s1) * c->G; y1 = vv + E->s1; E->s1 = y1 + vv;
        vv = (y1 - E->s2) * c->G; y2 = vv + E->s2; E->s2 = y2 + vv;
        vv = (y2 - E->s3) * c->G; y3 = vv + E->s3; E->s3 = y3 + vv;
        vv = (y3 - E->s4) * c->G; y4 = vv + E->s4; E->s4 = y4 + vv;
        y4 *= c->comp * (c->vca0 + c->dvca * (float)i);
        if (out2) {
            out[i] += y4 * c->gl;
            out2[i] += y4 * c->gr;
        } else {
            out[i] += y4;
        }
    }
    E->s1 = flush(E->s1); E->s2 = flush(E->s2); E->s3 = flush(E->s3); E->s4 = flush(E->s4);
    E->h1 = flush(E->h1); E->h2 = flush(E->h2); E->tri = flush(E->tri);
}

/* one engine (one ear) of a voice for one control step: its control worked out, then its m samples added into out
 * (and out2 for a panned mono voice) */
static void engine_step(voice_t *v, engine_t *E, int ear, uint32_t s, float e1, float vca0, float dvca, float *out,
                        float *out2, float gl, float gr, uint32_t m)
{
    uint32_t k, mip;
    float l1, pitch, cents, cut, oct, g, sgn = ear == 0 ? -1.0f : 1.0f;
    int bin = v->n_eng == 2;
    step_t c;

    /* LFO 1 (per engine; the right ear's may be phase-shifted) */
    if (E->lfo_wait < B.lfo1_delay) {
        E->lfo_wait += 1.0f;
        l1 = 0.0f;
    } else {
        E->lfo_fade = fm_minf(1.0f, E->lfo_fade + B.lfo1_fade);
        l1 = lfo_value(B.lfo1_shape, E->lfo_ph, E->lfo_a, E->lfo_b) * E->lfo_fade;
    }
    E->lfo_ph += B.lfo1_rate * (float)SEB_CTRL / SEB_SR;
    if (E->lfo_ph >= 1.0f) {
        E->lfo_ph -= 1.0f;
        E->lfo_a = B.lfo1_shape == 6 ? E->lfo_b : rnd_bi(&E->rng);
        E->lfo_b = rnd_bi(&E->rng);
    }

    /* drift: a slow random walk, plus each engine's own fixed offset */
    E->drift += (rnd_bi(&E->rng) - E->drift) * 0.0024f;
    cents = (E->drift * 20.0f + E->drift_off) * (0.3f + B.drift * 8.0f * 0.0875f) + (bin ? sgn * B.bin_det : 0.0f);
    pitch = v->cur + B.bend + v->uni_cents * 0.01f + cents * 0.01f + l1 * B.lfo1_pitch + B.lfo2[s] * B.lfo2_pitch * 2.0f;

    c.inc[0] = (uint32_t)(fm_minf(midi_hz(pitch + B.dds1_semis) / SEB_SR, 0.45f) * F2PH);
    c.super = B.super;
    if (B.super)
        for (k = 1; k < NSUPER; k++)
            c.inc[k] = (uint32_t)((float)c.inc[0] * B.sdet_ratio[k]);
    c.inc2 = (uint32_t)(fm_minf(midi_hz(pitch + B.dds2_semis + e1 * B.e1pitch * 24.0f) / SEB_SR, 0.45f) * F2PH);
    c.dt2 = (float)c.inc2 * PH2F;
    c.pw = fm_clampf(B.pw[s] + l1 * B.lfo1_pw * 0.45f + B.lfo2[s] * B.lfo2_pw * 0.45f, 0.05f, 0.95f);
    mip = mip_for(c.inc[0]);
    c.ta = wt[B.wave_a][mip]; c.tb = wt[B.wave_b][mip]; c.oa = wt[B.old_a][mip]; c.ob = wt[B.old_b][mip];
    c.morph = fm_clampf(B.morph[s] + B.lfo2[s] * par[P_L2MORPH] * 0.5f, 0.0f, 1.0f);
    c.xf = B.xf[s];
    c.lvl1 = B.lvl1[s]; c.lvl2 = B.lvl2[s]; c.ring = B.ring[s]; c.pmd = B.xmod[s];
    c.smix = B.smix[s];
    c.mixs = 1.0f / (1.0f + 6.0f * B.smix[s] * 0.45f);
    c.a1 = B.hg_a1[s]; c.a2 = B.hg_a2[s]; c.a3 = B.hg_a3[s]; c.hk = B.hg_k[s];
    c.sync = B.sync;
    c.shape = B.dds2_shape;

    /* cutoff: envelope, key tracking, LFO 1, velocity and the ear's offset, in octaves */
    oct = e1 * B.envamt[s] * 7.0f + B.keytrk * (v->cur - 60.0f) / 12.0f + l1 * B.lfo1_filt * 4.0f +
          (v->vel - 0.5f) * 4.0f * B.vcf_vel + (bin ? sgn * B.bin_filt : 0.0f);
    cut = fm_clampf(B.cutoff[s] * fm_exp2f(fm_clampf(oct, -10.0f, 10.0f)), 15.0f, SEB_SR * 0.45f);
    E->cut_prev = cut;
    g = fm_tanf(FM_PI * cut / SEB_SR);
    c.G = g / (1.0f + g);
    c.G2 = c.G * c.G; c.G3 = c.G2 * c.G; c.G4 = c.G3 * c.G;
    c.beta = 1.0f - c.G;
    c.kk = 4.0f * fm_clampf(B.res[s], 0.0f, 1.15f);
    c.inv = 1.0f / (1.0f + c.kk * c.G4);
    c.comp = 1.0f + 0.6f * c.kk;               /* the ladder's loss of level with resonance, partly made up */
    c.drive = 0.6f + B.satur * 3.0f;
    c.idrive = 1.0f / c.drive;
    c.vca0 = vca0; c.dvca = dvca; c.gl = gl; c.gr = gr;
    PLAT_FAR(seb_samples)(E, &c, out, out2, m);
}

static void voice_start(voice_t *v, int note, float vel, int legato);
static void release_voice(voice_t *v);

/* a voice for a block: n frames added into L / R */
static void render_voice(voice_t *v, float *L, float *R)
{
    uint32_t s, off = 0;
    float vel_scale = 1.0f - B.vca_vel + B.vca_vel * v->vel;
    float gl = fm_sqrtf(0.5f * (1.0f - v->pan)), gr = fm_sqrtf(0.5f * (1.0f + v->pan));
    for (s = 0; s < B.nsub && v->st2 != ST_IDLE; s++) {
        uint32_t m = B.n - off < SEB_CTRL ? B.n - off : SEB_CTRL;
        float e1, e2, target, dv;
        if (v->steal) {                         /* taken: down to silence, its envelopes held */
            target = v->vca * (float)(v->steal - 1u) / (float)v->steal;
            dv = (target - v->vca) / (float)m;
            if (v->n_eng == 2) {
                engine_step(v, &v->e[0], 0, s, v->lv1, v->vca, dv, L + off, 0, 1.0f, 1.0f, m);
                engine_step(v, &v->e[1], 1, s, v->lv1, v->vca, dv, R + off, 0, 1.0f, 1.0f, m);
            } else {
                engine_step(v, &v->e[0], 0, s, v->lv1, v->vca, dv, L + off, R + off, gl, gr, m);
            }
            v->vca = target;
            off += m;
            if (--v->steal == 0) {              /* silent: the new note */
                int rel = v->steal_released;
                voice_start(v, v->steal_note, v->steal_vel, 0);
                if (rel)
                    release_voice(v);
                vel_scale = 1.0f - B.vca_vel + B.vca_vel * v->vel;
                gl = fm_sqrtf(0.5f * (1.0f - v->pan));
                gr = fm_sqrtf(0.5f * (1.0f + v->pan));
            }
            continue;
        }
        if (B.glide > 0.0f)
            v->cur = v->tgt + B.glide * (v->cur - v->tgt);
        else
            v->cur = v->tgt;
        e1 = env_step(&v->st1, &v->lv1, B.e1a, B.e1d, B.e1s, B.e1r);
        e2 = env_step(&v->st2, &v->lv2, B.e2a, B.e2d, B.e2s, B.e2r);
        target = e2 * vel_scale;
        dv = (target - v->vca) / (float)m;
        if (v->n_eng == 2) {
            engine_step(v, &v->e[0], 0, s, e1, v->vca, dv, L + off, 0, 1.0f, 1.0f, m);
            engine_step(v, &v->e[1], 1, s, e1, v->vca, dv, R + off, 0, 1.0f, 1.0f, m);
        } else {
            engine_step(v, &v->e[0], 0, s, e1, v->vca, dv, L + off, R + off, gl, gr, m);
        }
        v->vca = target;
        off += m;
    }
    if (v->st2 == ST_IDLE)
        v->note = -1;
}

/* ---------------------------------------------------------------------------------------- voice handling */
static int polyphony(void)
{
    int p = par[P_BIN] > 0.5f ? SEB_NUM_VOICES / 2 : SEB_NUM_VOICES;
    return p < voice_limit ? p : voice_limit;
}
int seb_polyphony(void) { return polyphony(); }
void seb_voice_limit(int n) { voice_limit = n < 1 ? 1 : n > SEB_NUM_VOICES ? SEB_NUM_VOICES : n; }

int seb_active_voices(void)
{
    int i, c = 0;
    for (i = 0; i < SEB_NUM_VOICES; i++)
        c += voices[i].st2 != ST_IDLE;
    return c;
}

static void voice_start(voice_t *v, int note, float vel, int legato)
{
    int e;
    v->steal = 0;
    v->note = (int8_t)note;
    v->vel = vel;
    v->age = ++age_ctr;
    v->tgt = (float)note;
    v->sustained = 0;
    if (!legato || par[P_GLIDE] <= 0.001f)
        if (!legato)
            v->cur = v->tgt;
    if (legato && v->st2 != ST_REL) {
        v->n_eng = par[P_BIN] > 0.5f ? 2 : 1;
        return;                                  /* legato: the envelopes go on */
    }
    if (v->st2 != ST_IDLE && v->vca > 0.002f && v->n_eng == (par[P_BIN] > 0.5f ? 2 : 1)) {
        /* still sounding (a mono or unison voice played again in its release): retriggered as an analog one is, the
         * oscillators and filters going on and the envelopes attacking from where they are: no click */
        v->st1 = v->st2 = ST_ATT;
        for (e = 0; e < v->n_eng; e++) {
            v->e[e].lfo_wait = 0.0f;             /* the LFO's delay and fade start again */
            v->e[e].lfo_fade = 0.0f;
        }
        return;
    }
    v->n_eng = par[P_BIN] > 0.5f ? 2 : 1;
    v->st1 = v->st2 = ST_ATT;
    if (legato)
        return;
    v->vca = 0.0f;
    v->lv1 = v->lv2 = 0.0f;
    for (e = 0; e < v->n_eng; e++) {
        engine_t *E = &v->e[e];
        uint32_t k;
        for (k = 0; k < NSUPER; k++)
            E->ph[k] = xorshift(&seed);
        E->ph2 = xorshift(&seed);
        E->tri = E->last2 = 0.0f;
        E->s1 = E->s2 = E->s3 = E->s4 = 0.0f;
        E->h1 = E->h2 = 0.0f;
        E->lfo_fade = 0.0f;
        E->lfo_wait = 0.0f;
        if (par[P_L1SYNC] > 0.5f)
            E->lfo_ph = e ? par[P_BINLFO] : 0.0f;
        else if (e)
            E->lfo_ph = v->e[0].lfo_ph + par[P_BINLFO] - fm_floorf(v->e[0].lfo_ph + par[P_BINLFO]);
    }
}

static voice_t *allocate(int poly)
{
    voice_t *best = 0;
    int i;
    for (i = 0; i < poly; i++)
        if (voices[i].st2 == ST_IDLE)
            return &voices[i];
    for (i = 0; i < poly; i++)
        if (voices[i].st2 == ST_REL && (!best || voices[i].age < best->age))
            best = &voices[i];
    if (best)
        return best;
    for (i = 0; i < poly; i++)
        if (!best || voices[i].age < best->age)
            best = &voices[i];
    return best;
}

static int unison_count(int mode, int poly)
{
    int c = mode == 2 ? 2 : mode == 3 ? 4 : 6;
    return c < poly ? c : poly;
}

static void mono_play(int note, float vel, int legato_ok)
{
    int mode = (int)par[P_MODE], poly = polyphony(), i;
    int count = mode == 1 ? 1 : unison_count(mode, poly);
    float spread = par[P_UNIDET] * 30.0f;
    int legato = legato_ok && voices[0].st2 != ST_IDLE && voices[0].st2 != ST_REL;
    for (i = 0; i < count; i++) {
        voice_t *v = &voices[i];
        float t = count == 1 ? 0.0f : -1.0f + 2.0f * (float)i / (float)(count - 1);
        v->uni_cents = mode == 1 ? 0.0f : t * spread;
        v->pan = par[P_BIN] > 0.5f ? 0.0f : t * 0.8f;
        voice_start(v, note, vel, legato);
    }
}

void seb_note_on(int note, float vel)
{
    int mode = (int)par[P_MODE];
    if (note < 0 || note > 127)
        return;
    if (nheld < 32)
        held[nheld++] = (int8_t)note;
    if (mode == 0) {
        voice_t *v = allocate(polyphony());
        if (v->st2 != ST_IDLE && v->vca > 0.002f) {   /* sounding: it fades out first */
            v->steal = STEAL_STEPS;
            v->steal_note = (int8_t)note;
            v->steal_vel = vel;
            v->steal_released = 0;
            v->note = (int8_t)note;             /* (its note-off finds it) */
            v->age = ++age_ctr;
            v->sustained = 0;
            v->uni_cents = 0.0f;
            v->pan = 0.0f;
            return;
        }
        v->uni_cents = 0.0f;
        v->pan = 0.0f;
        voice_start(v, note, vel, 0);
    } else {
        mono_play(note, vel, 1);
    }
}

static void release_voice(voice_t *v)
{
    if (v->st1 != ST_IDLE)
        v->st1 = ST_REL;
    if (v->st2 != ST_IDLE)
        v->st2 = ST_REL;
}

void seb_note_off(int note)
{
    int i, mode = (int)par[P_MODE];
    for (i = 0; i < nheld; i++)
        if (held[i] == note) {
            for (; i < nheld - 1; i++)
                held[i] = held[i + 1];
            nheld--;
            break;
        }
    if (mode == 0) {
        for (i = 0; i < SEB_NUM_VOICES; i++) {
            voice_t *v = &voices[i];
            if (v->note == note && v->steal) {
                if (sustain_down)
                    v->sustained = 1;
                else
                    v->steal_released = 1;
            } else if (v->note == note && v->st2 != ST_IDLE && v->st2 != ST_REL) {
                if (sustain_down)
                    v->sustained = 1;
                else
                    release_voice(v);
            }
        }
    } else if (nheld) {
        mono_play(held[nheld - 1], voices[0].vel, 1);   /* back to the last key still held */
    } else {
        for (i = 0; i < SEB_NUM_VOICES; i++)
            if (voices[i].st2 != ST_IDLE) {
                if (sustain_down)
                    voices[i].sustained = 1;
                else
                    release_voice(&voices[i]);
            }
    }
}

void seb_sustain(int down)
{
    int i;
    sustain_down = down;
    if (!down)
        for (i = 0; i < SEB_NUM_VOICES; i++)
            if (voices[i].sustained) {
                voices[i].sustained = 0;
                if (voices[i].steal)
                    voices[i].steal_released = 1;
                else
                    release_voice(&voices[i]);
            }
}

void seb_all_notes_off(int hard)
{
    int i;
    nheld = 0;
    sustain_down = 0;
    for (i = 0; i < SEB_NUM_VOICES; i++) {
        voices[i].sustained = 0;
        voices[i].steal = 0;
        if (hard) {
            voices[i].st1 = voices[i].st2 = ST_IDLE;
            voices[i].lv1 = voices[i].lv2 = voices[i].vca = 0.0f;
            voices[i].note = -1;
        } else {
            release_voice(&voices[i]);
        }
    }
}

void seb_pitch_bend(float b) { bend_n = fm_clampf(b, -1.0f, 1.0f); }
void seb_mod_wheel(float v) { mod_wheel = fm_clampf(v, 0.0f, 1.0f); }

/* ------------------------------------------------------------------------------------------------- effects */
#define DL_LEN 26624u                            /* 603 ms */
#define CH_LEN 2048u
static int16_t dl_l[DL_LEN] PLAT_POOL, dl_r[DL_LEN] PLAT_POOL;
static float ch_l[CH_LEN] PLAT_POOL, ch_r[CH_LEN] PLAT_POOL;
static uint32_t dl_w, ch_w;
static float dl_time, dl_hl1, dl_hl2, dl_hr1, dl_hr2, dl_mix;
static float ch_p1, ch_p2, ch_wet, ch_d1, ch_d2, ch_lpl, ch_lpr;
static float drive_sm, master_sm = -1.0f, fb_sm;

AI float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
AI float dl_read(const int16_t *b, float d)
{
    uint32_t di, i0, i1;
    float fr;
    d = clampf(d, 1.0f, (float)(DL_LEN - 3u));
    di = (uint32_t)d;
    fr = d - (float)di;
    i0 = dl_w + DL_LEN - di - 1u;
    if (i0 >= DL_LEN) i0 -= DL_LEN;
    i1 = i0 == 0 ? DL_LEN - 1u : i0 - 1u;
    return lerpf((float)b[i0], (float)b[i1], fr) * (1.0f / 16384.0f);
}
AI int16_t to16(float x) { return (int16_t)clampf(x * 16384.0f, -32767.0f, 32767.0f); }
AI float ch_read(const float *b, float d)
{
    uint32_t di = (uint32_t)d, i0 = (ch_w - di - 1u) & (CH_LEN - 1u), i1 = (i0 - 1u) & (CH_LEN - 1u);
    return lerpf(b[i0], b[i1], d - (float)di);
}
AI float tri(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }
AI float limit(float x)                          /* linear to -3 dBFS, then a soft knee to 0 dBFS */
{
    float a = absf(x), y;
    if (a <= 0.7f)
        return x;
    y = 0.7f + 0.3f * sat((a - 0.7f) / 0.3f);
    return x < 0.0f ? -y : y;
}

typedef struct {
    float drv_g, drv_c, mix_t, fb_t, master_t, time_t, a1, a2, wet_t, tone, hpc, lpc;
    int pp, drive_on;
} fx_t;

/* the effects' samples, in RAM as the voices' */
PLAT_RAM_CODE __attribute__((noinline)) void seb_fx(float *L, float *R, uint32_t n, const fx_t *f)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        float l = L[i], r = R[i];
        if (f->drive_on) {
            l = sat(l * f->drv_g) * f->drv_c;
            r = sat(r * f->drv_g) * f->drv_c;
        }
        /* chorus: two modulated lines in opposition, LFO I and II */
        ch_wet = glide_to(ch_wet, f->wet_t, 0.001f);
        ch_d1 = glide_to(ch_d1, f->a1, 0.0005f);
        ch_d2 = glide_to(ch_d2, f->a2, 0.0005f);
        ch_l[ch_w] = l;
        ch_r[ch_w] = r;
        if (ch_wet > 0.001f) {
            float mod, wl, wr;
            ch_p1 += 0.513f / SEB_SR; if (ch_p1 >= 1.0f) ch_p1 -= 1.0f;
            ch_p2 += 0.863f / SEB_SR; if (ch_p2 >= 1.0f) ch_p2 -= 1.0f;
            mod = tri(ch_p1) * ch_d1 + tri(ch_p2) * ch_d2;
            wl = ch_read(ch_l, (4.6f + mod) * 0.001f * SEB_SR);
            wr = ch_read(ch_r, (4.6f - mod) * 0.001f * SEB_SR);
            ch_lpl += (wl - ch_lpl) * f->lpc;
            ch_lpr += (wr - ch_lpr) * f->lpc;
            l = l * (1.0f - 0.35f * ch_wet) + ch_lpl * 0.7f * ch_wet;
            r = r * (1.0f - 0.35f * ch_wet) + ch_lpr * 0.7f * ch_wet;
        }
        ch_w = (ch_w + 1u) & (CH_LEN - 1u);
        /* delay: stereo or ping-pong, its repeats filtered and saturated */
        dl_mix = glide_to(dl_mix, f->mix_t, 0.001f);
        fb_sm = glide_to(fb_sm, f->fb_t, 0.001f);
        dl_time = glide_to(dl_time, f->time_t, 0.0003f);
        {
            float rl = dl_read(dl_l, dl_time), rr = dl_read(dl_r, dl_time), fl, fr;
            dl_hl1 += (rl - dl_hl1) * f->hpc;           /* high-pass: what's left after a 120 Hz low-pass */
            dl_hr1 += (rr - dl_hr1) * f->hpc;
            dl_hl2 += ((rl - dl_hl1) - dl_hl2) * f->tone;
            dl_hr2 += ((rr - dl_hr1) - dl_hr2) * f->tone;
            fl = sat(dl_hl2 * fb_sm);
            fr = sat(dl_hr2 * fb_sm);
            if (f->pp) {
                dl_l[dl_w] = to16(l * 0.5f + r * 0.5f + fr);
                dl_r[dl_w] = to16(fl);
            } else {
                dl_l[dl_w] = to16(l + fl);
                dl_r[dl_w] = to16(r + fr);
            }
            if (++dl_w >= DL_LEN)
                dl_w = 0;
            l += rl * dl_mix;
            r += rr * dl_mix;
        }
        master_sm = glide_to(master_sm, f->master_t, 0.002f);
        L[i] = limit(l * master_sm);
        R[i] = limit(r * master_sm);
    }
    /* no denormals in the feedback's filters */
    dl_hl1 = flush(dl_hl1); dl_hr1 = flush(dl_hr1); dl_hl2 = flush(dl_hl2); dl_hr2 = flush(dl_hr2);
    ch_lpl = flush(ch_lpl); ch_lpr = flush(ch_lpr);
}

static void effects(float *L, float *R, uint32_t n)
{
    fx_t f;
    int chorus = (int)par[P_CHORUS];
    f.pp = par[P_DPP] > 0.5f;
    f.mix_t = par[P_DMIX];
    f.fb_t = par[P_DFB];
    f.master_t = fm_exp2f(par[P_MASTER] * (1.0f / 6.0206f)) * 0.5f;   /* margin for 6-12 voices: the limiter catches the rest */
    f.time_t = par[P_DTIME] * 0.001f * SEB_SR;
    f.a1 = chorus == 1 ? 1.7f : chorus == 3 ? 1.5f : 0.0f;
    f.a2 = chorus == 2 ? 3.2f : chorus == 3 ? 2.2f : 0.0f;
    f.wet_t = chorus ? 1.0f : 0.0f;
    f.tone = 1.0f - fm_expf(-FM_TWO_PI * par[P_DTONE] / SEB_SR);   /* the repeats' low-pass */
    f.hpc = 1.0f - fm_expf(-FM_TWO_PI * 120.0f / SEB_SR);          /* and their high-pass */
    f.lpc = 1.0f - fm_expf(-FM_TWO_PI * 7000.0f / SEB_SR);         /* the chorus's BBD softness */
    drive_sm = glide_to(drive_sm, par[P_DRIVE], 0.3f);             /* per block: ~20 ms */
    f.drive_on = drive_sm > 0.0005f;
    f.drv_g = 1.0f + drive_sm * drive_sm * 12.0f;
    f.drv_c = 1.0f / fm_sqrtf(f.drv_g);
    if (master_sm < 0.0f) {
        master_sm = f.master_t;
        dl_time = f.time_t;
    }
    PLAT_FAR(seb_fx)(L, R, n, &f);
}

/* ------------------------------------------------------------------------------------------------- render */
static float buf2_l[SEB_MAX_BLOCK], buf2_r[SEB_MAX_BLOCK];   /* the second core's half */
static uint8_t job_list[SEB_NUM_VOICES];
static uint32_t job_n;

static void job_second_half(uint32_t arg)
{
    uint32_t i;
    (void)arg;
    for (i = 0; i < B.n; i++)
        buf2_l[i] = buf2_r[i] = 0.0f;
    for (i = 0; i < job_n; i++)
        render_voice(&voices[job_list[i]], buf2_l, buf2_r);
}

void seb_render(float *L, float *R, uint32_t n, seb_cpu2_run_fn run, seb_cpu2_wait_fn wait)
{
    uint32_t i, nact = 0, half, given = 0;
    uint8_t act[SEB_NUM_VOICES];
    if (n > SEB_MAX_BLOCK)
        n = SEB_MAX_BLOCK;
    for (i = 0; i < n; i++)
        L[i] = R[i] = 0.0f;
    prepare_block(n);
    for (i = 0; i < SEB_NUM_VOICES; i++)
        if (voices[i].st2 != ST_IDLE)
            act[nact++] = (uint8_t)i;
    /* the second core takes the first half of the voices, this one the rest */
    half = (nact + 1u) / 2u;                    /* the larger half to the second core: this one also has the effects */
    if (run && wait && half) {
        for (i = 0; i < half; i++)
            job_list[i] = act[i];
        job_n = half;
        given = (uint32_t)run(job_second_half, 0);
    }
    for (i = given ? half : 0u; i < nact; i++)
        render_voice(&voices[act[i]], L, R);
    if (given) {
        if (wait() != 0)                         /* it gave up: do its half here */
            for (i = 0; i < half; i++)
                render_voice(&voices[act[i]], L, R);
        else
            for (i = 0; i < n; i++) {
                L[i] += buf2_l[i];
                R[i] += buf2_r[i];
            }
    }
    effects(L, R, n);
}

void seb_init(void)
{
    int i;
    seb_set_all_defaults();
    build_tables();
    for (i = 0; i < SEB_NUM_VOICES; i++) {
        voices[i].note = -1;
        voices[i].e[0].rng = 0x1234u + (uint32_t)i * 101u;
        voices[i].e[1].rng = 0x8765u + (uint32_t)i * 211u;
        voices[i].e[0].drift_off = rnd_bi(&voices[i].e[0].rng) * 3.0f;   /* +-3 cents: each "component" its own */
        voices[i].e[1].drift_off = rnd_bi(&voices[i].e[1].rng) * 3.0f;
    }
}
