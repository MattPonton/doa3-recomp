/* rollback.480: DOA2 Ultimate's stages in DOA3, the guest side's core
 * (d2s.c): what every imported stage shares (its T: names and file row,
 * the relocated per-stage tables, Stage Select, the ground, lights, fog,
 * sounds, footsteps and body falls, DOA2U's shared wall rules (prop
 * reactions, the secondary fall-over group), the draw hook, the test
 * autopilot) and the helpers the stages' own files use to run DOA2U's
 * stage code on DOA3's engine (yozakura.c, kokuan.c).
 * The method: docs/STAGE_IMPORT_GUIDE.md. Offline only. */
#ifndef DOA3_D2S_H
#define DOA3_D2S_H

#include <stdint.h>
#include <string.h>
#include "../doa2u_stage.h"
#include "d2s_guest.h"

/* ── the hooks (recomp_manual.c) ───────────────────────────────────────── */
/* Names every ready stage's files in the T: name table from index `next`
 * and points their file table rows at them, when datahdd.afs is imported
 * and the game is offline; returns the next free index. */
/* Initialize relocated stage/TDATA table globals for the active XBE region
 * (JAPAN vs EUROPE) right after doa3_xbe_layout_select() and before boot. */
void d2s_init_region_defaults(void);
uint32_t d2s_names_init(uint32_t next, uint32_t max);
int  d2s_ready(int s);           /* 1 once stage s can be loaded */
void d2s_stage_list(void);       /* after the list builder (0xCD620) */
void d2s_after_floor(void);      /* after SetupFloorAndWalls (0xDBA40) */
void d2s_load_file(void);        /* before LoadFile (0x85C40): the stage sound banks */
int  d2s_footstep(void);         /* PlayFootstepSE (0x99B30): 1 when it handled the call */
void d2s_body_fall(uint32_t f);  /* after PlayBodyFallSoundEffect (0x99A40): DOA2U's second sound for the surface */
int  d2s_prop_reaction(uint32_t f);    /* 0xA7990 (gen hand edits): 1 to give fighter f Lost World's prop reaction */
int  d2s_secondary(void);              /* DOA2U's CheckSecondaryFallOverStage 0x101C00 for the current imported stage (gen hand edits, 0xABB40) */
int  d2s_move_bounds(uint32_t *begin, uint32_t *end);   /* 0xAA8C0 (rollback.484): the current imported stage's area's move-dependent boundary sets (DOA2U 0x105380), guest [begin, end); 0 none */
int  d2s_stage_loaded(void);     /* HandleStageDataLoaded (0xE8A70): 1 when it handled the call */
int  d2s_draw_current(void);     /* DrawCurrentStage (0xE8590): 1 when it handled the call */
void d2s_test_fight_list(void);  /* rollback.490: testing, after the fight-list builders */
int  d2s_stage_lights(void);     /* LoadStageLights (0xBC530): 1 when it handled the call */
int  d2s_shadow(void);           /* rollback.495: after 0x51150, DOA2U's shadow opacity and light for an imported stage (-1 none) */
int  d2s_stage_fog(void);        /* SetStageFog (0xBD830): 1 when it handled the call */
void d2s_fighter_lights_enter(void);   /* around LoadFighterLights (0xBC680) */
void d2s_fighter_lights_leave(void);
void d2s_frame(void);            /* once a frame, at its end (d3d4134_frame_done) */
/* DOA3's stage props (0xE8DC0 count, 0xE8E60 collider, 0xE8F60 inactive,
 * 0xE8FD0 impact; 0xDCED0 / 0xDDDF0 a hit prop's wall type) for the current
 * imported stage: each returns 0 (count -1) when the stage is not one, so
 * DOA3's own code runs. */
int  d2s_prop_count(void);
int  d2s_prop_collider(unsigned i, uint32_t out);   /* 1: filled (EAX set) */
int  d2s_prop_disabled(unsigned i, uint32_t *r);
int  d2s_prop_impact(unsigned i, unsigned fighter);
int  d2s_props_on(void);
uint32_t d2s_prop_yaw(unsigned i);   /* 0xDCED0 / 0xDCCA0: prop i's Y turn, 16-bit */
/* rollback.486, the shared-core pass: */
int  d2s_danger_stage(void);                 /* DOA2U's danger group 0x101B10 for the current imported stage (gen hand edit in 0xA8B10) */
void d2s_danger_ko(void);   /* DOA2U's 0x87D22C = 2 as DOA3's 0x5A25DC = 2 (guide 27.3, rollback.493) */
int  d2s_danger_stage_id(uint32_t doa3_id);  /* DOA2U's danger-wall group 0x101B10 for that id (the 0xABAE0 override, rollback.492) */
int  d2s_fall_over_stage(uint32_t doa3_id);  /* DOA2U's IsStageFallOverWallAllowed 0x101B80 (the 0xABAE0 override; Koku An is kokuan.c's) */
int  d2s_fall_kept(uint32_t f);              /* 0xA8B10: DOA2U 0x107B60's keep rule for state 4 (1 keep, 0 splat, -1 not such a stage) */
int  d2s_fall_reaction_row(void);            /* 0xA7990: DOA2U 0x107550's splat row for a state-4 fighter (0 none) */
uint32_t d2s_select_name_pos(uint32_t sprite, uint32_t pos);   /* 0xD1F10 (gen hand edit): the stage name's position by its width */
uint32_t d2s_select_map(uint32_t row);       /* 0xD1F10 (gen hand edits): the world map's element, or DOA2U's logo for an imported stage's row */
int  d2s_stage_list_row(uint32_t pos);        /* the Stage Select row at a list position, -1 no list */
int  d2s_stage_list_find(int row);           /* its position now (Random's for an imported row gone, -1 not listed) */
void d2s_stage_list_refresh(void);           /* entering Stage Select: the imported rows by the dip switch now */
int  d2s_random_fill(uint32_t list, uint32_t n);   /* FillStageListFromPool 0x7E290 on DOA3's stage pool, with the imported stages (0: DOA3's) */
void d2s_random_tag_list(void);              /* after 0x77390 / 0x776D0 built a Tag mode's fights: the imported Tag stages too */
int  d2s_random_rematch(uint32_t count, uint32_t *st);   /* 0x77DC0's rematch Random re-roll over `count`: 1 an imported stage instead */
int  d2s_low_rail(uint32_t type);             /* 0xAB240 / 0xAB2E0 / 0xAB380 (gen hand edits): an imported stage's low fall-over wall (0xD) is a half wall */
int  d2s_rail_stage(void);                    /* 0xA9BD0 / 0xA96A0 (gen hand edits): DOA2U 0x101CE0, throws go over its rails as on Lorelei */
int  d2s_fall_over_allowed(void);            /* DOA2U IsStageFallOverWallAllowed 0x101B80, the current stage and area */
/* DOA2U AnimDefs and motions for DOA3's common banks (d2s_vault.c; the
 * tumble's too): an AnimDef's halfwords converted (0 an unknown opcode), a
 * motion of comon.mot copied into DOA3's empty slot of the same number */
int  d2s_anim_convert(const uint8_t *am, uint32_t an, uint32_t off, uint16_t *out, int cap, int *n, uint16_t *mot, int *nm);
int  d2s_anim_motion(const uint8_t *mo, uint32_t mn, uint32_t m, uint32_t *done, int cap, int *nd);
/* DOA2U's stair tumble (d2s_tumble.c): the faller of a stair transition
 * (D2STiers.stair_tids) rolls down the slope to floor type 7, the area
 * switches there and the other fighter jumps down. A stage only gives its
 * stair_tids; the rest is shared. */
int  d2s_tumbling(int f);                    /* DOA2U FUN_0010BB40: 0 none, 1 the start, 2 the long roll, 3 the end */
int  d2s_tumble_ready(void);                 /* its moves were imported */
int  d2s_stair_now(void);                    /* IsStairTransition of the current TransitionID (d2s_tiers.c) */
int  d2s_stair_throw(void);                  /* a stage-fall throw came onto a stair: the switch goes on to the area below */
int  d2s_tumble_place(const float *pos, float *start, float *target);   /* DOA2U FUN_000F55A0's table 0x69EED8: where a faller onto a slope starts and falls to */
void d2s_tumble_boot(void);
int  d2s_tumble_entry(uint32_t move, uint32_t *entry);
int  d2s_tumble_landing(uint32_t f);
int  d2s_tumble_next(uint32_t f);
int  d2s_tumble_lands(uint32_t f);
void d2s_tumble_landing_point(uint32_t f);
int  d2s_tumble_jump(uint32_t j);
void d2s_tumble_switched(void);
int  d2s_tumble_damage(uint32_t f);
uint32_t d2s_tumble_cap(uint32_t f, uint32_t dmg);
void d2s_vault_boot(void);                   /* after 0x83510: DOA2U's vault (splat row 9) AnimDefs and motions into DOA3's common banks */
int  d2s_vault_entry(uint32_t move, uint32_t *entry);   /* 0xAE660 / 0xB12A0: the vault's move entry for a carrier move */
int  d2s_vault_check(uint32_t f);            /* before 0xA7990: DOA2U 0x107550's vault over a 0x22 wall for fighter f */
void d2s_vault_start(uint32_t f);            /* after 0xA7990: its move, height and FALLING */
void d2s_replay_save(void);                  /* d2s_draw_current, a live frame: the stage's state into the recorded frame */
void d2s_replay_load(void);                  /* after ReplayPlayFrame 0x99D00 */
int  d2s_head_hit(int f);                    /* DOA2U 0x14A490 for the current imported stage: 1 when it took the hit */
int  d2s_height(float x, float z, float *y); /* 0xDBE20 override: the stage's own SampleHeight, 1 when it gave one */
int  d2s_replay(void);                       /* the KO replay is playing (phase 0x596A37 == 3) */
void d2s_shadow_scale(int s, float v);       /* DOA2U 0x622F0: the fighters' shadows at v of stage s's strength (1 full) */
int  d2s_live_fight(void);                   /* a fight frame (scene 1), not a replay */
int  d2s_slam_type(int f);                  /* DOA2U's GroundSlamType: Player +0x62, or 4 at a strike's floor impact (d2s.c) */

/* The relocated tables (the generated code reads them through these). */
extern uint32_t g_stage_rows, g_sprite_rects, g_stage_cams, g_stage_rooms, g_i3dl2_rooms;
extern uint32_t g_stage_envs, g_stage_env_last;
/* rollback.487 (STAGE_IMPORT_GUIDE.md 23): g_abStageTierPartner (0x2FF818,
 * 0x100 bytes once relocated) and its last index; TransitionDefinitions
 * (0x21FC58, 0xC-byte rows to 0xFF) with the imported stages' rows; the
 * ground's height scale (0x2511BC's 1/1024, per area) */
extern uint32_t g_tier_partner, g_tier_partner_last, g_trans_defs;
extern float g_d2s_hscale;

/* ── rollback.487: the hooks of the shared tier / area machinery (d2s_tiers.c) ── */
int  d2s_tier_next(uint32_t f);        /* 0xDBCC0 (EAX the faller): the next area of an imported stage; 1 handled */
void d2s_trans_row_put(int s, int na, int tid);   /* from a next_area: transition tid's ExtraInfo row for area na, when they differ (both tiers' copies) */
int  d2s_trans_index(int tier);        /* 0xA8370: the ExtraInfo row (DOA2U's SubStageID for an imported stage, else the tier byte) */
int  d2s_fall_damage(uint32_t f);      /* 0xA68C0 (ECX the fighter): DOA2U's per-stage fall damage (0x101EC0) where DOA3 has none; -1 DOA3's */
void d2s_landing_pre(void);          /* before 0xA1F00: the state d2s_landing starts from */
void d2s_leave_pos(int f, float *o); /* bone 0 of f when the last transition switched, in the space it left */
void d2s_landing(uint32_t f);          /* after 0xA1F00 (EAX the fighter): the stage's landing point (DOA2U 0x14AF60) */
void d2s_landing_rebase(int after);   /* around 0xA8510: DOA2U's switch moves the landing targets with the fighters, DOA3's does not */
int  d2s_pass_through(void);           /* after 0xA77B0: the faller is through a passage area (D2STiers.pass), the switch is due now */
int  d2s_fall_camera(uint32_t cam);    /* 0x21DD0: DOA2U's scripted fall shots (0x64A560), every imported stage with a transition; 1 handled */
int  d2s_fall_shot(void);              /* such a shot is running: DOA2U's "camera state 0x1B" (0 in a replay) */
int  d2s_fall_throw(int f);          /* f throws or is thrown by a stage-fall throw, its start (0xA96A0 / DOA2U 0x104310 kind 1) or its fall (kind 5) */
void d2s_jump_anchor_for(uint32_t j); /* 0xA6F80 (loc_000A7180): DOA2U GetStageTransitionAnchor (0x14B010) / 0x1027B0 at jump time */
float d2s_jump_vy_scale(void);         /* 0xA2AF0: DOA2U InitStageTransitionJump (0xF39E0) vertical speed multiplier (0 = DOA3's 10.0) */
int  d2s_transition_active(void);      /* an imported stage's transition with DOA2U's anchors is on (0xA6F80 / 0xA2AF0) */
int  d2s_switch_waits(void);           /* 0xA72A0 (gen hand edit): DOA2U 0x108200's wait for a stage-fall throw's fall move, onto a stair */
int  d2s_immediate_switch(void);       /* 0xA72A0 (gen hand edit): DOA2U's immediate switch (0x108200 cases 0 / 1, no drop) */
int  d2s_stage_fall_throw_off(void);   /* 0xA96A0 (gen hand edit): no stage-fall throws in this area (D2STiers.cliff_throws_off) */
void d2s_tiers_frame(int live);        /* once a drawn frame (fall edges, stairs) */
int d2s_fall_edge_sets(uint32_t p, int f, uint32_t va, unsigned n);   /* faller f against n fall edge polyline sets (DOA2U 0x105080): 1 held */

/* ── for the stages' own files ─────────────────────────────────────────── */
/* GuestStage.lists (d2s.c k_g): the Stage Select lists the stage is in */
#define D2S_LIST_SINGLES 1u
#define D2S_LIST_TAG     2u
#define D2S_LIST_BOTH    3u
#define D2S_LIST_NONE    0x80u   /* never listed: a tier pair's lower stage, a second look */
/* GuestStage.event kinds: DOA3's state edges standing in for DOA2U's calls
 * of FUN_0014A380 from ProcessWallSplatAndSlamEffects 0x107B60 */
#define D2S_EV_SLAM_GROUND  0x01   /* GroundSlamType (Player +0x62) became 1 or 4: + the type in bits 8-15 */
#define D2S_EV_SLAM_WALL    0x02   /* GroundSlamType became 2 (a slam into a wall) */
#define D2S_EV_SPLAT        0x03   /* WallSplatState (Player +0x40) became 1 */
#define D2S_EV_OVER_WALL    0x04   /* WallSplatState became 4 (over the wall) */
#define D2S_EV_WALL_THROW   0x05   /* the wall-throw splat trigger 0x9B2898 became non-zero */
/* DOA2U's 0x105030 for fighter f: the nearest wall (any distance) was a
 * fall-over type 0x14 / 0x15 / 0x26, so DOA2U's danger group keeps its slam
 * into a wall (D2S_EV_SLAM_WALL is any wall's) */
int d2s_slam_wall_kept2u(int f);
/* GuestStage.replay: the bytes a stage keeps per replay frame */
#define D2S_REPLAY_BYTES 48u   /* 2026-12-24: 32 before Safari's animals */

/* point sprites through DOA3's own calls (d2s.c, as its embers 0xF8970) */
typedef struct D2SPoints {
    float size, min, max, a, b, c;   /* the point states (DOA2U's 0x355430..) */
    uint32_t src, dst;               /* blend */
    int tex_colour;                  /* stage 3 colour from the texture (else the vertex) */
} D2SPoints;
void d2s_points_begin(const D2SPoints *p);
void d2s_points_draw(uint32_t tex, uint32_t data, uint32_t n);   /* n points of 16 bytes at data */
void d2s_points_end(void);
void d2s_points_size(float size);   /* the next draws' point size (as D2SPoints.size) */
float d2s_point_scale(void);     /* DOA2U's 0.62 / fov */
/* DOA2U's SetExtraEffectFunc (0x286B40): from the stage's draw, every frame;
 * slot 0-5 run in DOA3's flush where DOA2U's FlushRenderQueue runs them
 * (d2s.c "DOA2U's extra effects in DOA3's flush") */
void d2s_extra_effect(int slot, void (*fn)(void));
/* 0x17DF00: the object drawn there and then (DOA2U's DrawObjectEx 0x700),
 * as DOA3's stages draw in their flush hooks */
void d2s_draw_now(uint32_t id, float a);
void d2s_late(void);          /* after the render list 0xAD8A78: the drawn stage's late effects */
int d2s_current(void);        /* the imported stage in the slot being drawn, -1 none */
void d2s_tex_type_2u(uint32_t stage, uint32_t rec);   /* after 0x17E410 (ESI the stage, EDI its record): DOA2U's texture types past DOA3's 11 (d2s_fx_texanim.c) */
int d2s_current_doa2u_id(void);   /* its DOA2U STAGE_ID (the variant's), -1 none */
unsigned d2s_slot_epoch(unsigned slot);   /* rollback.491: loads into the slot so far (any stage's) */
int d2s_area(int s);          /* the stage's current area (DOA2U SubStageID) */
void d2s_set_area(int s, int a);   /* a transition: the area's ground now (DOA3's tier bytes set), no Init */
int d2s_test(void);           /* DOA3_YOZAKURA_STORY: the test autopilot runs */
extern unsigned short d2s_test_buttons;   /* testing: P1's pad in a fight (digital XBOX_GAMEPAD_*) */
extern unsigned char d2s_test_analog;     /* ... and its analog buttons, bit n (0 A, 1 B, 2 X, 3 Y) */
void d2s_test_exit(void);                 /* testing: ends the run */
unsigned d2s_dbg(void);       /* DOA3_YOZ_DEBUG bits */
#define D2S_DBG_HALFA 0x1000u   /* opaque objects drawn at alpha 0.5 */
#define D2S_DBG_LATE  0x40000000u   /* d2s_draw_ex as before 2026-12-23: every see-through part after the hair */
/* A stage's props (DOA2U's interface: 0x6E3480 by stage, Koku An's 0x750E34
 * {count, GetCollider, IsDisabled, OnImpact}). count < 0: none now. The
 * collider fills DOA3's at `out` (base x, ground y, z; +0x10 / +0x18 radii,
 * +0x14 height) and returns 1 (0: no such prop). */
typedef struct D2SProps {
    int  (*count)(void);
    int  (*collider)(unsigned i, uint32_t out);
    int  (*disabled)(unsigned i);                /* NULL: never */
    void (*impact)(unsigned i, unsigned fighter);   /* NULL: none (DOA2U's ReturnZero) */
    uint32_t hit_react;   /* bit i: prop i takes Lost World's prop reaction (d2s_prop_reaction) */
    /* 2026-12-24: the collider's Y turn, 16-bit (Safari's animals). DOA3's
     * props are ovals along the axes; the core turns the tests that use the
     * oval (0xDCED0, 0xDCCA0). NULL: none. */
    uint32_t (*yaw)(unsigned i);
} D2SProps;
/* StageWorkReset (DOA2U: a new stage or round; here SetupFloorAndWalls)
 * happened since the stage last asked: 1 once. */
int d2s_take_reset(int s);
void d2s_stage_work_reset(void);   /* rollback.495: after DOA3's StageWorkReset 0xE8290: an imported stage outside a fight restarts (DOA2U's scroll) */
int d2s_take_load(int s);   /* rollback.490: the stage was loaded again into the slot being drawn (once) */
/* rollback.491: a fight's first round began (no round won yet; once). DOA2U
 * loads a stage per fight; DOA3 fights on the reel's copy (Stage Select) or
 * the last fight's (a rematch): a stage's per-load state that a fight runs
 * on (clocks, debris) resets here too. Take it before d2s_take_reset. */
int d2s_take_fight_start(int s);
/* Trigger stage SE record `rec` (DOA2U's global index; TriggerStageSERecord
 * 0x26A730) with its emitter at pos (DOA2U's world). */
void d2s_se_trigger(uint32_t rec, const float *pos);
void d2s_se_resume(uint32_t rec);   /* d2s_se_trigger(rec, NULL) without the log: every-frame ambience */
extern unsigned d2s_live_frames;   /* frames run (d2s_frame) */
extern int d2s_drawn;              /* an imported stage was drawn this frame: its index + 1 */

static inline uint32_t d2s_f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static inline float d2s_u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

/* DOA2U's per-stage tables the core keeps (read from DOA2.xbe at boot). */
typedef struct D2SStageTables {
    uint32_t lights[80], fog[8], fighter_lights[80], fighter_lights_win[80];
} D2SStageTables;
const D2SStageTables *d2s_tables(int s);

/* DOA3's draw calls */
void d2s_push_matrix(void);
void d2s_pop_matrix(void);
void d2s_set_matrix(uint32_t m);
void d2s_draw_object(uint32_t obj, float a);   /* DrawStageObject 0x17DD20: into the frame's last list */
void d2s_draw_stage_object(uint32_t obj);       /* 0x17D900: drawn now (opaque materials) */
void d2s_set_rs(uint32_t state, uint32_t v);
void d2s_set_stencil_enable(uint32_t on);
void d2s_set_blend(uint32_t src, uint32_t dst);
/* DOA2U's 4 stage lights into DOA3's active light descs, applied: `full` 1
 * for DOA2U's own descs (ActiveLightDescs, 22 dwords each), 0 for its
 * per-stage light table's 20-dword entries. */
void d2s_apply_lights(const uint32_t *src, int full);
/* DOA2U's fog params {mode, alpha, r, g, b, start, end, density}, applied. */
void d2s_apply_fog(const uint32_t *f);
/* The reverb room of the current stage's area (its GuestStage area_rooms),
 * applied when another one plays. */
void d2s_area_room(int area);

/* DOA2U's work matrix, host side: row-major, row vectors (v * M); Translate
 * and the Rotate* calls act on the object's own axes (M = R * M), as
 * DOA2.xbe's RotateWorkMatrixX/Y/Z (0x2852C0/0x2853E0/0x285500) and
 * TranslateWorkMatrix do. Angles are 16-bit (0x10000 a turn). */
typedef struct { float m[16]; } D2SMat;
extern D2SMat d2s_w;          /* the work matrix */
extern D2SMat d2s_world;      /* DOA3's world matrix this frame */
void d2s_m_copy_from_guest(D2SMat *d, uint32_t a);
void d2s_w_translate(float x, float y, float z);
void d2s_sincos16(uint32_t a, float *s, float *c);
void d2s_w_rot_x(uint32_t a);
void d2s_w_rot_y(uint32_t a);
void d2s_w_rot_z(uint32_t a);
void d2s_w_scale(float s);
void d2s_w_scale3(float x, float y, float z);
void d2s_w_apply(void);       /* the work matrix into DOA3's TempMatrix */
void d2s_to_world(const D2SMat *m, const float *v, float *o);
/* the slot's objects (2U's XPRObjectPtrs) */
extern uint32_t d2s_objs, d2s_texs;
uint32_t d2s_tex_at(uint32_t i);   /* the stage's texture i (2U's 0xEAAD20 + slot * 0x640 + i * 4) */
uint32_t d2s_obj_at(uint32_t id);
uint32_t d2s_efc_obj(unsigned k);   /* DOA2U's effect object k (efc0.xpr, 0xEB31A0[k]); 0 if not loaded */
void d2s_draw_opaque(uint32_t id);              /* 2U's DrawOpaqueObject */
void d2s_draw_alpha(uint32_t id, float a);      /* 2U's DrawObjectEx 0x400 / DrawObjectIfVisible: after the fighters' hair */
void d2s_draw_ex(uint32_t id, uint32_t flags, float a);   /* 2U's DrawObjectEx by its flags: 0x700 there and then, 0x100 before the hair, 0x400 after it */
void d2s_draw_ex_obj(uint32_t obj, uint32_t flags, float a);   /* the same, by the object's address */
void d2s_draw_slot(int slot);                   /* d2s_draw_ex until the next call draws for DOA2U's extra effect slot n (0 / 1 before the hair, 2-5 after it); -1 the stage's draw */
void d2s_draw_fallback(void);   /* rollback.489: a stage with no ported code: its xpr's objects in place, opaque */

/* The camera, as DOA3's camera setter (0x29E30) left it for the frame. */
extern float d2s_eye[3], d2s_target[3], d2s_view[16], d2s_proj[16], d2s_near_r;
extern uint32_t d2s_yaw, d2s_pitch;   /* 16-bit angles, 2U's sense */
void d2s_fog_override(const uint32_t fog[8]);   /* rollback.487: the stage's fog for this frame (a flash in its draw), applied now and over SetStageFog's until the next frame */
extern uint32_t d2s_roll;             /* rollback.487: the camera roll, 16-bit, 2U's sense (the active camera's +0x34) */
void d2s_camera_update(void);
int d2s_screen_quad(uint32_t obj);   /* 2026-12-12: d2s_w = a camera-facing matrix that makes obj (a centred quad) cover the screen (DOA2U 0x14A8A0 flash quads, sized from DOA3's view / projection); 0 none */
int  d2s_sphere_visible(const float *w, float r);   /* TestSphereVisibility (2U 0x286880) */
/* DOA2U's occlusion fade test (0x14B4D0 / 0x14B5E0) for one occluder of a
 * stage's dat ({.., +8 vertices, +0xC triangles, +0x10 centre, +0x1C radius},
 * stage space by m): 1 when it hides neither fighter at fp (use[f] 0 skips
 * one; NULL both counted) from the eye and the near plane is not inside it. */
int  d2s_occluder_clear(uint32_t occ, const D2SMat *m, const float fp[2][3], const int *use);

/* The fighters. */
#define D2S_PLAYERS D2S_VA(0x59CF58u)   /* DOA3's Player records, 0x68 bytes, position at +4 */
int  d2s_fighter_shown(int f);
void d2s_bone_pos(int f, int b, float *o);
float d2s_ground_height(float x, float z);   /* Ground::SampleHeight: DOA3's 0xDBE20 */

/* d2s_deform.c: DOA2U's deformable ground (0x271E20-0x273CB0) */
int  d2s_deform_setup(uint32_t cfg_va);   /* a new load: link the config's objects' vertices */
int  d2s_deform_mine(uint32_t cfg_va);    /* rollback.491: set up (or tried) for this config, the stage drawn, its slot and load */
void d2s_deform_reset(void);              /* a round: the vertices as loaded */
void d2s_deform_update(void);             /* a live frame */
int  d2s_deform_stats(float *deepest);    /* testing: points moved (-1 none set up) */
int  d2s_deform_surface(float x, float z, float *y);   /* the snow's surface as loaded (world y) */

/* The guest scratch for matrices handed to the draw code. */
extern uint32_t d2s_scratch;
/* A texture header as D3DResource_Register (0x1E0900) leaves one (one level,
 * swizzled, log2 width / height); `data` its texels' guest address. */
void d2s_make_texture(uint32_t res, uint32_t data, unsigned fmt, unsigned lw, unsigned lh);

/* d2s_mirror.c: DOA2U's stage mirrors (a 2U stage's reflections use
 * DOA2U's method: the camera mirrored, not the world; guide 0.1 / 14). */
enum { D2S_MIRROR_FLOOR = 1, D2S_MIRROR_WATER = 2 };
typedef struct D2SMirror {
    uint32_t hdr;              /* guest: the target's texture header (+0x20 its depth surface's) */
    uint32_t g;                /* guest scratch */
    unsigned w, h;             /* the target's size */
    float y;                   /* the mirror plane (world y) */
    float view[16];            /* the mirrored eye's view (DOA2U's LookAt) */
    float saved_view[16];      /* the frame's */
    uint8_t saved_lights[4 * 0x58];
    uint32_t saved_poly[2];
    int kind, on;
    uint32_t bits;             /* rollback.490: the texels and depth, in the slot's xpr tail (d2s_slot_scratch); 0 unbound */
    unsigned lw, lh;
    uint32_t off, need;        /* its d2s_slot_scratch place */
    int bound;                 /* this frame's target is bound (d2s_mirror_begin / the shimmer's capture) */
} D2SMirror;
/* rollback.490: GPU scratch in the slot being drawn: its xpr buffer (7 MB,
 * DOA3's 0xE00000 stage block) past the stage's xpr file, as DOA2U carves
 * its stage targets out of the xpr buffer. Nothing of ours stays in the low
 * heap: below 64 MB it is DOA3's (the guest D3D masks addresses to 26 bits,
 * so DOA3's own blocks must stay under it), and it was running out in a Tag
 * match. `off` keeps a stage's users apart. 0: no room (the effect is off). */
#define D2S_SCRATCH_MIRROR  0u
#define D2S_SCRATCH_SHIMMER 0x100000u
uint32_t d2s_slot_scratch(uint32_t off, uint32_t size);
uint32_t d2s_slot_room(void);   /* the bytes free past the drawn slot's xpr file */
int  d2s_mirror_create(D2SMirror *m, unsigned lw, unsigned lh);   /* a (1 << lw) x (1 << lh) A8R8G8B8 target: 1 made */
uint32_t d2s_vsh_create(uint32_t decl_va, uint32_t decl_size, uint32_t prog_va);   /* a DOA2U vertex shader from DOA2.xbe: its handle, 0 none */
uint32_t d2s_vsh_create_t1(uint32_t decl_va, uint32_t decl_size, uint32_t prog_va, uint32_t stride);   /* the same, the vertex uv also to oT1 (stage 1); stride 0x20 (normals) or 0x18 (colour stream) */
uint32_t d2s_obj_stride(uint32_t obj);   /* the vertex stream d2s_mirror_object draws: 0x20 stream 0, 0x18 stream 2 (colours), 0 none */
void d2s_mirror_begin(D2SMirror *m, float y, uint32_t clear, int kind);   /* 0x279D60 + 0x27A430: into the target, the mirrored view on */
void d2s_mirror_fighters(D2SMirror *m, uint32_t list);  /* DOA2U's 0x5B9C0(i, 0x900): both fighters, through `list` */
void d2s_mirror_end(D2SMirror *m);                      /* 0x27A690: the frame's target, view and lights back */
void d2s_mirror_floor_begin(const D2SMirror *m, uint32_t vsh, const D2SMat *world, float alpha);   /* 0x27A760 */
void d2s_mirror_object(uint32_t obj, const D2SMat *world);   /* DrawEffectObject: the object under the current states */
void d2s_mirror_floor_mask(uint32_t tex);   /* 0x27BE10 stage 1: tex on the object uv, ALPHAKILL */
void d2s_mirror_floor_end(void);                              /* 0x27AA70 */
void d2s_mirror_water(const D2SMirror *m, uint32_t vsh, uint32_t obj, const D2SMat *world);   /* 0x278720's surface */
/* 2026-12-20: DOA2U's reflective water (d2s_mirror.c; DOA2.xbe 0x26BD20-
 * 0x26D7C0): Aerial Gardens, Great Wall, Safari. */
typedef struct D2SRWaterParams {   /* 0x26D610's block (StageFx_InitParamBlockDefaults 0x14F0E0) */
    uint16_t tex[18];              /* 0x26BD20's: the environment, then the 17 bump frames (stage texture ids) */
    float y;                       /* the mirror plane (world y; 0x26D610's first argument) */
    float scale[3];                /* [0] stage 1's bump scale, [1] unused, [2] stage 3's */
    unsigned every, hold;          /* [3] DOA2U's refresh (frames), [4] ticks a bump frame */
    float c16[4];                  /* [5]-[8] c16 */
    float light[4];                /* [9]-[11] the light direction, [12] the specular power */
    unsigned lw, lh;               /* [14] / [15] the target's size, log2 */
} D2SRWaterParams;
typedef struct D2SRWater {
    D2SMirror m;
    D2SRWaterParams p;
    uint32_t g, vsh, env;
    float bm1[4], bm3[4];          /* 0xE5B2F8 / 0xE5B378: m11, m12, m21, m22 */
    unsigned tick, frame;
    int ok, tex_ok;
    unsigned tex_slot, tex_epoch;
} D2SRWater;
void d2s_rwater_defaults(D2SRWaterParams *p);
int  d2s_rwater_create(D2SRWater *w, const D2SRWaterParams *p);   /* 0x26BD20 + 0x26D610: 1 made */
void d2s_rwater_params(D2SRWater *w, const D2SRWaterParams *p);  /* 0x26C070 */
void d2s_rwater_reload(D2SRWater *w);                             /* the slot's textures again (a new load) */
void d2s_rwater_step(D2SRWater *w, int live);                     /* 0x26C140 */
void d2s_rwater_reflect(D2SRWater *w, void (*scene)(void), int fighters);   /* 0x26D3E0, from extra effect 0 */
void d2s_rwater_put(uint32_t obj);                                /* in `scene`: the object at d2s_w */
void d2s_rwater_draw(D2SRWater *w, uint32_t obj, const D2SMat *world);      /* 0x26C980 + the surface + 0x26CFE0 */
/* the same on another mirror's target (Safari: the river's), c17 the stage's
 * {point, w} (NULL: the eye, 0.5) */
void d2s_rwater_draw_on(D2SRWater *w, const D2SMirror *target, uint32_t obj, const D2SMat *world, const float *c17);

/* ── rollback.487: shared helpers asked for by the effect engines (d2s_fx) ── */
/* Host functions at guest addresses, for DOA3's indirect calls (the water
 * module's callbacks 0x9BF5AC / 0x9BF5F0 / 0x9BB900: cdecl (x, z) on the
 * stack). Each returns the guest VA to store in the slot (resolved by
 * recomp_lookup_manual), 0 when the 32 slots are used. Register once (boot):
 * the same function gets the same VA again. */
uint32_t d2s_guest_fn_f(float (*fn)(float x, float z));   /* the result on ST0 (water height) */
uint32_t d2s_guest_fn_i(int (*fn)(float x, float z));     /* the result in EAX (low-cell / floor tests) */
uint32_t d2s_guest_fn_raw(void (*fn)(void));              /* a raw guest-convention function: it must do esp += 4 (cdecl) */
void *d2s_guest_fn_lookup(uint32_t va);                   /* recomp_lookup_manual: the trampoline at va, NULL none */
/* DOA3's water draws 0xE5740 (crowns) / 0xE66D0 (droplets) for the current
 * imported stage (gen hand edits): `proxy` the DOA3 stage id whose case it
 * takes (0: the default case, DOA3's for new ids), `crown_k` a factor on
 * the crowns' alpha in the default case (Burai Zenin: 0.25; 1 none). Kept
 * per stage until set again. */
void d2s_water_style(int s, uint32_t proxy, float crown_k);
uint32_t d2s_water_stage(uint32_t doa3_id);   /* the gen hand edits: the id the draws switch on */
float d2s_water_crown_k(void);
/* Stage SE records (DOA2U's global record index), besides d2s_se_trigger: */
void d2s_se_emitter_pos(uint32_t em, const float *pos);   /* FUN_0026A800: emitter em (DOA2U's global index) to pos, no trigger (rollback.492) */
void d2s_se_move(uint32_t rec, const float *pos);   /* MoveStageSE 0x2668E0: the record's emitter to pos, no trigger */
void d2s_se_fade_stop(uint32_t rec, int frames);    /* 0x2650D0 -> 0xFCEE0: the record's emitter's SE faded out over frames (< 1: at once) and stopped */
void d2s_se_stop_all(void);                         /* rollback.487: every stage SE stopped, the records halted until the next round's reset (DOA2U's training modes) */
int  d2s_se_restart(uint32_t rec);                  /* 0x26A6E0: the record's script from its start (wait -1, var / skip / cond 0, running); 1 done */
/* The camera: DOA3's active camera slot (0x4E023E, 0-4; DOA2U's current
 * camera index) and IsCameraCut (DOA2U 0x355A0: the eye or the target moved
 * over 0.5 since the last frame), once a frame for every caller. */
int  d2s_camera_index(void);
int  d2s_camera_cut(void);
/* DOA2U's GetStageTimeStep (0x14B2A0): 1 a frame in a fight; in DOA3's KO
 * replay the step of its play position 0x5A2630 this frame (its slow motion,
 * 0 while held), clamped to [-3, 3] as DOA2U's. */
float d2s_time_step(void);
/* d2s_occluder_clear without the near-plane test 0x14B5E0: 0x14B4D0 alone
 * (1 when the occluder hides neither fighter) */
int  d2s_occluder_clear_fighters(uint32_t occ, const D2SMat *m, const float fp[2][3], const int *use);

/* ── rollback.487: tiers and areas (d2s_tiers.c; STAGE_IMPORT_GUIDE.md 23) ──
 * A stage with areas (DOA2U's SubStageIDs) or a tier pair describes them at
 * its boot with d2s_tiers_set. DOA3's tier byte 0xC59863 stays 0 / 1 (its
 * rows are indexed by it); the real area is the core's (d2s_area). DOA3's
 * own transition runs (DetectStageFall 0xA77B0 -> ProcessStageTransition
 * 0xA72A0 -> ApplyStageTierSwitch 0xA8510): the core feeds it the stage's
 * data at 0xDBCC0 (the next area), 0xA8370 / 0xA8420 (DOA2U's
 * TransitionDefinitions row, appended to DOA3's), 0xA68C0 (fall damage),
 * 0xA1F00 (landing), 0x21DD0 (fall camera), 0xA6F80 (jump anchor). */
#define D2S_TID_MAX 16
typedef struct D2STiers {
    /* the DOA3 tier byte of each area (0 upper, 1 lower); NULL: 0 for area 0, 1 for the others */
    const uint8_t *tier_of_area;
    /* GetNextTransitionID (DOA2U 0x1441B0) and the area it leads to: fighter f
     * (the faller; 2 none) at (x, z) in area `area`; *tid DOA2U's TransitionID
     * (1..D2S_TID_MAX-1). Return the new area (of the lower stage when the
     * row swaps banks), -1 for DOA3's own rule. NULL: area 0 <-> 1, TID 1. */
    int (*next_area)(int f, float x, float z, int area, int *tid);
    /* DOA2U's stage fall damage (FUN_00101EC0) by TransitionID, 0 = DOA3's
     * (0xA68C0's default 20 = DOA2U's default 0x14). Gameplay defers to DOA3
     * (guide 0.1): fill only the TIDs where DOA2U's stage has its own value. */
    uint8_t fall_damage[D2S_TID_MAX];
    /* IsStairTransition (DOA2U 0x101D60): bit t for a stair TID. In its
     * area a landed faller tumbles down to floor type 7, the next switch
     * waits for no drop and the other fighter jumps when the tumbler is
     * near the foot (d2s_tumble.c) */
    uint16_t stair_tids;
    /* DOA2U 0x108200's immediate switch (cases 0 / 1 on 0xC: no drop wait):
     * bit t for TID t */
    uint16_t immediate_tids;
    /* the landing (DOA2U FUN_0014AF60, from its stage-fall setup 0xF55A0)
     * for fighter f: DOA2U's mode, 0 DOA3's prediction; bit 0 the fighter
     * starts its fall at wp, bit 1 it falls to tgt (y its ground). The core
     * (d2s_landing) then does what 0xF55A0 does: the fall's air velocity
     * and facing toward the target over DOA3's time to land (0xA3120) */
    int (*landing)(int f, float *wp, float *tgt);
    /* not used since 2026-12-23: every stage's falls have DOA2U's camera
     * (d2s_fall_camera) */
    uint8_t fall_shots;
    /* jump anchors (DOA2U GetStageTransitionAnchor 0x14B010, the stage's
     * callback: Koku An's 0x1E92C0): per TID a DOA2.xbe VA of `n` {x, y, z,
     * w} points; the other fighter's jump down starts at the one nearest
     * the fall's start (0x9B26C4, 0xA6F80; as nk_jump_anchor) */
    struct { uint32_t va; uint8_t n; } jump_anchors[D2S_TID_MAX];
    /* fall edges (DOA2U 0x105380's FALLING cases): per area a DOA2.xbe VA of
     * `n` segments {x0, z0, x1, z1} (Koku An's 0x440E28 shape, kind 0) or of
     * `n` polyline sets {float (x, z) *, u8 count} (QueryBoundaryPolylines
     * 0x105080, kind 1); a FALLING fighter is held inside them */
    struct { uint32_t va; uint8_t n, kind; } edges[D2S_AREAS];
    /* stair edges: per area a VA of polyline sets as above whose crossing
     * is the stair transition `tid` to area `to` (d2s_stairs) */
    struct { uint32_t va; uint8_t n, tid, to; } stairs[D2S_AREAS];
    /* 0x21 cliff edges: the converter makes them DOA3's pass-through 0xE,
     * where DOA3's own stage-fall throws (0xA96A0 kind 0: a 0xE wall within
     * the throw's reach, any stage but 0x28 / 0x32) take the fighter over
     * (guide 0.1). Bit a: none in area a (DOA2U 0x104310's per-stage off,
     * as Koku An's walkway) */
    uint16_t cliff_throws_off;
    /* a scripted placement instead of DOA3's re-base (Suspension Bridge
     * T5-T8, DOA2U FUN_00107030): 1 when the stage placed the fighters */
    int (*place)(int tid);
    /* the jumper's start (DOA2U GetStageTransitionAnchor 0x14B010 when the
     * stage's case reads the jumper): 1 with xyzw set, 0 none. Over the
     * jump_anchors tables above */
    int (*jump_anchor)(int jumper, float *xyzw);
    /* a passage (DOA2U DetectStageFall 0x107FD0's end, 0x1081E9: Dragon Hill's
     * shaft): with `on`, a faller in `area` that is down to `y` goes on with
     * the next transition at once, without landing (d2s_pass_through) */
    struct { uint8_t on, area; float y; } pass;
} D2STiers;
void d2s_tiers_set(int s, const D2STiers *t);   /* at boot; the core keeps the pointer */
int  d2s_tid(int s);                 /* DOA2U's TransitionID of the stage's last transition, 0 none */
int  d2s_prev_tid(int s);            /* DOA2U's PreviousTransitionID (0x87D571): TransitionID before the last transition */
int  d2s_prev_area(int s);           /* the area before the last transition */
/* The area's ground, live: the stage may rewrite it (Suspension Bridge).
 * The grid is DOA3's (u16 cells: height = (cell & 0xFFF) * scale + ref_y +
 * 1, the floor value in bits 12-15), x-major (ix * count_z + iz). */
uint32_t d2s_ground_grid(void);      /* guest address of the current ground's grid, 0 none */
float d2s_ground_scale(void);        /* the current ground's height step (1/1024 for DOA3's) */
void d2s_ground_ref_y(float ref_y);  /* rewrite the current ground's ref y (G_REF_Y) */
/* A wall of the current area retyped at run time (Great Wall's breaks):
 * DOA3's type of converted wall `index` (its definitions in the slot's dat).
 * Returns the old type, -1 none. */
int  d2s_wall_set_type(int index, uint32_t doa3_type);
int  d2s_wall_count(void);
/* Stage Select variants (DOA2U's groups 0x693370: Miyama's seasons, Aerial
 * Gardens' night, Opera's {0x0A, 0x0B}): the imported stage s's variant now
 * (0 the stage itself) and the DOA3 id it loads; a stage gives its variants'
 * DOA3 ids at boot (up to 4). */
void d2s_variants_set(int s, const uint8_t *doa3_ids, int n);
int  d2s_variant(int s);
/* DOA2U's Time Attack swap (0x693370 groups): a random member of the
 * stage's group when the mode picks it; -1 none */
int  d2s_variant_pick_random(int s);
/* rollback.487: variants that are looks of one DOA3 id (Miyama's seasons:
 * the provider serves the variant's files under the stage's T: names).
 * usable(v) 0 skips a variant (a season the stage has no code for, files
 * missing); apply(v) runs before the stage loads with it (mi_set_season). */
#define D2S_VARIANTS 4
void d2s_variants_looks(int s, int n, int (*usable)(int v), void (*apply)(int v));
int  d2s_variant_count(int s);
int  d2s_variant_select(int s, int v);    /* 1 when v is now the stage's variant */
int  d2s_variant_step(int s, int dir);    /* the next usable one that way (Stage Select's arrows); 1 moved */
int  d2s_variant_can_step(int s, int dir);
int  d2s_select_stage_at(int pos);        /* Stage Select list position -> imported stage, -1 an imported row of none, -2 DOA3's row */
int  d2s_select_variant_arrows(int s, unsigned pad_bits);   /* 0xD83B0 on an imported row: 1 moved */
void d2s_select_row_seen(int pos);
int  d2s_select_variant_take_pending(uint32_t doa3_id);   /* rollback.491: 0xD3590 override: 1 once after a look moved */
int  d2s_select_arrow(int pos, int dir);   /* rollback.491: 0xD2760's arrows on an imported row (-1 a DOA3 row) */
void d2s_before_load(uint32_t id);        /* LoadStageFiles 0x86120: the look of a stage with looks (player's or random) */
/* DOA2U's head-hit hook 0x14A490 (GuestStage.head_hit): placed at the end
 * of DOA3's 0xB7180 (UpdateHitStates' twin) with Beach's cases; a 1 gives
 * DOA3's reaction 0xBADB0 (move 0x423B, DOA2U's common move 0x20C). */
/* Throw-into props and circles (Demon's Church): circular boundaries
 * {x, z, r} that d2s_move_bounds' sets get as 16-gons (DOA3's 0xAA6A0 walks
 * polylines). Per area, at boot; type as DOA2U's 0x11 (DOA3's 9). */
void d2s_move_bounds_circles(int s, int area, const float (*xzr)[3], int n);

#endif
