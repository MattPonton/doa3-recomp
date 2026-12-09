/* DOA2 Ultimate's Prairie as DOA3 stage 0x5B (prairie.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/PRAIRIE_PORT.md. */
#ifndef DOA3_PRAIRIE_H
#define DOA3_PRAIRIE_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* Prairie: DOA2U 0x1F as DOA3 0x5B (D2S_PRAIRIE) */
int  pr_boot(void);
void pr_draw(int live);
int  pr_surface(float x, float z);

#endif
