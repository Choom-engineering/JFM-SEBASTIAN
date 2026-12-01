/* Sebastian FM-1 — Bradbury Apartments Instruments.
 * The app: the panel, the screen, the arpeggiator and the sequencer around the engine (dsp/seb_engine.c). Part of
 * fm1-base's unity build, after the platform (gfx.c, announce.c and lib/touch in scope).
 *
 * The panel:
 *   page buttons   HOME perform, SEL oscillators, EDIT filter, ENV envelopes, LFO, GLO voice, FX effects
 *                  (the page's button again: its next row)
 *   ARP            the arpeggiator on / off, and its page;   SEQ  the sequencer's page, again: step recording
 *   PLAY           the sequence plays / stops; held a second: HOLD (notes, or the arpeggio, latched)
 *   K1..K4         the four settings of the row shown;  SELECT  the row
 *   ALGORITHM      DDS 1's wave, on any page;           PRESET  the sound (F01..F20 factory, U01..U64 yours)
 *   SAVE           save: PRESET picks the user slot, SAVE again writes it, any page button cancels
 *   OCT- / OCT+    the keys' octave;  REC held 1 s  Bluetooth MIDI on / off;  MASTER  volume
 * Chords (PERF or ARP, row CHORD): each key plays the sound's chord, its notes strummed; REC there learns your own
 * (play it, release: kept from its lowest note, as USER). Each sound keeps its chord.
 * Step recording (SEQ twice): play a note or a chord, release, it is the next step; PLAY puts a rest; SEQ ends it.
 * While a sequence plays, a key transposes it. MIDI in (USB, TRS, Bluetooth; every channel or one, VOICE > SYSTEM > MIDI IN): notes, bend, mod wheel,
 * sustain, all notes off, and the clock with start / stop (SYNC AUTO or MIDI). The keys go out over USB and BLE. */
#include "fastmath.h"
#include "seb_engine.h"
#include "seb_presets.h"
#include "logo.h"

/* ----------------------------------------------------------------------------------- the app's own settings */
enum { G_ARP_ON, G_ARP_MODE, G_ARP_RATE, G_ARP_OCT, G_ARP_GATE, G_TEMPO, G_SYNC, G_SEQ_LEN, G_SEQ_RATE, G_SEQ_GATE,
       G_SWING, G_THEME, G_TURBO, G_CHORD, G_STRUM, G_MIDI_CH, G_COUNT };   /* CHORD, STRUM: the sound's (cur_chord) */
#define GP(g) (64 + (g))                        /* a row's slot: engine parameters below 64, these above */

static const char *const ARP_MODES[] = {"UP", "DOWN", "UP-DN", "RANDOM", "ORDER"};
static const char *const RATES[] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const uint8_t RATE_TICKS[] = {24, 12, 8, 6, 4, 3};   /* at 24 per quarter note */
static const char *const SYNCS[] = {"AUTO", "INT", "MIDI"};
static const char *const THEMES[] = {"DARK", "LIGHT"};
static const char *const TURBOS[] = {"360MHZ", "396MHZ"};
static const char *const ONOFF2[] = {"OFF", "ON"};
static const char *const MIDI_CHS[] = {"OMNI", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14",
                                       "15", "16"};

static const seb_param_t GDEFS[G_COUNT] = {
    {"arpOn", "ARP", PT_BOOL, U_NONE, 0, 1, 0, 1, ONOFF2},
    {"arpMode", "MODE", PT_CHOICE, U_NONE, 0, 4, 0, 1, ARP_MODES},
    {"arpRate", "RATE", PT_CHOICE, U_NONE, 0, 5, 3, 1, RATES},
    {"arpOct", "OCTAVES", PT_FLOAT, U_INT, 1, 4, 1, 1, 0},
    {"arpGate", "GATE", PT_FLOAT, U_PCT, 10, 100, 60, 1, 0},
    {"tempo", "TEMPO", PT_FLOAT, U_BPM, 40, 240, 120, 1, 0},
    {"sync", "SYNC", PT_CHOICE, U_NONE, 0, 2, 0, 1, SYNCS},
    {"seqLen", "LENGTH", PT_FLOAT, U_INT, 1, 16, 16, 1, 0},
    {"seqRate", "RATE", PT_CHOICE, U_NONE, 0, 5, 3, 1, RATES},
    {"seqGate", "GATE", PT_FLOAT, U_PCT, 10, 100, 70, 1, 0},
    {"swing", "SWING", PT_FLOAT, U_PCT, 50, 75, 50, 1, 0},
    {"theme", "THEME", PT_CHOICE, U_NONE, 0, 1, 0, 1, THEMES},
    {"turbo", "CPU", PT_CHOICE, U_NONE, 0, 1, 0, 1, TURBOS},
    {"chord", "CHORD", PT_CHOICE, U_NONE, 0, CH_COUNT - 1, 0, 1, SEB_CHORD_NAMES},
    {"strum", "STRUM", PT_FLOAT, U_MS, 0, 100, 0, 1, 0},
    {"midiCh", "MIDI IN", PT_CHOICE, U_NONE, 0, 16, 0, 1, MIDI_CHS},   /* 0: every channel */
};
static seb_chord_t cur_chord;                   /* the sound's chord, saved with it */

/* ---------------------------------------------------------------------------------------------- settings */
#define SET_MAGIC 0x53454235u                   /* "SEB5": 0.4.4, + the MIDI channel */
#define SET_MAGIC_V4 0x53454234u                /* "SEB4": 0.3.0's layout, the programs numbered as in 0.4 */
#define SET_MAGIC_V3 0x53454233u                /* 0.3.0, 0.2's and 0.1's settings: read once, then saved as SEB4 */
#define SET_MAGIC_V2 0x53454232u
#define SET_MAGIC_V1 0x53454231u
#define G_COUNT_V2 13
#define G_COUNT_V4 15
#define NSTEPS 16
typedef struct {
    uint8_t note[4];                            /* 0: none */
    uint8_t vel, n;                             /* n 0: a rest */
} seq_step_t;
typedef struct {
    uint32_t magic;
    int8_t octave;
    uint8_t ble_off, program, turbo;            /* turbo: byte 7, read at boot (app_cpu_396), before anything else */
    float g[G_COUNT];
    seq_step_t steps[NSTEPS];
    seb_preset_t sound;                         /* the sound as it was saved */
    seb_chord_t chord;                          /* and its chord */
} settings_t;
typedef struct {                                /* 0.3 .. 0.4.3 (SEB3, SEB4) */
    uint32_t magic;
    int8_t octave;
    uint8_t ble_off, program, turbo;
    float g[G_COUNT_V4];
    seq_step_t steps[NSTEPS];
    seb_preset_t sound;
    seb_chord_t chord;
} settings_v4_t;
typedef struct {                                /* 0.2 */
    uint32_t magic;
    int8_t octave;
    uint8_t ble_off, program, turbo;
    float g[G_COUNT_V2];
    seq_step_t steps[NSTEPS];
    seb_preset_t sound;
} settings_v2_t;
typedef struct {
    uint32_t magic;
    int8_t octave;
    uint8_t ble_off, program, rsv;
    seb_preset_t sound;
} settings_v1_t;
static settings_t set;

typedef struct {
    seb_preset_t slot[SEB_BANK_SIZE];
    seb_chord_t chord[SEB_BANK_SIZE];           /* (0.2's banks end before these: their chords are off) */
} user_bank_t;                                  /* 2304 bytes: one store object per bank of 16 */
#define NBANKS (SEB_USER_COUNT / SEB_BANK_SIZE)
static user_bank_t banks[NBANKS];
static const uint8_t BANK_OBJ[NBANKS] = {OBJ_USER, OBJ_USER2, OBJ_USER3, OBJ_USER4};
#define USER_SLOT(i) (banks[(i) / SEB_BANK_SIZE].slot[(i) % SEB_BANK_SIZE])
#define USER_CHORD(i) (banks[(i) / SEB_BANK_SIZE].chord[(i) % SEB_BANK_SIZE])

#define NPROG (SEB_FACTORY_COUNT + SEB_USER_COUNT)

int app_cpu_396(void)                           /* at the start, before the platform's set-up: the saved choice */
{
    uint8_t h[8];
    uint32_t m;
    if (plat_store_head(OBJ_SETTINGS, h, sizeof h) != (int)sizeof h)
        return 0;
    m = (uint32_t)h[0] | (uint32_t)h[1] << 8 | (uint32_t)h[2] << 16 | (uint32_t)h[3] << 24;
    return m == SET_MAGIC && h[7] == 1u;
}

/* ------------------------------------------------------------------------------------------------ themes */
typedef struct {
    uint16_t bg, hdr_bg, hdr_line, hdr_code, hdr_name, hdr_dim, hair, track, text, strong, dim, face, face_edge,
        index, accent, arc, cap, cap_edge, cap_hot, led_on, led_off;
} theme_t;
static const theme_t THEME_DARK = {           /* black, white type, one sodium-amber accent */
    RGB(4, 5, 6), RGB(4, 5, 6), RGB(38, 40, 44), RGB(255, 150, 54), RGB(242, 240, 234), RGB(110, 106, 100),
    RGB(38, 40, 44), RGB(46, 48, 52), RGB(206, 206, 202), RGB(244, 243, 238), RGB(106, 110, 116),
    RGB(18, 19, 21), RGB(74, 76, 82), RGB(244, 243, 238), RGB(255, 150, 54), RGB(232, 231, 226),
    RGB(28, 30, 33), RGB(70, 72, 78), RGB(28, 30, 33), RGB(255, 150, 54), RGB(58, 38, 22)};
static const theme_t THEME_LIGHT = {          /* the plugin's facade: panel, charcoal, red dot, green VFD */
    RGB(233, 234, 236), RGB(11, 12, 13), RGB(11, 12, 13), RGB(30, 128, 98), RGB(56, 232, 176), RGB(30, 128, 98),
    RGB(180, 184, 189), RGB(198, 201, 205), RGB(43, 45, 48), RGB(31, 33, 36), RGB(110, 114, 120),
    RGB(250, 250, 251), RGB(180, 184, 189), RGB(31, 33, 36), RGB(216, 50, 43), RGB(43, 45, 48),
    RGB(52, 54, 58), RGB(27, 28, 30), RGB(216, 50, 43), RGB(216, 50, 43), RGB(110, 40, 36)};
static const theme_t *T = &THEME_DARK;

static uint16_t mix565(uint16_t a, uint16_t b, float t)   /* a .. b */
{
    int32_t ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    if (t <= 0.0f)
        return a;
    if (t >= 1.0f)
        return b;
    return (uint16_t)((ar + (int32_t)((float)(br - ar) * t)) << 11 | (ag + (int32_t)((float)(bg - ag) * t)) << 5 |
                      (ab + (int32_t)((float)(bb - ab) * t)));
}

/* ------------------------------------------------------------------------------- events: panel -> render */
/* the keys and buttons are read in the main loop, the engine, the arpeggiator and the sequencer run in the audio
 * interrupt: a one-way ring between them */
enum { SEV_ON = 1, SEV_OFF, SEV_ALL_OFF, SEV_HOLD, SEV_PLAY, SEV_REC, SEV_ARP, SEV_LEARN };
static volatile uint32_t ev_ring[64];
static volatile uint32_t ev_w, ev_r;
static void ev_push(uint32_t type, uint32_t a, uint32_t b)
{
    uint32_t w = ev_w;
    if (w - ev_r >= 64u)
        return;
    ev_ring[w & 63u] = type | a << 8 | b << 16;
    ev_w = w + 1u;
}

/* --------------------------------------------------------------------- the clock, arpeggiator, sequencer */
/* all in the render's context: the notes they play land on the sample (the block is split at each event) */
static volatile int32_t voices_now;
static volatile uint8_t hold_on, arp_on, seq_playing, seq_rec;
static volatile int8_t seq_pos_shown = -1, rec_pos;
static int8_t pool[16], npool;                  /* the arpeggio's notes, in the order played */
static uint8_t pool_vel = 100;
static int keys_down;
static int arp_idx, arp_dir = 1, arp_note = -1;
static uint32_t arp_tick, seq_tick;
static int32_t arp_off_in = -1, seq_off_in = -1, seq_on_in = -1;
static int seq_pos, seq_transpose;
static int8_t seq_sounding[SEB_CHORD_MAX];
static int seq_nsounding;
static int pending_step = -1;
static uint8_t rec_chord[4], rec_n, rec_vel;
static float tick_phase;                        /* samples until the next internal tick */

/* chords: a key's notes (so its release finds them), the strummed ones still to come, and the chord being learnt */
typedef struct {
    int8_t root, n;
    int8_t note[SEB_CHORD_MAX];
} chord_held_t;
static chord_held_t held_ch[12];
typedef struct {
    int8_t note, root;
    uint8_t vel;
    int32_t in;                                 /* samples to go */
} strum_t;
static strum_t strums[24];
static int nstrums;
static volatile uint8_t learning;
static uint8_t learn_notes[SEB_CHORD_MAX], learn_n;
static int32_t strum_next(void)                 /* the nearest strummed note to come, -1: none */
{
    int i;
    int32_t m = -1;
    for (i = 0; i < nstrums; i++)
        if (m < 0 || strums[i].in < m)
            m = strums[i].in;
    return m;
}
static uint32_t ext_pending, ext_seen_at, sample_now;
static float ext_spt;                           /* samples per MIDI clock tick, measured */
static uint32_t ext_last_at;

static float spt_internal(void) { return SEB_SR * 60.0f / (set.g[G_TEMPO] * 24.0f); }
static int use_ext(void)
{
    int s = (int)set.g[G_SYNC];
    if (s == 2)
        return 1;
    return s == 0 && ext_seen_at != 0u && sample_now - ext_seen_at < 22050u;
}
static float spt_now(void) { return use_ext() && ext_spt > 1.0f ? ext_spt : spt_internal(); }

static void arp_release(void)
{
    if (arp_note >= 0)
        seb_note_off(arp_note);
    arp_note = -1;
    arp_off_in = -1;
}
static void seq_release(void)
{
    int i;
    for (i = 0; i < seq_nsounding; i++)
        seb_note_off(seq_sounding[i]);
    seq_nsounding = 0;
    seq_off_in = -1;
}

static int seq_has_notes(void)
{
    int i, len = (int)set.g[G_SEQ_LEN];
    for (i = 0; i < len && i < NSTEPS; i++)
        if (set.steps[i].n)
            return 1;
    return 0;
}
static int seq_base(void)
{
    int i;
    for (i = 0; i < NSTEPS; i++)
        if (set.steps[i].n)
            return set.steps[i].note[0];
    return 60;
}

static void seq_play_step(int st)
{
    const seq_step_t *s = &set.steps[st];
    int i;
    seq_release();
    if (s->n == 1 && cur_chord.type != CH_OFF) {   /* one note: the sound's chord on it */
        int notes[SEB_CHORD_MAX], n = seb_chord_notes(&cur_chord, s->note[0] + seq_transpose, notes);
        for (i = 0; i < n && seq_nsounding < SEB_CHORD_MAX; i++) {
            seb_note_on(notes[i], (float)s->vel / 127.0f);
            seq_sounding[seq_nsounding++] = (int8_t)notes[i];
        }
    } else
        for (i = 0; i < s->n && i < 4; i++) {
            int note = s->note[i] + seq_transpose;
            if (note < 0 || note > 127)
                continue;
            seb_note_on(note, (float)s->vel / 127.0f);
            seq_sounding[seq_nsounding++] = (int8_t)note;
        }
    if (seq_nsounding)
        seq_off_in = (int32_t)(spt_now() * (float)RATE_TICKS[(int)set.g[G_SEQ_RATE]] * set.g[G_SEQ_GATE] * 0.01f);
}

static void seq_start(void)
{
    if (!seq_has_notes())
        return;
    arp_release();
    seq_playing = 1;
    seq_pos = 0;
    seq_tick = 0;
    tick_phase = 0.0f;
}
static void seq_stop(void)
{
    seq_playing = 0;
    seq_on_in = -1;
    pending_step = -1;
    seq_release();
    seq_pos_shown = -1;
}

static void seq_tick_fn(void)
{
    int div = RATE_TICKS[(int)set.g[G_SEQ_RATE]], len = (int)set.g[G_SEQ_LEN];
    if (seq_tick % (uint32_t)div == 0u) {
        int st = seq_pos % len;
        float swing = (set.g[G_SWING] - 50.0f) * 0.02f;   /* 0 .. 0.5 of a step */
        seq_pos_shown = (int8_t)st;
        if ((st & 1) && swing > 0.0f) {         /* the off-beats late */
            seq_release();
            pending_step = st;
            seq_on_in = (int32_t)(spt_now() * (float)div * swing);
            if (seq_on_in < 1)
                seq_on_in = 1;
        } else {
            seq_play_step(st);
        }
        seq_pos = (st + 1) % len;
    }
    seq_tick++;
}

static uint32_t arp_rng = 0x2545F491u;
static void arp_tick_fn(void)
{
    int div = RATE_TICKS[(int)set.g[G_ARP_RATE]];
    if (arp_tick % (uint32_t)div == 0u && npool > 0) {
        int8_t list[16];
        int i, j, n = npool, oct = (int)set.g[G_ARP_OCT], total, mode = (int)set.g[G_ARP_MODE], note;
        for (i = 0; i < n; i++)
            list[i] = pool[i];
        if (mode != 4)                           /* sorted, but in ORDER */
            for (i = 1; i < n; i++)
                for (j = i; j > 0 && list[j - 1] > list[j]; j--) {
                    int8_t t = list[j];
                    list[j] = list[j - 1];
                    list[j - 1] = t;
                }
        total = n * oct;
        switch (mode) {
        case 1: arp_idx = ((arp_idx - 1) % total + total) % total; break;
        case 2:
            if (total == 1) {
                arp_idx = 0;
            } else {
                arp_idx += arp_dir;
                if (arp_idx >= total) { arp_dir = -1; arp_idx = total - 2; }
                if (arp_idx < 0) { arp_dir = 1; arp_idx = 1; }
            }
            break;
        case 3:
            arp_rng ^= arp_rng << 13; arp_rng ^= arp_rng >> 17; arp_rng ^= arp_rng << 5;
            arp_idx = (int)(arp_rng % (uint32_t)total);
            break;
        default: arp_idx = (arp_idx + 1) % total;
        }
        note = list[arp_idx % n] + 12 * (arp_idx / n);
        arp_release();
        if (note <= 127) {
            seb_note_on(note, (float)pool_vel / 127.0f);
            arp_note = note;
            arp_off_in = (int32_t)(spt_now() * (float)div * set.g[G_ARP_GATE] * 0.01f);
            if (arp_off_in < 1)
                arp_off_in = 1;
        }
    }
    arp_tick++;
}

static void on_tick(void)
{
    if (seq_playing)
        seq_tick_fn();
    else if (arp_on && npool > 0)
        arp_tick_fn();
}

static void pool_add(int note, int vel)
{
    int i;
    for (i = 0; i < npool; i++)
        if (pool[i] == note)
            return;
    if (npool >= 16)
        return;
    if (npool == 0) {                            /* a new arpeggio starts now */
        arp_idx = (int)set.g[G_ARP_MODE] == 1 ? 0 : -1;
        arp_dir = 1;
        arp_tick = 0;
        if (!use_ext())
            tick_phase = 0.0f;
    }
    pool[npool++] = (int8_t)note;
    pool_vel = (uint8_t)vel;
}
static void pool_remove(int note)
{
    int i;
    for (i = 0; i < npool; i++)
        if (pool[i] == note) {
            for (; i < npool - 1; i++)
                pool[i] = pool[i + 1];
            npool--;
            break;
        }
    if (npool == 0)
        arp_release();
}

static void chord_on(int root, int vel)       /* a key: its chord, the first note now, the others strummed */
{
    int notes[SEB_CHORD_MAX], n = seb_chord_notes(&cur_chord, root, notes), i, slot = -1;
    int32_t gap = (int32_t)((float)cur_chord.strum * 0.001f * SEB_SR);
    for (i = 0; i < 12; i++)
        if (held_ch[i].n == 0 && slot < 0)
            slot = i;
    if (slot < 0)
        slot = 0, seb_note_off(held_ch[0].root);
    held_ch[slot].root = (int8_t)root;
    held_ch[slot].n = (int8_t)n;
    for (i = 0; i < n; i++) {
        held_ch[slot].note[i] = (int8_t)notes[i];
        if (i == 0 || gap == 0 || nstrums >= 24) {
            seb_note_on(notes[i], (float)vel / 127.0f);
        } else {
            strums[nstrums].note = (int8_t)notes[i];
            strums[nstrums].root = (int8_t)root;
            strums[nstrums].vel = (uint8_t)vel;
            strums[nstrums].in = gap * i;
            nstrums++;
        }
    }
}
static void chord_off(int root)
{
    int i, j;
    for (i = 0; i < nstrums; i++)               /* not strummed yet: never */
        if (strums[i].root == root)
            strums[i--] = strums[--nstrums];
    for (i = 0; i < 12; i++)
        if (held_ch[i].n && held_ch[i].root == root) {
            for (j = 0; j < held_ch[i].n; j++)
                seb_note_off(held_ch[i].note[j]);
            held_ch[i].n = 0;
        }
}
static void strums_due(void)
{
    int i;
    for (i = 0; i < nstrums; i++)
        if (strums[i].in <= 0) {
            seb_note_on(strums[i].note, (float)strums[i].vel / 127.0f);
            strums[i--] = strums[--nstrums];
        }
}
static void strums_count(uint32_t k)
{
    int i;
    for (i = 0; i < nstrums; i++)
        strums[i].in -= (int32_t)k;
}

/* a note from the keys or MIDI in: played, or the arpeggio's, the sequence's transpose, or a step being recorded */
static void note_in(int note, int vel)
{
    if (vel)
        keys_down++;
    else if (keys_down > 0)
        keys_down--;
    if (learning) {                             /* learning a chord: play it, release; kept from its lowest note */
        if (vel) {
            int i;
            seb_note_on(note, (float)vel / 127.0f);
            for (i = 0; i < learn_n; i++)
                if (learn_notes[i] == note)
                    break;
            if (i == learn_n && learn_n < SEB_CHORD_MAX)
                learn_notes[learn_n++] = (uint8_t)note;
        } else {
            seb_note_off(note);
            if (keys_down == 0 && learn_n) {
                int i, j, lo = 127;
                for (i = 0; i < learn_n; i++)
                    if (learn_notes[i] < lo)
                        lo = learn_notes[i];
                for (i = 1; i < learn_n; i++)   /* in order, low to high */
                    for (j = i; j > 0 && learn_notes[j - 1] > learn_notes[j]; j--) {
                        uint8_t t = learn_notes[j];
                        learn_notes[j] = learn_notes[j - 1];
                        learn_notes[j - 1] = t;
                    }
                for (i = 0; i < SEB_CHORD_MAX; i++)
                    cur_chord.iv[i] = (int8_t)(i < learn_n ? learn_notes[i] - lo : 0);
                cur_chord.n = learn_n;
                cur_chord.type = CH_USER;
                learn_n = 0;
                learning = 0;
            }
        }
        return;
    }
    if (seq_rec) {
        if (vel) {
            int i;
            seb_note_on(note, (float)vel / 127.0f);
            for (i = 0; i < rec_n; i++)
                if (rec_chord[i] == note)
                    break;
            if (i == rec_n && rec_n < 4) {
                rec_chord[rec_n++] = (uint8_t)note;
                rec_vel = (uint8_t)vel;
            }
        } else {
            seb_note_off(note);
            if (keys_down == 0 && rec_n && rec_pos < NSTEPS) {   /* the chord released: it is the step */
                seq_step_t *s = &set.steps[(int)rec_pos];
                int i;
                for (i = 0; i < 4; i++)
                    s->note[i] = i < rec_n ? rec_chord[i] : 0;
                s->n = rec_n;
                s->vel = rec_vel;
                rec_pos++;
                set.g[G_SEQ_LEN] = (float)rec_pos;
                rec_n = 0;
            }
        }
    } else if (seq_playing) {
        if (vel)
            seq_transpose = note - seq_base();
    } else if (arp_on) {
        if (vel) {
            if (hold_on && keys_down == 1) {    /* latched: a new chord after all keys were up replaces it */
                npool = 0;
                arp_release();
            }
            {                                   /* the chord's notes, arpeggiated */
                int notes[SEB_CHORD_MAX], n = seb_chord_notes(&cur_chord, note, notes), i;
                for (i = 0; i < n; i++)
                    pool_add(notes[i], vel);
            }
        } else if (!hold_on) {
            int notes[SEB_CHORD_MAX], n = seb_chord_notes(&cur_chord, note, notes), i;
            for (i = 0; i < n; i++)
                pool_remove(notes[i]);
        }
    } else if (vel) {
        chord_on(note, vel);
    } else {
        chord_off(note);
    }
}

static void all_off(int hard)
{
    seb_all_notes_off(hard);
    npool = 0;
    keys_down = 0;
    arp_note = -1;
    arp_off_in = -1;
    seq_nsounding = 0;
    seq_off_in = -1;
    nstrums = 0;
    {
        int i;
        for (i = 0; i < 12; i++)
            held_ch[i].n = 0;
    }
    learning = 0;
}

static volatile uint32_t midi_count;
static volatile uint32_t midi_ch;               /* 0: every channel, else 1 .. 16 (set.g[G_MIDI_CH], for the interrupt) */
static void midi_in(void)                       /* audio interrupt */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24 & 0x7Fu, kind = st & 0xF0u;
        if (st == 0xF8u) {                      /* the clock: 24 a quarter note */
            if (ext_last_at && sample_now > ext_last_at) {
                float d = (float)(sample_now - ext_last_at) / (float)(ext_pending + 1u);
                ext_spt = ext_spt > 0.0f ? ext_spt + (d - ext_spt) * 0.1f : d;
            }
            ext_last_at = sample_now;
            ext_seen_at = sample_now ? sample_now : 1u;
            ext_pending++;
            continue;
        }
        if ((int)set.g[G_SYNC] != 1 && (st == 0xFAu || st == 0xFCu)) {   /* start / stop from the clock's master */
            if (st == 0xFAu)
                seq_start();
            else
                seq_stop();
            continue;
        }
        if (st >= 0xF0u)
            continue;
        if (midi_ch && (st & 15u) != midi_ch - 1u)   /* MIDI IN on a channel: the others ignored */
            continue;
        midi_count++;
        if (kind == 0x90u && d2)
            note_in((int)d1, (int)d2);
        else if (kind == 0x80u || kind == 0x90u)
            note_in((int)d1, 0);
        else if (kind == 0xE0u)
            seb_pitch_bend(((float)(d1 | d2 << 7) - 8192.0f) / 8192.0f);
        else if (kind == 0xB0u && d1 == 1u)
            seb_mod_wheel((float)d2 / 127.0f);
        else if (kind == 0xB0u && d1 == 64u)
            seb_sustain(d2 >= 64u || (hold_on && !arp_on));
        else if (kind == 0xB0u && (d1 == 120u || d1 == 123u))
            all_off(d1 == 120u);
    }
}

static void event(uint32_t e)
{
    uint32_t a = e >> 8 & 0xFFu, b = e >> 16 & 0xFFu;
    switch (e & 0xFFu) {
    case SEV_ON: note_in((int)a, (int)b); break;
    case SEV_OFF: note_in((int)a, 0); break;
    case SEV_ALL_OFF: all_off((int)a); break;
    case SEV_HOLD:
        hold_on = (uint8_t)a;
        seb_sustain((int)a && !arp_on);
        if (!a && arp_on && keys_down == 0) {   /* unlatched with no key down: the arpeggio stops */
            npool = 0;
            arp_release();
        }
        break;
    case SEV_PLAY:
        if (seq_rec) {
            if (rec_pos < NSTEPS) {             /* recording: PLAY is a rest */
                set.steps[(int)rec_pos].n = 0;
                rec_pos++;
                set.g[G_SEQ_LEN] = (float)rec_pos;
            }
        } else if (seq_playing) {
            seq_stop();
        } else {
            seq_start();
        }
        break;
    case SEV_REC:
        if (a) {
            seq_stop();
            arp_release();
            npool = 0;
            seq_transpose = 0;
            rec_pos = 0;
            rec_n = 0;
            keys_down = 0;
            seq_rec = 1;
        } else {
            seq_rec = 0;
        }
        break;
    case SEV_LEARN:
        learning = (uint8_t)a;
        learn_n = 0;
        keys_down = 0;
        break;
    case SEV_ARP:
        arp_on = (uint8_t)a;
        if (!a) {
            npool = 0;
            arp_release();
        }
        seb_sustain(hold_on && !arp_on);
        break;
    }
}

static float seb_out_l[APP_BLOCK], seb_out_r[APP_BLOCK];
static float gain_now;

static int cpu2_run(void (*fn)(uint32_t), uint32_t arg) { return plat_cpu2_run(fn, arg); }
static int cpu2_wait(void) { return plat_cpu2_wait(); }

static void due(void)                           /* the timers that reached 0 */
{
    if (arp_off_in == 0)
        arp_release();
    if (seq_off_in == 0)
        seq_release();
    if (seq_on_in == 0) {
        seq_on_in = -1;
        if (pending_step >= 0)
            seq_play_step(pending_step);
        pending_step = -1;
    }
}

static void count_down(int32_t *t, uint32_t k)
{
    if (*t > 0)
        *t = *t > (int32_t)k ? *t - (int32_t)k : 0;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i, pos = 0;
    float gain = (float)master_q12 / 4096.0f * 8388000.0f, dg;
    int ext, clocked;
    while (ev_r != ev_w) {
        event(ev_ring[ev_r & 63u]);
        ev_r++;
    }
    midi_in();
    if (n > APP_BLOCK)
        n = APP_BLOCK;
    ext = use_ext();
    clocked = seq_playing || (arp_on && npool > 0);
    if (ext) {                                  /* MIDI clock: its ticks at the block's start */
        while (ext_pending) {
            ext_pending--;
            if (clocked)
                on_tick();
        }
    } else {
        ext_pending = 0;
    }
    /* the block, cut where a tick or a timer falls */
    while (pos < n) {
        uint32_t k = n - pos;
        due();
        if (!ext && clocked) {
            if (tick_phase <= 0.0f) {
                on_tick();
                tick_phase += spt_internal();
                due();
            }
            if ((uint32_t)tick_phase + 1u < k)
                k = (uint32_t)tick_phase + 1u;
        }
        if (arp_off_in > 0 && (uint32_t)arp_off_in < k) k = (uint32_t)arp_off_in;
        if (seq_off_in > 0 && (uint32_t)seq_off_in < k) k = (uint32_t)seq_off_in;
        if (seq_on_in > 0 && (uint32_t)seq_on_in < k) k = (uint32_t)seq_on_in;
        strums_due();
        {
            int32_t sn = strum_next();
            if (sn > 0 && (uint32_t)sn < k)
                k = (uint32_t)sn;
        }
        if (k == 0)
            k = 1;
        seb_render(seb_out_l + pos, seb_out_r + pos, k, plat_cpu2_on() ? cpu2_run : 0, plat_cpu2_on() ? cpu2_wait : 0);
        pos += k;
        count_down(&arp_off_in, k);
        count_down(&seq_off_in, k);
        count_down(&seq_on_in, k);
        strums_count(k);
        if (!ext && clocked)
            tick_phase -= (float)k;
        clocked = seq_playing || (arp_on && npool > 0);
    }
    due();
    strums_due();
    sample_now += n;
    dg = (gain - gain_now) / (float)n;          /* MASTER: a ramp across the block, no step */
    for (i = 0; i < n; i++) {
        gain_now += dg;
        lr[2 * i] = (int32_t)(seb_out_l[i] * gain_now);
        lr[2 * i + 1] = (int32_t)(seb_out_r[i] * gain_now);
    }
    voices_now = seb_active_voices();
}

void app_panic(void)
{
    ev_push(SEV_ALL_OFF, 1, 0);
    seb_all_notes_off(1);
}

/* --------------------------------------------------------------------------------------------- the pages */
typedef struct {
    const char *title;
    int8_t p[4];                                /* the settings on K1..K4: an engine parameter, GP(g), or -1 */
} row_t;
typedef struct {
    const char *tab;
    uint8_t button, nrows;
    row_t rows[5];
} page_t;

static const page_t PAGES[] = {
    {"PERF", B_HOME, 4,
     {{"PERFORM", {P_CUTOFF, P_RES, P_ENVAMT, P_DDS1_SDET}},
      {"SPACE", {P_BINDET, P_DRIFT, P_CHORUS, P_DMIX}},
      {"SHAPE", {P_E2A, P_E2R, P_L1RATE, P_L1FILT}},
      {"CHORD", {GP(G_CHORD), GP(G_STRUM), P_BIN, -1}}}},
    {"OSC", B_SEL, 5,
     {{"DDS 1", {P_DDS1_WAVE, P_DDS1_MORPH, P_DDS1_OCT, P_DDS1_LVL}},
      {"SUPER / RING", {P_DDS1_SUPER, P_DDS1_SDET, P_DDS1_SMIX, P_RING}},
      {"DDS 2", {P_DDS2_SHAPE, P_DDS2_OCT, P_DDS2_COARSE, P_DDS2_FINE}},
      {"DDS 2 MOD", {P_DDS2_PW, P_DDS2_SYNC, P_DDS2_LVL, P_XMOD}},
      {"PITCH ENV", {P_E1PITCH, -1, -1, -1}}}},
    {"FILT", B_EDIT, 2,
     {{"HPF / LADDER", {P_HPF, P_CUTOFF, P_RES, P_ENVAMT}},
      {"TRACKING", {P_KEYTRK, P_SAT, P_VCFVEL, -1}}}},
    {"ENV", B_ENV, 3,
     {{"ENV 1 - VCF", {P_E1A, P_E1D, P_E1S, P_E1R}},
      {"ENV 2 - VCA", {P_E2A, P_E2D, P_E2S, P_E2R}},
      {"VELOCITY", {P_VCFVEL, P_VCAVEL, -1, -1}}}},
    {"LFO", B_LFO, 4,
     {{"LFO 1", {P_L1RATE, P_L1SHAPE, P_L1PITCH, P_L1FILT}},
      {"LFO 1 MORE", {P_L1DELAY, P_L1FADE, P_L1PW, P_L1SYNC}},
      {"LFO 2", {P_L2RATE, P_L2SHAPE, P_L2PITCH, P_L2MORPH}},
      {"LFO 2 MORE", {P_L2PW, -1, -1, -1}}}},
    {"VOICE", B_GLO, 3,
     {{"BINAURAL", {P_BIN, P_BINDET, P_BINFILT, P_BINLFO}},
      {"VOICING", {P_MODE, P_UNIDET, P_GLIDE, P_DRIFT}},
      {"SYSTEM", {P_BEND, GP(G_THEME), GP(G_TURBO), GP(G_MIDI_CH)}}}},
    {"FX", B_FX, 2,
     {{"DRIVE / CHORUS", {P_DRIVE, P_CHORUS, P_DMIX, P_MASTER}},
      {"DELAY", {P_DTIME, P_DFB, P_DTONE, P_DPP}}}},
    {"ARP", B_ARP, 4,
     {{"ARPEGGIATOR", {GP(G_ARP_ON), GP(G_ARP_MODE), GP(G_ARP_RATE), GP(G_ARP_OCT)}},
      {"GATE / CLOCK", {GP(G_ARP_GATE), GP(G_TEMPO), GP(G_SYNC), -1}},
      {"SEQUENCER", {GP(G_SEQ_LEN), GP(G_SEQ_RATE), GP(G_SEQ_GATE), GP(G_SWING)}},
      {"CHORD", {GP(G_CHORD), GP(G_STRUM), P_BIN, -1}}}},
};
#define NPAGES ((int)(sizeof PAGES / sizeof PAGES[0]))
#define PG_ARP 7
#define ROW_SEQ 2

static const seb_param_t *pdef(int p) { return p >= 64 ? &GDEFS[p - 64] : &SEB_PARAMS[p]; }
static float pget(int p)
{
    if (p == GP(G_CHORD))
        return (float)cur_chord.type;
    if (p == GP(G_STRUM))
        return (float)cur_chord.strum;
    return p >= 64 ? set.g[p - 64] : seb_get(p);
}


/* -------------------------------------------------------------------------------------------------- the UI */
static uint32_t xr_seen, xr_at;                 /* the render's late blocks seen, and when the last came */
static struct {
    int page, row[NPAGES];
    int program;
    int edited;
    int saving, save_slot;
    char msg[2][24];
    uint32_t msg_until;
    uint32_t keys, btn, rec_t, play_t;
    int32_t key_note[NKEYS];
    uint8_t redraw, touched;
    uint32_t last_draw, sys_save_at;
    int cpu_hot, cpu_cool, limit;
    uint32_t intro_t0;
    uint8_t intro;
} ui;

static int on_chord_row(void) { return PAGES[ui.page].rows[ui.row[ui.page]].p[0] == GP(G_CHORD); }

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
static void prog_code(int prog, char *b)
{
    int i = prog < SEB_FACTORY_COUNT ? prog + 1 : prog - SEB_FACTORY_COUNT + 1;
    b[0] = prog < SEB_FACTORY_COUNT ? 'F' : 'U';
    b[1] = (char)('0' + i / 10);
    b[2] = (char)('0' + i % 10);
    b[3] = 0;
}
static void note_name(int note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[6];
    b[0] = 0;
    if (note < 0 || note > 127)
        return;
    text_cat(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}
static int user_valid(int slot) { return USER_SLOT(slot).magic == SEB_PRESET_MAGIC; }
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
static void apply_arp(void)                     /* a sound with its own arpeggio sets the arpeggiator */
{
    if (!(cur_chord.arp & SEB_ARP_SET))
        return;
    set.g[G_ARP_MODE] = seb_def_clamp(&GDEFS[G_ARP_MODE], (float)(cur_chord.arp & 7u));
    set.g[G_ARP_RATE] = seb_def_clamp(&GDEFS[G_ARP_RATE], (float)(cur_chord.arp >> 3 & 7u));
    set.g[G_ARP_GATE] = seb_def_clamp(&GDEFS[G_ARP_GATE], (float)cur_chord.arp_gate);
    set.g[G_ARP_OCT] = seb_def_clamp(&GDEFS[G_ARP_OCT], (float)cur_chord.arp_oct);
    set.g[G_ARP_ON] = cur_chord.arp & SEB_ARP_ON ? 1.0f : 0.0f;
    ev_push(SEV_ARP, set.g[G_ARP_ON] > 0.5f, 0);
}
static void pack_arp(void)                      /* the arpeggiator as it is, kept with the sound being saved */
{
    cur_chord.arp = (uint8_t)(SEB_ARP_SET | (set.g[G_ARP_ON] > 0.5f ? SEB_ARP_ON : 0u) |
                              (uint32_t)set.g[G_ARP_RATE] << 3 | (uint32_t)set.g[G_ARP_MODE]);
    cur_chord.arp_gate = (uint8_t)set.g[G_ARP_GATE];
    cur_chord.arp_oct = (uint8_t)set.g[G_ARP_OCT];
}

static void load_program(int prog)
{
    char t[24];
    prog = (prog % NPROG + NPROG) % NPROG;
    ui.program = prog;
    if (prog < SEB_FACTORY_COUNT) {
        seb_factory_load(prog, &cur_chord);
    } else if (seb_preset_unpack(&USER_SLOT(prog - SEB_FACTORY_COUNT)) == 0) {
        cur_chord = USER_CHORD(prog - SEB_FACTORY_COUNT);
        if (cur_chord.type >= CH_COUNT || cur_chord.n > SEB_CHORD_MAX || cur_chord.strum > 100u)
            cur_chord.type = CH_OFF, cur_chord.n = 0, cur_chord.strum = 0;
    } else {                                    /* an empty slot plays INIT */
        seb_factory_load(SEB_FACTORY_COUNT - 1, &cur_chord);
    }
    apply_arp();
    ui.edited = 0;
    prog_name(prog, t);
    ui.redraw = 1;
    if (ann_on())
        ann_say(t, 0, ANN_NOW);
}

static void settings_defaults(void)
{
    int i;
    set.magic = SET_MAGIC;
    set.octave = 0;
    set.ble_off = 0;
    set.program = 0;                            /* RBATTY */
    set.turbo = 0;
    for (i = 0; i < G_COUNT; i++)
        set.g[i] = GDEFS[i].def;
    for (i = 0; i < NSTEPS; i++)
        set.steps[i].n = 0;
    set.sound.magic = 0;
    set.chord.type = CH_OFF;
}

/* a program number saved by 0.1, 0.2 or 0.3.0 in this version's numbering: the factory sounds by name (the list was
 * reordered, INIT last), the user slots after the 20 factory ones */
static uint8_t old_program(int p, int version)
{
    static const uint8_t V1[] = {19, 10, 11, 12, 13, 14, 15, 16, 17, 18};          /* INIT, PAD .. DRIFT SEQ */
    static const uint8_t V2[] = {19, 10, 11, 12, 13, 14, 15, 16, 17, 18, 7};       /* + BRADBURY */
    static const uint8_t V3[] = {0, 19, 10, 11, 12, 13, 14, 15, 16, 17, 18, 7, 8, 9};   /* RBATTY first, + BRASS, RAIN */
    const uint8_t *map = version == 1 ? V1 : version == 2 ? V2 : V3;
    int nf = version == 1 ? 10 : version == 2 ? 11 : 14, np;
    np = p < nf ? map[p] : SEB_FACTORY_COUNT + (p - nf);
    return (uint8_t)(np >= 0 && np < NPROG ? np : 0);
}

static void store_load(void)
{
    static union {                              /* the settings as any version saved them */
        settings_t v5;
        settings_v4_t v3;
        settings_v2_t v2;
        settings_v1_t v1;
    } u;
    int i, n = plat_store_load(OBJ_SETTINGS, &u, sizeof u);
    settings_defaults();
    if (n == (int)sizeof u.v5 && u.v5.magic == SET_MAGIC) {
        set = u.v5;
    } else if (n == (int)sizeof u.v3 && (u.v3.magic == SET_MAGIC_V4 || u.v3.magic == SET_MAGIC_V3)) {
        set.octave = u.v3.octave;               /* 0.3 .. 0.4.3: the same, the MIDI channel OMNI */
        set.ble_off = u.v3.ble_off;
        set.program = u.v3.magic == SET_MAGIC_V3 ? old_program(u.v3.program, 3) : u.v3.program;
        set.turbo = u.v3.turbo;
        for (i = 0; i < G_COUNT_V4; i++)
            set.g[i] = u.v3.g[i];
        for (i = 0; i < NSTEPS; i++)
            set.steps[i] = u.v3.steps[i];
        set.sound = u.v3.sound;
        set.chord = u.v3.chord;
    } else if (n == (int)sizeof u.v2 && u.v2.magic == SET_MAGIC_V2) {   /* 0.2 */
        set.octave = u.v2.octave;
        set.ble_off = u.v2.ble_off;
        set.turbo = u.v2.turbo;
        for (i = 0; i < G_COUNT_V2; i++)
            set.g[i] = u.v2.g[i];
        for (i = 0; i < NSTEPS; i++)
            set.steps[i] = u.v2.steps[i];
        set.program = old_program(u.v2.program, 2);
        set.sound = u.v2.sound;
    } else if (n == (int)sizeof u.v1 && u.v1.magic == SET_MAGIC_V1) {   /* 0.1 */
        set.octave = u.v1.octave;
        set.ble_off = u.v1.ble_off & 1u;
        set.program = old_program(u.v1.program, 1);
        set.sound = u.v1.sound;
    }
    if (set.octave < -2 || set.octave > 2)
        set.octave = 0;
    set.ble_off &= 1u;
    if (set.program >= NPROG)
        set.program = 0;
    for (i = 0; i < G_COUNT; i++)               /* within their ranges, whatever was saved */
        set.g[i] = seb_def_clamp(&GDEFS[i], set.g[i]);
    for (i = 0; i < NSTEPS; i++)
        if (set.steps[i].n > 4u)
            set.steps[i].n = 0;
    if (set.chord.type >= CH_COUNT || set.chord.n > SEB_CHORD_MAX || set.chord.strum > 100u)
        set.chord.type = CH_OFF, set.chord.n = 0, set.chord.strum = 0;
    set.g[G_ARP_ON] = 0.0f;                     /* the arpeggiator starts off */
    for (i = 0; i < NBANKS; i++) {              /* the user banks; 0.2's first bank had no chords */
        int k, got = plat_store_load(BANK_OBJ[i], &banks[i], sizeof banks[i]);
        if (got != (int)sizeof banks[i])
            for (k = 0; k < SEB_BANK_SIZE; k++) {
                if (got != (int)(sizeof(seb_preset_t) * SEB_BANK_SIZE))
                    banks[i].slot[k].magic = 0;
                banks[i].chord[k].type = CH_OFF;
                banks[i].chord[k].n = 0;
                banks[i].chord[k].strum = 0;
            }
    }
}

static void settings_save(void)
{
    set.magic = SET_MAGIC;
    set.turbo = (uint8_t)set.g[G_TURBO];
    plat_store_save(OBJ_SETTINGS, &set, sizeof set);
}

static void save_to_slot(int slot)
{
    char t[4];
    pack_arp();
    seb_preset_pack(&USER_SLOT(slot));
    USER_CHORD(slot) = cur_chord;
    if (plat_store_save(BANK_OBJ[slot / SEB_BANK_SIZE], &banks[slot / SEB_BANK_SIZE], sizeof(user_bank_t)) != 0) {
        app_say("SAVE", "FAILED");
        return;
    }
    ui.program = SEB_FACTORY_COUNT + slot;
    ui.edited = 0;
    set.program = (uint8_t)ui.program;
    seb_preset_pack(&set.sound);
    set.chord = cur_chord;
    settings_save();                            /* the sequence, the arpeggiator's and clock's settings too */
    prog_code(ui.program, t);
    app_say("SAVED", t);
}

void app_init(void)
{
    seb_init();
    store_load();
    T = set.g[G_THEME] > 0.5f ? &THEME_LIGHT : &THEME_DARK;
    midi_ch = (uint32_t)set.g[G_MIDI_CH];
    if (set.sound.magic == SEB_PRESET_MAGIC && seb_preset_unpack(&set.sound) == 0) {
        ui.program = set.program;
        cur_chord = set.chord;
        apply_arp();
    } else
        load_program(set.program);
    ui.edited = 0;
    ui.limit = SEB_NUM_VOICES;
    plat_cpu2_set(1);                           /* the second core renders half the voices */
}

/* ------------------------------------------------------------------------------------------- parameters */
static void gset(int g, float v)
{
    char t[16];
    v = seb_def_clamp(&GDEFS[g], v);
    if (g == G_CHORD || g == G_STRUM) {        /* the sound's: an edit */
        if (g == G_CHORD) {
            if (v == CH_USER && cur_chord.n == 0) /* no user chord yet: REC learns one */
                app_say("USER", "REC: LEARN");
            cur_chord.type = (uint8_t)v;
        } else {
            cur_chord.strum = (uint8_t)v;
        }
        ui.edited = 1;
        ui.redraw = 1;
        return;
    }
    if (v == set.g[g])
        return;
    set.g[g] = v;
    ui.redraw = 1;
    switch (g) {
    case G_ARP_ON:
        ev_push(SEV_ARP, v > 0.5f, 0);
        break;
    case G_THEME:
        T = v > 0.5f ? &THEME_LIGHT : &THEME_DARK;
        ui.sys_save_at = plat_ms() + 1500u;     /* kept: saved a moment after the last turn */
        break;
    case G_MIDI_CH:
        midi_ch = (uint32_t)v;
        ui.sys_save_at = plat_ms() + 1500u;
        break;
    case G_TURBO:
        seb_def_text(&GDEFS[g], v, t);
        app_say(t, "AT NEXT START");
        ui.sys_save_at = plat_ms() + 1500u;
        break;
    }
}

static void param_turn(int p, int32_t e)
{
    const seb_param_t *d = pdef(p);
    float v = pget(p), nv;
    int32_t a = e < 0 ? -e : e;
    if (p == GP(G_CHORD)) {                     /* the voicings in the screen's order */
        int at = 0, k;
        for (k = 0; k < CH_COUNT; k++)
            if (SEB_CHORD_ORDER[k] == cur_chord.type)
                at = k;
        at = clamp(at + (int)e, 0, CH_COUNT - 1);
        gset(G_CHORD, (float)SEB_CHORD_ORDER[at]);
        return;
    }
    if (p == GP(G_STRUM)) {
        nv = v + (float)e * (a >= 3 ? 4.0f : a == 2 ? 2.0f : 1.0f);
        gset(G_STRUM, nv < 0.0f ? 0.0f : nv > 100.0f ? 100.0f : nv);
        return;
    }
    float accel = a >= 3 ? 4.0f : a == 2 ? 2.0f : 1.0f;
    if (d->type == PT_BOOL)
        nv = e > 0 ? 1.0f : 0.0f;
    else if (d->type == PT_CHOICE || d->unit == U_OCT || d->unit == U_ST || d->unit == U_INT)
        nv = v + (float)e;
    else if (d->unit == U_CT || d->unit == U_PCT || d->unit == U_BPM)
        nv = v + (float)e * accel;
    else
        nv = seb_def_from_norm(d, seb_def_to_norm(d, v) + (float)e * accel * 0.01f);
    if (p >= 64) {
        gset(p - 64, nv);
        return;
    }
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
        ui.row[pg] = (ui.row[pg] + 1) % PAGES[pg].nrows;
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
            ui.key_note[k] = note;
            ev_push(SEV_ON, (uint32_t)note, v);
            plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)note << 16 | v << 24, TO_USB | TO_BLE);
            ui.touched = 1;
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
    seb_mod_wheel((float)maxp / 127.0f * 0.5f);

    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        ui.touched = 1;
        for (pg = 0; pg < NPAGES; pg++)
            if (PAGES[pg].button == k)
                break;
        if (k == B_ARP) {                       /* the arpeggiator on / off, and its page */
            gset(G_ARP_ON, set.g[G_ARP_ON] > 0.5f ? 0.0f : 1.0f);
            ui.saving = 0;
            ui.page = PG_ARP;
            ui.row[PG_ARP] = 0;
            app_say("ARP", set.g[G_ARP_ON] > 0.5f ? "ON" : "OFF");
        } else if (k == B_SEQ) {                /* the sequencer's page; again there: step recording */
            if (ui.page == PG_ARP && ui.row[PG_ARP] == ROW_SEQ) {
                int on = !seq_rec;
                ev_push(SEV_REC, (uint32_t)on, 0);
                app_say("STEP REC", on ? "PLAY = REST" : "DONE");
            }
            ui.page = PG_ARP;
            ui.row[PG_ARP] = ROW_SEQ;
            ui.saving = 0;
            ui.redraw = 1;
        } else if (pg < NPAGES) {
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
            ui.play_t = plat_ms();              /* on release: play / stop; held a moment: HOLD */
        } else if (k == B_REC) {
            ui.rec_t = plat_ms();
        }
    }
    if (ui.play_t) {
        if (btn >> B_PLAY & 1u) {
            if (plat_ms() - ui.play_t >= 800u) {
                ui.play_t = 0;
                ev_push(SEV_HOLD, !hold_on, 0);
                app_say("HOLD", !hold_on ? "ON" : "OFF");
            }
        } else {
            ui.play_t = 0;
            if (!seq_rec && !seq_playing && !seq_has_notes())
                app_say("NO SEQUENCE", "SEQ x2: REC");
            else
                ev_push(SEV_PLAY, 0, 0);
            ui.redraw = 1;
        }
    }
    if (ui.rec_t) {
        if (btn >> B_REC & 1u) {
            if (FM1B_BLE && plat_ms() - ui.rec_t >= 1000u) {
                ui.rec_t = 0;
                set.ble_off = (uint8_t)!set.ble_off;
                plat_ble_enable(!set.ble_off);
                app_say("BLUETOOTH", set.ble_off ? "OFF" : "ON");
            }
        } else {
            ui.rec_t = 0;
            if (on_chord_row()) {               /* REC on a CHORD row: learn the next chord played */
                int on = !learning;
                ev_push(SEV_LEARN, (uint32_t)on, 0);
                ui.edited |= on;
                ui.redraw = 1;
            }
        }
    }

    for (k = EN_K1; k <= EN_K4; k++)
        if ((e = plat_enc((int)k)) != 0) {
            int p = PAGES[ui.page].rows[ui.row[ui.page]].p[k - EN_K1];
            ui.touched = 1;
            if (p >= 0)
                param_turn(p, e);
        }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        int n = PAGES[ui.page].nrows;
        ui.row[ui.page] = ((ui.row[ui.page] + (int)e) % n + n) % n;
        ui.redraw = ui.touched = 1;
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        char t[12];
        param_turn(P_DDS1_WAVE, e > 0 ? 1 : -1);
        seb_param_text(P_DDS1_WAVE, seb_get(P_DDS1_WAVE), t);
        app_say("WAVE", t);
        ui.touched = 1;
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        ui.touched = 1;
        if (ui.saving) {
            ui.save_slot = ((ui.save_slot + (int)e) % SEB_USER_COUNT + SEB_USER_COUNT) % SEB_USER_COUNT;
            ui.redraw = 1;
        } else {
            if (!seq_playing && !(arp_on && hold_on))
                ev_push(SEV_ALL_OFF, 0, 0);     /* the new sound starts clean (a playing sequence goes on) */
            load_program(ui.program + (int)e);
        }
    }
    if (btn != ui.btn)
        ui.redraw = 1;
    ui.keys = keys;
    ui.btn = btn;
    {
        static const uint8_t WK[16] = PLAT_WHITE_KEYS;
        uint32_t lit_keys = keys, b = 1u << PAGES[ui.page].button;
        int st = seq_rec ? rec_pos : seq_playing ? seq_pos_shown : -1;
        if (st >= 0 && st < 16)                 /* the step on the white keys, as on a step sequencer */
            lit_keys |= 1u << WK[st];
        if (ui.saving || ui.edited)
            b |= 1u << B_SAVE;
        if (arp_on)
            b |= 1u << B_ARP;
        if (seq_rec)
            b |= 1u << B_SEQ;
        if (seq_playing || seq_rec || hold_on)
            b |= 1u << B_PLAY;
        plat_play_red(seq_rec);
        plat_glow(1);
        plat_leds(b, lit_keys);
    }
}

void app_input_only(void) { input(); }

/* --------------------------------------------------------------------------------------------- drawing */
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

#define KNOB_A0 (-2.356194f)
#define KNOB_A1 (2.356194f)

/* the knob: a hairline track, the value's arc, a disc, an index and the accent's dot */
static void knob(int32_t cx, int32_t cy, int p)
{
    const seb_param_t *d = pdef(p);
    float n = seb_def_to_norm(d, pget(p)), ang = KNOB_A0 + n * (KNOB_A1 - KNOB_A0);
    float zero = d->min < 0.0f && d->max > 0.0f ? KNOB_A0 + seb_def_to_norm(d, 0.0f) * (KNOB_A1 - KNOB_A0) : KNOB_A0;
    float s = fm_sinf(ang), c = fm_cosf(ang);
    arc(cx, cy, 24.0f, KNOB_A0, KNOB_A1, T->track, 1);
    if (ang > zero)
        arc(cx, cy, 24.0f, zero, ang, T->arc, 2);
    else if (ang < zero)
        arc(cx, cy, 24.0f, ang, zero, T->arc, 2);
    fill_circle(cx, cy, 17, T->face_edge);
    fill_circle(cx, cy, 16, T->face);
    thick_line((float)cx + s * 3.0f, (float)cy - c * 3.0f, (float)cx + s * 14.0f, (float)cy - c * 14.0f, T->index);
    fill_circle(cx + (int32_t)(s * 20.5f), cy - (int32_t)(c * 20.5f), 2, T->accent);
}

static void toggle(int32_t cx, int32_t cy, int on, int hot)
{
    fill_circle(cx, cy - 14, 3, on ? T->led_on : T->led_off);
    cv_rect(cx - 16, cy - 4 + 2, 32, 20, T->cap_edge);
    cv_rect(cx - 16, cy - 4, 32, 20, T->cap_edge);
    cv_rect(cx - 15, cy - 3, 30, 18, hot ? T->cap_hot : T->cap);
}

static void choice_box(int32_t cx, int32_t cy, const char *t)
{
    int32_t w = 54;
    cv_rect(cx - w / 2, cy - 11, w, 22, T->face_edge);
    cv_rect(cx - w / 2 + 1, cy - 10, w - 2, 20, T->face);
    cv_text(cx - text_w(&FONT_XS, t) / 2, cy - 7, &FONT_XS, t, T->strong);
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

static void logo(int32_t x, int32_t y, const uint8_t *bits, int32_t w, int32_t h, uint16_t fg, uint16_t bg)
{
    int32_t i, j, bpr = (w + 1) / 2;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            uint32_t a = bits[j * bpr + i / 2];
            a = (i & 1) ? (a & 15u) : (a >> 4);
            if (a)
                cv_pset(x + i, y + j, mix565(bg, fg, (float)a / 15.0f));
        }
}

static void steps_strip(void)                   /* the sequence: 16 steps in two rows of 8 */
{
    int i, len = (int)set.g[G_SEQ_LEN], cur = seq_rec ? rec_pos : seq_playing ? seq_pos_shown : -1;
    for (i = 0; i < NSTEPS; i++) {
        int32_t x = 8 + (i % 8) * 28, y = 168 + (i / 8) * 24;
        const seq_step_t *s = &set.steps[i];
        char t[8];
        int in = seq_rec ? i < rec_pos : i < len, now = i == cur;
        uint16_t fg = in ? T->strong : T->dim;
        if (now && !seq_rec) {
            cv_rect(x, y, 26, 20, T->accent);
            fg = T->bg;
        } else {
            cv_rect(x, y, 26, 20, now ? T->accent : T->hair);
            cv_rect(x + 1, y + 1, 24, 18, T->bg);
        }
        t[0] = 0;
        if (in && s->n)
            note_name(s->note[0] + (seq_playing ? seq_transpose : 0), t);
        else if (in)
            text_cat(t, "-");
        text_c(x + 13, y + 4, &FONT_T, t, fg);
        if (in && s->n > 1)
            cv_rect(x + 21, y + 3, 3, 3, now && !seq_rec ? T->bg : T->accent);   /* a chord */
    }
}

static void battery_icon(int32_t x, int32_t y);
static void draw_screen(void)
{
    const page_t *pg = &PAGES[ui.page];
    int r = ui.row[ui.page], i, line;
    char t[32], code[4];
    uint32_t now = plat_ms();

    /* the header */
    cv_rect(0, 0, 240, 36, T->hdr_bg);
    cv_rect(0, 35, 240, 1, T->hdr_line);
    if (learning) {
        cv_text(8, 3, &FONT_B, "PLAY A CHORD", T->hdr_name);
        cv_text(8, 20, &FONT_XS, "RELEASE: IT IS THE USER CHORD  -  REC: CANCEL", T->hdr_dim);
    } else if (ui.saving) {
        prog_code(SEB_FACTORY_COUNT + ui.save_slot, code);
        t[0] = 0;
        text_cat(t, "SAVE TO ");
        text_cat(t, code);
        text_cat(t, "?");
        cv_text(8, 3, &FONT_B, t, T->hdr_name);
        cv_text(8, 20, &FONT_XS, user_valid(ui.save_slot) ? "REPLACES A SOUND - SAVE: YES" : "EMPTY SLOT - SAVE: YES",
                T->hdr_dim);
    } else {
        if (now < ui.msg_until) {
            int32_t x = cv_text(8, 3, &FONT_B, ui.msg[0], T->hdr_code);
            cv_text(x + 8, 3, &FONT_B, ui.msg[1], T->hdr_name);
        } else {
            int32_t x;
            prog_code(ui.program, code);
            x = cv_text(8, 3, &FONT_B, code, T->hdr_code);
            prog_name(ui.program, t);
            if (ui.edited)
                text_cat(t, "*");
            cv_text(x + 8, 3, &FONT_B, t, T->hdr_name);
        }
        t[0] = 0;
        int_text(voices_now, t);
        text_cat(t, voices_now == 1 ? " VOICE" : " VOICES");
        if (arp_on || seq_playing || seq_rec) {
            char b[8];
            text_cat(t, "  ");
            if (use_ext()) {
                text_cat(t, "MIDI CLK");
            } else {
                int_text((int32_t)set.g[G_TEMPO], b);
                text_cat(t, b);
                text_cat(t, " BPM");
            }
        }
        cv_text(8, 20, &FONT_XS, t, T->hdr_dim);
        logo(131, 24, LOGO_SMALL, LOGO_SMALL_W, LOGO_SMALL_H, T->hdr_dim, T->hdr_bg);
        battery_icon(214, 7);
    }

    /* the tabs */
    for (i = 0; i < NPAGES; i++) {
        int32_t cx = 15 + i * 30;
        int on = i == ui.page;
        text_c(cx, 40, &FONT_XS, PAGES[i].tab, on ? T->strong : T->dim);
        if (on)
            cv_rect(cx - 12, 55, 24, 2, T->accent);
    }
    cv_rect(0, 58, 240, 1, T->hair);

    /* the row: its title, then four controls */
    cv_text(8, 62, &FONT_XS, pg->rows[r].title, T->strong);
    {
        char nn[12], q[6];
        nn[0] = 0;
        int_text(r + 1, nn);
        text_cat(nn, "/");
        int_text(pg->nrows, q);
        text_cat(nn, q);
        cv_text(232 - text_w(&FONT_XS, nn), 62, &FONT_XS, nn, T->dim);
    }
    for (i = 0; i < 4; i++) {
        int p = pg->rows[r].p[i];
        int32_t cx = 30 + i * 60;
        const seb_param_t *d;
        if (p < 0) {
            cv_rect(cx - 12, 112, 24, 1, T->hair);
            continue;
        }
        d = pdef(p);
        text_c(cx, 78, &FONT_XS, d->label, T->text);
        if (d->type == PT_FLOAT)
            knob(cx, 116, p);
        else if (d->type == PT_BOOL)
            toggle(cx, 118, pget(p) > 0.5f, p == P_BIN);
        else {
            seb_def_text(d, pget(p), t);
            choice_box(cx, 116, t);
        }
        seb_def_text(d, pget(p), t);
        if (text_w(&FONT_S, t) > 58)                /* a long name: the smaller face, inside its column */
            text_c(cx, 147, &FONT_XS, t, T->strong);
        else
            text_c(cx, 144, &FONT_S, t, T->strong);
    }
    cv_rect(0, 163, 240, 1, T->hair);

    /* below: the sequence on its row, else the page's other rows */
    if (ui.page == PG_ARP && r == ROW_SEQ) {
        steps_strip();
    } else if (on_chord_row()) {                /* the chord on C3, note by note */
        int notes[SEB_CHORD_MAX], nn = seb_chord_notes(&cur_chord, 48, notes), j;
        cv_text(8, 168, &FONT_T, cur_chord.type == CH_OFF ? "ONE NOTE A KEY" : "ON C3", T->dim);
        for (j = 0; j < nn && cur_chord.type != CH_OFF; j++) {
            int32_t x = 8 + j * 38;
            note_name(notes[j], t);
            cv_rect(x, 182, 34, 22, j == 0 ? T->accent : T->hair);
            cv_rect(x + 1, 183, 32, 20, T->bg);
            text_c(x + 17, 186, &FONT_XS, t, T->strong);
        }
        cv_text(8, 208, &FONT_T, "REC: LEARN YOUR OWN (USER)", T->dim);
    } else {
        line = 0;
        for (i = 0; i < pg->nrows && line < 4; i++) {
            int j;
            int32_t y = 168 + line * 12;
            if (i == r)
                continue;
            cv_text(8, y, &FONT_T, pg->rows[i].title, T->dim);
            for (j = 0; j < 4; j++) {
                int p = pg->rows[i].p[j];
                if (p < 0)
                    continue;
                seb_def_text(pdef(p), pget(p), t);
                cv_text(232 - (3 - j) * 34 - text_w(&FONT_T, t), y, &FONT_T, t, T->text);
            }
            line++;
        }
    }

    /* the footer */
    cv_rect(0, 220, 240, 1, T->hair);
    t[0] = 0;
    text_cat(t, "OCT ");
    text_cat(t, set.octave < 0 ? "-" : "+");
    int_text(set.octave < 0 ? -set.octave : set.octave, t + 5);
    cv_text(8, 225, &FONT_XS, t, T->dim);
    t[0] = 0;
    if (seq_rec) {
        char b[6];
        text_cat(t, "REC STEP ");
        int_text(rec_pos + 1, b);
        text_cat(t, b);
    } else if (seq_playing) {
        text_cat(t, "SEQ PLAY");
    } else if (arp_on) {
        text_cat(t, "ARP ");
        text_cat(t, ARP_MODES[(int)set.g[G_ARP_MODE]]);
    } else {
        seb_param_text(P_MODE, seb_get(P_MODE), t);
        text_cat(t, seb_get(P_BIN) > 0.5f ? " BIN" : "");
    }
    if (cur_chord.type != CH_OFF && !seq_rec) {
        text_cat(t, " ");
        text_cat(t, SEB_CHORD_NAMES[cur_chord.type]);
    }
    if (hold_on)
        text_cat(t, " HOLD");
    text_c(120, 225, &FONT_XS, t,
           seq_rec || seq_playing || arp_on || hold_on || cur_chord.type != CH_OFF ? T->accent : T->dim);
    t[0] = 0;
    text_cat(t, "CPU ");
    int_text((int32_t)plat_cpu_pct(), t + 4);
    text_cat(t, "%");
    if (xr_seen) {                              /* blocks late since the start (a crackle each): the guard's cue */
        char b[8];
        text_cat(t, " X");
        int_text((int32_t)(xr_seen > 999u ? 999u : xr_seen), b);
        text_cat(t, b);
    }
    cv_text(232 - text_w(&FONT_XS, t), 225, &FONT_XS, t,
            plat_cpu_pct() > 85u || (xr_at && now - xr_at < 3000u) ? T->accent : T->dim);
}

/* the battery, top right: three bars (the platform's 0 .. 3; none left: the accent), a bolt on USB power; nothing
 * before the first reading (and in the browser emulator) */
static void battery_icon(int32_t x, int32_t y)
{
    int b = plat_battery(), i;
    uint16_t c;
    if (b < 0)
        return;
    c = b == 0 ? T->accent : T->hdr_dim;
    cv_rect(x, y, 16, 1, c);                    /* the case, 16 x 9, and its tip */
    cv_rect(x, y + 8, 16, 1, c);
    cv_rect(x, y, 1, 9, c);
    cv_rect(x + 15, y, 1, 9, c);
    cv_rect(x + 16, y + 3, 2, 3, c);
    if (b == 4) {                               /* on USB: a bolt */
        static const uint8_t BOLT[5] = {0x18, 0x30, 0x7C, 0x18, 0x30};   /* 7 columns, 5 rows */
        for (i = 0; i < 35; i++)
            if (BOLT[i / 7] >> (6 - i % 7) & 1u)
                cv_pset(x + 4 + i % 7, y + 2 + i / 7, T->hdr_name);
        return;
    }
    for (i = 0; i < b && i < 3; i++)
        cv_rect(x + 2 + i * 4, y + 2, 3, 5, c);
}

static void draw(void)
{
    uint32_t b;
    for (b = 0; b < 3u; b++) {                  /* three bands of 80 rows: the pool keeps its room for the sound */
        cv_begin(240, 80, T->bg);
        cv_oy = -(int32_t)(b * 80u);
        cv_y0 = 0;
        cv_y1 = 80;
        draw_screen();
        cv_oy = 0;
        cv_blit(0, b * 80u);
    }
    ui.last_draw = plat_ms();
}

/* ---------------------------------------------------------------------------------------- the intro */
/* a terminal at power-up: a scan line drops, the wordmark's eight stripes slide in from either side (amber, then
 * white), a light runs across them, the maker and the unit are typed below, then it all goes dark */
#define INTRO_MS 3400u
#define I_BG RGB(0, 0, 0)
#define I_WHITE RGB(242, 240, 234)
#define I_AMBER RGB(255, 150, 54)
#define I_DIM RGB(120, 116, 110)
#define I_HAIR RGB(38, 36, 34)
#define I_X 8                                   /* the wordmark's place */
#define I_Y 86
#define I_STRIPES 8                             /* 5 rows each: 3 lit, 2 dark */

static float i_ease(float u)                    /* 0 .. 1, fast then gentle */
{
    u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
    u = 1.0f - u;
    return 1.0f - u * u * u;
}

static void intro_type(int32_t y, const felucca_font_t *f, const char *m, uint32_t t, uint32_t at, uint32_t ms,
                       uint16_t c, int cursor)
{
    char s[48];
    uint32_t n = t > at ? (t - at) / ms : 0u, i;
    if (t <= at)
        return;
    for (i = 0; i < n && m[i] && i < sizeof s - 1; i++)
        s[i] = m[i];
    s[i] = 0;
    {
        int32_t x = (240 - text_w(f, m)) / 2;
        cv_text(x, y, f, s, c);
        if (cursor && ((t / 140u) & 1u))
            cv_rect(x + text_w(f, s) + 1, y + 1, 4, 6, c);
    }
}

static void intro_scene(uint32_t t)
{
    float out = t > 3000u ? (float)(t - 3000u) / 400.0f : 0.0f;   /* the fade out at the end */
    float sweep = t > 1450u && t < 2150u ? -30.0f + 300.0f * (float)(t - 1450u) / 700.0f : -999.0f;
    int32_t k, i, j, bpr = (LOGO_IBM_W + 1) / 2;
    char id[9], s[48];
    /* the scan line, dropping to the wordmark */
    if (t < 420u) {
        int32_t y = (int32_t)(I_Y * t / 420u);
        cv_rect(0, y, 240, 1, mix565(I_AMBER, I_BG, (float)t / 420.0f));
        cv_rect(0, y - 1, 240, 1, mix565(I_AMBER, I_BG, 0.6f + (float)t / 1050.0f));
    }
    /* the rules above and below, opening from the middle */
    if (t > 900u) {
        int32_t w = (int32_t)(232.0f * i_ease((float)(t - 900u) / 500.0f));
        uint16_t c = mix565(I_HAIR, I_BG, out);
        cv_rect(120 - w / 2, I_Y - 12, w, 1, c);
        cv_rect(120 - w / 2, I_Y + LOGO_IBM_H + 9, w, 1, c);
    }
    /* the stripes */
    for (k = 0; k < I_STRIPES; k++) {
        uint32_t at = 300u + (uint32_t)k * 70u;
        float u, e;
        int32_t dx;
        if (t <= at)
            continue;
        u = (float)(t - at) / 520.0f;
        e = i_ease(u);
        dx = (int32_t)((1.0f - e) * 250.0f) * ((k & 1) ? 1 : -1);
        for (j = k * 5; j < k * 5 + 3; j++)
            for (i = 0; i < LOGO_IBM_W; i++) {
                uint32_t a = LOGO_IBM[j * bpr + i / 2];
                float d;
                uint16_t c;
                a = (i & 1) ? (a & 15u) : (a >> 4);
                if (!a)
                    continue;
                c = mix565(I_AMBER, I_WHITE, u > 1.0f ? 1.0f : u * u);   /* amber while it moves */
                d = (float)(I_X + i) - sweep;                            /* the light running across */
                if (d > -26.0f && d < 26.0f)
                    c = mix565(c, I_AMBER, 1.0f - (d < 0.0f ? -d : d) / 26.0f);
                c = mix565(c, I_BG, out);
                cv_pset(I_X + i + dx, I_Y + j, mix565(I_BG, c, (float)a / 15.0f));
            }
    }
    /* the corners: a place and a date; at the end, the invitation */
    if (t > 500u) {
        uint16_t c = mix565(I_DIM, I_BG, out);
        intro_type(16, &FONT_XS, "LOS ANGELES  -  NOVEMBER 2019", t, 500u, 20u, c, 0);
        if (t > 950u) {
            int32_t w = (int32_t)(120.0f * i_ease((float)(t - 950u) / 600.0f));
            cv_rect(120 - w / 2, 36, w, 1, mix565(I_HAIR, I_BG, out));
            cv_rect(120 - w / 2, 208, w, 1, mix565(I_HAIR, I_BG, out));
        }
    }
    if (t > 2700u && ((t / 300u) & 1u))
        text_c(120, 220, &FONT_XS, "PRESS ANY KEY", mix565(I_DIM, I_BG, out));
    /* above: the firmware; below: the maker, then the unit */
    if (t > 1250u) {
        s[0] = 0;
        text_cat(s, "SEBASTIAN OS");
        if (APP_VERSION[0] != 'D') {         /* a release: its number (DEV, the simulator's card: none) */
            text_cat(s, " ");
            text_cat(s, APP_VERSION);
        }
        intro_type(56, &FONT_T, s, t, 1250u, 24u, mix565(I_DIM, I_BG, out), 0);
    }
    intro_type(I_Y + LOGO_IBM_H + 20, &FONT_XS, "BRADBURY APARTMENTS INSTRUMENTS", t, 1500u, 22u,
               mix565(I_WHITE, I_BG, out), 0);
    plat_dev_name(id, plat_dev_id());
    s[0] = 0;
    text_cat(s, "UNIT ");
    text_cat(s, id);
    text_cat(s, " - 12 ENGINES - BINAURAL");
    intro_type(I_Y + LOGO_IBM_H + 36, &FONT_T, s, t, 2250u, 16u, mix565(I_AMBER, I_BG, out), 1);
}

static void intro_frame(uint32_t t)
{
    uint32_t b;
    for (b = 0; b < 3u; b++) {
        cv_begin(240, 80, I_BG);
        cv_oy = -(int32_t)(b * 80u);
        cv_y0 = 0;
        cv_y1 = 80;
        intro_scene(t);
        cv_oy = 0;
        cv_blit(0, b * 80u);
    }
}

void app_splash(void)                           /* the first frame of the intro: black */
{
    uint32_t b;
    for (b = 0; b < 3u; b++) {
        cv_begin(240, 80, I_BG);
        cv_blit(0, b * 80u);
    }
    lcd_sync();
}

void app_ui_init(void)
{
    touch_on(1);
    ui.intro = 1;
    ui.intro_t0 = plat_ms();
    ui.touched = 0;
}

/* the voices follow the CPU: a block late (an xrun: a crackle) or past 90 % of the render's budget, a voice less at
 * once; 8 s without one and under 70 %, one more every 3 s */
static void cpu_guard(void)
{
    uint32_t pct = plat_cpu_pct(), x = plat_xruns(), now = plat_ms();
    if (x != xr_seen) {
        xr_seen = x;
        xr_at = now ? now : 1u;
        if (ui.limit > 4) {
            ui.limit--;
            seb_voice_limit(ui.limit);
        }
        ui.cpu_hot = ui.cpu_cool = 0;
        ui.redraw = 1;
        return;
    }
    if (xr_at && now - xr_at < 8000u) {
        ui.cpu_cool = 0;
        return;
    }
    if (pct > 90u) {
        if (++ui.cpu_hot > 6 && ui.limit > 2) {
            ui.limit--;
            seb_voice_limit(ui.limit);
            ui.cpu_hot = 0;
        }
        ui.cpu_cool = 0;
    } else if (pct < 70u) {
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
    static int8_t last_step = -2, last_rec = -2;
    static uint8_t last_learning;
    uint32_t now = plat_ms();
    input();
    cpu_guard();
    if (ann_on())
        ann_tick(now);
    if (ui.intro) {                             /* any key, button or knob: straight to the panel */
        uint32_t t = now - ui.intro_t0;
        if (ui.touched || t >= INTRO_MS) {
            ui.intro = 0;
            ui.redraw = 1;
            ui.last_draw = 0;
        } else {
            intro_frame(t);
            return;
        }
    }
    if (ui.sys_save_at && (int32_t)(now - ui.sys_save_at) >= 0) {   /* the theme or the clock speed: kept */
        ui.sys_save_at = 0;
        settings_save();
    }
    if (voices_now != last_voices) {
        last_voices = voices_now;
        ui.redraw = 1;
    }
    if (learning != last_learning) {            /* a chord learnt (or not): its notes on the screen */
        last_learning = learning;
        ui.redraw = 1;
    }
    if (seq_pos_shown != last_step || rec_pos != last_rec) {
        last_step = seq_pos_shown;
        last_rec = rec_pos;
        ui.redraw = 1;
    }
    if (ui.msg_until && now >= ui.msg_until && msg_shown != ui.msg_until) {
        msg_shown = ui.msg_until;
        ui.redraw = 1;
    }
    if (now - last_cpu_draw > 1000u) {
        last_cpu_draw = now;
        ui.redraw = 1;
    }
    if (ui.redraw && now - ui.last_draw >= 33u) {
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
    else if (!strcmp(what, "user0"))
        *got = user_valid(0);
    else if (!strcmp(what, "arp"))
        *got = arp_on;
    else if (!strcmp(what, "seq_playing"))
        *got = seq_playing;
    else if (!strcmp(what, "seq_rec"))
        *got = seq_rec;
    else if (!strcmp(what, "rec_pos"))
        *got = rec_pos;
    else if (!strcmp(what, "seq_len"))
        *got = (int)set.g[G_SEQ_LEN];
    else if (!strcmp(what, "midi_ch"))
        *got = (int)midi_ch;
    else if (!strcmp(what, "theme"))
        *got = (int)set.g[G_THEME];
    else if (!strcmp(what, "intro"))
        *got = ui.intro;
    else if (!strcmp(what, "chord"))
        *got = cur_chord.type;
    else if (!strcmp(what, "chord_n"))
        *got = cur_chord.n;
    else if (!strcmp(what, "learning"))
        *got = learning;
    else
        return 0;
    return 1;
}
#endif
