#include "rollback_fight_checkpoint.h"
#include "rollback_input.h"
#include "recomp/recomp_types.h"
#include "kernel/xbox_memory_layout.h"
#include "kernel/xbox_fiber.h"
#include "kernel/xbox_heap.h"
#include "kernel/kernel_stream.h"
#include "kernel/kernel_apc.h"
#include "kernel/kernel_interrupt.h"
#include "kernel/kernel_replay.h"
#include "online/xbox_det.h"
#include "audio/dsound_hle.h"
#include "nv2a/nv2a_queue.h"
#include "nv2a/nv2a_renderer_checkpoint.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
extern unsigned char xbox_current_irql(void);
/* Primary registers were NOT included by the converted-fiber snapshot. */
typedef struct {
    uint32_t schema,regs[16];double fp[8];Doa3LoopState loop;
} FightCpu;
typedef struct {struct Doa3FightCheckpoint *owner;unsigned id;} Binding;
static const char *part_names[]={"files","RAM/CPU","heap","fibers","clock","completions","interrupts","GPU frontend","audio","input"};
struct Doa3FightCheckpoint {
    DWORD owner;uint32_t epoch;int held,files,roundtrip_pinned,full;
    void *ram;size_t ram_bytes;
    Doa3LoopState *loop;
    XboxHeapCheckpoint *heap;
    Nv2aRendererCheckpointSource renderer;
    Binding bindings[DOA3_CP_PARTS];
    Doa3CheckpointSession *session;
};
static int context(const Doa3FightCheckpoint *s){
    return s && s->owner==GetCurrentThreadId() && xbox_fiber_is_primary() &&
        g_xbox_det_active && s->epoch==xbox_det_epoch() && !xbox_current_irql() &&
        s->ram && s->ram==xbox_GetMemoryBase() && s->ram_bytes==xbox_GetMemorySize() &&
        (ptrdiff_t)s->ram==g_xbox_mem_offset && !((unsigned char *)s->ram)[0x24] && doa3_loop_valid(s->loop);
}
static int acquire_impl(void *v,int report){
    Doa3FightCheckpoint *s=v;
    if(!context(s) || s->held)return 0;
    /* The restore-only probe executes no guest work. Keep its physical pins
     * for the entire transaction, while retaining nonrecursive callback entry.
     * Releasing/reacquiring try-locks between restore and verification can
     * otherwise turn ordinary host-thread contention into a fatal test. */
    if(s->roundtrip_pinned){s->held=1;return 1;}
    if(!xbox_det_checkpoint_acquire()){
        if(report)fprintf(stderr,"[ROLLBACK-CHECKPOINT] acquire refused: clock pin\n");return 0;
    }
    if(!ds_rollback_acquire()){
        if(report)fprintf(stderr,"[ROLLBACK-CHECKPOINT] acquire refused: audio pin\n");
        xbox_det_checkpoint_release();return 0;
    }
    s->held=1;return 1;
}
static int acquire(void *v){return acquire_impl(v,1);}
/* Only before the first restore: allow a background audio thread to finish
 * holding its lock. Every failed attempt releases the clock pin. No guest
 * instructions, restores or gate changes run while waiting. The full saved
 * endpoint is still independently compared after acquiring both pins. */
static int acquire_before_rewind(Doa3FightCheckpoint *s){
    for(unsigned attempt=0;attempt<8;++attempt){
        if(!context(s) || s->held || s->roundtrip_pinned)return 0;
        if(acquire_impl(s,attempt==7)){
            if(attempt)fprintf(stderr,"[ROLLBACK-WINDOW] physical pins acquired after %u retries\n",attempt);
            return 1;
        }
        if(attempt<7)Sleep(1);
    }
    return 0;
}
static void release(void *v){
    Doa3FightCheckpoint *s=v;s->held=0;
    if(s->roundtrip_pinned)return;
    ds_rollback_release();xbox_det_checkpoint_release();
}
static uint64_t epoch(void *v){Doa3FightCheckpoint *s=v;return context(s)?s->epoch:0;}
static void cpu_capture(FightCpu *p,Doa3LoopState *loop){
    uint32_t r[]={g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_seh_ebp,g_str_a,g_str_b,
        g_flg_a,g_flg_b,(uint32_t)g_flg_w,(uint32_t)g_flg_test,(uint32_t)g_fp_top,g_x87_cw};
    memset(p,0,sizeof(*p));p->schema=1;memcpy(p->regs,r,sizeof r);memcpy(p->fp,g_fp_stack,sizeof p->fp);p->loop=*loop;
}
static void cpu_restore(const FightCpu *p,Doa3LoopState *loop){
    const uint32_t *r=p->regs;
    g_eax=r[0];g_ecx=r[1];g_edx=r[2];g_esp=r[3];g_ebx=r[4];g_esi=r[5];g_edi=r[6];g_seh_ebp=r[7];
    g_str_a=r[8];g_str_b=r[9];g_flg_a=r[10];g_flg_b=r[11];g_flg_w=(int)r[12];g_flg_test=(int)r[13];
    g_fp_top=(int)r[14];g_x87_cw=(uint16_t)r[15];memcpy(g_fp_stack,p->fp,sizeof p->fp);*loop=p->loop;
}
static int capture_part(void *v,void *out,size_t n){
    Binding *b=v;Doa3FightCheckpoint *s=b->owner;if(!s->held)return 0;
    switch(b->id){
    case DOA3_CP_RAM:{FightCpu cpu;cpu_capture(&cpu,s->loop);memcpy(out,&cpu,sizeof cpu);memcpy((char *)out+sizeof cpu,s->ram,s->ram_bytes);return 1;}
    case DOA3_CP_FILES:return s->full ? xbox_stream_file_full_capture(out,n):xbox_stream_file_checkpoint_capture(out,n);
    case DOA3_CP_HEAP:return xbox_heap_checkpoint_capture(s->heap,out,n);
    case DOA3_CP_FIBERS:return s->full ? xbox_fiber_full_capture(out,n):xbox_fiber_converted_capture(out,n);
    case DOA3_CP_CLOCK:return xbox_det_capture(out);
    case DOA3_CP_COMPLETIONS:return xbox_stream_completion_capture(out,n);
    case DOA3_CP_INTERRUPTS:return xbox_kernel_interrupt_capture(out,n);
    case DOA3_CP_GPU_FRONTEND:return doa3_gpu_frontend_capture(out,n);
    case DOA3_CP_AUDIO:return ds_rollback_capture(out,n);
    case DOA3_CP_INPUT:return doa3_xpp_capture(out,n);
    default:return 0;
    }
}
static int capture(void *v,void *out,size_t n){
    int result=capture_part(v,out,n);
    if(result<=0)fprintf(stderr,"[ROLLBACK-CHECKPOINT] capture refused: %s\n",part_names[((Binding *)v)->id]);
    return result;
}
static int validate_part(void *v,const void *in,size_t n){
    Binding *b=v;Doa3FightCheckpoint *s=b->owner;if(!s->held)return 0;
    switch(b->id){
    case DOA3_CP_RAM:{const FightCpu *p=in;return n==sizeof(*p)+s->ram_bytes && p->schema==1 &&
        p->regs[15]<=UINT16_MAX && doa3_loop_valid(&p->loop);}
    case DOA3_CP_FILES:return s->full ? xbox_stream_file_full_validate(in,n):xbox_stream_file_checkpoint_validate(in,n);
    case DOA3_CP_HEAP:return xbox_heap_checkpoint_validate(s->heap,in,n);
    case DOA3_CP_FIBERS:return s->full ? xbox_fiber_full_validate(in,n):xbox_fiber_converted_validate(in,n);
    case DOA3_CP_CLOCK:return xbox_det_validate(in);
    case DOA3_CP_COMPLETIONS:return xbox_stream_completion_validate(in,n);
    case DOA3_CP_INTERRUPTS:return xbox_kernel_interrupt_validate(in,n);
    case DOA3_CP_GPU_FRONTEND:return doa3_gpu_frontend_validate(in,n);
    case DOA3_CP_AUDIO:return ds_rollback_validate(in,n);
    case DOA3_CP_INPUT:return doa3_xpp_validate(in,n);
    default:return 0;
    }
}
static int validate(void *v,const void *in,size_t n){
    int result=validate_part(v,in,n);
    if(result<=0)fprintf(stderr,"[ROLLBACK-CHECKPOINT] validation refused: %s\n",part_names[((Binding *)v)->id]);
    return result;
}
static int can_restore(void *v){
    Binding *b=v;return b->owner->held && xbox_kernel_replay_owned() && ds_rollback_can_restore();
}
static int restore(void *v,const void *in,size_t n){
    Binding *b=v;Doa3FightCheckpoint *s=b->owner;if(!can_restore(v))return 0;
    switch(b->id){
    case DOA3_CP_RAM:memcpy(s->ram,(const char *)in+sizeof(FightCpu),s->ram_bytes);cpu_restore(in,s->loop);return 1;
    case DOA3_CP_FILES:return s->full ? xbox_stream_file_full_restore(in,n):xbox_stream_file_checkpoint_restore(in,n);
    case DOA3_CP_HEAP:return xbox_heap_checkpoint_restore(s->heap,in,n);
    case DOA3_CP_FIBERS:return s->full ? xbox_fiber_full_restore(in,n):xbox_fiber_converted_restore(in,n);
    case DOA3_CP_CLOCK:return xbox_det_restore(in);
    case DOA3_CP_COMPLETIONS:return xbox_stream_completion_restore(in,n);
    case DOA3_CP_INTERRUPTS:return xbox_kernel_interrupt_restore(in,n);
    case DOA3_CP_GPU_FRONTEND:return doa3_gpu_frontend_restore(in,n);
    case DOA3_CP_AUDIO:return ds_rollback_restore(in,n);
    case DOA3_CP_INPUT:return doa3_xpp_restore(in,n);
    default:return 0;
    }
}
static int g_create_full;
/* rollback.37: full save states. Same parts, but the fibers part records every
 * task slot and recreates the saved game tasks on load. */
Doa3FightCheckpoint *doa3_fight_checkpoint_create_full(Doa3LoopState *loop){
    g_create_full=1;Doa3FightCheckpoint *s=doa3_fight_checkpoint_create(loop);g_create_full=0;return s;
}
Doa3FightCheckpoint *doa3_fight_checkpoint_create(Doa3LoopState *loop){
    Doa3FightCheckpoint *s=calloc(1,sizeof(*s));if(!s)return NULL;
    s->full=g_create_full;
    s->owner=GetCurrentThreadId();s->epoch=xbox_det_epoch();s->loop=loop;
    s->ram=xbox_GetMemoryBase();s->ram_bytes=xbox_GetMemorySize();
    if(s->ram_bytes!=128u*1024u*1024u || !context(s) || !doa3_loop_at_boundary(loop))goto fail;
    s->heap=xbox_heap_checkpoint_create();if(!s->heap)goto fail;
    if(!s->full){if(!xbox_stream_file_checkpoint_begin())goto fail;s->files=1;}
    if(!acquire(s))goto fail;
    int renderer_ok=pgraph_d3d11_rollback_snapshot_source(&s->renderer);release(s);
    if(!renderer_ok)goto fail;
    Doa3CheckpointConfig c={0};c.context=s;c.acquire=acquire;c.release=release;c.epoch=epoch;
    size_t sizes[]={s->full ? xbox_stream_file_full_size():xbox_stream_file_checkpoint_size(),sizeof(FightCpu)+s->ram_bytes,
        xbox_heap_checkpoint_size(),xbox_fiber_converted_snapshot_size(),sizeof(xbox_det_checkpoint),
        xbox_stream_completion_snapshot_size(),sizeof(XboxInterruptSnapshot),sizeof(Nv2aQueueSnapshot),
        ds_rollback_size(),sizeof(Doa3XppSnapshot)};
    for(unsigned i=0;i<DOA3_CP_PARTS;++i){s->bindings[i]=(Binding){s,i};c.parts[i]=(Doa3CheckpointPart){&s->bindings[i],sizes[i],capture,validate,restore,can_restore};}
    c.renderer=s->full ? nv2a_renderer_checkpoint_resource_full(&s->renderer):nv2a_renderer_checkpoint_resource(&s->renderer);
    s->session=doa3_checkpoint_create(&c);if(!s->session)goto fail;
    return s;
fail:
    if(s->files)xbox_stream_file_checkpoint_end();
    xbox_heap_checkpoint_destroy(s->heap);free(s);return NULL;
}
Doa3CheckpointSession *doa3_fight_checkpoint_session(Doa3FightCheckpoint *s)
{return context(s)?s->session:NULL;}
int doa3_fight_checkpoint_destroy(Doa3FightCheckpoint *s){
    if(!s)return 1;
    if(!context(s) || s->held || s->roundtrip_pinned || !doa3_checkpoint_dispose(s->session))return 0;
    if(s->files)xbox_stream_file_checkpoint_end();xbox_heap_checkpoint_destroy(s->heap);free(s);return 1;
}
int doa3_fight_checkpoint_roundtrip(Doa3LoopState *loop,Doa3CheckpointComparison *comparison){
    static Doa3FightCheckpoint *fatal_state;
    if(fatal_state)return -1;
    if(!comparison)return 0;
    Doa3FightCheckpoint *s=doa3_fight_checkpoint_create(loop);if(!s)return 0;
    /* The kernel guard itself briefly takes the clock pin; open it before
     * retaining the transaction's nonrecursive clock/audio pins. */
    if(!xbox_kernel_replay_begin()){
        if(!doa3_fight_checkpoint_destroy(s)){fatal_state=s;return -1;}
        return 0;
    }
    /* Only this no-advance identity test owns a continuous pin. Frame replay
     * must use the ordinary per-operation pins so simulation can execute. */
    if(!acquire(s)){
        if(!xbox_kernel_replay_end(1)){fatal_state=s;return -1;}
        if(!doa3_fight_checkpoint_destroy(s)){fatal_state=s;return -1;}
        return 0;
    }
    s->roundtrip_pinned=1;release(s);
    Doa3CheckpointImage *image=doa3_checkpoint_image_capture(s->session,0);
    int guarding=1,gated=0,result=0;
    const char *stage="capture";
    if(!image)goto done;
    stage="audio gate acquire";
    if(!acquire(s))goto done;
    stage="audio gate begin";
    gated=ds_replay_begin();release(s);if(!gated)goto done;
    uint64_t frame=UINT64_MAX;
    int restored=doa3_checkpoint_image_restore(s->session,image,&frame);
    /* Even a compensated refusal must be independently verified before the
     * output gate closes. No guest instruction executes during this test. */
    stage="restore";
    fprintf(stderr,"[ROLLBACK-CHECKPOINT] restore result=%d frame=%llu poisoned=%d\n",
        restored,(unsigned long long)frame,doa3_checkpoint_poisoned(s->session));
    if(restored<0)goto fatal;
    stage="compare";
    int matches=doa3_checkpoint_image_matches(s->session,image,comparison);
    fprintf(stderr,"[ROLLBACK-CHECKPOINT] compare result=%d\n",matches);
    if(matches==0){
        fprintf(stderr,"[ROLLBACK-CHECKPOINT] differences mask=%03X renderer=%d\n",
            comparison->different_parts,comparison->renderer_different);
        for(unsigned i=0;i<DOA3_CP_PARTS;++i)if(comparison->different_parts&(1u<<i)){
            size_t offset=comparison->first_byte[i];
            fprintf(stderr,"[ROLLBACK-CHECKPOINT] %s first byte=0x%llX\n",part_names[i],(unsigned long long)offset);
            if(i==DOA3_CP_RAM && offset>=sizeof(FightCpu))
                fprintf(stderr,"[ROLLBACK-CHECKPOINT] guest RAM address=0x%08llX\n",(unsigned long long)(offset-sizeof(FightCpu)));
        }
    }
    if(matches!=1)goto fatal;
    result=restored==1 && frame==0;
    stage="audio gate end acquire";
    if(!acquire(s))goto fatal;
    stage="audio gate end";
    int ended=ds_replay_end(!result);release(s);if(!ended)goto fatal;gated=0;
done:
    if(!result)fprintf(stderr,"[ROLLBACK-CHECKPOINT] safely refused at %s\n",stage);
    stage="image discard";
    if(image && !doa3_checkpoint_image_discard(s->session,image))goto fatal;
    stage="kernel guard end";
    if(guarding && !xbox_kernel_replay_end(!result))goto fatal;
    s->roundtrip_pinned=0;
    ds_rollback_release();xbox_det_checkpoint_release();
    stage="binding destroy";
    if(!doa3_fight_checkpoint_destroy(s))goto fatal;
    return result;
fatal:
    fprintf(stderr,"[ROLLBACK-CHECKPOINT] fatal stage=%s\n",stage);fflush(stderr);
    (void)gated;fatal_state=s;return -1;
}

/* ---- doa3.1-rollback: render-skip memory map (diagnostic) ----------------
 * Every differing guest RAM range (coalesced across gaps under 64 bytes),
 * labelled with the push-buffer ring and the D3D device block. The aim is to
 * learn which memory a skipped render leaves different, so it can be shown to
 * be render-only. Nothing is excluded from the comparison here. */
extern volatile uint32_t g_doa3_pb_dev;   /* recomp_manual.c, last KickOff device */
/* Known render-only memory (labels only; nothing is excluded):
 *   push-buffer ring       device +0x24 .. +0x28 (GPU commands)
 *   D3D device             device block (write cursor, fences, state shadow)
 *   deform scratch         0x587FF0..0x588010, used only by 0x52046
 *   fence 0x9B23A0         D3D fence from 0x1DC740 (0x1E28B0) each frame
 *   render arenas          0xA538F0..0xAD38F0, list block 0xAD38F0..0xAD8A78,
 *                          0xAD8A78..0xB58A78 and 0xB58A88..0xC58A88, with their
 *                          cursors (0xAD38F8/FC, 0xB58A78.., 0xC58A88..0xC58A90):
 *                          0x180490 resets them all every frame; 0x17DD20 /
 *                          0x17E1D0 / 0x1805E0 / 0x17BEF0 allocate */
static const char *diff_label(uint32_t a)
{
    uint32_t dev=g_doa3_pb_dev;
    if(dev && dev<0x08000000u){
        uint32_t lo=MEM32(dev+0x24),hi=MEM32(dev+0x28)+4;
        if(a>=lo && a<hi)return "push-buffer ring";
        if(a>=dev && a<dev+0x2400)return "D3D device";
    }
    if(a>=0x587FF0u && a<0x588010u)return "deform scratch";
    if(a>=0x9B23A0u && a<0x9B23A4u)return "fence 0x9B23A0";
    /* rollback.15: 180490 resets all of these every frame, before the task
     * scheduler runs: per-frame render arenas and their cursors. */
    if(a>=0xA538F0u && a<0xAD38F0u)return "render arena (0xA538F0)";
    if(a>=0xAD38F0u && a<0xAD8A78u)return "render list block (0xAD38F0)";
    if(a>=0xAD8A78u && a<0xB58A88u)return "render arena";
    if(a>=0xB58A88u && a<0xC58A94u)return "render arena (0xB58A88)";
    return "";
}
/* rollback.7: what the differing dwords of an unlabelled range look like.
 * A fence stamp is a value at or below its image's GPU reference counter
 * and within 0x8000 of it (D3D writes the counter into a resource's Lock
 * word each time a draw uses it, so skipped draws leave older stamps). A
 * push-buffer pointer points into the ring. Stack ranges name the fiber and
 * whether the bytes are below its saved stack pointer (dead). */
/* rollback.12: totals of the last RAM diff map, for the logic-only test. */
size_t g_doa3_diff_unexplained_bytes,g_doa3_diff_unexplained_ranges;
size_t g_doa3_diff_fiber_unexplained;
static uint32_t rd32(const unsigned char *p,size_t n,size_t off){uint32_t v=0;if(off+4<=n)memcpy(&v,p+off,4);return v;}
static void diff_map(unsigned part,const unsigned char *a,const unsigned char *b,size_t n)
{
    static int lines;
    size_t i=0,ranges=0,bytes=0,other_ranges=0,other_bytes=0,unexplained_ranges=0,unexplained_bytes=0;
    const size_t hdr=sizeof(FightCpu);
    uint32_t dev=g_doa3_pb_dev,lo=0,hi=0,ctr_at=0,ca=0,cb=0;
    if(dev && dev<0x08000000u){lo=MEM32(dev+0x24);hi=MEM32(dev+0x28)+4;}
    fprintf(stderr,"[ROLLBACK-DIFFMAP] part=%s bytes=%zu\n",part_names[part],n);
    if(part==DOA3_CP_FIBERS){
        /* rollback.15: name each differing fiber-snapshot byte. The saved
         * SEH-frame global (r_sehebp) is the recompiler's inherited-frame
         * register: whatever the last function before the park left in it. */
        size_t odd=0;
        for(size_t k=0;k<n;++k)if(a[k]!=b[k]){
            int fiber=-1;const char *field=xbox_fiber_snapshot_field(k,&fiber);
            if(!field || (strcmp(field,"r_sehebp") && strcmp(field,"r_fp_stack")))++odd;
            if(lines<600){++lines;fprintf(stderr,"[ROLLBACK-DIFFMAP]   fibers +%zX: fiber %d field %s\n",k,fiber,field ? field:"?");}
        }
        g_doa3_diff_fiber_unexplained=odd;
    }
    if(part==DOA3_CP_RAM && lo>=0x1000u){
        ctr_at=lo-0x1000u;ca=rd32(a,n,hdr+ctr_at);cb=rd32(b,n,hdr+ctr_at);
        fprintf(stderr,"[ROLLBACK-DIFFMAP] GPU reference counter (ring - 0x1000) @%08X: reference %X replay %X\n",ctr_at,ca,cb);
    }
    while(i<n){
        if(a[i]==b[i]){++i;continue;}
        size_t start=i,end=i+1,gap=0;
        for(size_t j=i+1;j<n && gap<64;++j){ if(a[j]!=b[j]){end=j+1;gap=0;} else ++gap; }
        size_t diff=0;for(size_t j=start;j<end;++j)diff+=a[j]!=b[j];
        ++ranges;bytes+=diff;
        if(part==DOA3_CP_RAM && start>=hdr){
            uint32_t ga=(uint32_t)(start-hdr);
            const char *lab=diff_label(ga);
            char what[160]="";int fib=-1;uint32_t routine=0;int stk=0,explained=0;
            if(!*lab){
                unsigned dw=0,fence=0,ptr=0;
                for(size_t j=start&~(size_t)3;j<end;j+=4){
                    uint32_t va=rd32(a,n,j),vb=rd32(b,n,j);
                    if(va==vb)continue;
                    ++dw;
                    if(ca && va<=ca && va+0x8000u>ca && vb<=cb && vb+0x8000u>cb)++fence;
                    else if(lo && va>=lo && va<hi && vb>=lo && vb<hi)++ptr;
                }
                stk=xbox_fiber_stack_of(ga,&fib,&routine);
                if(stk)snprintf(what,sizeof what,"fiber %d (routine %08X) %s stack; ",fib,routine,stk==1 ? "dead":"live");
                snprintf(what+strlen(what),sizeof what-strlen(what),"%u differing dwords: %u fence stamps, %u push-buffer pointers",dw,fence,ptr);
                explained=stk==1 || (dw && fence+ptr==dw);
                other_ranges++;other_bytes+=diff;
                if(!explained){unexplained_ranges++;unexplained_bytes+=diff;}
            }
            if(lines<600){
                ++lines;
                fprintf(stderr,"[ROLLBACK-DIFFMAP]   guest %08X-%08X (%zu bytes differ) %s%s%s\n",
                        ga,(uint32_t)(end-hdr)-1,diff,lab,*what ? what:"",(*what && !explained) ? " -- UNEXPLAINED":"");
                if(!*lab && !explained){   /* both values, dword-aligned, first 32 bytes */
                    size_t s0=start&~(size_t)3,s1=s0+32<end ? s0+32:((end+3)&~(size_t)3);
                    char la[200],lb[200];int pa=0,pb=0;
                    for(size_t j=s0;j<s1 && j+4<=n;j+=4){
                        uint32_t va,vb;memcpy(&va,a+j,4);memcpy(&vb,b+j,4);
                        pa+=snprintf(la+pa,sizeof la-pa," %08X",va);pb+=snprintf(lb+pb,sizeof lb-pb," %08X",vb);
                    }
                    fprintf(stderr,"[ROLLBACK-DIFFMAP]     reference @%08X:%s\n",(uint32_t)(s0-hdr),la);
                    fprintf(stderr,"[ROLLBACK-DIFFMAP]     replay    @%08X:%s\n",(uint32_t)(s0-hdr),lb);
                }
            }
        }else if(lines<600){
            ++lines;
            fprintf(stderr,"[ROLLBACK-DIFFMAP]   offset %zX-%zX (%zu bytes differ)%s\n",
                    start,end-1,diff,part==DOA3_CP_RAM ? " CPU/loop header":"");
        }
        i=end;
    }
    fprintf(stderr,"[ROLLBACK-DIFFMAP] part=%s ranges=%zu differing_bytes=%zu\n",part_names[part],ranges,bytes);
    if(part==DOA3_CP_RAM){
        fprintf(stderr,"[ROLLBACK-DIFFMAP] outside the labelled render-only memory: ranges=%zu differing_bytes=%zu\n",other_ranges,other_bytes);
        fprintf(stderr,"[ROLLBACK-DIFFMAP] not fence stamps, push-buffer pointers or dead stack: ranges=%zu differing_bytes=%zu\n",unexplained_ranges,unexplained_bytes);
        g_doa3_diff_unexplained_bytes=unexplained_bytes;g_doa3_diff_unexplained_ranges=unexplained_ranges;
    }
    fflush(stderr);
}
/* rollback.16 diagnostic: how much guest RAM a recorded window changed,
 * per 4 KB page and per 256-byte block (a delta snapshot's size), split
 * into labelled render-only memory, fiber stacks and the rest. */
void doa3_fight_checkpoint_delta_report(Doa3FightCheckpoint *s,const Doa3CheckpointImage *a,
    const Doa3CheckpointImage *b,unsigned frames)
{
    size_t na=0,nb=0;
    const unsigned char *pa=doa3_checkpoint_image_part(s->session,a,DOA3_CP_RAM,&na);
    const unsigned char *pb=doa3_checkpoint_image_part(s->session,b,DOA3_CP_RAM,&nb);
    if(!pa || !pb || na!=nb || na<sizeof(FightCpu))return;
    const size_t hdr=sizeof(FightCpu),ram=na-hdr;
    size_t pages[3]={0},blocks[3]={0};
    struct { uint32_t lo; size_t pages; } top[16];unsigned ntop=0;
    for(size_t pg=0;pg<ram;pg+=4096){
        size_t len=ram-pg<4096 ? ram-pg:4096;
        if(!memcmp(pa+hdr+pg,pb+hdr+pg,len))continue;
        uint32_t ga=(uint32_t)pg;int fib;uint32_t routine;
        int cls=*diff_label(ga) ? 0:xbox_fiber_stack_of(ga,&fib,&routine) ? 1:2;
        ++pages[cls];
        for(size_t k=0;k<len;k+=256){
            size_t l=len-k<256 ? len-k:256;
            if(memcmp(pa+hdr+pg+k,pb+hdr+pg+k,l))++blocks[cls];
        }
        if(cls==2){   /* group the rest by 1 MB to show where it lives */
            uint32_t mb=ga&0xFFF00000u;unsigned t;
            for(t=0;t<ntop && top[t].lo!=mb;++t){}
            if(t==ntop && ntop<16){top[ntop].lo=mb;top[ntop].pages=0;++ntop;}
            if(t<ntop)++top[t].pages;
        }
    }
    fprintf(stderr,"[ROLLBACK-DELTA] %u frames changed %zu pages (%zu KB) in 4 KB pages, %zu KB in 256-byte blocks: "
        "render-only %zu pages, fiber stacks %zu pages, other %zu pages (%zu KB in blocks)\n",
        frames,pages[0]+pages[1]+pages[2],(pages[0]+pages[1]+pages[2])*4,(blocks[0]+blocks[1]+blocks[2])/4,
        pages[0],pages[1],pages[2],blocks[2]/4);
    fprintf(stderr,"[ROLLBACK-DELTA]   other pages by MB:");
    for(unsigned t=0;t<ntop;++t)fprintf(stderr," %08X:%zu",top[t].lo,top[t].pages);
    fprintf(stderr,"\n");
}
/* rollback.17, DOA3_ROLLBACK_DELTA_TEST=1: page-protection delta snapshots
 * run alongside the full checkpoint. Start tracking at the window's start
 * boundary (render arenas and the push-buffer ring untracked). */
#include "kernel/xbox_ram_delta.h"
int doa3_fight_checkpoint_delta_begin(void)
{
    uint32_t dev=g_doa3_pb_dev;
    if(dev && dev<0x08000000u)xbox_ram_delta_untrack(MEM32(dev+0x24),MEM32(dev+0x28)+4);
    xbox_ram_delta_untrack(0xA538F0u,0xC58A94u);
    LARGE_INTEGER f,t0,t1;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t0);
    int ok=xbox_ram_delta_begin();
    QueryPerformanceCounter(&t1);
    fprintf(stderr,"[ROLLBACK-DELTA] tracking %s (protect %.2f ms)\n",ok ? "started":"FAILED",
        1000.0*(double)(t1.QuadPart-t0.QuadPart)/(double)f.QuadPart);
    return ok;
}
void doa3_fight_checkpoint_delta_boundary(unsigned interval)
{
    XboxRamDeltaStats st;
    int ok=xbox_ram_delta_boundary();
    xbox_ram_delta_stats(&st);
    fprintf(stderr,"[ROLLBACK-DELTA] boundary %u: %.3f ms, copied %u hot pages (%u KB), cooled %u, first writes %u (+%u through mirrors), "
        "records %u, pool %u of %u pages%s\n",interval,st.boundary_ms,st.copied,st.copied*4,st.cooled,st.faults,st.mirror_faults,
        st.records,st.pool_used,st.pool_pages,ok ? "":" OVERFLOW");
}
/* At the endpoint: rewind `back` records with the deltas alone, compare
 * every tracked page with the full start image, then put the endpoint's
 * RAM back from the full end image and stop tracking. */
int doa3_fight_checkpoint_delta_verify(Doa3FightCheckpoint *s,const Doa3CheckpointImage *start,
    const Doa3CheckpointImage *end,unsigned back)
{
    size_t na=0,nb=0;
    const unsigned char *pa=doa3_checkpoint_image_part(s->session,start,DOA3_CP_RAM,&na);
    const unsigned char *pb=doa3_checkpoint_image_part(s->session,end,DOA3_CP_RAM,&nb);
    const size_t hdr=sizeof(FightCpu);
    unsigned char *ram=(unsigned char *)xbox_GetMemoryBase();
    int result=0;
    if(!pa || !pb || na!=nb || na-hdr!=xbox_GetMemorySize()){xbox_ram_delta_end();return 0;}
    LARGE_INTEGER f,t0,t1;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t0);
    int restored=xbox_ram_delta_restore(back);
    QueryPerformanceCounter(&t1);
    double ms=1000.0*(double)(t1.QuadPart-t0.QuadPart)/(double)f.QuadPart;
    size_t bad=0,untracked_diff=0;uint32_t first=0;
    if(restored){
        for(size_t pg=0;pg+4096<=na-hdr;pg+=4096){
            if(!memcmp(ram+pg,pa+hdr+pg,4096))continue;
            if(!xbox_ram_delta_tracked((uint32_t)pg)){++untracked_diff;continue;}
            if(!bad)first=(uint32_t)pg;
            ++bad;
        }
        result=!bad;
    }
    fprintf(stderr,"[ROLLBACK-DELTA] rewind %u boundaries from the deltas: %s in %.3f ms; tracked pages differing from the full start image: %zu%s (first %08X); untracked pages differing: %zu\n",
        back,restored ? "restored":"REFUSED",ms,bad,bad ? " -- MISMATCH":"",first,untracked_diff);
    xbox_ram_delta_end();
    memcpy(ram,pb+hdr,na-hdr);   /* back to the endpoint exactly */
    if(memcmp(ram,pb+hdr,na-hdr))fprintf(stderr,"[ROLLBACK-DELTA] endpoint RAM copy-back failed\n");
    return result;
}
void doa3_fight_checkpoint_diff_map_enable(void)
{
    extern void (*g_doa3_checkpoint_diff_hook)(unsigned,const unsigned char *,const unsigned char *,size_t);
    g_doa3_checkpoint_diff_hook=diff_map;
}

static double diagnostic_ms(void){
    LARGE_INTEGER count,frequency;QueryPerformanceCounter(&count);QueryPerformanceFrequency(&frequency);
    return (double)count.QuadPart*1000.0/(double)frequency.QuadPart;
}
static int visit(Doa3FightCheckpoint *s,
    const Doa3CheckpointImage *start,uint64_t first,
    const Doa3CheckpointImage *end,uint64_t last,Doa3CheckpointComparison *difference,
    int (*advance)(void *),void *advance_context,int pixel_probe){
    if(!context(s) || s->held || s->roundtrip_pinned || !start || !end ||
       !difference || first>=last || doa3_checkpoint_poisoned(s->session)){
        fprintf(stderr,"[ROLLBACK-WINDOW] refused before rewind: context/arguments\n");return 0;
    }
    if(!xbox_kernel_replay_begin()){
        fprintf(stderr,"[ROLLBACK-WINDOW] refused before rewind: kernel guard/clock pin\n");return 0;
    }
    if(!acquire_before_rewind(s)){
        fprintf(stderr,"[ROLLBACK-WINDOW] refused before rewind: physical pins\n");
        return xbox_kernel_replay_end(1) ? 0:-1;
    }
    s->roundtrip_pinned=1;release(s);
    const char *stage="endpoint preflight";
    int result=0,gated=0;
    double restore_ms=0,replay_ms=0,compare_ms=0,recovery_ms=0,t=0;
    uint64_t frame=UINT64_MAX;
    if(doa3_checkpoint_image_matches(s->session,end,difference)!=1)goto done;
    stage="audio gate";
    if(!acquire(s))goto done;
    gated=ds_replay_begin();release(s);if(!gated)goto done;
    stage="earlier restore";
    t=diagnostic_ms();
    int restored=doa3_checkpoint_image_restore(s->session,start,&frame);
    fprintf(stderr,"[ROLLBACK-WINDOW] earlier restore=%d frame=%llu\n",restored,(unsigned long long)frame);
    if(restored<0)goto fatal;
    if(restored==1 && frame==first){
        int equal=doa3_checkpoint_image_matches(s->session,start,difference);
        fprintf(stderr,"[ROLLBACK-WINDOW] earlier compare=%d mask=%03X renderer=%d\n",
            equal,difference->different_parts,difference->renderer_different);
        result=equal==1;
    }
    restore_ms=diagnostic_ms()-t;
    if(result && advance){
        /* Workers and audio stepping require unpinned clock/audio state. The
         * output gate and kernel guard remain owned throughout execution. */
        s->roundtrip_pinned=0;ds_rollback_release();xbox_det_checkpoint_release();
        stage="native interval";
        t=diagnostic_ms();
        result=advance(advance_context);
        replay_ms=diagnostic_ms()-t;t=diagnostic_ms();
        stage="replay verification pin";
        if(!acquire(s))goto fatal;
        s->roundtrip_pinned=1;release(s);
        if(result){
            int equal=doa3_checkpoint_image_matches(s->session,end,difference);
            fprintf(stderr,"[ROLLBACK-REPLAY] endpoint compare=%d mask=%03X renderer=%d\n",
                equal,difference->different_parts,difference->renderer_different);
            for(unsigned i=0;i<DOA3_CP_PARTS;++i)if(difference->different_parts&(1u<<i))
                fprintf(stderr,"[ROLLBACK-REPLAY] %s first byte=0x%llX\n",part_names[i],
                    (unsigned long long)difference->first_byte[i]);
            result=equal==1;
            if(pixel_probe && equal==0 && !difference->different_parts &&
               difference->renderer_different && difference->renderer_state_equal){
                result=2;
                fprintf(stderr,"[ROLLBACK-RENDER-AB] CPU and logical renderer state matched; GPU pixels differ (diagnostic only)\n");
            }
            {   /* rollback.12, logic-only resimulation test: the replay skipped
                 * the render tasks on hidden frames. Accept it as a logic match
                 * when only RAM and the GPU front end differ, and every
                 * differing RAM byte is render bookkeeping (labelled render
                 * memory, fence stamps, push-buffer pointers or dead stack). */
                extern int g_doa3_logic_only,g_doa3_logic_only_arm;
                extern size_t g_doa3_diff_unexplained_bytes;
                extern size_t g_doa3_diff_fiber_unexplained;
                const unsigned render_parts=(1u<<DOA3_CP_RAM)|(1u<<DOA3_CP_GPU_FRONTEND)|(1u<<DOA3_CP_FIBERS);
                if(pixel_probe && g_doa3_logic_only && g_doa3_logic_only_arm && equal==0){
                    int logic=!(difference->different_parts&~render_parts) &&
                        (!(difference->different_parts&(1u<<DOA3_CP_RAM)) || !g_doa3_diff_unexplained_bytes) &&
                        (!(difference->different_parts&(1u<<DOA3_CP_FIBERS)) || !g_doa3_diff_fiber_unexplained);
                    fprintf(stderr,"[ROLLBACK-LOGIC-ONLY] %s: differing parts %03X, unexplained RAM bytes %zu, renderer logical state %s\n",
                        logic ? "LOGIC MATCHED (only render bookkeeping differs)":"LOGIC DIFFERS",
                        difference->different_parts,g_doa3_diff_unexplained_bytes,
                        difference->renderer_state_equal ? "same":"differs (render-only)");
                    if(logic)result=3;
                }
            }
            if(pixel_probe)fprintf(stderr,"[ROLLBACK-RENDER-AB] logical_renderer_equal=%d\n",difference->renderer_state_equal);
        }
        compare_ms=diagnostic_ms()-t;
    }
    /* Even a rejected earlier image must return through the independently
     * verified current endpoint. Never resume native caller locals at start. */
    stage="endpoint recovery";
    t=diagnostic_ms();
    Doa3CheckpointComparison recovery={0};
    if(doa3_checkpoint_image_restore(s->session,end,&frame)!=1 || frame!=last ||
       doa3_checkpoint_image_matches(s->session,end,&recovery)!=1)goto fatal;
    fprintf(stderr,"[ROLLBACK-WINDOW] current endpoint restored and matched frame=%llu\n",(unsigned long long)frame);
    recovery_ms=diagnostic_ms()-t;
    stage="audio gate end";
    if(!acquire(s))goto fatal;
    int ended=ds_replay_end(!result);release(s);if(!ended)goto fatal;gated=0;
done:
    if(!result)fprintf(stderr,"[ROLLBACK-WINDOW] refused or recovered at stage=%s\n",stage);
    if(advance)fprintf(stderr,"[ROLLBACK-TIMING] frames=%llu restore_start_ms=%.3f replay_ms=%.3f compare_end_ms=%.3f recover_end_ms=%.3f\n",
        (unsigned long long)(last-first),restore_ms,replay_ms,compare_ms,recovery_ms);
    if(!xbox_kernel_replay_end(!result))goto fatal;
    s->roundtrip_pinned=0;ds_rollback_release();xbox_det_checkpoint_release();
    return result;
fatal:
    fprintf(stderr,"[ROLLBACK-WINDOW] fatal stage=%s audio_gate=%d\n",stage,gated);fflush(stderr);
    return -1;
}
/* rollback.31: load a kept full image and STAY there (a save state, the
 * first step toward the netplay state). Same transaction as visit(): kernel
 * guard, physical pins, audio output gate, restore, independent comparison
 * with the image; but no return to the current endpoint. A refused restore
 * is compensated by the session (the current state is kept). 1 loaded and
 * verified, 0 refused (still at the current state), -1 fatal. */
int doa3_fight_checkpoint_load(Doa3FightCheckpoint *s,const Doa3CheckpointImage *image,uint64_t expect,
    Doa3CheckpointComparison *difference)
{
    if(!context(s) || s->held || s->roundtrip_pinned || !image || !difference || doa3_checkpoint_poisoned(s->session)){
        fprintf(stderr,"[STATE] load refused: context/arguments\n");return 0;
    }
    if(!xbox_kernel_replay_begin()){fprintf(stderr,"[STATE] load refused: kernel guard/clock pin\n");return 0;}
    if(!acquire_before_rewind(s)){
        fprintf(stderr,"[STATE] load refused: physical pins\n");
        return xbox_kernel_replay_end(1) ? 0:-1;
    }
    s->roundtrip_pinned=1;release(s);
    const char *stage="audio gate";
    int result=0,gated=0;uint64_t frame=UINT64_MAX;
    if(!acquire(s))goto done;
    gated=ds_replay_begin();release(s);if(!gated)goto done;
    stage="restore";
    double t=diagnostic_ms();
    int restored=doa3_checkpoint_image_restore(s->session,image,&frame);
    if(restored<0)goto fatal;
    if(restored==1 && frame==expect){
        int equal=doa3_checkpoint_image_matches(s->session,image,difference);
        fprintf(stderr,"[STATE] loaded frame %llu in %.2f ms; compare with the saved image=%d mask=%03X renderer=%d\n",
            (unsigned long long)frame,diagnostic_ms()-t,equal,difference->different_parts,difference->renderer_different);
        for(unsigned i=0;i<DOA3_CP_PARTS;++i)if(difference->different_parts&(1u<<i)){
            size_t off=difference->first_byte[i];
            fprintf(stderr,"[STATE]   %s differs, first byte 0x%llX",part_names[i],(unsigned long long)off);
            if(i==DOA3_CP_RAM && off>=sizeof(FightCpu))fprintf(stderr," (guest 0x%08llX)",(unsigned long long)(off-sizeof(FightCpu)));
            fprintf(stderr,"\n");
        }
        /* rollback.52: the compare is a check of the load, not part of it;
         * the restore already succeeded (a fight intro loaded over the
         * boot movies' state failed the compare's own capture, and that
         * stopped the game). */
        if(equal<0)fprintf(stderr,"[STATE] the loaded state could not be compared with the saved image; kept\n");
        result=1;   /* a mismatch is reported, but the state was restored */
    }else fprintf(stderr,"[STATE] restore=%d frame=%llu (expected %llu): kept the current state\n",
        restored,(unsigned long long)frame,(unsigned long long)expect);
    if(!result)stage="restore";
    if(!acquire(s))goto fatal;
    /* rollback.32: a load ends at a different audio state than the gate
     * began with, by design: commit it (end() demands the same state). A
     * refused load was compensated back to the start: end() as usual. */
    {int ended=result ? ds_replay_commit():ds_replay_end(1);release(s);if(!ended){stage="audio gate end";goto fatal;}}
    gated=0;
done:
    if(!result)fprintf(stderr,"[STATE] load refused at %s\n",stage);
    if(!xbox_kernel_replay_end(!result))goto fatal;
    s->roundtrip_pinned=0;ds_rollback_release();xbox_det_checkpoint_release();
    return result;
fatal:
    fprintf(stderr,"[STATE] FATAL at %s (audio gate %d); state uncertain\n",stage,gated);fflush(stderr);
    return -1;
}
int doa3_fight_checkpoint_rewind_check(Doa3FightCheckpoint *s,
    const Doa3CheckpointImage *start,uint64_t first,
    const Doa3CheckpointImage *end,uint64_t last,Doa3CheckpointComparison *difference){
    return visit(s,start,first,end,last,difference,NULL,NULL,0);
}
int doa3_fight_checkpoint_replay_check(Doa3FightCheckpoint *s,
    const Doa3CheckpointImage *start,uint64_t first,
    const Doa3CheckpointImage *end,uint64_t last,
    int (*advance)(void *),void *advance_context,Doa3CheckpointComparison *difference){
    if(!advance)return 0;
    return visit(s,start,first,end,last,difference,advance,advance_context,0);
}
int doa3_fight_checkpoint_render_probe(Doa3FightCheckpoint *s,
    const Doa3CheckpointImage *start,uint64_t first,
    const Doa3CheckpointImage *end,uint64_t last,
    int (*advance)(void *),void *advance_context,Doa3CheckpointComparison *difference){
    if(!advance)return 0;
    return visit(s,start,first,end,last,difference,advance,advance_context,1);
}

/* ---- rollback.18: lean per-frame saves and the sync test -----------------
 * A lean save keeps every checkpoint part that is game state -- files,
 * heap, fibers, clock, completions, interrupts, audio, input and the CPU /
 * loop header -- with no hashing or validation copies. Guest RAM comes from
 * the delta tracker (one record per boundary). The GPU side is render
 * output and is never rolled back: the GPU front end and host renderer are
 * not saved, and the push-buffer ring, render arenas, D3D device block,
 * GPU reference counter and D3D fence keep their current contents across a
 * restore, so guest D3D stays consistent with the GPU it drives. */
extern int g_xbox_fiber_full_quiet;
#define LEAN_RING 16u
#define LEAN_POOL (LEAN_RING + 2u)
#define CMP_MAX_PAGES 4096u
typedef struct { uint64_t gen; unsigned refs; unsigned char *buf; } LeanPoolSlot;
typedef struct { int valid; unsigned long long seq; unsigned char *buf; int heap_slot, file_slot; } LeanSlot;
static LeanSlot lean[LEAN_RING];
static LeanPoolSlot heap_pool[LEAN_POOL], file_pool[LEAN_POOL];
static int heap_last = -1, file_last = -1, lean_use_file_pool;
static int cmp_heap_slot = -1, cmp_file_slot = -1;
static size_t lean_size[DOA3_CP_PARTS],lean_off[DOA3_CP_PARTS],lean_bytes;
static unsigned char *cmp_parts;static uint32_t *cmp_page_list;static unsigned char *cmp_pages;static unsigned cmp_npages;
static uint32_t lean_dev;
static double lean_save_ms_sum;static unsigned lean_save_n,lean_save_refused;
static int lean_part_timing = -1;
#define LEAN_SKIP(i) ((i)==DOA3_CP_GPU_FRONTEND)
static int lean_pooled_part(unsigned i)
{
    return i==DOA3_CP_HEAP || (lean_use_file_pool && i==DOA3_CP_FILES);
}
static void pool_release(LeanPoolSlot *pool,int *idx)
{
    if(*idx>=0 && *idx<(int)LEAN_POOL){
        if(pool[*idx].refs)--pool[*idx].refs;
        *idx=-1;
    }
}
static int pool_alloc(LeanPoolSlot *pool)
{
    for(int i=0;i<(int)LEAN_POOL;++i)if(!pool[i].refs)return i;
    return -1;
}
/* The clock / audio pins are try-locks a host thread can hold for a moment;
 * inside a rollback transaction a refusal is never final, so retry. */
static int acquire_patient(Doa3FightCheckpoint *s)
{
    for(unsigned attempt=0;attempt<200;++attempt){
        if(acquire_impl(s,attempt==199))return 1;
        if(!context(s) || s->held)return 0;
        Sleep(attempt<20 ? 0:1);
    }
    return 0;
}
static double now_ms(void){
    static double scale;
    if(!scale){LARGE_INTEGER f;QueryPerformanceFrequency(&f);scale=1000.0/(double)f.QuadPart;}
    LARGE_INTEGER c;QueryPerformanceCounter(&c);return (double)c.QuadPart*scale;
}
int doa3_fight_lean_begin(Doa3FightCheckpoint *s)
{
    /* rollback.73: a full binding (sync test across whole matches) keeps
     * full file and fiber records, so a rollback can cross a task created or
     * ended in between (round changes, KO, replay). */
    size_t sizes[]={s->full ? xbox_stream_file_full_size():xbox_stream_file_checkpoint_size(),sizeof(FightCpu),
        xbox_heap_checkpoint_size(),xbox_fiber_converted_snapshot_size(),sizeof(xbox_det_checkpoint),
        xbox_stream_completion_snapshot_size(),sizeof(XboxInterruptSnapshot),sizeof(Nv2aQueueSnapshot),
        ds_rollback_size(),sizeof(Doa3XppSnapshot)};
    if(lean_part_timing<0){const char *e=getenv("DOA3_LEAN_PROFILE");lean_part_timing=e && e[0]=='1';}
    lean_use_file_pool=s->full!=0;
    lean_bytes=0;
    for(unsigned i=0;i<DOA3_CP_PARTS;++i){
        lean_size[i]=sizes[i];
        lean_off[i]=lean_bytes;
        if(!LEAN_SKIP(i) && !lean_pooled_part(i))lean_bytes+=(sizes[i]+15)&~(size_t)15;
    }
    for(unsigned i=0;i<LEAN_RING;++i){
        free(lean[i].buf);lean[i].buf=calloc(1,lean_bytes ? lean_bytes:16);
        lean[i].valid=0;lean[i].heap_slot=-1;lean[i].file_slot=-1;
        if(!lean[i].buf)return 0;
    }
    for(unsigned i=0;i<LEAN_POOL;++i){
        free(heap_pool[i].buf);heap_pool[i].buf=malloc(lean_size[DOA3_CP_HEAP]);
        heap_pool[i].refs=0;heap_pool[i].gen=0;
        if(!heap_pool[i].buf)return 0;
        free(file_pool[i].buf);file_pool[i].buf=lean_use_file_pool ? malloc(lean_size[DOA3_CP_FILES]):NULL;
        file_pool[i].refs=0;file_pool[i].gen=0;
        if(lean_use_file_pool && !file_pool[i].buf)return 0;
    }
    heap_last=file_last=cmp_heap_slot=cmp_file_slot=-1;
    free(cmp_parts);cmp_parts=malloc(lean_bytes ? lean_bytes:16);
    if(!cmp_page_list)cmp_page_list=malloc(CMP_MAX_PAGES*sizeof(uint32_t));
    if(!cmp_pages)cmp_pages=malloc((size_t)CMP_MAX_PAGES*4096u);
    if(!cmp_parts || !cmp_page_list || !cmp_pages)return 0;
    lean_dev=g_doa3_pb_dev;
    if(lean_dev && lean_dev<0x08000000u)xbox_ram_delta_untrack(MEM32(lean_dev+0x24),MEM32(lean_dev+0x28)+4);
    xbox_ram_delta_untrack(0xA538F0u,0xC58A94u);
    lean_save_ms_sum=0;lean_save_n=lean_save_refused=0;
    return xbox_ram_delta_begin();
}
static double lean_part_ms[DOA3_CP_PARTS],lean_delta_ms;
static int lean_capture(Doa3FightCheckpoint *s,LeanSlot *slot)
{
    unsigned char *out=slot->buf;
    if(!acquire_patient(s))return 0;
    int ok=1;
    for(unsigned i=0;i<DOA3_CP_PARTS && ok;++i){
        if(LEAN_SKIP(i))continue;
        if(i==DOA3_CP_RAM){FightCpu cpu;cpu_capture(&cpu,s->loop);memcpy(out+lean_off[i],&cpu,sizeof cpu);continue;}
        double t=lean_part_timing ? now_ms():0;
        if(i==DOA3_CP_HEAP){
            uint64_t g=xbox_heap_mutation_gen();
            if(heap_last>=0 && heap_pool[heap_last].refs>0 && heap_pool[heap_last].gen==g){
                ++heap_pool[heap_last].refs;slot->heap_slot=heap_last;
            }else{
                int k=pool_alloc(heap_pool);
                if(k<0 || !xbox_heap_lean_capture(s->heap,heap_pool[k].buf,lean_size[i],&heap_pool[k].gen)){ok=0;}
                else{heap_pool[k].refs=1;heap_last=k;slot->heap_slot=k;}
            }
        }else if(lean_use_file_pool && i==DOA3_CP_FILES){
            uint64_t g=xbox_stream_file_io_gen();
            if(file_last>=0 && file_pool[file_last].refs>0 && file_pool[file_last].gen==g){
                ++file_pool[file_last].refs;slot->file_slot=file_last;
            }else{
                int k=pool_alloc(file_pool);
                if(k<0 || !xbox_stream_file_full_capture(file_pool[k].buf,lean_size[i])){ok=0;}
                else{file_pool[k].gen=g;file_pool[k].refs=1;file_last=k;slot->file_slot=k;}
            }
        }else{
            ok=capture_part(&s->bindings[i],out+lean_off[i],lean_size[i])>0;
        }
        if(lean_part_timing)lean_part_ms[i]+=now_ms()-t;
    }
    release(s);
    return ok;
}
/* new_boundary: close the RAM record first (every boundary after the first). */
int doa3_fight_lean_save(Doa3FightCheckpoint *s,int new_boundary)
{
    double t=now_ms();
    if(new_boundary && !xbox_ram_delta_boundary())return 0;
    if(lean_part_timing)lean_delta_ms+=now_ms()-t;
    unsigned long long seq=xbox_ram_delta_seq();
    LeanSlot *slot=&lean[seq%LEAN_RING];
    pool_release(heap_pool,&slot->heap_slot);
    pool_release(file_pool,&slot->file_slot);
    slot->seq=seq;slot->valid=lean_capture(s,slot);
    if(!slot->valid){
        pool_release(heap_pool,&slot->heap_slot);
        pool_release(file_pool,&slot->file_slot);
        ++lean_save_refused;
    }
    lean_save_ms_sum+=now_ms()-t;++lean_save_n;
    return slot->valid;
}
int doa3_fight_lean_can_rollback(unsigned back)
{
    unsigned long long seq=xbox_ram_delta_seq();
    if(!back || back>=xbox_ram_delta_records() || back>seq || xbox_ram_delta_overflowed())return 0;
    const LeanSlot *slot=&lean[(seq-back)%LEAN_RING];
    return slot->valid && slot->seq==seq-back;
}
/* Byte ranges whose current contents survive a restore (GPU-side state).
 * rollback.48: also the looping PCM buffers playing on the lockstep clock
 * (the ADX music stream). Interior full pages of ADX streams are skipped
 * directly by xbox_ram_delta_restore_skip(); only head/tail partial-page
 * slivers and the D3D device block are copied out/in here. */
#define KEEP_STREAMS 8
#define KEEP_STREAM_BYTES 0x100000u
static uint32_t keep_stream_va[KEEP_STREAMS],keep_stream_bytes[KEEP_STREAMS];
static int keep_streams;
typedef struct {
    struct { uint32_t va,bytes; } slivers[4+KEEP_STREAMS*2];
    unsigned nslivers;
    uint32_t skip_lo[KEEP_STREAMS],skip_hi[KEEP_STREAMS];
    unsigned nskip;
} PreservePlan;
static void preserve_plan(PreservePlan *plan)
{
    uint32_t dev=lean_dev;
    plan->nslivers=0;plan->nskip=0;
    keep_streams=ds_stream_ranges(keep_stream_va,keep_stream_bytes,KEEP_STREAMS,KEEP_STREAM_BYTES);
    uint32_t mem=(uint32_t)xbox_GetMemorySize();
    for(int i=0;i<keep_streams;++i)if(keep_stream_va[i]>=mem || keep_stream_bytes[i]>mem-keep_stream_va[i]){keep_streams=0;break;}
    for(int i=0;i<keep_streams;++i){
        uint32_t va=keep_stream_va[i],end=va+keep_stream_bytes[i];
        uint32_t pg_lo=(va+4095u)&~4095u,pg_hi=end&~4095u;
        if(pg_lo<pg_hi){
            plan->skip_lo[plan->nskip]=pg_lo;plan->skip_hi[plan->nskip]=pg_hi;++plan->nskip;
            if(va<pg_lo){plan->slivers[plan->nslivers].va=va;plan->slivers[plan->nslivers].bytes=pg_lo-va;++plan->nslivers;}
            if(pg_hi<end){plan->slivers[plan->nslivers].va=pg_hi;plan->slivers[plan->nslivers].bytes=end-pg_hi;++plan->nslivers;}
        }else if(end>va){
            plan->slivers[plan->nslivers].va=va;plan->slivers[plan->nslivers].bytes=end-va;++plan->nslivers;
        }
    }
    if(dev && dev<0x08000000u-0x2400u){
        plan->slivers[plan->nslivers].va=dev;plan->slivers[plan->nslivers].bytes=0x2400;++plan->nslivers;
        uint32_t lo=MEM32(dev+0x24);
        if(lo>=0x1000u && lo<0x08000000u){plan->slivers[plan->nslivers].va=lo-0x1000u;plan->slivers[plan->nslivers].bytes=4;++plan->nslivers;}
    }
    plan->slivers[plan->nslivers].va=0x9B23A0u;plan->slivers[plan->nslivers].bytes=4;++plan->nslivers;
}
static void preserve_apply(const PreservePlan *plan,int save,unsigned char *keep)
{
    size_t at=0;
    for(unsigned i=0;i<plan->nslivers;++i){
        uint32_t va=plan->slivers[i].va,bytes=plan->slivers[i].bytes;
        unsigned char *ram=(unsigned char *)xbox_GetMemoryBase()+va;
        if(save)memcpy(keep+at,ram,bytes);
        else{xbox_ram_delta_prepare_write(va,bytes);memcpy(ram,keep+at,bytes);}
        at+=bytes;
    }
}
extern const char *g_doa3_lean_refused;
static int lean_restore(Doa3FightCheckpoint *s,const LeanSlot *slot,unsigned back)
{
    static unsigned char keep[0x2400+16+KEEP_STREAMS*8192u];
    const unsigned char *in=slot->buf;
    /* rollback.115: every part is checked before anything is restored, so a
     * part that cannot go back (the heap no longer tracked, say) refuses the
     * rollback (-1, nothing changed) instead of aborting half restored */
    for(unsigned i=0;i<DOA3_CP_PARTS;++i){
        if(LEAN_SKIP(i) || i==DOA3_CP_RAM)continue;
        int valid=0;
        if(i==DOA3_CP_HEAP){
            valid=slot->heap_slot>=0 && xbox_heap_lean_validate(s->heap,heap_pool[slot->heap_slot].buf,lean_size[i]);
        }else if(lean_use_file_pool && i==DOA3_CP_FILES){
            valid=slot->file_slot>=0 && xbox_stream_file_full_validate(file_pool[slot->file_slot].buf,lean_size[i]);
        }else{
            valid=validate(&s->bindings[i],in+lean_off[i],lean_size[i])>0;
        }
        if(!valid){
            static char why[64];
            _snprintf(why,sizeof why-1,"the saved %s cannot be restored",part_names[i]);why[sizeof why-1]=0;
            g_doa3_lean_refused=why;
            return -1;
        }
    }
    for(unsigned i=0;i<DOA3_CP_PARTS;++i){
        if(LEAN_SKIP(i))continue;
        if(i==DOA3_CP_RAM){
            PreservePlan plan;
            preserve_plan(&plan);
            preserve_apply(&plan,1,keep);
            if(!xbox_ram_delta_restore_skip(back,plan.skip_lo,plan.skip_hi,plan.nskip)){fprintf(stderr,"[ROLLBACK-SYNC] restore refused: RAM delta (%u back)\n",back);return 0;}
            preserve_apply(&plan,0,keep);
            cpu_restore((const FightCpu *)(in+lean_off[i]),s->loop);
            continue;
        }
        int ok;
        if(i==DOA3_CP_HEAP){
            ok=xbox_heap_lean_restore(s->heap,heap_pool[slot->heap_slot].buf,lean_size[i],heap_pool[slot->heap_slot].gen);
        }else if(lean_use_file_pool && i==DOA3_CP_FILES){
            ok=xbox_stream_file_full_restore_validated(file_pool[slot->file_slot].buf,lean_size[i],file_pool[slot->file_slot].gen);
        }else if(i==DOA3_CP_FIBERS && s->full){
            g_xbox_fiber_full_quiet=1;
            ok=xbox_fiber_full_restore_validated(in+lean_off[i],lean_size[i]);
            g_xbox_fiber_full_quiet=0;
        }else{
            ok=restore(&s->bindings[i],in+lean_off[i],lean_size[i]);
        }
        if(ok<=0){
            fprintf(stderr,"[ROLLBACK-SYNC] restore refused: %s\n",part_names[i]);return 0;
        }
    }
    return 1;
}
/* Compare the resimulated boundary with the native one saved just before
 * the rollback: every game-state part, and every hot RAM page except the
 * preserved GPU-side ranges, with RAM differences classified as for the
 * diff map. Returns the number of unexplained differing bytes. */
static unsigned lean_report_lines;
void doa3_fight_lean_report_reset(void){lean_report_lines=0;}
static size_t lean_compare(const LeanSlot *now_slot,int report)
{
#define lines lean_report_lines
    const unsigned char *now_parts=now_slot->buf;
    unsigned call_lines=0;   /* at most 24 RAM lines a rollback, 200 a fight */
    size_t odd=0;
    for(unsigned i=0;i<DOA3_CP_PARTS;++i){
        if(LEAN_SKIP(i) || i==DOA3_CP_RAM)continue;
        if(i==DOA3_CP_HEAP){
            if(cmp_heap_slot<0 || now_slot->heap_slot<0 || cmp_heap_slot==now_slot->heap_slot)continue;
            const unsigned char *a=heap_pool[cmp_heap_slot].buf,*b=heap_pool[now_slot->heap_slot].buf;
            if(memcmp(a,b,lean_size[i])){
                size_t d=0,first=SIZE_MAX;
                for(size_t k=0;k<lean_size[i];++k)if(a[k]!=b[k]){++d;if(first==SIZE_MAX)first=k;}
                odd+=d;
                if(report && lines<200){++lines;fprintf(stderr,"[ROLLBACK-SYNC]   part %s: %zu bytes differ (first +%zX)\n",part_names[i],d,first);}
            }
            continue;
        }
        if(lean_use_file_pool && i==DOA3_CP_FILES){
            if(cmp_file_slot<0 || now_slot->file_slot<0 || cmp_file_slot==now_slot->file_slot)continue;
            const unsigned char *a=file_pool[cmp_file_slot].buf,*b=file_pool[now_slot->file_slot].buf;
            if(memcmp(a,b,lean_size[i])){
                size_t d=0,first=SIZE_MAX;
                for(size_t k=0;k<lean_size[i];++k)if(a[k]!=b[k]){++d;if(first==SIZE_MAX)first=k;}
                odd+=d;
                if(report && lines<200){++lines;fprintf(stderr,"[ROLLBACK-SYNC]   part %s: %zu bytes differ (first +%zX)\n",part_names[i],d,first);}
            }
            continue;
        }
        if(i==DOA3_CP_FIBERS){
            for(size_t k=0;k<lean_size[i];++k)if(cmp_parts[lean_off[i]+k]!=now_parts[lean_off[i]+k]){
                int fiber;const char *field=xbox_fiber_snapshot_field(k,&fiber);
                /* r_sehebp: inherited-frame global; r_fp_stack: x87 slots of a
                 * parked task (the stack is empty across its yield call) */
                if(field && (!strcmp(field,"r_sehebp") || !strcmp(field,"r_fp_stack")))continue;
                ++odd;
                if(report && lines<200){++lines;fprintf(stderr,"[ROLLBACK-SYNC]   fibers +%zX fiber %d %s\n",k,fiber,field ? field:"?");}
            }
            continue;
        }
        if(memcmp(cmp_parts+lean_off[i],now_parts+lean_off[i],lean_size[i])){
            size_t d=0,first=SIZE_MAX;
            for(size_t k=0;k<lean_size[i];++k)if(cmp_parts[lean_off[i]+k]!=now_parts[lean_off[i]+k]){++d;if(first==SIZE_MAX)first=k;}
            odd+=d;
            if(report && lines<200){++lines;fprintf(stderr,"[ROLLBACK-SYNC]   part %s: %zu bytes differ (first +%zX)\n",part_names[i],d,first);}
        }
    }
    {   /* FightCpu header: registers and loop state */
        const FightCpu *a=(const FightCpu *)(cmp_parts+lean_off[DOA3_CP_RAM]),*b=(const FightCpu *)(now_parts+lean_off[DOA3_CP_RAM]);
        int regs_differ=0;
        for(unsigned r=0;r<16;++r)if(r!=7 && a->regs[r]!=b->regs[r])regs_differ=1;   /* 7: g_seh_ebp */
        if(regs_differ || a->loop.intervals!=b->loop.intervals){
            ++odd;if(report && lines<200){++lines;fprintf(stderr,"[ROLLBACK-SYNC]   CPU/loop header differs\n");}
        }
    }
    const unsigned char *ram=(const unsigned char *)xbox_GetMemoryBase();
    uint32_t dev=lean_dev,lo=0,hi=0;
    if(dev && dev<0x08000000u){lo=MEM32(dev+0x24);hi=MEM32(dev+0x28)+4;}
    uint32_t cnow=lo>=0x1000u ? MEM32(lo-0x1000u):0,cold=0;
    uint32_t tnow=(dev && dev<0x08000000u) ? MEM32(dev+0x30):0;
    /* rollback.85: D3D's light array (SetLight 0x1DD3A0: 0x90-byte entries
     * at device +0x390, count +0x394, grown by reallocation). The render
     * (0x180060 from 0x180510, 0x12FC74) sets the lights each frame and is
     * skipped on hidden frames, so the replay leaves other lights in it. */
    uint32_t lights=(dev && dev<0x08000000u) ? MEM32(dev+0x390):0;
    uint32_t lights_end=lights ? lights+MEM32(dev+0x394)*0x90u:0;
    if(lights_end<lights || lights_end-lights>0x10000u)lights=lights_end=0;
    for(unsigned n=0;n<cmp_npages;++n)if(cmp_page_list[n]==(lo-0x1000u)/4096u)cold=*(const uint32_t *)(cmp_pages+(size_t)n*4096u+((lo-0x1000u)&4095u));
    for(unsigned n=0;n<cmp_npages;++n){
        uint32_t base=cmp_page_list[n]*4096u;
        const unsigned char *a=cmp_pages+(size_t)n*4096u,*b=ram+base;
        if(!memcmp(a,b,4096))continue;
        for(unsigned k=0;k<4096;k+=4){
            uint32_t va,vb;memcpy(&va,a+k,4);memcpy(&vb,b+k,4);
            if(va==vb)continue;
            uint32_t ga=base+k;
            if(dev && ga>=dev && ga<dev+0x2400u)continue;           /* preserved */
            if(lights && ga>=lights && ga<lights_end)continue;       /* D3D lights */
            if(ga==0x9B23A0u || (lo && ga==lo-0x1000u))continue;    /* preserved */
            if(*diff_label(ga))continue;
            if(cold && va<=cold && va+0x8000u>cold && vb<=cnow && vb+0x8000u>cnow)continue;   /* fence stamp */
            /* rollback.82: a resource's last-use time (SetTexture 0x1DD670
             * writes texture+8 = device+0x30). The device block is kept
             * across a restore, so its time runs on and the replay stamps
             * later times: both values within 0x8000 at or below it. */
            if(tnow && va<=tnow && va+0x8000u>tnow && vb<=tnow && vb+0x8000u>tnow)continue;
            /* rollback.83: the same stamp on a texture bound natively in a
             * frame the replay ran hidden (draws skipped): one value recent,
             * the other older (or 0, not bound yet). Only on a D3D resource:
             * the dword 8 below is its Common word (type 0-6 in bits 16-18,
             * reference counts above). */
            if(tnow && va<=tnow && vb<=tnow && (va+0x8000u>tnow || vb+0x8000u>tnow) && ga>=8){
                uint32_t common=MEM32(ga-8);
                if(common && ((common>>16)&7u)<=6u && (common&0xFFFF0000u))continue;
            }
            if(lo && va>=lo && va<hi && vb>=lo && vb<hi)continue;   /* push-buffer pointer */
            int fib;uint32_t routine;
            if(xbox_fiber_stack_of(ga,&fib,&routine)==1)continue;  /* dead stack */
            odd+=4;
            if(report && lines<200 && call_lines<24){++lines;++call_lines;fprintf(stderr,"[ROLLBACK-SYNC]   RAM %08X native %08X resimulated %08X\n",ga,va,vb);}
        }
    }
    return odd;
}
#undef lines
int g_doa3_rollback_corrects;   /* rollback.110: netplay corrections (see below) */
const char *g_doa3_lean_refused="";   /* rollback.113: why the last rollback was refused */
int doa3_fight_lean_rollback(Doa3FightCheckpoint *s,unsigned back,int (*advance)(void *),void *ctx,
    int compare,size_t *unexplained,double *ms_restore,double *ms_replay)
{
    unsigned long long seq=xbox_ram_delta_seq();
    g_doa3_lean_refused="";
    if(!doa3_fight_lean_can_rollback(back)){g_doa3_lean_refused="no saved state";return 0;}
    if(s->held || s->roundtrip_pinned){g_doa3_lean_refused="the checkpoint is in use";return 0;}
    const LeanSlot *target=&lean[(seq-back)%LEAN_RING];
    if(compare){
        const LeanSlot *cur=&lean[seq%LEAN_RING];
        memcpy(cmp_parts,cur->buf,lean_bytes);
        pool_release(heap_pool,&cmp_heap_slot);
        pool_release(file_pool,&cmp_file_slot);
        if(cur->heap_slot>=0){++heap_pool[cur->heap_slot].refs;cmp_heap_slot=cur->heap_slot;}
        if(lean_use_file_pool && cur->file_slot>=0){++file_pool[cur->file_slot].refs;cmp_file_slot=cur->file_slot;}
        cmp_npages=xbox_ram_delta_hot_pages(cmp_page_list,CMP_MAX_PAGES);
        const unsigned char *ram=(const unsigned char *)xbox_GetMemoryBase();
        for(unsigned n=0;n<cmp_npages;++n)memcpy(cmp_pages+(size_t)n*4096u,ram+(size_t)cmp_page_list[n]*4096u,4096);
    }
    if(!xbox_kernel_replay_begin()){g_doa3_lean_refused="the kernel replay guard";goto fail_cmp;}
    if(!acquire_before_rewind(s)){g_doa3_lean_refused="a worker was busy (pins)";pool_release(heap_pool,&cmp_heap_slot);pool_release(file_pool,&cmp_file_slot);return xbox_kernel_replay_end(1) ? 0:-1;}
    s->roundtrip_pinned=1;release(s);
    int gated=0,result=0;const char *stage="pin";
    if(!acquire_patient(s))goto fatal;
    stage="audio gate";gated=ds_replay_begin();release(s);
    if(!gated){s->roundtrip_pinned=0;ds_rollback_release();xbox_det_checkpoint_release();
        pool_release(heap_pool,&cmp_heap_slot);pool_release(file_pool,&cmp_file_slot);
        g_doa3_lean_refused="the audio gate";
        return xbox_kernel_replay_end(1) ? 0:-1;}
    double t0=now_ms();
    stage="acquire for restore";
    if(!acquire_patient(s))goto fatal;
    xbox_ram_delta_dirty_clear();
    int restored=lean_restore(s,target,back);release(s);
    stage="restore";
    if(restored<0){
        /* rollback.115: refused before anything changed: close the gate on
         * the unchanged state and give the rollback up */
        stage="refused restore: audio end";
        if(!acquire_patient(s))goto fatal;
        {int ended=ds_replay_end(1);release(s);if(!ended)goto fatal;}
        s->roundtrip_pinned=0;ds_rollback_release();xbox_det_checkpoint_release();
        pool_release(heap_pool,&cmp_heap_slot);pool_release(file_pool,&cmp_file_slot);
        return xbox_kernel_replay_end(1) ? 0:-1;
    }
    if(!restored)goto fatal;   /* partially restored: no safe way back */
    double t1=now_ms();
    s->roundtrip_pinned=0;ds_rollback_release();xbox_det_checkpoint_release();
    result=advance(ctx);
    double t2=now_ms();
    stage="acquire after resimulation";
    if(!acquire_patient(s))goto fatal;
    s->roundtrip_pinned=1;release(s);
    if(result && compare){
        size_t odd=lean_compare(&lean[xbox_ram_delta_seq()%LEAN_RING],1);
        if(unexplained)*unexplained=odd;
    }
    pool_release(heap_pool,&cmp_heap_slot);
    pool_release(file_pool,&cmp_file_slot);
    stage="acquire for audio end";
    if(!acquire_patient(s))goto fatal;
    stage="audio end";
    /* rollback.110: a netplay correction replays with other inputs than
     * the native frames had, so the audio state may rightly differ from the
     * one the gate saw at its start (a hit sound now heard or not): commit it,
     * as a state load does. The sync test keeps the exact check. */
    int ended=(result && g_doa3_rollback_corrects) ? ds_replay_commit():ds_replay_end(!result);
    release(s);if(!ended)goto fatal;
    stage="kernel replay end";
    if(!xbox_kernel_replay_end(!result))goto fatal;
    s->roundtrip_pinned=0;ds_rollback_release();xbox_det_checkpoint_release();
    if(ms_restore)*ms_restore=t1-t0;
    if(ms_replay)*ms_replay=t2-t1;
    if(!result){fprintf(stderr,"[ROLLBACK-SYNC] FATAL: resimulation did not complete after the state was restored\n");fflush(stderr);abort();}
    return 1;
fail_cmp:
    pool_release(heap_pool,&cmp_heap_slot);
    pool_release(file_pool,&cmp_file_slot);
    return 0;
fatal:
    fprintf(stderr,"[ROLLBACK-SYNC] FATAL: rollback transaction failed at %s (gate %d, resimulation %s); state uncertain\n",stage,gated,result ? "completed":"not completed");fflush(stderr);
    abort();
}
void doa3_fight_lean_stats(double *save_ms,unsigned *saves,unsigned *refused)
{
    if(lean_save_n && lean_part_timing){
        fprintf(stderr,"[ROLLBACK-SYNC]   save cost per boundary, ms: RAM delta %.3f",lean_delta_ms/lean_save_n);
        for(unsigned i=0;i<DOA3_CP_PARTS;++i)if(!LEAN_SKIP(i) && i!=DOA3_CP_RAM)fprintf(stderr,", %s %.3f",part_names[i],lean_part_ms[i]/lean_save_n);
        fprintf(stderr,"\n");
    }
    memset(lean_part_ms,0,sizeof lean_part_ms);lean_delta_ms=0;
    *save_ms=lean_save_n ? lean_save_ms_sum/lean_save_n:0;*saves=lean_save_n;*refused=lean_save_refused;
    lean_save_ms_sum=0;lean_save_n=lean_save_refused=0;
}
void doa3_fight_lean_end(void)
{
    xbox_ram_delta_end();
    for(unsigned i=0;i<LEAN_RING;++i){
        lean[i].valid=0;
        pool_release(heap_pool,&lean[i].heap_slot);
        pool_release(file_pool,&lean[i].file_slot);
    }
    pool_release(heap_pool,&cmp_heap_slot);
    pool_release(file_pool,&cmp_file_slot);
    heap_last=file_last=-1;
}
