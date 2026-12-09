/* DOA2 Ultimate's Opera as DOA3 stages 0x66 / 0x67 (opera.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/OPERA_PORT.md. */
#ifndef DOA3_OPERA_H
#define DOA3_OPERA_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* Burning Opera: DOA2U 0x0A as DOA3 0x66 (D2S_OPERA_BURNING) */
int  op_boot(void);
void op_draw(int live);
int  op_surface(float x, float z);
/* Opera (not burning): DOA2U 0x0B as DOA3 0x67 (D2S_OPERA_PLAIN) */
int  op2_boot(void);
void op2_draw(int live);
int  op2_surface(float x, float z);

#endif
