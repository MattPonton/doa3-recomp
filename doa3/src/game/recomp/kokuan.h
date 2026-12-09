/* rollback.480: DOA2 Ultimate's Koku An as DOA3 stage 0x57 (kokuan.c).
 * What every imported stage shares is d2s.h's. */
#ifndef DOA3_KOKUAN_H
#define DOA3_KOKUAN_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c). */
int  nk_boot(void);                /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void nk_draw(int live);            /* the stage's frame inside DrawCurrentStage */
int  nk_surface(float x, float z); /* StageSurfaceSE_KokuAn (0x1EE500) */
const uint32_t *nk_fog(void);      /* the fog of the current area (UpdateAndDraw) */
extern const D2SProps nk_props;     /* the snowman and two lantern posts */
const uint32_t *nk_fighter_lights(int win);
void nk_late(void);                 /* DrawKokuAnParticles (extra effect 3): after the fighters */   /* the fighters' lights of the current area */


/* The fall from the walkway (kokuan.c; hooks in recomp_manual.c). */
int  nk_fall_allowed(void);        /* 0xABAE0: the walkway's 0x18 walls may give the fall now */
int  nk_fall_reactions(void);      /* StartWallSplatReactions 0xA7990: 1 = run it as Lorelei's */
int  nk_transition_active(void);   /* Koku An's courtyard after the fall: 0xA6F80 / 0xA2AF0 as DOA2U's */
void nk_jump_anchor(void);         /* 0xA6F80: the jumper's start (DOA2U 0x1E92C0) into 0x9B26C4 */
int  nk_tier_switch(void);         /* 0xA8510: the switch to the courtyard; 1 = done */
int  nk_fall_camera(uint32_t cam); /* 0x21DD0 (camera state 6): DOA2U's fall shots; 1 = handled */
/* gen hand edits (recomp_0002.c) for DOA2U's walkway rules */
int  nk_fall_band(uint32_t f);     /* DetectStageFall 0xA77B0: DOA2U 0x1019F0, 1 = no stage fall yet (near the wall) */
int  nk_fall_kept(uint32_t f);     /* 0xA8B10: DOA2U 0x107B60, the over-the-wall fall kept (1) or a splat (0); -1 not the walkway */
int  nk_stage_fall_throw_off(void);/* 0xA96A0: DOA2U 0x104310, no stage-fall throws on the walkway */

#endif
