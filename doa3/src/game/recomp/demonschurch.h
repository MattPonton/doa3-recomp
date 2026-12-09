/* DOA2 Ultimate's Demon's Church as DOA3 stages 0x60 / 0x61 (demonschurch.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/DEMONSCHURCH_PORT.md. */
#ifndef DOA3_DEMONSCHURCH_H
#define DOA3_DEMONSCHURCH_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* the upper tier: DOA2U 0x0C as DOA3 0x60 (D2S_DEMONSCHURCH) */
int  dc_boot(void);
void dc_draw(int live);
int  dc_surface(float x, float z);
void dc_late(void);                              /* extra effects 1 / 3 / 5 */
void dc_event(int f, int kind, int wall2u);      /* the rail hit, the bell's throw */
void dc_replay(uint8_t *bytes, int play);
/* the lower tier: DOA2U 0x0D as DOA3 0x61 (D2S_DEMONSCHURCH_LOWER) */
int  dc2_boot(void);
void dc2_draw(int live);
int  dc2_surface(float x, float z);
void dc2_late(void);
void dc2_event(int f, int kind, int wall2u);
void dc2_replay(uint8_t *bytes, int play);
const uint32_t *dc2_fog(void);
const uint32_t *dc2_fighter_lights(int win);
extern const D2SProps dc2_props;                 /* the 4 pews (DOA2U's system A) */

/* For the shared core (docs/DEMONSCHURCH_PORT.md, "Core changes needed"):
 * DOA2U's keep rule for state 4 on the upper (0x107B60: no fighter in the
 * win pose, the companion loaded, wall distance <= 3), for an 0xA8B10 edit
 * as Koku An's nk_fall_kept; 1 keep, 0 drop, -1 not this stage. */
int  dc_fall_kept(int f);
/* DOA2U's reverb room now (40 / 41 during the fall on the lower, 0 none) */
int  dc_room(void);

#endif
