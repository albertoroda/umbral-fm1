/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL: a melodic techno groovebox for the FM-1. The app's half of the contract with fm1-base. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "UMBRAL"
#define APP_SPLASH                       /* splash.h: the first screen */
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms */
#define FM1B_UAC_DEEP 1                  /* the USB audio input a block more in hand: a render takes most of its time here, and with ten
                                          * channels a shorter ring drops one block in five */
#define APP_FONT_CACHE 6144u             /* the glyphs drawn lately, unpacked (fm1.toml font_pack) */
#define APP_TOUCH                        /* the lead's velocity (lib/touch.h) */

enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_TUNE, OBJ_DUSK, OBJ_NOBJ };   /* (OBJ_TUNE: UMBRAL's lead, once one is recorded; OBJ_DUSK: that bank) */
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xDA000u}

void app_splash(void);
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
int app_file_busy(void);
void app_file_changed(uint32_t obj);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
