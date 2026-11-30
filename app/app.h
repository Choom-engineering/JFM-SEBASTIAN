/* Sebastian FM-1 — the app's half of the contract with fm1-base (device/unity.c, host/plat_host.c) */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "SEBASTIAN"
#define APP_SPLASH_RGB RGB(233, 234, 236)
#define APP_SPLASH                              /* our own boot screen: the wordmark (app_splash) */
#define APP_BLOCK 256u                          /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_TOUCH                               /* velocity and pressure from the keys (lib/touch.h) */
#define APP_CANVAS_PX (240u * 80u)              /* the screen drawn in three bands: room in the pool for the sound */
#define APP_CPU_396                             /* 360 or 396 MHz, the player's choice, at each start (app_cpu_396) */
int app_cpu_396(void);
#define APP_BLE_AT_BOOT (!seb_ble_off())        /* Bluetooth MIDI at power-on unless switched off (REC held) */
int seb_ble_off(void);

/* the store: the settings (with the sound being edited), the panel calibration and Bluetooth (the platform's), the
 * 64 user presets in four banks */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_USER, OBJ_USER2, OBJ_USER3, OBJ_USER4, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xD8000u, 0xD0000u, 0xD2000u, 0xD4000u}

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);
void app_splash(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator's checks (host/plat_host.c "expect") */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
