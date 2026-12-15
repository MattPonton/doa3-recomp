/* One real native dispatcher-to-dispatcher interval, then a rewind/return
 * check; the separate replay opt-in also re-executes the recorded interval. */
#include "kernel/xbox_ram_delta.h"
#include "kernel/xbox_memory_layout.h"
#include "rollback_fight_checkpoint.h"
#include "rollback_input_tape.h"
#include "rollback_native_frame.h"
#include "online/rollback_tasks.h"
#include "online/xbox_det.h"
#include "kernel/xbox_fiber.h"
#include "kernel/kernel_replay.h"
#include "nv2a/nv2a_pgraph_d3d11.h"
#include "recomp/recomp_types.h"
#include "training_dummy.h"
#include "audio/dsound_hle.h"
#include "online/netboot.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern unsigned g_doa3_frames_presented;
static int enabled=-1,recording,settling,replay,auditing,combat,long_window;
static unsigned warmup,presented,settle_frames;
static unsigned trial,window=1,completed;
static unsigned repeats=1;
static int texture_ab,packet_ab,geometry_ab,render_ab,prep_ab,guest_ab;
/* rollback.12, DOA3_ROLLBACK_LOGIC_ONLY=1: on hidden replay frames skip the
 * render tasks too (one set per trial, then all of them), and accept the
 * replay when only render bookkeeping differs. Every trial runs. */
int g_doa3_logic_only,g_doa3_logic_only_arm;
static unsigned logic_results[7];
static int delta_test,delta_test_on;   /* rollback.17, DOA3_ROLLBACK_DELTA_TEST=1 */
static void logic_only_tasks(unsigned t)
{
    /* rollback.14: every task runs; DOA3_ROLLBACK_SKIP_TASKS=addr,... (hex)
     * still lets an experiment leave tasks out on hidden frames. */
    extern uint32_t g_doa3_skip_tasks[8];extern unsigned g_doa3_skip_task_count;
    const char *e=getenv("DOA3_ROLLBACK_SKIP_TASKS");
    g_doa3_skip_task_count=0;
    while(e && *e && g_doa3_skip_task_count<8){
        char *end;unsigned long v=strtoul(e,&end,16);
        if(end==e)break;
        if(v)g_doa3_skip_tasks[g_doa3_skip_task_count++]=(uint32_t)v;
        e=*end==',' ? end+1:end;
    }
    fprintf(stderr,"[ROLLBACK-LOGIC-ONLY] trial %u: hidden frames skip the model and alpha-model command builders and deformation; tasks left out:",t);
    for(unsigned i=0;i<g_doa3_skip_task_count;++i)fprintf(stderr," %06X",g_doa3_skip_tasks[i]);
    fprintf(stderr,g_doa3_skip_task_count ? "\n":" none\n");
}
static ULONGLONG capture_started;
static uint32_t epoch;
static Doa3LoopState loop;
static Doa3FightCheckpoint *fight;
static Doa3CheckpointImage *start;
static Doa3InputTape *tape;
static int armed(const char *name){const char *v=getenv(name);return v && *v && strcmp(v,"0");}
static int attacking(void){
    for(unsigned side=0;side<2;++side){
        unsigned category=MEM8(0x59CF58+side*0x68+0x33);
        if(category==2 || category==3)return 1;
    }
    return 0;
}
static void combat_state(const char *when){
    if(!combat)return;
    for(unsigned side=0;side<2;++side){
        unsigned p=0x59CF58+side*0x68;
        fprintf(stderr,"[ROLLBACK-COMBAT] %s trial=%u frames=%u side=%u move=%u category=%u attack_frame=%u health=%u\n",
            when,trial,window,side+1,MEM16(p+0x2E),MEM8(p+0x33),MEM16(0x9B28A0+side*2),MEM16(p+0x20));
    }
}
static int eligible(void){
    TrainingStatus status;training_status(&status);
    return xbox_fiber_is_primary() && MEM8(0x5A2858)==7 && MEM8(0x596A37)==1 &&
        !MEM8(0x596AA5) && status.mode==TRAINING_IDLE;
}
static void fatal(const char *stage){
    fprintf(stderr,"[ROLLBACK-WINDOW] FATAL: %s; stopping instead of resuming uncertain state\n",stage);
    fflush(stderr);abort();
}
static void finish(int success){
    if(delta_test_on){xbox_ram_delta_end();delta_test_on=0;}
    if(auditing){XboxKernelReplayAudit audit;if(!xbox_kernel_replay_audit_end(&audit))fatal("kernel audit cleanup");auditing=0;}
    if(tape && (!doa3_input_tape_abort(tape) || !doa3_input_tape_destroy(tape)))fatal("input cleanup");
    tape=NULL;
    if(fight && !doa3_fight_checkpoint_destroy(fight))fatal("checkpoint cleanup");
    fight=NULL;start=NULL;recording=settling=enabled=0;
    if(ds_det_active())ds_det_end();
    if(g_xbox_det_active)xbox_det_end();
    if(combat){
        fprintf(stderr,"[ROLLBACK-COMBAT] trial=%u frames=%u result=%s\n",trial,window,success ? ((render_ab || prep_ab || guest_ab) ? "state-matched (render A/B)":"matched"):"stopped");
        if(g_doa3_logic_only && trial<=6)logic_results[trial]=success ? 1:2;
        if((success || g_doa3_logic_only) && trial<6){enabled=1;warmup=0;}
        else if(g_doa3_logic_only){
            for(unsigned t=1;t<=6;++t)fprintf(stderr,"[ROLLBACK-LOGIC-ONLY] summary trial %u: %s\n",t,
                logic_results[t]==1 ? "logic matched":logic_results[t]==2 ? "LOGIC DIFFERS or refused":"not run");
        }
        else fprintf(stderr,"[ROLLBACK-COMBAT] sequence %s after %u trials\n",success ? "passed":"stopped",trial);
    }
}
/* ---- rollback.18: sync test (DOA3_ROLLBACK_SYNC_TEST=depth) ----------------
 * GGPO-style: in solo Sparring, every frame (or every DOA3_ROLLBACK_SYNC_EVERY
 * frames) the game is rolled back `depth` frames and resimulated with the
 * recorded inputs, logic only (every resimulated frame hidden; the next
 * native frame renders). The resimulated boundary is compared with the one
 * the native frame reached, and play continues from the resimulated state.
 * State is saved every frame: RAM by delta records, the rest by lean saves. */
int doa3_fight_lean_begin(Doa3FightCheckpoint *);
int doa3_fight_lean_save(Doa3FightCheckpoint *,int);
int doa3_fight_lean_can_rollback(unsigned);
int doa3_fight_lean_rollback(Doa3FightCheckpoint *,unsigned,int (*)(void *),void *,int,size_t *,double *,double *);
void doa3_fight_lean_stats(double *,unsigned *,unsigned *);
void doa3_fight_lean_end(void);
#define SYNC_RING 16u
int g_doa3_pace_det;
int g_doa3_det_boot;   /* rollback.26: controlled clock from boot (main.c) */   /* rollback.20: pace controlled-clock frames to 60 Hz (sync test) */
static int sync_mode=-1,sync_state,sync_auditing;
static unsigned sync_compare=30,sync_compares;   /* compare every n-th rollback (0 = never) */
static double sync_frame_ms_sum;static LONGLONG sync_last_qpc;
static unsigned sync_depth,sync_every=1,sync_warm,sync_settle,sync_frames;
static unsigned sync_rollbacks,sync_skipped,sync_mismatches,sync_unadmitted;
/* why a frame cannot be resimulated (netplay, and rollback.121 the sync
 * test, where the first 40 a fight are logged too) */
static void audit_log(const char *tag,uint64_t id,int ok,const XboxKernelReplayAudit *a){
    char line[400];int n;
    n=_snprintf(line,sizeof line-1,"[%s] frame %llu (presented %u, phase %u) cannot be replayed: %s, %u kernel calls accepted, %u rejected%s%s",
        tag,(unsigned long long)id,g_doa3_frames_presented,MEM8(0x596A37),ok ? "audited":"no audit",
        ok ? a->accepted:0,ok ? a->rejected:0,ok && a->invalid ? ", invalid (another thread or the clock)":"",
        ok && a->unknown ? ", unknown ordinals":"");
    if(ok && a->accepted>XBOX_REPLAY_KERNEL_CALL_LIMIT && n>0 && n<(int)sizeof line-40)
        n+=_snprintf(line+n,sizeof line-1-n,"; over the %u-call limit",(unsigned)XBOX_REPLAY_KERNEL_CALL_LIMIT);
    for(unsigned o=0;ok && o<400 && n>0 && n<(int)sizeof line-24;++o)
        if(a->unsupported[o])n+=_snprintf(line+n,sizeof line-1-n,"%s ordinal %u x%u",n ? ";":"",o,a->unsupported[o]);
    line[sizeof line-1]=0;
    fprintf(stderr,"%s\n",line);fflush(stderr);
}
static unsigned sync_unadmitted_logged;
static double sync_restore_sum,sync_replay_sum,sync_worst;
static unsigned long long sync_total_rollbacks,sync_total_mismatches;
static unsigned char sync_frame_ok[SYNC_RING];   /* frame id % ring: kernel audit admitted it */
static Doa3FightCheckpoint *sync_fight;
static Doa3InputTape *sync_tape;
static uint32_t sync_epoch;
static void sync_on_frame(void *ctx,unsigned frame){(void)frame;doa3_fight_lean_save((Doa3FightCheckpoint *)ctx,1);}
static void sync_stop(const char *why){
    if(sync_auditing){XboxKernelReplayAudit a;xbox_kernel_replay_audit_end(&a);sync_auditing=0;}
    if(sync_tape){doa3_input_tape_abort(sync_tape);doa3_input_tape_destroy(sync_tape);sync_tape=NULL;}
    if(sync_state==2)doa3_fight_lean_end();
    if(sync_fight && !doa3_fight_checkpoint_destroy(sync_fight))fatal("sync checkpoint cleanup");
    sync_fight=NULL;
    if(ds_det_active())ds_det_end();
    if(g_xbox_det_active)xbox_det_end();
    fprintf(stderr,"[ROLLBACK-SYNC] stopped (%s) after %u frames: %llu rollbacks, %llu with differences\n",
        why,sync_frames,sync_total_rollbacks,sync_total_mismatches);
    fflush(stderr);
    sync_state=0;sync_warm=0;
}
static void sync_boundary_anywhere(void);
static void sync_boundary(void){
    if(doa3_native_frame_active())return;   /* never inside a resimulation */
    if(g_doa3_det_boot){sync_boundary_anywhere();return;}
    if(sync_state==0){
        if(!eligible() || g_xbox_det_active || ds_det_active()){sync_warm=0;return;}
        if(++sync_warm<120)return;
        xbox_det_bases bases;xbox_det_current_bases(&bases);xbox_det_begin(&bases);
        sync_epoch=xbox_det_epoch();
        if(!ds_det_begin()){fprintf(stderr,"[ROLLBACK-SYNC] refused: audio clock ownership\n");xbox_det_end();sync_mode=0;return;}
        sync_state=1;sync_settle=0;
        fprintf(stderr,"[ROLLBACK-SYNC] settling workers into controlled-clock waits\n");
        xbox_det_frame();ds_det_frame();return;
    }
    if(!g_xbox_det_active || !ds_det_active() || xbox_det_epoch()!=sync_epoch || !xbox_fiber_is_primary())fatal("sync clock ownership changed");
    if(sync_state==1){
        if(!eligible()){sync_stop("mode changed while settling");return;}
        if(!xbox_fiber_converted_clock_ready()){
            if(++sync_settle>=240){sync_stop("workers did not settle");sync_mode=0;return;}
            xbox_det_frame();ds_det_frame();return;
        }
        doa3_loop_init(&loop);
        sync_fight=doa3_fight_checkpoint_create(&loop);
        if(!sync_fight){sync_stop("checkpoint create refused");return;}
        if(!doa3_fight_lean_begin(sync_fight)){sync_stop("delta tracking refused");return;}
        sync_state=2;
        loop.intervals=0;
        if(!doa3_fight_lean_save(sync_fight,0)){sync_stop("first save refused");return;}
        sync_tape=doa3_input_tape_create(DOA3_INPUT_TAPE_FRAMES);
        memset(sync_frame_ok,0,sizeof sync_frame_ok);
        sync_auditing=xbox_kernel_replay_audit_begin();
        if(!sync_tape || !sync_auditing || !doa3_input_tape_record(sync_tape,1)){sync_stop("input/audit start refused");return;}
        sync_frames=0;sync_rollbacks=sync_skipped=sync_mismatches=sync_unadmitted=0;sync_unadmitted_logged=0;
        sync_restore_sum=sync_replay_sum=sync_worst=0;sync_total_rollbacks=sync_total_mismatches=0;
        fprintf(stderr,"[ROLLBACK-SYNC] running: rollback %u frame(s) every %u frame(s), logic-only resimulation; "
            "every %u-th rollback renders its last frame and is compared with the native state\n",sync_depth,sync_every,sync_compare);
        sync_compares=0;sync_frame_ms_sum=0;sync_last_qpc=0;
        xbox_det_frame();ds_det_frame();return;
    }
    /* sync_state 2: one native frame (id loop.intervals+1) just ran. */
    if(!eligible()){sync_stop("left solo Sparring");return;}
    uint64_t id=loop.intervals+1;
    if(!doa3_input_tape_end(sync_tape)){sync_stop("input recording failed");return;}
    {   XboxKernelReplayAudit a;
        int ok=sync_auditing && xbox_kernel_replay_audit_end(&a);sync_auditing=0;
        sync_frame_ok[id%SYNC_RING]=ok && !a.rejected && !a.invalid && a.accepted<=XBOX_REPLAY_KERNEL_CALL_LIMIT;
        if(!sync_frame_ok[id%SYNC_RING]){++sync_unadmitted;if(sync_unadmitted_logged<40){++sync_unadmitted_logged;audit_log("ROLLBACK-SYNC",id,ok,&a);}}
    }
    loop.intervals=id;
    memset(loop.locals,0,sizeof(loop.locals));
    if(!doa3_fight_lean_save(sync_fight,1)){/* this boundary cannot be a rollback target */}
    ++sync_frames;
    if(sync_depth && sync_frames%sync_every==0){
        int ok=doa3_fight_lean_can_rollback(sync_depth) && id>sync_depth &&
            doa3_input_tape_can_replay(sync_tape,id-sync_depth+1,sync_depth);
        for(unsigned k=0;ok && k<sync_depth;++k)ok=sync_frame_ok[(id-k)%SYNC_RING];
        if(ok){
            /* A compared rollback renders its last frame like Jay's replay,
             * so render output matches too; the others are all hidden. */
            int compare=sync_compare && (sync_total_rollbacks%sync_compare)==0;
            Doa3NativeFrame nf={&loop,sync_tape,sync_depth,0,1,1,!compare,sync_on_frame,sync_fight};
            size_t odd=0;double mr=0,mp=0;
            int r=doa3_fight_lean_rollback(sync_fight,sync_depth,doa3_native_frame_run,&nf,compare,&odd,&mr,&mp);
            if(r>0 && compare)++sync_compares;
            if(r<0)fatal("sync rollback");
            if(r>0){
                if(loop.intervals!=id)fatal("sync resimulation ended at the wrong interval");
                ++sync_rollbacks;++sync_total_rollbacks;sync_restore_sum+=mr;sync_replay_sum+=mp;
                if(mr+mp>sync_worst)sync_worst=mr+mp;
                if(odd){++sync_mismatches;++sync_total_mismatches;
                    fprintf(stderr,"[ROLLBACK-SYNC] frame %llu: resimulated state differs from native (%zu unexplained bytes)\n",(unsigned long long)id,odd);}
            }else ++sync_skipped;
        }else ++sync_skipped;
    }
    {   LARGE_INTEGER q,fq;QueryPerformanceCounter(&q);QueryPerformanceFrequency(&fq);
        if(sync_last_qpc)sync_frame_ms_sum+=1000.0*(double)(q.QuadPart-sync_last_qpc)/(double)fq.QuadPart;
        sync_last_qpc=q.QuadPart; }
    if(sync_frames%300==0){
        double save_ms;unsigned saves,refused;doa3_fight_lean_stats(&save_ms,&saves,&refused);
        fprintf(stderr,"[ROLLBACK-SYNC] last 300 frames (%.2f ms a frame): %u rollbacks of %u frames (restore %.2f ms, resimulation %.2f ms "
            "including its saves, average; worst %.2f ms), %u skipped, %u frames not admitted for replay; %u compared, %u with differences; "
            "saves %u (%.3f ms average, %u refused)\n",
            sync_frame_ms_sum/300.0,sync_rollbacks,sync_depth,sync_rollbacks ? sync_restore_sum/sync_rollbacks:0,sync_rollbacks ? sync_replay_sum/sync_rollbacks:0,
            sync_worst,sync_skipped,sync_unadmitted,sync_compares,sync_mismatches,saves,save_ms,refused);
        sync_rollbacks=sync_skipped=sync_mismatches=sync_unadmitted=sync_compares=0;sync_restore_sum=sync_replay_sum=sync_worst=0;
        sync_frame_ms_sum=0;
    }
    {   /* the tape holds 600 frames: start a new one well before it fills */
        Doa3InputTapeStats st={0};doa3_input_tape_stats(sync_tape,&st);
        if(st.frames>=DOA3_INPUT_TAPE_FRAMES-8){
            doa3_input_tape_destroy(sync_tape);sync_tape=doa3_input_tape_create(DOA3_INPUT_TAPE_FRAMES);
            if(!sync_tape){sync_stop("input tape renewal failed");return;}
        }
    }
    sync_auditing=xbox_kernel_replay_audit_begin();
    if(!sync_auditing || !doa3_input_tape_record(sync_tape,id+1)){sync_stop("input/audit restart refused");return;}
    xbox_det_frame();ds_det_frame();
}
/* ---- rollback.73: sync test across whole matches (DOA3_DET_BOOT=1) ------
 * With the controlled clock running from boot there is nothing to start or
 * settle. The test runs in any fight, in any mode (Versus, Story, Time
 * Attack, ...): it starts when a mode >= 2 fight reaches phase 1..4 and
 * keeps going through GET READY, K.O., the replay, the round result and the
 * next round, until the match leaves for loading (phase 5) or the menus
 * (mode 0/1). It starts again at the next fight. Rollbacks use a full
 * binding (every task slot), so they can cross a task created or ended in
 * between; where a part cannot be saved (an intro cutscene task, for
 * example) the frame is just not a rollback target. The clocks belong to
 * the boot, so stopping leaves them running. */
static int sync_any_fight=-1;            /* DOA3_ROLLBACK_SYNC_ANYWHERE=1: no fight gate */
static unsigned sync_fight_no,sync_start_frame;
static unsigned char sync_frame_fight[SYNC_RING];
static int sync_in_match(int starting){
    unsigned mode=MEM8(0x5A2858),phase=MEM8(0x596A37);
    if(sync_any_fight)return 1;
    if(mode<2 || phase==5)return 0;
    return starting ? (phase>=1 && phase<=4):1;
}
static void sync_any_stop(const char *why){
    if(sync_auditing){XboxKernelReplayAudit a;xbox_kernel_replay_audit_end(&a);sync_auditing=0;}
    if(sync_tape){doa3_input_tape_abort(sync_tape);doa3_input_tape_destroy(sync_tape);sync_tape=NULL;}
    if(sync_state==2)doa3_fight_lean_end();
    if(sync_fight && !doa3_fight_checkpoint_destroy(sync_fight))fatal("sync checkpoint cleanup");
    sync_fight=NULL;
    fprintf(stderr,"[ROLLBACK-SYNC] fight %u stopped (%s, mode %u, phase %u) after %u frames: %llu rollbacks, %llu with differences\n",
        sync_fight_no,why,MEM8(0x5A2858),MEM8(0x596A37),sync_frames,sync_total_rollbacks,sync_total_mismatches);
    fflush(stderr);
    sync_state=0;sync_warm=0;
}
static void sync_boundary_anywhere(void){
    if(doa3_native_frame_active())return;
    if(!g_xbox_det_active || !ds_det_active() || !xbox_fiber_is_primary())return;
    if(sync_any_fight<0){const char *v=getenv("DOA3_ROLLBACK_SYNC_ANYWHERE");sync_any_fight=v && *v=='1';}
    if(sync_state==0){
        if(!sync_in_match(1)){sync_warm=0;return;}
        if(++sync_warm<2)return;
        doa3_loop_init(&loop);
        sync_fight=doa3_fight_checkpoint_create_full(&loop);
        if(!sync_fight){sync_warm=0;return;}   /* try again next frame */
        if(!doa3_fight_lean_begin(sync_fight)){doa3_fight_checkpoint_destroy(sync_fight);sync_fight=NULL;
            fprintf(stderr,"[ROLLBACK-SYNC] refused: delta tracking\n");sync_mode=0;return;}
        sync_state=2;loop.intervals=0;
        doa3_fight_lean_save(sync_fight,0);
        sync_tape=doa3_input_tape_create(DOA3_INPUT_TAPE_FRAMES);
        memset(sync_frame_ok,0,sizeof sync_frame_ok);memset(sync_frame_fight,0,sizeof sync_frame_fight);
        sync_auditing=xbox_kernel_replay_audit_begin();
        if(!sync_tape || !sync_auditing || !doa3_input_tape_record(sync_tape,1)){sync_any_stop("input/audit start refused");return;}
        sync_frames=0;sync_rollbacks=sync_skipped=sync_mismatches=sync_unadmitted=0;sync_unadmitted_logged=0;
        sync_restore_sum=sync_replay_sum=sync_worst=0;sync_total_rollbacks=sync_total_mismatches=0;
        sync_compares=0;sync_frame_ms_sum=0;sync_last_qpc=0;
        ++sync_fight_no;sync_start_frame=g_doa3_frames_presented;
        doa3_fight_lean_report_reset();
        fprintf(stderr,"[ROLLBACK-SYNC] fight %u (mode %u, phase %u, frame %u): rollback %u frame(s) every %u frame(s), logic-only resimulation; "
            "every %u-th rollback renders its last frame and is compared with the native state\n",
            sync_fight_no,MEM8(0x5A2858),MEM8(0x596A37),g_doa3_frames_presented,sync_depth,sync_every,sync_compare);
        return;
    }
    /* one native frame (id loop.intervals+1) just ran */
    uint64_t id=loop.intervals+1;
    if(!doa3_input_tape_end(sync_tape)){sync_any_stop("input recording failed");return;}
    {   XboxKernelReplayAudit a;
        int ok=sync_auditing && xbox_kernel_replay_audit_end(&a);sync_auditing=0;
        sync_frame_ok[id%SYNC_RING]=ok && !a.rejected && !a.invalid && a.accepted<=XBOX_REPLAY_KERNEL_CALL_LIMIT;
        if(!sync_frame_ok[id%SYNC_RING]){++sync_unadmitted;if(sync_unadmitted_logged<40){++sync_unadmitted_logged;audit_log("ROLLBACK-SYNC",id,ok,&a);}}
    }
    loop.intervals=id;
    memset(loop.locals,0,sizeof(loop.locals));
    doa3_fight_lean_save(sync_fight,1);   /* refused: this boundary is not a target */
    if(xbox_ram_delta_overflowed()){
        /* rollback.81: the saved-page pool ran out (a frame that rewrote much
         * of memory, such as a danger-zone K.O.). Nothing older can be
         * restored: start the tracking again from this boundary. */
        static unsigned overflows;
        fprintf(stderr,"[ROLLBACK-SYNC] frame %llu (presented %u, phase %u): RAM delta pool full (%u pages); tracking restarted\n",
            (unsigned long long)id,g_doa3_frames_presented,MEM8(0x596A37),xbox_ram_delta_pool_used());
        ++overflows;
        doa3_fight_lean_end();
        if(!doa3_fight_lean_begin(sync_fight)){sync_state=2;sync_any_stop("delta tracking restart refused");return;}
        doa3_fight_lean_save(sync_fight,0);
        memset(sync_frame_ok,0,sizeof sync_frame_ok);memset(sync_frame_fight,0,sizeof sync_frame_fight);
    }
    if(!sync_in_match(0)){sync_any_stop("left the match");return;}
    sync_frame_fight[id%SYNC_RING]=1;
    ++sync_frames;
    if(sync_depth && sync_frames%sync_every==0){
        int ok=doa3_fight_lean_can_rollback(sync_depth) && id>sync_depth &&
            doa3_input_tape_can_replay(sync_tape,id-sync_depth+1,sync_depth);
        for(unsigned k=0;ok && k<sync_depth;++k)ok=sync_frame_ok[(id-k)%SYNC_RING] && sync_frame_fight[(id-k)%SYNC_RING];
        if(ok){
            int compare=sync_compare && (sync_total_rollbacks%sync_compare)==0;
            Doa3NativeFrame nf={&loop,sync_tape,sync_depth,0,1,1,!compare,sync_on_frame,sync_fight,1};
            size_t odd=0;double mr=0,mp=0;
            int r=doa3_fight_lean_rollback(sync_fight,sync_depth,doa3_native_frame_run,&nf,compare,&odd,&mr,&mp);
            if(r>0 && compare)++sync_compares;
            if(r<0)fatal("sync rollback");
            if(r>0){
                if(loop.intervals!=id)fatal("sync resimulation ended at the wrong interval");
                ++sync_rollbacks;++sync_total_rollbacks;sync_restore_sum+=mr;sync_replay_sum+=mp;
                if(mr+mp>sync_worst)sync_worst=mr+mp;
                if(odd){++sync_mismatches;++sync_total_mismatches;
                    fprintf(stderr,"[ROLLBACK-SYNC] frame %llu (presented %u, mode %u, phase %u): resimulated state differs from native (%zu unexplained bytes)\n",
                        (unsigned long long)id,g_doa3_frames_presented,MEM8(0x5A2858),MEM8(0x596A37),odd);}
            }else ++sync_skipped;
        }else ++sync_skipped;
    }
    {   LARGE_INTEGER q,fq;QueryPerformanceCounter(&q);QueryPerformanceFrequency(&fq);
        if(sync_last_qpc)sync_frame_ms_sum+=1000.0*(double)(q.QuadPart-sync_last_qpc)/(double)fq.QuadPart;
        sync_last_qpc=q.QuadPart; }
    if(sync_frames%300==0){
        double save_ms;unsigned saves,refused;doa3_fight_lean_stats(&save_ms,&saves,&refused);
        fprintf(stderr,"[ROLLBACK-SYNC] fight %u, last 300 frames (phase %u now; %.2f ms a frame): %u rollbacks of %u frames (restore %.2f ms, resimulation %.2f ms "
            "including its saves, average; worst %.2f ms), %u skipped, %u frames not admitted for replay; %u compared, %u with differences; "
            "saves %u (%.3f ms average, %u refused)\n",
            sync_fight_no,MEM8(0x596A37),sync_frame_ms_sum/300.0,sync_rollbacks,sync_depth,sync_rollbacks ? sync_restore_sum/sync_rollbacks:0,
            sync_rollbacks ? sync_replay_sum/sync_rollbacks:0,
            sync_worst,sync_skipped,sync_unadmitted,sync_compares,sync_mismatches,saves,save_ms,refused);
        sync_rollbacks=sync_skipped=sync_mismatches=sync_unadmitted=sync_compares=0;sync_restore_sum=sync_replay_sum=sync_worst=0;
        sync_frame_ms_sum=0;
    }
    {   Doa3InputTapeStats st={0};doa3_input_tape_stats(sync_tape,&st);
        if(st.frames>=DOA3_INPUT_TAPE_FRAMES-8){
            doa3_input_tape_destroy(sync_tape);sync_tape=doa3_input_tape_create(DOA3_INPUT_TAPE_FRAMES);
            if(!sync_tape){sync_any_stop("input tape renewal failed");return;}
        }
    }
    sync_auditing=xbox_kernel_replay_audit_begin();
    if(!sync_auditing || !doa3_input_tape_record(sync_tape,id+1)){sync_any_stop("input/audit restart refused");return;}
}
/* ---- rollback.106: rollback netplay in the fights ------------------------
 * In netplay (netboot) the fights run ahead on predicted inputs of the other
 * player (online/netboot.c) and are corrected here: every frame of a fight
 * is saved as in the whole-match sync test (full binding, RAM deltas, the
 * input tape), and at each boundary, when a prediction turns out wrong, the
 * game is rolled back to the frame that used it, the tape gets the other
 * player's real inputs (and fresh predictions after them), and the frames
 * are played again, logic only, all hidden; the next native frame renders.
 * The window is a fight's phases 1..3 (fighting, K.O., replay): the intros,
 * the round results, the Fight Again prompt and every menu stay lockstep,
 * and every prediction is settled before the window closes. Anything that
 * keeps a needed rollback from happening (a frame the kernel audit did not
 * admit, a refused save, the RAM delta pool running out with predictions
 * outstanding) is logged and shown: the games then differ. */
#define NET_RING 16u
static int net_state,net_broken,net_flags_set,net_logic_only;
static unsigned net_fight_no,net_frames;
/* 2.0.1.9: the netplay fight window's number and the frames it has completed
 * (the frame running now is that + 1; a rollback takes it back), for
 * host-side trackers that go back with a rollback (combat_debug.c's Sparring
 * panes). 0 outside a netplay fight window. */
int doa3_net_fight_frame(unsigned *fight,unsigned long long *done){
    if(net_state!=2)return 0;
    *fight=net_fight_no;*done=(unsigned long long)loop.intervals;return 1;
}
static Doa3FightCheckpoint *net_fight;
static Doa3InputTape *net_tape;
static uint32_t net_last_polls;
static uint32_t net_frame_poll[NET_RING];   /* frame id % ring: its poll, or UINT32_MAX */
static unsigned char net_frame_ok[NET_RING];
/* rollback.114: where netboot's polls stood when each frame began (a replay
 * takes its inputs from netboot from there) */
static uint32_t net_frame_start_poll[NET_RING];
static unsigned net_frame_start_cur[NET_RING];
/* rollback.117: g_doa3_frames_presented when each frame began */
static unsigned net_frame_start_pres[NET_RING];
static unsigned net_undone;
static unsigned net_rollbacks,net_rb_frames,net_failed;
/* rollback.107: predictions only after NET_WARM admitted frames in a row in
 * one phase (the frames that cannot be replayed come in runs at the start
 * of a fight and at the phase changes); the not-admitted frames are logged */
/* rollback.193: 10 (was 30): with a fight delay below the ping the warm-up
 * waits in lockstep at each round's start and end (Matt). Every prediction
 * still needs the current frame admitted and returnable
 * (doa3_fight_lean_can_rollback), so the warm-up only keeps predictions off
 * through short admitted runs between unadmitted frames. DOA3_NET_WARM=n
 * sets it (1-120) for testing; it is local only, so the two games may
 * differ.
 * 2.0.1.11: 2 (was 10). With the fight delay at 0 (the faster resimulation
 * lets Auto go below the ping) every lockstep frame waits for the other
 * game, so the warm-up after Survival's next opponent jumped in (a phase
 * change and the costume load) was a stutter of its own; the load's frames
 * are resimulated now (kernel_bridge.c), and a prediction into a frame that
 * cannot be resimulated costs one settle there, no more than lockstep. */
static unsigned net_warm(void){
    static unsigned w;
    if(!w){const char*e=getenv("DOA3_NET_WARM");int v=e?atoi(e):0;w=(v>=1&&v<=120)?(unsigned)v:2u;}
    return w;
}
#define NET_WARM net_warm()
static unsigned net_ok_run,net_unadmitted,net_unadmitted_logged,net_last_phase;
static unsigned net_deferred;static int net_hold;   /* rollback.113: a refused rollback waits for the next boundary */
/* rollback.108: what a fight costs, every 300 frames (Matt: the snow stage
 * slows down) */
static double net_frame_ms_sum,net_rb_ms_window;static LONGLONG net_last_qpc;
static unsigned net_rb_window,net_rb_frames_window,net_slow_frames;
static double net_rb_ms_sum,net_rb_worst;
static int net_in_window(void){
    unsigned mode=MEM8(0x5A2858),phase=MEM8(0x596A37);
    return mode>=2 && phase>=1 && phase<=3;
}
/* rollback.233: what this PC can resimulate, for the other side's Auto
 * fight delay: a fight frame's own work (the interval minus the pacing
 * wait, frames after a rollback left out) and the cost of one resimulated
 * frame (each rollback's time over its frames), averaged over the session;
 * the frames that fit in what a 16 ms frame leaves (before the first
 * rollback a resimulated frame is taken as 1.3 native ones). */
static double fa_busy,fa_resim;static unsigned fa_rb_seen;
static void fa_update(void){
    double r;int cap;
    if(fa_busy<=0)return;
    r=fa_resim>0 ? fa_resim:1.3*fa_busy;
    if(r<0.5)r=0.5;
    cap=(int)((16.0-fa_busy)/r);
    netboot_set_resim_capacity(cap<0 ? 0:cap);
}
/* rollback.232: the fight check hashes each resimulated frame again (the
 * hash sent is the one taken when every poll up to it is confirmed) */
static void net_on_frame(void *ctx,unsigned frame){(void)frame;doa3_fight_lean_save((Doa3FightCheckpoint *)ctx,1);
    netboot_fight_hash(netboot_replay_end());}
static void net_stop(const char *why){
    netboot_predict_allow(0);
    netboot_fight_delay(0);   /* rollback.190: back to the menus' delay */
    if(sync_auditing){XboxKernelReplayAudit a;xbox_kernel_replay_audit_end(&a);sync_auditing=0;}
    if(net_tape){doa3_input_tape_abort(net_tape);doa3_input_tape_destroy(net_tape);net_tape=NULL;}
    if(net_state==2)doa3_fight_lean_end();
    if(net_fight && !doa3_fight_checkpoint_destroy(net_fight))fatal("net checkpoint cleanup");
    net_fight=NULL;
    fprintf(stderr,"[NETRB] fight %u window closed (%s, mode %u, phase %u) after %u frames: %u rollbacks (%u frames, %.2f ms average, worst %.2f ms), %u not possible, %u frames could not be replayed (%u of them undone and run again), %u rollbacks put off a frame\n",
        net_fight_no,why,MEM8(0x5A2858),MEM8(0x596A37),net_frames,net_rollbacks,net_rb_frames,
        net_rollbacks ? net_rb_ms_sum/net_rollbacks:0,net_rb_worst,net_failed,net_unadmitted,net_undone,net_deferred);
    fflush(stderr);
    net_state=0;
    if(net_broken==2)net_broken=0;
}
/* The frame on the tape whose poll is `k`, searching back from `id`. */
static int net_frame_of(uint64_t id,uint32_t k,uint64_t *out){
    for(unsigned b=0;b<NET_RING-1 && b<id;++b){
        uint64_t f=id-b;
        if(net_frame_poll[f%NET_RING]==k){*out=f;return 1;}
        if(net_frame_poll[f%NET_RING]!=UINT32_MAX && net_frame_poll[f%NET_RING]<k)return 0;
    }
    return 0;
}
/* rollback.118: a failed correction keeps the rest of that fight lockstep
 * (net_broken 2); the next fight's window predicts again (rb116: one failure
 * at a K.O. left the rest of the session, 15 fights, lockstep) */
static void net_fail(const char *why,uint32_t k){
    ++net_failed;if(!net_broken)net_broken=2;netboot_predict_allow(0);netboot_rollback_failed(why,k);
}
/* Corrects every wrong prediction up to frame `id`: 1 = nothing left wrong. */
static int net_correct(uint64_t id){
    for(int pass=0;pass<4;++pass){
        uint32_t k;uint64_t f;unsigned depth;
        if(!netboot_mispredicted(&k))return 1;
        if(net_broken)return 0;
        if(!net_frame_of(id,k,&f)){net_fail("its frame is too far back",k);return 0;}
        depth=(unsigned)(id-f+1);
        if(depth>DOA3_NATIVE_REPLAY_MAX_FRAMES-1){net_fail("too many frames",k);return 0;}
        if(!doa3_fight_lean_can_rollback(depth) || !doa3_input_tape_can_replay(net_tape,f,depth)){net_fail("no saved state",k);return 0;}
        for(uint64_t g=f;g<=id;++g)if(!net_frame_ok[g%NET_RING]){net_fail("a frame that cannot be replayed",k);return 0;}
        /* rollback.114: the replay reads its inputs from netboot, from the
         * polls where frame f began: the real input of the other player where
         * it is in, a prediction after it */
        netboot_replay_begin(net_frame_start_poll[f%NET_RING],net_frame_start_cur[f%NET_RING]);
        {   Doa3NativeFrame nf={&loop,net_tape,depth,0,1,0,1,net_on_frame,net_fight,1,net_logic_only};
            size_t odd=0;double mr=0,mp=0;
            int r=doa3_fight_lean_rollback(net_fight,depth,doa3_native_frame_run,&nf,0,&odd,&mr,&mp);
            if(r<0)fatal("net rollback");
            if(r==0){
                netboot_replay_cancel();   /* 2.0.1.9 */
                /* rollback.113: refused now (a worker in the middle of
                 * something, the audio gate): try again at the next boundary
                 * while one more frame still fits, with no new predictions
                 * meanwhile; only then is it lost */
                extern const char *g_doa3_lean_refused;
                static unsigned s_told;
                if(depth+1<=DOA3_NATIVE_REPLAY_MAX_FRAMES-1){
                    if(s_told++<20){fprintf(stderr,"[NETRB] frame %llu: rollback of %u frames refused (%s); trying again next frame\n",
                        (unsigned long long)id,depth,g_doa3_lean_refused);fflush(stderr);}
                    ++net_deferred;netboot_predict_allow(0);net_hold=1;return 0;
                }
                {   char why[96];_snprintf(why,sizeof why-1,"the rollback was refused: %s",g_doa3_lean_refused);why[sizeof why-1]=0;
                    net_fail(why,k); }
                return 0;
            }
            if(loop.intervals!=id)fatal("net resimulation ended at the wrong interval");
            {   uint32_t rp=netboot_replay_end(),lp=netboot_polls();
                static unsigned s_told_polls;
                if(rp!=lp && s_told_polls++<20){fprintf(stderr,"[NETRB] frame %llu: the replay made %u polls where the frames had %u\n",
                    (unsigned long long)id,rp-net_frame_start_poll[f%NET_RING],lp-net_frame_start_poll[f%NET_RING]);fflush(stderr);}
            }
            ++net_rollbacks;net_rb_frames+=depth;net_rb_ms_sum+=mr+mp;if(mr+mp>net_rb_worst)net_rb_worst=mr+mp;
            ++net_rb_window;net_rb_frames_window+=depth;net_rb_ms_window+=mr+mp;
            {   double per=(mr+mp)/(double)depth;   /* rollback.233 */
                fa_resim=fa_resim>0 ? fa_resim*0.9+per*0.1:per; }
            netboot_rolled_back(k,depth);
        }
    }
    return 1;
}
/* rollback.264: DOA3_REPLAY_FORCE_ROLLBACK=n, a session replay only: after
 * every fight frame that n frames back can be returned to, the last n frames
 * are rolled back and resimulated on the recording's inputs, as a laggy
 * session's rollbacks would. Nothing was predicted, so a replay with it and
 * one without must end every frame the same; where their DOA3_REPLAY_BLOCKS
 * hashes part, a resimulation left something different (the four-player
 * desyncs: whoever ran a frame again went apart). */
static unsigned net_force_depth;static int net_force_init;
static void net_force(uint64_t id){
    unsigned depth;uint64_t f;
    if(!net_force_init){
        const char *v=getenv("DOA3_REPLAY_FORCE_ROLLBACK");
        net_force_init=1;net_force_depth=v && atoi(v)>0 ? (unsigned)atoi(v):0;
        if(net_force_depth>DOA3_NATIVE_REPLAY_MAX_FRAMES-1)net_force_depth=DOA3_NATIVE_REPLAY_MAX_FRAMES-1;
        if(net_force_depth){fprintf(stderr,"[NETRB] DOA3_REPLAY_FORCE_ROLLBACK: %u frame(s) rolled back after every fight frame\n",net_force_depth);fflush(stderr);}
    }
    depth=net_force_depth;
    if(!depth || !netboot_is_replay() || net_broken || net_hold || id<depth || net_ok_run+1<depth)return;
    f=id-depth+1;
    if(!doa3_fight_lean_can_rollback(depth) || !doa3_input_tape_can_replay(net_tape,f,depth))return;
    for(uint64_t g=f;g<=id;++g)if(!net_frame_ok[g%NET_RING])return;
    netboot_replay_begin(net_frame_start_poll[f%NET_RING],net_frame_start_cur[f%NET_RING]);
    {   Doa3NativeFrame nf={&loop,net_tape,depth,0,1,0,1,net_on_frame,net_fight,1,net_logic_only};
        size_t odd=0;double mr=0,mp=0;
        int r=doa3_fight_lean_rollback(net_fight,depth,doa3_native_frame_run,&nf,0,&odd,&mr,&mp);
        if(r<0)fatal("forced rollback");
        if(r==0){netboot_replay_cancel();return;}   /* refused now: the next frame tries */
        if(loop.intervals!=id)fatal("forced rollback ended at the wrong interval");
        {   uint32_t rp=netboot_replay_end(),lp=netboot_polls();
            static unsigned s_told;
            if(rp!=lp && s_told++<20){fprintf(stderr,"[NETRB] frame %llu: the forced resimulation made %u polls where the frames had %u\n",
                (unsigned long long)id,rp-net_frame_start_poll[f%NET_RING],lp-net_frame_start_poll[f%NET_RING]);fflush(stderr);}
        }
        ++net_rollbacks;net_rb_frames+=depth;net_rb_ms_sum+=mr+mp;if(mr+mp>net_rb_worst)net_rb_worst=mr+mp;
        ++net_rb_window;net_rb_frames_window+=depth;net_rb_ms_window+=mr+mp;
        netboot_rolled_back(net_frame_start_poll[f%NET_RING],depth);
    }
}
/* rollback.117: frame `u` cannot be resimulated (at the K.O. the game
 * suspends and resumes its threads from a coroutine, which a resimulation
 * cannot repeat) and every poll is settled. When a prediction it or the
 * frames before it ran on was wrong, the game is taken back to the start of
 * the frame (the frames before it resimulated on the real inputs, the
 * frame itself left out) and the frame runs again natively, on the real
 * inputs: so nothing the game decides there (the K.O. among it) stands on a
 * guess (Matt: a K.O. registered on a wrong guess must not stay).
 * Returns 0 when nothing was wrong (the frame stays), 1 when it was undone
 * (loop.intervals is u - 1; the caller records frame u again). When the
 * undo is not possible the prediction stays uncorrected and is reported,
 * as before. */
static int net_undo_advance(void *ctx){
    Doa3NativeFrame *nf=(Doa3NativeFrame *)ctx;
    return nf->frames ? doa3_native_frame_run(nf):1;
}
static int net_undo(uint64_t u){
    uint32_t k;uint64_t f;unsigned back,resim;
    if(!netboot_mispredicted(&k))return 0;
    if(net_broken)return 0;
    if(!net_frame_of(u,k,&f)){net_fail("its frame is too far back",k);return 0;}
    back=(unsigned)(u-f+1);resim=back-1;
    if(back>DOA3_NATIVE_REPLAY_MAX_FRAMES-1){net_fail("too many frames",k);return 0;}
    if(!doa3_fight_lean_can_rollback(back) || (resim && !doa3_input_tape_can_replay(net_tape,f,resim))){net_fail("no saved state",k);return 0;}
    for(uint64_t g=f;g<u;++g)if(!net_frame_ok[g%NET_RING]){net_fail("a frame that cannot be replayed",k);return 0;}
    netboot_replay_begin(net_frame_start_poll[f%NET_RING],net_frame_start_cur[f%NET_RING]);
    {   Doa3NativeFrame nf={&loop,net_tape,resim,0,1,0,1,net_on_frame,net_fight,1,net_logic_only};
        size_t odd=0;double mr=0,mp=0;
        int r=doa3_fight_lean_rollback(net_fight,back,net_undo_advance,&nf,0,&odd,&mr,&mp);
        if(r<0)fatal("net undo");
        if(r==0){
            netboot_replay_cancel();   /* 2.0.1.9 */
            /* refused (nothing changed): frame u stays as it ran */
            extern const char *g_doa3_lean_refused;
            char why[110];_snprintf(why,sizeof why-1,"undoing a frame that cannot be resimulated was refused: %s",g_doa3_lean_refused);why[sizeof why-1]=0;
            net_fail(why,k);
            return 0;
        }
        if(loop.intervals!=u-1)fatal("net undo ended at the wrong interval");
        if(!doa3_input_tape_drop_last(net_tape,u))fatal("net undo: the frame's input recording");
        {   uint32_t rp=netboot_replay_end();
            static unsigned s_told_polls;
            if(rp!=net_frame_start_poll[u%NET_RING] && s_told_polls++<20){
                fprintf(stderr,"[NETRB] frame %llu undo: the resimulation made %u polls where the frames had %u\n",(unsigned long long)u,
                    rp-net_frame_start_poll[f%NET_RING],net_frame_start_poll[u%NET_RING]-net_frame_start_poll[f%NET_RING]);fflush(stderr);}
        }
        /* frame u's own polls, presented frame and bookkeeping go back to
         * where the frame began */
        netboot_undo_polls(net_frame_start_poll[u%NET_RING],net_frame_start_cur[u%NET_RING]);
        netboot_rolled_back(k,back);
        g_doa3_frames_presented=net_frame_start_pres[u%NET_RING];
        net_last_polls=net_frame_start_poll[u%NET_RING];
        if(net_frames)--net_frames;
        ++net_undone;++net_rollbacks;net_rb_frames+=resim;net_rb_ms_sum+=mr+mp;if(mr+mp>net_rb_worst)net_rb_worst=mr+mp;
        ++net_rb_window;net_rb_frames_window+=resim;net_rb_ms_window+=mr+mp;
        if(net_undone<=40){
            fprintf(stderr,"[NETRB] frame %llu (presented %u, phase %u) could not be resimulated and ran on a wrong prediction (poll %u): "
                "undone (%u earlier frames resimulated, %.2f ms) and run again on the real inputs\n",
                (unsigned long long)u,g_doa3_frames_presented,MEM8(0x596A37),k,resim,mr+mp);
            fflush(stderr);
        }
    }
    return 1;
}
static void net_boundary(void){
    if(doa3_native_frame_active())return;
    if(!g_xbox_det_active || !ds_det_active() || !xbox_fiber_is_primary())return;
    if(!net_flags_set){
        extern int g_doa3_skip_map,g_xbox_replay_full_files;
        /* Phase 2 optimization: skip pure draw/skinning helpers (0x52046,
         * 0x17D900, 0x17DF00) on hidden netplay resimulation frames while
         * keeping all task loops, RNG, stage logic, hcam, and indirect stage
         * callbacks intact. DOA3_NETPLAY_SKIP_GUEST_RENDER=0 disables it for
         * A/B testing against Phase 1 alone. */
        {   const char *e=getenv("DOA3_NETPLAY_SKIP_GUEST_RENDER");
            net_logic_only=!(e && e[0]=='0'); }
        g_doa3_logic_only=0;g_doa3_skip_map=0;net_flags_set=1;
        g_xbox_replay_full_files=1;   /* rollback.108: music reads inside the fights replay */
        {   extern int g_doa3_rollback_corrects;
            g_doa3_rollback_corrects=1; }   /* rollback.110: corrections keep the replayed audio */
    }
    if(net_state==0){
        netboot_predict_allow(0);
        if(net_broken || !net_in_window())return;
        doa3_loop_init(&loop);
        net_fight=doa3_fight_checkpoint_create_full(&loop);
        if(!net_fight)return;                       /* try again next frame */
        if(!doa3_fight_lean_begin(net_fight)){doa3_fight_checkpoint_destroy(net_fight);net_fight=NULL;
            fprintf(stderr,"[NETRB] refused: delta tracking; this session stays lockstep\n");net_broken=1;return;}
        net_state=2;loop.intervals=0;
        doa3_fight_lean_save(net_fight,0);
        net_tape=doa3_input_tape_create(DOA3_INPUT_TAPE_FRAMES);
        doa3_input_tape_set_lenient(net_tape,1);
        for(unsigned i=0;i<NET_RING;++i){net_frame_poll[i]=UINT32_MAX;net_frame_ok[i]=0;}
        net_frame_start_poll[1%NET_RING]=netboot_polls();net_frame_start_cur[1%NET_RING]=netboot_cur_frame();
        net_frame_start_pres[1%NET_RING]=g_doa3_frames_presented;
        net_undone=0;
        sync_auditing=xbox_kernel_replay_audit_begin();
        if(!net_tape || !sync_auditing || !doa3_input_tape_record(net_tape,1)){net_stop("input/audit start refused");return;}
        net_last_polls=netboot_polls();
        net_frames=0;net_rollbacks=net_rb_frames=net_failed=0;net_rb_ms_sum=net_rb_worst=0;
        net_ok_run=0;net_unadmitted=net_unadmitted_logged=0;net_last_phase=MEM8(0x596A37);net_deferred=0;net_hold=0;
        net_frame_ms_sum=0;net_last_qpc=0;net_rb_window=net_rb_frames_window=net_slow_frames=0;net_rb_ms_window=0;
        ++net_fight_no;
        doa3_fight_lean_report_reset();
        fprintf(stderr,"[NETRB] fight %u (mode %u, phase %u, frame %u): rollback window open (hidden-frame guest-render skip: %s)\n",
            net_fight_no,MEM8(0x5A2858),MEM8(0x596A37),g_doa3_frames_presented,net_logic_only ? "on":"off");
        fflush(stderr);
        return;   /* the first frame of the window runs lockstep */
    }
    /* one native frame (id loop.intervals+1) just ran */
    uint64_t id=loop.intervals+1;
    if(!doa3_input_tape_end(net_tape)){netboot_settle();net_stop("input recording failed");return;}
    {   XboxKernelReplayAudit a;
        int ok=sync_auditing && xbox_kernel_replay_audit_end(&a);sync_auditing=0;
        net_frame_ok[id%NET_RING]=ok && !a.rejected && !a.invalid && a.accepted<=XBOX_REPLAY_KERNEL_CALL_LIMIT;
        if(!net_frame_ok[id%NET_RING]){
            ++net_unadmitted;
            if(net_unadmitted_logged<40){++net_unadmitted_logged;audit_log("NETRB",id,ok,&a);}
        }
    }
    {   uint32_t np=netboot_polls();
        net_frame_poll[id%NET_RING]=np>net_last_polls ? net_last_polls:UINT32_MAX;
        if(np>net_last_polls+1){fprintf(stderr,"[NETRB] frame %llu read the controllers in %u separate frames\n",(unsigned long long)id,np-net_last_polls);fflush(stderr);}
        net_last_polls=np;
    }
    loop.intervals=id;
    memset(loop.locals,0,sizeof(loop.locals));
    doa3_fight_lean_save(net_fight,1);
    netboot_fight_hash(netboot_polls());   /* rollback.232 */
    ++net_frames;
    {   LARGE_INTEGER q,fq;QueryPerformanceCounter(&q);QueryPerformanceFrequency(&fq);
        if(net_last_qpc){double ms=1000.0*(double)(q.QuadPart-net_last_qpc)/(double)fq.QuadPart;
            net_frame_ms_sum+=ms;if(ms>17.5)++net_slow_frames;
            {   extern double g_doa3_phase_ms[7];   /* rollback.233 */
                double pace=g_doa3_phase_ms[5],busy=ms-pace;
                if(net_rollbacks==fa_rb_seen && pace>=0 && ms<34.0 && busy>0.2 && busy<33.0)
                    fa_busy=fa_busy>0 ? fa_busy*0.98+busy*0.02:busy; }}
        fa_rb_seen=net_rollbacks;
        net_last_qpc=q.QuadPart; }
    if(net_frames%60==0)fa_update();
    if(net_frames%300==0){
        double save_ms;unsigned saves,refused,recs=xbox_ram_delta_records();
        doa3_fight_lean_stats(&save_ms,&saves,&refused);   /* also prints the cost of each part */
        fprintf(stderr,"[NETRB] fight %u, last 300 frames (phase %u): %.2f ms a frame (%u over 17.5 ms); saves %.3f ms each (%u refused), "
            "%.1f RAM pages saved a frame (%u hot); %u rollbacks of %u frames, %.2f ms each\n",
            net_fight_no,MEM8(0x596A37),net_frame_ms_sum/300.0,net_slow_frames,save_ms,refused,
            recs ? (double)xbox_ram_delta_pool_used()/(double)recs:0.0,xbox_ram_delta_hot_count(),
            net_rb_window,net_rb_frames_window,net_rb_window ? net_rb_ms_window/net_rb_window:0.0);
        fflush(stderr);
        net_frame_ms_sum=0;net_slow_frames=0;net_rb_window=net_rb_frames_window=0;net_rb_ms_window=0;
    }
    if(!net_frame_ok[id%NET_RING]){
        /* this frame cannot be replayed: nothing before it can be rolled
         * back any more, so every prediction is settled now. rollback.117:
         * when one of them was wrong, this frame is undone and runs again on
         * the real inputs (net_undo) */
        netboot_predict_allow(0);
        netboot_settle();
        {   int r=net_undo(id);
            if(r>0){                /* frame id runs again, recorded afresh */
                sync_auditing=xbox_kernel_replay_audit_begin();
                if(!sync_auditing || !doa3_input_tape_record(net_tape,id)){net_stop("input/audit restart refused after an undo");return;}
                net_ok_run=0;net_hold=0;netboot_predict_allow(0);
                return;
            }
        }
    }
    if(!xbox_ram_delta_overflowed() && xbox_ram_delta_pool_used()>xbox_ram_delta_pool_pages()/2){
        /* rollback.324: a load between fights (survival's next opponent:
         * megabytes read and unpacked in a few frames) fills the saved pages
         * of the 16 kept frames. Full, the states are gone and a wrong
         * prediction can no longer be corrected (Matt and Gulti, co-op
         * survival: "the saved states were full" at poll 6814). Past half,
         * every prediction is settled and corrected while the states are
         * whole, then tracking restarts on an empty pool. */
        fprintf(stderr,"[NETRB] frame %llu (presented %u, phase %u): saved states hold %u of %u pages; settled and restarted before they run out\n",
            (unsigned long long)id,g_doa3_frames_presented,MEM8(0x596A37),xbox_ram_delta_pool_used(),xbox_ram_delta_pool_pages());
        fflush(stderr);
        netboot_predict_allow(0);
        netboot_settle();
        net_correct(id);
        net_force(id);   /* rollback.327: a replay's forced resimulation first (its stale guesses are not predictions: nothing else corrects them) */
        if(!xbox_ram_delta_overflowed()){
            doa3_fight_lean_end();
            if(!doa3_fight_lean_begin(net_fight)){net_state=2;net_stop("delta tracking restart refused");return;}
            doa3_fight_lean_save(net_fight,0);
            for(unsigned i=0;i<NET_RING;++i)net_frame_ok[i]=0;
        }
    }
    if(xbox_ram_delta_overflowed()){
        fprintf(stderr,"[NETRB] frame %llu (presented %u, phase %u): RAM delta pool full (%u pages); tracking restarted\n",
            (unsigned long long)id,g_doa3_frames_presented,MEM8(0x596A37),xbox_ram_delta_pool_used());
        fflush(stderr);
        netboot_predict_allow(0);
        netboot_settle();
        {   uint32_t k;if(netboot_mispredicted(&k))net_fail("the saved states were full",k); }
        doa3_fight_lean_end();
        if(!doa3_fight_lean_begin(net_fight)){net_state=2;net_stop("delta tracking restart refused");return;}
        doa3_fight_lean_save(net_fight,0);
        for(unsigned i=0;i<NET_RING;++i)net_frame_ok[i]=0;
    }
    net_correct(id);
    net_force(id);   /* rollback.264 */
    if(!net_in_window()){
        /* closing: every prediction settled and corrected first */
        netboot_predict_allow(0);
        netboot_settle();
        net_correct(id);
        /* rollback.113: a refused correction keeps the window one more frame */
        if(!net_in_window() && !net_hold){net_stop("left the fight");return;}
    }
    {   Doa3InputTapeStats st={0};doa3_input_tape_stats(net_tape,&st);
        /* 2.0.1.10: near full, the tape keeps its last NET_RING frames (a
         * rollback goes back fewer) and nothing is settled. Before, a new
         * tape every 592 frames settled every prediction and ran NET_WARM
         * frames lockstep: a stutter every 10 s below the ping (Matt and
         * Jay's 2.0.1.9 session). */
        if(st.frames>=DOA3_INPUT_TAPE_FRAMES-8 && !doa3_input_tape_keep_last(net_tape,NET_RING)){
            netboot_settle();net_correct(id);net_stop("input tape trim refused");return;
        }
    }
    net_frame_start_poll[(id+1)%NET_RING]=netboot_polls();net_frame_start_cur[(id+1)%NET_RING]=netboot_cur_frame();
    net_frame_start_pres[(id+1)%NET_RING]=g_doa3_frames_presented;
    sync_auditing=xbox_kernel_replay_audit_begin();
    if(!sync_auditing || !doa3_input_tape_record(net_tape,id+1)){netboot_settle();net_correct(id);net_stop("input/audit restart refused");return;}
    /* the next frame may run on a prediction when this one can be returned
     * to, after NET_WARM admitted frames in a row in the same phase */
    {   unsigned phase=MEM8(0x596A37);
        if(!net_frame_ok[id%NET_RING] || phase!=net_last_phase)net_ok_run=0;else ++net_ok_run;
        net_last_phase=phase;
    }
    netboot_fight_delay(!net_broken);   /* rollback.190: the fight's delay while rollback can cover it */
    if(net_hold){net_hold=0;netboot_predict_allow(0);return;}   /* rollback.113: a refused rollback is pending */
    netboot_predict_allow(!net_broken && net_ok_run>=NET_WARM && net_frame_ok[id%NET_RING] && doa3_fight_lean_can_rollback(1));
}
/* ---- rollback.31: save state test (DOA3_STATE_TEST=1) ---------------------
 * First step toward the netplay state: a full in-memory snapshot of a
 * running fight that can be loaded later, staying there. In solo Sparring
 * the controlled clock starts as for the sync test; then a full image
 * (every checkpoint part plus the renderer) is saved, play continues
 * natively, and every DOA3_STATE_EVERY frames (default 600, 0 = never) the
 * image is loaded again: the fight jumps back to the saved moment and goes
 * on from there. The Sparring tab's Save / Load buttons do the same on
 * request. Each load is compared with the saved image (it must match
 * exactly) and logged as [STATE]. */
int g_doa3_state_request;              /* UI: 1 save, 2 load */
int g_doa3_state_status;               /* UI: 0 off, 1 starting, 2 running (saved), 3 stopped */
static int state_mode=-1,state_phase;
static unsigned state_every=0,state_warm,state_settle,state_since,state_loads,state_bad;
static uint64_t state_saved_at;
static uint32_t state_epoch;
static Doa3FightCheckpoint *state_fight;
static Doa3CheckpointImage *state_image;
static void state_stop(const char *why){
    if(state_image && state_fight)doa3_checkpoint_image_discard(doa3_fight_checkpoint_session(state_fight),state_image);
    state_image=NULL;
    if(state_fight && !doa3_fight_checkpoint_destroy(state_fight))fatal("state checkpoint cleanup");
    state_fight=NULL;
    if(ds_det_active())ds_det_end();
    if(g_xbox_det_active)xbox_det_end();
    {extern int g_doa3_pace_det;g_doa3_pace_det=0;}
    fprintf(stderr,"[STATE] stopped (%s): %u loads, %u differed from the saved image\n",why,state_loads,state_bad);
    state_phase=0;state_warm=0;g_doa3_state_status=3;
}
static int state_save(void){
    Doa3CheckpointSession *session=doa3_fight_checkpoint_session(state_fight);
    if(!session)return 0;
    Doa3CheckpointImage *image=doa3_checkpoint_image_capture(session,loop.intervals);
    if(!image){fprintf(stderr,"[STATE] save refused at frame %llu\n",(unsigned long long)loop.intervals);return 0;}
    if(state_image)doa3_checkpoint_image_discard(session,state_image);
    state_image=image;state_saved_at=loop.intervals;state_since=0;
    fprintf(stderr,"[STATE] saved frame %llu (%zu bytes of checkpoint data plus the renderer)\n",
        (unsigned long long)state_saved_at,doa3_checkpoint_size(session));
    return 1;
}
static void state_load(void){
    if(!state_image)return;
    Doa3CheckpointComparison d={0};
    uint64_t from=loop.intervals;
    int r=doa3_fight_checkpoint_load(state_fight,state_image,state_saved_at,&d);
    if(r<0)fatal("state load");
    if(r>0){
        ++state_loads;if(d.different_parts || d.renderer_different)++state_bad;
        fprintf(stderr,"[STATE] load %u: frame %llu -> %llu%s\n",state_loads,(unsigned long long)from,
            (unsigned long long)loop.intervals,(d.different_parts || d.renderer_different) ? " (DIFFERS from the saved image)":"");
    }
    state_since=0;
}
/* rollback.34: anywhere in the game. With DOA3_DET_BOOT=1 the controlled
 * clock runs from boot (frame_done steps it once per presented frame), so
 * there is nothing to start or settle: every frame-loop boundary is a
 * candidate. The checkpoint binding is created at the first F5. A save is
 * refused where a part cannot be captured yet (the log names the part:
 * "[ROLLBACK-CHECKPOINT] capture refused: ..."), for example while a task
 * that is not restorable is running; play goes on regardless. */
static void state_boundary_anywhere(void){
    if(!g_xbox_det_active || !ds_det_active() || !xbox_fiber_is_primary())return;
    if(g_doa3_state_status!=2){
        g_doa3_state_status=2;
        fprintf(stderr,"[STATE] save states available everywhere (controlled clock from boot): F5 saves, F9 loads\n");
    }
    if(state_fight){loop.intervals+=1;memset(loop.locals,0,sizeof(loop.locals));}
    int req=g_doa3_state_request;g_doa3_state_request=0;
    if(req==1){
        if(!state_fight){
            doa3_loop_init(&loop);
            state_fight=doa3_fight_checkpoint_create_full(&loop);
            if(!state_fight){
                fprintf(stderr,"[STATE] save refused here (frame %u, mode %u, phase %u): checkpoint binding refused\n",
                    g_doa3_frames_presented,MEM8(0x5A2858),MEM8(0x596A37));
                return;
            }
        }
        if(!state_save())fprintf(stderr,"[STATE] save refused here (frame %u, mode %u, phase %u)\n",
            g_doa3_frames_presented,MEM8(0x5A2858),MEM8(0x596A37));
    }else if(req==2){
        if(!state_image)fprintf(stderr,"[STATE] F9: nothing saved yet\n");
        else state_load();
    }
}
static void state_boundary(void){
    if(g_doa3_det_boot){state_boundary_anywhere();return;}
    if(state_phase==0){
        if(!eligible() || g_xbox_det_active || ds_det_active()){state_warm=0;return;}
        if(++state_warm<120)return;
        xbox_det_bases bases;xbox_det_current_bases(&bases);xbox_det_begin(&bases);
        state_epoch=xbox_det_epoch();
        if(!ds_det_begin()){fprintf(stderr,"[STATE] refused: audio clock ownership\n");xbox_det_end();state_mode=0;return;}
        {extern int g_doa3_pace_det;g_doa3_pace_det=1;}
        state_phase=1;state_settle=0;g_doa3_state_status=1;
        fprintf(stderr,"[STATE] controlled clock on; settling workers\n");
        xbox_det_frame();ds_det_frame();return;
    }
    if(!g_xbox_det_active || !ds_det_active() || xbox_det_epoch()!=state_epoch || !xbox_fiber_is_primary())fatal("state clock ownership changed");
    if(state_phase==1){
        if(!eligible()){state_stop("mode changed while settling");return;}
        if(!xbox_fiber_converted_clock_ready()){
            if(++state_settle>=240){state_stop("workers did not settle");state_mode=0;return;}
            xbox_det_frame();ds_det_frame();return;
        }
        doa3_loop_init(&loop);
        state_fight=doa3_fight_checkpoint_create(&loop);
        if(!state_fight){state_stop("checkpoint create refused");return;}
        state_phase=2;state_loads=state_bad=0;
        /* rollback.34: nothing is saved until F5 / Save state. */
        g_doa3_state_status=2;
        fprintf(stderr,"[STATE] running: load every %u frames (0 = only on request)\n",state_every);
        xbox_det_frame();ds_det_frame();return;
    }
    /* state_phase 2: one native frame just ran. */
    if(!eligible() && !MEM8(0x596AA5)){state_stop("left solo Sparring");return;}
    loop.intervals+=1;
    memset(loop.locals,0,sizeof(loop.locals));
    ++state_since;
    {   int req=g_doa3_state_request;g_doa3_state_request=0;
        if(req==1)state_save();
        else if((req==2 && state_image) || (state_every && state_since>=state_every))state_load();
    }
    xbox_det_frame();ds_det_frame();
}

void doa3_fight_window_probe_boundary(void){
    if(netboot_active()){net_boundary();return;}   /* rollback.106 */
    if(state_mode<0){
        const char *v=getenv("DOA3_STATE_TEST");
        state_mode=v && *v=='1' && doa3_rollback_tasks_enabled();
        if(state_mode){
            v=getenv("DOA3_STATE_EVERY");if(v && *v)state_every=(unsigned)atoi(v);
            enabled=0;sync_mode=0;
        }
    }
    if(state_mode){state_boundary();return;}
    if(sync_mode<0){
        const char *v=getenv("DOA3_ROLLBACK_SYNC_TEST");
        sync_mode=v && *v && strcmp(v,"0") && doa3_rollback_tasks_enabled();
        if(sync_mode){
            extern int g_doa3_logic_only,g_doa3_skip_map;
            sync_depth=(unsigned)atoi(v);
            if(sync_depth<1)sync_depth=1;
            if(sync_depth>DOA3_NATIVE_REPLAY_MAX_FRAMES-1)sync_depth=DOA3_NATIVE_REPLAY_MAX_FRAMES-1;
            v=getenv("DOA3_ROLLBACK_SYNC_EVERY");if(v && atoi(v)>0)sync_every=(unsigned)atoi(v);
            v=getenv("DOA3_ROLLBACK_SYNC_COMPARE");if(v && *v)sync_compare=(unsigned)atoi(v);
            /* rollback.263: DOA3_ROLLBACK_SYNC_FULL=1 resimulates with the
             * render work, as netplay's rollbacks do (rollback.115), to look
             * for state a netplay rollback leaves different */
            {   const char *f=getenv("DOA3_ROLLBACK_SYNC_FULL");int full=f && f[0]=='1';
                g_doa3_logic_only=!full;g_doa3_skip_map=!full;
                if(full){extern int g_xbox_replay_full_files;g_xbox_replay_full_files=1;
                    fprintf(stderr,"[ROLLBACK-SYNC] DOA3_ROLLBACK_SYNC_FULL: resimulation with the render work, as in netplay\n");} }
            {extern int g_doa3_pace_det;g_doa3_pace_det=1;}
            if(armed("DOA3_ROLLBACK_DIFF_MAP")){   /* rollback.263: where a mismatch is, address by address */
                extern void doa3_fight_checkpoint_diff_map_enable(void);
                doa3_fight_checkpoint_diff_map_enable(); }
            enabled=0;   /* the window test does not run alongside */
        }
    }
    if(sync_mode){sync_boundary();return;}
    if(enabled<0){
        const char *v=getenv("DOA3_ROLLBACK_WINDOW_TEST");
        enabled=v && !strcmp(v,"1") && doa3_rollback_tasks_enabled();
        v=getenv("DOA3_ROLLBACK_REPLAY_TEST");
        replay=v && !strcmp(v,"1");
        combat=replay && armed("DOA3_ROLLBACK_COMBAT_TEST");
        long_window=combat && armed("DOA3_ROLLBACK_LONG_TEST");
        /* Bounded repeated measurements of one saved state/input tape. No
         * detailed profiling; every repetition must verify and recover. */
        repeats=replay && armed("DOA3_ROLLBACK_REPEAT_TEST") ? 3:1;
        texture_ab=replay && armed("DOA3_ROLLBACK_TEXTURE_AB_TEST");
        packet_ab=replay && armed("DOA3_ROLLBACK_PACKET_AB_TEST");
        geometry_ab=replay && armed("DOA3_ROLLBACK_GEOMETRY_AB_TEST");
        render_ab=replay && armed("DOA3_ROLLBACK_RENDER_AB_TEST");
        prep_ab=replay && armed("DOA3_ROLLBACK_PREP_AB_TEST");
        guest_ab=replay && armed("DOA3_ROLLBACK_GUEST_RENDER_AB_TEST");
        delta_test=replay && armed("DOA3_ROLLBACK_DELTA_TEST");
        {   /* doa3.1-rollback diagnostics: mismatch map; whole-render skip map */
            extern int g_doa3_skip_map;
            extern void doa3_fight_checkpoint_diff_map_enable(void);
            extern int g_doa3_skip_head;
            if(replay && armed("DOA3_ROLLBACK_SKIP_MAP")){g_doa3_skip_map=1;guest_ab=1;}
            if(replay && combat && armed("DOA3_ROLLBACK_LOGIC_ONLY")){g_doa3_logic_only=1;g_doa3_skip_map=1;guest_ab=1;}
            {   const char *h=getenv("DOA3_ROLLBACK_SKIP_HEAD");
                g_doa3_skip_head=h ? atoi(h):0;
                if(g_doa3_skip_head<0)g_doa3_skip_head=0;
                if(g_doa3_skip_head)fprintf(stderr,"[ROLLBACK-SKIPMAP] only the first %d replay frame(s) hidden; the rest render\n",g_doa3_skip_head); }
            if(g_doa3_skip_map || armed("DOA3_ROLLBACK_DIFF_MAP"))doa3_fight_checkpoint_diff_map_enable();
        }
        if(texture_ab+packet_ab+geometry_ab+render_ab+prep_ab+guest_ab>1){
            enabled=0;
            fprintf(stderr,"[ROLLBACK-WINDOW] refused: choose one A/B optimization\n");
        }
        if(texture_ab || packet_ab || geometry_ab || render_ab || prep_ab || guest_ab)repeats=4;
        const char *conflicts[]={"DOA3_ROLLBACK_CHECKPOINT_TEST","DOA3_ROLLBACK_CAPTURE",
            "DOA3_ROLLBACK_FRAME_CAPTURE","DOA3_ROLLBACK_OWNERSHIP_AUDIT",
            "DOA3_ROLLBACK_INPUT_AUDIT","DOA3_ROLLBACK_RENDER_AUDIT"};
        for(unsigned i=0;enabled && i<sizeof(conflicts)/sizeof(conflicts[0]);++i)
            if(armed(conflicts[i])){enabled=0;fprintf(stderr,"[ROLLBACK-WINDOW] refused: conflicting diagnostic %s\n",conflicts[i]);}
    }
    if(!enabled)return;
    if(settling){
        if(!g_xbox_det_active || !ds_det_active() || xbox_det_epoch()!=epoch || !xbox_fiber_is_primary())fatal("settling ownership changed");
        if(!eligible()){fprintf(stderr,"[ROLLBACK-WINDOW] refused: mode changed during clock handoff\n");finish(0);return;}
        {   /* doa3.1-rollback, DOA3_ROLLBACK_CLOCK_ONLY=1: five seconds under the
             * controlled clock/audio stepping, then back, with no checkpoint,
             * restore or replay -- isolates the music cut-out. Runs once. */
            static int clock_only=-1;
            if(clock_only<0)clock_only=armed("DOA3_ROLLBACK_CLOCK_ONLY");
            if(clock_only){
                if(++settle_frames<300){xbox_det_frame();ds_det_frame();return;}
                fprintf(stderr,"[ROLLBACK-CLOCK] 300 frames under the controlled clock, no checkpoint or replay; back to the normal clock\n");
                combat=0;finish(1);return;
            }
        }
        if(!xbox_fiber_converted_clock_ready() || (combat && !attacking())){
            if(++settle_frames>=120){
                fprintf(stderr,"[ROLLBACK-WINDOW] refused: worker/combat readiness exceeded 120 intervals\n");finish(0);return;
            }
            xbox_det_frame();ds_det_frame();return;
        }
        settling=0;
        fprintf(stderr,"[ROLLBACK-WINDOW] deterministic worker parks verified after %u intervals\n",settle_frames+1);
        goto capture_start;
    }
    if(recording){
        if(!g_xbox_det_active || !ds_det_active() || xbox_det_epoch()!=epoch || !xbox_fiber_is_primary())fatal("session ownership changed");
        int input_ok=doa3_input_tape_end(tape);
        ++completed;
        if(!input_ok || !eligible() || g_doa3_frames_presented-presented!=completed){
            fprintf(stderr,"[ROLLBACK-WINDOW] refused before rewind: interval/input eligibility\n");finish(0);return;
        }
        loop.intervals=completed;
        if(delta_test_on){extern void doa3_fight_checkpoint_delta_boundary(unsigned);doa3_fight_checkpoint_delta_boundary(completed);}
        if(completed<window){
            if(!doa3_input_tape_record(tape,completed+1)){finish(0);return;}
            xbox_det_frame();ds_det_frame();return;
        }
        if(auditing){
            XboxKernelReplayAudit audit;
            if(!xbox_kernel_replay_audit_end(&audit))fatal("kernel audit end");
            auditing=0;
            fprintf(stderr,"[ROLLBACK-REPLAY] original kernel audit: accepted=%u unsupported=%u invalid=%u unknown=%u\n",
                audit.accepted,audit.rejected,audit.invalid,audit.unknown);
            for(unsigned i=0;i<400;++i)if(audit.unsupported[i])
                fprintf(stderr,"[ROLLBACK-REPLAY] unsupported original ordinal=%u calls=%u\n",i,audit.unsupported[i]);
            if(audit.rejected || audit.invalid || audit.accepted>XBOX_REPLAY_KERNEL_CALL_LIMIT*window){
                fprintf(stderr,"[ROLLBACK-REPLAY] refused before rewind: original batch exceeds kernel admission/budget\n");finish(0);return;
            }
        }
        Doa3InputTapeStats stats={0};doa3_input_tape_stats(tape,&stats);
        fprintf(stderr,"[ROLLBACK-WINDOW] native interval complete: presentations=%u input_frames=%u events=%u reads=%u ports=%X rumble=%u failed=%d\n",
            g_doa3_frames_presented-presented,stats.frames,stats.events,stats.state_reads,stats.ports,stats.rumble_calls,stats.failed);
        /* Token marks which parked boundary the image belongs to. We never
         * execute with the older token/native caller locals: return to end
         * is mandatory. A replay runner must supply its actual continuation. */
        combat_state("endpoint");
        Doa3CheckpointSession *session=doa3_fight_checkpoint_session(fight);
        Doa3CheckpointImage *end=doa3_checkpoint_image_capture(session,window);
        if(!end){fprintf(stderr,"[ROLLBACK-WINDOW] refused before rewind: endpoint capture\n");finish(0);return;}
        {   extern void doa3_fight_checkpoint_delta_report(Doa3FightCheckpoint *,const Doa3CheckpointImage *,
                const Doa3CheckpointImage *,unsigned);
            doa3_fight_checkpoint_delta_report(fight,start,end,window); }
        if(delta_test_on){
            extern int doa3_fight_checkpoint_delta_verify(Doa3FightCheckpoint *,const Doa3CheckpointImage *,
                const Doa3CheckpointImage *,unsigned);
            doa3_fight_checkpoint_delta_verify(fight,start,end,window);delta_test_on=0;
        }
        Doa3CheckpointComparison difference={0};
        Doa3NativeFrame native={&loop,tape,window};
        ULONGLONG verify_started=GetTickCount64();
        int result=0;
        for(unsigned repeat=0;repeat<repeats;++repeat){
            if(repeats>1)fprintf(stderr,"[ROLLBACK-REPEAT] trial=%u sample=%u/%u frames=%u\n",trial,repeat+1,repeats,window);
            int previous_upload_mode=0;
            if(texture_ab){
                /* ABBA / BAAB balances ordering without changing the saved
                 * input tape, resolution or endpoint verification. */
                int force=(repeat==0 || repeat==3) == (trial%2!=0);
                previous_upload_mode=pgraph_d3d11_force_guest_uploads(force);
                fprintf(stderr,"[ROLLBACK-TEXTURE-AB] mode=%s\n",force ? "force-upload":"exact-reuse");
            }
            int previous_packet_mode=0;
            uint64_t bulk_before=0;
            if(packet_ab){
                int scalar=(repeat==0 || repeat==3) == (trial%2!=0);
                previous_packet_mode=pgraph_d3d11_force_scalar_data(scalar);
                bulk_before=pgraph_d3d11_bulk_words();
                fprintf(stderr,"[ROLLBACK-PACKET-AB] mode=%s\n",scalar ? "scalar":"bulk");
            }
            int previous_geometry_mode=0;
            uint64_t geometry_before[4]={0},geometry_after[4]={0};
            if(geometry_ab){
                int rebuild=(repeat==0 || repeat==3)==(trial%2!=0);
                previous_geometry_mode=pgraph_d3d11_force_geometry_rebuild(rebuild);
                pgraph_d3d11_geometry_stats(&geometry_before[0],&geometry_before[1],&geometry_before[2],&geometry_before[3]);
                fprintf(stderr,"[ROLLBACK-GEOMETRY-AB] mode=%s\n",rebuild ? "rebuild":"reuse");
            }
            if(render_ab){
                /* Same recorded input/state, ABBA then BAAB on alternating
                 * trials. The gate is scoped to execution, never recovery. */
                native.suppress_host_draws=(repeat==0 || repeat==3)!=(trial%2!=0);
                fprintf(stderr,"[ROLLBACK-RENDER-AB] mode=%s\n",native.suppress_host_draws ? "host-draws-off":"full-render");
            }
            if(prep_ab){
                native.skip_intermediate_preparation=(repeat==0 || repeat==3)!=(trial%2!=0);
                fprintf(stderr,"[ROLLBACK-PREP-AB] mode=%s\n",native.skip_intermediate_preparation ? "skip-intermediate-preparation":"full-render");
            }
            if(guest_ab){
                /* Both arms use the verified host-preparation skip. Measure
                 * the additional guest-side saving, not the old gain twice. */
                native.skip_intermediate_preparation=1;
                native.skip_intermediate_guest_render=(repeat==0 || repeat==3)!=(trial%2!=0);
                g_doa3_logic_only_arm=native.skip_intermediate_guest_render;
                if(g_doa3_logic_only && !repeat)logic_only_tasks(trial);
                fprintf(stderr,"[ROLLBACK-GUEST-RENDER-AB] mode=%s\n",
                    native.skip_intermediate_guest_render ? "preserve-commands-skip-deformation":"host-preparation-only");
            }
            int render_probe=native.suppress_host_draws || native.skip_intermediate_preparation || native.skip_intermediate_guest_render;
            result=render_probe ? doa3_fight_checkpoint_render_probe(fight,start,0,end,window,
                doa3_native_frame_run,&native,&difference):
                replay ? doa3_fight_checkpoint_replay_check(fight,start,0,end,window,
                doa3_native_frame_run,&native,&difference):
                doa3_fight_checkpoint_rewind_check(fight,start,0,end,window,&difference);
            if(texture_ab)pgraph_d3d11_force_guest_uploads(previous_upload_mode);
            if(geometry_ab){
                pgraph_d3d11_force_geometry_rebuild(previous_geometry_mode);
                pgraph_d3d11_geometry_stats(&geometry_after[0],&geometry_after[1],&geometry_after[2],&geometry_after[3]);
                fprintf(stderr,"[ROLLBACK-GEOMETRY-AB] hits=%llu misses=%llu vertices=%llu resident_draws=%llu\n",
                    (unsigned long long)(geometry_after[0]-geometry_before[0]),
                    (unsigned long long)(geometry_after[1]-geometry_before[1]),
                    (unsigned long long)(geometry_after[2]-geometry_before[2]),
                    (unsigned long long)(geometry_after[3]-geometry_before[3]));
            }
            if(packet_ab){
                pgraph_d3d11_force_scalar_data(previous_packet_mode);
                fprintf(stderr,"[ROLLBACK-PACKET-AB] bulk_words=%llu\n",
                    (unsigned long long)(pgraph_d3d11_bulk_words()-bulk_before));
            }
            if(result<0)fatal("rewind/return verification");
            if(result!=1 && !(render_probe && (result==2 || result==3)))break;
        }
        fprintf(stderr,"[ROLLBACK-WINDOW] %s; %s\n",
            result>0 ? ((render_ab || prep_ab || guest_ab) ? "render A/B completed: CPU/logical state matched; skipped-frame pixels checked separately":"passed: checkpoint comparisons matched"):"refused or recovered to current endpoint",
            replay ? "recorded-input replay trial":"one native interval recorded, no frames replayed");
        fprintf(stderr,"[ROLLBACK-WINDOW] diagnostic_ms=%llu verify_ms=%llu frames=%u\n",
            (unsigned long long)(GetTickCount64()-capture_started),(unsigned long long)(GetTickCount64()-verify_started),window);
        g_doa3_logic_only_arm=0;
        finish(result==1 || ((render_ab || prep_ab || guest_ab) && (result==2 || result==3)));return;
    }
    if(!eligible() || g_xbox_det_active || ds_det_active()){warmup=0;return;}
    if(warmup<(combat ? 480u:120u))++warmup;
    if(warmup<(combat ? 480u:120u) || (combat && !attacking()))return;
    ++trial;window=long_window ? (trial>3 ? 8:4):(combat && trial>3 ? 2:1);completed=0;
    doa3_loop_init(&loop);
    xbox_det_bases bases;xbox_det_current_bases(&bases);xbox_det_begin(&bases);
    epoch=xbox_det_epoch();
    if(!ds_det_begin()){fprintf(stderr,"[ROLLBACK-WINDOW] refused: audio clock ownership\n");finish(0);return;}
    /* Vblank workers enter a different native park when the clock changes:
     * ordinary play blocks on B1A4B1A4, controlled time cooperatively yields.
     * Let that handoff finish BEFORE keeping an image. The scheduler must
     * continue rejecting snapshots across different native park sites. */
    settling=1;settle_frames=0;
    fprintf(stderr,"[ROLLBACK-WINDOW] settling native workers into controlled-clock waits\n");
    xbox_det_frame();ds_det_frame();return;
capture_start:
    capture_started=GetTickCount64();combat_state("start");
    fight=doa3_fight_checkpoint_create(&loop);
    if(fight)start=doa3_checkpoint_image_capture(doa3_fight_checkpoint_session(fight),0);
    if(start)tape=doa3_input_tape_create(window);
    if(!tape || !doa3_input_tape_record(tape,1)){
        fprintf(stderr,"[ROLLBACK-WINDOW] refused before advance: start capture/input recording\n");finish(0);return;
    }
    if(replay && !(auditing=xbox_kernel_replay_audit_begin())){
        fprintf(stderr,"[ROLLBACK-REPLAY] refused before advance: kernel audit ownership\n");finish(0);return;
    }
    {   /* rollback.17 delta snapshot test */
        extern int doa3_fight_checkpoint_delta_begin(void);
        if(delta_test && !doa3_fight_checkpoint_delta_begin())delta_test_on=0; else delta_test_on=delta_test;
    }
    recording=1;presented=g_doa3_frames_presented;
    fprintf(stderr,"[ROLLBACK-WINDOW] start captured; recording %u native intervals\n",window);
    /* Same fixed-rate clock/audio progression as the deterministic session. The
     * original native game runs once between this and the next A64B0 hook. */
    xbox_det_frame();ds_det_frame();
}
