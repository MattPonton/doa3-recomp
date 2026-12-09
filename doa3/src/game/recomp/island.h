/* DOA2 Ultimate's Island (DOA2U stage 0x31) as DOA3 stage 0x54 (island.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/ISLAND_PORT.md. */
#ifndef DOA3_ISLAND_H
#define DOA3_ISLAND_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
int  isl_boot(void);                 /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void isl_draw(int live);             /* the stage's frame inside DrawCurrentStage */
int  isl_surface(float x, float z);  /* DOA2U's footstep surface (StageSurfaceSE_*) */
/* For the core's row (d2s.c k_g), not wired yet (docs/ISLAND_PORT.md): */
extern const D2SProps isl_props;     /* the 6 palm trunks (DOA2U Island's props) */
void isl_late(void);                 /* extra effect 5: the lens flare, after the scene */
int  isl_head_hit(int f);            /* a falling coconut on fighter f's head (DOA2U 0x16BC10) */
void isl_replay(uint8_t *bytes, int play);   /* the coconuts in the replay (0x16B530) */

#endif
