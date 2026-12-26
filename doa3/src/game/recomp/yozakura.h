/* rollback.480: DOA2 Ultimate's Yozakura as DOA3 stage 0x58 (yozakura.c).
 * What every imported stage shares is d2s.h's. */
#ifndef DOA3_YOZAKURA_H
#define DOA3_YOZAKURA_H

#include <stdint.h>

/* The core's entry points (d2s.c). */
int  yoz_boot(void);               /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void yoz_draw(int live);           /* the stage's frame inside DrawCurrentStage */
int  yoz_surface(float x, float z);   /* StageSurfaceSE_Yozakura (0x1E6D30) */
void yoz_replay(uint8_t *bytes, int play);   /* D2S_REPLAY_BYTES a frame: the blossom shower */

/* The override hooks (recomp_manual.c). */
void yoz_fx_flush(void);       /* after the frame's opaque render list (0x180730): the effects list */
/* Its props for DOA3's stage props (d2s.c): the two cherry trees. */
#include "d2s.h"
extern const D2SProps yoz_props;

#endif
