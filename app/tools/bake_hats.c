/* SPDX-License-Identifier: MPL-2.0 */
/* The three cymbals, struck once and written as tables for the flash (no RAM, no wait at power-on).
 *   cc -O2 -ffp-contract=off -Ibase/include app/tools/bake_hats.c -o /tmp/bake && /tmp/bake > app/hats_data.h */
#include <stdio.h>
#include "../../dsp/mt_drums.h"
static int16_t t[2 * MT_HAT_LEN];
int main(void)
{
    mt_hat_t h;
    int s, i;
    printf("/* made by tools/bake_hats.c from mt_hat_init: DENSE, METAL, SOFT */\nstatic const int16_t HAT_TAB[%d][%d] = {\n", MT_HAT_STYLES, 2 * MT_HAT_LEN);
    for (s = 0; s < MT_HAT_STYLES; s++) {
        mt_hat_init(&h, t, s);
        printf("{");
        for (i = 0; i < 2 * MT_HAT_LEN; i++) printf("%d,%s", t[i], i % 24 == 23 ? "\n" : "");
        printf("},\n");
    }
    printf("};\n");
    return 0;
}
