/* DOA2 Ultimate's Danger Zone (DOA2U stage 0x09) as DOA3 stage 0x52 (dangerzone.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/DANGERZONE_PORT.md. */
#ifndef DOA3_DANGERZONE_H
#define DOA3_DANGERZONE_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
int  dz_boot(void);                 /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void dz_draw(int live);             /* the stage's frame inside DrawCurrentStage */
int  dz_surface(float x, float z);  /* DOA2U's footstep surface (StageSurfaceSE_*) */
/* For k_g's fog / fighter_lights / late / replay fields (not wired yet:
 * dz_draw draws the late effects itself until dz_late is called). */
const uint32_t *dz_fog(void);                 /* the fog now (8 dwords), NULL: the table's */
const uint32_t *dz_fighter_lights(int win);   /* the fighters' 4 descs (22 dwords each) */
void dz_late(void);                           /* extra effects 3 and 5: panel lights, explosion, lens flare */
void dz_replay(uint8_t *bytes, int play);     /* D2S_REPLAY_BYTES a frame */

#endif
