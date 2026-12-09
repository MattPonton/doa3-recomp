/* DOA2 Ultimate's Aquarium (DOA2U stage 0x36) as DOA3 stage 0x4E (aquarium.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/AQUARIUM_PORT.md. */
#ifndef DOA3_AQUARIUM_H
#define DOA3_AQUARIUM_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
int  aq_boot(void);                 /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void aq_draw(int live);             /* the stage's frame inside DrawCurrentStage */
int  aq_surface(float x, float z);  /* DOA2U's footstep surface (StageSurfaceSE_*) */
/* for the core's k_g row (not wired yet: docs/AQUARIUM_PORT.md, core changes) */
int  aq_splat_pick(int f);          /* GuestStage.splat_pick: 0x1AB / 0x1AC / 0x1AD by the hit's place */
void aq_late(void);                 /* GuestStage.late: the depth-only occluder (extra effect 1) */
void aq_replay(uint8_t *bytes, int play);   /* GuestStage.replay: the wall hits (cable kicks) per replay frame */

#endif
