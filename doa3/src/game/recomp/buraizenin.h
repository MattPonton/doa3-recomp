/* DOA2 Ultimate's Burai Zenin (DOA2U stage 0x29) as DOA3 stage 0x50 (buraizenin.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/BURAIZENIN_PORT.md. */
#ifndef DOA3_BURAIZENIN_H
#define DOA3_BURAIZENIN_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
int  bz_boot(void);                 /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void bz_draw(int live);             /* the stage's frame inside DrawCurrentStage */
int  bz_surface(float x, float z);  /* DOA2U's footstep surface (StageSurfaceSE_*) */
/* for the core's k_g row (not wired yet: docs/BURAIZENIN_PORT.md, core changes) */
void bz_late(void);                           /* GuestStage.late: slots 1 / 5 after the frame's last list */
const uint32_t *bz_fighter_lights(int win);   /* GuestStage.fighter_lights: DOA2U's rows blended by the lightning */

#endif
