/* DOA2 Ultimate's Crimson as DOA3 stages 0x5E / 0x5F (crimson.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/CRIMSON_PORT.md. */
#ifndef DOA3_CRIMSON_H
#define DOA3_CRIMSON_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* the top: DOA2U 0x08 as DOA3 0x5E (D2S_CRIMSON) */
int  cr_boot(void);                         /* tables, the tier pair's D2STiers; 0 = off */
void cr_draw(int live);                     /* CrimsonTop_UpdateAndDraw 0x1BB620 */
int  cr_surface(float x, float z);          /* StageSurfaceSE_CrimsonTop 0x1B0C40 */
const uint32_t *cr_fighter_lights(int win); /* CrimsonTop_ApplyAreaFighterLights 0x1BA180 */
void cr_late(void);                         /* extra effect 5: the lens flare (0x1B8DA0) */
void cr_event(int f, int kind, int wall2u); /* CrimsonTop_HandleWallSplatEvent 0x1BA360 + the slams (0x1BA800) */
void cr_replay(uint8_t *bytes, int play);   /* ReplayData +0x44 (south, rail, pair, platforms, objects) */
/* the lower stage: DOA2U 0x21 as DOA3 0x5F (D2S_CRIMSON_LOWER) */
int  cr2_boot(void);
void cr2_draw(int live);                    /* CrimsonLower_UpdateAndDraw 0x1C6130 */
int  cr2_surface(float x, float z);         /* StageSurfaceSE_None */
extern const D2SProps cr2_props;            /* the pole (0x70E738) */
void cr2_late(void);                        /* extra effect 5: the lens flare (0x1BDE00) */
void cr2_event(int f, int kind, int wall2u);/* CrimsonLower_HandleWallSplatEvent 0x1C48E0 */
int  cr2_head_hit(int f);                   /* CrimsonLower_HandleHeadHit 0x1C1050 */
void cr2_replay(uint8_t *bytes, int play);

#endif
