/* DOA2 Ultimate's Suspension Bridge as DOA3 stage 0x5D (suspbridge.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/SUSPENSIONBRIDGE_PORT.md. */
#ifndef DOA3_SUSPBRIDGE_H
#define DOA3_SUSPBRIDGE_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* Suspension Bridge: DOA2U 0x39 as DOA3 0x5D (D2S_SUSPBRIDGE) */
int  sb_boot(void);
void sb_draw(int live);
int  sb_surface(float x, float z);
extern const D2SProps sb_props;
const uint32_t *sb_fighter_lights(int win);
void sb_late(void);
void sb_event(int f, int kind, int wall2u);
void sb_replay(uint8_t *bytes, int play);
int  sb_height(float x, float z, float *y);

#endif
