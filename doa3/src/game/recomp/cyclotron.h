/* DOA2 Ultimate's Cyclotron (DOA2U stage 0x38) as DOA3 stage 0x51 (cyclotron.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/CYCLOTRON_PORT.md. */
#ifndef DOA3_CYCLOTRON_H
#define DOA3_CYCLOTRON_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
int  cy_boot(void);                 /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void cy_draw(int live);             /* the stage's frame inside DrawCurrentStage */
int  cy_surface(float x, float z);  /* DOA2U's footstep surface (StageSurfaceSE_*) */
/* Still to be wired in d2s.c's row (CYCLOTRON_PORT.md, "core changes"):
 * GuestStage.late and .replay. */
void cy_late(void);                           /* extra effect 5 (0x23F0B0): wall lightning, sparks, flashes, glow, gate shimmer */
void cy_replay(uint8_t *bytes, int play);     /* the wall-event state (ReplayData +0x44..+0x4A, 7 bytes) */

#endif
