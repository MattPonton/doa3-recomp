/* DOA2 Ultimate's White Storm as DOA3 stages 0x64 / 0x65 (whitestorm.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/WHITESTORM_PORT.md. */
#ifndef DOA3_WHITESTORM_H
#define DOA3_WHITESTORM_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* the upper tier: DOA2U 0x00 as DOA3 0x64 (D2S_WHITESTORM) */
int  ws_boot(void);
void ws_draw(int live);
int  ws_surface(float x, float z);
/* the lower tier: DOA2U 0x03 as DOA3 0x65 (D2S_WHITESTORM_LOWER) */
int  ws2_boot(void);
void ws2_draw(int live);
int  ws2_surface(float x, float z);

#endif
