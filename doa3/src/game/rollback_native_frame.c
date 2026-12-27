#include "rollback_native_frame.h"
#include "xbe_layout.h"
#include "kernel/kernel_replay.h"
#include "kernel/xbox_fiber.h"
#include "kernel/xbox_ram_delta.h"
#include "online/xbox_det.h"
#include "recomp/recomp_types.h"
#include "d3d/d3d8_nv2aff.h"
#include "nv2a/nv2a_pgraph_d3d11.h"
#include "audio/dsound_hle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#if defined(DOA3_XBE_ID_JAPAN)
/* Exact helper list from the source-pinned A6450 continuation. No address
 * lookup, external command, or peer-provided target is admitted here. */
#define HELPERS(X) X(000A65B0) X(000A4DD0) X(000A4E70) X(000A50A0) X(001F1F01) \
 X(001DC660) X(001DF010) X(000BE2D0) X(0017BAD0) X(00180490) X(0018BDD1) \
 X(001C650C) X(001DC740) X(000A5F90) X(001C76A0) X(001C6EF0) X(001C7700) \
 X(000A6680) X(000BE2E0) X(001E14D0) X(0017BCE0)
#define DECLARE(x) void sub_##x(void);
HELPERS(DECLARE)
#undef DECLARE
#endif
static LONGLONG ticks(void){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
extern unsigned g_doa3_frames_presented;
static int active;
static int skip_guest_render;
static int skip_guest_models_now;
static uint64_t guest_skipped;
static unsigned flips;
int doa3_native_frame_active(void){return active;}
/* doa3.1-rollback, DOA3_ROLLBACK_SKIP_MAP=1 (diagnostic only): also skip the
 * model and alpha-model command builders on hidden frames, to map which
 * memory a whole render skip leaves different. Not a valid replay mode. */
int g_doa3_skip_map;
/* DOA3_ROLLBACK_SKIP_HEAD=k (doa3.1-rollback): hide only the first k replay
 * frames and render the rest normally, so the endpoint shows whether the
 * game and renderer re-synchronise after skipped frames. 0 = Jay's rule
 * (every frame but the last is hidden). */
int g_doa3_skip_head;
/* rollback.12, DOA3_ROLLBACK_LOGIC_ONLY=1: game tasks not stepped on hidden
 * replay frames (set per trial by the fight window). */
uint32_t g_doa3_skip_tasks[8];unsigned g_doa3_skip_task_count;
static int hidden_now;
static uint64_t tasks_skipped;
/* rollback.483: DOA3_ROLLBACK_SKIP_FNS / DOA3_ROLLBACK_FN_PROFILE (rb14/15:
 * listed wrapped functions skipped, and per-function CPU time, on hidden
 * replay frames of the logic-only arm) are gone with the probe wrappers'
 * hooks; hidden frames run every function, as netplay's resims do. */
int doa3_native_frame_skip_task(uint32_t routine){
    if(!active || !hidden_now || !skip_guest_render)return 0;
    for(unsigned i=0;i<g_doa3_skip_task_count;++i)if(g_doa3_skip_tasks[i]==routine){++tasks_skipped;return 1;}
    return 0;
}
int doa3_native_frame_skip_guest_render(unsigned routine){
    if(!active || !skip_guest_render)return 0;
    /* In exact-RAM diagnostic modes only 0x52046 is admitted unless skip_map is
     * set. In netplay hidden resimulation (skip_guest_models_now), 0x17D900 and
     * 0x17DF00 are also skipped: Ghidra call-graph verification confirms none
     * of these three touch RNG, camera, combat, or stage state. */
    if(routine!=0x52046 && !((g_doa3_skip_map || skip_guest_models_now) && (routine==0x17D900 || routine==0x17DF00)))return 0;
    ++guest_skipped;return 1;
}
void doa3_native_frame_flip(void){if(active)++flips;}
int g_doa3_replay_step_at_present;
int doa3_native_frame_run(void *context){
#if !defined(DOA3_XBE_ID_JAPAN)
    (void)context;
    return 0;
#else
    if (DOA3_IS_PAL()) return 0;
    Doa3NativeFrame *f=context;
    unsigned count=f && f->frames ? f->frames:1;
    if(active || !f || !doa3_loop_at_boundary(f->loop) ||
       (f->suppress_host_draws && (f->skip_intermediate_preparation || f->skip_intermediate_guest_render)) ||
       count>DOA3_NATIVE_REPLAY_MAX_FRAMES ||
       !xbox_kernel_replay_owned() || !xbox_kernel_replay_healthy() ||
       !ds_det_active())return 0;
    uint64_t first=f->loop->intervals;
    if((first!=0 && !f->on_frame) || !doa3_input_tape_can_replay(f->tape,first+1,count) ||
       !xbox_kernel_replay_frame_budget(count) || !doa3_input_tape_replay(f->tape,first+1))return 0;
    if(!xbox_kernel_replay_fail_stop(1)){doa3_input_tape_abort(f->tape);return 0;}
    /* rollback.139: the render thread (DOA3_NETPLAY_ASYNC) finishes what it
     * has before the resimulation touches the renderer from this thread. */
    {   extern void doa3_pb_drain(void); doa3_pb_drain(); }
    /* One total timer; no per-helper/task instrumentation or trace I/O. */
    int previous_no_timing=g_xbox_fiber_no_timing;
    g_xbox_fiber_no_timing=1;
    int previous_draw_mode=d3d8_replay_suppress_draws(f->suppress_host_draws);
    uint64_t skipped_before=d3d8_replay_skipped_draws();
    int previous_prep_mode=pgraph_d3d11_skip_preparation(0);
    uint64_t prep_before[3],prep_after[3];
    pgraph_d3d11_preparation_stats(&prep_before[0],&prep_before[1],&prep_before[2]);
    LONGLONG started=ticks();
    g_doa3_replay_step_at_present=f->step_at_present;
    unsigned last_helper=0;
    guest_skipped=0;tasks_skipped=0;
    skip_guest_render=0;skip_guest_models_now=0;
    active=1;flips=0;
    unsigned visible_frame=g_doa3_frames_presented;
    g_doa3_frames_presented-=count; /* same frame index as the recorded batch */
    int result=0;
    int previous_hidden=0;
    for(unsigned frame=0;frame<count;++frame){
      int hidden=f->all_hidden || (frame+1<count && (!g_doa3_skip_head || frame<(unsigned)g_doa3_skip_head));
      skip_guest_render=(f->skip_intermediate_guest_render || f->skip_guest_models) && hidden;
      skip_guest_models_now=f->skip_guest_models && hidden;
      hidden_now=hidden;
      pgraph_d3d11_skip_preparation((f->skip_intermediate_preparation || f->skip_intermediate_guest_render || f->skip_guest_models) && hidden);
      /* Intermediate frames may modify texture RAM without binding it. Force
       * exact source validation before the first normally rendered frame. */
      if((f->skip_intermediate_preparation || f->skip_intermediate_guest_render || f->skip_guest_models) && previous_hidden && !hidden)
          pgraph_d3d11_invalidate_guest_uploads();
      previous_hidden=hidden;
      if(frame && !doa3_input_tape_replay(f->tape,first+frame+1))goto done;
      if(!f->step_at_present){xbox_det_frame();ds_det_frame();}
      unsigned previous_flips=flips;int completed=0;
      for(unsigned calls=0;calls<=DOA3_LOOP_MAX_CALLS;++calls){
        Doa3LoopAction action;
        if(!doa3_loop_next(f->loop,&action))break;
        if(action.kind==DOA3_LOOP_BOUNDARY){
            /* These are dead flag temporaries at A64B0 (source guard checks
             * the whole body). The native baseline has no continuation locals. */
            memset(f->loop->locals,0,sizeof(f->loop->locals));
            completed=f->loop->intervals==first+frame+1 && flips==previous_flips+1 &&
                doa3_input_tape_end(f->tape);break;
        }
        last_helper=action.routine;
        switch(action.routine){
#define RUN(x) case 0x##x:sub_##x();break;
        HELPERS(RUN)
#undef RUN
        default:goto done;
        }
        if(!xbox_fiber_is_primary() || !xbox_kernel_replay_healthy() ||
           !doa3_input_tape_replay_ready(f->tape) ||
           !doa3_loop_complete(f->loop,action.routine))break;
    }
      if(!completed)goto done;
      if(f->on_frame){
          /* the boundary save must not see replay-time skipping */
          int skip_was=skip_guest_render,models_was=skip_guest_models_now;
          skip_guest_render=0;skip_guest_models_now=0;hidden_now=0;
          pgraph_d3d11_skip_preparation(0);
          f->on_frame(f->on_frame_ctx,frame);
          skip_guest_render=skip_was;skip_guest_models_now=models_was;
      }
    }
    result=1;
done:
    g_doa3_replay_step_at_present=0;
    LONGLONG elapsed=ticks()-started;
    skip_guest_render=0;skip_guest_models_now=0;hidden_now=0;
    g_xbox_fiber_no_timing=previous_no_timing;
    pgraph_d3d11_skip_preparation(previous_prep_mode);
    /* Texture RAM may have changed under hidden frames and the restore:
     * selectively revalidate only textures whose RAM pages were touched when
     * delta tracking is active, or all slots otherwise. */
    if(f->all_hidden)
        pgraph_d3d11_invalidate_guest_uploads_if(xbox_ram_delta_active() ? xbox_ram_delta_range_dirty : NULL);
    d3d8_replay_suppress_draws(previous_draw_mode);
    active=0;
    g_doa3_frames_presented=visible_frame;
    if(!xbox_kernel_replay_fail_stop(0))abort();
    {
        static int verbose_log=-1;
        if(verbose_log<0){const char *v=getenv("DOA3_ROLLBACK_LOG");verbose_log=v && v[0]=='1';}
        int log_batch=!f->all_hidden || !result || verbose_log;
        if(log_batch){
            if(g_doa3_skip_task_count && f->skip_intermediate_guest_render)
                fprintf(stderr,"[ROLLBACK-LOGIC-ONLY] task steps skipped on hidden frames: %llu\n",(unsigned long long)tasks_skipped);
            if(f->skip_intermediate_guest_render)
                fprintf(stderr,"[ROLLBACK-GUEST-RENDER-AB] model_commands=%s skipped_calls=%llu hidden_frames=%u final_frame_rendered=%d\n",
                    (g_doa3_skip_map || f->skip_guest_models) ? "skipped":"preserved",(unsigned long long)guest_skipped,
                    g_doa3_skip_head && (unsigned)g_doa3_skip_head<count ? (unsigned)g_doa3_skip_head:count-1,result);
            if(f->skip_intermediate_preparation || f->skip_intermediate_guest_render){
                pgraph_d3d11_preparation_stats(&prep_after[0],&prep_after[1],&prep_after[2]);
                fprintf(stderr,"[ROLLBACK-PREP-AB] skipped_batches=%llu indices=%llu inline_words=%llu final_frame_rendered=%d\n",
                    (unsigned long long)(prep_after[0]-prep_before[0]),
                    (unsigned long long)(prep_after[1]-prep_before[1]),
                    (unsigned long long)(prep_after[2]-prep_before[2]),result);
            }
            if(f->suppress_host_draws)fprintf(stderr,"[ROLLBACK-RENDER-AB] skipped_draws=%llu\n",
                (unsigned long long)(d3d8_replay_skipped_draws()-skipped_before));
            fprintf(stderr,"[ROLLBACK-REPLAY] batch completed=%d requested=%u intervals=%llu flips=%u\n",result,count,
                (unsigned long long)(f->loop->intervals-first),flips);
            if(!result)fprintf(stderr,"[ROLLBACK-REPLAY] last helper=%08X\n",last_helper);
            LARGE_INTEGER frequency;QueryPerformanceFrequency(&frequency);
            fprintf(stderr,"[ROLLBACK-EXECUTION] frames=%u completed=%d execution_ms=%.3f\n",
                count,result,(double)elapsed*1000.0/(double)frequency.QuadPart);
        }
    }
    /* Leave a failed tape gated through checkpoint recovery; caller aborts it
     * only after the original endpoint has been restored and verified. */
    return result;
#endif
}
