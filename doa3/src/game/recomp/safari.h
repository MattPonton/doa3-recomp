/* DOA2 Ultimate's Safari as DOA3 stage 0x5A (safari.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/SAFARI_PORT.md. */
#ifndef DOA3_SAFARI_H
#define DOA3_SAFARI_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* Safari: DOA2U 0x34 as DOA3 0x5A (D2S_SAFARI) */
int  sf_boot(void);
void sf_draw(int live);
int  sf_surface(float x, float z);
void sf_late(void);                               /* extra effect slots 1 / 5: after the fighters */
void sf_event(int f, int kind, int wall2u);       /* DOA2U 0x14A380 -> Safari_HandleStageEvent */
void sf_replay(uint8_t *bytes, int play);         /* D2S_REPLAY_BYTES a frame */
extern const D2SProps sf_props;                   /* 0x78D668: 3 props */

#endif
