/* Sebastian FM-1 — presets: the factory ten, and user presets packed for the store */
#pragma once
#include <stdint.h>
#include "seb_params.h"

#define SEB_FACTORY_COUNT 20
#define SEB_USER_COUNT 64                       /* four banks of 16 */
#define SEB_BANK_SIZE 16
#define SEB_PRESET_SLOTS 64                     /* room for parameters added later */
#define SEB_PRESET_MAGIC 0x5345u                /* "SE" */

typedef struct {
    uint16_t magic, count;                      /* count: the parameters stored (P_COUNT when saved) */
    uint16_t v[SEB_PRESET_SLOTS];               /* each parameter's 0..1 position, 0..65535 */
} seb_preset_t;                                 /* 132 bytes */

/* a sound's chord: one key plays it, transposed; part of each sound (factory and user) */
enum { CH_OFF, CH_5TH, CH_OCT5, CH_SUS2, CH_SUS4, CH_MAJ, CH_MIN, CH_MAJ7, CH_MIN7, CH_MIN9, CH_ADD9, CH_VANGELIS,
       CH_USER, CH_VANGEL2, CH_OCT, CH_COUNT };   /* (numbers kept: saved sounds hold them; the screen's order is below) */
extern const uint8_t SEB_CHORD_ORDER[CH_COUNT];
#define SEB_CHORD_MAX 6
typedef struct {
    uint8_t type, strum;                        /* strum: ms between the chord's notes, 0..100 */
    uint8_t n;                                  /* the user chord: n intervals from its lowest note */
    uint8_t arp;                                /* the sound's arpeggio: bit 7 set, bit 6 on, 5..3 rate, 2..0 mode
                                                 * (0: the sound has none of its own: the arpeggiator is left as it is) */
    int8_t iv[SEB_CHORD_MAX];
    uint8_t arp_gate, arp_oct;                  /* % and octaves */
} seb_chord_t;                                  /* 12 bytes, as in 0.3.0 (its arp bytes were 0) */
#define SEB_ARP_SET 0x80u
#define SEB_ARP_ON 0x40u
extern const char *const SEB_CHORD_NAMES[CH_COUNT];
/* the chord's notes for a key: out[0..return), root first */
int seb_chord_notes(const seb_chord_t *c, int root, int *out);

const char *seb_factory_name(int i);
void seb_factory_load(int i, seb_chord_t *chord);   /* the sound, and its chord */
void seb_preset_pack(seb_preset_t *pr);         /* the current sound */
int seb_preset_unpack(const seb_preset_t *pr);  /* 0: loaded; -1: an empty or foreign slot */
