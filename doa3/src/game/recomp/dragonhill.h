/* DOA2 Ultimate's Dragon Hill as DOA3 stages 0x62 / 0x63 (dragonhill.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/DRAGONHILL_PORT.md. */
#ifndef DOA3_DRAGONHILL_H
#define DOA3_DRAGONHILL_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* the upper tier: DOA2U 0x15 as DOA3 0x62 (D2S_DRAGONHILL) */
int  dh_boot(void);
void dh_draw(int live);
int  dh_surface(float x, float z);
void dh_late(void);                          /* extra slot 5: the lens flare */
void dh_event(int f, int kind, int wall2u);  /* HandleDragonHillUpperWallEvent 0x200530 */
void dh_replay(uint8_t *bytes, int play);
/* FindNearestDragonHillTransitionPoint 0x202F90's other point: the other
 * fighter's jump start for the faller (1 with xyz set). For the core's
 * jump anchors (docs/DRAGONHILL_PORT.md, "Core changes needed"). */
int  dh_jump_start(int faller, float *xyz);
/* the lower tier: DOA2U 0x1E as DOA3 0x63 (D2S_DRAGONHILL_LOWER) */
int  dh2_boot(void);
void dh2_draw(int live);
int  dh2_surface(float x, float z);
void dh2_late(void);                         /* extra slot 5: ApplyStageGlow */
void dh2_event(int f, int kind, int wall2u); /* HandleDragonHillLowerWallEvent 0x20C090 */
void dh2_replay(uint8_t *bytes, int play);

#endif
