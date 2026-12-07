/* rollback.480: DOA2 Ultimate's Yozakura as DOA3 stage 0x58 (yozakura.c). */
#ifndef DOA3_YOZAKURA_H
#define DOA3_YOZAKURA_H

#include <stdint.h>

/* Names the stage's two files in the T: name table from index `next` and
 * points stage 0x58's file table row at them, when datahdd.afs is imported
 * and the game is offline; returns the next free index. */
uint32_t yoz_names_init(uint32_t next, uint32_t max);
/* 1 once the stage can be loaded. */
int yoz_ready(void);

/* The Stage Select table (16-byte rows, 0x29C960 in the XBE): moved to a
 * guest allocation with room for Yozakura's row 0x0F when the stage is
 * ready; the generated code and recomp_manual.c read it through this. */
extern uint32_t g_stage_rows;
/* The Stage Select cameras of stages 0x32+ ({u16 script ids, count} each,
 * 0x3EC910 in the XBE, up to 0x4D): moved with an entry for Yozakura's
 * flyby; the generated Stage Select code (0x53110, 0xD2B40, 0xD3230) reads
 * them through this. */
extern uint32_t g_stage_cams;
/* The stages' reverb rooms ({room, slow-motion room} by stage bank,
 * 0x299AD8 in the XBE, up to 0x4D): moved with Yozakura's; the generated
 * 0xE8290 and 0xE89A0 read them through this. */
extern uint32_t g_stage_rooms;
/* The I3DL2 room presets (0x2D3EB8 in the XBE, 0x30 bytes each, 51):
 * moved with DOA2U's two Yozakura rooms after them; every reader in the
 * generated code goes through this. */
extern uint32_t g_i3dl2_rooms;
#define YOZ_STAGE_ROW 0x0Fu
/* After the list builder (0xCD620): Yozakura's row before Random in the
 * single fights' list when the dip switch is on. */
void yoz_stage_list(void);

/* The override hooks (recomp_manual.c). */
void yoz_after_floor(void);   /* after SetupFloorAndWalls (0xDBA40) */
int  yoz_stage_loaded(void);  /* HandleStageDataLoaded (0xE8A70): 1 when it handled the call */
int  yoz_draw_current(void);  /* DrawCurrentStage (0xE8590): 1 when it handled the call */
int  yoz_stage_lights(void);  /* LoadStageLights (0xBC530): 1 when it handled the call */
int  yoz_stage_fog(void);     /* SetStageFog (0xBD830): 1 when it handled the call */
void yoz_fighter_lights_enter(void);   /* around LoadFighterLights (0xBC680) */
void yoz_fighter_lights_leave(void);
void yoz_fx_flush(void);       /* after the frame's opaque render list (0x180730): the effects list */
int  yoz_refl_scene(void);     /* DOA3's reflection callbacks (0xEF2A0 / 0xEF2F0 / 0xEF340): 1 when */
int  yoz_refl_target(void);    /* it handled the call (the river's reflection) */
int  yoz_refl_textures(void);
void yoz_frame(void);         /* once a frame, at its end (d3d4134_frame_done) */
/* DOA3's stage props (the per-stage switches 0xE8DC0 count, 0xE8E60
 * collider, 0xE8FD0 impact; DOA2U's prop interface): Yozakura's two cherry
 * trees. Each returns -1 / 0 when the stage is not Yozakura. */
int  yoz_prop_count(void);
int  yoz_prop_collider(unsigned i, uint32_t out);
int  yoz_prop_impact(unsigned i);
int  yoz_props_on(void);      /* 0xDCED0 / 0xDDDF0: a prop hit is wall type 0x18, as Forest's trees */

#endif
