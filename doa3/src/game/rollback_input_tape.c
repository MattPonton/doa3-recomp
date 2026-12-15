#include "rollback_input_tape.h"
#include "online/netboot.h"
#include "online/xbox_det.h"
#include "kernel/xbox_fiber.h"
#include <stdlib.h>
#include <string.h>
enum { STATE=1,MASK,RECONFIGURED,SUBTYPE,RUMBLE };
typedef struct {
    uint32_t kind,port,arg,present,result;
    uint32_t tag;   /* rollback.106: netplay poll + 1 the read used (0 outside netplay); not compared on replay */
    XBOX_INPUT_STATE state;
} InputEvent;
typedef struct { uint64_t id;unsigned count;InputEvent events[DOA3_INPUT_TAPE_EVENTS]; } InputFrame;
struct Doa3InputTape {
    DWORD owner;
    unsigned capacity,count,current,cursor,mode;
    int lenient;   /* rollback.114: netplay replay -- inputs come from netboot, not the recorded reads */
    uint32_t replay_epoch;
    volatile LONG failed;
    InputFrame *frames;
};
static Doa3InputTape *active;
static int boundary(const Doa3InputTape *t)
{ return t && t->owner==GetCurrentThreadId() && xbox_fiber_is_primary(); }
Doa3InputTape *doa3_input_tape_create(unsigned capacity)
{
    if (!capacity || capacity>DOA3_INPUT_TAPE_FRAMES || !xbox_fiber_is_primary()) return NULL;
    Doa3InputTape *t=calloc(1,sizeof(*t));if (!t) return NULL;
    t->frames=calloc(capacity,sizeof(*t->frames));
    if (!t->frames) { free(t);return NULL; }
    t->owner=GetCurrentThreadId();t->capacity=capacity;return t;
}
int doa3_input_tape_record(Doa3InputTape *t,uint64_t frame)
{
    if (!boundary(t) || active || t->failed || t->count==t->capacity) return 0;
    if (t->count && (t->frames[t->count-1].id==UINT64_MAX || frame!=t->frames[t->count-1].id+1)) return 0;
    t->current=t->count;t->cursor=0;t->mode=1;
    memset(&t->frames[t->current],0,sizeof(InputFrame));t->frames[t->current].id=frame;
    active=t;return 1;
}
int doa3_input_tape_can_replay(const Doa3InputTape *t,uint64_t first,unsigned count)
{
    return boundary(t) && !active && !t->failed && g_xbox_det_active && xbox_det_epoch() &&
        count && t->count && first>=t->frames[0].id && first-t->frames[0].id<t->count &&
        count<=t->count-(unsigned)(first-t->frames[0].id);
}
int doa3_input_tape_replay(Doa3InputTape *t,uint64_t frame)
{
    if (!doa3_input_tape_can_replay(t,frame,1)) return 0;
    t->current=(unsigned)(frame-t->frames[0].id);t->cursor=0;t->mode=2;
    t->replay_epoch=xbox_det_epoch();if(!t->replay_epoch){t->mode=0;return 0;}
    active=t;return 1;
}
int doa3_input_tape_end(Doa3InputTape *t)
{
    if (!boundary(t) || active!=t) return 0;
    if (t->mode==2 && (!g_xbox_det_active || xbox_det_epoch()!=t->replay_epoch ||
                       (!t->lenient && t->cursor!=t->frames[t->current].count)))
        InterlockedExchange(&t->failed,1);
    if (t->failed) return 0; /* retain failed replay gate until explicit abort */
    if (t->mode==1) ++t->count;
    t->mode=0;active=NULL;return 1;
}
int doa3_input_tape_replay_ready(const Doa3InputTape *t)
{
    return boundary(t) && active==t && t->mode==2 && !t->failed &&
        g_xbox_det_active && t->replay_epoch==xbox_det_epoch();
}
int doa3_input_replay_active(void) { return active && active->mode==2; }
int doa3_input_tape_abort(Doa3InputTape *t)
{
    if (!boundary(t) || (active && active!=t)) return 0;
    if (active==t) { InterlockedExchange(&t->failed,1);t->mode=0;active=NULL; }
    return 1;
}
int doa3_input_tape_destroy(Doa3InputTape *t)
{
    if (!t) return 1;
    if (!boundary(t)) return 0;
    if (active==t) { active=NULL;t->mode=0; }
    free(t->frames);free(t);return 1;
}
/* rollback.106: netplay rollback -- the other player's real input for a
 * frame that ran on a prediction. Every successful read of `port` in the
 * recorded frame made with netplay poll `tag` - 1 takes `state`; nothing is changed while the tape is
 * recording or replaying. Returns the number of reads changed, -1 when the
 * frame is not on the tape. */
int doa3_input_tape_set_state(Doa3InputTape *t,uint64_t frame,uint32_t port,uint32_t tag,const XBOX_INPUT_STATE *state)
{
    unsigned i,n=0;
    if (!boundary(t) || active==t || t->failed || !t->count || !state) return -1;
    if (frame<t->frames[0].id || frame-t->frames[0].id>=t->count) return -1;
    InputFrame *f=&t->frames[(unsigned)(frame-t->frames[0].id)];
    for (i=0;i<f->count;++i) {
        InputEvent *e=&f->events[i];
        if (e->kind==STATE && e->port==port && e->tag==tag && e->present && e->result==ERROR_SUCCESS) {
            memcpy(&e->state,state,sizeof(*state));++n;
        }
    }
    return (int)n;
}
/* rollback.114: a netplay tape replays the frames' boundaries but takes the
 * inputs from netboot (each poll's own and the other player's real or
 * predicted input): with the other player's real input the game can read
 * its controllers a different number of times than it did on the
 * prediction, which a recorded read list cannot answer. */
void doa3_input_tape_set_lenient(Doa3InputTape *t,int on) { if (t) t->lenient=on ? 1:0; }
/* rollback.117: netplay undoes the last recorded frame (one that cannot be
 * resimulated ran on a wrong prediction; it runs again on the real inputs
 * and is recorded again). Only the last frame, between frames. */
int doa3_input_tape_drop_last(Doa3InputTape *t,uint64_t frame)
{
    if (!boundary(t) || active || t->failed || !t->count || t->frames[t->count-1].id!=frame) return 0;
    --t->count;return 1;
}
/* 2.0.1.10: netplay -- the fight window kept a tape of every frame and,
 * near full (600 frames, about 10 s), settled every prediction and started
 * a new one, then ran NET_WARM frames lockstep: a stutter every 10 s at a
 * fight delay below the ping (Matt and Jay, 60 ms: about 66 of the 76 waits
 * a minute). A rollback needs only its last few frames, so the oldest are
 * dropped instead and the rest move to the front, ids unchanged. */
int doa3_input_tape_keep_last(Doa3InputTape *t,unsigned n)
{
    unsigned drop;
    if (!boundary(t) || active || t->failed || !n) return 0;
    if (t->count<=n) return 1;
    drop=t->count-n;
    memmove(t->frames,t->frames+drop,(size_t)n*sizeof(*t->frames));
    t->count=n;
    return 1;
}
int doa3_input_tape_stats(const Doa3InputTape *t,Doa3InputTapeStats *out)
{
    if (!t || t->owner!=GetCurrentThreadId() || !out) return 0;
    memset(out,0,sizeof(*out));out->frames=t->count;out->failed=t->failed!=0;
    for (unsigned i=0;i<t->count;++i) for (unsigned j=0;j<t->frames[i].count;++j) {
        const InputEvent *e=&t->frames[i].events[j];++out->events;
        if (e->kind==STATE) { ++out->state_reads;if(e->port<4)out->ports|=1u<<e->port; }
        if (e->kind==RUMBLE) ++out->rumble_calls;
    }
    return 1;
}
static InputEvent *event(unsigned kind,uint32_t port,uint32_t arg,unsigned present,int *replay)
{
    Doa3InputTape *t=active;*replay=0;
    if (!t) return NULL;
    if (t->owner!=GetCurrentThreadId()) { InterlockedExchange(&t->failed,1);*replay=1;return NULL; }
    *replay=t->mode==2;
    if (*replay && (!g_xbox_det_active || xbox_det_epoch()!=t->replay_epoch)) InterlockedExchange(&t->failed,1);
    if (t->failed) return NULL;
    if (*replay && t->lenient) { *replay=2; return NULL; }   /* rollback.114: the caller answers */
    InputFrame *f=&t->frames[t->current];
    if (*replay) {
        if (t->cursor>=f->count) { InterlockedExchange(&t->failed,1);return NULL; }
        InputEvent *e=&f->events[t->cursor];
        if (e->kind!=kind || e->port!=port || e->arg!=arg || e->present!=present) {
            InterlockedExchange(&t->failed,1);return NULL;
        }
        ++t->cursor;return e;
    }
    if (f->count==DOA3_INPUT_TAPE_EVENTS) { InterlockedExchange(&t->failed,1);return NULL; }
    InputEvent *e=&f->events[f->count++];
    e->kind=kind;e->port=port;e->arg=arg;e->present=present;return e;
}
DWORD doa3_input_state(DWORD port,XBOX_INPUT_STATE *out)
{
    int replay;InputEvent *e=event(STATE,port,0,out!=NULL,&replay);
    if (replay==2) return netboot_replay_input_state(port,out);   /* rollback.114 */
    if (replay) {
        if (!e) return ERROR_INVALID_DATA;
        if (out && e->result==ERROR_SUCCESS) memcpy(out,&e->state,sizeof(*out));
        return e->result;
    }
    /* rollback.89: netplay from boot -- ports 0/1 are the lockstep pads */
    DWORD result=netboot_active() ? netboot_input_state(port,out):xbox_InputGetState(port,out);
    {   /* rollback.71, DOA3_DET_NOINPUT=1: a connected pad reads as at rest,
         * for the cross-PC checks (a pad left plugged in fed its sticks'
         * resting noise into the XInputGetState packet at 0x73C6F0..). Here
         * and not in the reviewed XPP endpoint (rollback_loop_input.py). */
        static int s_noinput=-1;
        if (s_noinput<0) { const char *v=getenv("DOA3_DET_NOINPUT");s_noinput=v && v[0]=='1'; }
        if (s_noinput && out && result==ERROR_SUCCESS) memset(out,0,sizeof(*out));
    }
    if (e) { e->result=result;e->tag=netboot_active() ? netboot_poll_tag():0;
             if(out && result==ERROR_SUCCESS)memcpy(&e->state,out,sizeof(*out)); }
    return result;
}
static DWORD scalar(unsigned kind,int port)
{
    int replay;InputEvent *e=event(kind,(uint32_t)port,0,0,&replay);
    if (replay==2) return kind==MASK ? netboot_port_mask():kind==RECONFIGURED ? 0u:(DWORD)netboot_subtype((unsigned)port);   /* rollback.114; rollback.251: 4 ports */
    if (replay) return e ? e->result:0;
    /* rollback.89: in netplay both games see the same two pads (rollback.98:
     * each with its player's own controller type, swapped in the handshake) */
    DWORD result=netboot_active() ? (kind==MASK ? netboot_port_mask():kind==RECONFIGURED ? 0u:(DWORD)netboot_subtype((unsigned)port)):
        kind==MASK ? xbox_InputHostMask():kind==RECONFIGURED ?
        xbox_InputTakeReconfiguredMask():xbox_InputGuestSubtype(port);
    if (e) e->result=result;return result;
}
DWORD doa3_input_mask(void) { return scalar(MASK,0); }
DWORD doa3_input_reconfigured(void) { return scalar(RECONFIGURED,0); }
BYTE doa3_input_subtype(int port) { return (BYTE)scalar(SUBTYPE,port); }
DWORD doa3_input_rumble(DWORD port,const XBOX_VIBRATION *v)
{
    uint32_t motors=v ? (uint32_t)v->wLeftMotorSpeed|((uint32_t)v->wRightMotorSpeed<<16):0;
    int replay;InputEvent *e=event(RUMBLE,port,motors,v!=NULL,&replay);
    if (replay==2) return ERROR_SUCCESS;   /* rollback.114: no physical output */
    if (replay) return e ? e->result:ERROR_INVALID_DATA; /* no physical output */
    /* rollback.241: a replay or a spectator's game plays nobody's hands:
     * the motors stay off (the game's request still succeeds) */
    if (v && (netboot_is_replay() || netboot_is_spectator())) {
        static const XBOX_VIBRATION off={0,0};
        xbox_InputSetState(port,&off);if(e)e->result=ERROR_SUCCESS;return ERROR_SUCCESS;
    }
    DWORD result=xbox_InputSetState(port,v);if(e)e->result=result;return result;
}
DWORD doa3_input_feedback(DWORD port,void *feedback)
{
    if (!feedback) return ERROR_INVALID_PARAMETER;
    XBOX_VIBRATION v;
    memcpy(&v.wLeftMotorSpeed,(const BYTE *)feedback+0x42,sizeof(WORD));
    memcpy(&v.wRightMotorSpeed,(const BYTE *)feedback+0x44,sizeof(WORD));
    DWORD result=doa3_input_rumble(port,&v);memcpy(feedback,&result,sizeof(result));return result;
}
