#include "combat_debug.h"
#include "recomp/recomp_types.h"
#include "xbe_layout.h"
#include "online/netplay_session.h"
#include "training_dummy.h"
#include <windows.h>
#include <limits.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

static unsigned s_flags;
static SRWLOCK s_lock = SRWLOCK_INIT;
static CombatSnapshot s_snapshot;
static ULONGLONG s_captured;
static unsigned s_characters;
static unsigned s_capture_context;
static CombatExchange s_exchange[2];
static unsigned s_exchange_identity;
static ULONGLONG s_logic_time;

/* ── Sparring Frame Meter (ported with permission from NoRain211/doa2u-re) ──
 * Two COMBAT_METER_FRAMES-long scrolling rows (P1/P2) coloured by phase, auto-freezing after
 * COMBAT_METER_HOLD idle frames and resetting on the next active frame. */
static unsigned char s_meter_rows[2][COMBAT_METER_FRAMES];
static unsigned s_meter_length, s_meter_free_run;
/* 2.1.0.78: per row, how many frames of the first cell's segment have
 * scrolled off the left (the segment's full count stays known), and that
 * segment's phase (a relabel of the first cell ends the match). */
static unsigned s_meter_cut[2];
static unsigned char s_meter_cut_phase[2];
static int s_meter_frozen;
static struct {
    unsigned frames;
    int has_attacker;
    unsigned attacker;
    unsigned start_a;
    unsigned startup;
    unsigned startup_last;   /* summary frame index last counted into startup */
    int startup_done;
    int attacker_done;
    int attacker_free_ok;
    int cancelled;
    unsigned cancel_at;      /* summary frame index of the startup frame that set cancelled */
    unsigned free_a;
    CombatMeterPhase prev_a;
    int def_state; /* 0 wait_clear, 1 wait_start, 2 active, 3 done, 4 none */
    unsigned free_d;
} s_meter_summary;

static int meter_is_grab(CombatMeterPhase p)
{
    return p == COMBAT_METER_GRAB || p == COMBAT_METER_GRAB_WINDOW;
}

static int meter_attacking(CombatMeterPhase p)
{
    return p == COMBAT_METER_STARTUP || p == COMBAT_METER_ACTIVE ||
        p == COMBAT_METER_RECOVERY || meter_is_grab(p);
}

static int meter_stunned(CombatMeterPhase p)
{
    return p == COMBAT_METER_HIT_STUN || p == COMBAT_METER_GUARD_STUN ||
        p == COMBAT_METER_KNOCKDOWN || p == COMBAT_METER_KNOCKDOWN_GROUND ||
        p == COMBAT_METER_UNHOLDABLE_STUN ||
        p == COMBAT_METER_GRAB_ESCAPE;
}

static void meter_track_frame(CombatMeterPhase p1, CombatMeterPhase p2)
{
    if (s_meter_summary.frames >= (unsigned)INT_MAX) return;
    const CombatMeterPhase p[2] = { p1, p2 };
    /* Once a summarized move has scrolled off the bars and ended, summarize the
     * next move to start in this long stun combo. */
    if (s_meter_summary.attacker_done &&
        s_meter_summary.frames - s_meter_summary.start_a >= COMBAT_METER_FRAMES &&
        (p1 == COMBAT_METER_STARTUP || p2 == COMBAT_METER_STARTUP ||
         p1 == COMBAT_METER_ACTIVE || p2 == COMBAT_METER_ACTIVE)) {
        unsigned frames = s_meter_summary.frames;
        memset(&s_meter_summary, 0, sizeof(s_meter_summary));
        s_meter_summary.frames = frames;
    }
    unsigned f = s_meter_summary.frames++;
    if (!s_meter_summary.has_attacker) {
        if (p[0] == COMBAT_METER_STARTUP || p[0] == COMBAT_METER_ACTIVE || meter_is_grab(p[0]))
            s_meter_summary.attacker = 0u;
        else if (p[1] == COMBAT_METER_STARTUP || p[1] == COMBAT_METER_ACTIVE || meter_is_grab(p[1]))
            s_meter_summary.attacker = 1u;
        else
            return;
        s_meter_summary.has_attacker = 1;
        s_meter_summary.start_a = f;
        s_meter_summary.startup = (p[s_meter_summary.attacker] == COMBAT_METER_STARTUP) ? 1u : 0u;
        s_meter_summary.startup_last = f;
        s_meter_summary.startup_done = (p[s_meter_summary.attacker] != COMBAT_METER_STARTUP);
        s_meter_summary.prev_a = p[s_meter_summary.attacker];
        CombatMeterPhase pd = p[1u - s_meter_summary.attacker];
        s_meter_summary.def_state = (meter_is_grab(p[s_meter_summary.attacker]) && meter_stunned(pd))
            ? 2 : (meter_stunned(pd) ? 0 : 1);
        return;
    }
    CombatMeterPhase pa = p[s_meter_summary.attacker];
    CombatMeterPhase pd = p[1u - s_meter_summary.attacker];
    if (!s_meter_summary.attacker_done) {
        if (!s_meter_summary.startup_done) {
            if (pa == COMBAT_METER_STARTUP) { ++s_meter_summary.startup; s_meter_summary.startup_last = f; }
            else s_meter_summary.startup_done = 1;
        }
        if (meter_attacking(pa)) {
            if (pa == COMBAT_METER_STARTUP && s_meter_summary.prev_a != COMBAT_METER_STARTUP &&
                !s_meter_summary.cancelled) {
                s_meter_summary.cancelled = 1;
                s_meter_summary.cancel_at = f;
            }
            s_meter_summary.prev_a = pa;
        } else {
            s_meter_summary.attacker_done = 1;
            s_meter_summary.attacker_free_ok = (pa == COMBAT_METER_IDLE);
            s_meter_summary.free_a = f;
        }
    }
    switch (s_meter_summary.def_state) {
    case 0: /* wait_clear */
        if (meter_is_grab(pa) && meter_stunned(pd))
            s_meter_summary.def_state = 2;
        else if (!meter_stunned(pd))
            s_meter_summary.def_state = s_meter_summary.attacker_done ? 4 : 1;
        else if (s_meter_summary.attacker_done)
            s_meter_summary.def_state = 4;
        break;
    case 1: /* wait_start */
        if (meter_stunned(pd))
            s_meter_summary.def_state = 2;
        else if (s_meter_summary.attacker_done)
            s_meter_summary.def_state = 4;
        break;
    case 2: /* active */
        if (!meter_stunned(pd)) {
            s_meter_summary.free_d = f;
            s_meter_summary.def_state = 3;
        } else if (s_meter_summary.attacker_done && meter_attacking(pa)) {
            s_meter_summary.def_state = 4;
        }
        break;
    default:
        break;
    }
}

CombatMeterPhase combat_frame_meter_move_phase(unsigned frame, unsigned startup,
    unsigned active, unsigned recovery)
{
    if (frame == 0u || frame > startup + active + recovery) return COMBAT_METER_IDLE;
    if (frame <= startup) return COMBAT_METER_STARTUP;
    return frame <= startup + active ? COMBAT_METER_ACTIVE : COMBAT_METER_RECOVERY;
}

void combat_frame_meter_reset(void)
{
    s_meter_length = s_meter_free_run = 0u;
    s_meter_frozen = 0;
    s_meter_cut[0] = s_meter_cut[1] = 0u;
    memset(&s_meter_summary, 0, sizeof(s_meter_summary));
}

void combat_frame_meter_push(CombatMeterPhase p1, CombatMeterPhase p2)
{
    int idle = (p1 == COMBAT_METER_IDLE && p2 == COMBAT_METER_IDLE);
    if (idle && (s_meter_length == 0u || s_meter_frozen)) return;
    if (!idle && s_meter_frozen) combat_frame_meter_reset();
    s_meter_free_run = idle ? s_meter_free_run + 1u : 0u;
    if (s_meter_length == COMBAT_METER_FRAMES) {
        for (unsigned side = 0u; side < 2u; ++side) {
            const unsigned char gone = s_meter_rows[side][0];
            /* the dropped cell continues the new first cell's segment: count it */
            if (gone == s_meter_rows[side][1]) {
                if (!(s_meter_cut[side] && s_meter_cut_phase[side] == gone)) s_meter_cut[side] = 0u;
                s_meter_cut[side]++;
                s_meter_cut_phase[side] = gone;
            } else {
                s_meter_cut[side] = 0u;
            }
            memmove(s_meter_rows[side], s_meter_rows[side] + 1,
                    (COMBAT_METER_FRAMES - 1u) * sizeof(s_meter_rows[side][0]));
        }
        --s_meter_length;
    }
    s_meter_rows[0][s_meter_length] = (unsigned char)p1;
    s_meter_rows[1][s_meter_length] = (unsigned char)p2;
    ++s_meter_length;
    meter_track_frame(p1, p2);
    if (s_meter_free_run >= COMBAT_METER_HOLD) s_meter_frozen = 1;
}

/* Strike phases are known one frame late (see move_strike_relabel), so the
 * newest cell of a side can be corrected once the next frame is read. */
static void combat_frame_meter_relabel_last(unsigned side, CombatMeterPhase p)
{
    if (side > 1u || s_meter_length == 0u || s_meter_frozen) return;
    unsigned char *cell = &s_meter_rows[side][s_meter_length - 1u];
    const CombatMeterPhase old = (CombatMeterPhase)*cell;
    if (old == p) return;
    *cell = (unsigned char)p;
    if (s_meter_summary.has_attacker && s_meter_summary.attacker == side &&
        !s_meter_summary.attacker_done) {
        /* only when that frame was counted as startup (not a later hit's) */
        if (old == COMBAT_METER_STARTUP && p != COMBAT_METER_STARTUP && s_meter_summary.frames > 0u &&
            s_meter_summary.startup_last == s_meter_summary.frames - 1u && s_meter_summary.startup > 0u) {
            --s_meter_summary.startup;
            s_meter_summary.startup_done = 1;
        }
        /* a provisional startup frame that was really the next hit of the move */
        if (old == COMBAT_METER_STARTUP && p != COMBAT_METER_STARTUP && s_meter_summary.cancelled &&
            s_meter_summary.frames > 0u && s_meter_summary.cancel_at == s_meter_summary.frames - 1u)
            s_meter_summary.cancelled = 0;
        s_meter_summary.prev_a = p;
    }
}

/* Recolour a side's newest `count` cells from one phase to another (a fall
 * reaction found to be a knockdown after it began). */
static void combat_frame_meter_relabel_run(unsigned side, unsigned count,
    CombatMeterPhase from, CombatMeterPhase to)
{
    if (side > 1u || s_meter_frozen) return;
    for (unsigned k = 0u; k < count && k < s_meter_length; ++k) {
        unsigned char *cell = &s_meter_rows[side][s_meter_length - 1u - k];
        if (*cell == (unsigned char)from) *cell = (unsigned char)to;
    }
}

void combat_frame_meter_snapshot(CombatFrameMeter *out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (s_meter_length == 0u) return;
    out->visible = 1;
    out->length = s_meter_length > COMBAT_METER_FRAMES ? COMBAT_METER_FRAMES : s_meter_length;
    for (unsigned side = 0u; side < 2u; ++side) {
        memcpy(out->phases[side], s_meter_rows[side], out->length);
        out->cut[side] = s_meter_cut[side] && s_meter_rows[side][0] == s_meter_cut_phase[side]
            ? s_meter_cut[side] : 0u;
    }
    if (s_meter_summary.has_attacker) {
        out->summary_valid = 1;
        out->attacker = s_meter_summary.attacker;
        /* DOA F startup count: exact inactive startup frames (0 for 0-startup holds). */
        out->startup = s_meter_summary.startup;
        if (s_meter_summary.attacker_done && s_meter_summary.attacker_free_ok) {
            out->has_total = 1;
            out->total = s_meter_summary.free_a - s_meter_summary.start_a;
            if (!s_meter_summary.cancelled && s_meter_summary.def_state == 3) {
                out->has_advantage = 1;
                out->advantage = (int)s_meter_summary.free_d - (int)s_meter_summary.free_a;
            }
        }
    }
}

/* ── Rich DOA5/6-style Skill Info tracker (DOA3.1 memory layout) ─────────── */
typedef struct MoveTrack {
    int tracking;
    int in_grab;
    unsigned move;
    unsigned frame;
    unsigned state;
    unsigned base_startup, base_active, base_recovery;
    unsigned seq;
    int hit_connected;
    int first_tick;          /* this tick started the move (its phase byte is stale) */
    unsigned strike_byte;    /* phase byte read on the previous tick of this strike */
    unsigned strike_frame;   /* frame counter on that tick */
    CombatMeterPhase last_phase; /* phase drawn for this move's newest tick */
    unsigned ticks;          /* logic ticks drawn for this move id (move_begin resets) */
    /* A strike that follows a strike (string follow-up, or the next hit of a
     * multi-hit move such as Hayate 3F+K): the previous move id's MOVE FRAMES
     * and its last tick's phase, kept until the new id's first ticks say
     * which it is (see the logic tick). */
    int prev_strike, settle_prev;
    CombatMeterPhase prev_last_phase;
    unsigned short prev_move_total;
    unsigned char prev_move_seg_count;
    CombatMoveSegment prev_move_segs[COMBAT_MOVE_MAX_SEGMENTS];
    int guard_rx;            /* this side guarded into a state 9 reaction (see contact_end) */
    /* This side is in a run of move_is_fall_reaction frames. fall_down: it has
     * been airborne or on the ground, so the run is a knockdown; until then its
     * meter cells are unholdable stun (fall_cells of them), relabelled
     * knockdown if the fighter goes down. */
    int fall_run, fall_down;
    unsigned fall_cells;
} MoveTrack;

typedef struct MoveWatch {
    int active;
    int attacker_done;
    int defender_done;
    unsigned attacker, defender;
    unsigned kind;    /* 1 hit, 2 guard, 3 critical stun, 4 connected throw/hold, 5 fall reaction,
                       * 6 knockdown (advantage only if the defender gets up first) */
    unsigned counter; /* CombatMoveCounter */
    unsigned move, defender_move;
    unsigned seq, frame0, attacker_free, defender_free, attacker_expected_free;
    int synced;       /* defender_move re-read on the first tick after contact */
    int attacker_crouch; /* attacker was crouching when it became free */
    int exp_unknown;  /* attacker's free frame unknown (recovery-only follow-up id) */
} MoveWatch;

static CombatMoveInfo s_move_info[2];
static MoveTrack s_move_track[2];
static MoveWatch s_move_watch[2];
static unsigned s_move_clock;
static unsigned s_move_next_seq;
static unsigned s_move_identity;

static void move_info_reset(void)
{
    memset(s_move_info, 0, sizeof(s_move_info));
    memset(s_move_track, 0, sizeof(s_move_track));
    memset(s_move_watch, 0, sizeof(s_move_watch));
    s_move_info[0].move_category = COMBAT_MOVE_CAT_NONE;
    s_move_info[1].move_category = COMBAT_MOVE_CAT_NONE;
    s_move_clock = 0u;
    combat_frame_meter_reset();
}

static int guest_range(unsigned address, unsigned bytes);
static struct {
    CombatHazardObject shape;
    ULONGLONG updated;
    unsigned stage;
    int disabled;
} s_objects[64];
static struct {
    CombatHazardWall quads[4096];
    unsigned count, stage, grid;
    ULONGLONG updated;
    int truncated;
} s_floors;

/* 2.0.1.9: CO-OP Sparring in netplay. The panes only read guest memory,
 * so each player turns them on for themselves; but the tracker runs on
 * every simulated frame, resimulated ones too, so after a rollback it would
 * count frames twice and keep what a guess did. It keeps its state as each
 * fight-window frame began, for the last TRACK_RING frames (a rollback goes
 * back at most DOA3_NATIVE_REPLAY_MAX_FRAMES), and goes back to it when a
 * frame runs again. The frame number is the fight window's
 * (doa3_net_fight_frame); outside a netplay fight window none of this runs. */
typedef struct TrackerState {
    CombatExchange exchange[2];
    unsigned exchange_identity;
    unsigned char meter_rows[2][COMBAT_METER_FRAMES];
    unsigned meter_length, meter_free_run;
    unsigned meter_cut[2];             /* 2.1.0.78 */
    unsigned char meter_cut_phase[2];
    int meter_frozen;
    unsigned char meter_summary[sizeof(s_meter_summary)];
    CombatMoveInfo move_info[2];
    MoveTrack move_track[2];
    MoveWatch move_watch[2];
    unsigned move_clock, move_next_seq, move_identity;
} TrackerState;
#define TRACK_RING 16u
static struct { unsigned long long id; int valid; TrackerState st; } s_track[TRACK_RING];
static unsigned s_track_fight;
static unsigned long long s_track_id;
static int s_track_on;
static void tracker_save(TrackerState *t)
{
    memcpy(t->exchange, s_exchange, sizeof s_exchange);
    t->exchange_identity = s_exchange_identity;
    memcpy(t->meter_rows, s_meter_rows, sizeof s_meter_rows);
    t->meter_length = s_meter_length; t->meter_free_run = s_meter_free_run;
    memcpy(t->meter_cut, s_meter_cut, sizeof s_meter_cut);
    memcpy(t->meter_cut_phase, s_meter_cut_phase, sizeof s_meter_cut_phase);
    t->meter_frozen = s_meter_frozen;
    memcpy(t->meter_summary, &s_meter_summary, sizeof s_meter_summary);
    memcpy(t->move_info, s_move_info, sizeof s_move_info);
    memcpy(t->move_track, s_move_track, sizeof s_move_track);
    memcpy(t->move_watch, s_move_watch, sizeof s_move_watch);
    t->move_clock = s_move_clock; t->move_next_seq = s_move_next_seq; t->move_identity = s_move_identity;
}
static void tracker_load(const TrackerState *t)
{
    memcpy(s_exchange, t->exchange, sizeof s_exchange);
    s_exchange_identity = t->exchange_identity;
    memcpy(s_meter_rows, t->meter_rows, sizeof s_meter_rows);
    s_meter_length = t->meter_length; s_meter_free_run = t->meter_free_run;
    memcpy(s_meter_cut, t->meter_cut, sizeof s_meter_cut);
    memcpy(s_meter_cut_phase, t->meter_cut_phase, sizeof s_meter_cut_phase);
    s_meter_frozen = t->meter_frozen;
    memcpy(&s_meter_summary, t->meter_summary, sizeof s_meter_summary);
    memcpy(s_move_info, t->move_info, sizeof s_move_info);
    memcpy(s_move_track, t->move_track, sizeof s_move_track);
    memcpy(s_move_watch, t->move_watch, sizeof s_move_watch);
    s_move_clock = t->move_clock; s_move_next_seq = t->move_next_seq; s_move_identity = t->move_identity;
}
/* At each tracker entry during a fight frame, with s_lock held. */
static void tracker_frame(void)
{
    extern int doa3_net_fight_frame(unsigned *fight, unsigned long long *done);
    unsigned fight, i;
    unsigned long long id;
    if (!netplay_active() || !doa3_net_fight_frame(&fight, &id)) { s_track_on = 0; return; }
    if (!s_track_on || fight != s_track_fight) {
        for (i = 0; i < TRACK_RING; ++i) s_track[i].valid = 0;
        s_track_on = 1;
        s_track_fight = fight;
    } else if (id == s_track_id) {
        return;   /* the same frame: saved at its first entry */
    } else if (id < s_track_id) {   /* a rollback: back to how frame id began */
        i = (unsigned)(id % TRACK_RING);
        if (s_track[i].valid && s_track[i].id == id) tracker_load(&s_track[i].st);
        else { memset(s_exchange, 0, sizeof(s_exchange)); move_info_reset(); }
        s_track_id = id;
        return;
    }
    s_track_id = id;
    i = (unsigned)(id % TRACK_RING);
    s_track[i].id = id;
    s_track[i].valid = 1;
    tracker_save(&s_track[i].st);
}

unsigned combat_debug_flags(void)
{
    if (!netplay_active()) return s_flags;
    return training_coop_menu() ? (s_flags & (COMBAT_FRAMES | COMBAT_FRAME_METER)) : 0u;
}
unsigned combat_debug_stored_flags(void) { return s_flags; }
void combat_debug_set_flags(unsigned flags)
{
    AcquireSRWLockExclusive(&s_lock);
    s_track_on = 0;   /* 2.0.1.9: a rollback must not bring back what this resets */
    /* Move tracking feeds both the Skill Info panel and the Frame Meter, so it
     * runs while either is on and resets only when the last of them turns off. */
    const unsigned track = COMBAT_FRAMES | COMBAT_FRAME_METER;
    if ((s_flags ^ flags) & track) {
        if (!(s_flags & track) != !(flags & track)) {
            memset(s_exchange, 0, sizeof(s_exchange));
            s_logic_time = 0;
            move_info_reset();
        } else if ((s_flags ^ flags) & COMBAT_FRAME_METER) {
            combat_frame_meter_reset();
        }
    }
    if (!s_flags || !flags) {
        memset(&s_snapshot, 0, sizeof(s_snapshot));
        s_captured = 0;
    }
    if ((s_flags ^ flags) & COMBAT_STAGE_OBJECTS)
        memset(s_objects, 0, sizeof(s_objects));
    if ((s_flags ^ flags) & COMBAT_SLIPPERY_GROUND)
        s_floors.updated = 0;
    s_flags = flags & (COMBAT_HITBOXES | COMBAT_HURTBOXES | COMBAT_FRAMES | COMBAT_FRAME_METER |
                       COMBAT_HAZARDS | COMBAT_CLOTH);
    ReleaseSRWLockExclusive(&s_lock);
}

void combat_debug_exchange_start(CombatExchange *e, unsigned move,
    unsigned reaction, unsigned kind)
{
    memset(e, 0, sizeof(*e));
    e->move = move; e->reaction = reaction; e->kind = kind;
    e->status = COMBAT_EXCHANGE_PENDING;
    e->attacker_ready = e->defender_ready = -1;
}

void combat_debug_exchange_update(CombatExchange *e,
    unsigned attack_move, unsigned attack_category,
    unsigned defend_move, unsigned defend_category, int early_guard)
{
    if (e->status != COMBAT_EXCHANGE_PENDING) return;
    /* Follow one strike and one reaction to neutral. A string, hold, fall,
     * wake-up, or guard cancel is not the same recovery measurement. */
    if (e->elapsed >= 300 ||
        (e->attacker_ready < 0 && attack_category != 0 &&
            (attack_move != e->move || (attack_category != 2 && attack_category != 3))) ||
        (e->defender_ready < 0 && defend_category != 0 &&
            (defend_move != e->reaction || early_guard ||
             (e->kind == COMBAT_CONTACT_BLOCK ? defend_category != 7 :
              (defend_category != 8 && defend_category != 9))))) {
        e->status = COMBAT_EXCHANGE_UNSUPPORTED;
        return;
    }
    if (e->attacker_ready < 0 && attack_category == 0)
        e->attacker_ready = (int)e->elapsed;
    if (e->defender_ready < 0 && defend_category == 0)
        e->defender_ready = (int)e->elapsed;
    if (e->attacker_ready >= 0 && e->defender_ready >= 0) {
        e->advantage = e->defender_ready - e->attacker_ready;
        e->status = COMBAT_EXCHANGE_COMPLETE;
    }
    ++e->elapsed;
}

#if defined(DOA3_XBE_ID_JAPAN)
static int move_is_attack_state(unsigned st)
{
    return st == 2u || st == 3u || st == 5u || st == 14u || st == 16u;
}
static int move_is_other_action(unsigned st, unsigned mv)
{
    /* PLAYER_STATE_OTHER (13): taunts, stances, and character special moves
     * (mv >= 0x70, excluding wake-up/tech rolls 0x46..0x6D and base idle/turns). */
    return st == 13u && mv >= 0x70u;
}
static int move_is_tracked_action(unsigned st, unsigned mv)
{
    return move_is_attack_state(st) || move_is_other_action(st, mv);
}
static int move_is_catch_throw(unsigned side, unsigned move_id)
{
    /* DOA3.1 ai_IsCatchThrow (0xB2E90) scans ai_gCatchThrowTable (0x2D2D80):
     * { uint16_t char_id, uint16_t move_id } pairs terminated by move_id == 0xFFFF. */
    unsigned char_id = MEM8(DOA3_VA(0x59CF58u) + side * 0x68u + 1u);
    for (unsigned k = 0u; k < 64u; ++k) {
        unsigned mv = MEM16(DOA3_VA(0x2D2D82u) + k * 4u);
        if (mv == 0xFFFFu) break;
        if (MEM16(DOA3_VA(0x2D2D80u) + k * 4u) == char_id && mv == move_id) return 1;
    }
    return 0;
}
static int move_is_jump_hold_move(unsigned side, unsigned move_id, unsigned st)
{
    /* 2.1.0.83 (Matt, from Gultigargar): moves the game turns into a jump
     * hold when held, besides jump-type strikes. DOA3.1 scans this list in
     * the hold resolver (0xAFCF0) with 0xAC950: { uint8_t char_id (0xFF =
     * any), uint8_t player_state, uint16_t move_id } entries at 0x2D3074
     * (file 0x2C7014), ended by move_id 0xFFFF. All 11 JAPAN entries are
     * state 2 (jumping strike): Tengu, Zack, Christie and Bass moves. */
    unsigned char_id = MEM8(DOA3_VA(0x59CF58u) + side * 0x68u + 1u);
    for (unsigned k = 0u; k < 64u; ++k) {
        unsigned mv = MEM16(DOA3_VA(0x2D3076u) + k * 4u);
        if (mv == 0xFFFFu) break;
        unsigned c = MEM8(DOA3_VA(0x2D3074u) + k * 4u);
        if ((c == 0xFFu || c == char_id) && MEM8(DOA3_VA(0x2D3075u) + k * 4u) == st && mv == move_id) return 1;
    }
    return 0;
}
static int move_is_free_state(unsigned st) { return st <= 1u; }
static int move_is_reaction_state(unsigned st)
{
    return (st >= 7u && st <= 12u) || st == 15u;
}
static int move_is_wall_stun(unsigned st, unsigned mv)
{
    /* The DOA3 Wall Crumple, 0x4273 (front) / 0x4274 (back) (HC_WALCMB_F/B;
     * ai_HandleWallCollision 0xA7990, ai_gWallCrumpleMoves 0x2D3CA8): a grounded,
     * unholdable stun until the fighter lies down. Other wall reactions
     * (wall-splats 0x4271/0x4272, wall sitting 0x428F..0x4292, Danger Zone
     * bounces 0x41D0/0x41D1) are falls, handled by move_is_fall_reaction. */
    return st == 9u && (mv == 0x4273u || mv == 0x4274u);
}
static int move_is_plain_hit(unsigned st, unsigned mv)
{
    /* 0x401E..0x40FD: normal hits, stuns and slip stuns (B75C0 / B6820 treat
     * < 0x40FE as an ordinary stun with a recovery timer). */
    return st == 9u && (mv < 0x40FEu || move_is_wall_stun(st, mv));
}
static int move_is_fall_reaction(unsigned st, unsigned mv)
{
    /* State 9 from 0x40FE on: threshold break (critical finish) reactions,
     * knockdowns, launches, juggles, landings and stage/wall falls. Which of
     * them ends standing, airborne or on the ground is not in the move id, so
     * the tracker watches the fighter (fall_run in MoveTrack). */
    return st == 9u && mv >= 0x40FEu && !move_is_wall_stun(st, mv);
}
static int move_is_knockdown(unsigned st, unsigned mv)
{
    (void)mv;
    return st == 10u || st == 11u || st == 12u || st == 15u;
}
/* Fighter +0x4B is the posture the animation script sets (opcode 0x1F,
 * "1F 00 XX 00"): 1 is the ground (down) state, 3 airborne (FUN_000af4xx sets
 * the in-air flag 0x9B2728 from it), 2 not airborne. +0x4A (opcodes 0x1C /
 * 0x1D, and set for lying down, down hits and the 0x4209..0x422A landings)
 * is what lets the opponent do their down attacks / ground throws: the
 * command checks test the other fighter's +0x4A. */
static int move_is_airborne(unsigned side)
{
    return MEM8(DOA3_VA(0x9B2728u) + side) != 0u || MEM8(DOA3_VA(0x59CF58u) + side * 0x68u + 0x4Bu) == 3u;
}
static int move_is_grounded(unsigned side)
{
    unsigned p = DOA3_VA(0x59CF58u) + side * 0x68u;
    return MEM8(p + 0x4Bu) == 1u || MEM8(p + 0x4Au) != 0u;
}
static unsigned move_char_root(unsigned side, int follow_paired);
static int move_critical_hold_locked(unsigned side, unsigned mv)
{
    /* DOA3.1 ai_UpdateHurtAndWallState (0xB6820): during Critical Stun (st == 8),
     * a Defensive Hold is prevented while:
     *   1) ai_gFighterHoldDisabled (0x59C5B8 + side) != 0, OR
     *   2) PlayerIsBackturned (0x9B23DC + side) != 0, OR
     *   3) ai_gFighterAnimFrameScaled (0x9B272C + side*2) < hold_delay,
     *      where hold_delay = ai_GetReactionRecord(mv)[4] (0xFF defaults to 7). */
    if (MEM8(DOA3_VA(0x59C5B8u) + side) != 0u) return 1;
    if (MEM8(DOA3_VA(0x9B23DCu) + side) != 0u) return 1;
    unsigned hold_delay = 7u;
    unsigned rec_addr = 0u;
    if (mv >= 0x401Eu && mv <= 0x42B0u) {
        rec_addr = DOA3_VA(0x2C94E0u) + (mv - 0x401Eu) * 0x10u;
    } else if (mv >= 0x4000u) {
        unsigned root = move_char_root(side, 1);
        if (root) {
            unsigned table = MEM32(root + 0x20u);
            unsigned idx = (mv > 0x42B0u) ? (mv - 0x4293u) : (mv - 0x4000u);
            if (table && idx < 0x1000u && guest_range(table + idx * 0x10u, 0x10u))
                rec_addr = table + idx * 0x10u;
        }
    }
    if (rec_addr && guest_range(rec_addr, 0x10u)) {
        unsigned b = MEM8(rec_addr + 4u);
        hold_delay = (b == 0xFFu) ? 7u : b;
    }
    return MEM16(DOA3_VA(0x9B272Cu) + side * 2u) < hold_delay ? 1 : 0;
}
static unsigned char move_counter_tag(unsigned level)
{
    return level == 1u ? COMBAT_COUNTER_HCH
        : (level == 2u || level == 4u) ? COMBAT_COUNTER_CH
        : COMBAT_COUNTER_NORMAL;
}
static unsigned char move_fighter_status(unsigned st, unsigned crouching, unsigned airborne)
{
    if (st == 12u || st == 15u) return COMBAT_STATUS_DOWNED;
    if (airborne != 0u) return COMBAT_STATUS_AIRBORNE;
    if (st == 7u) return COMBAT_STATUS_GUARDING;
    if (st == 8u) return COMBAT_STATUS_CRITICAL_STUN;
    if (st == 9u) return COMBAT_STATUS_HIT_STUN;
    if (st == 10u) return COMBAT_STATUS_THROWN;
    if (st == 11u) return COMBAT_STATUS_HELD;
    if (st == 4u || st == 16u) return COMBAT_STATUS_THROW;
    if (st == 5u || st == 6u) return COMBAT_STATUS_HOLD;
    return crouching != 0u ? COMBAT_STATUS_CROUCHING : COMBAT_STATUS_STANDING;
}
static unsigned move_char_root(unsigned side, int follow_paired)
{
    unsigned data_side = (follow_paired && MEM8(DOA3_VA(0x59CF58u) + side * 0x68u + 0x32u) == 1u)
        ? (side ^ 1u) : side;
    unsigned slot = MEM8(DOA3_VA(0x59CF58u) + data_side * 0x68u + 3u);
    if (slot >= 4u) return 0u;
    unsigned root = MEM32(DOA3_VA(0x5A0CF4u) + slot * 0x1Cu);
    return guest_range(root, 0x54u) ? root : 0u;
}
static int move_read_record(unsigned side, unsigned move_id, unsigned out[3])
{
    out[0] = out[1] = out[2] = 0u;
    if (move_id == 0u || move_id >= 0x1000u) return 0;
    unsigned root = move_char_root(side, 1);
    if (!root) return 0;
    unsigned table = MEM32(root + 0x50u);
    unsigned offset = move_id * 12u;
    if (!guest_range(table, offset + 12u)) return 0;
    double scale = 1.0, rounding = 0.0;
    if (MEM8(DOA3_VA(0xC59867u))) {
        float speed = MEMF(DOA3_VA(0x30E3FCu));
        if (!isfinite(speed) || speed <= 0.0f) return 0;
        scale = (double)MEMF(DOA3_VA(0x250EF4u)) / speed;
        rounding = MEMF(DOA3_VA(0x250ED0u));
    }
    for (unsigned i = 0u; i < 3u; ++i) {
        double v = MEM16(table + offset + i * 2u) * scale + rounding;
        if (!isfinite(v) || v < 0.0 || v > 3600.0) return 0;
        out[i] = (unsigned)v;
    }
    return (out[0] || out[1] || out[2]) ? 1 : 0;
}
static void move_read_meta(unsigned side, unsigned move_id, unsigned st, CombatMoveInfo *dst, int keep_prev_if_other)
{
    if (st == 13u) {
        if (!keep_prev_if_other) {
            dst->move_category = COMBAT_MOVE_CAT_NONE;
            dst->move_kind = COMBAT_MOVE_KIND_OTHER;
            dst->move_jump = 0;
            dst->has_priority = 0;
            dst->priority = 0;
            dst->damage = 0;
            dst->damage_pct = 0;
        }
        return;
    }
    dst->move_category = COMBAT_MOVE_CAT_NONE;
    dst->move_kind = COMBAT_MOVE_KIND_NONE;
    dst->move_jump = 0;
    dst->has_priority = 0;
    dst->priority = 0;
    dst->damage = 0;
    dst->damage_pct = 0;
    if (st == 2u || st == 3u) dst->move_kind = COMBAT_MOVE_KIND_STRIKE;
    else if (st == 16u || st == 4u)
        dst->move_kind = move_is_catch_throw(side, move_id)
            ? COMBAT_MOVE_KIND_CATCH_THROW : COMBAT_MOVE_KIND_THROW;
    else if (st == 5u || st == 6u) dst->move_kind = COMBAT_MOVE_KIND_HOLD;
    else if (st == 14u) dst->move_kind = COMBAT_MOVE_KIND_DOWN_ATTACK;
    else return;

    if (move_id == 0u || move_id >= 0x1000u) return;
    unsigned root0 = move_char_root(side, 1);
    unsigned root2 = move_char_root(side, 0);
    if (!root0 || !root2) return;
    unsigned sec0 = MEM32(root0 + 0x00u);
    unsigned sec2 = MEM32(root2 + 0x08u);
    if (!guest_range(sec0, move_id * 8u + 8u)) return;
    unsigned slot = MEM8(sec0 + 4u + move_id * 8u);
    if (slot == 0xFFu) return;
    unsigned hit = sec2 + slot * 0x24u;
    if (!guest_range(hit, 0x24u)) return;
    if (dst->move_kind == COMBAT_MOVE_KIND_STRIKE ||
        dst->move_kind == COMBAT_MOVE_KIND_DOWN_ATTACK) {
        unsigned cat = MEM16(hit + 0x18u);
        /* 2.1.0.81 (Matt, from Gultigargar): +0x18 is the strike type (0-5
         * High/Mid/Low P/K; 0xFFF5-0xFFFE a jump P, 0xFFEB-0xFFF4 a jump K)
         * and +0x1A the hold level.
         * 2.1.0.83 (Matt): a jump attack shows its level too ("HIGH K / JUMP STRIKE").
         * The level is read as the game's jump-attack hold check does (3.1
         * 0xAED40): 2/6/10 Mid, 3/7/11 Low, every other value High (Jann
         * Lee's 236K / running K: a High hold). Jump-type strikes, and the
         * moves on the game's jump-hold list, are flagged move_jump. */
        if (cat < 6u) dst->move_category = (unsigned char)cat;
        else if (cat >= 0xFFEBu && cat <= 0xFFFEu) {
            const unsigned lvl = MEM8(hit + 0x1Au);
            const unsigned row = (lvl == 2u || lvl == 6u || lvl == 10u) ? 2u
                : (lvl == 3u || lvl == 7u || lvl == 11u) ? 4u : 0u;
            dst->move_category = (unsigned char)(row + (cat < 0xFFF5u ? 1u : 0u));   /* +1: a K */
            dst->move_jump = 1;
        }
        if (dst->move_kind == COMBAT_MOVE_KIND_STRIKE && dst->move_category < 6u &&
            move_is_jump_hold_move(side, move_id, st))
            dst->move_jump = 1;
        dst->damage = MEM8(hit + 0x23u);
        dst->damage_pct = dst->damage ? 100u : 0u;
        if (dst->move_kind == COMBAT_MOVE_KIND_STRIKE) {
            dst->has_priority = 1;
            dst->priority = MEM8(hit + 0x1Eu);
        }
    }
}
static void move_push_segments(CombatMoveSegment *segs, unsigned char *count, CombatMeterPhase ph)
{
    if ((*count) == 0u) {
        if (ph == COMBAT_METER_STARTUP) {
            segs[0].kind = COMBAT_SEG_STARTUP;
            segs[0].frames = 1u;
            (*count) = 1u;
        } else if (ph == COMBAT_METER_ACTIVE) {
            /* 0-startup move (e.g. Defensive Hold 0(22)8). */
            segs[0].kind = COMBAT_SEG_STARTUP;
            segs[0].frames = 0u;
            segs[1].kind = COMBAT_SEG_ACTIVE;
            segs[1].frames = 1u;
            (*count) = 2u;
        } else {
            /* Recovery-only action (e.g. Taunt 0(0)66). */
            segs[0].kind = COMBAT_SEG_STARTUP;
            segs[0].frames = 0u;
            segs[1].kind = COMBAT_SEG_ACTIVE;
            segs[1].frames = 0u;
            segs[2].kind = COMBAT_SEG_RECOVERY;
            segs[2].frames = 1u;
            (*count) = 3u;
        }
    } else {
        CombatMoveSegment *last = &segs[(*count) - 1u];
        unsigned char seg_kind = (ph == COMBAT_METER_ACTIVE) ? COMBAT_SEG_ACTIVE
            : (ph == COMBAT_METER_STARTUP && (*count) == 1u && last->kind == COMBAT_SEG_STARTUP)
                ? COMBAT_SEG_STARTUP : COMBAT_SEG_RECOVERY;
        if (last->kind == seg_kind) {
            if (last->frames < 0xFFFFu) ++last->frames;
        } else {
            /* Keep alternating S / (A) / R / (A) / R structure if startup skips straight to recovery. */
            if (last->kind == COMBAT_SEG_STARTUP && seg_kind == COMBAT_SEG_RECOVERY &&
                (*count) + 1u < COMBAT_MOVE_MAX_SEGMENTS) {
                segs[(*count)].kind = COMBAT_SEG_ACTIVE;
                segs[(*count)].frames = 0u;
                ++(*count);
            }
            if ((*count) < COMBAT_MOVE_MAX_SEGMENTS) {
                segs[(*count)].kind = seg_kind;
                segs[(*count)].frames = 1u;
                ++(*count);
            } else if (segs[(*count) - 1u].frames < 0xFFFFu) {
                ++segs[(*count) - 1u].frames;
            }
        }
    }
}
/* Replace the newest frame's phase (the totals stay as they are). */
static void move_relabel_segments(CombatMoveSegment *segs, unsigned char *count, CombatMeterPhase ph)
{
    if (*count == 0u || segs[*count - 1u].frames == 0u) return;
    if (--segs[*count - 1u].frames == 0u && *count > 1u) {
        --(*count);
        /* the zero-length active placeholder a startup -> recovery step left */
        if (*count > 1u && segs[*count - 1u].kind == COMBAT_SEG_ACTIVE && segs[*count - 1u].frames == 0u)
            --(*count);
    }
    move_push_segments(segs, count, ph);
}
static void move_segs_totals(CombatMoveInfo *m)
{
    m->startup  = (m->seg_count >= 1u) ? m->segs[0].frames : 0u;
    m->active   = (m->seg_count >= 2u && m->segs[1].kind == COMBAT_SEG_ACTIVE) ? m->segs[1].frames : 0u;
    m->recovery = (m->seg_count >= 3u && m->segs[2].kind == COMBAT_SEG_RECOVERY) ? m->segs[2].frames : 0u;
}
static void move_relabel_last_tick(CombatMoveInfo *m, CombatMeterPhase ph)
{
    move_relabel_segments(m->segs, &m->seg_count, ph);
    move_relabel_segments(m->move_segs, &m->move_seg_count, ph);
    move_segs_totals(m);
}
static CombatMeterPhase move_strike_byte_phase(unsigned byte)
{
    return byte == 0u ? COMBAT_METER_STARTUP
        : byte == 1u ? COMBAT_METER_ACTIVE : COMBAT_METER_RECOVERY;
}
static void move_push_phase_tick(CombatMoveInfo *m, CombatMeterPhase ph)
{
    move_push_segments(m->segs, &m->seg_count, ph);
    move_push_segments(m->move_segs, &m->move_seg_count, ph);
    if (m->total_frames < 0xFFFFu) ++m->total_frames;
    if (m->move_total_frames < 0xFFFFu) ++m->move_total_frames;
    m->startup  = (m->seg_count >= 1u) ? m->segs[0].frames : 0u;
    m->active   = (m->seg_count >= 2u && m->segs[1].kind == COMBAT_SEG_ACTIVE) ? m->segs[1].frames : 0u;
    m->recovery = (m->seg_count >= 3u && m->segs[2].kind == COMBAT_SEG_RECOVERY) ? m->segs[2].frames : 0u;
}
static void move_begin(unsigned side, unsigned move_id, unsigned frame, unsigned st, int chain)
{
    if (++s_move_next_seq == 0u) s_move_next_seq = 1u;
    {
        MoveTrack *pt = &s_move_track[side];
        CombatMoveInfo *pm = &s_move_info[side];
        if (chain && pt->tracking && pm->valid && (pt->state == 2u || pt->state == 3u) &&
            move_is_other_action(st, move_id)) {
            /* 2.1.0.61: a strike whose recovery is a separate state 13 id
             * (Jann Lee 46K / 2KK, 21(3)10 + 15): the same move. Keep MOVE
             * FRAMES, the outcome and the advantage watcher going. */
            MoveWatch *w = &s_move_watch[side];
            if (w->active && w->move == pt->move) {
                w->move = move_id;
                w->exp_unknown = 1;
            }
            pm->move = (unsigned short)move_id;
            pt->move = move_id;
            pt->frame = frame;
            pt->state = st;
            pt->base_startup = pt->base_active = pt->base_recovery = 0u;
            pt->first_tick = 1;
            pt->prev_strike = pt->settle_prev = 0;
            pt->strike_byte = MEM8(DOA3_VA(0x59CF58u) + side * 0x68u + 0x39u);
            pt->strike_frame = frame;
            pt->ticks = 0u;
            return;
        }
    }
    s_move_watch[side].active = 0;
    {
        MoveTrack *pt = &s_move_track[side];
        const CombatMoveInfo *pm = &s_move_info[side];
        int prev = chain && pt->tracking && pm->valid && (pt->state == 2u || pt->state == 3u) &&
            (st == 2u || st == 3u);
        pt->prev_strike = pt->settle_prev = prev;
        if (prev) {
            pt->prev_last_phase = pt->last_phase;
            pt->prev_move_total = pm->move_total_frames;
            pt->prev_move_seg_count = pm->move_seg_count;
            memcpy(pt->prev_move_segs, pm->move_segs, sizeof(pt->prev_move_segs));
        }
    }
    unsigned rec[3];
    int has_rec = move_read_record(side, move_id, rec);
    CombatMoveInfo *m = &s_move_info[side];
    /* Preserve live combo/max/crit/status/facing fields; when chaining into a
     * multi-hit / string follow-up without returning to neutral, keep the live
     * phase segments accumulating across the chain. */
    m->valid = (has_rec || move_is_other_action(st, move_id)) ? 1 : 0;
    m->move = (unsigned short)move_id;
    if (!chain || !m->valid) {
        m->startup = 0u;
        m->active = 0u;
        m->recovery = 0u;
        m->total_frames = 0u;
        m->seg_count = 0u;
        memset(m->segs, 0, sizeof(m->segs));
    }
    m->move_total_frames = 0u;
    m->move_seg_count = 0u;
    memset(m->move_segs, 0, sizeof(m->move_segs));
    m->outcome = COMBAT_OUTCOME_NONE;
    m->advantage = 0;
    m->has_cr_advantage = 0u;
    m->counter = COMBAT_COUNTER_NORMAL;
    move_read_meta(side, move_id, st, m, chain);

    MoveTrack *tr = &s_move_track[side];
    tr->tracking = 1;
    tr->in_grab = 0;
    tr->move = move_id;
    tr->frame = frame;
    tr->state = st;
    tr->base_startup = has_rec ? rec[0] : 0u;
    tr->base_active = has_rec ? rec[1] : 0u;
    tr->base_recovery = has_rec ? rec[2] : 0u;
    tr->seq = s_move_next_seq;
    tr->hit_connected = 0;
    tr->first_tick = 1;
    tr->strike_byte = MEM8(DOA3_VA(0x59CF58u) + side * 0x68u + 0x39u);
    tr->strike_frame = frame;
    tr->ticks = 0u;
}
static void move_begin_grab(unsigned side, unsigned move_id, unsigned st)
{
    if (++s_move_next_seq == 0u) s_move_next_seq = 1u;
    s_move_watch[side].active = 0;
    CombatMoveInfo *m = &s_move_info[side];
    m->valid = 1;
    m->move = (unsigned short)move_id;
    m->startup = 0u;
    m->active = 0u;
    m->recovery = 0u;
    m->total_frames = 0u;
    m->seg_count = 0u;
    memset(m->segs, 0, sizeof(m->segs));
    m->move_total_frames = 0u;
    m->move_seg_count = 0u;
    memset(m->move_segs, 0, sizeof(m->move_segs));
    m->outcome = COMBAT_OUTCOME_NONE;
    m->advantage = 0;
    m->has_cr_advantage = 0u;
    m->counter = COMBAT_COUNTER_NORMAL;
    m->move_category = COMBAT_MOVE_CAT_NONE;
    m->move_jump = 0;
    m->move_kind = (st == 6u) ? COMBAT_MOVE_KIND_HOLD
        : (move_is_catch_throw(side, move_id) ? COMBAT_MOVE_KIND_CATCH_THROW : COMBAT_MOVE_KIND_THROW);
    m->has_priority = 0;
    m->priority = 0;
    m->damage = 0;
    m->damage_pct = 0;

    MoveTrack *tr = &s_move_track[side];
    tr->tracking = 0;
    tr->in_grab = 1;
    tr->move = move_id;
    tr->frame = 0u;
    tr->state = st;
    tr->base_startup = 0u;
    tr->base_active = 0u;
    tr->base_recovery = 0u;
    tr->seq = s_move_next_seq;
    tr->hit_connected = 1;
}
static void move_record_grab(unsigned attacker, unsigned defender,
    unsigned def_move, unsigned counter_lvl, unsigned clock_now)
{
    MoveTrack *tr = &s_move_track[attacker];
    CombatMoveInfo *m = &s_move_info[attacker];
    MoveWatch *w = &s_move_watch[attacker];
    tr->hit_connected = 1;
    memset(w, 0, sizeof(*w));
    w->active = 1;
    w->attacker = attacker;
    w->defender = defender;
    w->kind = 4u;
    w->counter = move_counter_tag(counter_lvl);
    w->move = m->valid ? m->move : tr->move;
    w->defender_move = def_move;
    w->seq = tr->seq;
    w->frame0 = clock_now;
    w->attacker_expected_free = clock_now + 1u;
    if (s_move_watch[defender].active) s_move_watch[defender].active = 0;
}
static void move_record_contact(unsigned attacker, unsigned defender,
    unsigned def_cat, unsigned def_move, unsigned counter_lvl, unsigned clock_now)
{
    MoveTrack *tr = &s_move_track[attacker];
    CombatMoveInfo *m = &s_move_info[attacker];
    MoveWatch *w = &s_move_watch[attacker];
    unsigned char ctag = move_counter_tag(counter_lvl);
    int guarded = def_cat == 7u || s_move_track[defender].guard_rx;
    tr->hit_connected = 1;
    int knocked = !guarded && move_is_knockdown(def_cat, def_move);
    if (knocked && m->valid) {
        m->outcome = COMBAT_OUTCOME_KNOCKDOWN;
        m->advantage = 0;
        m->has_cr_advantage = 0u;
        m->counter = ctag;
    }
    unsigned kind = 0u;
    if (knocked) kind = 6u;
    else if (guarded) kind = 2u;
    else if (def_cat == 8u) kind = 3u;
    else if (move_is_plain_hit(def_cat, def_move)) kind = 1u;
    else if (move_is_fall_reaction(def_cat, def_move)) kind = 5u;
    else return;

    memset(w, 0, sizeof(*w));
    w->active = 1;
    w->attacker = attacker;
    w->defender = defender;
    w->kind = kind;
    w->counter = (kind != 2u) ? ctag : COMBAT_COUNTER_NORMAL;
    w->move = tr->tracking ? tr->move : m->move;
    w->defender_move = def_move;
    w->seq = tr->seq;
    w->frame0 = clock_now;
    {
        unsigned base_tot = tr->base_startup + tr->base_active + tr->base_recovery;
        unsigned cur_fr = MEM16(DOA3_VA(0x9B28A0u) + attacker * 2u);
        unsigned rem = (base_tot > cur_fr) ? (base_tot - cur_fr) : 0u;
        w->attacker_expected_free = clock_now + rem + 1u;
    }
    if (kind == 3u && m->valid) {
        m->outcome = COMBAT_OUTCOME_CRITICAL;
        m->counter = ctag;
        m->has_cr_advantage = 1u;
        m->advantage = (short)((int)clock_now - (int)w->attacker_expected_free);
    }
    if (s_move_watch[defender].active) s_move_watch[defender].active = 0;
}
/* Advantage so far: final once both are free; before that, the defender's
 * frames (or now) against the attacker's free frame (or its expected one). */
static short move_watch_live_advantage(const MoveWatch *w)
{
    if (w->attacker_done && w->defender_done)
        return (short)((int)w->defender_free - (int)w->attacker_free);
    if (w->attacker_done)
        return (short)((int)s_move_clock - (int)w->attacker_free);
    unsigned exp_free = w->attacker_expected_free > s_move_clock
        ? w->attacker_expected_free : s_move_clock + 1u;
    unsigned ref_t = w->defender_done ? w->defender_free : s_move_clock;
    return (short)((int)ref_t - (int)exp_free);
}
static void move_watch_knockdown(MoveWatch *w)
{
    CombatMoveInfo *m = &s_move_info[w->attacker];
    if (m->valid && m->move == w->move) {
        m->outcome = COMBAT_OUTCOME_KNOCKDOWN;
        m->advantage = 0;
        m->has_cr_advantage = 0u;
        m->counter = (unsigned char)w->counter;
    }
    /* 2.1.0.64: keep watching in case the defender is up (tech / wake-up)
     * before the attacker has recovered. */
    w->kind = 6u;
    w->defender_done = 0;
}
static void move_watch_tick(MoveWatch *w)
{
    if (!w->active) return;
    if (s_move_clock == w->frame0) return;
    if (s_move_clock - w->frame0 > 600u) { w->active = 0; return; }
    unsigned a = DOA3_VA(0x59CF58u) + w->attacker * 0x68u;
    unsigned d = DOA3_VA(0x59CF58u) + w->defender * 0x68u;
    unsigned a_cat = MEM8(a + 0x33u), a_move = MEM16(a + 0x2Eu);
    unsigned d_cat = MEM8(d + 0x33u), d_move = MEM16(d + 0x2Eu);
    if (!w->synced) {
        /* A hit that lands while the defender is still reacting to the last
         * one (a jail, like Zack's PP on guard) is seen at contact before the
         * game sets the new reaction, so the move read then is the old one.
         * Take the new one if it's the same kind of reaction. */
        w->synced = 1;
        if (d_move != w->defender_move &&
            ((w->kind == 2u && (d_cat == 7u || s_move_track[w->defender].guard_rx)) ||
             (w->kind == 1u && move_is_plain_hit(d_cat, d_move)) ||
             (w->kind == 3u && d_cat == 8u)))
            w->defender_move = d_move;
    }
    if (!w->attacker_done) {
        if (move_is_free_state(a_cat)) {
            w->attacker_done = 1;
            w->attacker_free = s_move_clock;
            w->attacker_crouch = MEM8(a + 0x34u) != 0u;
        } else if (w->kind == 4u) {
            if (move_is_reaction_state(a_cat)) {
                w->active = 0;
                return;
            }
        } else if (move_is_reaction_state(a_cat) ||
                   (move_is_tracked_action(a_cat, a_move) && a_move != w->move)) {
            w->active = 0;
            return;
        }
    }
    if ((w->kind == 1u || w->kind == 3u) && move_is_wall_stun(d_cat, d_move) &&
        move_is_grounded(w->defender)) {
        /* The Wall Crumple reached the ground. */
        move_watch_knockdown(w);
        return;
    }
    if (w->kind == 6u) {
        /* 2.1.0.64 knockdown: "--" while the defender is down. If they are up
         * (tech, wake-up) while the attacker is still recovering, count down
         * until the attacker can move; if the attacker is free first, the
         * wait is the defender's choice: stay "--". */
        CombatMoveInfo *m = &s_move_info[w->attacker];
        if (!w->defender_done && move_is_free_state(d_cat)) {
            w->defender_done = 1;
            w->defender_free = s_move_clock;
        }
        if (!w->defender_done) {
            if (w->attacker_done) w->active = 0;
            return;
        }
        if (w->attacker_done && w->attacker_free < w->defender_free) {
            w->active = 0;
            return;
        }
        if (m->valid && m->move == w->move) {
            int end_a = w->attacker_done ? (int)w->attacker_free : (int)s_move_clock;
            m->outcome = COMBAT_OUTCOME_HIT;
            m->advantage = (short)((int)w->defender_free - end_a);
            m->has_cr_advantage = 0u;
            m->counter = (unsigned char)w->counter;
        }
        if (w->attacker_done) w->active = 0;
        return;
    }
    if (w->kind == 4u) {
        /* Connected Throw (4 -> 10) or Hold (6 -> 11): wait through the grab
         * animation to see whether it ends in standing advantage (+N / -N),
         * Critical Stun (CR), or Knockdown (KND). */
        CombatMoveInfo *m = &s_move_info[w->attacker];
        if (!w->defender_done) {
            int stun_ended = (MEM8(d + 0x3Cu) == 0u && MEM8(d + 0x48u) != 0u);
            if (d_cat == 10u || d_cat == 11u) {
                w->defender_move = d_move;
            } else if (move_is_free_state(d_cat) || move_is_attack_state(d_cat)) {
                w->defender_done = 1;
                w->defender_free = s_move_clock;
            } else if (d_cat == 8u) {
                /* Grab transitioned defender into Critical Stun: promote to live CR watcher. */
                w->kind = 3u;
                w->defender_move = d_move;
                if (m->valid && m->move == w->move) {
                    unsigned exp_free = w->attacker_done ? w->attacker_free : (s_move_clock + 1u);
                    m->outcome = COMBAT_OUTCOME_CRITICAL;
                    m->has_cr_advantage = 1u;
                    m->advantage = (short)((int)s_move_clock - (int)exp_free);
                    m->counter = (unsigned char)w->counter;
                }
                return;
            } else if (move_is_plain_hit(d_cat, d_move)) {
                if (stun_ended) {
                    w->defender_done = 1;
                    w->defender_free = s_move_clock;
                } else {
                    w->defender_move = d_move;
                }
            } else if (move_is_fall_reaction(d_cat, d_move)) {
                /* The grab ends in a fall reaction: standing or knocked down? */
                w->kind = 5u;
                w->defender_move = d_move;
                return;
            } else if (move_is_knockdown(d_cat, d_move)) {
                move_watch_knockdown(w);
                return;
            } else {
                w->defender_done = 1;
                w->defender_free = s_move_clock;
            }
        }
        /* 2.1.0.57: live once either side is free (counts up while the
         * attacker waits, down while the defender does), locks once both are. */
        if (w->attacker_done || w->defender_done) {
            if (m->valid && m->move == w->move) {
                int end_a = w->attacker_done ? (int)w->attacker_free : (int)s_move_clock;
                int end_d = w->defender_done ? (int)w->defender_free : (int)s_move_clock;
                m->outcome = COMBAT_OUTCOME_HIT;
                m->advantage = (short)(end_d - end_a);
                m->has_cr_advantage = 0u;
                m->counter = (unsigned char)w->counter;
            }
            if (w->attacker_done && w->defender_done) w->active = 0;
        }
        return;
    }
    if (w->kind == 3u) {
        /* Critical Stun live advantage: ticks upward every frame while the
         * opponent stays in Critical Stun (CR(-2) -> CR(-1) -> CR(+-0) -> CR(+37)),
         * locking once Critical Stun ends or transitions to another animation. */
        CombatMoveInfo *m = &s_move_info[w->attacker];
        int stunned_end = (MEM8(d + 0x3Cu) == 0u && MEM8(d + 0x48u) != 0u);
        int in_cr = ((d_cat == 8u && d_move == w->defender_move) ||
            move_is_wall_stun(d_cat, d_move)) && !stunned_end;
        if (move_is_wall_stun(d_cat, d_move)) w->defender_move = d_move;
        if (!w->defender_done && !in_cr) {
            w->defender_done = 1;
            w->defender_free = s_move_clock;
        }
        if (m->valid && m->move == w->move) {
            m->outcome = COMBAT_OUTCOME_CRITICAL;
            m->counter = (unsigned char)w->counter;
            m->has_cr_advantage = 1u;
            if (w->attacker_done && w->defender_done) {
                m->advantage = (short)((int)w->defender_free - (int)w->attacker_free);
                w->active = 0;
            } else if (w->attacker_done) {
                m->advantage = (short)((int)s_move_clock - (int)w->attacker_free);
            } else {
                unsigned exp_free = w->attacker_expected_free > s_move_clock
                    ? w->attacker_expected_free : s_move_clock + 1u;
                unsigned ref_t = w->defender_done ? w->defender_free : s_move_clock;
                m->advantage = (short)((int)ref_t - (int)exp_free);
            }
        } else if (w->attacker_done && w->defender_done) {
            w->active = 0;
        }
        return;
    }
    if (w->kind == 5u) {
        /* A fall reaction (threshold break, launch, knockdown...): a
         * knockdown once the defender has been airborne or on the ground,
         * otherwise the advantage when they recover standing. */
        if (!w->defender_done) {
            int fall = move_is_fall_reaction(d_cat, d_move);
            if ((fall && s_move_track[w->defender].fall_down) || move_is_knockdown(d_cat, d_move) ||
                move_is_airborne(w->defender)) {
                move_watch_knockdown(w);
                return;
            }
            if (move_is_free_state(d_cat) ||
                (fall && MEM8(d + 0x3Cu) == 0u && MEM8(d + 0x48u) != 0u)) {
                w->defender_done = 1;
                w->defender_free = s_move_clock;
            } else if (fall) {
                w->defender_move = d_move;
            } else {
                w->active = 0;
                return;
            }
        }
        /* 2.1.0.57: live once either side is free, as for throws and holds. */
        if (w->attacker_done || w->defender_done) {
            CombatMoveInfo *m = &s_move_info[w->attacker];
            if (m->valid && m->move == w->move) {
                int end_a = w->attacker_done ? (int)w->attacker_free : (int)s_move_clock;
                int end_d = w->defender_done ? (int)w->defender_free : (int)s_move_clock;
                m->outcome = COMBAT_OUTCOME_HIT;
                m->advantage = (short)(end_d - end_a);
                m->has_cr_advantage = 0u;
                m->counter = (unsigned char)w->counter;
            }
            if (w->attacker_done && w->defender_done) w->active = 0;
        }
        return;
    }
    if (!w->defender_done) {
        int guard_rx = s_move_track[w->defender].guard_rx;
        int in_stun = (w->kind == 2u) ? (d_cat == 7u || guard_rx) : move_is_plain_hit(d_cat, d_move);
        int same_rx = in_stun && (d_move == w->defender_move);
        int actionable = same_rx && MEM8(d + 0x3Cu) == 0u && MEM8(d + 0x48u) != 0u;
        if (move_is_free_state(d_cat) || actionable) {
            w->defender_done = 1;
            w->defender_free = s_move_clock;
        } else if (!same_rx) {
            CombatMoveInfo *m = &s_move_info[w->attacker];
            if (w->kind == 2u && guard_rx) {
                /* A guard reaction that chains into its next state 9 part (a turn-around). */
                w->defender_move = d_move;
            } else if ((w->kind == 1u || w->kind == 2u) && move_is_wall_stun(d_cat, d_move)) {
                /* Plain hit carried into a grounded wall stun / wall crumple: keep tracking.
                 * 2.1.0.63: a guard can be too (Jann Lee's unblockable 236K); it is a hit now. */
                w->kind = 1u;
                w->defender_move = d_move;
            } else if (w->kind == 2u && move_is_knockdown(d_cat, d_move)) {
                move_watch_knockdown(w);
            } else if (w->kind == 1u && move_is_fall_reaction(d_cat, d_move)) {
                /* Plain hit carried into a fall reaction (e.g. a wall-splat). */
                w->kind = 5u;
                w->defender_move = d_move;
            } else if (w->kind == 1u && move_is_knockdown(d_cat, d_move)) {
                move_watch_knockdown(w);
            } else if (w->kind == 1u && d_cat == 8u) {
                /* Plain hit transitioned into Critical Stun: promote to live CR watcher. */
                w->kind = 3u;
                w->defender_move = d_move;
                if (m->valid && m->move == w->move) {
                    unsigned exp_free = w->attacker_done ? w->attacker_free
                        : (w->attacker_expected_free > s_move_clock ? w->attacker_expected_free : s_move_clock + 1u);
                    m->outcome = COMBAT_OUTCOME_CRITICAL;
                    m->has_cr_advantage = 1u;
                    m->advantage = (short)((int)s_move_clock - (int)exp_free);
                    m->counter = (unsigned char)w->counter;
                }
            } else {
                w->active = 0;
            }
            return;
        }
    }
    {
        /* 2.1.0.54: live, like Critical Stun: counts while the two recover
         * (+1, +2 ... +8 on hit; -1 ... -3 on guard) and locks once both are free. */
        CombatMoveInfo *m = &s_move_info[w->attacker];
        if (m->valid && m->move == w->move && w->exp_unknown &&
            !w->attacker_done && !w->defender_done) {
            /* Neither side free yet and no record for the follow-up's length. */
            m->outcome = COMBAT_OUTCOME_NONE;
        } else if (m->valid && m->move == w->move) {
            m->outcome = (w->kind == 1u) ? COMBAT_OUTCOME_HIT : COMBAT_OUTCOME_GUARD;
            m->has_cr_advantage = 0u;
            m->counter = (unsigned char)w->counter;
            m->advantage = move_watch_live_advantage(w);
            m->ends_crouching = (unsigned char)(w->attacker_done ? w->attacker_crouch
                : MEM8(DOA3_VA(0x59CF58u) + w->attacker * 0x68u + 0x34u) != 0u);
        }
        if (w->attacker_done && w->defender_done) w->active = 0;
    }
}
static CombatMeterPhase move_action_phase(unsigned side, unsigned st, unsigned mv, unsigned fr)
{
    unsigned p = DOA3_VA(0x59CF58u) + side * 0x68u;
    if (st == 2u || st == 3u) {
        /* DOA3.1 sets the strike phase byte (+0x39) one frame late: on frame N
         * it holds frame N-1's phase, and a string follow-up's first frame
         * still holds the previous hit's. The newest frame is therefore
         * provisional and move_strike_relabel corrects it on the next one. */
        if (s_move_track[side].tracking && s_move_track[side].first_tick) return COMBAT_METER_STARTUP;
        unsigned ph = MEM8(p + 0x39u);
        if (ph == 0u) return COMBAT_METER_STARTUP;
        if (ph == 1u) return COMBAT_METER_ACTIVE;
        return COMBAT_METER_RECOVERY;
    }
    if (move_is_other_action(st, mv)) return COMBAT_METER_RECOVERY;
    if (move_is_attack_state(st)) {
        const MoveTrack *tr = &s_move_track[side];
        if (tr->tracking && (tr->base_startup || tr->base_active || tr->base_recovery)) {
            CombatMeterPhase mp = combat_frame_meter_move_phase(
                fr, tr->base_startup, tr->base_active, tr->base_recovery);
            return mp == COMBAT_METER_IDLE ? COMBAT_METER_RECOVERY : mp;
        }
        return COMBAT_METER_RECOVERY;
    }
    return COMBAT_METER_IDLE;
}
/* A strike's newest tick is drawn from the phase byte, which is a frame
 * late; the next tick of the same strike corrects it (see the logic tick).
 * When the strike is cancelled or ends on that frame (Hayate 6P4: the 4
 * input on the 6P's first recovery frame) there is no next tick, so settle
 * it from the move record. Phases only move forward here: a late byte can
 * only show an earlier phase than the real one. */
static void move_strike_settle(unsigned side, CombatMoveInfo *m, unsigned flags)
{
    MoveTrack *tr = &s_move_track[side];
    if (!tr->tracking || (tr->state != 2u && tr->state != 3u)) return;
    if (!tr->base_startup && !tr->base_active && !tr->base_recovery) return;
    CombatMeterPhase real = combat_frame_meter_move_phase(tr->frame,
        tr->base_startup, tr->base_active, tr->base_recovery);
    if (real == COMBAT_METER_IDLE) real = COMBAT_METER_RECOVERY;
    if (tr->last_phase == COMBAT_METER_IDLE || real <= tr->last_phase) return;
    if (m->valid) move_relabel_last_tick(m, real);
    if (flags & COMBAT_FRAME_METER) combat_frame_meter_relabel_last(side, real);
    tr->last_phase = real;
}
/* Walk a DOA3.1 command script list (same backwards bytecode format as FUN_0001bfc0)
 * to check whether a Combo Throw (cat 5), Combo Hold (cat 6), or Throw Escape (cat 0x10)
 * actually has a valid entry for the current move.
 * Returns: 0 = none, 1 = standard 0x14 (CurrentMove) match,
 *          2 = 0x17 (OtherCurrentMove) match with *out_other_win set to its opcode-0x00 width. */
static int move_scan_cmd_list(unsigned list_addr, unsigned self_move, unsigned atk_move,
    int *out_other_win)
{
    if (!list_addr) return 0;
    for (unsigned k = 0u; k < 128u; ++k) {
        if (!guest_range(list_addr + k * 4u, 4u)) break;
        unsigned p = MEM32(list_addr + k * 4u);
        if (!p) break;
        int last_win = 255;
        int matched_self = 0, matched_other = 0, other_win = 255;
        for (unsigned step = 0u; step < 64u; ++step) {
            if (!guest_range(p, 1u)) break;
            unsigned op = MEM8(p);
            if (p == 0u) break;
            --p;
            if (op == 0x22u) { /* '"' emit NextMove */
                if (p >= 1u && guest_range(p - 1u, 2u)) {
                    unsigned emit_mv = MEM16(p - 1u);
                    if (emit_mv != 0xFFFFu) {
                        if (matched_self) return 1;
                        if (matched_other) {
                            if (out_other_win) *out_other_win = other_win;
                            return 2;
                        }
                    }
                }
                break;
            } else if (op == 0x00u) { /* set window width */
                if (!guest_range(p, 1u)) break;
                last_win = (int)MEM8(p);
                if (p == 0u) break;
                --p;
            } else if ((op <= 0x11u) || op == 0x20u || op == 0x27u || op == 0x28u ||
                       (op >= 0x32u && op <= 0x38u)) {
                if (p < 1u) break;
                p -= 1u;
            } else if ((op >= 0x12u && op <= 0x17u) || op == 0x1Eu || op == 0x26u) {
                if (p < 1u || !guest_range(p - 1u, 2u)) break;
                unsigned mv = ((unsigned)MEM8(p) << 8) | (unsigned)MEM8(p - 1u);
                if (op == 0x14u && mv == self_move) matched_self = 1;
                else if (op == 0x17u && mv == atk_move) {
                    matched_other = 1;
                    other_win = last_win;
                }
                if (p < 2u) break;
                p -= 2u;
            } else if (op == 0x30u || op == 0x31u) {
                if (p < 3u) break;
                p -= 3u;
            }
            /* 0-byte opcodes (0x18..0x1D, 0x1F, 0x23..0x25, 0x29..0x2F, 0x39) advance 0 extra bytes. */
        }
    }
    return 0;
}

static int move_scan_grab_category(unsigned attacker_side, unsigned cat,
    unsigned self_move, unsigned atk_move, int *out_other_win)
{
    unsigned root = move_char_root(attacker_side, 1);
    if (root) {
        unsigned cmd_tbl = MEM32(root + 0x04u);
        if (guest_range(cmd_tbl, (cat + 1u) * 4u)) {
            int r = move_scan_cmd_list(MEM32(cmd_tbl + cat * 4u), self_move, atk_move, out_other_win);
            if (r) return r;
        }
    }
    /* Global fallback table (PTR_PTR_002c9420): holds Neutral Throw Escape (0x84 -> 0x86) in cat 0x10. */
    if (guest_range(DOA3_VA(0x002C9420u) + cat * 4u, 4u)) {
        int r = move_scan_cmd_list(MEM32(DOA3_VA(0x002C9420u) + cat * 4u), self_move, atk_move, out_other_win);
        if (r) return r;
    }
    return 0;
}

/* Returns non-zero on the exact frames where `side` can actively input a Combo Throw,
 * Combo Hold, or Throw/Hold Escape during a connected grab (states 4/6/10/11).
 * Matches Battle::HandleMoves (0x11610..0x1171F), FUN_00019790 (cases 4/6/A/B),
 * and FUN_00012190 (on-screen COMBO THROW / COMBO HOLD prompt). */
static int move_grab_window_open(unsigned side, unsigned st, unsigned mv)
{
    unsigned opp = side ^ 1u;
    unsigned p = DOA3_VA(0x59CF58u) + side * 0x68u;
    unsigned op = DOA3_VA(0x59CF58u) + opp * 0x68u;
    /* Window closes for this player once they have already buffered NextMove. */
    if (MEM16(p + 0x30u) != 0xFFFFu) return 0;
    /* Battle::HandleMoves maintains per-side eligibility in 0x4DA338[2], window start in
     * 0x4DA190[2], window end in 0x4DA314, and move elapsed frame counter in 0x4DA378[2]. */
    if (MEM8(DOA3_VA(0x004DA338u) + side) != 1u) return 0;

    int ws = (int)(int16_t)MEM16(DOA3_VA(0x004DA190u) + side * 2u);
    int we = (int)(int16_t)MEM16(DOA3_VA(0x004DA314u));
    int fr = (int)MEM16(DOA3_VA(0x004DA378u) + side * 2u);

    if (st == 4u || st == 6u) {
        if (fr < ws || fr > we) return 0;
        unsigned cat = (st == 4u) ? 5u : 6u;
        return move_scan_grab_category(side, cat, mv, mv, NULL) != 0;
    }
    if (st == 10u || st == 11u) {
        unsigned atk_st = MEM8(op + 0x33u);
        if (atk_st != 4u && atk_st != 6u) return 0;
        unsigned atk_mv = MEM16(op + 0x2Eu);
        int other_win = 255;
        int kind = move_scan_grab_category(opp, 0x10u, mv, atk_mv, &other_win);
        if (kind == 0) return 0;
        if (kind == 2) {
            /* Opcode 0x17 escape (Neutral Throw 0x84->0x86, Hayate 0x18a->0x86):
             * FUN_0001ddb0 checks attacker elapsed frame in [1, 1 + scaled(other_win)]. */
            int scaled = MEM8(DOA3_VA(0x00C59867u)) ? ((other_win * 5 + 3) / 6) : other_win;
            int atk_fr = (int)MEM16(DOA3_VA(0x004DA378u) + opp * 2u);
            return (atk_fr >= 1 && atk_fr <= 1 + scaled) ? 1 : 0;
        }
        /* Standard 0x14 Combo Throw / Combo Hold escape (e.g. Bass 214F+P Kitchen Sink). */
        return (fr >= ws && fr <= we) ? 1 : 0;
    }
    return 0;
}

static CombatMeterPhase move_meter_phase(unsigned side)
{
    unsigned p = DOA3_VA(0x59CF58u) + side * 0x68u;
    unsigned st = MEM8(p + 0x33u);
    unsigned mv = MEM16(p + 0x2Eu);
    int stun_ended = (MEM8(p + 0x3Cu) == 0u && MEM8(p + 0x48u) != 0u);
    if (st == 4u || st == 6u)
        return move_grab_window_open(side, st, mv) ? COMBAT_METER_GRAB_WINDOW : COMBAT_METER_GRAB;
    if (st == 10u || st == 11u)
        return move_grab_window_open(side, st, mv) ? COMBAT_METER_GRAB_ESCAPE : COMBAT_METER_UNHOLDABLE_STUN;
    if (st == 7u || (st == 9u && s_move_track[side].guard_rx))
        return stun_ended ? COMBAT_METER_IDLE : COMBAT_METER_GUARD_STUN;
    if (st == 8u) return move_critical_hold_locked(side, mv)
        ? COMBAT_METER_UNHOLDABLE_STUN : COMBAT_METER_HIT_STUN;
    if (move_is_wall_stun(st, mv)) {
        /* The Wall Crumple is unholdable until its animation puts the
         * fighter on the ground, a knockdown from then on. */
        if (!move_is_grounded(side))
            return stun_ended ? COMBAT_METER_IDLE : COMBAT_METER_UNHOLDABLE_STUN;
    } else if (move_is_plain_hit(st, mv)) {
        return stun_ended ? COMBAT_METER_IDLE : COMBAT_METER_HIT_STUN;
    } else if (move_is_fall_reaction(st, mv)) {
        const MoveTrack *tr = &s_move_track[side];
        if (!tr->fall_down)
            return stun_ended ? COMBAT_METER_IDLE : COMBAT_METER_UNHOLDABLE_STUN;
    } else if (!move_is_knockdown(st, mv)) {
        return move_action_phase(side, st, mv, MEM16(DOA3_VA(0x9B28A0u) + side * 2u));
    }
    return MEM8(p + 0x4Au) != 0u ? COMBAT_METER_KNOCKDOWN_GROUND : COMBAT_METER_KNOCKDOWN;
}
#endif

/* B7180 consumes collision contacts and resolves the reaction; sampling just
 * 7F1A0 would still see the defender's state from before the hit/block. */
CombatContact combat_debug_contact_begin(void)
{
    CombatContact c = {0};
#if defined(DOA3_XBE_ID_JAPAN)
    if (!(combat_debug_flags() & (COMBAT_FRAMES | COMBAT_FRAME_METER))) return c;
    for (unsigned i=0; i<2; ++i) {
        unsigned p = DOA3_VA(0x59CF58) + i*0x68, category = MEM8(p+0x33);
        c.move[i] = MEM16(p+0x2E);
        if (MEM8(p+0x3E) == 1 && (category == 2 || category == 3)) c.mask |= 1u<<i;
    }
#endif
    return c;
}

void combat_debug_contact_end(CombatContact c)
{
#if defined(DOA3_XBE_ID_JAPAN)
    if (!(combat_debug_flags() & (COMBAT_FRAMES | COMBAT_FRAME_METER)) || !c.mask) return;
    AcquireSRWLockExclusive(&s_lock);
    tracker_frame();   /* 2.0.1.9 */
    for (unsigned i=0; i<2; ++i) if (c.mask & (1u<<i)) {
        unsigned def = i ^ 1u;
        unsigned p = DOA3_VA(0x59CF58) + def*0x68, category = MEM8(p+0x33);
        unsigned def_move = MEM16(p+0x2E);
        /* B8650 picks the reaction kind (fighter +0x45, stored by B8BE0):
         * 2 / 7 are a standing / crouching guard. Most guard reactions are
         * state 7, but some moves' guard reaction is a state 9 move >= 0x40FE
         * (Brad's back-turned K turns a guarding opponent around), which
         * would otherwise read as a knockdown. */
        unsigned rx_kind = MEM8(p+0x45);
        s_move_track[def].guard_rx = category == 9u && (rx_kind == 2u || rx_kind == 7u);
        s_move_track[def].fall_run = 0;   /* a new reaction starts a new fall run */
        CombatExchange *e = &s_exchange[i];
        combat_debug_exchange_start(e, c.move[i], def_move,
            category == 7 ? COMBAT_CONTACT_BLOCK : COMBAT_CONTACT_HIT);
        if (c.mask == 3 || !MEM8(p+0x3C) ||
            (category != 7 && category != 8 && category != 9))
            e->status = COMBAT_EXCHANGE_UNSUPPORTED;
        /* A fresh contact interrupts the other side's unfinished exchange. */
        if (s_exchange[def].status == COMBAT_EXCHANGE_PENDING)
            s_exchange[def].status = COMBAT_EXCHANGE_UNSUPPORTED;

        if (c.mask != 3u && MEM8(p+0x3C) != 0u && move_is_reaction_state(category)) {
            if (!s_move_track[i].tracking || s_move_track[i].move != c.move[i]) {
                unsigned ap = DOA3_VA(0x59CF58u) + i * 0x68u;
                move_begin(i, c.move[i], MEM16(DOA3_VA(0x9B28A0u) + i * 2u), MEM8(ap + 0x33u),
                    s_move_track[i].tracking ? 1 : 0);
            }
            move_record_contact(i, def, category, def_move, MEM8(DOA3_VA(0x9B26FCu) + def), s_move_clock + 1u);
        }
    }
    ReleaseSRWLockExclusive(&s_lock);
#endif
}

/* B9980 runs once after reaction resolution and both category handlers.
 * Count simulation steps, never render frames or elapsed wall-clock time. */
void combat_debug_logic_tick(void)
{
#if defined(DOA3_XBE_ID_JAPAN)
    AcquireSRWLockExclusive(&s_lock);
    if (combat_debug_flags() & (COMBAT_FRAMES | COMBAT_FRAME_METER)) tracker_frame();   /* 2.0.1.9 */
    unsigned phase = MEM8(DOA3_VA(0x596A37));
    unsigned identity = MEM8(DOA3_VA(0x59CF59)) | (MEM8(DOA3_VA(0x59CFC1))<<8) |
        (MEM8(DOA3_VA(0xC59865))<<16) | (MEM8(DOA3_VA(0x5A2858))<<24);
    ULONGLONG now = GetTickCount64();
    unsigned flags = combat_debug_flags();
    int frames_on = (flags & (COMBAT_FRAMES | COMBAT_FRAME_METER)) != 0;
    int enabled = frames_on && !MEM8(DOA3_VA(0xC59866));
    if (!enabled || (phase != 1 && phase != 2) || identity != s_exchange_identity ||
        (s_logic_time && now-s_logic_time > 1000))
        memset(s_exchange, 0, sizeof(s_exchange));
    if (!frames_on || (phase != 1 && phase != 2) || identity != s_move_identity ||
        (s_logic_time && now-s_logic_time > 1000))
        move_info_reset();
    s_exchange_identity = identity;
    s_move_identity = identity;
    s_logic_time = now;
    if (enabled && (phase == 1 || phase == 2)) {
        for (unsigned i=0; i<2; ++i) {
            unsigned a=DOA3_VA(0x59CF58)+i*0x68, d=DOA3_VA(0x59CF58)+(i^1)*0x68;
            CombatExchange *e = &s_exchange[i];
            if (e->status != COMBAT_EXCHANGE_PENDING) continue;
            unsigned attack_frame=MEM16(DOA3_VA(0x9B28A0)+i*2), defend_frame=MEM16(DOA3_VA(0x9B28A0)+(i^1)*2);
            if (!MEM16(a+0x20) || !MEM16(d+0x20)) {
                e->status = COMBAT_EXCHANGE_UNSUPPORTED;
                continue;
            }
            /* Same-ID string restarts also interrupt natural recovery. */
            if (e->elapsed &&
                ((e->attacker_ready < 0 && MEM8(a+0x33) != 0 && attack_frame < e->attack_frame) ||
                 (e->defender_ready < 0 && MEM8(d+0x33) != 0 && defend_frame < e->defend_frame)))
                e->status = COMBAT_EXCHANGE_UNSUPPORTED;
            combat_debug_exchange_update(e, MEM16(a+0x2E), MEM8(a+0x33),
                MEM16(d+0x2E), MEM8(d+0x33), MEM8(d+0x33)==7 && MEM8(d+0x48)==1);
            e->attack_frame=attack_frame; e->defend_frame=defend_frame;
        }
    }
    if (frames_on && (phase == 1 || phase == 2)) {
        ++s_move_clock;
        for (unsigned i = 0u; i < 2u; ++i) {
            unsigned opp = i ^ 1u;
            unsigned p = DOA3_VA(0x59CF58u) + i * 0x68u;
            unsigned op = DOA3_VA(0x59CF58u) + opp * 0x68u;
            unsigned st = MEM8(p + 0x33u);
            unsigned mv = MEM16(p + 0x2Eu);
            unsigned fr = MEM16(DOA3_VA(0x9B28A0u) + i * 2u);
            unsigned opp_st = MEM8(op + 0x33u);
            CombatMoveInfo *m = &s_move_info[i];
            MoveTrack *tr = &s_move_track[i];
            if (st != 9u) tr->guard_rx = 0;
            /* 2.1.0.63: a guard that carries the fighter into a Wall Crumple,
             * a knockdown, or off their feet (Jann Lee's unblockable 236K near
             * a wall) is no longer a guard. */
            if (tr->guard_rx && (move_is_wall_stun(st, mv) || move_is_knockdown(st, mv) ||
                                 move_is_airborne(i) || MEM8(p + 0x4Bu) == 1u))
                tr->guard_rx = 0;

            /* Fall reactions: a knockdown once the fighter is airborne or on
             * the ground; recolour the run's earlier (unholdable) cells then. */
            unsigned airborne = move_is_airborne(i) ? 1u : 0u;
            int fall = move_is_fall_reaction(st, mv) && !tr->guard_rx;
            int down_now = airborne || move_is_grounded(i);
            if (fall && !tr->fall_run) {
                tr->fall_run = 1;
                tr->fall_down = 0;
                tr->fall_cells = 0u;
            }
            if (tr->fall_run && !tr->fall_down && (down_now || move_is_knockdown(st, mv))) {
                tr->fall_down = 1;
                if (flags & COMBAT_FRAME_METER)
                    combat_frame_meter_relabel_run(i, tr->fall_cells,
                        COMBAT_METER_UNHOLDABLE_STUN, COMBAT_METER_KNOCKDOWN);
            }
            if (fall) ++tr->fall_cells;
            else tr->fall_run = 0;

            /* Track moves & taunts/stances, accumulating live frame segments
             * tick-by-tick across single moves, multi-hit moves, and string chains. */
            if (move_is_tracked_action(st, mv)) {
                if (!tr->tracking) {
                    move_begin(i, mv, fr, st, 0);
                } else if (mv != tr->move || fr < tr->frame) {
                    if (st != 2u && st != 3u) move_strike_settle(i, m, flags);
                    move_begin(i, mv, fr, st, 1);
                } else {
                    tr->first_tick = 0;
                    /* Same strike, next frame: the phase byte now holds the
                     * previous frame's real phase (Kasumi P reads 0 on frames
                     * 1-10 for a 9(2)13 record). Relabel that frame. */
                    unsigned byte = MEM8(p + 0x39u);
                    /* By ticks drawn, not the frame counter: on a hit the new id
                     * starts in contact_end (B7180), and the counter can step
                     * before this tick, with nothing drawn for it yet. */
                    if ((st == 2u || st == 3u) && tr->ticks > 0u && fr > tr->strike_frame) {
                        CombatMeterPhase real = move_strike_byte_phase(byte);
                        if (tr->prev_strike && m->valid && tr->ticks == 1u &&
                            real != COMBAT_METER_STARTUP) {
                            /* The new id's first frame was not startup: it is the
                             * next hit of the same move, not a string follow-up.
                             * Carry the previous id's MOVE FRAMES on. */
                            move_relabel_segments(m->segs, &m->seg_count, real);
                            memcpy(m->move_segs, tr->prev_move_segs, sizeof(m->move_segs));
                            m->move_seg_count = tr->prev_move_seg_count;
                            m->move_total_frames = tr->prev_move_total;
                            move_push_segments(m->move_segs, &m->move_seg_count, real);
                            if (m->move_total_frames < 0xFFFFu) ++m->move_total_frames;
                            move_segs_totals(m);
                            if ((flags & COMBAT_FRAME_METER) && real != tr->last_phase)
                                combat_frame_meter_relabel_last(i, real);
                            tr->last_phase = real;
                        } else if (real != tr->last_phase) {
                            if (m->valid) move_relabel_last_tick(m, real);
                            if (flags & COMBAT_FRAME_METER) combat_frame_meter_relabel_last(i, real);
                            tr->last_phase = real;
                        }
                        tr->prev_strike = 0;
                    }
                    tr->strike_byte = byte;
                    tr->strike_frame = fr;
                    tr->frame = fr;
                    tr->state = st;
                }
                if (tr->settle_prev) {
                    /* First tick of a strike that followed a strike: the byte
                     * still holds the previous id's last frame's real phase. */
                    tr->settle_prev = 0;
                    CombatMeterPhase real = move_strike_byte_phase(MEM8(p + 0x39u));
                    if (real != tr->prev_last_phase) {
                        if (m->valid) {
                            move_relabel_segments(m->segs, &m->seg_count, real);
                            move_relabel_segments(tr->prev_move_segs, &tr->prev_move_seg_count, real);
                            move_segs_totals(m);
                        }
                        if (flags & COMBAT_FRAME_METER) combat_frame_meter_relabel_last(i, real);
                    }
                }
                {
                    CombatMeterPhase ph = move_action_phase(i, st, mv, fr);
                    if (m->valid && ph != COMBAT_METER_IDLE) move_push_phase_tick(m, ph);
                    tr->last_phase = ph;
                    ++tr->ticks;
                }
            } else {
                /* Connected throw (4 -> 10) or connected hold (6 -> 11). Works even when
                 * a 0-frame hold or instant ground throw skips straight to state 4/6. */
                if ((st == 4u && opp_st == 10u) || (st == 6u && opp_st == 11u)) {
                    if (!tr->in_grab) {
                        if (!tr->tracking) move_begin_grab(i, mv, st);
                        tr->in_grab = 1;
                        move_record_grab(i, opp, MEM16(op + 0x2Eu), MEM8(DOA3_VA(0x9B26FCu) + opp), s_move_clock);
                    }
                } else if (st != 4u && st != 6u) {
                    tr->in_grab = 0;
                }
                move_strike_settle(i, m, flags);
                tr->tracking = 0;
            }

            /* Live side status, facing, critical gauge, and damage/combo. */
            m->status = move_fighter_status(tr->guard_rx ? 7u : st, MEM8(p + 0x34u), airborne);
            if (!airborne && !tr->guard_rx && move_is_grounded(i) && move_is_reaction_state(st))
                m->status = COMBAT_STATUS_DOWNED;
            m->facing = MEM8(DOA3_VA(0x9B23DCu) + i) != 0u ? 1u : 0u;
            if (MEM8(DOA3_VA(0x9B2434u) + opp) == 1u) {
                m->crit_damage = MEM16(DOA3_VA(0x9B2454u) + opp * 2u);
                m->crit_limit = MEM16(DOA3_VA(0x9B2740u) + opp * 2u);
            } else {
                m->crit_damage = 0u;
                m->crit_limit = 0u;
            }
            unsigned combo = MEM32(DOA3_VA(0x9B3788u) + opp * 4u);
            if (combo > 0xFFFFu) combo = 0xFFFFu;
            if (combo > 0u) {
                m->combo_damage = (unsigned short)combo;
                if (m->combo_damage > m->max_combo) m->max_combo = m->combo_damage;
            }
            if (MEM8(p + 0x3Eu) == 1u ||
                ((st == 2u || st == 3u || st == 14u) &&
                 MEM8(op + 0x3Cu) != 0u && move_is_reaction_state(opp_st)))
                tr->hit_connected = 1;
            if (m->valid && tr->hit_connected) {
                unsigned info_dmg = MEM16(DOA3_VA(0x5CB466u) + i * 0x30u);
                float info_scale = MEMF(DOA3_VA(0x5CB46Cu) + i * 0x30u);
                if (info_dmg > 0u) m->damage = (unsigned short)info_dmg;
                if (isfinite(info_scale) && info_scale > 0.0f && info_scale < 10.0f)
                    m->damage_pct = (unsigned short)(info_scale * 100.0f + 0.5f);
                if (combo == 0u && info_dmg > 0u && MEM8(op + 0x3Cu) != 0u &&
                    opp_st != 7u && move_is_reaction_state(opp_st)) {
                    m->combo_damage = (unsigned short)info_dmg;
                    if (m->combo_damage > m->max_combo) m->max_combo = m->combo_damage;
                }
            }
        }
        for (unsigned i = 0u; i < 2u; ++i) move_watch_tick(&s_move_watch[i]);
        if (flags & COMBAT_FRAME_METER)
            combat_frame_meter_push(move_meter_phase(0u), move_meter_phase(1u));
        else
            combat_frame_meter_reset();
    }
    ReleaseSRWLockExclusive(&s_lock);
#endif
}

void combat_debug_timing_update(CombatFighter *f, unsigned move,
    unsigned frame, unsigned category, unsigned phase)
{
    CombatTiming *t = &f->current;
    int changed = move != f->move || frame < f->frame;
    int strike = category == 2 || category == 3;
    if (changed || !strike) {
        if (t->valid) {
            f->previous = *t;
            f->previous.ended = 1;
            /* A new attack, damage, throw, etc. ends the measurement early. */
            f->previous.interrupted = category != 0 && category != 1;
        }
        memset(t, 0, sizeof(*t));
    }
    if (strike && (!t->valid || frame != t->frame)) {
        if (!t->valid) {
            t->valid = 1;
            t->move = move;
            t->partial = frame != 1;
            memset(t->timeline, COMBAT_UNKNOWN, sizeof(t->timeline));
        } else if (frame > t->frame + 1) {
            t->partial = 1;
        }
        if (phase == COMBAT_ACTIVE) {
            if (!t->last_active || frame != t->last_active + 1)
                ++t->active_windows;
            if (!t->first_active) t->first_active = frame;
            t->last_active = frame;
            ++t->active_frames;
        }
        if (phase == COMBAT_RECOVERY) ++t->recovery_frames;
        if (frame && frame <= COMBAT_TIMELINE_FRAMES)
            t->timeline[frame - 1] = (unsigned char)(phase < COMBAT_UNKNOWN ? phase : COMBAT_UNKNOWN);
        t->frame = frame;
    }
    f->move = move; f->frame = frame; f->category = category;
    f->phase = phase;
    f->active = phase == COMBAT_ACTIVE;
}

/* AE8D0 reads these six-word move records; the input fiber copies the first
 * three values into its startup/active/recovery countdowns. Read the table
 * directly rather than calling guest code, which would alter shared scratch
 * memory and registers. These are base timings, not guarantees after a cancel. */
static int guest_range(unsigned address, unsigned bytes)
{
    return bytes <= 0x4000000 && address >= 0x10000 && address <= 0x4000000 - bytes;
}

static unsigned hazard_stage(void)
{
    unsigned slot = MEM8(DOA3_VA(0xC59865));
    return slot | (MEM8(DOA3_VA(0x59D084) + slot) << 8) | (MEM8(DOA3_VA(0x591F50)) << 16);
}

void combat_debug_hazard_disabled(unsigned index, int disabled)
{
    if (!(combat_debug_flags() & COMBAT_STAGE_OBJECTS) || index >= 64) return;
    AcquireSRWLockExclusive(&s_lock);
    unsigned stage = hazard_stage();
    if (s_objects[index].stage != stage) s_objects[index].updated = 0;
    s_objects[index].stage = stage;
    s_objects[index].disabled = disabled;
    if (disabled) s_objects[index].updated = 0;
    ReleaseSRWLockExclusive(&s_lock);
}

void combat_debug_hazard_object(unsigned index, unsigned address, int valid)
{
    if (!(combat_debug_flags() & COMBAT_STAGE_OBJECTS) || index >= 64) return;
    CombatHazardObject shape = {0};
    if (!guest_range(address, 0x34)) valid = 0;
    if (valid) {
        /* E8E60: elliptical cylinder with an optional leaning axis. DCED0
         * clips against base.y .. base.y + height; +28/+2C/+30 is its axis. */
        for (unsigned j = 0; j < 3; ++j) {
            shape.base[j] = MEMF(address + j * 4);
            shape.axis[j] = MEMF(address + 0x28 + j * 4);
            if (!isfinite(shape.base[j]) || fabsf(shape.base[j]) > 100000 ||
                !isfinite(shape.axis[j]) || fabsf(shape.axis[j]) > 100000) valid = 0;
        }
        shape.radius_x = MEMF(address + 0x10);
        shape.height = MEMF(address + 0x14);
        shape.radius_z = MEMF(address + 0x18);
        if (!isfinite(shape.radius_x) || shape.radius_x <= 0 || shape.radius_x > 100 ||
            !isfinite(shape.radius_z) || shape.radius_z <= 0 || shape.radius_z > 100 ||
            !isfinite(shape.height) || shape.height <= 0 || shape.height > 1000 ||
            shape.axis[1] <= 0.0001f) valid = 0;
    }
    AcquireSRWLockExclusive(&s_lock);
    unsigned stage = hazard_stage();
    if (s_objects[index].stage != stage) s_objects[index].disabled = 0;
    s_objects[index].updated = valid ? GetTickCount64() : 0;
    s_objects[index].stage = stage;
    s_objects[index].shape = shape;
    ReleaseSRWLockExclusive(&s_lock);
}

/* DBE20 height lookup, kept read-only. Wall records contain only X/Z endpoints;
 * use the terrain for their base and a 3m display height, not a fabricated
 * finite collision ceiling. Heights are packed in the lower 12 bits. */
static float hazard_floor(float x, float z)
{
    unsigned grid = MEM32(DOA3_VA(0x9B8110)), nx = MEM32(DOA3_VA(0x9B80F4)), nz = MEM32(DOA3_VA(0x9B8100));
    float base = MEMF(DOA3_VA(0x9B80EC)), step = MEMF(DOA3_VA(0x9B80E8));
    if (!grid) return 1.f;
    if (!isfinite(base)) return 1.f;
    if (!isfinite(step) || step <= 0 || nx < 2 || nz < 2 || nx > 2048 || nz > 2048 ||
        !guest_range(grid, nx * nz * 2)) return base + 1.f;
    float fx = (x - MEMF(DOA3_VA(0x9B80E0))) / step, fz = (z - MEMF(DOA3_VA(0x9B80FC))) / step;
    if (!isfinite(fx) || !isfinite(fz) || fx < 0 || fz < 0 || fx >= nx-1 || fz >= nz-1)
        return base + 1.f;
    unsigned ix = (unsigned)fx, iz = (unsigned)fz;
    fx -= ix; fz -= iz;
    unsigned a = grid + (ix * nz + iz) * 2;
    float lo = (MEM16(a) & 0xFFF) * (1-fz) + (MEM16(a+2) & 0xFFF) * fz;
    float hi = (MEM16(a+nz*2) & 0xFFF) * (1-fz) + (MEM16(a+nz*2+2) & 0xFFF) * fz;
    return (lo * (1-fx) + hi * fx) * MEMF(DOA3_VA(0x2511BC)) + base + 1.f;
}

/* A9AD0 / DC6E0: material 6 changes hit reactions on slippery ground.
 * Stage 44 additionally treats material 0 as slippery. The upper bit is
 * deliberately masked just as in the native query, not treated as material.
 * Cache for 250ms and merge only coplanar runs to bound drawing work while
 * retaining the grid's exact surface transitions and sampled heights. */
static int slippery_cell(unsigned grid, unsigned index, unsigned stage)
{
    unsigned material = (MEM16(grid + index * 2) >> 12) & 7;
    return material == 6 || (stage == 0x44 && material == 0);
}

static void capture_floors(ULONGLONG now, unsigned stage)
{
    unsigned grid = MEM32(DOA3_VA(0x9B8110)), nx = MEM32(DOA3_VA(0x9B80F4)), nz = MEM32(DOA3_VA(0x9B8100));
    s_snapshot.floor_count = 0;
    if (s_floors.updated && now - s_floors.updated < 250 &&
        s_floors.stage == stage && s_floors.grid == grid) goto copy;
    s_floors.count = 0; s_floors.truncated = 0;
    s_floors.stage = stage; s_floors.grid = grid; s_floors.updated = now;
    float step = MEMF(DOA3_VA(0x9B80E8)), base = MEMF(DOA3_VA(0x9B80EC)), scale = MEMF(DOA3_VA(0x2511BC));
    float x0 = MEMF(DOA3_VA(0x9B80E0)), z0 = MEMF(DOA3_VA(0x9B80FC));
    if (nx < 2 || nz < 2 || nx > 2048 || nz > 2048 ||
        !guest_range(grid, nx * nz * 2) || !isfinite(step) || step <= 0 || step > 100 ||
        !isfinite(base) || !isfinite(scale) || scale <= 0 || scale > 1 ||
        !isfinite(x0) || !isfinite(z0) || fabsf(x0)>100000 || fabsf(z0)>100000) return;
    unsigned stage_id = (stage >> 8) & 255;
    for (unsigned x = 0; x + 1 < nx; ++x) {
        for (unsigned z = 0; z + 1 < nz;) {
            unsigned first = x * nz + z;
            if (!slippery_cell(grid, first, stage_id)) { ++z; continue; }
            if (s_floors.count == 4096) { s_floors.truncated = 1; goto copy; }
            unsigned end = z + 1;
            int a = MEM16(grid+first*2) & 4095, b = MEM16(grid+(first+nz)*2) & 4095;
            int da = (MEM16(grid+(first+1)*2) & 4095) - a;
            int db = (MEM16(grid+(first+nz+1)*2) & 4095) - b;
            while (da == db && end + 1 < nz && slippery_cell(grid, x*nz+end, stage_id)) {
                int distance = (int)(end+1-z);
                if ((MEM16(grid+(x*nz+end+1)*2)&4095) != a+da*distance ||
                    (MEM16(grid+((x+1)*nz+end+1)*2)&4095) != b+db*distance) break;
                ++end;
            }
            CombatHazardWall *q = &s_floors.quads[s_floors.count++];
            const unsigned xs[4] = {x,x+1,x+1,x}, zs[4] = {z,z,end,end};
            q->type = 6;
            for (unsigned k=0; k<4; ++k) {
                q->points[k][0] = x0 + xs[k]*step;
                q->points[k][2] = z0 + zs[k]*step;
                q->points[k][1] = (MEM16(grid+(xs[k]*nz+zs[k])*2)&4095)*scale + base + 1.02f;
            }
            z = end;
        }
    }
copy:
    s_snapshot.floor_count = s_floors.count;
    memcpy(s_snapshot.floors, s_floors.quads, s_floors.count * sizeof(s_floors.quads[0]));
    s_snapshot.hazards_truncated |= s_floors.truncated;
}

unsigned combat_debug_boundary_flag(unsigned type)
{
    if (type < 8 || type == 0xFE) return 0;
    /* AB240/AB2E0 give these classes stage/layer-dependent reactions. */
    if (type == 0xC || type == 0xD || type == 0x10 || type == 0x11 ||
        type == 0x14 || type == 0x15 || type == 0x18) return COMBAT_SPECIAL_BOUNDARIES;
    return COMBAT_WALLS;
}

static void capture_hazards(ULONGLONG now)
{
    s_snapshot.wall_count = s_snapshot.object_count = s_snapshot.floor_count = 0;
    s_snapshot.hazards_truncated = 0;
    if (!(s_flags & COMBAT_HAZARDS)) return;
    unsigned stage = hazard_stage();
    if (s_flags & COMBAT_SLIPPERY_GROUND) capture_floors(now, stage);
    for (unsigned i = 0; (s_flags & COMBAT_STAGE_OBJECTS) && i < 64; ++i)
        if (s_objects[i].updated && now - s_objects[i].updated < 200 &&
            s_objects[i].stage == stage && !s_objects[i].disabled)
            s_snapshot.objects[s_snapshot.object_count++] = s_objects[i].shape;
    if (!(s_flags & (COMBAT_WALLS | COMBAT_SPECIAL_BOUNDARIES))) return;
    unsigned vertices = MEM32(DOA3_VA(0x9B80F8)), edges = MEM32(DOA3_VA(0x9B8104)), count = MEM32(DOA3_VA(0x9B810C));
    if (!count || count > 4096 || !guest_range(edges, count * 8) || !guest_range(vertices, 8)) return;
    for (unsigned i = 0; i < count; ++i) {
        unsigned edge = edges + i * 8, type = MEM8(edge + 6);
        /* The native DC7D0 boundary query excludes floor types <8 and FE. */
        if (!(s_flags & combat_debug_boundary_flag(type))) continue;
        unsigned a = MEM16(edge), b = MEM16(edge + 2);
        if (!guest_range(vertices, (a+1)*8) || !guest_range(vertices, (b+1)*8)) continue;
        float ax = MEMF(vertices+a*8), az = MEMF(vertices+a*8+4);
        float bx = MEMF(vertices+b*8), bz = MEMF(vertices+b*8+4);
        if (!isfinite(ax) || !isfinite(az) || !isfinite(bx) || !isfinite(bz) ||
            fabsf(ax)>100000 || fabsf(az)>100000 || fabsf(bx)>100000 || fabsf(bz)>100000) continue;
        float length = sqrtf((bx-ax)*(bx-ax)+(bz-az)*(bz-az));
        if (length < .0001f || length > 10000) continue;
        unsigned segments = (unsigned)ceilf(length);
        for (unsigned j = 0; j < segments; ++j) {
            if (s_snapshot.wall_count == 512) { s_snapshot.hazards_truncated = 1; return; }
            CombatHazardWall wall;
            wall.type = type;
            for (unsigned k = 0; k < 2; ++k) {
                float t = (float)(j+k) / segments;
                wall.points[k][0] = ax + (bx-ax)*t;
                wall.points[k][2] = az + (bz-az)*t;
                wall.points[k][1] = hazard_floor(wall.points[k][0], wall.points[k][2]);
                memcpy(wall.points[3-k], wall.points[k], sizeof(wall.points[k]));
                wall.points[3-k][1] += 3.f;
            }
            if (isfinite(wall.points[0][1]) && isfinite(wall.points[1][1]))
                s_snapshot.walls[s_snapshot.wall_count++] = wall;
        }
    }
}

static void base_timing(CombatTiming *t, unsigned player)
{
    if (!t->valid || t->base_valid) return;
    unsigned slot = MEM8(player + 3);
    if (slot >= 4) return;
    unsigned root = MEM32(DOA3_VA(0x5A0CF4) + slot * 0x1C);
    if (!guest_range(root, 0x54)) return;
    unsigned table = MEM32(root + 0x50);
    unsigned offset = t->move * 12;
    if (!guest_range(table, offset + 12)) return;
    double scale = 1.0, rounding = 0.0;
    if (MEM8(DOA3_VA(0xC59867))) {
        float speed = MEMF(DOA3_VA(0x30E3FC));
        if (!isfinite(speed) || speed <= 0) return;
        scale = (double)MEMF(DOA3_VA(0x250EF4)) / speed;
        rounding = MEMF(DOA3_VA(0x250ED0));
    }
    unsigned values[3];
    for (unsigned i = 0; i < 3; ++i) {
        double value = MEM16(table + offset + i * 2) * scale + rounding;
        if (!isfinite(value) || value < 0 || value > 3600) return;
        values[i] = (unsigned)value;
    }
    if (!values[1]) return;
    t->base_startup = values[0];
    t->base_active = values[1];
    t->base_recovery = values[2];
    t->base_valid = 1;
}

static void volume(unsigned side, unsigned attack, unsigned cylinder,
    unsigned position, unsigned radius, unsigned spent, unsigned slot)
{
    CombatVolume v = {0};
    v.radius = MEMF(radius);
    if (!isfinite(v.radius) || v.radius <= 0 || v.radius > 10) return;
    for (unsigned j = 0; j < 3; ++j) {
        v.a[j] = MEMF(position + j * 4);
        v.b[j] = cylinder ? MEMF(position + 16 + j * 4) : v.a[j];
        if (!isfinite(v.a[j]) || !isfinite(v.b[j]) ||
            fabsf(v.a[j]) > 100000 || fabsf(v.b[j]) > 100000) return;
    }
    v.side = (unsigned char)side; v.attack = (unsigned char)attack;
    v.cylinder = (unsigned char)cylinder; v.spent = (unsigned char)spent;
    v.slot = (unsigned char)slot;
    if (s_snapshot.count < 62) s_snapshot.volumes[s_snapshot.count++] = v;
}

/* Native pause (89B60) keeps phase 1 and sets 5A27A0. The Sparring
 * settings screen uses this same pause flag. Do not infer pause from the
 * absence of collision calls: loading and menus also stop those calls. */
static int combat_debug_paused(void)
{
#if defined(DOA3_XBE_ID_JAPAN)
    return MEM8(DOA3_VA(0x5A27A0)) == 1 && MEM8(DOA3_VA(0x596A37)) == 1;
#else
    return 0;
#endif
}

static unsigned combat_debug_context(void)
{
    return MEM8(DOA3_VA(0x59CF59)) | (MEM8(DOA3_VA(0x59CFC1)) << 8) |
        (MEM8(DOA3_VA(0xC59865)) << 16) | (MEM8(DOA3_VA(0x5A2858)) << 24);
}

static void combat_debug_capture_state(int frozen)
{
#if defined(DOA3_XBE_ID_JAPAN)
    if (!combat_debug_flags()) return;
    AcquireSRWLockExclusive(&s_lock);
    unsigned characters = MEM8(DOA3_VA(0x59CF59)) | (MEM8(DOA3_VA(0x59CFC1)) << 8);
    ULONGLONG now = GetTickCount64();
    if (characters != s_characters || now - s_captured > 1000)
        memset(&s_snapshot, 0, sizeof(s_snapshot));
    s_characters = characters;
    s_capture_context = combat_debug_context();
    s_snapshot.count = 0;
    capture_hazards(now);
    /* 7F220/7F270 remap the type arrays for mirrored stances. Position and
     * radius arrays are already transformed and indexed in collision order. */
    for (unsigned side = 0; side < 2; ++side) {
        unsigned player = DOA3_VA(0x59CF58) + side * 0x68;
        unsigned map = MEM16(DOA3_VA(0x5A2618) + side * 2) == 1 ? DOA3_VA(0x30E41C) : DOA3_VA(0x30E404);
        int active = MEM8(player + 0x39) == 1;
        unsigned spent = MEM8(DOA3_VA(0x5A28E4) + side) != 0;
        CombatFighter *f = &s_snapshot.fighter[side];
        if (!frozen)
            combat_debug_timing_update(f, MEM16(player + 0x2E),
                MEM16(DOA3_VA(0x9B28A0) + side * 2), MEM8(player + 0x33), MEM8(player + 0x39));
        base_timing(&f->current, player);
        f->health = MEM16(player + 0x20);
        f->contact = MEM8(player + 0x3E) == 1;
        for (unsigned i = 0; i < 16; ++i) {
            unsigned mapped = MEM8(map + i);
            if (mapped >= 16) continue;
            unsigned index = side * 16 + i;
            unsigned type = MEM8(DOA3_VA(0x5A2818) + (side * 16 + mapped) * 2);
            if (type == 1)
                volume(side, 0, 0, DOA3_VA(0x598C80) + index * 16, DOA3_VA(0x5969A0) + index * 4, 0, i);
            else if (type == 3)
                volume(side, 0, 1, DOA3_VA(0x596590) + index * 32, DOA3_VA(0x59CE78) + index * 4, 0, i);
            if (active && i < 15 && mapped < 15 &&
                MEM8(DOA3_VA(0x5A2638) + (side * 15 + mapped) * 2) == 1) {
                index = side * 15 + i;
                volume(side, 1, 0, DOA3_VA(0x593040) + index * 16, DOA3_VA(0x5A2728) + index * 4, spent, i);
            }
        }
    }
    s_captured = now;
    ReleaseSRWLockExclusive(&s_lock);
#endif
}

void combat_debug_capture(void) { combat_debug_capture_state(0); }

int combat_debug_snapshot(CombatSnapshot *out)
{
#if defined(DOA3_XBE_ID_JAPAN)
    if (!out || !combat_debug_flags()) return 0;
    int paused = combat_debug_paused();
    /* Enabling the overlay while already paused must work too. Read the
     * frozen collision arrays once, without counting an attack frame. */
    if (paused && !s_captured) combat_debug_capture_state(1);
    AcquireSRWLockShared(&s_lock);
    /* Retain frozen boxes only in the same paused fight. Ordinary stale
     * data still expires, and stage/mode/fighter changes invalidate it. */
    int valid = s_captured && combat_debug_context() == s_capture_context &&
        (GetTickCount64() - s_captured < 250 || paused);
    if (valid) {
        *out = s_snapshot;
        memcpy(out->exchange, s_exchange, sizeof(s_exchange));
        memcpy(out->move_info, s_move_info, sizeof(s_move_info));
        combat_frame_meter_snapshot(&out->meter);
        out->hide_move_hud = (MEM8(DOA3_VA(0x5A27A0)) != 0) || (MEM8(DOA3_VA(0xC58E49)) != 0);
        /* Activated view-projection survives the free-camera source restore. */
        for (unsigned i = 0; i < 16; ++i) out->matrix[i] = MEMF(DOA3_VA(0x598C30) + i * 4);
    }
    ReleaseSRWLockShared(&s_lock);
    return valid;
#else
    (void)out;
    return 0;
#endif
}

int combat_debug_project_line(const float m[16], const float a[3],
    const float b[3], float out[4])
{
    float p[2][4];
    for (unsigned i = 0; i < 2; ++i) {
        const float *v = i ? b : a;
        for (unsigned j = 0; j < 4; ++j) {
            p[i][j] = v[0]*m[j] + v[1]*m[4+j] + v[2]*m[8+j] + m[12+j];
            if (!isfinite(p[i][j])) return 0;
        }
    }
    /* Homogeneous D3D frustum clipping, including w > 0 and the near plane. */
    for (unsigned plane = 0; plane < 7; ++plane) {
        float d[2];
        for (unsigned i = 0; i < 2; ++i) {
            float *v = p[i];
            switch (plane) {
            case 0: d[i] = v[3] - 0.0001f; break;
            case 1: d[i] = v[2]; break;
            case 2: d[i] = v[3] - v[2]; break;
            case 3: d[i] = v[3] + v[0]; break;
            case 4: d[i] = v[3] - v[0]; break;
            case 5: d[i] = v[3] + v[1]; break;
            default: d[i] = v[3] - v[1]; break;
            }
        }
        if (d[0] < 0 && d[1] < 0) return 0;
        if ((d[0] < 0) != (d[1] < 0)) {
            unsigned i = d[0] < 0 ? 0 : 1;
            float t = d[0] / (d[0] - d[1]);
            for (unsigned j = 0; j < 4; ++j) p[i][j] = p[0][j] + t*(p[1][j]-p[0][j]);
        }
    }
    for (unsigned i = 0; i < 2; ++i) {
        out[i*2] = p[i][0] / p[i][3];
        out[i*2+1] = p[i][1] / p[i][3];
    }
    return 1;
}
