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
    COMBAT_FRAME_METER = 256, /* Sparring 2-row frame meter (COMBAT_METER_FRAMES long) */
    COMBAT_HAZARDS = COMBAT_WALLS | COMBAT_SPECIAL_BOUNDARIES |
        COMBAT_SLIPPERY_GROUND | COMBAT_STAGE_OBJECTS
};
enum { COMBAT_STARTUP, COMBAT_ACTIVE, COMBAT_RECOVERY, COMBAT_UNKNOWN };
enum { COMBAT_TIMELINE_FRAMES = 180 };
enum { COMBAT_METER_FRAMES = 160, COMBAT_METER_HOLD = 10 };   /* 160: half-width cells (was 80) */

typedef enum CombatMeterPhase {
    COMBAT_METER_IDLE = 0,
    COMBAT_METER_STARTUP,
    COMBAT_METER_ACTIVE,
    COMBAT_METER_RECOVERY,
    COMBAT_METER_HIT_STUN,
    COMBAT_METER_GUARD_STUN,
    COMBAT_METER_KNOCKDOWN,
    COMBAT_METER_UNHOLDABLE_STUN, /* Critical stun frames before holds unlock, or wall crumple */
    COMBAT_METER_GRAB,            /* Connected throw (state 4) or connected hold (state 6) animation */
    COMBAT_METER_GRAB_WINDOW,     /* Attacker Combo Throw / Combo Hold input window */
    COMBAT_METER_GRAB_ESCAPE,     /* Defender Throw / Hold Escape input window */
    COMBAT_METER_KNOCKDOWN_GROUND,/* Knockdown frames where down attacks / ground throws connect (+0x4A) */
    COMBAT_METER_PHASES
} CombatMeterPhase;

typedef enum CombatFighterStatus {
    COMBAT_STATUS_STANDING = 0,
    COMBAT_STATUS_CROUCHING = 1,
    COMBAT_STATUS_AIRBORNE = 2,
    COMBAT_STATUS_DOWNED = 3,
    COMBAT_STATUS_GUARDING = 4,
    COMBAT_STATUS_HIT_STUN = 5,
    COMBAT_STATUS_CRITICAL_STUN = 6,
    COMBAT_STATUS_THROWN = 7,
    COMBAT_STATUS_HELD = 8,
    COMBAT_STATUS_THROW = 9,
    COMBAT_STATUS_HOLD = 10
} CombatFighterStatus;

typedef enum CombatMoveCategory {
    COMBAT_MOVE_CAT_HIGH_P = 0,
    COMBAT_MOVE_CAT_HIGH_K = 1,
    COMBAT_MOVE_CAT_MID_P = 2,
    COMBAT_MOVE_CAT_MID_K = 3,
    COMBAT_MOVE_CAT_LOW_P = 4,
    COMBAT_MOVE_CAT_LOW_K = 5,
    COMBAT_MOVE_CAT_HIGH = 6,
    COMBAT_MOVE_CAT_LOW = 7,
    /* 2.1.0.83: no JUMP P / JUMP K categories; a jump attack is its hold
     * level plus P/K, with CombatMoveInfo.move_jump set */
    COMBAT_MOVE_CAT_NONE = 0xFF
} CombatMoveCategory;

typedef enum CombatMoveKind {
    COMBAT_MOVE_KIND_NONE = 0,
    COMBAT_MOVE_KIND_STRIKE = 1,
    COMBAT_MOVE_KIND_THROW = 2,
    COMBAT_MOVE_KIND_HOLD = 3,
    COMBAT_MOVE_KIND_DOWN_ATTACK = 4,
    COMBAT_MOVE_KIND_CATCH_THROW = 5,
    COMBAT_MOVE_KIND_OTHER = 6
} CombatMoveKind;

enum { COMBAT_MOVE_MAX_SEGMENTS = 12 };

typedef enum CombatMoveSegmentKind {
    COMBAT_SEG_STARTUP = 0,  /* initial startup (green) */
    COMBAT_SEG_ACTIVE = 1,   /* active window (red), displayed in "(...)" */
    COMBAT_SEG_RECOVERY = 2  /* recovery or inter-hit gap (blue) */
} CombatMoveSegmentKind;

typedef struct CombatMoveSegment {
    unsigned char kind;
    unsigned short frames;
} CombatMoveSegment;

typedef enum CombatMoveOutcome {
    COMBAT_OUTCOME_NONE = 0,
    COMBAT_OUTCOME_HIT = 1,
    COMBAT_OUTCOME_GUARD = 2,
    COMBAT_OUTCOME_KNOCKDOWN = 3,
    COMBAT_OUTCOME_CRITICAL = 4
} CombatMoveOutcome;

typedef enum CombatMoveCounter {
    COMBAT_COUNTER_NORMAL = 0,
    COMBAT_COUNTER_CH = 1,
    COMBAT_COUNTER_HCH = 2
} CombatMoveCounter;

typedef struct CombatMoveInfo {
    int valid;
    unsigned short move;
    unsigned short startup;      /* live ticked startup frames (DOA F notation, 0 for 0-startup holds/taunts) */
    unsigned short active;       /* live ticked first active window */
    unsigned short recovery;     /* live ticked first recovery window */
    unsigned short total_frames; /* live ticked total frames across all chained segments */
    unsigned char seg_count;     /* active live phase segments in segs[] (whole string) */
    CombatMoveSegment segs[COMBAT_MOVE_MAX_SEGMENTS];
    /* Current move ID only: reset on every new move, even inside a string chain. */
    unsigned short move_total_frames;
    unsigned char move_seg_count;
    CombatMoveSegment move_segs[COMBAT_MOVE_MAX_SEGMENTS];
    unsigned char has_priority;
    unsigned char priority;
    unsigned char outcome;       /* CombatMoveOutcome */
    short advantage;
    unsigned char has_cr_advantage; /* non-zero when CR advantage has live/final value */
    unsigned char counter;       /* CombatMoveCounter */
    unsigned char ends_crouching; /* attacker recovers crouching (guard advantage colours) */
    unsigned short damage;      /* base move damage, then scaled hit damage on connect */
    unsigned short damage_pct;   /* revision percentage (e.g. 100, 125, 150); 0 if unset */
    unsigned short combo_damage;
    unsigned short max_combo;
    unsigned short crit_damage;
    unsigned short crit_limit;
    unsigned char status;        /* CombatFighterStatus */
    unsigned char facing;        /* 0 forward, 1 back turned */
    unsigned char move_category; /* CombatMoveCategory */
    unsigned char move_kind;     /* CombatMoveKind */
    unsigned char move_jump;     /* 2.1.0.83: held as a jump attack (Skill Info "MID K / JUMP STRIKE") */
} CombatMoveInfo;

typedef struct CombatFrameMeter {
    int visible;
    unsigned length;
    unsigned char phases[2][COMBAT_METER_FRAMES];
    unsigned cut[2];       /* 2.1.0.78: frames of each row's first segment scrolled off the left */
    int summary_valid;
    unsigned attacker;
    unsigned startup;      /* DOA F startup count (inactive startup frames; 0 for 0-startup holds) */
    int has_total;
    unsigned total;
    int has_advantage;
    int advantage;
} CombatFrameMeter;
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
    CombatMoveInfo move_info[2];
    CombatFrameMeter meter;
    int hide_move_hud;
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
/* The overlays in force: in netplay only the Sparring panes (Skill Info and
 * Frame Meter), and only for the players of a CO-OP Sparring fight (2.0.1.9);
 * none otherwise. combat_debug_stored_flags is the setting itself, for
 * changing it. */
unsigned combat_debug_flags(void);
unsigned combat_debug_stored_flags(void);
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
CombatMeterPhase combat_frame_meter_move_phase(unsigned frame, unsigned startup,
    unsigned active, unsigned recovery);
void combat_frame_meter_reset(void);
void combat_frame_meter_push(CombatMeterPhase p1, CombatMeterPhase p2);
void combat_frame_meter_snapshot(CombatFrameMeter *out);
#ifdef __cplusplus
}
#endif
#endif
