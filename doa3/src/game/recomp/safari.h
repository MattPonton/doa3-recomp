/* DOA2 Ultimate's Safari as DOA3 stage 0x5A (safari.c).
 * What every imported stage shares is d2s.h's; how to fill this file:
 * docs/STAGE_IMPORT_GUIDE.md section 22, the stage: docs/SAFARI_PORT.md. */
#ifndef DOA3_SAFARI_H
#define DOA3_SAFARI_H

#include <stdint.h>
#include "d2s.h"

/* The core's entry points (d2s.c k_g). */
/* Safari: DOA2U 0x34 as DOA3 0x5A (D2S_SAFARI) */
int  sf_boot(void);
void sf_draw(int live);
int  sf_surface(float x, float z);
void sf_late(void);                               /* extra effect slot 5: after the fighters */
void sf_event(int f, int kind, int wall2u);       /* DOA2U 0x14A380 -> Safari_HandleStageEvent */
void sf_replay(uint8_t *bytes, int play);         /* D2S_REPLAY_BYTES a frame */
extern const D2SProps sf_props;                   /* 0x78D668: 3 props */

/* The animals (safari_actors.c), for safari.c. Without DOA2U's motion files
 * every call does nothing (sfa_react still bursts the event's dust). */
#define SFA_REPLAY_BYTES 32u
int  sfa_load(void);                              /* once: 1 ready */
void sfa_create(int flyby);                       /* 0x24B180, a round */
void sfa_round(void);                             /* a round's reset of the leaves */
void sfa_restart(void);                           /* 0x24D920: the fight's introduction, replay or end began */
void sfa_replay_jump(void);                       /* DOA2U's reset flag in the replay */
void sfa_begin(int area, int flyby, int run);     /* the frame; run: not frozen, not paused */
void sfa_events(int *ev, int *count, int fighter, void (*splash)(const float *at));   /* 0x24D330 */
void sfa_step(void);                              /* 0x24D920: clips, walks, heads */
void sfa_draw(float (*fade)(int));                /* 0x24D920's draws */
void sfa_leaves(int ev, int count, int live);     /* 0x245580 / 0x245400 / 0x245780 */
void sfa_react(int ev, int count, int fighter);   /* 0x250FC0 */
void sfa_hide_frame(const int *in10);             /* 0x2458D0 */
void sfa_reflect(float plane, unsigned flyby_frames, void (*put)(uint32_t id, float a));   /* 0x248B20 */
void sfa_sounds(int ev, int count);               /* 0x240C20 */
int  sfa_prop(int i, float *x, float *z, uint32_t *yaw);   /* props 1 / 2: 0 away */
void sfa_replay_save(uint8_t *b, int area);       /* 0x243DE0: SFA_REPLAY_BYTES */
void sfa_replay_load(const uint8_t *b, int area); /* 0x243820 */
void sfa_test_line(char *o, unsigned n);

#endif
