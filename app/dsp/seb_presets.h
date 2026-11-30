/* Sebastian FM-1 — presets: the factory ten, and user presets packed for the store */
#pragma once
#include <stdint.h>
#include "seb_params.h"

#define SEB_FACTORY_COUNT 11
#define SEB_USER_COUNT 16
#define SEB_PRESET_SLOTS 64                     /* room for parameters added later */
#define SEB_PRESET_MAGIC 0x5345u                /* "SE" */

typedef struct {
    uint16_t magic, count;                      /* count: the parameters stored (P_COUNT when saved) */
    uint16_t v[SEB_PRESET_SLOTS];               /* each parameter's 0..1 position, 0..65535 */
} seb_preset_t;                                 /* 132 bytes */

const char *seb_factory_name(int i);
void seb_factory_load(int i);
void seb_preset_pack(seb_preset_t *pr);         /* the current sound */
int seb_preset_unpack(const seb_preset_t *pr);  /* 0: loaded; -1: an empty or foreign slot */
