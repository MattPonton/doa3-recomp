/* DOA2 Ultimate's Ray House (DOA2U stage 0x33) as DOA3 stage 0x56 (rayhouse.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/RAYHOUSE_PORT.md. */
#ifndef DOA3_RAYHOUSE_H
#define DOA3_RAYHOUSE_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
int  rh_boot(void);                 /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void rh_draw(int live);             /* the stage's frame inside DrawCurrentStage */
int  rh_surface(float x, float z);  /* DOA2U's footstep surface (StageSurfaceSE_*) */
const uint32_t *rh_fog(void);                  /* the fog with the light show's colour blend */
const uint32_t *rh_fighter_lights(int win);    /* lights 1 / 2 from the nearest wall points */
void rh_late(void);                            /* extra effects 1, 3, 5 after the scene */
void rh_event(int f, int kind, int wall2u);    /* the wall breaks' triggers */
void rh_replay(uint8_t *b, int play);          /* the light show and breaks in the KO replay */

#endif
