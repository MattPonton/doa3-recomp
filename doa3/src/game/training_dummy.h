#ifndef DOA3_TRAINING_DUMMY_H
#define DOA3_TRAINING_DUMMY_H
#ifdef __cplusplus
extern "C" {
#endif
#define TRAINING_SLOTS 3
#define TRAINING_MAX_FRAMES 600
enum { TRAINING_IDLE, TRAINING_RECORD, TRAINING_PLAY };
typedef struct TrainingStatus {
    int mode, slot, frame, length[TRAINING_SLOTS];
} TrainingStatus;
int training_available(void);
int training_can_record(void);
int training_start(int mode, int slot, int loop);
void training_stop(void);
void training_clear(int slot);
void training_status(TrainingStatus *out);
/* Guest input-fiber boundaries; never called from a host input poll. */
void training_input_begin(void);
void training_input_end(void);
/* rollback.163: around the pause check (pause 1) and the join check (0):
 * the Co-Op partner's START pauses instead of a NEW CHALLENGER. */
void training_coop_start_begin(int pause);
void training_coop_start_end(void);
void training_coop_select_reset(void);   /* rollback.167: before 0xCAAA0 */
void training_reset(void);

/* 0.1.12: a second controller drives the dummy. port is the guest port
 * (0-3, Controls tab "Player N"). The dummy goes back to the CPU whenever
 * that port is unplugged, is the human's own port, or a recording or
 * playback is running. */
void training_control_set(int enabled, int port);
void training_control_get(int *enabled, int *port);
/* 1 while the dummy is on the controller this frame, 0 on the CPU. */
int training_control_active(void);
/* 0.2.12: 1 in Tag Sparring, where the setting drives the player's tag
 * partner instead of the dummy. */
int training_control_partner(void);
/* Guest port of the human player in the current Sparring fight, or -1. */
int training_human_port(void);
int training_port_connected(int port);
int training_side_port(int side);
int training_fight_phase(void);    /* rollback.427 */
void training_fight_tick(void);    /* rollback.430 */
void training_fight_reset(void);
int training_fight_live(void);   /* rollback.427: the port driving that life bar, or -1 */
int training_fight_started(void);   /* rollback.461 */
/* Side (0/1) of the human fighter in the current Sparring fight, or -1. */
int training_human_side(void);

/* 0.1.12: Stagger Escape (critical-stun mash value, 1.00-2.00), per fighter
 * side 0/1 (0x4DA2D4 + side*4). Held values are written at the start of
 * every logic frame; the game applies that frame's mash/decay on top. */
float training_stagger_get(int side);
void training_stagger_hold(int side, int enabled, float value);
void training_stagger_hold_get(int side, int *enabled, float *value);
/* Around the CPU stun handler 0x16840 (recomp_manual.c). */
void training_stagger_cpu_before(void);
void training_stagger_cpu_after(void);
void training_stagger_dummy(void);
/* 2.0.1.9: CO-OP Sparring in netplay (training_dummy.c). 1 for the two
 * players in a CO-OP Sparring fight (not spectators or a replay). */
int training_coop_menu(void);
/* The side whose Stagger Escape the players share (CO-OP Tag Sparring's CPU
 * team), or -1 (CO-OP Sparring: both fighters are players). */
int training_coop_stagger_side(void);
int training_coop_stagger_get(void);        /* 0-100 % */
void training_coop_stagger_set(int pct);
unsigned training_coop_pad_aux(void);       /* netboot.c: the byte this player's pad carries */
#ifdef __cplusplus
}
#endif
#endif
