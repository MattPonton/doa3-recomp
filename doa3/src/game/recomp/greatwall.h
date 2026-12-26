/* DOA2 Ultimate's Great Wall as DOA3 stage 0x5C (greatwall.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/GREATWALL_PORT.md. */
#ifndef DOA3_GREATWALL_H
#define DOA3_GREATWALL_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* Great Wall: DOA2U 0x35 as DOA3 0x5C (D2S_GREATWALL) */
int  gw_boot(void);
void gw_draw(int live);
void gw_late(void);                               /* extra effect 5: the lens flare */
int  gw_surface(float x, float z);
void gw_event(int f, int kind, int wall2u);
void gw_replay(uint8_t *b, int play);

#endif
