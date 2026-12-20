/* DOA2 Ultimate's Aerial Gardens as DOA3 stages 0x68 / 0x69 / 0x6A / 0x6B (aerialgardens.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/AERIALGARDENS_PORT.md. */
#ifndef DOA3_AERIALGARDENS_H
#define DOA3_AERIALGARDENS_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* the upper stage by day: DOA2U 0x0F as DOA3 0x68 (D2S_AERIAL_DAY) */
int  ag_boot(void);
void ag_draw(int live);
int  ag_surface(float x, float z);
extern const D2SProps ag_props;                 /* the 2 colliders (0x14FDB0) */
const uint32_t *ag_fighter_lights(int win);     /* 0x14E3F0's tables by area */
void ag_event(int f, int kind, int wall2u);     /* a fall over the ring's railing breaks it (0x1536D0) */
void ag_replay(uint8_t *bytes, int play);       /* the railing (ReplayData +0x44 / +0x45) */
/* the lower stage by day: DOA2U 0x10 as DOA3 0x69 (D2S_AERIAL_DAY_LOWER) */
int  ag2_boot(void);
void ag2_draw(int live);
int  ag2_surface(float x, float z);
void ag2_event(int f, int kind, int wall2u);    /* the basin's ropes (0x15E010), the balcony (0x15FCE0) */
void ag2_replay(uint8_t *bytes, int play);      /* the balcony, ropes and pots (ReplayData +0x48 / +0x4C / +0x50) */
/* the upper stage by night: DOA2U 0x01 as DOA3 0x6A (D2S_AERIAL_NIGHT) */
int  agn_boot(void);
void agn_draw(int live);
int  agn_surface(float x, float z);
/* the lower stage by night: DOA2U 0x1A as DOA3 0x6B (D2S_AERIAL_NIGHT_LOWER) */
int  agn2_boot(void);
void agn2_draw(int live);
int  agn2_surface(float x, float z);

#endif
