/* DOA2 Ultimate's Shrine as DOA3 stage 0x59 (shrine.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/SHRINE_PORT.md. */
#ifndef DOA3_SHRINE_H
#define DOA3_SHRINE_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* Shrine: DOA2U 0x32 as DOA3 0x59 (D2S_SHRINE) */
int  shr_boot(void);
void shr_draw(int live);
int  shr_surface(float x, float z);
void shr_late(void);                               /* the river's reflection and water, the glow */
void shr_replay(uint8_t *bytes, int play);         /* the stage's bytes in the replay */
int  shr_height(float x, float z, float *y);       /* 0xDBE20: area 0's plaza while area 1 is loaded */

#endif
