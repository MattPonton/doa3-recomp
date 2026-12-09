/* DOA2 Ultimate's Prairie: the stage's own code. A skeleton from the
 * coordinator's registration pass: boot returns 0, so the stage stays off
 * (never listed, never loaded) until its port fills it in.
 * docs/STAGE_IMPORT_GUIDE.md section 22, docs/PRAIRIE_PORT.md. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <string.h>
#include "../doa2u_stage.h"
#include "../doa2u_xbe.h"
#include "prairie.h"

/* rollback.489: selectable before its port (the user: "let all of them be
 * selected, complete or incomplete"): its xpr drawn in place */
int pr_boot(void) { return 1; }
void pr_draw(int live) { (void)live; d2s_draw_fallback(); }
int pr_surface(float x, float z) { (void)x; (void)z; return 0; }
