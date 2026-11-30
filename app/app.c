/* Sebastian FM-1 — Bradbury Apartments Instruments.
 * The app: the panel and the screen around the engine (dsp/seb_engine.c). Part of fm1-base's unity build, after the
 * platform (gfx.c, announce.c and lib/touch in scope).
 *
 * The panel:
 *   page buttons   HOME perform, SEL oscillators, EDIT filter, ENV envelopes, LFO, GLO voice, FX effects
 *                  (the page's button again: its next row)
 *   K1..K4         the four parameters of the row shown;  SELECT  the row
 *   ALGORITHM      DDS 1's wave, on any page;             PRESET  the sound (F01..F10 factory, U01..U16 yours)
 *   SAVE           save: PRESET picks the user slot, SAVE again writes it, any page button cancels
 *   PLAY           HOLD (the notes stay until PLAY again)
 *   OCT- / OCT+    the keys' octave;  REC held 1 s  Bluetooth MIDI on / off;  MASTER  volume
 * MIDI in (USB, TRS, Bluetooth, any channel): notes, pitch bend, mod wheel, sustain, all notes off. The keys also go
 * out over USB and Bluetooth. */
#include "fastmath.h"
#include "seb_engine.h"
#include "seb_presets.h"
#include "logo.h"

/* ------------------------------------------------------------------------------------------------- colours */
#define K_PANEL RGB(233, 234, 236)
#define K_HAIR RGB(180, 184, 189)
#define K_TRACK RGB(198, 201, 205)
#define K_TEXT RGB(43, 45, 48)
#define K_DARK RGB(31, 33, 36)
#define K_DIM RGB(110, 114, 120)
#define K_FACE RGB(250, 250, 251)
#define K_RED RGB(216, 50, 43)
#define K_VFD_BG RGB(11, 12, 13)
#define K_VFD RGB(56, 232, 176)
#define K_VFD_DIM RGB(30, 128, 98)

/* ------------------------------------------------------------------------------------------------ settings */
#define SET_MAGIC 0x53454231u                   /* "SEB1" */
typedef struct {
    uint32_t magic;
    int8_t octave;                              /* -2 .. +2 */
    uint8_t ble_off;
    uint8_t program;                            /* 0..9 factory, 10..25 user */
    uint8_t rsv;
    seb_preset_t sound;                         /* the sound as it was saved */
} settings_t;
static settings_t set;

typedef struct {
    seb_preset_t slot[SEB_USER_COUNT];
} user_bank_t;                                  /* 2112 bytes: one store object */
static user_bank_t bank;

#define NPROG (SEB_FACTORY_COUNT + SEB_USER_COUNT)

/* ----------------------------------------------------------------------------- notes: panel -> the render */
/* the keys are read in the main loop and the engine plays in the audio interrupt: a one-way ring between them */
enum { SEV_ON = 1, SEV_OFF, SEV_ALL_OFF, SEV_HOLD };
static volatile uint32_t ev_ring[64];
static volatile uint32_t ev_w, ev_r;
static void ev_push(uint32_t type, uint32_t a, uint32_t b)
{
    uint32_t w = ev_w;
    if (w - ev_r >= 64u)
        return;                                 /* full: dropped (64 events in one block) */
    ev_ring[w & 63u] = type | a << 8 | b << 16;
    ev_w = w + 1u;
}

static volatile uint32_t midi_count;
static volatile int32_t voices_now;
static uint8_t hold_on;

static void midi_in(void)                       /* audio interrupt */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24 & 0x7Fu, kind = st & 0xF0u;
        if (st >= 0xF0u)
            continue;                           /* clock, sensing, SysEx */
        midi_count++;
        if (kind == 0x90u && d2)
            seb_note_on((int)d1, (float)d2 / 127.0f);
        else if (kind == 0x80u || kind == 0x90u)
            seb_note_off((int)d1);
        else if (kind == 0xE0u)
            seb_pitch_bend(((float)(d1 | d2 << 7) - 8192.0f) / 8192.0f);
        else if (kind == 0xB0u && d1 == 1u)
            seb_mod_wheel((float)d2 / 127.0f);
        else if (kind == 0xB0u && d1 == 64u)
            seb_sustain(d2 >= 64u || hold_on);
        else if (kind == 0xB0u && (d1 == 120u || d1 == 123u))
            seb_all_notes_off(d1 == 120u);
    }
}

static float seb_out_l[APP_BLOCK], seb_out_r[APP_BLOCK];
static float gain_now;

static int cpu2_run(void (*fn)(uint32_t), uint32_t arg) { return plat_cpu2_run(fn, arg); }
static int cpu2_wait(void) { return plat_cpu2_wait(); }

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    float gain = (float)master_q12 / 4096.0f * 8388000.0f, dg;
    while (ev_r != ev_w) {                      /* the panel's notes */
        uint32_t e = ev_ring[ev_r & 63u], a = e >> 8 & 0xFFu, b = e >> 16 & 0xFFu;
        switch (e & 0xFFu) {
        case SEV_ON: seb_note_on((int)a, (float)b / 127.0f); break;
        case SEV_OFF: seb_note_off((int)a); break;
        case SEV_ALL_OFF: seb_all_notes_off((int)a); break;
        case SEV_HOLD: seb_sustain((int)a); break;
        }
        ev_r++;
    }
    midi_in();
    if (n > APP_BLOCK)
        n = APP_BLOCK;
    seb_render(seb_out_l, seb_out_r, n, plat_cpu2_on() ? cpu2_run : 0, plat_cpu2_on() ? cpu2_wait : 0);
    dg = (gain - gain_now) / (float)n;          /* MASTER: a ramp across the block, no step */
    for (i = 0; i < n; i++) {
        gain_now += dg;
        lr[2 * i] = (int32_t)(seb_out_l[i] * gain_now);
        lr[2 * i + 1] = (int32_t)(seb_out_r[i] * gain_now);
    }
    voices_now = seb_active_voices();
}

void app_panic(void) { ev_push(SEV_ALL_OFF, 1, 0); seb_all_notes_off(1); }

/* --------------------------------------------------------------------------------------------- the pages */
typedef struct {
    const char *title;
    int8_t p[4];                                /* the parameters on K1..K4; -1: none */
} row_t;
typedef struct {
    const char *tab, *name;
    uint8_t button, nrows;
    row_t rows[5];
} page_t;

static const page_t PAGES[] = {
    {"PERF", "PERFORM", B_HOME, 3,
     {{"PERFORM", {P_CUTOFF, P_RES, P_ENVAMT, P_DDS1_SDET}},
      {"SPACE", {P_BINDET, P_DRIFT, P_CHORUS, P_DMIX}},
      {"SHAPE", {P_E2A, P_E2R, P_L1RATE, P_L1FILT}}}},
    {"OSC", "OSCILLATORS", B_SEL, 5,
     {{"DDS 1", {P_DDS1_WAVE, P_DDS1_MORPH, P_DDS1_OCT, P_DDS1_LVL}},
      {"SUPER / RING", {P_DDS1_SUPER, P_DDS1_SDET, P_DDS1_SMIX, P_RING}},
      {"DDS 2", {P_DDS2_SHAPE, P_DDS2_OCT, P_DDS2_COARSE, P_DDS2_FINE}},
      {"DDS 2 MOD", {P_DDS2_PW, P_DDS2_SYNC, P_DDS2_LVL, P_XMOD}},
      {"PITCH ENV", {P_E1PITCH, -1, -1, -1}}}},
    {"FILT", "FILTER", B_EDIT, 2,
     {{"HPF / LADDER", {P_HPF, P_CUTOFF, P_RES, P_ENVAMT}},
      {"TRACKING", {P_KEYTRK, P_SAT, P_VCFVEL, -1}}}},
    {"ENV", "ENVELOPES", B_ENV, 3,
     {{"ENV 1 - VCF", {P_E1A, P_E1D, P_E1S, P_E1R}},
      {"ENV 2 - VCA", {P_E2A, P_E2D, P_E2S, P_E2R}},
      {"VELOCITY", {P_VCFVEL, P_VCAVEL, -1, -1}}}},
    {"LFO", "LFO", B_LFO, 4,
     {{"LFO 1", {P_L1RATE, P_L1SHAPE, P_L1PITCH, P_L1FILT}},
      {"LFO 1 MORE", {P_L1DELAY, P_L1FADE, P_L1PW, P_L1SYNC}},
      {"LFO 2", {P_L2RATE, P_L2SHAPE, P_L2PITCH, P_L2MORPH}},
      {"LFO 2 MORE", {P_L2PW, -1, -1, -1}}}},
    {"VOICE", "VOICE", B_GLO, 3,
     {{"BINAURAL", {P_BIN, P_BINDET, P_BINFILT, P_BINLFO}},
      {"VOICING", {P_MODE, P_UNIDET, P_GLIDE, P_DRIFT}},
      {"CONTROL", {P_BEND, -1, -1, -1}}}},
    {"FX", "EFFECTS", B_FX, 2,
     {{"DRIVE / CHORUS", {P_DRIVE, P_CHORUS, P_DMIX, P_MASTER}},
      {"DELAY", {P_DTIME, P_DFB, P_DTONE, P_DPP}}}},
};
#define NPAGES ((int)(sizeof PAGES / sizeof PAGES[0]))

/* -------------------------------------------------------------------------------------------------- the UI */
static struct {
    int page, row[NPAGES];
    int program;                                /* 0..NPROG-1 */
    int edited;                                 /* the sound differs from its preset */
    int saving, save_slot;                      /* SAVE pressed: choosing the user slot */
    char msg[2][24];
    uint32_t msg_until;
    uint32_t keys, btn, rec_t;
    uint8_t vel[NKEYS], prs[NKEYS];
    int32_t key_note[NKEYS];                    /* the note each held key started (the octave may change meanwhile) */
    uint8_t redraw;
    uint32_t last_draw;
    int cpu_hot, cpu_cool, limit;
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static void int_text(int32_t v, char *b)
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
}
static void prog_code(int prog, char *b)        /* "F02", "U11" */
{
    int i = prog < SEB_FACTORY_COUNT ? prog + 1 : prog - SEB_FACTORY_COUNT + 1;
    b[0] = prog < SEB_FACTORY_COUNT ? 'F' : 'U';
    b[1] = (char)('0' + i / 10);
    b[2] = (char)('0' + i % 10);
    b[3] = 0;
}
static int user_valid(int slot) { return bank.slot[slot].magic == SEB_PRESET_MAGIC; }
static void prog_name(int prog, char *b)
{
    b[0] = 0;
    if (prog < SEB_FACTORY_COUNT) {
        text_cat(b, seb_factory_name(prog));
    } else {
        char t[4];
        text_cat(b, user_valid(prog - SEB_FACTORY_COUNT) ? "USER " : "EMPTY ");
        prog_code(prog, t);
        text_cat(b, t);
    }
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        text_cat(t, " ");
        text_cat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}

int seb_ble_off(void) { return set.ble_off; }

/* ---------------------------------------------------------------------------------------- presets, store */
static void load_program(int prog)
{
    char t[24];
    prog = (prog % NPROG + NPROG) % NPROG;
    ui.program = prog;
    if (prog < SEB_FACTORY_COUNT)
        seb_factory_load(prog);
    else if (seb_preset_unpack(&bank.slot[prog - SEB_FACTORY_COUNT]) != 0)
        seb_factory_load(0);                    /* an empty slot plays INIT */
    ui.edited = 0;
    prog_name(prog, t);
    ui.redraw = 1;
    if (ann_on())
        ann_say(t, 0, ANN_NOW);
}

static void settings_defaults(void)
{
    set.magic = SET_MAGIC;
    set.octave = 0;
    set.ble_off = 0;
    set.program = 1;                            /* BINAURAL PAD */
    set.sound.magic = 0;
}

static void store_load(void)
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC ||
        set.octave < -2 || set.octave > 2 || set.ble_off > 1u || set.program >= NPROG)
        settings_defaults();
    if (plat_store_load(OBJ_USER, &bank, sizeof bank) != (int)sizeof bank) {
        uint32_t i;
        for (i = 0; i < SEB_USER_COUNT; i++)
            bank.slot[i].magic = 0;
    }
}

static void save_to_slot(int slot)
{
    seb_preset_pack(&bank.slot[slot]);
    if (plat_store_save(OBJ_USER, &bank, sizeof bank) != 0) {
        app_say("SAVE", "FAILED");
        return;
    }
    ui.program = SEB_FACTORY_COUNT + slot;
    ui.edited = 0;
    set.program = (uint8_t)ui.program;          /* and start with it next time */
    seb_preset_pack(&set.sound);
    plat_store_save(OBJ_SETTINGS, &set, sizeof set);
    {
        char t[4];
        prog_code(ui.program, t);
        app_say("SAVED", t);
    }
}

void app_init(void)
{
    seb_init();
    store_load();
    if (set.sound.magic == SEB_PRESET_MAGIC && seb_preset_unpack(&set.sound) == 0) {
        ui.program = set.program;
        ui.edited = 0;
    } else {
        load_program(set.program);
    }
    ui.limit = SEB_NUM_VOICES;
    plat_cpu2_set(1);                           /* the second core renders half the voices */
}

/* ------------------------------------------------------------------------------------------- parameters */
static void param_turn(int p, int32_t e)
{
    const seb_param_t *d = &SEB_PARAMS[p];
    float v = seb_get(p), nv;
    int32_t a = e < 0 ? -e : e;
    float accel = a >= 3 ? 4.0f : a == 2 ? 2.0f : 1.0f;
    if (d->type == PT_BOOL)
        nv = e > 0 ? 1.0f : 0.0f;
    else if (d->type == PT_CHOICE)
        nv = v + (float)e;
    else if (d->unit == U_OCT || d->unit == U_ST)
        nv = v + (float)e;
    else if (d->unit == U_CT)
        nv = v + (float)e * accel;
    else
        nv = seb_param_from_norm(p, seb_param_to_norm(p, v) + (float)e * accel * 0.01f);
    nv = seb_param_clamp(p, nv);
    if (nv != v) {
        seb_set(p, nv);
        ui.edited = 1;
        ui.redraw = 1;
    }
}

static void go_page(int pg)
{
    if (ui.saving) {
        ui.saving = 0;
        app_say("SAVE", "CANCELLED");
    }
    if (ui.page == pg)
        ui.row[pg] = (ui.row[pg] + 1) % PAGES[pg].nrows;   /* the page's button again: the next row */
    ui.page = pg;
    ui.redraw = 1;
}

/* ------------------------------------------------------------------------------------------------ input */
static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, maxp = 0;
    int32_t e;
    int pg;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            int32_t note = 53 + (int32_t)k + 12 * set.octave;
            uint32_t v = touch_vel(k);
            if (v < 1u)
                v = 1u;
            ui.vel[k] = (uint8_t)v;
            ui.key_note[k] = note;
            ev_push(SEV_ON, (uint32_t)note, v);
            plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)note << 16 | v << 24, TO_USB | TO_BLE);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            int32_t note = ui.key_note[k];
            ev_push(SEV_OFF, (uint32_t)note, 0);
            plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)note << 16, TO_USB | TO_BLE);
        } else if (keys & bit) {
            uint32_t p = touch_pressure(k);
            if (p > maxp)
                maxp = p;
        }
    }
    seb_mod_wheel((float)maxp / 127.0f * 0.5f);   /* pressing harder: vibrato (LFO 1) */

    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        for (pg = 0; pg < NPAGES; pg++)
            if (PAGES[pg].button == k)
                break;
        if (pg < NPAGES) {
            go_page(pg);
        } else if (k == B_OCTDN || k == B_OCTUP) {
            char t[4];
            int32_t o = clamp(set.octave + (k == B_OCTUP ? 1 : -1), -2, 2);
            set.octave = (int8_t)o;
            t[0] = o < 0 ? '-' : '+';
            t[1] = (char)('0' + (o < 0 ? -o : o));
            t[2] = 0;
            app_say("OCTAVE", t);
        } else if (k == B_SAVE) {
            if (!ui.saving) {
                ui.saving = 1;
                ui.save_slot = ui.program >= SEB_FACTORY_COUNT ? ui.program - SEB_FACTORY_COUNT : 0;
                ui.redraw = 1;
            } else {
                ui.saving = 0;
                save_to_slot(ui.save_slot);
            }
        } else if (k == B_PLAY) {
            hold_on = (uint8_t)!hold_on;
            ev_push(SEV_HOLD, hold_on, 0);
            app_say("HOLD", hold_on ? "ON" : "OFF");
        } else if (k == B_REC && FM1B_BLE) {
            ui.rec_t = plat_ms();
        } else if (k == B_ARP || k == B_SEQ) {
            app_say(k == B_ARP ? "ARP" : "SEQ", "NEXT VERSION");
        }
    }
    if (FM1B_BLE && ui.rec_t) {                 /* REC held a second: Bluetooth MIDI on / off */
        if (btn >> B_REC & 1u) {
            if (plat_ms() - ui.rec_t >= 1000u) {
                ui.rec_t = 0;
                set.ble_off = (uint8_t)!set.ble_off;
                plat_ble_enable(!set.ble_off);
                app_say("BLUETOOTH", set.ble_off ? "OFF" : "ON");
            }
        } else {
            ui.rec_t = 0;
        }
    }

    for (k = EN_K1; k <= EN_K4; k++)
        if ((e = plat_enc((int)k)) != 0) {
            int p = PAGES[ui.page].rows[ui.row[ui.page]].p[k - EN_K1];
            if (p >= 0)
                param_turn(p, e);
        }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        int n = PAGES[ui.page].nrows;
        ui.row[ui.page] = ((ui.row[ui.page] + (int)e) % n + n) % n;
        ui.redraw = 1;
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        char t[12];
        param_turn(P_DDS1_WAVE, e > 0 ? 1 : -1);
        seb_param_text(P_DDS1_WAVE, seb_get(P_DDS1_WAVE), t);
        app_say("WAVE", t);
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (ui.saving) {
            ui.save_slot = ((ui.save_slot + (int)e) % SEB_USER_COUNT + SEB_USER_COUNT) % SEB_USER_COUNT;
            ui.redraw = 1;
        } else {
            ev_push(SEV_ALL_OFF, 0, 0);          /* release what plays: the new sound starts clean */
            load_program(ui.program + (int)e);
        }
    }
    if (keys != ui.keys || btn != ui.btn)
        ui.redraw |= (btn != ui.btn);
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);
    plat_leds((1u << PAGES[ui.page].button) | (ui.saving || ui.edited ? 1u << B_SAVE : 0u) |
                  (hold_on ? 1u << B_PLAY : 0u),
              keys);
}

void app_input_only(void) { input(); }

/* --------------------------------------------------------------------------------------------- drawing */
static int32_t band_y0;                         /* the band being drawn: screen rows band_y0 .. +80 */

static void fill_circle(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t dx = (int32_t)fm_sqrtf((float)(r * r - dy * dy) + 0.25f);
        cv_rect(cx - dx, cy + dy, 2 * dx + 1, 1, c);
    }
}

static void arc(int32_t cx, int32_t cy, float r, float a0, float a1, uint16_t c, int thick)
{
    float a, step = 0.7f / r;
    for (a = a0; a <= a1 + 1e-4f; a += step) {
        float s = fm_sinf(a), co = fm_cosf(a);
        int t;
        for (t = 0; t < thick; t++)
            cv_pset(cx + (int32_t)(s * (r - (float)t) + 0.5f), cy - (int32_t)(co * (r - (float)t) + 0.5f), c);
    }
}

static void thick_line(float x0, float y0, float x1, float y1, uint16_t c)
{
    cv_line((int32_t)x0, (int32_t)y0, (int32_t)x1, (int32_t)y1, c);
    cv_line((int32_t)(x0 + 1), (int32_t)y0, (int32_t)(x1 + 1), (int32_t)y1, c);
    cv_line((int32_t)x0, (int32_t)(y0 + 1), (int32_t)x1, (int32_t)(y1 + 1), c);
}

#define KNOB_A0 (-2.356194f)                    /* -135 degrees, from the top */
#define KNOB_A1 (2.356194f)

/* the plugin's knob: a hairline track, the value's arc in charcoal, a light disc, a dark index and a red dot */
static void knob(int32_t cx, int32_t cy, int p)
{
    const seb_param_t *d = &SEB_PARAMS[p];
    float n = seb_param_to_norm(p, seb_get(p)), ang = KNOB_A0 + n * (KNOB_A1 - KNOB_A0);
    float zero = d->min < 0.0f && d->max > 0.0f ? KNOB_A0 + seb_param_to_norm(p, 0.0f) * (KNOB_A1 - KNOB_A0) : KNOB_A0;
    float s = fm_sinf(ang), c = fm_cosf(ang);
    arc(cx, cy, 24.0f, KNOB_A0, KNOB_A1, K_TRACK, 1);
    if (ang > zero)
        arc(cx, cy, 24.0f, zero, ang, K_TEXT, 2);
    else if (ang < zero)
        arc(cx, cy, 24.0f, ang, zero, K_TEXT, 2);
    fill_circle(cx, cy, 17, K_HAIR);
    fill_circle(cx, cy, 16, K_FACE);
    thick_line((float)cx + s * 3.0f, (float)cy - c * 3.0f, (float)cx + s * 14.0f, (float)cy - c * 14.0f, K_DARK);
    fill_circle(cx + (int32_t)(s * 20.5f), cy - (int32_t)(c * 20.5f), 2, K_RED);
}

/* a switch drawn as the plugin's: a LED over a charcoal key */
static void toggle(int32_t cx, int32_t cy, int on, int red)
{
    fill_circle(cx, cy - 14, 3, on ? K_RED : RGB(110, 40, 36));
    cv_rect(cx - 16, cy - 4 + 2, 32, 20, red ? RGB(141, 28, 23) : RGB(27, 28, 30));
    cv_rect(cx - 16, cy - 4, 32, 20, red ? K_RED : RGB(52, 54, 58));
}

static void choice_box(int32_t cx, int32_t cy, const char *t)
{
    int32_t w = 54;
    cv_rect(cx - w / 2, cy - 11, w, 22, K_HAIR);
    cv_rect(cx - w / 2 + 1, cy - 10, w - 2, 20, K_FACE);
    cv_text(cx - text_w(&FONT_XS, t) / 2, cy - 7, &FONT_XS, t, K_TEXT);
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

static void logo(int32_t x, int32_t y, const uint8_t *bits, int32_t w, int32_t h, uint16_t fg, uint16_t bg)
{
    int32_t i, j, bpr = (w + 1) / 2;
    uint32_t fr = fg >> 11, fgg = (fg >> 5) & 63u, fb = fg & 31u, br = bg >> 11, bgg = (bg >> 5) & 63u, bb = bg & 31u;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            uint32_t a = bits[j * bpr + i / 2];
            a = (i & 1) ? (a & 15u) : (a >> 4);
            if (a)
                cv_pset(x + i, y + j,
                        (uint16_t)(((fr * a + br * (15u - a)) / 15u) << 11 | ((fgg * a + bgg * (15u - a)) / 15u) << 5 |
                                   ((fb * a + bb * (15u - a)) / 15u)));
        }
}

static void draw_screen(void)
{
    const page_t *pg = &PAGES[ui.page];
    int r = ui.row[ui.page], i, line;
    char t[32], code[4];
    uint32_t now = plat_ms();

    /* the header: a VFD, as on the plugin: program and name, or a message */
    cv_rect(0, 0, 240, 36, K_VFD_BG);
    if (ui.saving) {
        int slot = SEB_FACTORY_COUNT + ui.save_slot;
        prog_code(slot, code);
        t[0] = 0;
        text_cat(t, "SAVE TO ");
        text_cat(t, code);
        text_cat(t, "?");
        cv_text(8, 3, &FONT_B, t, K_VFD);
        cv_text(8, 21, &FONT_XS, user_valid(ui.save_slot) ? "REPLACES A SOUND - SAVE: YES" : "EMPTY SLOT - SAVE: YES",
                K_VFD_DIM);
    } else if (now < ui.msg_until) {
        int32_t x = cv_text(8, 3, &FONT_B, ui.msg[0], K_VFD_DIM);
        cv_text(x + 8, 3, &FONT_B, ui.msg[1], K_VFD);
        logo(131, 24, LOGO_SMALL, LOGO_SMALL_W, LOGO_SMALL_H, K_VFD_DIM, K_VFD_BG);
    } else {
        int32_t x;
        prog_code(ui.program, code);
        x = cv_text(8, 3, &FONT_B, code, K_VFD_DIM);
        prog_name(ui.program, t);
        if (ui.edited)
            text_cat(t, "*");
        cv_text(x + 8, 3, &FONT_B, t, K_VFD);
        logo(131, 24, LOGO_SMALL, LOGO_SMALL_W, LOGO_SMALL_H, K_VFD_DIM, K_VFD_BG);
    }
    {
        int32_t v = voices_now;
        t[0] = 0;
        int_text(v, t);
        text_cat(t, v == 1 ? " VOICE" : " VOICES");
        cv_text(8, 21, &FONT_XS, ui.saving ? "" : t, K_VFD_DIM);
    }

    /* the tabs */
    for (i = 0; i < NPAGES; i++) {
        int32_t cx = 17 + i * 34;
        int on = i == ui.page;
        text_c(cx, 40, &FONT_XS, PAGES[i].tab, on ? K_DARK : K_DIM);
        if (on)
            cv_rect(cx - 14, 55, 28, 2, K_RED);
    }
    cv_rect(0, 58, 240, 1, K_HAIR);

    /* the row: its title, then four controls */
    cv_text(8, 62, &FONT_XS, pg->rows[r].title, K_DARK);
    {
        char nn[12], q[6];
        nn[0] = 0;
        int_text(r + 1, nn);
        text_cat(nn, "/");
        int_text(pg->nrows, q);
        text_cat(nn, q);
        cv_text(232 - text_w(&FONT_XS, nn), 62, &FONT_XS, nn, K_DIM);
    }
    for (i = 0; i < 4; i++) {
        int p = pg->rows[r].p[i];
        int32_t cx = 30 + i * 60;
        if (p < 0) {
            cv_rect(cx - 12, 112, 24, 1, K_HAIR);
            continue;
        }
        text_c(cx, 78, &FONT_XS, SEB_PARAMS[p].label, K_TEXT);
        if (SEB_PARAMS[p].type == PT_FLOAT)
            knob(cx, 116, p);
        else if (SEB_PARAMS[p].type == PT_BOOL)
            toggle(cx, 118, seb_get(p) > 0.5f, p == P_BIN);
        else {
            seb_param_text(p, seb_get(p), t);
            choice_box(cx, 116, t);
        }
        seb_param_text(p, seb_get(p), t);
        text_c(cx, 144, &FONT_S, t, K_DARK);
    }
    cv_rect(0, 163, 240, 1, K_HAIR);

    /* the page's other rows, small */
    line = 0;
    for (i = 0; i < pg->nrows && line < 4; i++) {
        int j;
        int32_t y = 168 + line * 12;
        if (i == r)
            continue;
        cv_text(8, y, &FONT_T, pg->rows[i].title, K_DIM);
        for (j = 0; j < 4; j++) {
            int p = pg->rows[i].p[j];
            if (p < 0)
                continue;
            seb_param_text(p, seb_get(p), t);
            cv_text(232 - (3 - j) * 34 - text_w(&FONT_T, t), y, &FONT_T, t, K_TEXT);
        }
        line++;
    }

    /* the footer */
    cv_rect(0, 220, 240, 1, K_HAIR);
    t[0] = 0;
    text_cat(t, "OCT ");
    text_cat(t, set.octave < 0 ? "-" : "+");
    int_text(set.octave < 0 ? -set.octave : set.octave, t + 5);
    cv_text(8, 225, &FONT_XS, t, K_DIM);
    seb_param_text(P_MODE, seb_get(P_MODE), t);
    text_cat(t, seb_get(P_BIN) > 0.5f ? " BIN" : "");
    text_c(120, 225, &FONT_XS, t, hold_on ? K_RED : K_DIM);
    t[0] = 0;
    text_cat(t, "CPU ");
    int_text((int32_t)plat_cpu_pct(), t + 4);
    text_cat(t, "%");
    cv_text(232 - text_w(&FONT_XS, t), 225, &FONT_XS, t, plat_cpu_pct() > 85u ? K_RED : K_DIM);
}

static void draw(void)
{
    uint32_t b;
    for (b = 0; b < 3u; b++) {                  /* three bands of 80 rows: the pool keeps its room for the sound */
        band_y0 = (int32_t)(b * 80u);
        cv_begin(240, 80, K_PANEL);
        cv_oy = -band_y0;
        cv_y0 = 0;
        cv_y1 = 80;
        draw_screen();
        cv_oy = 0;
        cv_blit(0, b * 80u);
    }
    ui.last_draw = plat_ms();
}

void app_splash(void)
{
    uint32_t b;
    for (b = 0; b < 3u; b++) {
        cv_begin(240, 80, K_PANEL);
        cv_oy = -(int32_t)(b * 80u);
        cv_y0 = 0;
        cv_y1 = 80;
        logo((240 - LOGO_BIG_W) / 2, 98, LOGO_BIG, LOGO_BIG_W, LOGO_BIG_H, K_DARK, K_PANEL);
        text_c(120, 126, &FONT_XS, "BRADBURY APARTMENTS INSTRUMENTS", K_TEXT);
        text_c(120, 142, &FONT_T, "BINAURAL HYBRID SYNTHESIZER", K_DIM);
        cv_rect(104, 160, 32, 2, K_RED);
        cv_oy = 0;
        cv_blit(0, b * 80u);
    }
    lcd_sync();
}

void app_ui_init(void)
{
    touch_on(1);
    ui.redraw = 1;
}

/* the voices follow the CPU: past 90 % of the render's budget a voice less, under 60 % for 3 s one more */
static void cpu_guard(void)
{
    uint32_t pct = plat_cpu_pct();
    if (pct > 90u) {
        if (++ui.cpu_hot > 6 && ui.limit > 2) {
            ui.limit--;
            seb_voice_limit(ui.limit);
            ui.cpu_hot = 0;
        }
        ui.cpu_cool = 0;
    } else if (pct < 60u) {
        ui.cpu_hot = 0;
        if (++ui.cpu_cool > 180 && ui.limit < SEB_NUM_VOICES) {
            ui.limit++;
            seb_voice_limit(ui.limit);
            ui.cpu_cool = 0;
        }
    } else {
        ui.cpu_hot = ui.cpu_cool = 0;
    }
}

void app_frame(void)
{
    static int32_t last_voices = -1;
    static uint32_t last_cpu_draw, msg_shown;
    uint32_t now = plat_ms();
    input();
    cpu_guard();
    if (ann_on())
        ann_tick(now);
    if (voices_now != last_voices) {
        last_voices = voices_now;
        ui.redraw = 1;
    }
    if (ui.msg_until && now >= ui.msg_until && msg_shown != ui.msg_until) {
        msg_shown = ui.msg_until;
        ui.redraw = 1;
    }
    if (now - last_cpu_draw > 1000u) {          /* the CPU figure, once a second */
        last_cpu_draw = now;
        ui.redraw = 1;
    }
    if (ui.redraw && now - ui.last_draw >= 33u) {   /* at most 30 frames a second: the main loop stays free */
        ui.redraw = 0;
        draw();
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "voices"))
        *got = voices_now;
    else if (!strcmp(what, "program"))
        *got = ui.program;
    else if (!strcmp(what, "page"))
        *got = ui.page;
    else if (!strcmp(what, "row"))
        *got = ui.row[ui.page];
    else if (!strcmp(what, "edited"))
        *got = ui.edited;
    else if (!strcmp(what, "octave"))
        *got = set.octave;
    else if (!strcmp(what, "hold"))
        *got = hold_on;
    else if (!strcmp(what, "wave"))
        *got = (int)seb_get(P_DDS1_WAVE);
    else if (!strcmp(what, "cutoff"))
        *got = (int)seb_get(P_CUTOFF);
    else if (!strcmp(what, "user0"))
        *got = user_valid(0);
    else
        return 0;
    return 1;
}
#endif
