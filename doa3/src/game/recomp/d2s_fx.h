/* DOA2 Ultimate's shared stage-effect engines, ported once for every
 * imported stage (d2s_fx_*.c). Each engine is DOA2U's own code, read from
 * the player's DOA2.xbe and translated (guide 0 / 0.1): its constants and
 * tables come from DOA2.xbe at run time, never from this source. The
 * stages' own files (yozakura.c, kokuan.c, ...) call these the way DOA2U's
 * stage code calls the originals; each entry point names the DOA2.xbe
 * function it ports and the stages that use it.
 *
 * Conventions (as d2s.h):
 *  - "guest" addresses are DOA3 guest memory (MEM32 ...); "xbe" addresses
 *    are DOA2.xbe virtual addresses (doa2u_xbe_at);
 *  - DOA2U's work matrix is d2s_w; draws go through d2s_draw_opaque /
 *    d2s_draw_alpha (object ids of the drawn slot);
 *  - DOA2U's stage dat is DOA3's converted LNK dat: DOA2U section k is LNK
 *    section k (d2s_fx_dat_section), its contents as they are.
 *
 * Modules:
 *   curves     d2s_fx_curves.c    0x14AAC0 / 0x14AB10 / 0x14AB80 / 0x14ACF0 / 0x14BC40 (+ 0x14B2A0)
 *   texanim    d2s_fx_texanim.c   0x286330 / 0x286380 / 0x2863B0 / 0x286590 / 0x286620, 0x2864D0
 *   wind       d2s_fx_wind.c      0x26B300 / 0x26B130 / 0x26B810 / 0x26BB80 (blocks 0x7ADB80[id])
 *   stagefx    d2s_fx_stagefx.c   0x2647B0 .. 0x2677D0 (fades, sorted lists, instancing, tracks, SE)
 *   lensflare  d2s_fx_lensflare.c 0x276910 / 0x2775B0 / 0x276D40 / 0x276EE0
 *   glow       d3d8_post_glow.c   0x2761C0 / 0x276830's divisor (d2s_fx_glow)
 *   water      d2s_fx_water.c     0x27C9C0-0x2801E0 on DOA3's own copy (0xE4BB0-0xE8290)
 *   shimmer    d2s_fx_shimmer.c   0x27AD70-0x27C9C0 (+ host passes, d3d8_post_glow.c)
 *   morph      d2s_fx_morph.c     0x5DAA0 / 0x5DB80 (+ kernels 0x654730)
 *   emitter    d2s_fx_emitter.c   0x26D7D0-0x26F1D0 (ground dust)
 *   motion     d2s_fx_motion.c    0xE1820-0xE3370 (baked-motion actors)
 *   spray      d2s_fx_spray.c     0x26F290-0x271E00 (snow spray by mode; Koku An: kokuan.c)
 * Research notes: docs/STAGE_IMPORT_GUIDE.md, "Shared effect engines". */
#ifndef DOA3_D2S_FX_H
#define DOA3_D2S_FX_H

#include <stdint.h>
#include "d2s.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── common ─────────────────────────────────────────────────────────── */
uint32_t d2s_fx_dat(void);                  /* the drawn slot's converted dat (guest), 0 none */
uint32_t d2s_fx_dat_section(unsigned k);    /* its LNK section k (DOA2U's section k), 0 none */
/* Core::Math::Random (DOA2U 0x283A50's LCG): 0..0x7FFF. The engines share
 * one generator, as DOA2U's do. */
unsigned d2s_fx_rand(void);
void d2s_fx_srand(uint32_t seed);
/* FUN_0014B2A0: the stage clock's step (DOA2U's GlobalTimeScale; its replay
 * speed while a replay is watched). DOA3 runs imported stages a frame at a
 * time: 1. */
float d2s_fx_time_step(void);
/* DOA2U's FastSin / FastCos on 16-bit angles (0x2835B0 / 0x2835C0). */
float d2s_fx_sin16(int32_t a);
float d2s_fx_cos16(int32_t a);

/* ── camera shake (d2s_fx_shake.c, rollback.488): DOA2U's SetShake 0x35090,
 * StartCameraShakeEvent 0x35120, UpdateCameraShake 0x38E80 and
 * ApplyCameraShakeChannels 0x39170, on the drawn battle camera. A stage
 * calls _set / _start where DOA2U's stage code calls the originals (with
 * GetCurrentCameraIndex as the camera); the core steps it once a live frame
 * and resets it with the stage; the ApplyCameraForFrame override applies it. */
void d2s_fx_shake_reset(void);
void d2s_fx_shake_set(int type);            /* SetShake: offset effect 1-28 */
int  d2s_fx_shake_start(uint32_t params);   /* StartCameraShakeEvent: DOA2.xbe va of the 7-dword block, 0 = all channels off */
void d2s_fx_shake_step(void);
int  d2s_fx_shake_pose(float eye[3], float target[3], float *roll, float *fov);
int  d2s_fx_shake_active(void);

/* ── rumble (d2s_fx_rumble.c, rollback.490): DOA2U's StartRumble 0x292AC0 /
 * UpdateRumble 0x292FE0 with its patterns read from DOA2.xbe, through DOA3's
 * RequestFighterRumble 0xBB440. A stage calls _start where DOA2U's stage
 * code calls StartRumble; the core steps it once a live frame and resets it
 * with the stage. fighter 0-3, pos NULL or a source in stage space, prio
 * < 9, ch 0-2; 1 when started. */
void d2s_fx_rumble_reset(void);
int  d2s_fx_rumble_start(int fighter, uint16_t id, const float *pos, int prio, int off, int ch);
void d2s_fx_rumble_step(void);

/* ── curves: DOA2U's keyframe curves (Danger Zone, Cyclotron, Biolab, ...) ─
 * A curve is a list of {value, time} keys (floats, times in frames) in a
 * dat section. The state is DOA2U's 0x20-byte record, laid out as it is. */
typedef struct D2SFxCurveSrc {   /* 0x14AAC0's output: {key count, keys (guest)} */
    int32_t n;
    uint32_t keys;
} D2SFxCurveSrc;
typedef struct D2SFxCurve {
    float value;        /* +0x00 the value now */
    float delta;        /* +0x04 the segment's value change */
    uint32_t keys;      /* +0x08 the keys (guest) */
    float time;         /* +0x0C the time; < 0 finished (<= -2595 stopped) */
    float seg_t;        /* +0x10 the time into the segment */
    int16_t seg_len;    /* +0x14 the segment's frames */
    int16_t seg;        /* +0x16 the segment */
    int16_t nkeys;      /* +0x18 */
    int16_t length;     /* +0x1A the last key's time */
    int16_t loop;       /* +0x1C set by the stage: wraps at the end */
    int16_t active;     /* +0x1E running */
} D2SFxCurve;
/* FUN_0014AAC0(out, n, section): the n curves of dat section `section`
 * (a table of n offsets, each to {count, keys}). Returns n, 0 when the
 * section is missing. */
int  d2s_fx_curves_load(D2SFxCurveSrc *out, int n, unsigned section);
void d2s_fx_curve_init(D2SFxCurve *c, const D2SFxCurveSrc *src);            /* FUN_0014AB10: at the first key, stopped */
void d2s_fx_curve_start(D2SFxCurve *c, const D2SFxCurveSrc *src, float t);  /* FUN_0014AB80: running from time t (< 0: stopped at 0) */
float d2s_fx_curve_left(const D2SFxCurve *c);   /* FUN_0014ACF0: the time if running and before the end, else -1 */
int  d2s_fx_curve_step(D2SFxCurve *c, float dt); /* FUN_0014BC40 (dt = d2s_fx_time_step()): 1 while it runs */

/* ── texanim: DOA2U's object helpers on DOA3's converted objects ────────
 * (Aquarium, Biolab, Island, Ray House, Yozakura's river (0x286620).) A
 * converted object (doa2u_stage_convert_xpr) keeps DOA2U's texture stage
 * records (16 bytes, the registered texture in the first word) after each
 * DOA3 material's header (obj + 0x60; +4 size in dwords, +0x68 stage
 * count, +0x6C the stages). DOA2U stream k is DOA3 stream {0, 2, -, -}[k]. */
/* FUN_00286330(obj, mask, tex): every material's stages whose bit is in
 * mask take texture tex (a texture header, guest; d2s_tex_at). */
void d2s_fx_set_texture(uint32_t obj, uint32_t mask, uint32_t tex);
/* FUN_00286590(obj, mask, v): those stages' texture coordinate source
 * (the record's byte +0xF, DOA2U's table 0x7B018C; 4 leaves it). */
void d2s_fx_set_texcoord(uint32_t obj, uint32_t mask, uint8_t v);
/* FUN_00286540(obj, mask, type): those stages' texture type (the record's
 * word 2). DOA3's 0x17E410 knows 0-11; d2s_tex_type_2u (d2s.h) gives the
 * rest DOA2U's ops on an imported stage. */
void d2s_fx_set_tex_type(uint32_t obj, uint32_t mask, uint32_t type);
/* FUN_00286380 / FUN_002863B0 (obj, DOA2U stream k): its vertex count and
 * vertex buffer header (*vb), or its index count and index buffer (*ib). */
uint32_t d2s_fx_stream_vb(uint32_t obj, unsigned k, uint32_t *vb);
uint32_t d2s_fx_stream_ib(uint32_t obj, unsigned k, uint32_t *ib);
/* FUN_00286620(du, dv, obj): every vertex's first texture coordinates
 * moved, by stream layout (DOA2.xbe 0x7AFF68: {offset, offset, rest} in
 * floats a stream). The host sees the change (vertex data is checked before
 * a cached mesh is reused). */
void d2s_fx_uv_scroll(uint32_t obj, float du, float dv);
/* SetXPRObjectRenderFlags 0x2864D0(obj, mode, alpha), on DOA3's material
 * word +8 (low half: blended, high half 2: no depth writes): mode 1 depth
 * writes off, 2 back on, 0 left; the low half 3 for alpha 1, else 1.
 * DOA3's lists read the material when they run, not when an object is
 * queued, so a change holds for every queued draw of the object. */
void d2s_fx_render_flags(uint32_t obj, int mode, int alpha);

/* ── wind: DOA2U's stage wind (Yozakura, Koku An, Island, Miyama, White
 * Storm, Safari, ...; fighters' hair and chains too in DOA2U) ───────────
 * Per stage a block at DOA2.xbe 0x7ADB80[DOA2U stage id] (0x34 bytes): a
 * bias, two strength waves (type, amplitude, period, random parts), the
 * direction's elevation and azimuth swinging in triangles, and gust timers.
 * Each frame's vector goes into a 64-entry ring; readers take it some
 * frames late (d2s_fx_wind_at). An explosion (d2s_fx_wind_blast) adds a
 * radial push for 30 frames. */
void d2s_fx_wind_reset(unsigned doa2u_stage);   /* FUN_0026B300: the stage's block (FUN_0026B130) */
int  d2s_fx_wind_mine(unsigned doa2u_stage);    /* wind configured for this stage and current imported stage */
void d2s_fx_wind_set_block(uint32_t xbe_block); /* FUN_0026B130 on another block (0: no wind) */
void d2s_fx_wind_step(int paused, int win_pose);/* FUN_0026B810, once a live frame */
/* FUN_0026BB80(out, delay, pos): the wind `delay` frames ago (0..63) plus
 * the blast's push at pos (NULL: none). */
void d2s_fx_wind_at(float *out, int delay, const float *pos);
void d2s_fx_wind_blast(const float *pos);       /* DOA2U 0x87D234 = 1 with the source at 0x879CE0 */
float d2s_fx_wind_wave(int type, float amp, int t, int period);   /* FUN_0026B360 */

/* ── stagefx: DOA2U's StageFx engine (Downtown, Island, Biolab, Dragon
 * Hill, Crimson, ...) ─────────────────────────────────────────────────────
 * A table of fade entries (0x38 bytes in DOA2.xbe, copied here; offsets as
 * DOA2U's), each with a PVX occluder of a dat section or a cylinder, an
 * alpha that falls while it hides a fighter and rises when clear, a sort
 * key (by segments of the stage's floor plan, or a point) and a draw list
 * (DOA2.xbe: u16 ops: 0 object, 1 additive, 2 no-z fade, 3/4/5 DrawObjectEx
 * 0x700 variants, 6 fn(arg), 7 fn(entry, arg), 8 fn(entries[i], arg),
 * 9 end). Callbacks are DOA2U addresses the stage resolves (call). */
typedef struct D2SFxEntry {
    uint16_t occ;          /* +0x00 occluder index; bit 15: a cylinder (cyl) */
    uint16_t pad02;
    uint32_t sort;         /* +0x04 0 by segment, 1 by point, 2 last */
    float min_alpha;       /* +0x08 */
    uint8_t draw_hidden;   /* +0x0C drawn while hidden */
    uint8_t fading;        /* +0x0D may fade (else opaque while shown) */
    uint8_t pad0e[2];
    uint32_t list;         /* +0x10 the draw list (DOA2.xbe) */
    uint8_t seg_a, seg_b;  /* +0x14 segment points */
    uint8_t pad16[2];
    float px, pz;          /* +0x18 the sort point */
    float radius;          /* +0x20 */
    uint32_t cyl_va;       /* +0x24 DOA2U's cylinder (bound with d2s_fx_sfx_bind_cylinder) */
    uint8_t enabled;       /* +0x28 */
    uint8_t order;         /* +0x29 its place in the draw order (count - 1 - i) */
    uint8_t hidden;        /* +0x2A this frame's occluder test */
    uint8_t pad2b;
    float key;             /* +0x2C sort key */
    float alpha;           /* +0x30 */
    uint8_t ignore[2];     /* +0x34 the fighter is left out of the test */
    uint8_t pad36[2];
} D2SFxEntry;
/* ProcessCylinderOccluderFades' 32-byte cylinder {x, y min, z, -, y max,
 * radius, alpha, hidden}. */
typedef struct D2SFxCyl { float x, y0, z, pad, y1, r, a; uint32_t hidden; } D2SFxCyl;
/* the stage's callbacks: op 6 (entry NULL), 7 (the drawing entry), 8 (entry i) */
typedef void (*D2SFxCall)(uint32_t fn_va, D2SFxEntry *entry, uint32_t arg);
typedef struct D2SFx {
    unsigned section;      /* the occluders' dat section (PVX) */
    D2SFxEntry e[64];
    int n;
    float seg_pts[64][2];  /* segment points {x, z} */
    int nseg;
    uint32_t arg6;         /* init's 6th argument (0x2647B0, +0x1C) */
    D2SFxCyl *cyl[64];     /* entry i's cylinder (bit 15 entries) */
    uint16_t order[64];    /* 0xE57090: entry indices, nearest first */
    int draw_reversed;     /* 0xE57150 (init: 1): pass 1 draws far to near */
    int cam_index;         /* 0xE57154 */
    int opaque_mode;       /* 0xE56ED0 (Biolab writes it): 1 opaque entries draw with DrawOpaqueObject */
    D2SFxCall call;
    float eye_x, eye_z;
    int ok;
} D2SFx;
/* FUN_002647B0(section, entries, n, points, npoints, arg6): entries and
 * points read from DOA2.xbe (8-byte {x, z} points). 0 when unreadable. */
int  d2s_fx_sfx_init(D2SFx *s, unsigned section, uint32_t xbe_entries, int n, uint32_t xbe_points, int npoints, uint32_t arg6);
void d2s_fx_sfx_bind_cylinder(D2SFx *s, int i, D2SFxCyl *c);
/* FUN_002677D0(sort): the occluder tests (0x2648F0: the displayed
 * fighters' bone 0 against each PVX (0x14B4D0) or cylinder (0x14B690)),
 * alphas +-0.1 (cut: snap), the sort keys and the draw order (sort NULL:
 * FUN_00266F10). `cut` = IsCameraCut or another camera; `stage` the dat's
 * occluder space (DOA2U's stage matrix). */
void d2s_fx_sfx_update(D2SFx *s, int cut, int cam_index, const D2SMat *stage, void (*sort)(D2SFx *));
/* FUN_00266E50(pass): pass 0 the entries with alpha < 1, pass 1 the others
 * (far to near while draw_reversed), each through its list (0x2652F0). */
void d2s_fx_sfx_draw(D2SFx *s, int pass);
/* the sort that sees the buckets (DOA2U's custom sorts, e.g. Biolab's):
 * 0x265720's three buckets, each far to near (n, idx); the sort writes
 * the draw order (out, nout, indices into s->e) */
typedef struct D2SFxBuckets {
    int n[3];
    uint16_t idx[3][64];
    int nout;
    uint16_t out[64];
} D2SFxBuckets;
typedef void (*D2SFxSortB)(D2SFx *s, D2SFxBuckets *b);
void d2s_fx_sfx_update_b(D2SFx *s, int cut, int cam_index, const D2SMat *stage, D2SFxSortB sort);
/* an effects render list: DOA3's faded draws (d2s_draw_alpha) between
 * begin and end go to this list rather than the frame's last list
 * (0xAD8A78, about 520 objects); run draws it (DOA3's 0x180730) and empties
 * it. Room: 0x400 bytes an object. */
typedef struct D2SFxList { uint32_t base, size, end, saved; unsigned frame; int open; } D2SFxList;
int  d2s_fx_list_create(D2SFxList *l, unsigned objects);
void d2s_fx_list_reset(D2SFxList *l);
void d2s_fx_list_begin(D2SFxList *l);
void d2s_fx_list_end(D2SFxList *l);
int  d2s_fx_list_room(const D2SFxList *l);   /* room for one more object */
void d2s_fx_list_run(D2SFxList *l);
/* FUN_002652F0 / FUN_00265490: one list, faded by an entry / unfaded. */
void d2s_fx_sfx_list(D2SFx *s, uint32_t xbe_list, D2SFxEntry *e);
void d2s_fx_sfx_list_plain(D2SFx *s, uint32_t xbe_list);
/* StageFx_DrawPropObject 0x1FCF00 (object id, the entry's state, alpha). */
void d2s_fx_draw_prop(D2SFx *s, uint32_t id, const D2SFxEntry *e, float a);
/* ProcessCylinderOccluderFades 0x14B690 (cylinders, n, fighters too). */
void d2s_fx_cyl_fades(D2SFxCyl *c, int n, int fighters, int cut);
/* BuildStageObjectMatrices 0x2657C0: a dat locator list ({groups, built,
 * -, groups'}, groups {records, count, raw}, records of 16 floats: pos,
 * rot (degrees), scale) made matrices in place, once; slot k of 4. */
void d2s_fx_locators_build(uint32_t list, int k);
uint32_t d2s_fx_locator(int group, int i, int k);        /* 0x264AE0: the record (guest; matrix, translation at +0x30) */
uint32_t d2s_fx_locator_rot(int group, int i, int k);    /* 0x264B10: a raw group's rotation */
uint32_t d2s_fx_locator_scale(int group, int i, int k);  /* 0x264B40: a raw group's scale */
int d2s_fx_locator_count(int group, int k);              /* 0x264B70 */
/* FUN_00267590: an object at every locator of a group, as an entry's draw
 * (0x266990 picks the group by the entry's occluder in pairs {occ, group}):
 * mode 0 billboards, 1 translates, else the locator's matrix. */
typedef struct D2SFxInstDraw {
    const D2SFxEntry *e;   /* NULL: always shown (DOA2U's dummy entry) */
    uint32_t xbe_pairs; int npairs;
    uint32_t obj; int mode;
    uint8_t inst_a, inst_b;   /* +0x14 / +0x15: drawn as one instanced batch */
    const D2SMat *base;
    int k;                    /* locator slot */
} D2SFxInstDraw;
void d2s_fx_sfx_draw_at_group(D2SFx *s, const D2SFxInstDraw *d);
/* Animation tracks (Downtown's vehicles): a record of 6 channels {count,
 * values (guest)} (x, y, z, rx, ry, rz in degrees) and 6 frames. */
typedef struct D2SFxTrackChan { int32_t n; uint32_t vals; } D2SFxTrackChan;
typedef struct D2SFxTrack { D2SFxTrackChan ch[6]; uint8_t has[6]; float frame[6]; } D2SFxTrack;
/* FUN_00264BC0: channels from a dat block {count, {n, values[n]}...},
 * given out in order to the tracks' channels that exist (has[]). */
void d2s_fx_tracks_load(uint32_t src, D2SFxTrack *t, int ntracks);
/* has[] from DOA2U's own record table (10 dwords a record, [0] its 6
 * channel slot pointers, NULL where none). */
void d2s_fx_tracks_layout(uint32_t xbe_table, D2SFxTrack *t, int ntracks);
void d2s_fx_track_apply(const D2SFxTrack *t);             /* FUN_00265C10: translate, rot z, y, x on d2s_w */
void d2s_fx_track_pos(const D2SFxTrack *t, float *out);   /* FUN_00265DA0 */
void d2s_fx_track_advance(D2SFxTrack *t, float df);       /* FUN_00265BC0 */
void d2s_fx_track_set(D2SFxTrack *t, float f);            /* FUN_00265BF0 / 0x264B90 (0) */
/* Stage SE records (TriggerStageSERecord through d2s_se_trigger). */
void d2s_fx_se_at_fighter(uint32_t rec, int fighter);    /* FUN_00266850: at the fighter's bone 0 */
void d2s_fx_se_at(uint32_t rec, const float *pos);       /* FUN_002668A0 */
/* FUN_00264F70: the stage is DOA2U's menu backdrop (title, main menu,
 * attract). An imported stage never is in DOA3; its Stage Select reel is
 * the stage drawn with live 0. */
int d2s_fx_menu_backdrop(void);

/* ── lens flare (White Storm, Dragon Hill, Island, Danger Zone, Great
 * Wall, Safari, Suspension Bridge, Crimson lower, Miyama fall) ──────────
 * Suns: 0x28-byte records in DOA2.xbe {pos, w (.., +0xC: -1 ends), screen
 * x, y, z, w, fade (+0x1C), object (+0x20, u16), callback (+0x24)}; the
 * flare's elements {object, fade, random, offset, sx, sy} (-NaN ends).
 * DOA2U counts the sun's visible pixels with visibility tests (0x276D40):
 * pass 0 before the scene, pass 1 after it; the flare's strength is
 * (pass 1 / pass 0 - 0.25) / 0.35. Here the same pixel counts come from
 * the host (NOP markers 0xB0 / 0xB1 around the draws, a D3D11 occlusion
 * query each, read a frame later). */
typedef struct D2SFxSun { float pos[3], w, scr[4], fade; uint16_t obj; uint32_t cb; } D2SFxSun;
typedef struct D2SFxFlare {
    D2SFxSun sun[4];
    int nsun;
    uint32_t xbe_elems;   /* the elements */
    float limits[3];      /* DOA2.xbe 0x7AE468 by default: {x, y, fade cap} */
    uint32_t pix[4][2];   /* g_abDeformGround + 0x370 / 0x390: pass 0 / 1 pixels */
    uint8_t pending[4][2], tries[4][2];
    unsigned seq[4][2];   /* the host's result count when the test was asked */
    int paused;           /* Battle::IsPaused: the elements' flicker holds */
    /* the sun's callback (+0x24, DOA2U code): the stage's host port of it */
    void (*call)(struct D2SFxFlare *f, int sun);
} D2SFxFlare;
int  d2s_fx_flare_init(D2SFxFlare *f, uint32_t xbe_suns, uint32_t xbe_elems, uint32_t xbe_limits);   /* + FUN_00276910 */
void d2s_fx_flare_reset(D2SFxFlare *f);                     /* FUN_00276910 */
void d2s_fx_flare_occlusion(D2SFxFlare *f);                 /* FUN_002775B0 (d2s_w: the suns' space) */
void d2s_fx_flare_draw(D2SFxFlare *f, float strength);      /* FUN_00276EE0 (param_3; d2s_w: the suns' space; late, after the scene) */

/* ── water / splashes (Island, Burai Zenin, ...) ──────────────────────────
 * DOA3 kept DOA2U's module (0xE4BB0-0xE8290); these drive it as DOA3's
 * Beach does. The callbacks are guest addresses (0: DOA3's default):
 * height (x, z) -> ST0 (DOA2U 0xE650A4, DOA3 0x9BF5AC), low-cell test
 * (x, z) -> EAX (0xE650F0, 0x9BF5F0), floor test (0xE613F0, 0x9BB900). */
void d2s_fx_water_init(uint32_t height_va, uint32_t low_va, uint32_t floor_va);   /* a load */
int  d2s_fx_water_mine(int stage);   /* water callbacks belong to this stage (not clobbered by another) */
void d2s_fx_water_disown(void);      /* called when another stage (including DOA3's own) sets up */
void d2s_fx_water_reset(void);    /* a round */
void d2s_fx_water_update(void);   /* a live frame: the bone rings + the module */
void d2s_fx_water_draw(void);     /* crowns 0xE5740, droplets 0xE66D0 (their default case) */

/* ── shimmer (Aquarium, Safari: 0x27BE10; Cyclotron's gates: 0x27C400) ──
 * The capture of the frame is the host's (NOP marker 0xB2); the items are
 * drawn through d2s_mirror.c's floor path with stage 0 the screen; the
 * screen variant is the host's overlay (0xB3). At most 4 shimmers. */
typedef struct D2SFxShimmerItem {   /* DOA2U's 0x40-byte item */
    float pos[4];
    int32_t on, obj, tex;           /* obj -1: DOA2U's quad (not drawn here); tex: stage-1 mask (the screen variant only) */
    float rot[3], scale[3], alpha;  /* degrees x, y, z (applied z, y, x) */
    uint32_t billboard, near_fade;  /* float bits: non-zero on */
} D2SFxShimmerItem;
typedef struct D2SFxShimmer {
    D2SMirror m;                    /* our target (m.hdr) and the draw's scratch */
    uint32_t key;                   /* the target's data: the host target's key */
    float su, du, sv, dv, tu, tv;   /* DOA2U +8 .. +0x1C: noise scroll, its speed, its tiling */
    int nw, nh, amp, id, ok;
    int tw, th;                 /* the target's size on the Xbox (params 1 / 2) */
} D2SFxShimmer;
int  d2s_fx_shimmer_create(D2SFxShimmer *s, uint32_t xbe_params);   /* FUN_0027AE50 + FUN_0027AED0 */
void d2s_fx_shimmer_speed(D2SFxShimmer *s, float du, float dv);     /* FUN_0027AD70 */
void d2s_fx_shimmer_tile(D2SFxShimmer *s, float tu, float tv);      /* FUN_0027AD90 */
void d2s_fx_shimmer_step(D2SFxShimmer *s, int frozen);              /* FUN_0027ADC0 */
int  d2s_fx_shimmer_items_load(D2SFxShimmerItem *it, uint32_t xbe_items, int n);
void d2s_fx_shimmer_draw(D2SFxShimmer *s, const D2SFxShimmerItem *it, int n);   /* FUN_0027BE10 (+ 0x27B070) */
void d2s_fx_shimmer_screen(D2SFxShimmer *s, const D2SFxShimmerItem *q);         /* FUN_0027C400 (+ 0x27B070) */

/* ── morph blocks (Aquarium, Crimson lower, Demon's Church, Prairie, Aerial
 * Gardens) ──────────────────────────────────────────────────────────────
 * DOA2U's runtime, field for field (0x24 bytes there), + rel: pointers in
 * the block below it are offsets from it (0 when the block's are guest
 * addresses). The stage sets key_a / key_b / key_0 (d2s_fx_morph_key),
 * the weights and dirty, then calls apply, as DOA2U's code does. */
typedef struct D2SFxMorph {
    uint32_t block, model, key_a, key_b, key_0;   /* guest */
    float w_a, w_b, w_0;
    uint8_t stream, mirror, dirty, pad;
    uint32_t rel;
} D2SFxMorph;
void d2s_fx_morph_prepare(D2SFxMorph *m, uint32_t block, uint32_t obj, int mirror, uint32_t rel);   /* PrepareMorphBlockRuntime 0x5DAA0 */
void d2s_fx_morph_apply(D2SFxMorph *m);                     /* ApplyMorphBlock 0x5DB80 */
uint32_t d2s_fx_morph_key(const D2SFxMorph *m, int k);      /* the block's key k */

/* ── ground-particle emitters (Safari, Prairie; Great Wall, Suspension
 * Bridge) ───────────────────────────────────────────────────────────────
 * DOA2U's pool of 16 dust emitters (0xE5B600). Objects are DOA2U object
 * ids of the drawn slot (DOA2U passes XPRObjectPtrs[id]). A frame, as
 * Prairie_ProcessGroundParticles / Safari_UpdateAndDraw: ground, update,
 * draw (or draw_faded). The filter (0xE5B540) says whether a point may
 * raise dust (default 0x26F190: floor value not 5 / 6 / 9, inside); the
 * spawner (0xE5D214, set by Safari's events) replaces the default spawn. */
typedef int (*D2SFxEmitFilter)(const float *pos);
typedef int (*D2SFxEmitSpawn)(const float *pos, const float *vel, float scale);
void d2s_fx_emit_init(uint32_t obj_a, uint32_t obj_b, uint32_t obj_c, float scale);   /* FUN_0026F1D0 */
int  d2s_fx_emit_mine(uint32_t obj_a);              /* emitter pool belongs to the current stage/slot/load */
void d2s_fx_emit_reset(void);                       /* FUN_0026D7D0 */
void d2s_fx_emit_set_filter(D2SFxEmitFilter fn);    /* 0xE5B540 (NULL: 0x26F190) */
void d2s_fx_emit_set_spawner(D2SFxEmitSpawn fn);    /* FUN_0026E8E0 (NULL: 0x26D870) */
int  d2s_fx_emit_spawn_default(const float *pos, const float *vel, float scale);   /* FUN_0026D870 */
int  d2s_fx_emit_spawn_one(const float *pos, const float *vel, float size, float at_y);   /* Safari's 0x242640 / 0x23F500: one big puff, 100 frames */
void d2s_fx_emit_ground(void);                      /* FUN_0026EF50, a live frame */
void d2s_fx_emit_at_fighter(int f);                 /* FUN_0026E850 */
void d2s_fx_emit_update(void);                      /* FUN_0026DD60, a live frame */
void d2s_fx_emit_draw(void);                        /* FUN_0026E5B0 */
void d2s_fx_emit_draw_faded(float a_a, float a_b, float a_c);   /* FUN_0026EBF0 */
int  d2s_fx_emit_live(void);                        /* emitters in use (testing) */

/* ── baked-motion player (Safari's and Suspension Bridge's animals) ──────
 * DOA2U's 0x7C-byte player, laid out as there (stage code reads it by
 * offset). Motions, offset tables and children tables are guest
 * addresses in DOA2U's layout (d2s_fx_motion.c). Objects: DOA2U object
 * ids per part (joints: NULL or -1 for none). DOA3 has no copy. */
typedef struct D2SFxMotion {
    uint32_t mot, cur;                 /* +0 the motion (the next one while blending), +4 the frame's data */
    int32_t bones;                     /* +8 */
    uint32_t children;                 /* +0xC */
    int32_t frame, frames;             /* +0x10 (from 1), +0x14 */
    uint32_t u18[3];                   /* +0x18 the stage's */
    float pos[3];                      /* +0x24 */
    int32_t rot_y, u34, rot_x, u3c, rot_z, u44;   /* +0x30 / +0x38 / +0x40: 16-bit angles */
    int32_t twist, twist_part;         /* +0x48 a 16-bit Y angle more on part +0x4C */
    int32_t loop_start, loop_end, loops, id;                        /* +0x50 */
    int32_t next_loop_start, next_loop_end, next_loops, next_id;    /* +0x60 (-1 none) */
    int32_t blend_len, blend, next_start;                           /* +0x70 */
} D2SFxMotion;
typedef float (*D2SFxMotionAlpha)(uint32_t obj_id);
/* the parts handed to fn at d2s_w instead of drawn (a mirror's scene into
 * its own list); NULL: drawn */
void d2s_fx_motion_sink(void (*fn)(uint32_t obj_id, float a));
/* The skinned pieces' room this frame: `size` bytes at `off` of the drawn
 * slot's scratch (d2s_slot_scratch), used round and round. Without it (size 0)
 * or past it they are drawn rigid with their part. */
void d2s_fx_motion_joint_room(uint32_t off, uint32_t size);
void d2s_fx_motion_start(D2SFxMotion *p, uint32_t mot, int32_t frame, const int16_t *loop,
                         int32_t loops, int32_t bones, uint32_t children, int32_t id);          /* FUN_000E1820 */
void d2s_fx_motion_blend(D2SFxMotion *p, uint32_t mot, int32_t frame, const int16_t *loop,
                         int32_t loops, int32_t bones, uint32_t children, int32_t id, int32_t frames);   /* FUN_000E18C0 */
void d2s_fx_motion_queue(D2SFxMotion *p, uint32_t mot, const int16_t *loop, int32_t loops, int32_t id);  /* FUN_000E1970 */
void d2s_fx_motion_step(D2SFxMotion *p, int n, int rewind);   /* FUN_000E19B0 (n players in a row) */
void d2s_fx_motion_part(const D2SFxMotion *p, uint32_t offsets, int part, const D2SMat *parent, D2SMat *out);   /* one part's matrix (parent NULL: the root on d2s_w) */
void d2s_fx_motion_draw_cb(const D2SFxMotion *p, uint32_t offsets, const int32_t *objs, const int32_t *joints,
                           const float *sphere, D2SFxMotionAlpha fn);                        /* FUN_000E28B0 */
void d2s_fx_motion_draw(const D2SFxMotion *p, uint32_t offsets, const int32_t *objs, const int32_t *joints,
                        const float *sphere, float alpha, int xz);                           /* FUN_000E2F60 / 0xE3170 (xz) */
void d2s_fx_motion_draw_herd(D2SFxMotion *const *ps, int n, uint32_t offsets, const int32_t *objs,
                             const int32_t *joints, const float *sphere, int xz);             /* FUN_000E2120 / 0xE2AC0 / 0xE2D00 */

/* ── snow spray by mode (White Storm upper, Miyama winter, Island) ───────
 * The shared system 0x26F290-0x271E00 (Koku An keeps kokuan.c's own).
 * create as the stage's CreateSnowSprayPool call (mode, DOA2.xbe config:
 * 6 s16 objects {clumps 0-2, streak 3, streak 4, puff}); floor: the
 * stage's callback on DOA2U's floor value (0 lets it spray; NULL:
 * 0x26F8F0, 0 on 6 / 9); island 1 on DOA2U's Island. A live frame: frame
 * (0x2718D0); in the stage's draw: draw (0x26F350 + 0x26F720). */
typedef int (*D2SFxSprayFloor)(int floor_type);
int  d2s_fx_spray_create(int mode, uint32_t xbe_config, D2SFxSprayFloor floor, int island);   /* CreateSnowSprayPool 0x2717A0 */
int  d2s_fx_spray_mine(uint32_t xbe_config);        /* spray pool belongs to the current stage/slot/load */
void d2s_fx_spray_clear(void);                      /* ClearSnowSprayPool 0x26F290 (a round) */
void d2s_fx_spray_emit(int blk, const float *pos, const float *dir, int kind, float scale);   /* SpawnSnowSprayGroup 0x26F920 */
void d2s_fx_spray_frame(void);                      /* ProcessSnowSprayFrame 0x2718D0 */
void d2s_fx_spray_draw(void);                       /* 0x26F350 + 0x26F720 */
int  d2s_fx_spray_live(void);                       /* particles alive (testing) */

/* ── glow (Yozakura 3, Cyclotron 5) ─────────────────────────────────────
 * DOA2U's ApplyStageGlow (0x2761C0 {div, div, threshold, tfactor} /
 * 0x276830): asks the host for its pass (NOP marker 0xAE, d3d8_post_glow.c)
 * with the target's divisor (the Xbox's 1440 x 480 frame / div). */
void d2s_fx_glow(float threshold, float tfactor, unsigned div);
/* 0x275E70: a billboard's screen rectangle (DOA2U's 1/16 px of 640x480,
 * widened by 20 px): corners (+-w, +-h/2) at (x, y, z) facing the camera;
 * returns nonzero when any corner is in front (Biolab_Glow 0x178D20) */
int  d2s_fx_glow_screen_rect(int32_t rect16[4], float x, float y, float z, float h, float w);
/* ApplyStageGlow(param, rect) (0x275D20 keeps the rect at +0x8C): the glow
 * limited to the rectangle (markers 0xB4 / 0xB5, then 0xAE): the bright
 * pass inside it, composited inside rect/16 +- 20 */
void d2s_fx_glow_rect(float threshold, float tfactor, unsigned div, const int32_t rect16[4]);
/* the screen flash (DOA2U 0x281B00, DAT_E65AB0): the next frame's
 * D3DDevice_Clear colour. DOA3's main loop has the same mechanism (clears
 * with 0xA48CE0, then zeroes it at 0xA6492): fed that. */
void d2s_fx_screen_flash(uint32_t argb);

#ifdef __cplusplus
}
#endif
#endif
