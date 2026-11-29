/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-DRM: the app's half of the contract with fm1-base (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PO-DRM"
#define APP_SPLASH_RGB RGB(255, 96, 32)
#define APP_BLOCK 128u                   /* frames per audio block: 2.9 ms at 44.1 kHz (a drum machine's latency) */
#define FM1B_ERASE_SLICED 1              /* a flash erase in ~1 ms windows, the sound and the lights on between them */
#define APP_STATS_QUIET                  /* the debug stats (fm1.toml debug_stats) written while stopped */

/* the store: the device's settings (the HOME theme), and the panel calibration (the platform's); the projects and
 * kits live in the data area (store.c) */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator's checks (host/plat_host.c "expect") */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
