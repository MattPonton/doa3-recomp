/* DOA2 Ultimate's Biolab (DOA2U stage 0x18) as DOA3 stage 0x4F (biolab.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/BIOLAB_PORT.md. */
#ifndef DOA3_BIOLAB_H
#define DOA3_BIOLAB_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
int  bl_boot(void);                 /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void bl_draw(int live);             /* the stage's frame inside DrawCurrentStage */
int  bl_surface(float x, float z);  /* DOA2U's footstep surface (StageSurfaceSE_Biolab 0x16FF00) */
/* Entry points the k_g row does not name yet (BIOLAB_PORT.md, "Core
 * needs"); each works without it (bl_draw polls the fighters' state edges
 * itself until bl_event is called once). */
void bl_event(int f, int kind, int wall2u);        /* GuestStage.event */
void bl_replay(uint8_t *bytes, int play);          /* GuestStage.replay */
const uint32_t *bl_fog(void);                      /* GuestStage.fog: the fog flashes' fog */

#endif
