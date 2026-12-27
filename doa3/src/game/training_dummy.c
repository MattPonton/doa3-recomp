#include "training_dummy.h"
#include "recomp/recomp_types.h"
#include "xbe_layout.h"
#include "online/netplay_session.h"
#include "free_camera.h"
#include "ui/doa3_ui.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* 3.1 Sparring already implements guard, counter-action and counter-hit
 * settings. Only input recording is added here. All access is on the game's
 * thread (including the UI), between input-fiber yields. */
typedef struct RecordedInput {
    unsigned short buttons;
    short sticks[4];
    unsigned char mirrored;   /* 0.2.19: the dummy's 0x4DA37C when recorded */
} RecordedInput;
typedef struct Recording {
    RecordedInput input[TRAINING_MAX_FRAMES];
    unsigned char bindings[20];
    int length;
} Recording;
static Recording s_slots[TRAINING_SLOTS];

static int s_mode, s_slot, s_frame, s_loop, s_modified, s_record_tick;
static unsigned s_human, s_dummy, s_port, s_virtual_port, s_character;
static unsigned short s_previous;

/* 0.2.20: which way a fighter's left/right reads. PlayerDisplayDirection
 * 0x4DA37C[side] (1 = mirrored) is set each frame by SetPlayerAngle, but not while the fighter is throwing /
 * holding, and while it is in moves 0x90-0x95 (down / getting up) it is the
 * plain screen side without the facing correction. Input fed then is parsed
 * once the fighter can act, with the corrected value -- so a clip replayed
 * as the dummy gets up after a side switch came out mirrored the wrong way.
 * While the dummy's own value is not settled, use the player's (the two face
 * each other, so the dummy's is the player's flipped). */
static int direction_settled(unsigned side)
{
    unsigned rec=DOA3_VA(0x59CF58)+side*0x68, mv=MEM16(rec+0x2E), st=MEM8(rec+0x33);
    if (mv>=0x90 && mv<=0x95) return 0;
    return st==0 || st==1 || st==2 || st==3 || st==16;
}
static int dummy_mirrored(void)
{
    if (!direction_settled(s_dummy) && direction_settled(s_human))
        return MEM8(DOA3_VA(0x4DA37C)+s_human)!=1;
    return MEM8(DOA3_VA(0x4DA37C)+s_dummy)==1;
}
static unsigned char s_old_port, s_old_human, s_old_analog;
static unsigned char s_aggregate[0x2C], s_extra[8], s_bindings[20];
static unsigned char s_human_aggregate[0x2C], s_human_extra[8];
static unsigned char s_old_filter[16], s_filter[16], s_stick_extra[8];
/* Second-controller control of the dummy (0.1.12). */
static int s_ctrl_enabled, s_ctrl_port = 1, s_ctrl_modified, s_ctrl_active;
static unsigned s_ctrl_dummy;
static unsigned char s_ctrl_old_port, s_ctrl_old_human;
/* 0.2.12: in Tag Sparring the same setting drives the player's tag partner. */
static int s_partner_modified;
static unsigned s_partner_side;
static unsigned char s_partner_old_port, s_partner_old_two;
/* rollback.161: before FIGHT (phase 1) the input code reads the active
 * fighter from the side's main port 0x30E3F4[side] whoever it is, so a
 * partner left in from the last fight (member 0x59CF5B[side] == side + 2)
 * was driven by the chooser until FIGHT (Matt's Time Attack Tag test).
 * Then the main port is pointed at the partner's controller too.
 * rollback.162: a fight's first GET READY is phase 0 (Matt's rb161 test), so
 * in Time Attack and Survival the hand-off covers phase 0 too.
 * rollback.166: and the swap is for phase 0 only: phase 1 is the fight. */
static int s_partner_main_modified;
static unsigned char s_partner_old_main;
/* Held Stagger Escape values (0.1.12). */
static int s_stagger_hold[2];
static float s_stagger_value[2] = { 1.0f, 1.0f };

/* 0.2.13: which Sparring is running. 0.2.12 tested 0x5A2858 == 11 and never
 * saw Tag Sparring (Matt's log: mode bytes 0x5A2858/0x596A33 read 1/11 on
 * its menus, singles fights 7/7). Any of the two mode bytes being 11, or
 * Sparring with the tag flag 0xC59866 (what the input code itself checks). */
static int sparring_is_tag(void)
{
    if (MEM8(DOA3_VA(0x5A2858))==11 || MEM8(DOA3_VA(0x596A33))==11) return 1;
    return MEM8(DOA3_VA(0x5A2858))==7 && MEM8(DOA3_VA(0xC59866))!=0;
}
static int tag_sparring(void)
{
    if (netplay_active()) return 0;
    return sparring_is_tag();
}

/* rollback.156: a Co-Op netplay session (netboot_coop, the host's choice):
 * the other player takes the dummy in Sparring, or the partner in Tag
 * Sparring, through the same hand-off as a second controller offline. Only
 * the hand-off: recording and the other Sparring tools stay off in netplay.
 * Its controller is the other guest port (0 host, 1 joiner) from the one
 * that chose Sparring. Everything it decides comes from guest memory, the
 * same on both games and through a resim; the values it puts back at the
 * end of the input window are constant for the fight, so a rollback inside
 * the window leaves the same memory on both games. */
static int coop_on(void)
{
#if defined(DOA3_XBE_ID_JAPAN)
    extern int netboot_coop(void);
    static int s_test=-1;   /* rollback.160: DOA3_COOP_TEST=1 tries it offline */
    if (s_test<0) { const char *v=getenv("DOA3_COOP_TEST"); s_test=v && *v && strcmp(v,"0") ? 1 : 0; }
    return netplay_active() ? netboot_coop() : s_test;
#else
    return 0;
#endif
}
static int coop_sparring(void)
{
    return coop_on() && (MEM8(DOA3_VA(0x5A2858))==7 || MEM8(DOA3_VA(0x5A2858))==11);
}
/* rollback.160: Time Attack Tag (3) and Survival Tag (5), by the battle mode
 * 0x596A33 and IsTagMode 0xC59866. The human side there is 0x598AF2 (set
 * by the select, 0xCA620: 0 when side 0 is human). */
static int coop_tag_run(void)
{
    unsigned m=MEM8(DOA3_VA(0x596A33));
    return coop_on() && MEM8(DOA3_VA(0xC59866)) && (m==3 || m==5);
}
/* the other player's port, or -1 */
static int coop_port_for(unsigned human)
{
    unsigned hp;
    if (human>=2) return -1;
    hp=MEM8(DOA3_VA(0x30E3F4)+human);
    return hp==0 ? 1 : hp==1 ? 0 : -1;
}
static int coop_port(void) { return coop_port_for(MEM8(DOA3_VA(0xC58E47))); }

int training_available(void)
{
#if defined(DOA3_XBE_ID_JAPAN)
    return !netplay_active() && (MEM8(DOA3_VA(0x5A2858))==7 || MEM8(DOA3_VA(0x5A2858))==11);
#else
    return 0;
#endif
}

/* Singles Sparring with the fight running and the dummy on the CPU. */
static int singles_ready(void)
{
    if (MEM8(DOA3_VA(0xC59866)) || MEM8(DOA3_VA(0xC58E49)) || MEM8(DOA3_VA(0xC58E3A)) || free_camera_enabled()) return 0;
    unsigned human=MEM8(DOA3_VA(0xC58E47)), dummy=MEM8(DOA3_VA(0xC58E48));
    unsigned phase=MEM8(DOA3_VA(0x596A37));
    return (phase==1 || phase==2) && human<2 && dummy==(human^1) &&
        MEM8(DOA3_VA(0x59CF58)+human*0x68)==1 &&
        MEM8(DOA3_VA(0x59CF58)+dummy*0x68)==0 && MEM8(DOA3_VA(0x30E3F4)+human)<4;
}

/* rollback.182: Co-Op Sparring: the dummy's human flag may be set by the
 * select now that the dummy's player is in its list (0xCA620 marks every
 * active record's side human); the hand-off sets it each input window
 * anyway. */
static int singles_ready_coop(void)
{
    if (MEM8(DOA3_VA(0xC59866)) || MEM8(DOA3_VA(0xC58E49)) || MEM8(DOA3_VA(0xC58E3A)) || free_camera_enabled()) return 0;
    unsigned human=MEM8(DOA3_VA(0xC58E47)), dummy=MEM8(DOA3_VA(0xC58E48));
    unsigned phase=MEM8(DOA3_VA(0x596A37));
    return (phase==1 || phase==2) && human<2 && dummy==(human^1) &&
        MEM8(DOA3_VA(0x59CF58)+human*0x68)==1 && MEM8(DOA3_VA(0x30E3F4)+human)<4;
}

int training_can_record(void)
{
    return training_available() && singles_ready();
}

static void control_end(void)
{
    if (s_partner_main_modified) {
        MEM8(DOA3_VA(0x30E3F4)+s_partner_side)=s_partner_old_main;
        s_partner_main_modified=0;
    }
    if (s_partner_modified) {
        MEM8(DOA3_VA(0x30E3F6)+s_partner_side)=s_partner_old_port;
        MEM8(DOA3_VA(0x596A40)+s_partner_side)=s_partner_old_two;
        s_partner_modified=0;
    }
    if (!s_ctrl_modified) return;
    MEM8(DOA3_VA(0x30E3F4)+s_ctrl_dummy)=s_ctrl_old_port;
    MEM8(DOA3_VA(0x59CF58)+s_ctrl_dummy*0x68)=s_ctrl_old_human;
    s_ctrl_modified=0;
}

void training_input_end(void)
{
    control_end();
    if (!s_modified) return;
    memcpy(s_stick_extra,(void *)XBOX_PTR(DOA3_VA(0x4DA600)+s_virtual_port*8),sizeof(s_stick_extra));
    memcpy(s_filter,(void *)XBOX_PTR(DOA3_VA(0x4DA5C0)+s_virtual_port*16),sizeof(s_filter));
    memcpy((void *)XBOX_PTR(DOA3_VA(0x4DA5C0)+s_virtual_port*16),s_old_filter,sizeof(s_old_filter));
    memcpy((void *)XBOX_PTR(DOA3_VA(0x73C8D0)+s_virtual_port*0x2C),s_aggregate,sizeof(s_aggregate));
    memcpy((void *)XBOX_PTR(DOA3_VA(0x4DA600)+s_virtual_port*8),s_extra,sizeof(s_extra));
    memcpy((void *)XBOX_PTR(DOA3_VA(0x3F6308)+s_virtual_port*20),s_bindings,sizeof(s_bindings));
    MEM8(DOA3_VA(0x5A0B41)+s_virtual_port)=s_old_analog;
    MEM8(DOA3_VA(0x30E3F4)+s_dummy)=s_old_port;
    MEM8(DOA3_VA(0x59CF58)+s_dummy*0x68)=s_old_human;
    if (s_record_tick) {
        memcpy((void *)XBOX_PTR(DOA3_VA(0x73C8D0)+s_port*0x2C),s_human_aggregate,sizeof(s_human_aggregate));
        memcpy((void *)XBOX_PTR(DOA3_VA(0x4DA600)+s_port*8),s_human_extra,sizeof(s_human_extra));
    }
    s_modified=0;
}

void training_stop(void)
{
    training_input_end();
    s_mode=TRAINING_IDLE;
    s_previous=0;
}

void training_reset(void)
{
    training_stop();
    memset(s_slots,0,sizeof(s_slots));
    s_frame=0;
}

int training_start(int mode, int slot, int loop)
{
    training_stop();
    if (!training_can_record() || slot<0 || slot>=TRAINING_SLOTS ||
        (mode!=TRAINING_RECORD && mode!=TRAINING_PLAY)) return 0;
    if (mode==TRAINING_PLAY && !s_slots[slot].length) return 0;
    s_human=MEM8(DOA3_VA(0xC58E47)); s_dummy=s_human^1;
    s_character=MEM8(DOA3_VA(0x59CF59)+s_dummy*0x68);
    s_port=MEM8(DOA3_VA(0x30E3F4)+s_human);
    s_virtual_port=(s_port+1)%4;
    s_slot=slot; s_frame=0; s_loop=loop!=0; s_mode=mode;
    memset(s_filter,0,sizeof(s_filter));
    memset(s_stick_extra,0,sizeof(s_stick_extra));
    if (mode==TRAINING_RECORD) {
        s_slots[slot].length=0;
        memcpy(s_slots[slot].bindings,(void *)XBOX_PTR(DOA3_VA(0x3F6308)+s_port*20),20);
    }
    /* Discard old command history when taking control; do not alter the native
     * training configuration or the characters' current moves/positions. */
    memset((void *)XBOX_PTR(DOA3_VA(0x4DA1D0)+s_dummy*0x82),0,0x82);
    MEM16(DOA3_VA(0x591F54)+s_dummy*2)=0;
    MEM16(DOA3_VA(0x5A27C4)+s_dummy*2)=0;
    MEM16(DOA3_VA(0x596A8C)+s_dummy*2)=0;
    return 1;
}

void training_clear(int slot)
{
    if (slot<0 || slot>=TRAINING_SLOTS) return;
    training_stop();
    memset(&s_slots[slot],0,sizeof(s_slots[slot]));
}

void training_status(TrainingStatus *out)
{
    out->mode=s_mode; out->slot=s_slot; out->frame=s_frame;
    for (int i=0;i<TRAINING_SLOTS;++i) out->length[i]=s_slots[i].length;
}

int training_human_port(void)
{
    if (!training_available()) return -1;
    unsigned human=MEM8(DOA3_VA(0xC58E47));
    if (human>=2) return -1;
    unsigned port=MEM8(DOA3_VA(0x30E3F4)+human);
    return port<4 ? (int)port : -1;
}

int training_human_side(void)
{
    if (!training_available()) return -1;
    unsigned human=MEM8(DOA3_VA(0xC58E47));
    return human<2 ? (int)human : -1;
}

/* rollback.427: the guest port driving the life bar of side `side` (0
 * left, 1 right) for the netplay name tags, or -1 (a CPU). The side's
 * record +3 is the member on point (side + 2: the tag partner); its port is
 * 0x30E3F4[side + 2 * member]. A Co-Op session's other player drives the
 * Sparring dummy or the tag partner through a hand-off that puts the ports
 * back after each input window, so that player's port comes from
 * coop_port_for, as the hand-off itself does. */
int training_side_port(int side)
{
#if defined(DOA3_XBE_ID_JAPAN)
    unsigned rec, port, partner, human;
    if (side<0 || side>1) return -1;
    rec=DOA3_VA(0x59CF58)+(unsigned)side*0x68;
    partner=MEM8(DOA3_VA(0xC59866)) && MEM8(rec+3)==(unsigned)side+2;
    if (coop_on()) {
        human=coop_tag_run() ? MEM8(DOA3_VA(0x598AF2)) : MEM8(DOA3_VA(0xC58E47));
        if (human<2) {
            if (coop_tag_run() && (unsigned)side==human && partner) return coop_port_for(human);
            if (coop_sparring() && !MEM8(DOA3_VA(0xC59866)) && (unsigned)side==(human^1)) return coop_port_for(human);
        }
    }
    if (MEM8(rec)!=1) return -1;
    port=MEM8(DOA3_VA(0x30E3F4)+(partner && MEM8(DOA3_VA(0x596A40)+side) ? side+2 : side));
    return port<4 ? (int)port : -1;
#else
    (void)side;
    return -1;
#endif
}

/* rollback.427: a fight's phase 0x596A37 (0 GET READY ... 3; 4 and 5 come
 * at its end), for drawing over the life bars */
int training_fight_phase(void)
{
#if defined(DOA3_XBE_ID_JAPAN)
    return MEM8(DOA3_VA(0x596A37));
#else
    return -1;
#endif
}

/* rollback.430: whether a fight is on screen, for the name tags (Matt: the
 * host's name stayed up on the main menu and the stage select, where the
 * phase byte keeps its last value). The fight logic step 0xB9980 marks the
 * frame (training_fight_tick); a fight is live from that until Character
 * Select runs (training_fight_reset), its phase passes 3, or the step stops
 * for a second without a paused spectator view or replay holding it. */
static unsigned s_fight_frame;
static int s_fight_on;
void training_fight_tick(void)
{
    extern unsigned g_doa3_frames_presented;
    s_fight_frame = g_doa3_frames_presented;
    s_fight_on = 1;
}
void training_fight_reset(void) { s_fight_on = 0; }
/* rollback.461: a fight has run since Character Select, with no time limit
 * (the game's pause menu stops the fight step but keeps the HUD up) */
int training_fight_started(void) { return s_fight_on; }
int training_fight_live(void)
{
    extern unsigned g_doa3_frames_presented;
    extern int netboot_view_paused(void);
    int phase = training_fight_phase();
    if (!s_fight_on) return 0;
    if (phase < 0 || phase > 3) { s_fight_on = 0; return 0; }
    if (g_doa3_frames_presented - s_fight_frame > 60u && !netboot_view_paused()) { s_fight_on = 0; return 0; }
    return 1;
}

int training_port_connected(int port)
{
    /* The game's open-device mask: set while a pad is plugged into the port. */
    uint32_t open_mask_va = DOA3_IS_PAL() ? 0x006F7928u : 0x0073C8C8u;
    return port>=0 && port<4 && (MEM32(open_mask_va) & (1u<<port))!=0;
}

void training_control_set(int enabled, int port)
{
    s_ctrl_enabled=enabled!=0;
    if (port>=0 && port<4) s_ctrl_port=port;
}

void training_control_get(int *enabled, int *port)
{
    if (enabled) *enabled=s_ctrl_enabled;
    if (port) *port=s_ctrl_port;
}

int training_control_active(void) { return s_ctrl_active; }
int training_control_partner(void) { return tag_sparring(); }

float training_stagger_get(int side)
{
    return (side==0 || side==1) ? MEMF(DOA3_VA(0x4DA2D4)+side*4) : 1.0f;
}

void training_stagger_hold(int side, int enabled, float value)
{
    if (side!=0 && side!=1) return;
    if (value<1.0f) value=1.0f;
    if (value>2.0f) value=2.0f;
    s_stagger_hold[side]=enabled!=0;
    s_stagger_value[side]=value;
}

void training_stagger_hold_get(int side, int *enabled, float *value)
{
    if (side!=0 && side!=1) return;
    if (enabled) *enabled=s_stagger_hold[side];
    if (value) *value=s_stagger_value[side];
}

/* 2.0.1.9: CO-OP Sparring in netplay. Both fighters of CO-OP Sparring are
 * players, so Stagger Escape is off there; in CO-OP Tag Sparring the two
 * players share one value for the CPU team (Matt). It changes the fight, so
 * it rides in the high byte of each player's pad buttons (netboot.c,
 * netboot_pad_aux): sent, recorded, resimulated and checked with the inputs,
 * and read back from the pads the game is on, so both games and every
 * resimulation hold the same value on the same frame. The byte is the step
 * (0-20, 5 % each) and a generation (bits 5-7) a change moves one past the
 * value in force; the value in force is the host's (port 0) unless the
 * joiner's generation is 1-3 ahead of it. Each player sends its own byte and
 * takes the other's when that one is ahead (both at once: the host's). */
static unsigned s_coop_req;   /* this player's byte, as sent */
int training_coop_menu(void)
{
#if defined(DOA3_XBE_ID_JAPAN)
    extern int netboot_is_spectator(void), netboot_is_replay(void);
    return netplay_active() && coop_sparring() && !netboot_is_spectator() && !netboot_is_replay();
#else
    return 0;
#endif
}
int training_coop_stagger_side(void)
{
    unsigned human;
    if (!coop_sparring() || !sparring_is_tag()) return -1;
    human=MEM8(DOA3_VA(0xC58E47));
    return human<2 ? (int)(human^1u) : -1;
}
static unsigned coop_stagger_byte(void)
{
    extern int netboot_pad_aux(int port);
    unsigned a=(unsigned)netboot_pad_aux(0), b=(unsigned)netboot_pad_aux(1);
    unsigned d=((b>>5)-(a>>5))&7u;
    return d>=1u && d<=3u ? b : a;
}
static int coop_stagger_step(void)
{
    unsigned s=coop_stagger_byte()&31u;
    return s>20u ? 20 : (int)s;
}
unsigned training_coop_pad_aux(void)
{
    extern int netboot_pad_aux(int port);
    extern int netboot_local_port(void);
    unsigned other, d;
    int me;
    if (training_coop_stagger_side()<0) { s_coop_req=0; return 0; }
    me=netboot_local_port();
    other=(unsigned)netboot_pad_aux(me==0 ? 1 : 0);
    d=((other>>5)-(s_coop_req>>5))&7u;
    if ((d>=1u && d<=3u) || (d==0u && other!=s_coop_req && me!=0))
        s_coop_req=other;
    return s_coop_req;
}
int training_coop_stagger_get(void)
{
    return training_coop_stagger_side()<0 ? 0 : (int)(s_coop_req&31u)*5;
}
void training_coop_stagger_set(int pct)
{
    unsigned step, gen;
    if (training_coop_stagger_side()<0) return;
    step=pct<=0 ? 0u : pct>=100 ? 20u : (unsigned)(pct+2)/5u;
    gen=((coop_stagger_byte()>>5)+1u)&7u;   /* one past the value in force (a change not in force yet keeps its own) */
    s_coop_req=step|(gen<<5);
}

/* The value held for a side this frame: offline Sparring's own setting, or
 * CO-OP Tag Sparring's shared one for the CPU team. */
static int stagger_held(unsigned side, float *v)
{
    if (training_available()) { *v=s_stagger_value[side]; return s_stagger_hold[side]; }
    if ((int)side==training_coop_stagger_side()) {
        int s=coop_stagger_step();
        *v=1.0f+(float)s*0.05f;
        return s>0;
    }
    *v=1.0f;
    return 0;
}

/* Once per logic frame, before the fighters update: the stun handlers
 * (0x14D70, 0x16840, 0x1BAE0) add 0.03 per mash or take 0.01 per idle frame
 * from 0x4DA2D4[side], clamp to 1..2 and copy it to the fighter's animation
 * speed. Seeding the slot with the held value keeps that logic intact. */
static void stagger_apply(void)
{
    unsigned side;
    float v;
    for (side=0; side<2; ++side)
        if (stagger_held(side, &v)) MEMF(DOA3_VA(0x4DA2D4)+side*4)=v;
}

/* The dummy is marked human and pointed at the chosen port for the input
 * window only (the game decodes its commands from that port's pad
 * aggregate, with that port's button bindings), then restored, the same
 * way recording hands the dummy to the player. */
/* 0.2.12: Tag Sparring. Tag Battle already lets two humans share a team:
 * the four ports 0x30E3F4.. are side + 2 * team member (0x30E3F6/7 are the
 * partners'), and with the side's "two humans" flag 0x596A40[side] set (and
 * the tag flag 0xC59866) the input code (0x124B1, 0x12631) reads the port of
 * the member on point (side record +3, 0x59CF5B / 0x59CFC3), and the HUD
 * labels both members. For the input window only, the player's side gets
 * the flag and the chosen controller in its partner slot, then both are put
 * back -- the same way the dummy is handed to a controller in singles. */
static int partner_begin(void)
{
    int run=coop_tag_run();
    int coop=run || coop_sparring();
    int port, enabled=coop ? 1 : s_ctrl_enabled;
    unsigned human, phase;
    if (!run && (coop ? !sparring_is_tag() : !tag_sparring())) return 0;   /* not Tag Sparring: singles rules */
    human=run ? MEM8(DOA3_VA(0x598AF2)) : MEM8(DOA3_VA(0xC58E47)); phase=MEM8(DOA3_VA(0x596A37));
    port=coop ? coop_port_for(human) : s_ctrl_port;
    {   static unsigned s_logged_phase=99;
        if (phase!=s_logged_phase) {
            s_logged_phase=phase;
            fprintf(stderr, "[SPARRING] tag: phase %u mode %u/%u tag %u human %u ports %u %u %u %u two %u %u member %u %u on %d port %d\n",
                    phase, MEM8(DOA3_VA(0x5A2858)), MEM8(DOA3_VA(0x596A33)), MEM8(DOA3_VA(0xC59866)), human,
                    MEM8(DOA3_VA(0x30E3F4)), MEM8(DOA3_VA(0x30E3F5)), MEM8(DOA3_VA(0x30E3F6)), MEM8(DOA3_VA(0x30E3F7)),
                    MEM8(DOA3_VA(0x596A40)), MEM8(DOA3_VA(0x596A41)), MEM8(DOA3_VA(0x59CF5B)), MEM8(DOA3_VA(0x59CFC3)), enabled, port);
            fflush(stderr);
        }
    }
    if (!enabled || human>=2 || port<0 ||
        (phase>2 && !run) || (phase==0 && !run) || port==MEM8(DOA3_VA(0x30E3F4)+human) || !training_port_connected(port)) {
        s_ctrl_active=0; return 1;
    }
    s_partner_side=human;
    s_partner_old_port=MEM8(DOA3_VA(0x30E3F6)+human);
    s_partner_old_two=MEM8(DOA3_VA(0x596A40)+human);
    MEM8(DOA3_VA(0x30E3F6)+human)=(unsigned char)port;
    MEM8(DOA3_VA(0x596A40)+human)=1;
    /* rollback.165: in Time Attack / Survival Tag the flag and the partner
     * port stay set (as Tag Battle keeps them): the replay and WINNER skips
     * (phases 3-5) and other checks outside the input window read the
     * partner's pad from them (Matt: only the primary could skip). The run's
     * mode setup clears them for the next mode (0xD65A0, 0xD8CE0). */
    s_partner_modified=run ? 0 : 1;
    /* rollback.166: phase 0 only. Phase 1 is the fight itself (rb165's
     * [TAGIN] log: tags at phase 1, no phase 2 until the round ends); the
     * swap there made the waiting slot 0 read the partner's pad too, so
     * the primary could not tag back in. */
    if (phase==0 && MEM8(DOA3_VA(0x59CF5B)+human*0x68)==human+2) {
        s_partner_old_main=MEM8(DOA3_VA(0x30E3F4)+human);
        MEM8(DOA3_VA(0x30E3F4)+human)=(unsigned char)port;
        s_partner_main_modified=1;
        {   static unsigned s_said_phase=99;
            if (s_said_phase!=phase) {
                s_said_phase=phase;
                fprintf(stderr, "[SPARRING] phase %u: the partner starts, so the main port %u is the Player %d controller too\n",
                        phase, human, port+1);
                fflush(stderr);
            }
        }
    }
    if (run) {
        /* rollback.164: diagnostics for the tag-in from the primary while the
         * partner is in (Matt's netplay test: only the partner could tag the
         * primary back in). The inactive fighter's tag request is read in
         * 0x12470 from 0x30E3F4[slot], slot = the side's FighterIndex (+3),
         * flipped by 2 when 0x59CF44[side*5] == 0x588838[side*5]. Log those
         * whenever they change. */
        static unsigned s_last=0xFFFFFFFFu;
        unsigned rec=DOA3_VA(0x59CF58)+human*0x68;
        unsigned key=MEM8(rec+3) | (MEM8(DOA3_VA(0x59CF44)+human*5)<<8) | (MEM8(DOA3_VA(0x588838)+human*5)<<16) |
                     (MEM8(DOA3_VA(0x596A34))<<24);
        if (key!=s_last) {
            s_last=key;
            fprintf(stderr, "[COOP] phase %u side %u: index %u loaded %u first pick %u (588839 %u) 596A34 %u -> active slot %u, waiting slot %u; ports %u %u\n",
                    phase, human, MEM8(rec+3), MEM8(DOA3_VA(0x59CF44)+human*5), MEM8(DOA3_VA(0x588838)+human*5),
                    MEM8(DOA3_VA(0x588839)+human*5), MEM8(DOA3_VA(0x596A34)),
                    MEM8(rec+3) ^ (MEM8(DOA3_VA(0x59CF44)+human*5)!=MEM8(DOA3_VA(0x588838)+human*5) ? 2u : 0u),
                    MEM8(rec+3) ^ (MEM8(DOA3_VA(0x59CF44)+human*5)==MEM8(DOA3_VA(0x588838)+human*5) ? 2u : 0u),
                    MEM8(DOA3_VA(0x30E3F4)+human), MEM8(DOA3_VA(0x30E3F6)+human));
            fflush(stderr);
        }
    }
    if (!s_ctrl_active) {
        fprintf(stderr, "[SPARRING] %s: partner on the Player %d controller (side %u)%s\n",
                run ? (MEM8(DOA3_VA(0x596A33))==3 ? "Time Attack Tag" : "Survival Tag") : "Tag Sparring", port+1, human,
                coop ? ", Co-Op" : "");
        fflush(stderr);
    }
    s_ctrl_active=1;
    return 1;
}

/* rollback.163: START from the Co-Op partner in Time Attack / Survival Tag.
 * The pause check 0x8A2E0 looks at a side's partner pad only when its
 * two-humans flag is set, and the join check 0x88910 (NEW CHALLENGER)
 * takes any pad not claimed in 0xC5985C. Both run outside the input
 * window, so the partner's START opened a challenge (Matt's test). For each
 * call the hand-off's flag and partner port are set, and the partner's pad
 * marked claimed, as Tag Battle has them, then put back. pause = 1 for
 * 0x8A2E0 (fight phases only), 0 for 0x88910 (whenever the run is on). */
static int s_wrap_on;
static unsigned s_wrap_side, s_wrap_port;
static unsigned char s_wrap_two, s_wrap_partner, s_wrap_claimed;
static int s_wrap_human_on;
static unsigned s_wrap_dummy;
static unsigned char s_wrap_dummy_human, s_wrap_dummy_port;
void training_coop_start_begin(int pause)
{
    unsigned human, phase;
    int port;
    s_wrap_on=0;
    s_wrap_human_on=0;
    /* rollback.184: Co-Op Singles Sparring. The pause check reads only the
     * human fighters' pads (IsHuman, 0x59CF58 + side * 0x68), and the
     * dummy's side is human for the input window only, so its player could
     * not pause (Matt: only the Player 1 side paused, whoever chose). For
     * the call the dummy's side is human, its port its player's. */
    if (pause && coop_sparring() && !sparring_is_tag()) {
        unsigned dummy;
        human=MEM8(DOA3_VA(0xC58E47)); phase=MEM8(DOA3_VA(0x596A37));
        if (human>=2 || phase>2) return;
        dummy=human^1;
        port=coop_port_for(human);
        if (port<0 || !training_port_connected(port)) return;
        s_wrap_dummy=dummy;
        s_wrap_dummy_human=MEM8(DOA3_VA(0x59CF58)+dummy*0x68);
        s_wrap_dummy_port=MEM8(DOA3_VA(0x30E3F4)+dummy);
        MEM8(DOA3_VA(0x59CF58)+dummy*0x68)=1;
        MEM8(DOA3_VA(0x30E3F4)+dummy)=(unsigned char)port;
        s_wrap_human_on=1;
        return;
    }
    if (!coop_tag_run()) return;
    human=MEM8(DOA3_VA(0x598AF2)); phase=MEM8(DOA3_VA(0x596A37));
    if (pause && phase>2) return;
    port=coop_port_for(human);
    if (human>=2 || port<0 || !training_port_connected(port)) return;
    s_wrap_side=human; s_wrap_port=(unsigned)port;
    s_wrap_two=MEM8(DOA3_VA(0x596A40)+human);
    s_wrap_partner=MEM8(DOA3_VA(0x30E3F6)+human);
    s_wrap_claimed=MEM8(DOA3_VA(0xC5985C)+port);
    MEM8(DOA3_VA(0x596A40)+human)=1;
    MEM8(DOA3_VA(0x30E3F6)+human)=(unsigned char)port;
    MEM8(DOA3_VA(0xC5985C)+port)=1;
    s_wrap_on=1;
}
/* rollback.167: back to the character select from the pause in Co-Op Time
 * Attack / Survival Tag. 0xCAAA0 rebuilds the select from the controller
 * list and, with 0x596A40[side] set, takes Tag Battle's two-human path for
 * that side, which the one-chooser select does not support (rb158/159):
 * the chooser's cursor drove the partner pick and the partner came out as
 * Zack or random (Matt and puppy). rb165 leaves the flag set for the run, so
 * put the side back to the one-controller setup first (as 0xD8CE0 has it:
 * no two-humans flag, the partner slot on the chooser); the hand-off sets
 * them again in the next fight. */
void training_coop_select_reset(void)
{
    unsigned human;
    if (!coop_tag_run()) return;
    human=MEM8(DOA3_VA(0x598AF2));
    if (human>=2) return;
    if (MEM8(DOA3_VA(0x596A40)+human) || MEM8(DOA3_VA(0x30E3F6)+human)!=MEM8(DOA3_VA(0x30E3F4)+human)) {
        fprintf(stderr, "[COOP] back to the character select: side %u to one controller again\n", human);
        fflush(stderr);
    }
    MEM8(DOA3_VA(0x596A40)+human)=0;
    MEM8(DOA3_VA(0x30E3F6)+human)=MEM8(DOA3_VA(0x30E3F4)+human);
}
void training_coop_start_end(void)
{
    if (s_wrap_human_on) {
        MEM8(DOA3_VA(0x30E3F4)+s_wrap_dummy)=s_wrap_dummy_port;
        MEM8(DOA3_VA(0x59CF58)+s_wrap_dummy*0x68)=s_wrap_dummy_human;
        s_wrap_human_on=0;
    }
    if (!s_wrap_on) return;
    MEM8(DOA3_VA(0xC5985C)+s_wrap_port)=s_wrap_claimed;
    MEM8(DOA3_VA(0x30E3F6)+s_wrap_side)=s_wrap_partner;
    MEM8(DOA3_VA(0x596A40)+s_wrap_side)=s_wrap_two;
    s_wrap_on=0;
}

static void control_begin(void)
{
    int coop=coop_sparring();
    int port=coop ? coop_port() : s_ctrl_port;
    if (partner_begin()) return;
    /* The overlay being open does not matter (0.1.14): only recording
     * stops with it, since the recorder reads the player's own pad. */
    int want=coop ? (port>=0 && singles_ready_coop() && port!=(int)MEM8(DOA3_VA(0x30E3F4)+MEM8(DOA3_VA(0xC58E47))) &&
                     training_port_connected(port))
                  : (s_ctrl_enabled && s_mode==TRAINING_IDLE && training_can_record() &&
                     port!=training_human_port() && training_port_connected(port));
    if (!want) { s_ctrl_active=0; return; }
    s_ctrl_dummy=MEM8(DOA3_VA(0xC58E47))^1;
    if (coop && !s_ctrl_active) {
        fprintf(stderr, "[SPARRING] Co-Op: dummy on the Player %d controller (side %u)\n", port+1, s_ctrl_dummy);
        fflush(stderr);
    }
    /* Not in netplay: whether it was handed over last frame is this game's
     * own state, which a resim does not repeat. */
    if (!s_ctrl_active && !coop) {
        /* Taking over from the CPU: drop its pending command history, as
         * recording does. */
        memset((void *)XBOX_PTR(DOA3_VA(0x4DA1D0)+s_ctrl_dummy*0x82),0,0x82);
        MEM16(DOA3_VA(0x591F54)+s_ctrl_dummy*2)=0;
        MEM16(DOA3_VA(0x5A27C4)+s_ctrl_dummy*2)=0;
        MEM16(DOA3_VA(0x596A8C)+s_ctrl_dummy*2)=0;
    }
    s_ctrl_old_port=MEM8(DOA3_VA(0x30E3F4)+s_ctrl_dummy);
    s_ctrl_old_human=MEM8(DOA3_VA(0x59CF58)+s_ctrl_dummy*0x68);
    MEM8(DOA3_VA(0x30E3F4)+s_ctrl_dummy)=(unsigned char)port;
    MEM8(DOA3_VA(0x59CF58)+s_ctrl_dummy*0x68)=1;
    s_ctrl_modified=1;
    s_ctrl_active=1;
}

void training_input_begin(void)
{
    training_input_end();
    stagger_apply();
    control_begin();
    if (s_mode==TRAINING_IDLE) return;
    if (!training_can_record() || doa3_ui_visible() ||
        MEM8(DOA3_VA(0xC58E47))!=s_human || MEM8(DOA3_VA(0x30E3F4)+s_human)!=s_port ||
        MEM8(DOA3_VA(0x59CF59)+s_dummy*0x68)!=s_character) {
        training_stop(); return;
    }
    Recording *clip=&s_slots[s_slot];
    RecordedInput input;
    s_record_tick=s_mode==TRAINING_RECORD;
    if (s_record_tick) {
        if (clip->length==TRAINING_MAX_FRAMES) { training_stop(); return; }
        /* Start and Back operate native menus/reset; never record them. */
        input.buttons=MEM16(DOA3_VA(0x73C8D0)+s_port*0x2C)&0xFFCF;
        memcpy(input.sticks,(void *)XBOX_PTR(DOA3_VA(0x73C8EC)+s_port*0x2C),sizeof(input.sticks));
        input.mirrored=(unsigned char)dummy_mirrored();
        clip->input[clip->length++]=input;
        s_frame=clip->length;
    } else {
        if (s_frame==clip->length) {
            if (!s_loop) { training_stop(); return; }
            s_frame=0;
        }
        input=clip->input[s_frame++];
        /* 0.2.19: the pad is screen-relative and the game turns left/right
         * into back/forward by PlayerDisplayDirection (0x4DA37C[side], 1 =
         * facing left; 0x1C570 swaps lever bits 0x40/0x80 with it). Recorded
         * on one side and played on the other, mirror the clip's left/right
         * (D-pad bits 4/8, both sticks' X) so forward stays forward. */
        int now=dummy_mirrored();
        {   static int s_last=-1; static unsigned s_logs;
            if (now!=s_last && s_logs<40) {
                ++s_logs;
                fprintf(stderr,"[SPARRING] playback frame %d: dummy %s (dummy dir %u move %04X state %u, player dir %u move %04X state %u), clip %s\n",
                        s_frame-1, now ? "mirrored" : "normal",
                        MEM8(DOA3_VA(0x4DA37C)+s_dummy), MEM16(DOA3_VA(0x59CF86)+s_dummy*0x68), MEM8(DOA3_VA(0x59CF8B)+s_dummy*0x68),
                        MEM8(DOA3_VA(0x4DA37C)+s_human), MEM16(DOA3_VA(0x59CF86)+s_human*0x68), MEM8(DOA3_VA(0x59CF8B)+s_human*0x68),
                        input.mirrored ? "mirrored" : "normal");
            }
            s_last=now; }
        if (now != input.mirrored) {
            unsigned short b=input.buttons;
            input.buttons=(unsigned short)((b & ~0x000C) | ((b & 4) << 1) | ((b & 8) >> 1));
            input.sticks[0]=input.sticks[0]==-32768 ? 32767 : (short)-input.sticks[0];
            input.sticks[2]=input.sticks[2]==-32768 ? 32767 : (short)-input.sticks[2];
        }
    }
    unsigned agg=DOA3_VA(0x73C8D0)+s_virtual_port*0x2C;
    unsigned short buttons=input.buttons;
    memcpy(s_aggregate,(void *)XBOX_PTR(agg),sizeof(s_aggregate));
    memcpy(s_extra,(void *)XBOX_PTR(DOA3_VA(0x4DA600)+s_virtual_port*8),sizeof(s_extra));
    memcpy(s_bindings,(void *)XBOX_PTR(DOA3_VA(0x3F6308)+s_virtual_port*20),sizeof(s_bindings));
    memcpy(s_old_filter,(void *)XBOX_PTR(DOA3_VA(0x4DA5C0)+s_virtual_port*16),sizeof(s_old_filter));
    s_old_analog=MEM8(DOA3_VA(0x5A0B41)+s_virtual_port);
    s_old_port=MEM8(DOA3_VA(0x30E3F4)+s_dummy);
    s_old_human=MEM8(DOA3_VA(0x59CF58)+s_dummy*0x68);
    if (s_record_tick) {
        memcpy(s_human_aggregate,(void *)XBOX_PTR(DOA3_VA(0x73C8D0)+s_port*0x2C),sizeof(s_human_aggregate));
        memcpy(s_human_extra,(void *)XBOX_PTR(DOA3_VA(0x4DA600)+s_port*8),sizeof(s_human_extra));
        memset((void *)XBOX_PTR(DOA3_VA(0x73C8D0)+s_port*0x2C),0,sizeof(s_human_aggregate));
        memset((void *)XBOX_PTR(DOA3_VA(0x4DA600)+s_port*8),0,sizeof(s_human_extra));
    }
    memset((void *)XBOX_PTR(agg),0,sizeof(s_aggregate));
    MEM32(agg)=buttons;
    MEM32(agg+4)=s_previous;
    MEM32(agg+8)=buttons & ~s_previous;
    MEM32(agg+12)=s_previous & ~buttons;
    /* 1EF20 converts these stick axes to native movement, including its
     * hysteresis and pressed/held/released edges. Keep that history per clip. */
    memcpy((void *)XBOX_PTR(agg+0x1C),input.sticks,sizeof(input.sticks));
    memcpy((void *)XBOX_PTR(DOA3_VA(0x4DA600)+s_virtual_port*8),s_stick_extra,sizeof(s_stick_extra));
    memcpy((void *)XBOX_PTR(DOA3_VA(0x4DA5C0)+s_virtual_port*16),s_filter,sizeof(s_filter));
    memcpy((void *)XBOX_PTR(DOA3_VA(0x3F6308)+s_virtual_port*20),clip->bindings,20);
    MEM8(DOA3_VA(0x5A0B41)+s_virtual_port)=0;
    MEM8(DOA3_VA(0x30E3F4)+s_dummy)=(unsigned char)s_virtual_port;
    MEM8(DOA3_VA(0x59CF58)+s_dummy*0x68)=1;
    s_previous=buttons;
    s_modified=1;
}

/* 0.1.14: the CPU's stun handler (0x16840) first resets the value to 1.00
 * when the fighter's +0x59 is 1 (a CPU fighter), then adds its random mash
 * or decays, and copies the result to the fighter's animation speed (+0x10)
 * on every path. Seeding the slot is therefore lost for a CPU dummy. Around
 * that handler: note the base it starts from, and afterwards put the held
 * value in its place with that frame's change on top, in both the slot and
 * the animation speed. */
static float s_cpu_base, s_cpu_value;
static int s_cpu_side = -1;
void training_stagger_cpu_before(void)
{
    unsigned side=MEM8(DOA3_VA(0x4DA2DD)), fighter=MEM32(DOA3_VA(0x4DA1C4));
    s_cpu_side=-1;
    if (side>1 || !fighter || !stagger_held(side, &s_cpu_value)) return;
    s_cpu_side=(int)side;
    s_cpu_base=MEM8(fighter+0x59)==1 ? 1.0f : MEMF(DOA3_VA(0x4DA2D4)+side*4);
}
void training_stagger_cpu_after(void)
{
    unsigned fighter;
    float v;
    if (s_cpu_side<0) return;
    fighter=MEM32(DOA3_VA(0x4DA1C4));
    v=s_cpu_value+(MEMF(DOA3_VA(0x4DA2D4)+s_cpu_side*4)-s_cpu_base);
    if (v<1.0f) v=1.0f;
    if (v>2.0f) v=2.0f;
    MEMF(DOA3_VA(0x4DA2D4)+s_cpu_side*4)=v;
    if (fighter) MEMF(fighter+0x10)=v;
    s_cpu_side=-1;
}

/* 0.2.5: in Sparring the game runs a fighter that is not human through
 * 0x1817E0 (the dummy), not the CPU (0x12EC0) or player (0x19790) code, so
 * none of the three stun routines runs for it: its critical stun (state
 * +0x33 == 8 in its record 0x59CF58 + side*0x68) plays at the animation
 * speed +0x10 the stun started with, which is what the game shows for a
 * dummy that never mashes. With a hold set, after 0x1817E0 the value is put
 * in the slot and in +0x10 while the stun lasts; when it ends, a speed still
 * equal to the held value goes back to 1.00. */
void training_stagger_dummy(void)
{
    static int s_set[2], s_log;
    unsigned side=MEM8(DOA3_VA(0x4DA2DD)), fighter;
    float v;
    int held, offline=training_available();
    if (side>1 || (!offline && (int)side!=training_coop_stagger_side())) return;
    fighter=MEM32(DOA3_VA(0x4DA1C4));
    if (!fighter) return;
    held=stagger_held(side, &v);
    if (held && MEM8(fighter+0x33)==8) {
        MEMF(DOA3_VA(0x4DA2D4)+side*4)=v;
        MEMF(fighter+0x10)=v;
        if (!s_set[side] && s_log<8) {
            s_log++;
            fprintf(stderr,"[STAGGER] Sparring dummy, side %u: stun at %.2f\n",side,v);
            fflush(stderr);
        }
        s_set[side]=1;
    } else if (!offline) {
        /* 2.0.1.9: netplay: from guest memory alone (s_set is this game's
         * own state, which a resimulation does not go back with) */
        if (v>1.0f && MEMF(fighter+0x10)==v) MEMF(fighter+0x10)=1.0f;
    } else if (s_set[side]) {
        if (MEMF(fighter+0x10)==v) MEMF(fighter+0x10)=1.0f;
        s_set[side]=0;
    }
}
