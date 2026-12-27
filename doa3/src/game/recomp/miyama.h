/* DOA2 Ultimate's Miyama (DOA2U stage 0x12) as DOA3 stage 0x55 (miyama.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/MIYAMA_PORT.md. */
#ifndef DOA3_MIYAMA_H
#define DOA3_MIYAMA_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
int  mi_boot(void);                 /* at d2s_names_init: tables and allocations; 0 = the stage is off */
void mi_draw(int live);             /* the stage's frame inside DrawCurrentStage */
int  mi_surface(float x, float z);  /* DOA2U's footstep surface (StageSurfaceSE_*) */
/* For k_g fields the shared-core pass left NULL (MIYAMA_PORT.md, "Core
 * changes"): wire them as GuestStage.fog, .late, .event and .replay. */
const uint32_t *mi_fog(void);       /* the animated fog (MiyamaDark_AnimateLightsAndFog 0x1D5550) */
void mi_late(void);                 /* extra effect 5: DOA2U's post glow after the fighters */
void mi_event(int f, int kind, int wall2u);   /* the rope's impacts (0x1D5210) */
void mi_replay(uint8_t *bytes, int play);     /* the rope's impact slots (ReplayData +0x44..0x46) */

/* The seasons: one DOA3 id, host-side variants ordered top-to-bottom for
 * Stage Select (Spring/Summer -> Autumn default [UP + DOWN] -> Winter [UP only]),
 * matching DOA3's 3-variant layout. MI_DARK (boss storm) stays ported in
 * miyama.c but is excluded from Stage Select and Random picks. */
enum { MI_DARK, MI_SPRING, MI_FALL, MI_WINTER, MI_SEASONS };
int  mi_season(void);                      /* the season drawn now */
int  mi_season_ported(int season);         /* 1 when miyama.c has its code */
unsigned mi_season_doa2u_id(int season);   /* DOA2U's id: 0x12, 0x3F, 0x40, 0x41 (rows, SEs, rooms, wind) */
const char *mi_season_name(int season);
void mi_set_season(int season);            /* the core, before a load: the season whose files it serves */

#endif
