#ifndef DOA3_ROLLBACK_NATIVE_FRAME_H
#define DOA3_ROLLBACK_NATIVE_FRAME_H
#include "rollback_loop.h"
#include "rollback_input_tape.h"
/* Bounded opt-in LOCAL native intervals. Uses existing converted tasks/workers
 * and source-pinned outer-loop continuation. Native helpers are not generally
 * preemptible: an unsupported kernel call must stop the diagnostic process,
 * never return synthetic success into unbounded native code. */
#define DOA3_NATIVE_REPLAY_MAX_FRAMES 8u
/* frames=0 preserves the original single-frame caller contract. */
typedef struct { Doa3LoopState *loop;Doa3InputTape *tape;unsigned frames;
    int suppress_host_draws; /* diagnostic only, always recover original end */
    int skip_intermediate_preparation; /* render last frame normally */
    int skip_intermediate_guest_render; /* opt-in vertex deformation skip; commands/state retained */
    /* rollback.18 sync test: every frame hidden (the next native frame
     * renders). With on_frame set, replay may start at any loop interval and
     * on_frame runs at each replayed boundary (to save the resimulated state). */
    int all_hidden;
    void (*on_frame)(void *ctx,unsigned frame);void *on_frame_ctx;
    /* rollback.80: the clock steps at each replayed present, as it does
     * natively under DOA3_DET_BOOT, instead of at the start of each frame */
    int step_at_present;
    /* Phase 2 netplay optimization: skip 0x52046, 0x17D900, and 0x17DF00 on
     * hidden resimulation frames (all_hidden=1) while keeping all task loops,
     * RNG, stage logic, hcam, and indirect stage callbacks intact. */
    int skip_guest_models;
} Doa3NativeFrame;
extern int g_doa3_replay_step_at_present;
int doa3_native_frame_run(void *context);
int doa3_native_frame_active(void);
/* Audited helper allowlist; false outside intermediate replay execution. */
int doa3_native_frame_skip_guest_render(unsigned routine);
int doa3_native_frame_skip_task(uint32_t routine); /* logic-only test */
void doa3_native_frame_flip(void);
#endif
