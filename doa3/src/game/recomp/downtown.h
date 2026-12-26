/* DOA2 Ultimate's Downtown (DOA2U stage 0x37) as DOA3 stage 0x53 (downtown.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/DOWNTOWN_PORT.md. */
#ifndef DOA3_DOWNTOWN_H
#define DOA3_DOWNTOWN_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
int  dt_boot(void);                 /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void dt_draw(int live);             /* the stage's frame inside DrawCurrentStage */
int  dt_surface(float x, float z);  /* DOA2U's footstep surface (GetStageSurfaceType 0x14A4C0: 0) */
/* GuestStage.event: Downtown_OnStageEvent 0x1928C0 (slams break the floor
 * panels; wall slams / splats on DOA2U wall types 0x1F / 0x20 break the shop
 * windows and wobble the fences) */
void dt_event(int f, int kind, int wall2u);
/* GuestStage.height: SampleHeight 0x146E90's Downtown branch (the floor
 * panels' own grounds, Downtown_PatchPanelHeight 0x1466D0 and
 * Downtown_BlendPanelSeams 0x146BF0) */
int  dt_height(float x, float z, float *y);
/* GuestStage.replay: the replay word (DOA2U ReplayData +0x44), the moving
 * scenery, the fences and the last panel / window break's seed and age,
 * D2S_REPLAY_BYTES a frame (play 0: written after the frame's update; play 1:
 * the played record, put in at the next draw; layout: downtown.c) */
void dt_replay(uint8_t *bytes, int play);

#endif
