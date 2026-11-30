/* Sebastian FM-1 — the engine alone, on a computer: every factory preset rendered to WAV, checked for NaN and level,
 * a wavetable change checked for clicks, and the render's cost measured. No FM-1 or toolchain needed:
 *   sh tools/engine_test.sh            (cc -DPLAT_HOST, fm1-base's include/ for fastmath.h and plat.h) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "seb_engine.h"
#include "seb_presets.h"

#define SR 44100
#define BLOCK 256

static int fake_run(void (*fn)(uint32_t), uint32_t arg) { fn(arg); return 1; }   /* the second core, in turn */
static int fake_wait(void) { return 0; }

static void wav(const char *path, const float *L, const float *R, int n)
{
    FILE *f = fopen(path, "wb");
    uint32_t data = (uint32_t)n * 4u, v;
    uint16_t h;
    int i;
    if (!f)
        return;
    fwrite("RIFF", 1, 4, f); v = 36 + data; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    v = 16; fwrite(&v, 4, 1, f); h = 1; fwrite(&h, 2, 1, f); h = 2; fwrite(&h, 2, 1, f);
    v = SR; fwrite(&v, 4, 1, f); v = SR * 4; fwrite(&v, 4, 1, f); h = 4; fwrite(&h, 2, 1, f); h = 16; fwrite(&h, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    for (i = 0; i < n; i++) {
        int16_t a = (int16_t)lrintf(fmaxf(-1.f, fminf(1.f, L[i])) * 32767.f);
        int16_t b = (int16_t)lrintf(fmaxf(-1.f, fminf(1.f, R[i])) * 32767.f);
        fwrite(&a, 2, 1, f);
        fwrite(&b, 2, 1, f);
    }
    fclose(f);
}

static double now_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + t.tv_nsec * 1e-9;
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : ".";
    static float L[SR * 5], R[SR * 5];
    const int chord[4] = {48, 55, 62, 67};
    int p, i, ok = 1;
    double t0 = now_s();
    seb_init();
    printf("seb_init (wavetables) : %.1f ms on this computer\n", (now_s() - t0) * 1e3);

    for (p = 0; p < SEB_FACTORY_COUNT; p++) {
        int n = SR * 4, pos;
        float peak = 0, corr_n = 0, el = 0, er = 0;
        double t, rms = 0;
        char path[512], name[64];
        seb_all_notes_off(1);
        seb_factory_load(p, 0);
        t = now_s();
        for (pos = 0; pos < n; pos += BLOCK) {
            if (pos == 0)
                for (i = 0; i < 4; i++) seb_note_on(chord[i], 0.8f);
            if (pos == SR * 2)
                for (i = 0; i < 4; i++) seb_note_off(chord[i]);
            seb_render(L + pos, R + pos, BLOCK, fake_run, fake_wait);
        }
        t = now_s() - t;
        for (i = 0; i < n; i++) {
            if (!isfinite(L[i]) || !isfinite(R[i]))
                ok = 0;
            peak = fmaxf(peak, fmaxf(fabsf(L[i]), fabsf(R[i])));
            rms += (double)L[i] * L[i];
        }
        for (i = SR; i < 2 * SR; i++) {         /* left/right correlation while held: the binaural width */
            corr_n += L[i] * R[i]; el += L[i] * L[i]; er += R[i] * R[i];
        }
        printf("%-14s peak %.2f  rms %.3f  L/R corr %+.2f  host %.1f%% of real time %s\n", seb_factory_name(p), peak,
               sqrt(rms / n), corr_n / sqrtf(el * er + 1e-12f), t / 4.0 * 100.0, peak > 1.0f ? "CLIP" : "");
        if (peak > 1.0f || peak < 0.01f)
            ok = 0;
        snprintf(name, sizeof name, "%s", seb_factory_name(p));
        for (i = 0; name[i]; i++)
            if (name[i] == ' ') name[i] = '_';
        snprintf(path, sizeof path, "%s/%02d_%s.wav", out, p, name);
        wav(path, L, R, n);
    }

    /* the worst case: 12 mono voices, Super on, chorus and delay */
    {
        int pos, n = SR * 2;
        double t;
        seb_all_notes_off(1);
        seb_factory_load(19, 0);                /* INIT */
        seb_set(P_BIN, 0); seb_set(P_DDS1_SUPER, 1); seb_set(P_DDS2_LVL, 0.5f); seb_set(P_DDS1_MORPH, 0.5f);
        seb_set(P_CHORUS, 3); seb_set(P_DMIX, 0.3f);
        for (i = 0; i < 12; i++) seb_note_on(40 + i * 3, 0.9f);
        t = now_s();
        for (pos = 0; pos < n; pos += BLOCK) seb_render(L + pos, R + pos, BLOCK, 0, 0);
        t = now_s() - t;
        printf("12 voices Super+morph+FX: %d active, host %.2f%% of real time = %.0f ns per voice-sample\n",
               seb_active_voices(), t / 2.0 * 100.0, t * 1e9 / (n * 12.0));
    }

    /* clicks: the wave changes every 250 ms under a held chord */
    {
        int pos, n = SR * 3, w = 2;
        float hold = 0, sw = 0;
        seb_all_notes_off(1);
        seb_factory_load(10, 0);                /* BINAURAL PAD */
        seb_note_on(57, 0.8f); seb_note_on(64, 0.8f);
        for (pos = 0; pos < n; pos += BLOCK) {
            if (pos >= SR / 2 && (pos / BLOCK) % 43 == 0) { w = (w + 5) % 16; seb_set(P_DDS1_WAVE, (float)w); }
            seb_render(L + pos, R + pos, BLOCK, 0, 0);
        }
        for (i = SR / 4 + 1; i < SR / 2; i++) hold = fmaxf(hold, fabsf(L[i] - L[i - 1]));
        for (i = SR / 2 + 1; i < n; i++) sw = fmaxf(sw, fabsf(L[i] - L[i - 1]));
        printf("wave changes: largest sample step %.4f held, %.4f while switching (x%.1f)\n", hold, sw, sw / hold);
        if (sw > hold * 3.0f) ok = 0;
    }
    /* chords on 6 binaural voices: each new chord takes voices that still sound (their release): no click */
    {
        int pos, n = SR * 4, c;
        float base = 0, worst = 0;
        static const int CH[3][5] = {{48, 55, 62, 64, 67}, {53, 60, 67, 69, 72}, {45, 52, 59, 60, 64}};
        seb_all_notes_off(1);
        seb_factory_load(0, 0);                 /* RBATTY: Super, long release, 6 binaural voices */
        seb_set(P_E2A, 0.001f);                 /* a fast attack: the steal's edge is all that could click */
        seb_set(P_CHORUS, 0); seb_set(P_DMIX, 0); seb_set(P_DRIFT, 0);
        seb_set(P_DDS1_WAVE, 0); seb_set(P_DDS1_SUPER, 0); seb_set(P_DDS2_LVL, 0);   /* sines: a click stands out */
        seb_set(P_CUTOFF, 18000); seb_set(P_RES, 0); seb_set(P_ENVAMT, 0); seb_set(P_L1PITCH, 0);
        for (pos = 0, c = -1; pos < n; pos += BLOCK) {
            if ((pos == 0 || pos / SR != (pos - BLOCK) / SR) && pos / SR < 3) {
                if (c >= 0) for (i = 0; i < 5; i++) seb_note_off(CH[c][i]);
                c++;
                for (i = 0; i < 5; i++) seb_note_on(CH[c][i], 0.8f);
            }
            seb_render(L + pos, R + pos, BLOCK, 0, 0);
        }
        /* the second difference: a sum of sines keeps it small, a jump does not */
        for (i = SR / 2 + 2; i < SR - 64; i++) base = fmaxf(base, fabsf(L[i] - 2 * L[i - 1] + L[i - 2]));
        for (i = SR - 256; i < SR + 4000; i++) worst = fmaxf(worst, fabsf(L[i] - 2 * L[i - 1] + L[i - 2]));
        for (i = 2 * SR - 256; i < 2 * SR + 4000; i++) worst = fmaxf(worst, fabsf(L[i] - 2 * L[i - 1] + L[i - 2]));
        {
            float att = 0;                      /* the same chord's attack on free voices: what a note's start is */
            for (i = 2; i < 4000; i++) att = fmaxf(att, fabsf(L[i] - 2 * L[i - 1] + L[i - 2]));
            printf("chord changes with stolen voices: largest step %.4f; a chord's attack on free voices %.4f (x%.2f)\n",
                   worst, att, worst / att);
            if (worst > att * 1.5f) ok = 0;
        }
        wav("build/engine_test/steal.wav", L, R, n);
    }
    /* mono (PRIS): a note played again in the release of the last: retriggered, no click */
    {
        int pos, n = SR * 3, k = 0;
        float worst = 0, att = 0;
        seb_all_notes_off(1);
        seb_factory_load(3, 0);                 /* PRIS: mono, glide */
        seb_set(P_DDS1_WAVE, 0); seb_set(P_DDS2_LVL, 0); seb_set(P_CUTOFF, 18000); seb_set(P_RES, 0);
        seb_set(P_ENVAMT, 0); seb_set(P_CHORUS, 0); seb_set(P_DMIX, 0); seb_set(P_E2A, 0.001f);
        seb_set(P_L1PITCH, 0); seb_set(P_L2PITCH, 0); seb_set(P_DRIFT, 0); seb_set(P_GLIDE, 0);
        for (pos = 0; pos < n; pos += BLOCK) {
            int sec = pos / SR, prev = pos ? (pos - BLOCK) / SR : -1;
            if (sec != prev) {
                if (k) seb_note_off(55 + 2 * (k - 1));
                if (sec < 2) seb_note_on(55 + 2 * k++, 0.8f);
            }
            if (pos / (SR / 2) != (pos ? (pos - BLOCK) / (SR / 2) : -1) && (pos / (SR / 2)) % 2 == 1)
                seb_note_off(55 + 2 * (k - 1));   /* released half a second before the next */
            seb_render(L + pos, R + pos, BLOCK, 0, 0);
        }
        for (i = 2; i < 4000; i++) att = fmaxf(att, fabsf(L[i] - 2 * L[i - 1] + L[i - 2]));
        for (i = SR - 256; i < SR + 4000; i++) worst = fmaxf(worst, fabsf(L[i] - 2 * L[i - 1] + L[i - 2]));
        printf("mono note in the last one's release: largest step %.4f; the first attack %.4f (x%.2f)\n", worst, att,
               worst / att);
        if (worst > att * 1.5f) ok = 0;
    }
    printf(ok ? "\nALL OK\n" : "\nFAILED\n");
    return ok ? 0 : 1;
}
