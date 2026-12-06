#ifndef DOA3_COMBAT_DEBUG_H
#define DOA3_COMBAT_DEBUG_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum {
    COMBAT_HITBOXES = 1, COMBAT_HURTBOXES = 2, COMBAT_FRAMES = 4,
    COMBAT_WALLS = 8, COMBAT_SPECIAL_BOUNDARIES = 16,
    COMBAT_SLIPPERY_GROUND = 32, COMBAT_STAGE_OBJECTS = 64,
    COMBAT_CLOTH = 128,   /* 1.0.4: cloth colliders (recomp_manual.c) */
    COMBAT_HAZARDS = COMBAT_WALLS | COMBAT_SPECIAL_BOUNDARIES |
        COMBAT_SLIPPERY_GROUND | COMBAT_STAGE_OBJECTS
};
enum { COMBAT_STARTUP, COMBAT_ACTIVE, COMBAT_RECOVERY, COMBAT_UNKNOWN };
enum { COMBAT_TIMELINE_FRAMES = 180 };
/* The retail collision pass tests attack spheres against body spheres and
 * open-ended cylinders. These are collision shapes, not mesh bounds. */
typedef struct CombatVolume {
    float a[3], b[3], radius;
    unsigned char cylinder, side, attack, spent;
    unsigned char slot;   /* rollback.414: the side's collision slot (hurt 0-15, hit 0-14) */
} CombatVolume;
typedef struct CombatTiming {
    unsigned move, frame, first_active, last_active, active_frames;
    unsigned recovery_frames, active_windows;
    /* Native startup counts inactive frames; conventional first-active is +1. */
    unsigned base_startup, base_active, base_recovery;
    unsigned char timeline[COMBAT_TIMELINE_FRAMES];
    int base_valid;
    int valid, partial, ended, interrupted;
} CombatTiming;
typedef struct CombatFighter {
    unsigned move, frame, category, health, phase;
    int active, contact;
    CombatTiming current, previous;
} CombatFighter;

enum { COMBAT_EXCHANGE_NONE, COMBAT_EXCHANGE_PENDING,
    COMBAT_EXCHANGE_COMPLETE, COMBAT_EXCHANGE_UNSUPPORTED };
enum { COMBAT_CONTACT_HIT = 1, COMBAT_CONTACT_BLOCK = 2 };
/* Natural recovery only: does not predict holds, cancels, or stun escapes. */
typedef struct CombatExchange {
    unsigned move, reaction, kind, status, elapsed;
    unsigned attack_frame, defend_frame;
    int attacker_ready, defender_ready, advantage;
} CombatExchange;
typedef struct CombatContact {
    unsigned mask, move[2];
} CombatContact;

typedef struct CombatHazardWall {
    float points[4][3];
    unsigned type;
} CombatHazardWall;

typedef struct CombatHazardObject {
    float base[3], axis[3], radius_x, radius_z, height;
} CombatHazardObject;
typedef struct CombatSnapshot {
    CombatVolume volumes[62];
    unsigned count;
    CombatFighter fighter[2];
    CombatExchange exchange[2];
    float matrix[16];
    CombatHazardWall walls[512];
    CombatHazardWall floors[4096];
    CombatHazardObject objects[64];
    unsigned wall_count, object_count, floor_count;
    int hazards_truncated;
} CombatSnapshot;
/* 1.0.4: a cloth collider (the cloth records' collision lists, 28-byte
 * entries: bone, shape, 6 floats in the bone's frame) with its bone's
 * world matrix (row vectors: world = p * m). Shapes as DOA3's handlers
 * (sub_0003C4E0): 2 capsule (axis, the other two coordinates, radius,
 * start, end), 7 tapered capsule along z (x, y, r0, r1, z0, z1), 3 / 6
 * sphere (x, y, z, r), 4 ellipsoid (x, y, z, rx, ry, rz), 0 / 1 / 5 box
 * (x0, x1, y0, y1, z0, z1). */
typedef struct ClothCollider {
    float m[16], p[6];
    unsigned char shape, player, bone;
    /* the first cloth piece using the list: kind 0 chain (type 1), 1 grid
     * (type 2), its index; shared: how many more pieces use the same list */
    unsigned char kind, index, shared;
} ClothCollider;
enum { CLOTH_DEBUG_MAX = 256 };
/* Copies the colliders captured in the last quarter second (both fighters)
 * and the view-projection matrix; returns the count (0 when off or none). */
int cloth_debug_snapshot(ClothCollider *out, int max, float matrix[16]);
unsigned combat_debug_flags(void);
unsigned combat_debug_boundary_flag(unsigned type);
void combat_debug_set_flags(unsigned flags);
/* Called once at the native collision pass; does not modify guest state. */
void combat_debug_capture(void);
CombatContact combat_debug_contact_begin(void);
void combat_debug_contact_end(CombatContact contact);
void combat_debug_logic_tick(void);
void combat_debug_exchange_start(CombatExchange *exchange, unsigned move,
    unsigned reaction, unsigned kind);
void combat_debug_exchange_update(CombatExchange *exchange,
    unsigned attacker_move, unsigned attacker_category,
    unsigned defender_move, unsigned defender_category, int early_guard);
int combat_debug_snapshot(CombatSnapshot *out);
/* Observe results from the game's stage-object collision queries. */
void combat_debug_hazard_object(unsigned index, unsigned address, int valid);
void combat_debug_hazard_disabled(unsigned index, int disabled);
/* Exposed for deterministic tests and the overlay's near-plane clipping. */
void combat_debug_timing_update(CombatFighter *fighter, unsigned move,
    unsigned frame, unsigned category, unsigned phase);
int combat_debug_project_line(const float matrix[16], const float a[3],
    const float b[3], float out[4]);
#ifdef __cplusplus
}
#endif
#endif
