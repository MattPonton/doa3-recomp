/* netboot.c - netplay from boot (rollback.89): see netboot.h.
 *
 * rollback.106: inside a fight the frames do not wait: a missing input of
 * the other side is predicted (their last known one), and when the real one
 * differs the fight window (game/rollback_fight_window.c, net mode) rolls
 * the game back to that frame and plays it again with the real inputs.
 * Everywhere else, and when a fight cannot be rolled back, it is lockstep:
 *
 * A "poll" is a presented frame in which the game
 * reads its controllers; both games are identical, so they poll in the same
 * frames and count the same polls. At poll k each side reads its own Player
 * 1 and sends it as its input for poll k + delay; poll k waits until the
 * other side's input for k is in (polls below the delay read neutral). The
 * input packet repeats every input the other side has not acknowledged, so
 * a lost packet costs nothing but the next one.
 */
#include "netboot.h"
#include "../game/doa3_title.h"   /* rollback.482: DOA3_GAME_TITLE */
#include "netplay_session.h"     /* np_pad */
#include "join_code.h"           /* rollback.218: the host's code, for spectators */
#include "lobby.h"               /* rollback.220 */
#include "input/xinput_xbox.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)   /* mstcpip.h */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>                 /* rollback.233: ceilf */
#include <stddef.h>               /* rollback.251: offsetof */
#include "game/exe_path.h"
#include "game/video_settings.h"   /* doa3_settings_ini_path */

long d3d8_PresentHold(void);            /* d3d8_device.c */
void doa3_pump_messages(void);          /* main.c */
void *xbox_GetMemoryBase(void);
size_t xbox_GetMemorySize(void);
unsigned long long doa3_hash_bytes(const void *data, size_t bytes);
uint32_t netplay_build_stamp(void);
int netboot_save_replays(void);

#define NB_MAGIC        0x31424E44u     /* "DNB1" */
#define NB_RING         1024u           /* inputs kept (power of two) */
#define NB_MAX_DELAY    10
#define NB_SEND_MAX     64              /* inputs per packet at most */
#define NB_RESEND_MS    16
#define NB_STALL_MS     1000            /* "waiting" shown after this */
#define NB_TIMEOUT_MS   15000           /* the other game is gone */
#define NB_CONNECT_MS   45000
#define NB_HASH_EVERY   300u
#define NB_HASHES       16u
#define NB_PREDICT_MAX  5u              /* rollback.106: polls run ahead on predictions; rollback.111: 5, the
                                           frames to replay can be one more than the polls (replay limit 7) */

enum { NB_HELLO = 1, NB_INPUT, NB_HASH, NB_BYE, NB_PING, NB_PONG, NB_FINE, NB_FHASH, NB_LEFT };   /* rollback.232: NB_FHASH; rollback.383: NB_LEFT */

#pragma pack(push, 1)
typedef struct { uint32_t magic, token; uint8_t type, pad[3]; } nb_hdr;
/* rollback.99: a player's controller settings from their own DOA3SAVE.DAT */
typedef struct { uint8_t map[10], type, vib, analog, valid; } nb_pcfg;
typedef struct { uint32_t build; uint8_t host, delay, seen, subtype; uint32_t disc; nb_pcfg cfg; uint32_t key; } nb_hello;   /* rollback.196: key = the sender's player key */
/* rollback.251: up to four players. Every packet's header carries the
 * sender's slot (pad[0]: 0 the host, 1-3 the joiners, = their guest port).
 * The joiners talk to the host only; the host passes each joiner's inputs
 * on to the others. The hello carries the slot and, from the host once all
 * joiners are in, the roster (each slot's controller type, settings and
 * key): `all`. A joiner answers seen = 2 once it has the roster. */
typedef struct { nb_hello h; uint8_t slot, np, all, pad; uint8_t sub[4]; nb_pcfg cfg[4]; uint32_t key[4]; } nb_hello4;
/* NB_INPUT: the sender's contiguous input counts per slot (also the acks),
 * then blocks of one slot's inputs each */
typedef struct { uint32_t have[4]; int16_t lead10; uint8_t delay, cap, nblk, far4, farcap, limw; } nb_input;
/* 2.0.1.8: limw (was pad, always 0) = polls in the sender's last 300 that
 * waited because it had run NB_PREDICT_MAX polls ahead on guesses and the
 * other inputs had still not come; the other side's Auto raises its fight
 * delay on it (see s_fa_margin). Builds before it send 0. */   /* rollback.257: from the host, far4 = 1 + the longest round trip from the host to the other joiners / 4 ms (0 unknown), farcap = their lowest resimulation capacity (0xFF unknown) */   /* rollback.233: cap = frames the sender can resimulate in one frame (0xFF unknown); rollback.113: lead10 = the sender's raw lead x 10; rollback.190: delay = the sender's input delay now */
typedef struct { uint8_t slot; uint32_t first; uint16_t n; } nb_iblk;   /* + n x np_pad */
typedef struct { uint32_t frame; uint64_t all; uint32_t part[NB_HASHES]; } nb_hash;
/* rollback.232: the fight check's final hashes (poll, hash), newest last */
#define NB_FH_PER 8u
/* rollback.257: each entry also carries a checksum of every player's
 * confirmed inputs before the poll (in[slot]): a fight check that differs
 * then says whether the inputs did (a player's went wrong on the way) or
 * the games ran the same inputs differently */
typedef struct { uint32_t n; struct { uint32_t poll, h, in[4]; } e[NB_FH_PER]; } nb_fhash;
typedef struct { uint32_t t; } nb_ping;
/* rollback.123: the same check per 64 KB block, 256 blocks a packet */
#define NB_FINE_BLOCK   0x10000u
#define NB_FINE_N       2048u
#define NB_FINE_PER     256u
typedef struct { uint32_t frame; uint16_t first, count; uint32_t h[NB_FINE_PER]; } nb_fine;
#pragma pack(pop)

static int s_on, s_is_host, s_delay, s_gone, s_wsa;
/* rollback.190: the menus run in lockstep on s_delay_menu (Auto, from the
 * ping); the fights, where rollback covers late inputs, on s_delay_fight
 * (the player's Input delay setting). s_delay is the one in use. Inputs
 * are sent and kept by poll number, so a side's delay only decides how far
 * ahead its own input is scheduled: changing it never makes the two games
 * read different inputs. */
static int s_delay_menu, s_delay_fight, s_fight_delay_wanted;
static int s_peer_delay = -1;     /* rollback.192: from their input packets */
/* rollback.233: Auto for the fights. A side's input delay decides how much
 * the OTHER game has to resimulate: its inputs arrive the one-way trip
 * minus the delay late there, and that game runs those frames on guesses
 * and corrects them. rb231 session: Matt on 3, Gultigargar on 5, about 60
 * ms apart: Gultigargar's game predicted 80% of its fight frames and spent
 * 17-26 ms on each rollback, Matt's 5% at about 10 ms. So the fights' Auto
 * is the one-way trip in frames, rounded up, minus what the other game says
 * it can resimulate within a frame (s_peer_cap: 1 to 3 frames; 1 until it
 * has measured), never below 0. It moves by one frame at a time, at most
 * every 300 polls, and is set afresh when a fight starts. The menus keep
 * their own Auto (lockstep, from the ping). */
static int s_fight_auto;          /* the fights' delay is Auto */
static int s_my_cap = -1, s_peer_cap = -1;
static uint32_t s_fa_at, s_ma_at;
static int s_fa_prev_wanted;
/* 2.0.1.8: Auto's margin, frames added to the target above. The target
 * leaves the other game the trip minus up to 3 frames to cover by guessing,
 * but it can only run NB_PREDICT_MAX polls ahead; past that it waits, which
 * shows as a stutter (Matt and Gultigargar, co-op survival at ~100-135 ms:
 * Auto went down to 1, rollbacks of 4 frames on average and up to 7, and
 * frames of 60-110 ms with no load in the fight). When the other game
 * reports 2 or more waits at that limit in its last 300 polls, the margin
 * goes up a frame (at most 3; not again for 600 polls, so its next report
 * already covers the raise); after 6 reports in a row with none it comes
 * down a frame. It lasts for the session. */
static int s_fa_margin, s_fa_clean;
static uint32_t s_fa_margin_at;
static uint32_t ping_ms(void)     /* rollback.233: the ping's clock, finer than GetTickCount's 16 ms */
{
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (uint32_t)(c.QuadPart * 1000 / f.QuadPart);
}
static int s_coop;                /* rollback.156: a Co-Op session (the host's choice) */
/* rollback.234: the host's room type (lobby.h LOBBY_TYPE_*), -1 none. It
 * travels with the Co-Op flag (the byte's bits 1-3 = type + 1) to the
 * other game, the recordings and the spectators, since the Press Start
 * shortcut (menu_shortcut.c) changes what the menus do. */
static int s_room = -1, s_room_four;   /* rollback.236: s_room_four, bit 4 */
/* rollback.334: three players: the four-player session with slot 3 (guest
 * port 4) empty (the byte's bit 5 with bit 4). Nobody plays it: every game
 * gives it a neutral pad for every poll as it makes its own (its count
 * follows this game's), it is nobody's peer, its inputs are not sent, and
 * its guest port shows no controller (the game's own VS menus then ask
 * which side each of the three controllers takes). */
static unsigned s_vacant;
#define VACANT(k) ((s_vacant >> (k)) & 1u)
/* rollback.383: three or four players: a joiner who has left (its BYE, or
 * nothing from it for NB_TIMEOUT_MS) while the host and another joiner
 * remain. On the host only: from the poll its inputs ended at (all the host
 * had of them) the slot gets neutral pads, made as the host makes its own,
 * and they go on to the other joiners like any of its inputs, so every game
 * runs the same ones; it is nobody's peer from then. The host's leaving, or
 * the last joiner's, ends the session as before. */
static unsigned s_left;
#define LEFT(k) ((s_left >> (k)) & 1u)
static int s_d2;   /* rollback.401 (see coop_from_byte) */
static int s_pp3;  /* rollback.474: the session uses the DOA3++ costumes (coop bit 7) */
static uint8_t coop_byte(void) { return (uint8_t)((s_coop ? 1 : 0) | (s_room >= 0 ? ((s_room + 1) & 7) << 1 : 0) | (s_room_four ? 0x10 : 0) | (s_vacant ? 0x20 : 0) | (s_d2 ? 0x40 : 0) | (s_pp3 ? 0x80 : 0)); }
/* rollback.401: bit 6, the session uses the DOA2U costumes (every player had
 * them imported); it travels with the rest to the recordings and spectators */
static void coop_from_byte(uint8_t b) { s_coop = b & 1; s_room = (int)((b >> 1) & 7) - 1; s_room_four = (b & 0x10) != 0; s_vacant = (b & 0x30) == 0x30 ? 8u : 0u; s_d2 = (b & 0x40) != 0; s_pp3 = (b & 0x80) != 0; }
static SOCKET s_sock = INVALID_SOCKET;
static struct sockaddr_in s_peer;
static unsigned short s_local_port;
static uint32_t s_token;
static uint8_t s_sub[4] = { 0x01, 0x01, 0x01, 0x01 };   /* rollback.98: guest subtype of each port */
static nb_pcfg s_cfg[4];                 /* rollback.99: per guest port */
static uint32_t s_disc;                  /* rollback.97: xbox_path_disc_fingerprint */
extern uint32_t xbox_path_disc_fingerprint(void);
static char s_peer_str[64];

/* rollback.251: the players. s_np of them (2 or 4), this game is s_slot
 * (= its guest port: 0 the host, 1-3 the joiners). Each slot's inputs are
 * kept by poll; s_have[slot] of them are in, contiguous (this game's own:
 * produced). The peers: on the host, slots 1..s_np-1; on a joiner, slot 0
 * (the host), which also passes on the other joiners' inputs. */
#define NB_MAXP 4
static int      s_np = 2, s_slot;
static uint32_t s_polls;          /* polls done */
static np_pad   s_in[NB_MAXP][NB_RING];
static uint32_t s_have[NB_MAXP];
static uint8_t  s_in_got[NB_MAXP][NB_RING];
#define s_local   (s_in[s_slot])     /* this game's own inputs */
#define s_local_n (s_have[s_slot])
typedef struct {
    struct sockaddr_in a;
    int      on;
    DWORD    last_rx, ping_sent;
    uint32_t acked[NB_MAXP];      /* how far this peer has each slot's inputs */
    float    adv, raw_lead, rtt;  /* time sync (rollback.111/113) and round trip, with this peer */
    int      rtt_n, delay, cap;   /* its input delay and resimulation capacity (rollback.190/233) */
    int      limw;                /* 2.0.1.8: its waits at the prediction limit, last 300 polls */
    uint32_t their_latest;
    uint32_t key;
} nb_peer;
static nb_peer  s_pr[NB_MAXP];
static uint32_t s_keys[NB_MAXP];  /* each slot's player key (rollback.196) */
static int is_peer(int k) { return k >= 0 && k < s_np && k != s_slot && (s_slot == 0 || k == 0) && !VACANT(k) && !LEFT(k); }
/* polls every other slot's inputs are in for */
static uint32_t confirmed_n(void)
{
    uint32_t m = 0xFFFFFFFFu;
    int k;
    for (k = 0; k < s_np; k++) if (k != s_slot && !VACANT(k) && s_have[k] < m) m = s_have[k];
    return m == 0xFFFFFFFFu ? s_local_n : m;
}
static unsigned s_cur_frame = 0xFFFFFFFFu;
static np_pad   s_cur[NB_MAXP];   /* each guest port's input this frame */
/* 2.0.1.9: the high byte of each port's pad buttons, which no Xbox pad sets
 * (its digital buttons are the low 8 bits): CO-OP Tag Sparring's shared
 * Stagger Escape rides there (training_coop_pad_aux), so it is sent,
 * recorded, resimulated and checked with the rest of the pad. The game
 * never sees it (pad_for_game). s_aux is that byte as the game's last read
 * had it: the live pads, or a resimulation's from netboot_replay_begin until
 * netboot_rolled_back (or netboot_replay_cancel, back to s_aux_live). */
static uint8_t  s_aux[NB_MAXP], s_aux_live[NB_MAXP];
static void aux_from(const np_pad *p)
{
    int j;
    for (j = 0; j < NB_MAXP; j++) s_aux[j] = (uint8_t)(p[j].buttons >> 8);
}
static void pad_for_game(struct XBOX_INPUT_STATE *out, const np_pad *p)
{
    np_pad v = *p;
    v.buttons &= 0x00FFu;
    memset(out, 0, sizeof(XBOX_INPUT_STATE));
    memcpy((uint8_t *)out + 4, &v, sizeof v);
}
int netboot_pad_aux(int port) { return s_on && port >= 0 && port < NB_MAXP ? s_aux[port] : 0; }
static DWORD    s_last_rx, s_last_send;
static int      s_stalling;
static uint32_t s_max_wait_ms;
/* rollback.106: prediction (rollback.251: per slot) */
static int      s_predict_ok;     /* the fight window can roll back the frames from here */
static uint8_t  s_predicted[NB_MAXP][NB_RING];   /* the slot's input for the poll was a prediction not yet checked */
static np_pad   s_pred[NB_MAXP][NB_RING];        /* the value it used */
static uint32_t s_unchecked;      /* polls below this are checked (or never predicted) */
static unsigned s_rb_count, s_rb_frames, s_rb_max, s_rb_recent, s_rb_window, s_rb_last;
static unsigned long long s_predicted_polls;
static unsigned s_hash_skipped;
/* rollback.106: DOA3_NETPLAY_LAG_MS=n holds received packets back n ms (testing on one PC) */
static int      s_lag_ms = -1;
typedef struct { DWORD at; int n; struct sockaddr_in from; uint8_t buf[1500]; } nb_held;
#define NB_HELD 512u
static nb_held *s_held;
static unsigned s_held_head, s_held_n;
static unsigned long long s_waits;

/* desync check */
static nb_hash  s_mine[8], s_theirs[8];
static int      s_have_mine[8], s_have_theirs[8];
static int      s_desync;
static unsigned s_desync_frame;
/* rollback.145: what the players are told. Mixed aspect ratios leave many
 * drawing-only differences the whole-memory check sees (rb144 session:
 * fence stamps in D3D resources, screen-space and particle records, a 6th
 * camera slot's projection...), so the banner and the HUD's OUT OF SYNC
 * wait for a 64 KB block of the fighters' data (0x500000..0x5D0000: the
 * Player array, joints, fighter state; identical between 32:9 and 16:9
 * replays of the same session at every frame) to differ. The whole check
 * still runs and logs and writes its files as before. */
static int      s_game_desync;
static unsigned s_game_desync_frame;
/* rollback.232: the fight check. The whole-memory check above skips any
 * check whose 16 frames ran on a prediction: in the rb231 session
 * (Gultigargar on 5 frames of delay, Matt on 3) about 80% of Gultigargar's
 * fight frames were predicted, every check in every fight was skipped on
 * his side, and a tag battle round that went differently in the two games
 * (a K.O. only on Matt's side) was first seen 450 frames after it, in the
 * menus. This one hashes the game block (NB_GAME_LO..NB_GAME_HI) after
 * every NB_FH_EVERY-th poll of a fight window, on the native run and again
 * on every resimulation of that frame, and sends the hash once every poll
 * up to it is confirmed (s_unchecked): that is the frame as it finally
 * stands, whether its predictions were right or corrected. */
#define NB_FH_EVERY 10u
#define NB_FH_RING  64u
#define NB_FH_SIZE  (NB_GAME_HI - NB_GAME_LO)
static uint32_t s_fh_poll[NB_FH_RING], s_fh_h[NB_FH_RING];      /* mine */
static uint8_t  s_fh_final[NB_FH_RING], s_fh_done[NB_FH_RING];
static uint32_t s_fh_tpoll[NB_MAXP][NB_FH_RING], s_fh_th[NB_MAXP][NB_FH_RING];   /* theirs (rollback.251: each peer's) */
static uint8_t  s_fh_pdone[NB_MAXP][NB_FH_RING];
static unsigned char *s_fh_snap;                                  /* the block, as hashed, per slot */
static uint32_t s_fh_sendq[NB_FH_PER][2]; static unsigned s_fh_sendn;
static uint32_t s_fh_in[NB_FH_RING][4], s_fh_tin[NB_MAXP][NB_FH_RING][4];   /* rollback.257: input checksums, mine and theirs */
static uint32_t s_dig[4], s_dig_n, s_dig_at[NB_FH_RING][4];
static uint16_t s_resims[NB_RING];   /* rollback.261: times each poll was resimulated (fight-check lines show them) */      /* running, the polls they cover, at each multiple of NB_FH_EVERY */
static int      s_far_ms = -1, s_far_cap = -1;                    /* rollback.257: a joiner's: from the host */
static unsigned s_fh_ok, s_fh_bad;
/* rollback.328: differing checks in a row. A survival opponent's load can
 * leave the two games a few frames apart in how far it has unpacked (the
 * loader's counters 0x593248.. and its pointer list into the data, as at
 * poll 54600 in Matt and Gulti's session), then they agree again: only a
 * difference that lasts NB_FH_CONFIRM checks is out of sync. */
#define NB_FH_CONFIRM 3u
static unsigned s_fh_run, s_fh_logged, s_fh_run_frame;
static uint32_t s_fh_run_from, s_fh_run_last;
static int s_fine_game_run;
static uint32_t s_fh_last_ok;
static unsigned s_fh_frame[NB_FH_RING];
/* rollback.148: narrowed to 0x590000..0x5A0000 (the Player array at
 * 0x59CF58, the joints at 0x596AE0, round and fighter state). rb147 session,
 * DOATEC Hong Kong basement lab, frame 60000: 0x530000, 0x560000 and
 * 0x5A0000 differed by small amounts (chains of points 0x40 apart, like
 * hair or cloth strands, 0x538370.., 0x56CD08..; joint-like matrices at
 * 0x5A1A50..) together with the skinned vertex data in the heap
 * (0x304xxxx..0x30Cxxxx), while 0x590000 stayed identical: the soft-body
 * motion the drawing task (0x49790, 0x3B850..) runs for what it draws. A
 * real desync reaches 0x590000 at once (rb140: frame 34644). */
#define NB_GAME_LO 0x00590000u
#define NB_GAME_HI 0x005A0000u
static unsigned s_hash_ok;
static unsigned char *s_snap;     /* rollback.98: guest RAM at the last hash frame not yet matched */
/* rollback.248: the memory dumps of a live session (doa3_netplay_<side>_
 * frame*.bin / _blocks.bin / _slice*.bin / _heap.txt) only with
 * DOA3_NETPLAY_DUMPS=1: at different aspect ratios every check differs, so
 * each session wrote 128 MB dumps (1.2 GB in Matt's folder). The log lines
 * stay; a replay writes its own (DOA3_REPLAY_DUMP_FRAMES). */
static int nb_dumps(void)
{
    static int s_v = -1;
    if (s_v < 0) { const char *e = getenv("DOA3_NETPLAY_DUMPS"); s_v = e && e[0] == '1'; }
    return s_v;
}
static unsigned s_snap_frame;
static int s_snap_on = -1;        /* with Logging on */
static unsigned s_slice_dumps;     /* rollback.119 */
static unsigned s_dump_at;        /* rollback.93: whole-RAM dump frame after the first desync */

static float    s_rtt;            /* rollback.95: round trip, averaged (ms) */
/* rollback.111: time sync. How far this side runs ahead of the other in
 * polls (their polls from their latest input index, plus half the round
 * trip); the side ahead waits a little each poll so that neither runs on
 * predictions all the time while the other never needs them. */
static float    s_adv;
static float    s_raw_lead;       /* rollback.113 */
static double   s_adv_sum; static unsigned s_adv_n, s_slowed;
static int      s_rtt_n;
static DWORD    s_ping_sent;
static uint32_t s_wait_recent;    /* polls that waited in the last 300 */
/* 2.0.1.8: of those, the ones at the prediction limit (predictions on, and
 * NB_PREDICT_MAX polls already run on guesses): the other side's inputs come
 * later than its delay and this side can cover. s_peer_limw: the most any
 * peer reported. */
static uint32_t s_limit_recent, s_limit_window;
static unsigned long long s_limit_waits;
static int      s_peer_limw;
static void poll_summary(void);   /* 2.0.1.8 */
static uint32_t s_wait_window, s_wait_window_polls;
static char     s_banner[200];
static DWORD    s_banner_until;

/* rollback.251: the peers taken together. The game ahead of any peer slows
 * (the largest lead); the fights' Auto delay uses the longest round trip
 * and the smallest resimulation capacity */
static void peers_sum(void)
{
    int k, first = 1;
    float rtt = -1.0f;
    for (k = 0; k < s_np; k++) {
        const nb_peer *pr = &s_pr[k];
        if (!is_peer(k)) continue;
        if (first || pr->adv > s_adv) s_adv = pr->adv;
        if (first || pr->raw_lead > s_raw_lead) s_raw_lead = pr->raw_lead;
        if (pr->rtt_n && pr->rtt > rtt) rtt = pr->rtt;   /* rollback.253: taken afresh (rb251 kept the highest ever) */
        if (first || pr->delay > s_peer_delay) s_peer_delay = pr->delay;
        if (first || (pr->cap >= 0 && (s_peer_cap < 0 || pr->cap < s_peer_cap))) s_peer_cap = pr->cap;
        if (first || pr->limw > s_peer_limw) s_peer_limw = pr->limw;
        first = 0;
    }
    if (rtt >= 0.0f) s_rtt = rtt;
    for (k = 0, s_rtt_n = 1; k < s_np; k++) if (is_peer(k) && !s_pr[k].rtt_n) s_rtt_n = 0;
}
/* Signed 32-bit tick difference: DWORD is uint32_t on both Windows and Linux,
 * while (long) is 64-bit on LP64 Linux and zero-extends uint32_t wraparound. */
static int32_t tick_diff(DWORD a, DWORD b) { return (int32_t)(a - b); }

/* the peer heard from longest ago */
static DWORD oldest_rx(void)
{
    DWORD now = GetTickCount(), worst = now;
    int k;
    for (k = 0; k < s_np; k++)
        if (is_peer(k) && tick_diff(now, s_pr[k].last_rx) > tick_diff(now, worst)) worst = s_pr[k].last_rx;
    return worst;
}

/* ── helpers ─────────────────────────────────────────────────────────── */

/* rollback.131: session recording and offline resimulation. Each side
 * writes the inputs of both players, poll by poll as they are confirmed,
 * with the session's controller types and settings
 * (doa3_netplay_<side>_inputs.bin, with logging on). DOA3_NETPLAY_REPLAY=
 * <file> runs the same session from boot without a network: netplay's
 * profile, the inputs from the file. The game then repeats it frame for
 * frame, at whatever aspect ratio this PC is set to, so the session can be
 * run twice (say 16:9 and 32:9) and compared. DOA3_REPLAY_BLOCKS=N writes
 * every N frames the memory check's 64 KB block hashes
 * (doa3_replay_blocks.bin: frame, then 2048 hashes). */
#pragma pack(push, 1)
typedef struct { uint32_t magic, version, build; uint8_t delay, sub[2], coop; nb_pcfg cfg[2]; } nb_rec_hdr;   /* rollback.156: coop (was pad, 0) */
/* rollback.246: version 2 follows the header with the players' names
 * (from the lobby, as each game had it set); the room type is the coop
 * byte's bits 1-3 (rollback.234) */
typedef struct { char name[2][24]; } nb_rec_names;
/* rollback.251: version 3 follows the names with players 3 and 4 (zeros in a
 * two-player session), and has s_np pads a poll (four with the coop byte's
 * bit 4) */
typedef struct { uint8_t sub[2]; nb_pcfg cfg[2]; char name[2][24]; uint32_t key[2]; } nb_rec_more;
/* 2.0.0: version 4 follows that with the game version it was played on
 * (DOA3_VERSION_* + 1; 0 unknown), so a replay plays on its own version */
typedef struct { uint8_t game, pad[3]; } nb_rec_game;
#pragma pack(pop)
#define NB_REC_MAGIC 0x31524E44u    /* "DNR1" */
extern int doa3_version_running(void);
static void rec_write_game(FILE *f)
{
    nb_rec_game g;
    memset(&g, 0, sizeof g);
    g.game = (uint8_t)(doa3_version_running() + 1);
    fwrite(&g, sizeof g, 1, f);
}
/* 2.0.0: the game version a recording was played on, -1 if it does not say;
 * recordings from before version 4 were all made on JAPAN (Matt) */
static int rec_game(FILE *f, const nb_rec_hdr *h)
{
    nb_rec_game g;
    if (h->version < 4) return 0;   /* DOA3_VERSION_JAPAN (game/doa3pp.h) */
    if (fseek(f, (long)(sizeof(nb_rec_hdr) + sizeof(nb_rec_names) + sizeof(nb_rec_more)), SEEK_SET) != 0) return -1;
    if (fread(&g, sizeof g, 1, f) != 1 || g.game == 0 || g.game > 3) return -1;
    return g.game - 1;
}
static FILE *s_rec;
static uint32_t s_rec_n;
/* rollback.196: a netplay session is saved to Replays\ next to the
 * exe: "<UTC start>_<frames>_<P1 key>_<P2 key>.bin", written as ".part"
 * (no frame count) while the session runs and renamed when it ends; a
 * ".part" left by a crash is renamed the next time the list is read. */
static char s_rec_dir[MAX_PATH], s_rec_stamp[20];
static char s_names[NB_MAXP][24];   /* rollback.246: each player's ("names <hex> <hex> [<hex> <hex>]" on the command line) */
/* rollback.354: the other players for the log: names and player keys,
 * never addresses (logs get shared, and an address locates someone) */
static const char *log_others(char *buf, int cap)
{
    int k, at = 0;
    buf[0] = 0;
    for (k = 0; k < s_np && at < cap - 1; k++) {
        char one[48];
        if (k == s_slot || VACANT(k)) continue;
        if (s_names[k][0] && s_keys[k]) _snprintf(one, sizeof one - 1, "%s (%08X)", s_names[k], s_keys[k]);
        else if (s_names[k][0]) _snprintf(one, sizeof one - 1, "%s", s_names[k]);
        else if (s_keys[k]) _snprintf(one, sizeof one - 1, "player %d (%08X)", k + 1, s_keys[k]);
        else _snprintf(one, sizeof one - 1, "player %d", k + 1);
        one[sizeof one - 1] = 0;
        at += _snprintf(buf + at, cap - 1 - at, "%s%s", at ? ", " : "", one);
        if (at < 0 || at > cap - 1) at = cap - 1;
    }
    buf[cap - 1] = 0;
    if (!buf[0]) _snprintf(buf, cap - 1, "the other game");
    return buf;
}
static uint32_t s_my_key, s_peer_key;
static int s_replay;
static FILE *s_rp_in;
static unsigned s_rp_blocks_every;
static uint32_t s_rp_wrong_at = 0xFFFFFFFFu;   /* rollback.265: a replay's poll run on a stale guess, not corrected yet */
static unsigned s_rp_wrong_n;
static FILE *s_rp_blocks;

static void banner(const char *text, DWORD ms)
{
    strncpy(s_banner, text, sizeof s_banner - 1);
    s_banner[sizeof s_banner - 1] = 0;
    s_banner_until = ms ? GetTickCount() + ms : 0;
}

/* rollback.250: what each variable was before the netplay profile set it,
 * put back before a restart: the profile (DOA3_NETPLAY_PROFILE, DOA3_DET_BOOT
 * and the rest) is inherited by the new process, so a game restarted
 * offline after a session kept the session's fresh E: (HDD\NETPLAY) and its
 * fixed dip switches */
static struct { char name[40]; char value[128]; int had; } s_env_was[12];
static int s_env_n;
static void put_env(const char *name, const char *value)
{
    char line[160];
    int i;
    for (i = 0; i < s_env_n && strcmp(s_env_was[i].name, name) != 0; i++) {}
    if (i == s_env_n && s_env_n < (int)(sizeof s_env_was / sizeof s_env_was[0])) {
        DWORD r;
        _snprintf(s_env_was[i].name, sizeof s_env_was[i].name - 1, "%s", name);
        r = GetEnvironmentVariableA(name, s_env_was[i].value, sizeof s_env_was[i].value);
        s_env_was[i].had = r > 0 && r < sizeof s_env_was[i].value;
        s_env_n++;
    }
    SetEnvironmentVariableA(name, value);
    _snprintf(line, sizeof line - 1, "%s=%s", name, value);
    line[sizeof line - 1] = 0;
    _putenv(line);
}

/* rollback.251: to one peer (by slot), or to every peer */
static void send_to(int k, uint8_t type, const void *body, unsigned len)
{
    uint8_t buf[1400];
    nb_hdr h;
    if (s_sock == INVALID_SOCKET || sizeof h + len > sizeof buf || k < 0 || k >= NB_MAXP || !s_pr[k].a.sin_port) return;
    h.magic = NB_MAGIC; h.token = s_token; h.type = type; h.pad[0] = (uint8_t)s_slot; h.pad[1] = h.pad[2] = 0;
    memcpy(buf, &h, sizeof h);
    if (len) memcpy(buf + sizeof h, body, len);
    sendto(s_sock, (const char *)buf, (int)(sizeof h + len), 0, (const struct sockaddr *)&s_pr[k].a, sizeof s_pr[k].a);
}
static void send_pkt(uint8_t type, const void *body, unsigned len)
{
    int k;
    for (k = 0; k < s_np; k++) if (is_peer(k)) send_to(k, type, body, len);
}

/* rollback.383: the left players' neutral pads, as far as this game's own */
static void left_fill(void)
{
    int j;
    if (!s_left) return;
    for (j = 0; j < s_np; j++)
        if (LEFT(j))
            while (s_have[j] < s_have[s_slot]) { memset(&s_in[j][s_have[j] & (NB_RING - 1)], 0, sizeof(np_pad)); s_have[j]++; }
}
/* rollback.383: joiner j has gone. The host of three or four players with
 * another joiner still there carries on without it (1); otherwise the
 * session ends (0) */
/* rollback.484 (Matt): "Player 3 (Name) has left." -- the name tells the
 * others who it was, not just the slot (names come from the restart line,
 * already printable; an empty one leaves the parentheses out) */
static void left_text(char *t, size_t cap, int slot)
{
    if (slot >= 0 && slot < NB_MAXP && s_names[slot][0])
        _snprintf(t, cap - 1, "Player %d (%s) has left.", slot + 1, s_names[slot]);
    else
        _snprintf(t, cap - 1, "Player %d has left.", slot + 1);
    t[cap - 1] = 0;
}
static int player_left(int j, const char *how);
/* rollback.383: the joiners not heard from in NB_TIMEOUT_MS, carried on
 * without where they can be (1: all of them were) */
static int left_timed_out(void)
{
    DWORD now = GetTickCount();
    int k, any = 0;
    for (k = 1; k < s_np; k++)
        if (is_peer(k) && tick_diff(now, s_pr[k].last_rx) > (int32_t)NB_TIMEOUT_MS) {
            if (!player_left(k, "lost the connection")) return 0;
            any = 1;
        }
    return any;
}
static int player_left(int j, const char *how)
{
    int k, others = 0;
    uint8_t body[8];
    char t[160];
    if (s_slot != 0 || s_np <= 2 || j <= 0 || j >= s_np || VACANT(j) || LEFT(j)) return 0;
    for (k = 1; k < s_np; k++) if (k != j && !VACANT(k) && !LEFT(k)) others++;
    if (!others) return 0;
    s_left |= 1u << j;
    memset(s_in_got[j], 0, sizeof s_in_got[j]);
    fprintf(stderr, "[NETBOOT] player %d %s at poll %u: their inputs end at poll %u, neutral from there; the session goes on\n",
            j + 1, how, s_polls, s_have[j]);
    fflush(stderr);
    body[0] = (uint8_t)j; body[1] = 0; body[2] = body[3] = 0;
    memcpy(body + 4, &s_have[j], 4);
    for (k = 0; k < 3; k++) send_pkt(NB_LEFT, body, sizeof body);
    left_fill();
    left_text(t, sizeof t, j);   /* rollback.484 */
    banner(t, 8000);
    return 1;
}

/* rollback.251: each peer gets what it lacks of the slots this game passes
 * to it (a joiner: its own; the host: every slot but the peer's), and the
 * counts this game has (its acks) */
static void send_inputs_to(int k)
{
    uint8_t buf[1300];
    nb_input in;
    nb_peer *pr = &s_pr[k];
    unsigned len = sizeof in, per;
    int s, nslots = 0;
    memset(&in, 0, sizeof in);
    for (s = 0; s < s_np; s++) in.have[s] = s_have[s];
    in.delay = (uint8_t)s_delay;
    in.cap = s_my_cap < 0 ? 0xFF : (uint8_t)s_my_cap;   /* rollback.233 */
    in.limw = (uint8_t)(s_limit_recent > 254u ? 254u : s_limit_recent);   /* 2.0.1.8 */
    {   float l = pr->raw_lead * 10.0f; if (l > 32000.0f) l = 32000.0f; if (l < -32000.0f) l = -32000.0f; in.lead10 = (int16_t)l; }
    in.farcap = 0xFF;
    if (s_slot == 0 && s_np > 2) {   /* rollback.257: the hop on from the host, for this joiner's Auto */
        float longest = -1.0f;   /* rollback.259: not "far", a macro in the Windows headers */
        int j, c = -1;
        for (j = 1; j < s_np; j++) {
            if (j == k || !is_peer(j)) continue;
            if (s_pr[j].rtt_n && s_pr[j].rtt > longest) longest = s_pr[j].rtt;
            if (s_pr[j].cap >= 0 && (c < 0 || s_pr[j].cap < c)) c = s_pr[j].cap;
        }
        if (longest >= 0.0f) { int v = 1 + (int)(longest / 4.0f + 0.5f); in.far4 = (uint8_t)(v > 255 ? 255 : v); }
        if (c >= 0) in.farcap = (uint8_t)(c > 254 ? 254 : c);
    }
    for (s = 0; s < s_np; s++) if (s != k && (s_slot == 0 || s == s_slot) && !VACANT(s)) nslots++;
    per = nslots ? (unsigned)((sizeof buf - sizeof in) / nslots - sizeof(nb_iblk)) / (unsigned)sizeof(np_pad) : 0;
    if (per > NB_SEND_MAX) per = NB_SEND_MAX;
    for (s = 0; s < s_np; s++) {
        nb_iblk b;
        uint32_t first, n, i;
        if (s == k || (s_slot != 0 && s != s_slot) || VACANT(s)) continue;   /* rollback.334: every game makes the empty slot's */
        first = pr->acked[s];
        if (first >= s_have[s]) continue;
        if (s_have[s] - first > NB_RING / 2) first = s_have[s] - NB_RING / 2;
        n = s_have[s] - first;
        if (n > per) n = per;
        b.slot = (uint8_t)s; b.first = first; b.n = (uint16_t)n;
        memcpy(buf + len, &b, sizeof b); len += sizeof b;
        for (i = 0; i < n; i++) { memcpy(buf + len, &s_in[s][(first + i) & (NB_RING - 1)], sizeof(np_pad)); len += sizeof(np_pad); }
        in.nblk++;
    }
    memcpy(buf, &in, sizeof in);
    send_to(k, NB_INPUT, buf, len);
}
static void send_inputs(void)
{
    int k;
    for (k = 0; k < s_np; k++) if (is_peer(k)) send_inputs_to(k);
    s_last_send = GetTickCount();
}

static void log_flush(void);
/* rollback.257: the input checksums, poll by poll as every player's is in */
static uint32_t confirmed_n(void);
static void dig_advance(void)
{
    while (s_dig_n < s_local_n && s_dig_n < confirmed_n() && s_dig_n + NB_RING > s_local_n) {
        int k;
        for (k = 0; k < s_np; k++) {
            const uint8_t *b = (const uint8_t *)&s_in[k][s_dig_n & (NB_RING - 1)];
            unsigned i;
            for (i = 0; i < sizeof(np_pad); i++) s_dig[k] = (s_dig[k] ^ b[i]) * 16777619u;
        }
        s_dig_n++;
        if (s_dig_n % NB_FH_EVERY == 0) memcpy(s_dig_at[(s_dig_n / NB_FH_EVERY) % NB_FH_RING], s_dig, sizeof s_dig);
    }
}
static void rec_flush(void)
{
    dig_advance();
    log_flush();   /* rollback.218 */
    if (!s_rec) return;
    while (s_rec_n < s_local_n && s_rec_n < confirmed_n() && s_rec_n + NB_RING > s_local_n) {
        np_pad p[NB_MAXP];   /* rollback.251: s_np pads a poll */
        int k;
        for (k = 0; k < s_np; k++) p[k] = s_in[k][s_rec_n & (NB_RING - 1)];
        fwrite(p, sizeof(np_pad), (size_t)s_np, s_rec);
        s_rec_n++;
        if (s_rec_n % 600u == 0) fflush(s_rec);
    }
}

/* rollback.196: Replays\ next to the exe, created if needed */
static int rec_dir(void)
{
    if (!s_rec_dir[0]) {
        doa3_exe_file_ansi("Replays\\", s_rec_dir, sizeof s_rec_dir);
        if (!s_rec_dir[0]) return 0;
    }
    CreateDirectoryA(s_rec_dir, NULL);
    return (GetFileAttributesA(s_rec_dir) & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
           GetFileAttributesA(s_rec_dir) != INVALID_FILE_ATTRIBUTES;
}

/* "<stamp>_<p1>_<p2>.part" -> "<stamp>_<frames>_<p1>_<p2>.bin" */
static void rec_rename(const char *part, uint32_t frames)
{
    char from[MAX_PATH], to[MAX_PATH], stamp[20];
    unsigned p1, p2;
    const char *base = strrchr(part, '\\');
    base = base ? base + 1 : part;
    if (sscanf(base, "%15[0-9-]_%8X_%8X.part", stamp, &p1, &p2) != 3) return;
    _snprintf(from, sizeof from - 1, "%s%s", s_rec_dir, base); from[sizeof from - 1] = 0;
    _snprintf(to, sizeof to - 1, "%s%s_%u_%08X_%08X.bin", s_rec_dir, stamp, frames, p1, p2); to[sizeof to - 1] = 0;
    if (MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING))
        fprintf(stderr, "[NETBOOT] session saved as %s\n", to);
}

static void rec_finish(void)
{
    char part[MAX_PATH];
    if (!s_rec) return;
    rec_flush();
    fclose(s_rec);
    s_rec = NULL;
    _snprintf(part, sizeof part - 1, "%s_%08X_%08X.part", s_rec_stamp, s_keys[0], s_keys[1]);   /* rollback.251 */
    part[sizeof part - 1] = 0;
    rec_rename(part, s_rec_n);
    fflush(stderr);
}

/* ── rollback.218: spectators ─────────────────────────────────────────
 * The host keeps every confirmed input pair of the session (s_log) and
 * sends it to up to NB_SPEC_MAX spectators, who may come at any time with
 * the host's code (Esc > Online in the host's game; Online > Watch with
 * copied code). A spectator's game boots like a replay and plays the
 * session from its start, downloading the pairs as fast as they come;
 * holding Space runs it unpaced and muted (rollback.219: the spectator's
 * choice, not automatic), and at the live end it stays NB_SPEC_LAG polls
 * behind the host's latest, so it never waits on the network in the middle
 * of a fight. When the session ends, or the host's game stops answering,
 * it still plays everything downloaded. Its own packets go only to the
 * host and carry no token: a separate magic, and nothing a spectator sends
 * reaches the game. The messages are simple on purpose (a header, then
 * "pairs from poll N on"), so a relay server could send the same later.
 * Network data is untrusted: every length is checked and a spectator can
 * only ask for what the host already has. */
#define NB_SMAGIC      0x31534E44u   /* "DNS1" */
#define NB_SPEC_MAX    8
#define NB_SPEC_PER    32u           /* pairs per packet (36 bytes each) */
#define NB_SPEC_WINDOW (16u * NB_SPEC_PER)   /* pairs in flight per spectator */
#define NB_SPEC_LAG    180u          /* polls the spectator stays behind (3 s) */
#define NB_LOG_MAX     (1u << 21)    /* pairs kept (9.7 hours at 60 a second) */
enum { SP_HELLO = 1, SP_WELCOME, SP_INPUTS, SP_REJECT, SP_BYE, SP_PUNCH };   /* rollback.220: PUNCH */
enum { SP_REJ_FULL = 1, SP_REJ_BUILD, SP_REJ_DISC, SP_REJ_NOTHOST, SP_REJ_TOKEN };
#pragma pack(push, 1)
typedef struct { uint32_t magic; uint8_t type, pad[3]; } sp_hdr;
typedef struct { uint32_t build, disc, have, token; } sp_hello;     /* spectator -> host; also its ack. rollback.220: token */
typedef struct { uint32_t build, total; uint8_t sub[2], coop, ended; nb_pcfg cfg[2];
                 uint8_t sub2[2]; nb_pcfg cfg2[2];
                 char names[4][13]; } sp_welcome;   /* 122 bytes: fits the lobby server's 128-byte RHEAD limit */
typedef struct { uint32_t first, total; uint16_t n; uint8_t ended, pad; } sp_inputs;   /* + n x 2 np_pad */
typedef struct { uint8_t why; } sp_reject;
#pragma pack(pop)
typedef struct { np_pad p[2]; } nb_pair;
typedef struct { struct sockaddr_in a; DWORD last_rx, last_tx, last_new, last_welcome; uint32_t have, sent; int on; } nb_spec;
static nb_pair *s_log;                  /* host: the session's pairs; spectator: those received */
static uint32_t s_log_n, s_log_cap;
static nb_spec  s_specs[NB_SPEC_MAX];
static int      s_spec;                  /* this game is a spectator */
static int      s_spec_ok;               /* its welcome came */
static uint32_t s_spec_total;            /* the host's latest count, as last heard */
static int      s_spec_ended;            /* the session is over: play what came, then stop */
static int      s_spec_ff;               /* fast forward (Space held) */
static int      s_spec_lost;             /* the host stopped answering */
static DWORD    s_spec_ack_t;
static uint32_t s_spec_ack_n;
static join_endpoint s_spec_cand[JOIN_CODE_MAX_EP];
static int      s_spec_ncand;
static char     s_spec_code[JOIN_CODE_LEN];   /* host: its code, from the offline game */
/* rollback.220: the session secret (from the code: the host's own, or the
 * one a spectator was given) and the lobby room the restarted host keeps */
static uint32_t s_sess_token;
static int      s_lb_on, s_lb_priv, s_lb_pin, s_lb_specs = -1;
static int      s_lb_type, s_lb_players = 2;   /* rollback.226 */
static uint32_t s_spec_relay;            /* rollback.221: a spectator watching from the lobby's relay */
static int      s_lb_head_set;
static struct { struct sockaddr_in a[2]; int n; DWORD until, last; } s_punch[NB_SPEC_MAX];
extern volatile long g_ds_mute;
void ds_det_reanchor(void);

/* rollback.251: the log's unit stays a pair (36 bytes: the spectator
 * packets and the lobby's relay carry pairs); a four-player poll is two
 * pairs, ports 0-1 then 2-3 */
#define NB_UNITS ((uint32_t)(s_np / 2))
static int log_add(const np_pad *a, const np_pad *b)
{
    if (s_log_n >= s_log_cap) {
        uint32_t cap = s_log_cap ? s_log_cap * 2u : 65536u;
        nb_pair *n;
        if (s_log_cap >= NB_LOG_MAX) return 0;
        if (cap > NB_LOG_MAX) cap = NB_LOG_MAX;
        n = (nb_pair *)realloc(s_log, (size_t)cap * sizeof *n);
        if (!n) return 0;
        s_log = n; s_log_cap = cap;
    }
    s_log[s_log_n].p[0] = *a; s_log[s_log_n].p[1] = *b;
    s_log_n++;
    return 1;
}

/* host: the pairs both sides have confirmed, as rec_flush writes them */
static void log_flush(void)
{
    uint32_t k;
    if (!s_is_host || s_replay) return;
    while ((k = s_log_n / NB_UNITS) < s_local_n && k < confirmed_n() && k + NB_RING > s_local_n) {
        uint32_t r = k & (NB_RING - 1);
        if (!log_add(&s_in[0][r], &s_in[1][r])) break;
        if (s_np == 4 && !log_add(&s_in[2][r], &s_in[3][r])) { s_log_n--; break; }
    }
}

static void sp_send(const struct sockaddr_in *to, uint8_t type, const void *body, unsigned len)
{
    uint8_t buf[1400];
    sp_hdr h;
    if (s_sock == INVALID_SOCKET || sizeof h + len > sizeof buf) return;
    h.magic = NB_SMAGIC; h.type = type; h.pad[0] = h.pad[1] = h.pad[2] = 0;
    memcpy(buf, &h, sizeof h);
    if (len) memcpy(buf + sizeof h, body, len);
    sendto(s_sock, (const char *)buf, (int)(sizeof h + len), 0, (const struct sockaddr *)to, sizeof *to);
}

static int same_addr(const struct sockaddr_in *a, const struct sockaddr_in *b)
{
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

static void spec_fill_names(sp_welcome *w)
{
    int k;
    for (k = 0; k < NB_MAXP; k++) {
        size_t n = strnlen(s_names[k], sizeof w->names[k] - 1);
        memcpy(w->names[k], s_names[k], n);
        w->names[k][n] = 0;
    }
}

static void spec_welcome(nb_spec *sp)
{
    sp_welcome w;
    memset(&w, 0, sizeof w);
    w.build = netplay_build_stamp(); w.total = s_log_n;
    w.sub[0] = s_sub[0]; w.sub[1] = s_sub[1]; w.coop = coop_byte(); w.ended = (uint8_t)(s_gone != 0);
    w.cfg[0] = s_cfg[0]; w.cfg[1] = s_cfg[1];
    w.sub2[0] = s_sub[2]; w.sub2[1] = s_sub[3]; w.cfg2[0] = s_cfg[2]; w.cfg2[1] = s_cfg[3];
    spec_fill_names(&w);
    sp_send(&sp->a, SP_WELCOME, &w, sizeof w);
}

static void spec_send_inputs(nb_spec *sp, uint32_t first, uint32_t n)
{
    uint8_t buf[sizeof(sp_inputs) + NB_SPEC_PER * sizeof(nb_pair)];
    sp_inputs in;
    if (n > NB_SPEC_PER) n = NB_SPEC_PER;
    if (first > s_log_n) first = s_log_n;
    if (first + n > s_log_n) n = s_log_n - first;
    in.first = first; in.total = s_log_n; in.n = (uint16_t)n; in.ended = (uint8_t)(s_gone != 0); in.pad = 0;
    memcpy(buf, &in, sizeof in);
    if (n) memcpy(buf + sizeof in, &s_log[first], n * sizeof(nb_pair));
    sp_send(&sp->a, SP_INPUTS, buf, (unsigned)(sizeof in + n * sizeof(nb_pair)));
    sp->last_tx = GetTickCount();
}

/* host: a spectator's packet */
static void spec_host_handle(uint8_t type, const uint8_t *buf, int n, const struct sockaddr_in *from)
{
    nb_spec *sp = NULL, *fresh = NULL;
    int i;
    for (i = 0; i < NB_SPEC_MAX; i++) {
        if (s_specs[i].on && same_addr(&s_specs[i].a, from)) sp = &s_specs[i];
        else if (!s_specs[i].on && !fresh) fresh = &s_specs[i];
    }
    if (type == SP_BYE) {
        if (sp) {
            sp->on = 0;
            fprintf(stderr, "[NETBOOT] spectator %d left\n", (int)(sp - s_specs) + 1);   /* rollback.354: not the address */
            fflush(stderr);
        }
        return;
    }
    if (type != SP_HELLO || n < (int)sizeof(sp_hello)) return;
    {
        sp_hello h;
        memcpy(&h, buf, sizeof h);
        if (!sp) {
            sp_reject r;
            nb_spec tmp;
            memset(&tmp, 0, sizeof tmp); tmp.a = *from;
            r.why = !s_is_host ? SP_REJ_NOTHOST : h.build != netplay_build_stamp() ? SP_REJ_BUILD :
                    h.disc != s_disc ? SP_REJ_DISC :
                    (s_sess_token && (h.token & 0xFFFFFFu) != s_sess_token) ? SP_REJ_TOKEN :
                    !fresh ? SP_REJ_FULL : 0;
            if (r.why) { sp_send(&tmp.a, SP_REJECT, &r, sizeof r); return; }
            memset(fresh, 0, sizeof *fresh);
            fresh->a = *from; fresh->on = 1;
            fresh->last_new = GetTickCount();
            sp = fresh;
            fprintf(stderr, "[NETBOOT] spectator %d joins at poll %u (%u pairs to send)\n",   /* rollback.354 */
                    (int)(sp - s_specs) + 1, s_polls, s_log_n);
            fflush(stderr);
            /* 2.0.1.43 (Matt): no notice ("A spectator joined") */
        }
        sp->last_rx = GetTickCount();
        if (!sp->last_welcome || (h.have == 0 && sp->last_rx - sp->last_welcome >= 250)) {
            spec_welcome(sp);   /* until its first pairs show it came */
            sp->last_welcome = sp->last_rx ? sp->last_rx : 1;
        }
        if (h.have > sp->have && h.have <= s_log_n) { sp->have = h.have; sp->last_new = sp->last_rx; }
        if (sp->sent < sp->have) sp->sent = sp->have;
    }
}

/* host: sends each spectator what it lacks, a window at a time */
static void spec_service(void)
{
    DWORD now = GetTickCount();
    int i;
    if (!s_is_host || s_replay) return;
    log_flush();
    if (s_lb_on) {   /* rollback.220: the lobby room, and spectators it sends */
        lobby_intro in;
        int c = 0;
        lobby_pump();
        if (!s_lb_head_set) {   /* rollback.221: the relay's header: this session's welcome */
            sp_welcome w;
            memset(&w, 0, sizeof w);
            w.build = netplay_build_stamp();
            w.sub[0] = s_sub[0]; w.sub[1] = s_sub[1]; w.coop = coop_byte();
            w.cfg[0] = s_cfg[0]; w.cfg[1] = s_cfg[1];
            w.sub2[0] = s_sub[2]; w.sub2[1] = s_sub[3]; w.cfg2[0] = s_cfg[2]; w.cfg2[1] = s_cfg[3];
            spec_fill_names(&w);
            lobby_relay_header(&w, (int)sizeof w);   /* 122 bytes: fits the server's 128-byte RHEAD limit */
            s_lb_head_set = 1;
        }
        lobby_relay_feed(s_log, s_log_n, s_gone != 0);
        for (i = 0; i < NB_SPEC_MAX; i++) c += s_specs[i].on;
        if (c != s_lb_specs) { s_lb_specs = c; lobby_host(2, c, s_lb_priv, s_lb_pin, s_sess_token); }
        {   int k, in = 0;   /* 2.0.1.24: the players still in (the room list's PLAYERS) */
            for (k = 0; k < s_np && k < 4; k++) if (k == s_slot || (!VACANT(k) && !LEFT(k))) in++;
            lobby_set_players_in(in);   /* sent when it changes */
        }
        if (lobby_take_intro(&in) && in.role == 0 && in.mode == LOBBY_WATCH) {
            for (i = 0; i < NB_SPEC_MAX && s_punch[i].until && tick_diff(s_punch[i].until, now) > 0; i++) {}
            if (i < NB_SPEC_MAX) {
                memset(&s_punch[i], 0, sizeof s_punch[i]);
                s_punch[i].a[0].sin_family = AF_INET;
                memcpy(&s_punch[i].a[0].sin_addr, in.pub_ip, 4);
                s_punch[i].a[0].sin_port = htons(in.pub_port);
                s_punch[i].n = 1;
                if (in.lan_port && (in.lan_ip[0] | in.lan_ip[1] | in.lan_ip[2] | in.lan_ip[3])) {
                    s_punch[i].a[1].sin_family = AF_INET;
                    memcpy(&s_punch[i].a[1].sin_addr, in.lan_ip, 4);
                    s_punch[i].a[1].sin_port = htons(in.lan_port);
                    s_punch[i].n = 2;
                }
                s_punch[i].until = now + 10000;
                fprintf(stderr, "[NETBOOT] the lobby sends a spectator (%s)\n", in.name[0] ? in.name : "unnamed");
                fflush(stderr);
            }
        }
        for (i = 0; i < NB_SPEC_MAX; i++)   /* open our router to the spectator's addresses */
            if (s_punch[i].until && tick_diff(s_punch[i].until, now) > 0 && now - s_punch[i].last >= 200) {
                int k;
                for (k = 0; k < s_punch[i].n; k++) sp_send(&s_punch[i].a[k], SP_PUNCH, NULL, 0);
                s_punch[i].last = now;
            }
    }
    for (i = 0; i < NB_SPEC_MAX; i++) {
        nb_spec *sp = &s_specs[i];
        int k;
        if (!sp->on) continue;
        if (now - sp->last_rx > NB_TIMEOUT_MS) {
            sp->on = 0;
            fprintf(stderr, "[NETBOOT] spectator %d timed out\n", i + 1);   /* rollback.354 */
            fflush(stderr);
            continue;
        }
        if (sp->sent > sp->have && now - sp->last_new > 200) { sp->sent = sp->have; sp->last_new = now; }   /* lost: again */
        for (k = 0; k < 8 && sp->sent < s_log_n && sp->sent - sp->have < NB_SPEC_WINDOW; k++) {
            uint32_t n = s_log_n - sp->sent;
            if (n > NB_SPEC_PER) n = NB_SPEC_PER;
            spec_send_inputs(sp, sp->sent, n);
            sp->sent += n;
        }
        if (now - sp->last_tx >= 250) spec_send_inputs(sp, sp->sent, 0);   /* the latest count, and the end */
    }
}

static void spec_bye_all(void)
{
    int i, r;
    for (r = 0; r < 2; r++) {
        if (s_spec) { if (!s_spec_relay) sp_send(&s_peer, SP_BYE, NULL, 0); continue; }
        for (i = 0; i < NB_SPEC_MAX; i++) if (s_specs[i].on) sp_send(&s_specs[i].a, SP_BYE, NULL, 0);
    }
}

/* spectator: the session's header (from the host, or the lobby's relay) */
static void spec_got_welcome(const sp_welcome *w)
{
    s_sub[0] = w->sub[0]; s_sub[1] = w->sub[1]; coop_from_byte(w->coop);
    s_cfg[0] = w->cfg[0]; s_cfg[1] = w->cfg[1];
    s_np = s_room_four ? 4 : 2;   /* rollback.251 */
    if (s_np == 4) { s_sub[2] = w->sub2[0]; s_sub[3] = w->sub2[1]; s_cfg[2] = w->cfg2[0]; s_cfg[3] = w->cfg2[1]; }
    {   int k;
        for (k = 0; k < NB_MAXP; k++) {
            if (w->names[k][0]) {
                size_t n = strnlen(w->names[k], sizeof w->names[k] - 1);
                memcpy(s_names[k], w->names[k], n);
                s_names[k][n] = 0;
            }
        }
    }
    if (w->total > s_spec_total) s_spec_total = w->total;
    if (w->ended) s_spec_ended = 1;
    s_spec_ok = 1;
    {   /* rollback.401: a session with the DOA2U costumes needs them here too */
        extern int doa2u_imported(void);
        if (s_d2 && !doa2u_imported()) {
            s_gone = 1; s_spec_ended = 1;
            banner("This session requires the DOA2 Ultimate costumes to be imported.", 0);
        }
    }
    {   /* rollback.474: and one with the DOA3++ costumes */
        extern int doa3pp_costumes_imported(void);
        if (s_pp3 && !doa3pp_costumes_imported() && !s_gone) {
            s_gone = 1; s_spec_ended = 1;
            banner("This session requires the DEAD OR ALIVE 3++ costumes to be imported.", 0);
        }
    }
}

static FILE *s_srec;   /* rollback.330: a spectator's saved replay */
static void srec_flush(void);
static void srec_finish(void);
/* spectator: pairs from `first` on */
static void spec_got_inputs(uint32_t first, uint32_t total, int ended, const uint8_t *pairs, uint32_t n)
{
    uint32_t i;
    if (total > s_spec_total) s_spec_total = total;
    if (ended) s_spec_ended = 1;
    for (i = 0; i < n; i++) {
        nb_pair pr;
        if (first + i != s_log_n) continue;   /* only the next one (the rest comes again) */
        memcpy(&pr, pairs + i * sizeof(nb_pair), sizeof pr);
        if (!log_add(&pr.p[0], &pr.p[1])) break;
    }
    if (s_srec) {   /* rollback.330 */
        srec_flush();
        if (s_spec_ended && s_log_n >= s_spec_total) srec_finish();
    }
}

/* rollback.221: the relay's callbacks */
static void relay_on_head(const uint8_t *blob, int len)
{
    sp_welcome w;
    if (len < (int)offsetof(sp_welcome, sub2) || s_spec_ok) return;   /* rollback.251: the two-player header is shorter */
    memset(&w, 0, sizeof w);
    memcpy(&w, blob, (size_t)len < sizeof w ? (size_t)len : sizeof w);
    if (w.build != netplay_build_stamp()) {
        s_gone = 1;
        banner("The match was played on a different application version.", 0);
        return;
    }
    s_last_rx = GetTickCount();
    spec_got_welcome(&w);
}
static void relay_on_data(uint32_t first, uint32_t total, int ended, const uint8_t *pairs, int n)
{
    s_last_rx = GetTickCount();
    if (s_spec_ok) spec_got_inputs(first, total, ended, pairs, (uint32_t)n);
}

/* spectator: the host's packets */
static void spec_watch_handle(uint8_t type, const uint8_t *buf, int n, const struct sockaddr_in *from)
{
    if (s_spec_ok && from->sin_addr.s_addr != s_peer.sin_addr.s_addr) return;
    if (s_spec_ok) s_last_rx = GetTickCount();
    switch (type) {
    case SP_WELCOME: {
        sp_welcome w;
        if (n < (int)offsetof(sp_welcome, sub2) || s_spec_ok) return;
        memset(&w, 0, sizeof w);
        memcpy(&w, buf, (size_t)n < sizeof w ? (size_t)n : sizeof w);
        if (w.build != netplay_build_stamp()) return;
        s_peer = *from;
        spec_got_welcome(&w);
        break;
    }
    case SP_INPUTS: {
        sp_inputs in;
        if (!s_spec_ok || n < (int)sizeof in) return;
        memcpy(&in, buf, sizeof in);
        if (in.n > NB_SPEC_PER || n < (int)(sizeof in + in.n * sizeof(nb_pair)) ||
            in.first > in.total || in.n > in.total - in.first) return;
        spec_got_inputs(in.first, in.total, in.ended, buf + sizeof in, in.n);
        break;
    }
    case SP_REJECT: {
        sp_reject r;
        if (n < (int)sizeof r) return;
        memcpy(&r, buf, sizeof r);
        s_spec_ended = 1;
        s_gone = 1;
        banner(r.why == SP_REJ_FULL ? "The session already has 8 spectators." :
               r.why == SP_REJ_BUILD ? "The host is running a different version of the application." :
               r.why == SP_REJ_DISC ? "The game files in HDD\\D differ from the host's." :
               r.why == SP_REJ_TOKEN ? "The given code has expired." :
               "The given code does not match.", 0);
        break;
    }
    case SP_BYE:
        s_spec_ended = 1;
        break;
    default:
        break;
    }
}

static void spec_ack(int force)
{
    DWORD now = GetTickCount();
    sp_hello h;
    if (s_spec_relay) {   /* rollback.221: the relay's requests, 10 a second */
        if (!force && now - s_spec_ack_t < 100) return;
        lobby_pump();
        lobby_relay_get(s_log_n);
        s_spec_ack_t = now; s_spec_ack_n = s_log_n;
        return;
    }
    if (!force && now - s_spec_ack_t < 30 && s_log_n < s_spec_ack_n + 64) return;
    h.build = netplay_build_stamp(); h.disc = s_disc; h.have = s_log_n; h.token = s_sess_token;
    sp_send(&s_peer, SP_HELLO, &h, sizeof h);
    s_spec_ack_t = now; s_spec_ack_n = s_log_n;
}

static void drain(void);
/* ── rollback.330: the viewer's controls (spectating, or a saved replay) ──
 * Space or the pad's A: pause / resume. Right arrow or RT held: fast forward
 * (unpaced and muted, as far as the inputs downloaded so far allow; was
 * Space, rollback.219). The menu's buttons do the same (fast forward there
 * stays on until pressed again). Keys and pad only while this game's window
 * has the focus and its menu is closed. Pausing holds the game inside the
 * poll read, as waiting for the host's inputs does.
 * rollback.381: while paused, a press of Right / RT (or the menu's Next
 * frame) runs one frame and pauses again; held, it repeats after 0.4 s, ten
 * a second. When the replay (or the session watched) ends, the game pauses
 * there for good with the end banner; Esc still opens the menu. */
static int s_view_pause, s_view_ff_key, s_view_ff_latch, s_view_ff;
static int s_view_space, s_view_a;
static int s_view_step, s_view_end;
static DWORD s_view_ff_down;      /* when Right / RT went down while paused */
static DWORD s_view_ff_rep;
extern int doa3_ui_visible(void);
static int view_focus(void)
{
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    {   /* rollback.449: inside the window host, its window is ours */
        extern HWND d3d8_GetHWND(void);
        extern int doa3_window_foreground(HWND h);
        if (doa3_window_foreground(d3d8_GetHWND())) return 1;
    }
    return pid == GetCurrentProcessId();
}
static void view_set_ff(int ff, uint32_t k)
{
    if (ff == s_view_ff) return;
    s_view_ff = ff;
    s_spec_ff = ff;
    InterlockedExchange(&g_ds_mute, ff);
    if (!ff) ds_det_reanchor();
    fprintf(stderr, "[NETBOOT] %s: fast forward %s at poll %u (downloaded %u, the host at %u)\n",
            s_spec ? "spectating" : "replay", ff ? "on" : "off", k, s_log_n, s_spec_total);
    fflush(stderr);
    /* 2.0.1.43 (Matt): no notice ("Fast Forwarding") */
}
static void view_set_pause(int on)
{
    if (s_view_end) return;   /* rollback.381: the end stays paused */
    if (on == s_view_pause) return;
    s_view_pause = on;
    InterlockedExchange(&g_ds_mute, on || s_view_ff);
    if (!on) ds_det_reanchor();
    fprintf(stderr, "[NETBOOT] %s: %s at poll %u\n", s_spec ? "spectating" : "replay", on ? "paused" : "resumed", s_polls);
    fflush(stderr);
    /* 2.0.1.43 (Matt): no notice ("Paused") */
}
/* rollback.381: the replay (or the session watched) has ended: pause there */
static void view_end(uint32_t k, const char *msg)
{
    if (s_view_end) return;
    s_view_ff_latch = 0;
    view_set_ff(0, k);
    s_view_pause = 1; s_view_step = 0; s_view_end = 1;
    InterlockedExchange(&g_ds_mute, 1);
    fprintf(stderr, "[NETBOOT] %s: paused at the end, poll %u\n", s_spec ? "spectating" : "replay", k);
    fflush(stderr);
    banner(msg, 0);
}
static void view_controls(uint32_t k)
{
    int space = 0, a = 0, ffk = 0, room;
    if (!s_spec && !s_replay) return;
    if (view_focus() && !doa3_ui_visible()) {
        int slot;
        space = (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0;
        ffk = (GetAsyncKeyState(VK_RIGHT) & 0x8000) != 0;
        for (slot = 0; slot < XBOX_HOST_CONTROLLERS; slot++) {
            XINPUT_STATE st;
            if (xbox_InputReadPhysical(slot, &st) != ERROR_SUCCESS) continue;
            if (st.Gamepad.wButtons & XINPUT_GAMEPAD_A) a = 1;
            if (st.Gamepad.bRightTrigger > 64) ffk = 1;
        }
    }
    if ((space && !s_view_space) || (a && !s_view_a)) view_set_pause(!s_view_pause);
    s_view_space = space; s_view_a = a;
    if (s_view_pause && !s_view_end) {   /* rollback.381: one frame per press, repeating when held */
        DWORD now = GetTickCount();
        if (ffk && !s_view_ff_key) { s_view_step = 1; s_view_ff_down = now; s_view_ff_rep = now; }
        else if (ffk && now - s_view_ff_down >= 400 && now - s_view_ff_rep >= 100) { s_view_step = 1; s_view_ff_rep = now; }
    }
    s_view_ff_key = ffk;
    if (s_replay) room = !s_gone;
    else room = !s_gone && (s_spec_ended ? k + 1u < s_log_n / NB_UNITS : k + NB_SPEC_LAG + 1u < s_spec_total / NB_UNITS);
    view_set_ff((s_view_ff_key || s_view_ff_latch) && !s_view_pause && room, k);
}
/* the game waits here while paused; a spectator keeps downloading */
static void spec_ack(int force);
static void view_hold(void)
{
    DWORD last_present = GetTickCount();
    while (s_view_pause && (!s_gone || s_view_end)) {
        if (s_spec) { drain(); spec_ack(0); }
        view_controls(s_polls);
        if (s_view_step && !s_view_end) {   /* rollback.381: this poll runs, the next holds again */
            s_view_step = 0;
            break;
        }
        if (GetTickCount() - last_present > 50) { d3d8_PresentHold(); last_present = GetTickCount(); }
        doa3_pump_messages();
        Sleep(5);
    }
}
int  netboot_view_paused(void) { return s_on && (s_spec || s_replay) && s_view_pause; }
void netboot_view_set_paused(int on) { if (s_on && (s_spec || s_replay)) view_set_pause(on ? 1 : 0); }
int  netboot_view_ff(void) { return s_on && (s_spec || s_replay) && s_view_ff_latch; }
void netboot_view_set_ff(int on) { if (s_on && (s_spec || s_replay) && !s_view_end) s_view_ff_latch = on ? 1 : 0; }
void netboot_view_step(void) { if (s_on && (s_spec || s_replay) && s_view_pause && !s_view_end) s_view_step = 1; }   /* rollback.381 */
int  netboot_view_ended(void) { return s_on && (s_spec || s_replay) && s_view_end; }

/* rollback.330: a spectator keeps the session (Save replay): what came so
 * far is written now, the rest as it comes, finished as a .bin when the
 * session ends or the game closes, like a player's own (rollback.196) */
static uint32_t s_srec_units;
static int s_srec_done;   /* rollback.331: the .bin is finished */
static char s_srec_part[MAX_PATH];
static void srec_flush(void)
{
    if (!s_srec) return;
    while (s_srec_units < s_log_n) {
        fwrite(s_log[s_srec_units].p, sizeof(np_pad), 2, s_srec);
        s_srec_units++;
    }
    fflush(s_srec);
}
static void srec_finish(void)
{
    if (!s_srec) return;
    srec_flush();
    fclose(s_srec);
    s_srec = NULL;
    rec_rename(s_srec_part, s_srec_units / NB_UNITS);
    s_srec_done = 1;
    banner("Replay saved to the Replays folder.", 5000);
    fflush(stderr);
}
int netboot_spec_saving(void) { return s_srec ? 1 : s_srec_done ? 2 : 0; }
int netboot_spec_save_replay(void)
{
    char name[MAX_PATH];
    nb_rec_hdr h;
    SYSTEMTIME t;
    if (!s_on || !s_spec || !s_spec_ok || s_srec || s_srec_done) return s_srec != NULL || s_srec_done;
    if (!rec_dir()) return 0;
    GetSystemTime(&t);
    _snprintf(s_rec_stamp, sizeof s_rec_stamp - 1, "%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay,
              t.wHour, t.wMinute, t.wSecond);
    s_rec_stamp[sizeof s_rec_stamp - 1] = 0;
    _snprintf(s_srec_part, sizeof s_srec_part - 1, "%s_%08X_%08X.part", s_rec_stamp, s_keys[0], s_keys[1]);
    s_srec_part[sizeof s_srec_part - 1] = 0;
    _snprintf(name, sizeof name - 1, "%s%s", s_rec_dir, s_srec_part); name[sizeof name - 1] = 0;
    s_srec = fopen(name, "wb");
    if (!s_srec) return 0;
    memset(&h, 0, sizeof h);
    h.magic = NB_REC_MAGIC; h.version = 4; h.build = netplay_build_stamp(); h.delay = (uint8_t)s_delay;
    h.sub[0] = s_sub[0]; h.sub[1] = s_sub[1]; h.cfg[0] = s_cfg[0]; h.cfg[1] = s_cfg[1];
    h.coop = coop_byte();
    fwrite(&h, sizeof h, 1, s_srec);
    {   nb_rec_names nm;
        nb_rec_more mo;
        memset(&nm, 0, sizeof nm);
        memcpy(nm.name, s_names, sizeof nm.name);
        fwrite(&nm, sizeof nm, 1, s_srec);
        memset(&mo, 0, sizeof mo);
        if (s_np == 4) {
            mo.sub[0] = s_sub[2]; mo.sub[1] = s_sub[3]; mo.cfg[0] = s_cfg[2]; mo.cfg[1] = s_cfg[3];
            memcpy(mo.name, s_names[2], sizeof mo.name);
            mo.key[0] = s_keys[2]; mo.key[1] = s_keys[3];
        }
        fwrite(&mo, sizeof mo, 1, s_srec);
        rec_write_game(s_srec);   /* 2.0.0 */
    }
    s_srec_units = 0;
    srec_flush();
    fprintf(stderr, "[NETBOOT] spectating: saving the session to %s (%u polls so far)\n", name, s_srec_units / NB_UNITS);
    fflush(stderr);
    banner(s_spec_ended && s_log_n >= s_spec_total ? "Replay saved to the Replays folder." :
           "The full replay will be saved once the session ends.", 5000);
    if (s_spec_ended && s_log_n >= s_spec_total) srec_finish();
    return 1;
}

/* spectator: the pair for poll k, waiting while the host's game has not
 * got that far plus the lag; after the session's end, rest */
static void spec_step(uint32_t k, np_pad p[NB_MAXP])
{
    DWORD t0 = GetTickCount(), last_present = t0;
    int waited = 0;
    for (;;) {
        uint32_t ahead_need = s_spec_ended ? 0 : NB_SPEC_LAG;
        uint32_t have = s_log_n / NB_UNITS, total = s_spec_total / NB_UNITS;   /* rollback.251: polls */
        drain();
        spec_ack(0);
        if (s_gone) break;
        if (k < have && (s_spec_ended || k + ahead_need <= total)) break;
        if (s_spec_ended && k >= have) {
            s_gone = 1;
            fprintf(stderr, "[NETBOOT] spectating: the session ended at poll %u\n", k);
            fflush(stderr);
            srec_finish();   /* rollback.331: everything that will come has */
            view_end(k, s_spec_lost && s_log_n < s_spec_total ?
                     "The connection to the host ended." :
                     "The session has ended.");   /* rollback.381: paused there */
            break;
        }
        if (!s_spec_ended && tick_diff(GetTickCount(), s_last_rx) > (int32_t)NB_TIMEOUT_MS) {
            /* rollback.219: the host's game is gone: what came still plays */
            s_spec_ended = 1; s_spec_lost = 1;
            fprintf(stderr, "[NETBOOT] spectating: lost the host at poll %u (%u downloaded, the host was at %u)\n",
                    k, s_log_n, s_spec_total);
            fflush(stderr);
            continue;
        }
        if (!waited) { waited = 1; s_waits++; }
        if (GetTickCount() - t0 > NB_STALL_MS) s_stalling = 1;
        if (GetTickCount() - t0 >= 10000u * (unsigned)(waited)) {   /* rollback.256: say why, every 10 s */
            fprintf(stderr, "[NETBOOT] spectating: waiting at poll %u (downloaded %u inputs, the host at %u; %u polls behind wanted)\n",
                    k, s_log_n, s_spec_total, ahead_need);
            fflush(stderr);
            waited++;
        }
        if (GetTickCount() - last_present > 50) { d3d8_PresentHold(); last_present = GetTickCount(); }
        doa3_pump_messages();
        Sleep(1);
    }
    s_stalling = 0;
    if (s_gone || k >= s_log_n / NB_UNITS) memset(p, 0, NB_MAXP * sizeof *p);
    else {
        p[0] = s_log[k * NB_UNITS].p[0]; p[1] = s_log[k * NB_UNITS].p[1];
        if (s_np == 4) { p[2] = s_log[k * 2 + 1].p[0]; p[3] = s_log[k * 2 + 1].p[1]; }
    }
    view_controls(k);   /* rollback.330: pause, fast forward (rollback.219: was Space held) */
    view_hold();
}

/* spectator: run frames unpaced (the frame pacer asks) */
int netboot_fast_forward(void) { return s_on && (s_spec || s_replay) && s_view_ff; }

/* spectator: reach the host and take its welcome (the session's controller
 * types and settings) before the first guest instruction */
static int spec_connect(void)
{
    DWORD t0 = GetTickCount(), last = 0;
    int i;
    s_disc = xbox_path_disc_fingerprint();
    if (s_spec_relay) {   /* rollback.221: from the lobby's relay */
        lobby_init();
        lobby_attach(s_sock, s_local_port, "");
        lobby_relay_watch(s_spec_relay, relay_on_head, relay_on_data);
        fprintf(stderr, "[NETBOOT] spectating from the lobby's relay %u...\n", s_spec_relay);
        fflush(stderr);
        while (!s_spec_ok) {
            DWORD now = GetTickCount();
            lobby_pump();
            if (lobby_ready() && (!last || now - last >= 250)) { lobby_relay_get(0); last = now; }
            drain();
            if (s_gone) {
                char why[200];
                _snprintf(why, sizeof why - 1, "Spectating: %s", s_banner); why[sizeof why - 1] = 0;
                MessageBoxA(NULL, why, DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
                return 0;
            }
            if (now - t0 > 20000) {
                MessageBoxA(NULL, "Spectating: the lobby did not send the match. Check [Online] Server in "
                                  "doa3_settings.ini and try again.", DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
                return 0;
            }
            doa3_pump_messages();
            Sleep(5);
        }
        s_last_rx = GetTickCount();
        strncpy(s_peer_str, "the lobby", sizeof s_peer_str - 1);
        fprintf(stderr, "[NETBOOT] spectating from the lobby after %lu ms: %u inputs there; types %02X %02X%s\n",
                (unsigned long)(GetTickCount() - t0), s_spec_total, s_sub[0], s_sub[1], s_coop ? ", Co-Op session" : "");
        fflush(stderr);
        /* 2.0.1.43 (Matt): no notice ("Spectating") */
        {   extern int netboot_register_exit(void);
            netboot_register_exit(); }
        spec_ack(1);
        return 1;
    }
    fprintf(stderr, "[NETBOOT] spectating: looking for the host's game (%d address%s)...\n",
            s_spec_ncand, s_spec_ncand == 1 ? "" : "es");
    fflush(stderr);
    while (!s_spec_ok) {
        DWORD now = GetTickCount();
        if (!last || now - last >= 250) {
            sp_hello h;
            h.build = netplay_build_stamp(); h.disc = s_disc; h.have = 0; h.token = s_sess_token;
            for (i = 0; i < s_spec_ncand; i++) {
                struct sockaddr_in a;
                memset(&a, 0, sizeof a);
                a.sin_family = AF_INET;
                memcpy(&a.sin_addr, s_spec_cand[i].ip, 4);
                a.sin_port = htons(s_spec_cand[i].port);
                sp_send(&a, SP_HELLO, &h, sizeof h);
            }
            last = now;
        }
        drain();
        if (s_gone) {   /* a reject: the banner says why */
            char why[200];
            _snprintf(why, sizeof why - 1, "Spectating: %s", s_banner); why[sizeof why - 1] = 0;
            MessageBoxA(NULL, why, DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
            return 0;
        }
        if (now - t0 > 20000) {
            MessageBoxA(NULL, "Spectating: the host's game did not answer. Check the code; if it is right, the "
                              "host's router may be blocking new connections (UPnP or a forwarded UDP port "
                              "lets spectators in).", DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
            return 0;
        }
        doa3_pump_messages();
        Sleep(5);
    }
    s_last_rx = GetTickCount();
    _snprintf(s_peer_str, sizeof s_peer_str - 1, "%s:%u", inet_ntoa(s_peer.sin_addr), (unsigned)ntohs(s_peer.sin_port));
    s_peer_str[sizeof s_peer_str - 1] = 0;
    fprintf(stderr, "[NETBOOT] spectating the host's game after %lu ms: the host is at poll %u; types %02X %02X%s\n",   /* rollback.354 */
            (unsigned long)(GetTickCount() - t0), s_spec_total, s_sub[0], s_sub[1],
            s_coop ? ", Co-Op session" : "");
    fflush(stderr);
    /* 2.0.1.43 (Matt): no notice ("Spectating") */
    {   extern int netboot_register_exit(void);
        netboot_register_exit(); }
    spec_ack(1);
    return 1;
}

/* rollback.123: with different aspect ratios every check differs (the
 * projection, matrices, screen-space data), which hid rb121's real desync.
 * Each check also compares 64 KB blocks; a block that differs for the first
 * time this session is logged, and its contents at that frame are written
 * (both sides do the same compare, so both write), up to 16 times: the
 * first game-state difference shows among them, and when. */
static nb_hash  s_hp;                 /* rollback.124: the check being made, a slice a frame */
static unsigned s_hp_frame, s_hp_next; static int s_hp_bad, s_hp_snap;
static uint32_t s_fine_mine[NB_FINE_N], s_fine_theirs[NB_FINE_N];
static unsigned s_fine_mine_frame, s_fine_theirs_frame, s_fine_nblocks;
static uint8_t  s_fine_got[NB_FINE_N / NB_FINE_PER], s_fine_ever[NB_FINE_N];
static unsigned s_fine_events, s_fine_done_frame;
static void fine_compare(void)
{
    unsigned i, nnew = 0, ndiff = 0, chunks = (s_fine_nblocks + NB_FINE_PER - 1) / NB_FINE_PER;
    char line[600]; int n;
    if (!s_fine_nblocks || !s_fine_mine_frame || s_fine_mine_frame != s_fine_theirs_frame ||
        s_fine_done_frame == s_fine_mine_frame) return;
    for (i = 0; i < chunks; i++) if (!s_fine_got[i]) return;
    s_fine_done_frame = s_fine_mine_frame;
    for (i = 0; i < s_fine_nblocks; i++)
        if (s_fine_mine[i] != s_fine_theirs[i]) { ndiff++; if (!s_fine_ever[i]) nnew++; }
    if (nnew) {
        FILE *f = NULL;
        n = _snprintf(line, sizeof line - 1, "[NETBOOT] frame %u (phase %u): %u memory blocks differ, newly:",
                      s_fine_mine_frame, ((const unsigned char *)xbox_GetMemoryBase())[0x596A37], ndiff);
        if (s_snap && s_snap_frame == s_fine_mine_frame && s_fine_events < 40) {
            char name[112];
            _snprintf(name, sizeof name - 1, "doa3_netplay_%s_frame%u_blocks.bin", s_is_host ? "host" : "join", s_fine_mine_frame);
            name[sizeof name - 1] = 0;
            f = fopen(name, "wb");
            s_fine_events++;
        }
        for (i = 0; i < s_fine_nblocks; i++) {
            if (s_fine_mine[i] == s_fine_theirs[i] || s_fine_ever[i]) continue;
            if (n > 0 && n < (int)sizeof line - 16) n += _snprintf(line + n, sizeof line - 1 - n, " %08X", i * NB_FINE_BLOCK);
            if (f) { uint32_t va = i * NB_FINE_BLOCK; fwrite(&va, 4, 1, f); fwrite(s_snap + va, 1, NB_FINE_BLOCK, f); }
        }
        if (f) { fclose(f); if (n > 0 && n < (int)sizeof line - 24) n += _snprintf(line + n, sizeof line - 1 - n, " (written)"); }
        line[sizeof line - 1] = 0;
        fprintf(stderr, "%s\n", line); fflush(stderr);
    }
    for (i = 0; i < s_fine_nblocks; i++) if (s_fine_mine[i] != s_fine_theirs[i]) s_fine_ever[i] = 1;
    if (!s_game_desync) {
        for (i = NB_GAME_LO / NB_FINE_BLOCK; i < NB_GAME_HI / NB_FINE_BLOCK && i < s_fine_nblocks; i++)
            if (s_fine_mine[i] != s_fine_theirs[i]) break;
        /* rollback.328: twice in a row (a load in progress passes) */
        if (i < NB_GAME_HI / NB_FINE_BLOCK && i < s_fine_nblocks && !s_fine_game_run) {
            s_fine_game_run = 1;
            fprintf(stderr, "[NETBOOT] frame %u: the fighters' data differs (block %08X); checked again at the next compare\n",
                    s_fine_mine_frame, i * NB_FINE_BLOCK);
            fflush(stderr);
        } else if (i < NB_GAME_HI / NB_FINE_BLOCK && i < s_fine_nblocks) {
            char t[200];
            s_game_desync = 1;
            s_game_desync_frame = s_fine_mine_frame;
            fprintf(stderr, "[NETBOOT] frame %u: the fighters' data differs (block %08X): out of sync\n",
                    s_fine_mine_frame, i * NB_FINE_BLOCK);
            fflush(stderr);
            _snprintf(t, sizeof t - 1, "The two games went out of sync at frame %u.",
                      s_game_desync_frame);
            t[sizeof t - 1] = 0;
            banner(t, 15000);
        } else if (ndiff && nnew) {
            fprintf(stderr, "[NETBOOT] frame %u: only memory outside the fighters' data differs (drawing state); not reported\n",
                    s_fine_mine_frame);
            fflush(stderr);
        }
        if (!(i < NB_GAME_HI / NB_FINE_BLOCK && i < s_fine_nblocks)) s_fine_game_run = 0;
    }
    if (s_snap_frame == s_fine_mine_frame) s_snap_frame = 0;   /* the snapshot may go */
}

/* rollback.232: the fight check (see s_fh_poll) */
static void hash_prepare(void);
static void hash_canonical(unsigned char *buf, uint32_t at, uint32_t n);
static void fh_compare(int peer, uint32_t slot)
{
    uint32_t p = s_fh_poll[slot];
    if (!p || p != s_fh_tpoll[peer][slot] || !s_fh_final[slot] || s_fh_pdone[peer][slot]) return;
    s_fh_pdone[peer][slot] = 1;
    if (s_fh_h[slot] == s_fh_th[peer][slot]) {
        s_fh_ok++; if (p > s_fh_last_ok) s_fh_last_ok = p;
        if (s_fh_run && p > s_fh_run_from && !s_game_desync) {
            fprintf(stderr, "[NETBOOT] fight check at poll %u matches again: the difference from poll %u (%u check%s) passed; not reported\n",
                    p, s_fh_run_from, s_fh_run, s_fh_run == 1 ? "" : "s");
            fflush(stderr);
            s_fh_run = 0;
        }
        return;
    }
    s_fh_bad++;
    if (!s_fh_run) { s_fh_run_from = p; s_fh_run_frame = s_fh_frame[slot]; }
    if (p != s_fh_run_last) s_fh_run++;   /* checks (polls), not peers */
    s_fh_run_last = p;
    if (s_fh_run == 1 && s_fh_logged < 8) {
        s_fh_logged++;
        fprintf(stderr, "[NETBOOT] fight check at poll %u (about frame %u): the fighters' data differs from player %d's (the last match was poll %u); watching the next checks\n",
                p, s_fh_frame[slot], peer + 1, s_fh_last_ok);
        {   /* rollback.257: whose inputs, if any, the two games disagree on */
            char w[160];
            int q, m = 0, bad = 0, unk = 0;
            for (q = 0; q < s_np; q++) {
                if (!s_fh_in[slot][q] || !s_fh_tin[peer][slot][q]) { unk = 1; continue; }
                if (s_fh_in[slot][q] != s_fh_tin[peer][slot][q]) {
                    m += _snprintf(w + m, sizeof w - 1 - m, " %d", q + 1); bad = 1;
                    if (m < 0 || m >= (int)sizeof w - 8) break;
                }
            }
            w[m > 0 && m < (int)sizeof w ? m : 0] = 0;
            if (bad) fprintf(stderr, "[NETBOOT]   the inputs up to poll %u differ, of player(s)%s: inputs went wrong on the way\n", p, w);
            else if (unk) fprintf(stderr, "[NETBOOT]   the inputs up to poll %u: not known on both sides\n", p);
            else fprintf(stderr, "[NETBOOT]   every player's inputs up to poll %u are the same: the games ran them differently\n", p);
            if (s_fh_logged <= 3) {   /* rollback.261: which polls this game ran again, and how often (rollback.262: after the inputs line; placed between it and its else, it had dropped it) */
                char r[200];
                uint32_t q0 = p >= 2 * NB_FH_EVERY ? p - 2 * NB_FH_EVERY : 0, q;
                int rn = 0;
                for (q = q0; q < p && rn >= 0 && rn < (int)sizeof r - 8; q++)
                    rn += _snprintf(r + rn, sizeof r - 1 - rn, " %u", (unsigned)s_resims[q & (NB_RING - 1)]);
                r[rn >= 0 && rn < (int)sizeof r ? rn : 0] = 0;
                fprintf(stderr, "[NETBOOT]   times resimulated, polls %u..%u:%s\n", q0, p - 1, r);
            }
        }
        if (s_fh_logged <= 3 && s_fh_snap) {
            /* the game block of this side as the hash took it; the other
             * side writes its own: compare the two files */
            char name[96];
            FILE *f;
            _snprintf(name, sizeof name - 1, "doa3_netplay_%s_poll%u_game.bin", s_is_host ? "host" : "join", p);
            name[sizeof name - 1] = 0;
            f = fopen(name, "wb");
            if (f) {
                uint32_t va = NB_GAME_LO;
                fwrite(&va, 4, 1, f); fwrite(s_fh_snap + slot * NB_FH_SIZE, 1, NB_FH_SIZE, f); fclose(f);
                fprintf(stderr, "[NETBOOT] the game block (0x%08X..0x%08X) at poll %u written to %s\n", NB_GAME_LO, NB_GAME_HI, p, name);
            }
        }
        fflush(stderr);
    }
    if (!s_game_desync && s_fh_run >= NB_FH_CONFIRM) {
        char t[200];
        s_game_desync = 1;
        s_game_desync_frame = s_fh_run_frame;
        fprintf(stderr, "[NETBOOT] fight checks from poll %u to %u all differ: out of sync\n", s_fh_run_from, p);
        fflush(stderr);
        _snprintf(t, sizeof t - 1, "The two games went out of sync at frame %u.", s_game_desync_frame);
        t[sizeof t - 1] = 0;
        banner(t, 15000);
    }
}

/* Hashes that are final now (every poll up to theirs confirmed and any
 * wrong prediction among them corrected) go to the other side. */
static void fh_service(void)
{
    unsigned i, fresh = 0;
    dig_advance();   /* rollback.257 */
    for (i = 0; i < NB_FH_RING; i++) {
        uint32_t p = s_fh_poll[i];
        if (!p || s_fh_final[i] || p > s_unchecked || p > confirmed_n() || p > s_polls) continue;
        s_fh_final[i] = 1;
        if (s_dig_n >= p && s_dig_n - p < NB_FH_EVERY * (NB_FH_RING - 1)) memcpy(s_fh_in[i], s_dig_at[(p / NB_FH_EVERY) % NB_FH_RING], sizeof s_fh_in[i]);
        else memset(s_fh_in[i], 0, sizeof s_fh_in[i]);
        if (s_fh_sendn == NB_FH_PER) { memmove(s_fh_sendq, s_fh_sendq + 1, sizeof s_fh_sendq - sizeof s_fh_sendq[0]); s_fh_sendn--; }
        s_fh_sendq[s_fh_sendn][0] = p; s_fh_sendq[s_fh_sendn][1] = s_fh_h[i]; s_fh_sendn++;
        fresh++;
        {   int k;   /* rollback.251: against each peer's */
            for (k = 0; k < s_np; k++) if (is_peer(k)) fh_compare(k, i); }
    }
    if (fresh) {
        /* the last NB_FH_PER final hashes each time: a lost packet's are in
         * the next one; the newest goes twice */
        nb_fhash fh;
        memset(&fh, 0, sizeof fh);
        fh.n = s_fh_sendn;
        for (i = 0; i < s_fh_sendn; i++) {
            fh.e[i].poll = s_fh_sendq[i][0]; fh.e[i].h = s_fh_sendq[i][1];
            memcpy(fh.e[i].in, s_fh_in[(fh.e[i].poll / NB_FH_EVERY) % NB_FH_RING], sizeof fh.e[i].in);
        }
        send_pkt(NB_FHASH, &fh, 4u + fh.n * (unsigned)sizeof fh.e[0]);
        send_pkt(NB_FHASH, &fh, 4u + fh.n * (unsigned)sizeof fh.e[0]);
    }
}

/* After a fight window's frame, native or resimulated: `polls` is the
 * number of polls the frame has used (netboot_polls() after a native frame,
 * netboot_replay_end() after a resimulated one). */
void netboot_fight_hash(uint32_t polls)
{
    extern unsigned g_doa3_frames_presented;
    static unsigned char *copy;
    uint32_t slot;
    if (!s_on || s_replay || s_spec || !polls || polls % NB_FH_EVERY) return;
    if (!s_fh_snap) s_fh_snap = (unsigned char *)malloc((size_t)NB_FH_RING * NB_FH_SIZE);
    if (!copy) copy = (unsigned char *)malloc(NB_FH_SIZE);
    if (!s_fh_snap || !copy) return;
    slot = (polls / NB_FH_EVERY) % NB_FH_RING;
    if (s_fh_poll[slot] == polls && s_fh_final[slot]) return;   /* sent already */
    memcpy(s_fh_snap + slot * NB_FH_SIZE, (const unsigned char *)xbox_GetMemoryBase() + NB_GAME_LO, NB_FH_SIZE);
    memcpy(copy, s_fh_snap + slot * NB_FH_SIZE, NB_FH_SIZE);
    hash_prepare();
    hash_canonical(copy, NB_GAME_LO, NB_FH_SIZE);
    s_fh_h[slot] = (uint32_t)doa3_hash_bytes(copy, NB_FH_SIZE);
    s_fh_poll[slot] = polls; s_fh_final[slot] = 0; s_fh_done[slot] = 0;
    {   int k; for (k = 0; k < NB_MAXP; k++) s_fh_pdone[k][slot] = 0; }
    s_fh_frame[slot] = g_doa3_frames_presented;
}

static void compare_hashes(int slot)
{
    unsigned i;
    char line[400];
    int n;
    if (!s_have_mine[slot] || !s_have_theirs[slot] || s_mine[slot].frame != s_theirs[slot].frame) return;
    if (s_mine[slot].all == s_theirs[slot].all) {
        s_hash_ok++; s_have_theirs[slot] = 0;
        if (s_snap_frame == s_mine[slot].frame) s_snap_frame = 0;   /* matched: the snapshot may go */
        return;
    }
    n = _snprintf(line, sizeof line - 1, "[NETBOOT] DESYNC at frame %u (poll %u): mine %016llX theirs %016llX; 8 MB slices differing:",
                  s_mine[slot].frame, s_polls, s_mine[slot].all, s_theirs[slot].all);
    for (i = 0; i < NB_HASHES && n > 0 && n < (int)sizeof line - 12; i++)
        if (s_mine[slot].part[i] != s_theirs[slot].part[i]) n += _snprintf(line + n, sizeof line - 1 - n, " %u", i);
    line[sizeof line - 1] = 0;
    fprintf(stderr, "%s\n", line);
    fflush(stderr);
    if (!s_desync) {
        char t[160];
        s_desync = 1;
        s_desync_frame = s_mine[slot].frame;
        /* both games know the frame: each dumps guest RAM two checks later */
        s_dump_at = s_desync_frame + 2 * NB_HASH_EVERY;
        if (s_snap && s_snap_frame == s_desync_frame) {
            /* rollback.98: guest RAM at the frame that went wrong itself */
            char name[96];
            FILE *f;
            _snprintf(name, sizeof name - 1, "doa3_netplay_%s_frame%u.bin", s_is_host ? "host" : "join", s_snap_frame);
            name[sizeof name - 1] = 0;
            f = fopen(name, "wb");
            if (f) { fwrite(s_snap, 1, xbox_GetMemorySize(), f); fclose(f); }
            {   /* rollback.120: and the heap's live blocks (now, not at the frame) */
                extern void xbox_heap_write_map(const char *path);
                char map[112];
                _snprintf(map, sizeof map - 1, "doa3_netplay_%s_frame%u_heap.txt", s_is_host ? "host" : "join", s_snap_frame);
                map[sizeof map - 1] = 0;
                xbox_heap_write_map(map);
            }
            fprintf(stderr, "[NETBOOT] guest RAM at frame %u (the first mismatch) written to %s%s\n",
                    s_snap_frame, name, f ? "" : " (FAILED)");
            fflush(stderr);
        }
        (void)t;   /* rollback.145: the banner waits for the fighters' data (fine_compare) */
    } else if (s_snap && s_snap_frame == s_mine[slot].frame && s_slice_dumps < 8) {
        /* rollback.119: later mismatches (rb118: one-off ones at frames 9600,
         * 14700, 23700..27300 that matched again after) write the differing
         * 8 MB slices of the frame, so both sides' can be compared */
        for (i = 0; i < NB_HASHES; i++) {
            char name[112];
            FILE *f;
            if (s_mine[slot].part[i] == s_theirs[slot].part[i]) continue;
            _snprintf(name, sizeof name - 1, "doa3_netplay_%s_frame%u_slice%u.bin", s_is_host ? "host" : "join", s_snap_frame, i);
            name[sizeof name - 1] = 0;
            f = fopen(name, "wb");
            if (f) { fwrite(s_snap + i * (xbox_GetMemorySize() / NB_HASHES), 1, xbox_GetMemorySize() / NB_HASHES, f); fclose(f); }
            fprintf(stderr, "[NETBOOT] guest RAM slice %u (from 0x%08X) at frame %u written to %s%s\n", i,
                    (unsigned)(i * (xbox_GetMemorySize() / NB_HASHES)), s_snap_frame, name, f ? "" : " (FAILED)");
            fflush(stderr);
        }
        {   extern void xbox_heap_write_map(const char *path);
            char map[112];
            _snprintf(map, sizeof map - 1, "doa3_netplay_%s_frame%u_heap.txt", s_is_host ? "host" : "join", s_snap_frame);
            map[sizeof map - 1] = 0;
            xbox_heap_write_map(map);
        }
        s_slice_dumps++;
    }
    s_have_theirs[slot] = 0;
}

static void handle(const uint8_t *buf, int n, const struct sockaddr_in *from)
{
    nb_hdr h;
    int sender = 0;
    if ((s_lb_on || s_spec_relay) && lobby_handle(buf, n, from)) return;   /* rollback.220 / .221 */
    if (n >= (int)sizeof(sp_hdr)) {   /* rollback.218: spectators */
        sp_hdr sh;
        memcpy(&sh, buf, sizeof sh);
        if (sh.magic == NB_SMAGIC) {
            if (s_spec) spec_watch_handle(sh.type, buf + sizeof sh, n - (int)sizeof sh, from);
            else if (!s_replay) spec_host_handle(sh.type, buf + sizeof sh, n - (int)sizeof sh, from);
            return;
        }
    }
    if (s_spec) return;
    if (n < (int)sizeof h) return;
    memcpy(&h, buf, sizeof h);
    if (h.magic != NB_MAGIC || h.token != s_token) return;
    {   /* rollback.251: the sender's slot. The game's address as seen from
         * here may differ from the one the connection used (another NAT
         * mapping); follow it */
        int k = h.pad[0];
        if (!is_peer(k)) return;
        sender = k;
        if (!same_addr(from, &s_pr[k].a)) s_pr[k].a = *from;
        s_pr[k].on = 1;
        s_pr[k].last_rx = GetTickCount();
        if (k == (s_slot == 0 ? 1 : 0)) s_peer = *from;
    }
    s_last_rx = GetTickCount();
    buf += sizeof h; n -= (int)sizeof h;
    switch (h.type) {
    case NB_INPUT: {
        nb_input in;
        nb_peer *pr = &s_pr[sender];
        int s, b;
        unsigned at_b;
        if (n < (int)sizeof in) return;
        memcpy(&in, buf, sizeof in);
        for (s = 0; s < s_np; s++)
            if (in.have[s] > pr->acked[s] && in.have[s] <= s_have[s]) pr->acked[s] = in.have[s];
        if (in.have[sender] > pr->their_latest) {
            /* rollback.113: GGPO's time sync. Each side's raw lead is its
             * polls minus the other's as last heard (no round trip in it);
             * the true lead is half the difference of the two raw leads,
             * which cancels the travel time both ways (rb112 added half a
             * measured round trip instead, and the two sides disagreed by
             * about 3 polls). rollback.251: with each peer. */
            float raw = (float)s_polls - ((float)in.have[sender] - (float)in.delay);   /* rollback.190: the sender's delay */
            float lead = (raw - (float)in.lead10 / 10.0f) * 0.5f;
            pr->delay = in.delay;
            pr->cap = in.cap == 0xFF ? -1 : in.cap;   /* rollback.233 */
            pr->limw = in.limw;                        /* 2.0.1.8 */
            if (s_slot != 0 && sender == 0 && s_np > 2) {   /* rollback.257 */
                s_far_ms = in.far4 ? (in.far4 - 1) * 4 : -1;
                s_far_cap = in.farcap == 0xFF ? -1 : in.farcap;
            }
            pr->raw_lead = raw;
            pr->their_latest = in.have[sender];
            pr->adv = pr->adv * 0.9f + lead * 0.1f;
            peers_sum();
        }
        at_b = sizeof in;
        for (b = 0; b < in.nblk; b++) {
            nb_iblk bk;
            uint32_t i, sl;
            if (n < (int)(at_b + sizeof bk)) return;
            memcpy(&bk, buf + at_b, sizeof bk);
            at_b += sizeof bk;
            if (n < (int)(at_b + bk.n * sizeof(np_pad))) return;
            sl = bk.slot;
            /* a joiner passes only its own slot; the host, any but ours */
            if (sl < (uint32_t)s_np && sl != (uint32_t)s_slot && !VACANT(sl) && (s_slot != 0 || sl == (uint32_t)sender)) {
                for (i = 0; i < bk.n; i++) {
                    uint32_t at = bk.first + i;
                    if (at < s_have[sl] || at >= s_have[sl] + NB_RING / 2) continue;
                    memcpy(&s_in[sl][at & (NB_RING - 1)], buf + at_b + i * sizeof(np_pad), sizeof(np_pad));
                    s_in_got[sl][at & (NB_RING - 1)] = 1;
                }
                while (s_in_got[sl][s_have[sl] & (NB_RING - 1)]) {
                    s_in_got[sl][s_have[sl] & (NB_RING - 1)] = 0;
                    s_have[sl]++;
                }
            }
            at_b += bk.n * (unsigned)sizeof(np_pad);
        }
        break;
    }
    case NB_HASH: {
        nb_hash hs;
        int slot;
        if (n < (int)sizeof hs || (s_slot == 0 && sender != 1)) return;   /* rollback.251: the host checks against player 2's */
        memcpy(&hs, buf, sizeof hs);
        slot = (int)((hs.frame / NB_HASH_EVERY) & 7u);
        s_theirs[slot] = hs; s_have_theirs[slot] = 1;
        compare_hashes(slot);
        break;
    }
    case NB_FHASH: {   /* rollback.232 */
        nb_fhash fh;
        unsigned j;
        if (n < 4) return;
        memset(&fh, 0, sizeof fh);
        memcpy(&fh, buf, (size_t)n < sizeof fh ? (size_t)n : sizeof fh);
        if (fh.n > NB_FH_PER || n < (int)(4 + fh.n * sizeof fh.e[0])) return;
        for (j = 0; j < fh.n; j++) {
            uint32_t slot = (fh.e[j].poll / NB_FH_EVERY) % NB_FH_RING;
            if (!fh.e[j].poll || fh.e[j].poll % NB_FH_EVERY) continue;
            s_fh_tpoll[sender][slot] = fh.e[j].poll; s_fh_th[sender][slot] = fh.e[j].h;   /* rollback.251: each peer's */
            memcpy(s_fh_tin[sender][slot], fh.e[j].in, sizeof fh.e[j].in);   /* rollback.257 */
            fh_compare(sender, slot);
        }
        break;
    }
    case NB_FINE: {
        nb_fine fp;
        unsigned c;
        if (n < (int)(sizeof fp - sizeof fp.h) || (s_slot == 0 && sender != 1)) return;
        memset(&fp, 0, sizeof fp);
        memcpy(&fp, buf, (size_t)n < sizeof fp ? (size_t)n : sizeof fp);
        if (fp.count > NB_FINE_PER || fp.first % NB_FINE_PER || fp.first + fp.count > NB_FINE_N ||
            n < (int)(sizeof fp - sizeof fp.h + fp.count * 4u)) return;
        if (fp.frame != s_fine_theirs_frame) {
            if (fp.frame < s_fine_theirs_frame) return;
            s_fine_theirs_frame = fp.frame; memset(s_fine_got, 0, sizeof s_fine_got);
        }
        c = fp.first / NB_FINE_PER;
        memcpy(s_fine_theirs + fp.first, fp.h, fp.count * 4u);
        s_fine_got[c] = 1;
        fine_compare();
        break;
    }
    case NB_PING:
        if (n >= (int)sizeof(nb_ping)) send_to(sender, NB_PONG, buf, sizeof(nb_ping));
        break;
    case NB_PONG: {
        nb_ping p;
        float rtt;
        nb_peer *pr = &s_pr[sender];
        if (n < (int)sizeof p) return;
        memcpy(&p, buf, sizeof p);
        rtt = (float)(ping_ms() - p.t);   /* rollback.233: was GetTickCount */
        pr->rtt = pr->rtt_n++ ? pr->rtt * 0.8f + rtt * 0.2f : rtt;
        peers_sum();
        break;
    }
    case NB_LEFT:   /* rollback.383: the host says a joiner has gone */
        if (s_slot != 0 && sender == 0 && n >= 1 && buf[0] > 0 && buf[0] < s_np && buf[0] != s_slot) {
            static unsigned s_told_left;
            char t[160];
            if (!(s_told_left & (1u << buf[0]))) {
                s_told_left |= 1u << buf[0];
                fprintf(stderr, "[NETBOOT] the host says player %d has left (poll %u); the session goes on\n", buf[0] + 1, s_polls);
                fflush(stderr);
                left_text(t, sizeof t, buf[0]);   /* rollback.484 */
                banner(t, 8000);
            }
        }
        break;
    case NB_BYE:
        if (!s_gone && player_left(sender, "left")) break;   /* rollback.383 */
        if (!s_gone) {
            s_gone = 1;
            banner("The room has closed due to a player leaving.", 0);   /* rollback.397 (Matt) */
            fprintf(stderr, "[NETBOOT] player %d left (poll %u)\n", sender + 1, s_polls);
            fflush(stderr);
            if (s_slot == 0) { send_pkt(NB_BYE, NULL, 0); send_pkt(NB_BYE, NULL, 0); }   /* rollback.251: the others too */
        }
        break;
    default:
        break;
    }
}

static void drain(void)
{
    uint8_t buf[1500];
    if (s_sock == INVALID_SOCKET) return;
    if (s_lag_ms < 0) {
        const char *v = getenv("DOA3_NETPLAY_LAG_MS");
        s_lag_ms = v && atoi(v) > 0 ? atoi(v) : 0;
        if (s_lag_ms > 1000) s_lag_ms = 1000;
        if (s_lag_ms) {
            s_held = (nb_held *)calloc(NB_HELD, sizeof *s_held);
            if (!s_held) s_lag_ms = 0;
            fprintf(stderr, "[NETBOOT] testing: received packets held back %d ms\n", s_lag_ms);
            fflush(stderr);
        }
    }
    for (;;) {
        struct sockaddr_in from;
        int fl = sizeof from;
        int n = recvfrom(s_sock, (char *)buf, sizeof buf, 0, (struct sockaddr *)&from, &fl);
        if (n < 0) {
            int e = WSAGetLastError();
            if (e == WSAECONNRESET || e == WSAEMSGSIZE) continue;
            break;
        }
        if (s_lag_ms && n <= (int)sizeof s_held[0].buf) {
            nb_held *q;
            if (s_held_n == NB_HELD) {            /* full: the oldest goes now */
                q = &s_held[s_held_head];
                handle(q->buf, q->n, &q->from);
                s_held_head = (s_held_head + 1) % NB_HELD; s_held_n--;
            }
            q = &s_held[(s_held_head + s_held_n) % NB_HELD];
            q->at = GetTickCount(); q->n = n; q->from = from; memcpy(q->buf, buf, (size_t)n);
            s_held_n++;
            continue;
        }
        handle(buf, n, &from);
    }
    while (s_held_n && GetTickCount() - s_held[s_held_head].at >= (DWORD)s_lag_ms) {
        nb_held *q = &s_held[s_held_head];
        handle(q->buf, q->n, &q->from);
        s_held_head = (s_held_head + 1) % NB_HELD; s_held_n--;
    }
}

/* rollback.356: the pad as the game itself reads it. DOA3's pad conversion
 * (sub_000A4E70) treats a stick within 0x2000 of center as centered, and
 * the six face / Black / White buttons under 0x20 and the triggers under
 * 0x80 as not pressed; so values there are zeroed before they are sent,
 * recorded and given to the game. A controller's stick noise had changed
 * the inputs on most polls (Matt's and Gultigargar's: 45-78 % of them, 5-8 %
 * once zeroed like this), and each change of a remote pad the other game
 * had guessed was a resim there. Idea from NoRain's doa3-re (rollback.c,
 * canonical); the thresholds checked against our sub_000A4E70. */
static void pad_as_game_reads(np_pad *p)
{
    int i;
    int16_t *ax[4] = { &p->lx, &p->ly, &p->rx, &p->ry };
    for (i = 0; i < 4; i++) {
        if (*ax[i] > -0x2000 && *ax[i] < 0x2000) *ax[i] = 0;
        /* rollback.358 (Matt): in a fight (the rollback window, where a
         * changed guess is a resim) a stick past the dead zone is all the
         * way over: the fight takes directions, so 30 % and 75 % forward are
         * the same input there, and a held stick's wandering reading no
         * longer counts as a new one. The menus keep the reading (some of
         * the game's code scales by it). */
        else if (s_fight_delay_wanted) *ax[i] = *ax[i] > 0 ? 0x7FFF : -0x7FFF;
    }
    /* the face / Black / White buttons: the game zeroes these itself, in
     * place, before anything reads them (sub_000A4E70 at 0x000A4EFB), so
     * Analog Mode's soft and hard presses (0x20 and up) pass unchanged.
     * rollback.357: the triggers are left alone: the game keeps their raw
     * values, and the noise was in the sticks anyway. */
    for (i = 0; i < 6; i++) if (p->analog[i] < 0x20) p->analog[i] = 0;
}
static void read_local(np_pad *p)
{
    XBOX_INPUT_STATE st;
    memset(p, 0, sizeof *p);
    memset(&st, 0, sizeof st);
    if (xbox_InputGetState(0, &st) == ERROR_SUCCESS)
        memcpy(p, (const uint8_t *)&st + 4, sizeof *p);
    pad_as_game_reads(p);   /* rollback.356 */
    {   /* 2.0.1.9: the high byte is CO-OP Tag Sparring's shared Stagger Escape */
        extern unsigned training_coop_pad_aux(void);
        p->buttons = (uint16_t)((p->buttons & 0x00FFu) | ((training_coop_pad_aux() & 0xFFu) << 8));
    }
}

/* One lockstep step: runs at the first controller read of a new frame. */
static void time_sync(void)
{
    s_adv_sum += s_adv; s_adv_n++;
}

/* rollback.118: rb116 (Matt and Gultigargar, 120 ms): Gultigargar's PC
 * runs the game at about 57.5 frames a second, so Matt's side, slowed only
 * while more than one poll ahead, stayed 1.3 polls ahead on average: all of
 * the predictions (1057 polls) and rollbacks were on Matt's side, none on
 * Gultigargar's. A side even with the other needs no predictions at that
 * ping with a delay of 5. Now the side ahead slows from a quarter of a poll
 * on, harder the further ahead it is: 6 % at 0.25, 10 % at one poll, up to
 * 20 %.
 * rollback.114: the frame pacer (recomp_manual.c d3d4134_pace) keeps an
 * absolute 60 Hz schedule, so time spent inside a frame (rb112's QPC wait)
 * only came out of the pacing sleep: Matt's side was slowed on 7179 of 7200
 * polls and still 2.6 polls ahead. The side ahead now lengthens its frame
 * period itself: 10 % (about 1.7 ms) while more than one poll ahead, so a
 * lead of a few polls is gone in under a second. */
long long netboot_pace_extra(long long period)
{
    float f;
    if (!s_on || s_gone || s_adv <= 0.25f) return 0;
    s_slowed++;
    f = 0.05f + 0.05f * s_adv;
    if (f > 0.2f) f = 0.2f;
    return (long long)((double)period * f);
}

/* rollback.261: frames this game's input takes to reach every other game
 * (a joiner's goes on from the host to the other joiners: rollback.257) */
static int path_need(void)
{
    return (int)ceilf((s_rtt + (s_slot != 0 && s_np > 2 && s_far_ms >= 0 ? (float)s_far_ms : 0.0f)) * 0.5f / 16.667f - 0.05f);
}
/* rollback.233: the fights' Auto delay (see s_fight_auto) */
static int fight_auto_target(void)
{
    int need, cap, d;
    if (!s_rtt_n) return s_delay_fight;
    /* rollback.257: a joiner's inputs reach the other joiners through the
     * host, the host's hop on to them added (4 players, rb256: Gultigargar's
     * Auto was 3 from his ping to Matt alone, and every game resimulated 5
     * or 6 frames several times a second, at half speed). The lowest
     * capacity among the games that resimulate them counts. */
    need = path_need();
    cap = s_peer_cap < 0 ? 1 : s_peer_cap;
    if (s_slot != 0 && s_np > 2 && s_far_cap >= 0 && s_far_cap < cap) cap = s_far_cap;
    /* rollback.353: a measured 0 counts (was raised to 1): a game that
     * cannot resimulate even one frame within a frame hitches on every
     * rollback, so its inputs get the whole trip covered. Puppy's rb330
     * session, both games 0 at 110-122 ms: Auto 3 against a one-way trip of
     * 4 frames; a rollback every 2.6 frames (1.6 frames, ~15 ms each), and
     * a quarter of the fight frames shown twice. Not measured yet: 1. */
    if (cap < 0) cap = 0;
    if (cap > 3) cap = 3;
    d = need - cap;
    if (d < 0) d = 0;
    d += s_fa_margin;   /* 2.0.1.8 */
    if (d > NB_MAX_DELAY) d = NB_MAX_DELAY;
    return d;
}
/* 2.0.1.8: s_fa_margin from the other game's waits at the prediction limit */
static void fight_auto_margin(uint32_t k)
{
    if (s_peer_limw >= 2) {
        s_fa_clean = 0;
        if (s_fa_margin < 3 && (!s_fa_margin_at || k - s_fa_margin_at >= 600u)) {
            s_fa_margin++;
            s_fa_margin_at = k;
            fprintf(stderr, "[NETBOOT] poll %u: fight delay Auto: the other game waited %d times in 300 polls with its "
                    "guesses used up (ping %.0f ms); margin +%d\n", k, s_peer_limw, s_rtt, s_fa_margin);
            fflush(stderr);
        }
    } else if (s_peer_limw == 0 && s_fa_margin > 0 && ++s_fa_clean >= 6) {
        s_fa_clean = 0;
        s_fa_margin--;
        s_fa_margin_at = k;
        fprintf(stderr, "[NETBOOT] poll %u: fight delay Auto: no waits at the prediction limit for 30 s (ping %.0f ms); "
                "margin +%d\n", k, s_rtt, s_fa_margin);
        fflush(stderr);
    }
}

static np_pad remote_value(int j, uint32_t k);
/* rollback.383: the session has ended (a player left, or the connection was
 * lost): the game stays paused there with the banner until the player
 * leaves (Esc > Online > Return to offline); spectators keep what came */
static void live_end_hold(void)
{
    DWORD last_present = GetTickCount();
    fprintf(stderr, "[NETBOOT] the session has ended: paused at poll %u\n", s_polls);
    fflush(stderr);
    InterlockedExchange(&g_ds_mute, 1);
    for (;;) {
        drain();
        spec_service();
        if (GetTickCount() - last_present > 50) { d3d8_PresentHold(); last_present = GetTickCount(); }
        doa3_pump_messages();
        Sleep(5);
    }
}

static void step(void)
{
    uint32_t k = s_polls;
    np_pad mine;
    if (s_spec) {   /* rollback.218 */
        np_pad p[NB_MAXP];
        int j;
        spec_step(k, p);
        for (j = 0; j < NB_MAXP; j++) s_cur[j] = p[j];
        s_polls = k + 1;
        for (j = 0; j < NB_MAXP; j++) s_have[j] = s_polls;
        s_unchecked = s_polls;
        return;
    }
    if (s_replay) {
        np_pad p[NB_MAXP];
        int j;
        view_controls(k);   /* rollback.330 */
        view_hold();
        memset(p, 0, sizeof p);
        if (!s_gone && (!s_rp_in || fread(p, sizeof(np_pad), (size_t)s_np, s_rp_in) != (size_t)s_np)) {
            s_gone = 1;
            fprintf(stderr, "[NETBOOT] replay: the recording ends at poll %u (%u polls ran on a stale guess first)\n", k, s_rp_wrong_n);
            fflush(stderr);
            {   /* rollback.200: a batch run quits when its replay ends */
                const char *e = getenv("DOA3_REPLAY_EXIT");
                if (e && e[0] == '1') {
                    fprintf(stderr, "[NETBOOT] replay: DOA3_REPLAY_EXIT, quitting\n");
                    fflush(stderr);
                    ExitProcess(0);
                }
            }
            view_end(k, "The replay has ended.");   /* rollback.381: paused there */
        }
        if (s_gone) memset(p, 0, sizeof p);
        for (j = 0; j < NB_MAXP; j++) s_cur[j] = p[j];
        for (j = 0; j < NB_MAXP; j++) s_in[j][k & (NB_RING - 1)] = p[j];   /* rollback.264: a forced rollback reads them back (remote_value) */
        {   /* rollback.265: DOA3_REPLAY_MISPREDICT=1 (with DOA3_REPLAY_FORCE_ROLLBACK):
             * where the fight window could roll this frame back, every other
             * player's input runs as a stale guess (theirs 6 polls earlier),
             * as a late input does live; the forced rollback after the frame
             * corrects it. Whatever a correction leaves behind then shows
             * against a plain replay. */
            static int s_mp = -1;
            if (s_mp < 0) { const char *e = getenv("DOA3_REPLAY_MISPREDICT"); s_mp = e && e[0] == '1';
                            if (s_mp) { fprintf(stderr, "[NETBOOT] replay: DOA3_REPLAY_MISPREDICT: the other players' inputs run 6 polls stale where the window can correct them\n"); fflush(stderr); } }
            if (s_rp_wrong_at != 0xFFFFFFFFu) {
                static unsigned s_told;
                if (s_told++ < 20) { fprintf(stderr, "[NETBOOT] replay: the stale guess at poll %u was never corrected\n", s_rp_wrong_at); fflush(stderr); }
                s_rp_wrong_at = 0xFFFFFFFFu;
            }
            if (s_mp && s_predict_ok && !s_gone && k >= 8) {
                int changed = 0;
                for (j = 0; j < s_np; j++) {
                    np_pad g;
                    if (j == s_slot) continue;
                    g = s_in[j][(k - 6) & (NB_RING - 1)];
                    if (memcmp(&g, &p[j], sizeof g) != 0) changed = 1;
                    s_cur[j] = g;
                    /* rollback.328: a prediction like a live one, so the
                     * window's own correction (net_correct, the settles, the
                     * undo) finds and fixes it, not only the forced
                     * rollback (which can skip a frame: a refusal, a restart;
                     * the guess then stood, and runs of the same test parted
                     * at different places) */
                    s_pred[j][k & (NB_RING - 1)] = g;
                    s_predicted[j][k & (NB_RING - 1)] = 1;
                }
                if (changed) { s_rp_wrong_at = k; s_rp_wrong_n++; }
            }
        }
        s_polls = k + 1;
        /* rollback.132: every poll counts as confirmed and checked, so the
         * fight window's settle (at a K.O. or a frame it cannot resimulate)
         * does not wait for a network that is not there (rb131: "lost the
         * connection" soon after the first round started) */
        for (j = 0; j < NB_MAXP; j++) s_have[j] = s_polls;
        {   /* rollback.328: not past a guess still to be checked */
            uint32_t q, lo = s_polls;
            for (j = 0; j < s_np; j++) {
                if (j == s_slot) continue;
                for (q = s_unchecked; q < s_polls && q - s_unchecked < NB_RING; q++)
                    if (s_predicted[j][q & (NB_RING - 1)]) { if (q < lo) lo = q; break; }
            }
            s_unchecked = lo;
        }
        s_last_rx = GetTickCount();
        if (s_polls % 3600u == 0) { fprintf(stderr, "[NETBOOT] replay: poll %u\n", s_polls); fflush(stderr); }
        return;
    }
    if (s_gone) live_end_hold();   /* rollback.383 */
    time_sync();
    {   static uint32_t s_resim_hi;   /* rollback.261: a poll run for the first time starts its count */
        if (k >= s_resim_hi || s_resim_hi - k > NB_RING) { s_resims[k & (NB_RING - 1)] = 0; s_resim_hi = k + 1; } }
    /* rollback.190: the delay for where the game is (menus or fight),
     * changed only on a new poll (never on one run again after an undone
     * frame, whose inputs were sent already). Lower: the inputs already
     * scheduled are used up first. Higher: the polls in between repeat this
     * input. */
    if (s_fight_auto) {   /* rollback.233 */
        if (s_fight_delay_wanted && !s_fa_prev_wanted) { s_delay_fight = fight_auto_target(); s_fa_at = k; }
        else if (s_fight_delay_wanted && k - s_fa_at >= 300u) {
            int t;
            fight_auto_margin(k);   /* 2.0.1.8 */
            t = fight_auto_target();
            s_fa_at = k;
            if (t > s_delay_fight) s_delay_fight++;
            else if (t < s_delay_fight) s_delay_fight--;
        }
        s_fa_prev_wanted = s_fight_delay_wanted;
    }
    if (s_np > 2 && s_rtt_n && !s_fight_delay_wanted && k - s_ma_at >= 120u) {
        /* rollback.261: four players, the menus (lockstep): every game waits
         * each poll for every player's input, and a joiner's takes the host's
         * hop on as well; the delay set at the start (from one ping: 2 in
         * rb260's session) left every game waiting most frames. It follows
         * the longest path plus a frame, a frame at a time, every 2 s. */
        int t = path_need() + 1;
        s_ma_at = k;
        if (t > NB_MAX_DELAY) t = NB_MAX_DELAY;
        if (t > s_delay_menu) s_delay_menu++;
        else if (t + 1 < s_delay_menu) s_delay_menu--;
    }
    if (k + (uint32_t)s_delay + 1 > s_local_n) {
        int want = s_fight_delay_wanted ? s_delay_fight : s_delay_menu;
        if (want != s_delay) {
            if (s_fight_delay_wanted && s_fight_auto)   /* 2.0.1.8: what Auto went on */
                fprintf(stderr, "[NETBOOT] poll %u: input delay %d -> %d (fight; Auto: ping %.0f ms, the other game "
                        "resimulates %d frames within one, margin +%d)\n", k, s_delay, want, s_rtt, s_peer_cap, s_fa_margin);
            else
                fprintf(stderr, "[NETBOOT] poll %u: input delay %d -> %d (%s)\n", k, s_delay, want,
                        s_fight_delay_wanted ? "fight" : "menus");
            fflush(stderr);
            s_delay = want;
        }
    }
    /* rollback.117: a poll run again after an undone frame reuses the input
     * this side already produced (and sent) for it */
    if (k + (uint32_t)s_delay + 1 > s_local_n) {
        read_local(&mine);
        while (s_local_n < k + (uint32_t)s_delay) s_local[(s_local_n++) & (NB_RING - 1)] = mine;
        s_local[(k + (uint32_t)s_delay) & (NB_RING - 1)] = mine;
        s_local_n = k + (uint32_t)s_delay + 1;
    }
    left_fill();   /* rollback.383 */
    if (s_vacant) {   /* rollback.334: the empty slot's neutral pads, as far as ours */
        int j;
        for (j = 0; j < s_np; j++)
            if (VACANT(j)) {
                while (s_have[j] < s_local_n) { memset(&s_in[j][s_have[j] & (NB_RING - 1)], 0, sizeof(np_pad)); s_have[j]++; }
            }
    }
    send_inputs();
    if (++s_wait_window_polls >= 300) { s_wait_recent = s_wait_window; s_wait_window = 0; s_wait_window_polls = 0;
                                        s_rb_recent = s_rb_window; s_rb_window = 0;
                                        s_limit_recent = s_limit_window; s_limit_window = 0; }
    drain();
    spec_service();   /* rollback.218 */
    if (!s_gone && confirmed_n() <= k && s_predict_ok && k - confirmed_n() < NB_PREDICT_MAX) {
        /* rollback.106: run on a prediction, their last known input
         * (rollback.251: for each player whose input is not in yet) */
        int j;
        for (j = 0; j < s_np; j++) {
            uint32_t r = k & (NB_RING - 1);
            if (j == s_slot) { s_cur[j] = s_local[r]; continue; }
            if (k < s_have[j]) { s_cur[j] = s_in[j][r]; s_predicted[j][r] = 0; continue; }
            s_pred[j][r] = remote_value(j, k);
            s_predicted[j][r] = 1;
            s_cur[j] = s_pred[j][r];
        }
        s_predicted_polls++;
        s_polls = k + 1;
        rec_flush();
        poll_summary();   /* 2.0.1.8: a poll run on guesses counts too */
        return;
    }
    if (!s_gone && confirmed_n() <= k) {
        DWORD t0 = GetTickCount(), last_present = t0;
        s_waits++;
        s_wait_window++;
        if (s_predict_ok && k - confirmed_n() >= NB_PREDICT_MAX) { s_limit_window++; s_limit_waits++; }   /* 2.0.1.8 */
        for (;;) {
            DWORD now;
            drain();
            if (confirmed_n() > k || s_gone) break;
            spec_service();
            now = GetTickCount();
            if (now - s_last_send >= NB_RESEND_MS) send_inputs();
            if (now - t0 > NB_STALL_MS) s_stalling = 1;
            if (tick_diff(now, oldest_rx()) > (int32_t)NB_TIMEOUT_MS && left_timed_out()) continue;   /* rollback.383 */
            if (tick_diff(now, oldest_rx()) > (int32_t)NB_TIMEOUT_MS) {
                s_gone = 1;
                banner(s_np > 2 ? "Lost the connection to a player. Netplay has ended."
                                : "Lost the connection to the other player. Netplay has ended.", 0);
                fprintf(stderr, "[NETBOOT] connection lost at poll %u\n", k);
                fflush(stderr);
                if (s_slot == 0) { send_pkt(NB_BYE, NULL, 0); send_pkt(NB_BYE, NULL, 0); }   /* rollback.251 */
                break;
            }
            if (now - last_present > 50) { d3d8_PresentHold(); last_present = now; }
            doa3_pump_messages();
            Sleep(1);
        }
        {   uint32_t w = GetTickCount() - t0;
            if (w > s_max_wait_ms) s_max_wait_ms = w; }
        s_stalling = 0;
    }
    {
        int j;
        uint32_t r = k & (NB_RING - 1);
        for (j = 0; j < s_np; j++) {
            if (j == s_slot) { s_cur[j] = s_local[r]; continue; }
            if (s_gone && k >= s_have[j]) memset(&s_cur[j], 0, sizeof(np_pad));   /* a player gone reads at rest */
            else s_cur[j] = s_in[j][r];
            s_predicted[j][r] = 0;
        }
        if (s_unchecked == k) s_unchecked = k + 1;   /* rollback.106: confirmed as it ran */
    }
    s_polls = k + 1;
    rec_flush();
    poll_summary();
}

/* The minute's summary, every 3600 polls. 2.0.1.8: it was printed only when
 * poll 3600, 7200, ... ran on confirmed inputs, so a session that ran those
 * on guesses (most of a fight with a low delay) had none (Matt's co-op
 * survival log, 10300 polls: not one). Now from either path, once each. */
static void poll_summary(void)
{
    static uint32_t s_next = 3600u;
    if (s_polls < s_next) return;
    s_next = (s_polls / 3600u + 1u) * 3600u;
    fprintf(stderr, "[NETBOOT] poll %u: waited on %llu polls (longest %u ms; %llu at the prediction limit), %u hash checks matched%s; "
            "%u fight checks matched, %u differed; "
            "%llu polls predicted, %u rollbacks (%u frames, longest %u), %u hash checks skipped on predictions; "
            "ahead of the other side by %.2f polls on average, slowed %u polls\n",
            s_polls, s_waits, s_max_wait_ms, s_limit_waits, s_hash_ok, s_game_desync ? ", OUT OF SYNC" : s_desync ? ", drawing state differs" : "",
            s_fh_ok, s_fh_bad,
            s_predicted_polls, s_rb_count, s_rb_frames, s_rb_max, s_hash_skipped,
            s_adv_n ? s_adv_sum / s_adv_n : 0.0, s_slowed);
    s_adv_sum = 0; s_adv_n = 0; s_slowed = 0;
    if (s_fight_auto)
        fprintf(stderr, "[NETBOOT] fight delay Auto: ping %.0f ms%s; frames resimulated within one frame: the other game %d, this one %d; "
                "fight delay %d, margin +%d (the other side's input delay right now: %d)\n", s_rtt,
                s_slot != 0 && s_np > 2 && s_far_ms >= 0 ? " (and on from the host to the others, added)" : "",
                s_peer_cap, s_my_cap, s_delay_fight, s_fa_margin, s_peer_delay);
    fflush(stderr);
}

/* ── public ──────────────────────────────────────────────────────────── */

int netboot_active(void) { return s_on; }

/* rollback.246: a name on the command line, as hex ("-": none) */
static void name_hex(const char *in, char *out, size_t cap)
{
    size_t i, o = 0;
    if (!in[0]) { _snprintf(out, cap - 1, "-"); out[cap - 1] = 0; return; }
    for (i = 0; in[i] && o + 3 < cap; i++) o += (size_t)_snprintf(out + o, cap - o - 1, "%02X", (unsigned char)in[i]);
    out[o] = 0;
}
static void name_unhex(const char *in, char *out, size_t cap)
{
    size_t o = 0;
    unsigned v;
    while (in[0] && in[1] && o + 1 < cap && sscanf(in, "%2x", &v) == 1) {
        out[o++] = (v >= 0x20 && v < 0x7F) ? (char)v : '?';
        in += 2;
    }
    out[o] = 0;
}
static int s_next_slot = 1;   /* rollback.251: the joiner's player for netboot_relaunch */
void netboot_set_slot(int slot, int players) { s_next_slot = slot >= 1 && slot < NB_MAXP ? slot : 1; (void)players; }
void netboot_set_names4(const char *const names[4])
{
    int k;
    for (k = 0; k < NB_MAXP; k++) { _snprintf(s_names[k], sizeof s_names[k] - 1, "%s", names[k] ? names[k] : ""); s_names[k][sizeof s_names[k] - 1] = 0; }
}
void netboot_set_names(const char *host, const char *join)
{
    _snprintf(s_names[0], sizeof s_names[0] - 1, "%s", host ? host : ""); s_names[0][sizeof s_names[0] - 1] = 0;
    _snprintf(s_names[1], sizeof s_names[1] - 1, "%s", join ? join : ""); s_names[1][sizeof s_names[1] - 1] = 0;
}

static char s_rp_path[MAX_PATH];   /* rollback.382: the replay playing, for Restart replay */
int netboot_parse_args(int argc, char **argv)
{
    int i;
    {   const char *rp = getenv("DOA3_NETPLAY_REPLAY");
        for (i = 1; i + 1 < argc; i++)   /* rollback.196: the Replays screen's restart */
            if (strcmp(argv[i], "--replay") == 0) rp = argv[i + 1];
        if (rp && rp[0]) {
            nb_rec_hdr h;
            _snprintf(s_rp_path, sizeof s_rp_path - 1, "%s", rp); s_rp_path[sizeof s_rp_path - 1] = 0;   /* rollback.382: Restart replay */
            s_rp_in = fopen(rp, "rb");
            if (!s_rp_in || fread(&h, sizeof h, 1, s_rp_in) != 1 || h.magic != NB_REC_MAGIC || h.version < 1 || h.version > 4) {
                MessageBoxA(NULL, "Netplay replay: the recording could not be read.", DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
                if (s_rp_in) fclose(s_rp_in);
                s_rp_in = NULL;
                return 0;
            }
            coop_from_byte(h.coop);   /* rollback.234 */
            {   extern int doa2u_imported(void);   /* rollback.401 */
                if (s_d2 && !doa2u_imported()) {
                    MessageBoxA(NULL, "This replay uses the DOA2 Ultimate costumes. See the Game menu to import them.",
                                DOA3_GAME_TITLE, MB_OK | MB_ICONINFORMATION);
                    fclose(s_rp_in); s_rp_in = NULL;
                    return 0;
                }
            }
            {   extern int doa3pp_costumes_imported(void);   /* rollback.474 */
                if (s_pp3 && !doa3pp_costumes_imported()) {
                    MessageBoxA(NULL, "This replay uses the DEAD OR ALIVE 3++ costumes. See the Game menu to import them.",
                                DOA3_GAME_TITLE, MB_OK | MB_ICONINFORMATION);
                    fclose(s_rp_in); s_rp_in = NULL;
                    return 0;
                }
            }
            s_np = s_room_four ? 4 : 2;   /* rollback.251 */
            if (h.version >= 2) {   /* rollback.246: the names */
                nb_rec_names nm;
                if (fread(&nm, sizeof nm, 1, s_rp_in) == 1) {
                    memcpy(s_names, nm.name, sizeof nm.name);
                    s_names[0][23] = s_names[1][23] = 0;
                }
            }
            if (h.version >= 3) {   /* rollback.251: players 3 and 4 */
                nb_rec_more mo;
                if (fread(&mo, sizeof mo, 1, s_rp_in) == 1 && s_np == 4) {
                    s_sub[2] = mo.sub[0]; s_sub[3] = mo.sub[1]; s_cfg[2] = mo.cfg[0]; s_cfg[3] = mo.cfg[1];
                    memcpy(s_names[2], mo.name, sizeof mo.name);
                    s_names[2][23] = s_names[3][23] = 0;
                }
            } else s_np = 2;
            if (h.version >= 4) {   /* 2.0.0: the game version (netboot_play_replay restarted as it) */
                nb_rec_game g;
                if (fread(&g, sizeof g, 1, s_rp_in) == 1 && g.game && (int)g.game - 1 != doa3_version_running())
                    fprintf(stderr, "[NETBOOT] replay: recorded on another game version; it may not repeat\n");
            }
            if (h.build != netplay_build_stamp()) {
                fprintf(stderr, "[NETBOOT] replay: recorded with build %08X, this is %08X; it may not repeat\n",
                        h.build, netplay_build_stamp());
            }
            s_on = 1; s_replay = 1; s_is_host = 1;
            s_delay = h.delay;
            s_delay_menu = s_delay_fight = s_delay;
            s_sub[0] = h.sub[0]; s_sub[1] = h.sub[1];
            s_cfg[0] = h.cfg[0]; s_cfg[1] = h.cfg[1];
            strncpy(s_peer_str, "(recording)", sizeof s_peer_str - 1);
            put_env("DOA3_ROLLBACK_TASKS", "1");
            put_env("DOA3_ROLLBACK_WORKERS", "1");
            put_env("DOA3_ROLLBACK_STREAM_WORKERS", "1");
            put_env("DOA3_DET_BOOT", "1");
            put_env("DOA3_NETPLAY_PROFILE", "1");
            {   const char *b = getenv("DOA3_REPLAY_BLOCKS");
                s_rp_blocks_every = b ? (unsigned)atoi(b) : 0; }
            fprintf(stderr, "[NETBOOT] replay of %s from boot (delay %u, types %02X %02X)%s\n", rp, (unsigned)h.delay,
                    h.sub[0], h.sub[1], s_rp_blocks_every ? ", block hashes to doa3_replay_blocks.bin" : "");
            fflush(stderr);
            return 1;
        }
    }
    for (i = 1; i + 1 < argc; i++) {   /* rollback.221: "--watch <relay id> [port]": from the lobby's relay */
        unsigned long id;
        if (strcmp(argv[i], "--watch") != 0) continue;
        id = strtoul(argv[i + 1], NULL, 10);
        if (!id) return 0;
        s_spec_relay = (uint32_t)id;
        s_on = 1; s_replay = 1; s_spec = 1; s_is_host = 1;
        s_local_port = 0;
        if (i + 2 < argc && argv[i + 2][0] >= '0' && argv[i + 2][0] <= '9') {
            int p = atoi(argv[i + 2]);
            if (p > 0 && p < 65536) s_local_port = (unsigned short)p;
        }
        s_delay = s_delay_menu = s_delay_fight = 0;
        strncpy(s_peer_str, "the lobby", sizeof s_peer_str - 1);
        put_env("DOA3_ROLLBACK_TASKS", "1");
        put_env("DOA3_ROLLBACK_WORKERS", "1");
        put_env("DOA3_ROLLBACK_STREAM_WORKERS", "1");
        put_env("DOA3_DET_BOOT", "1");
        put_env("DOA3_NETPLAY_PROFILE", "1");
        {   const char *same = getenv("DOA3_NETPLAY_SAME_PC");
            if (same && same[0] == '1') {
                extern int doa3_log_enabled(void);
                put_env("DOA3_NETPLAY_SLOT", "SPEC");
                if (doa3_log_enabled()) {
                    freopen("doa3_log_netplay_spec.txt", "w", stderr);
                    fprintf(stderr, "[DOA3] netplay log (spectator)\n");
                }
            }
        }
        fprintf(stderr, "[NETBOOT] spectating the lobby's relay %u\n", s_spec_relay);
        fflush(stderr);
        return 1;
    }
    for (i = 1; i + 1 < argc; i++) {   /* rollback.218: "--spectate <host's code>" */
        if (strcmp(argv[i], "--spectate") != 0) continue;
        s_spec_ncand = join_code_parse_tok(argv[i + 1], 7000, s_spec_cand, JOIN_CODE_MAX_EP, &s_sess_token);
        if (s_spec_ncand <= 0) {
            MessageBoxA(NULL, "Spectating: that is not a host's code.", DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
            return 0;
        }
        s_on = 1; s_replay = 1; s_spec = 1; s_is_host = 1;
        s_local_port = 0;            /* any port: a spectator is only ever answered */
        if (i + 2 < argc && argv[i + 2][0] >= '0' && argv[i + 2][0] <= '9') {   /* rollback.220: the lobby's port */
            int p = atoi(argv[i + 2]);
            if (p > 0 && p < 65536) s_local_port = (unsigned short)p;
        }
        s_delay = s_delay_menu = s_delay_fight = 0;
        strncpy(s_peer_str, "(the host)", sizeof s_peer_str - 1);
        put_env("DOA3_ROLLBACK_TASKS", "1");
        put_env("DOA3_ROLLBACK_WORKERS", "1");
        put_env("DOA3_ROLLBACK_STREAM_WORKERS", "1");
        put_env("DOA3_DET_BOOT", "1");
        put_env("DOA3_NETPLAY_PROFILE", "1");
        {   /* DOA3_NETPLAY_SAME_PC=1: its own E: and log beside a host and joiner on this PC */
            const char *same = getenv("DOA3_NETPLAY_SAME_PC");
            if (same && same[0] == '1') {
                extern int doa3_log_enabled(void);
                put_env("DOA3_NETPLAY_SLOT", "SPEC");
                if (doa3_log_enabled()) {
                    freopen("doa3_log_netplay_spec.txt", "w", stderr);
                    fprintf(stderr, "[DOA3] netplay log (spectator)\n");
                }
            }
        }
        fprintf(stderr, "[NETBOOT] spectating with code %s\n", argv[i + 1]);
        fflush(stderr);
        return 1;
    }
    for (i = 1; i + 5 < argc; i++) {
        if (strcmp(argv[i], "--netboot") != 0) continue;
        {
            const char *role = argv[i + 1], *peer = argv[i + 3];
            unsigned port = (unsigned)atoi(argv[i + 2]);
            int npeer = 0, bad = 0;
            if (!port || port > 65535) break;
            {   /* rollback.251: "addr:port[,addr:port...]": the host's peers in slot order (1, 2, 3); a joiner's, the host */
                const char *q = peer;
                while (*q && npeer < NB_MAXP - 1) {
                    char one[64], host[64];
                    const char *end = strchr(q, ','), *colon;
                    size_t l = end ? (size_t)(end - q) : strlen(q), hl;
                    if (l == 0 || l >= sizeof one) { bad = 1; break; }
                    memcpy(one, q, l); one[l] = 0;
                    colon = strrchr(one, ':');
                    hl = colon ? (size_t)(colon - one) : 0;
                    if (!colon || hl == 0 || hl >= sizeof host) { bad = 1; break; }
                    memcpy(host, one, hl); host[hl] = 0;
                    memset(&s_pr[npeer].a, 0, sizeof s_pr[npeer].a);
                    s_pr[npeer].a.sin_family = AF_INET;
                    s_pr[npeer].a.sin_port = htons((unsigned short)atoi(colon + 1));
                    if (inet_pton(AF_INET, host, &s_pr[npeer].a.sin_addr) != 1) { bad = 1; break; }
                    npeer++;
                    if (!end) break;
                    q = end + 1;
                }
            }
            if (bad || !npeer) break;
            s_peer = s_pr[0].a;
            s_is_host = strcmp(role, "host") == 0;
            s_slot = s_is_host ? 0 : 1;
            if (s_is_host) {   /* peers 0..n-1 are slots 1..n */
                int k;
                for (k = npeer; k > 0; k--) s_pr[k].a = s_pr[k - 1].a;
                memset(&s_pr[0].a, 0, sizeof s_pr[0].a);
            }
            s_local_port = (unsigned short)port;
            s_token = (uint32_t)strtoul(argv[i + 4], NULL, 16);
            s_delay = atoi(argv[i + 5]);
            if (s_delay < 0) s_delay = 0;   /* rollback.168: 0 frames allowed */
            if (s_delay > NB_MAX_DELAY) s_delay = NB_MAX_DELAY;
            {   /* rollback.190: "menus:fight" */
                const char *c = strchr(argv[i + 5], ':');
                s_delay_fight = c ? atoi(c + 1) : s_delay;
                if (s_delay_fight < 0) {   /* rollback.233: -1 = Auto (set when a fight starts) */
                    s_fight_auto = 1;
                    s_delay_fight = s_delay > 2 ? s_delay - 2 : 0;
                }
                if (s_delay_fight > NB_MAX_DELAY) s_delay_fight = NB_MAX_DELAY;
            }
            s_delay_menu = s_delay;
            s_coop = i + 6 < argc && strcmp(argv[i + 6], "coop") == 0;
            {   /* rollback.218: "code <the host's code>", for the spectators */
                int j;
                for (j = i + 6; j + 1 < argc; j++) {
                    if (strcmp(argv[j], "code") == 0) {
                        join_endpoint eps[JOIN_CODE_MAX_EP];
                        strncpy(s_spec_code, argv[j + 1], sizeof s_spec_code - 1);
                        s_spec_code[sizeof s_spec_code - 1] = 0;
                        join_code_parse_tok(s_spec_code, 7000, eps, JOIN_CODE_MAX_EP, &s_sess_token);   /* rollback.220 */
                    }
                    if (strcmp(argv[j], "names") == 0 && j + 2 < argc) {   /* rollback.246 */
                        name_unhex(argv[j + 1], s_names[0], sizeof s_names[0]);
                        name_unhex(argv[j + 2], s_names[1], sizeof s_names[1]);
                        if (j + 4 < argc && argv[j + 3][0] != ' ' && strcmp(argv[j + 3], "slot") != 0) {   /* rollback.251 */
                            name_unhex(argv[j + 3], s_names[2], sizeof s_names[2]);
                            name_unhex(argv[j + 4], s_names[3], sizeof s_names[3]);
                        }
                    }
                    if (strcmp(argv[j], "slot") == 0 && j + 1 < argc && !s_is_host) {   /* rollback.251: a joiner's player */
                        int sl = atoi(argv[j + 1]);
                        if (sl >= 1 && sl < NB_MAXP) s_slot = sl;
                    }
                    if (strcmp(argv[j], "doa2u") == 0) s_d2 = 1;   /* rollback.401 */
                    if (strcmp(argv[j], "pp3cos") == 0) s_pp3 = 1;   /* rollback.474 */
                    if (strcmp(argv[j], "room") == 0) {   /* rollback.234 */
                        s_room = atoi(argv[j + 1]);
                        if (s_room < 0 || s_room > 6) s_room = -1;
                        s_room_four = j + 2 < argc && (strcmp(argv[j + 2], "4") == 0 || strcmp(argv[j + 2], "3") == 0);   /* rollback.236: " room <type> <players>" */
                        s_vacant = j + 2 < argc && strcmp(argv[j + 2], "3") == 0 ? 8u : 0u;   /* rollback.334 */
                    }
                    if (strcmp(argv[j], "lobby") == 0 && j + 2 < argc) {   /* rollback.220: "lobby <private> <pin>" */
                        s_lb_on = 1;
                        s_lb_priv = atoi(argv[j + 1]) & 3;   /* rollback.244: bit 1 watching open */
                        s_lb_pin = atoi(argv[j + 2]);
                        if (s_lb_pin < 0 || s_lb_pin > 9999) { s_lb_pin = 0; s_lb_priv = 0; }
                        if (j + 4 < argc) {   /* rollback.226: "<type> <players>" */
                            s_lb_type = atoi(argv[j + 3]);
                            s_lb_players = atoi(argv[j + 4]) == 4 ? 4 : atoi(argv[j + 4]) == 3 ? 3 : 2;   /* rollback.334 */
                        }
                    }
                }
            }
            strncpy(s_peer_str, peer, sizeof s_peer_str - 1);
            s_np = s_room_four ? 4 : 2;   /* rollback.251 */
            if (s_slot >= s_np) s_slot = 1;
        }
        s_on = 1;
        s_my_key = netboot_player_key();   /* rollback.196 */
        /* the netplay profile: controlled clock from boot, fixed dip
         * switches, a fresh E: (HDD\NETPLAY), restorable tasks and workers */
        put_env("DOA3_ROLLBACK_TASKS", "1");
        put_env("DOA3_ROLLBACK_WORKERS", "1");
        put_env("DOA3_ROLLBACK_STREAM_WORKERS", "1");
        put_env("DOA3_DET_BOOT", "1");
        put_env("DOA3_NETPLAY_PROFILE", "1");
        {   /* rollback.94: DOA3_NETPLAY_SAME_PC=1 (development: two games in
             * one folder) gives each role its own E: (HDD\NETPLAY\HOST or
             * JOIN) and its own log; off by default */
            const char *same = getenv("DOA3_NETPLAY_SAME_PC");
            if (same && same[0] == '1') {
                extern int doa3_log_enabled(void);
                put_env("DOA3_NETPLAY_SLOT", s_is_host ? "HOST" : "JOIN");
                if (doa3_log_enabled()) {
                    freopen(s_is_host ? "doa3_log_netplay_host.txt" : "doa3_log_netplay_join.txt", "w", stderr);
                    fprintf(stderr, "[DOA3] netplay log (%s)\n", s_is_host ? "host" : "joiner");
                }
            }
        }
        {   char who[160];   /* rollback.354: the others by name, not address */
        fprintf(stderr, "[NETBOOT] netplay from boot as the %s, with %s, UDP port %u, input delay %d in the menus, %s%d in fights%s, room type %d\n",
                s_is_host ? "host (port 1)" : "joiner (port 2)", log_others(who, sizeof who), (unsigned)s_local_port, s_delay,
                s_fight_auto ? "Auto (from the ping and the other PC's resimulation speed; starting at) " : "", s_delay_fight,
                s_coop ? ", Co-Op session" : "", s_room); }
        fflush(stderr);
        return 1;
    }
    return 0;
}

/* rollback.99: Player 1's controller settings from this player's own save.
 * The save block (0x59D088 in guest RAM, the file's first 0x3C34 bytes;
 * 0x3C34 is the signature) keeps, per player n = 0..3:
 *   +0x0F + n*10  ten bytes, the action of each button R, L, White, Black, Y,
 *                 X, B, A, -, - (FREE SETTINGS; the other types keep the
 *                 TYPE A layout there),
 *   +0x4E + n     vibration, +0x3AB9 + n analog, +0x3BF5 + n type
 *                 (0-3 TYPE A-D, 4 FREE SETTINGS).
 * Found from Matt's saves that differ in one P1 setting each. */
#define SAVE_SIZE        0x3C48u
#define SAVE_AUDIO_MUSIC 0x0Cu   /* 0x59D094: Music volume percent (0-100, default 80) */
#define SAVE_AUDIO_SFX   0x0Du   /* 0x59D095: Sound effects volume percent (0-100, default 80) */
#define SAVE_AUDIO_VOICE 0x0Eu   /* 0x59D096: Voice volume percent (0-100, default 80) */
#define SAVE_MAP         0x0Fu
#define SAVE_VIB         0x4Eu
#define SAVE_ANALOG      0x3AB9u
#define SAVE_TYPE        0x3BF5u

/* Read this PC's own offline DOA3SAVE.DAT audio channel levels (Music, SFX,
 * Voice). Purely local: never sent over the network or written to replays. */
static int read_own_audio(unsigned char out[3])
{
    extern void xbox_path_offline_save(wchar_t *out_path, size_t cap);
    wchar_t path[MAX_PATH];
    unsigned char *b = (unsigned char *)malloc(SAVE_SIZE + 1);
    FILE *f;
    size_t n = 0;
    int ok = 0;
    if (!b) return 0;
    xbox_path_offline_save(path, MAX_PATH);
    f = _wfopen(path, L"rb");
    if (f) { n = fread(b, 1, SAVE_SIZE + 1, f); fclose(f); }
    if (n == SAVE_SIZE && !memcmp(b + 0x3BFA, "DEAD OR ALIVE 3", 16)) {
        out[0] = b[SAVE_AUDIO_MUSIC] <= 100 ? b[SAVE_AUDIO_MUSIC] : 80;
        out[1] = b[SAVE_AUDIO_SFX]   <= 100 ? b[SAVE_AUDIO_SFX]   : 80;
        out[2] = b[SAVE_AUDIO_VOICE] <= 100 ? b[SAVE_AUDIO_VOICE] : 80;
        ok = 1;
    }
    free(b);
    return ok;
}
static void read_own_config(nb_pcfg *c)
{
    extern void xbox_path_offline_save(wchar_t *out, size_t cap);
    wchar_t path[MAX_PATH];
    unsigned char *b = (unsigned char *)malloc(SAVE_SIZE + 1);
    FILE *f;
    size_t n = 0;
    memset(c, 0, sizeof *c);
    if (!b) return;
    xbox_path_offline_save(path, MAX_PATH);
    f = _wfopen(path, L"rb");
    if (f) { n = fread(b, 1, SAVE_SIZE + 1, f); fclose(f); }
    if (n == SAVE_SIZE && !memcmp(b + 0x3BFA, "DEAD OR ALIVE 3", 16) && b[SAVE_TYPE] <= 4) {
        memcpy(c->map, b + SAVE_MAP, sizeof c->map);
        c->type = b[SAVE_TYPE]; c->vib = b[SAVE_VIB] ? 1 : 0; c->analog = b[SAVE_ANALOG] ? 1 : 0;
        c->valid = 1;
    }
    fprintf(stderr, "[NETBOOT] own controller settings: %s (type %u, vibration %u, analog %u)\n",
            c->valid ? "from DOA3SAVE.DAT" : "no offline save, the game's defaults", c->type, c->vib, c->analog);
    fflush(stderr);
    free(b);
}

/* rollback.99: right after the boot loader (0x87420 -> 0x20DE0) has filled
 * the save block, each player's own settings go to their port's slot, on
 * both games at the same point of the boot. */
/* rollback.245: the room type's match settings, written into the save block
 * with the controller settings (the same point of the boot on every game,
 * replays and spectators included: the type travels in the coop byte).
 * Options > Game Settings (sub_000C0700) edits, and these copies follow:
 *   Difficulty 0x59D088 (0-3, Easy..Very Hard) -> 0x59D08A, 0x59D08B, 0x59D08C
 *   Match point 0x59D0C6 (0-4: 1..5, table 0x302F30) -> 0x59D0CA
 *   Life gauge 0x59D0C2 (0-4: 200, 220, 240, 270, 300, table 0x302F08)
 *              -> 0x59D0C4, 0x59D0C3, 0x59D0C1
 *   Round time 0x59D08E (0-5: 30, 40, 50, 60, 99, none, table 0x302F28)
 *              -> 0x59D092, 0x59D091 */
static void room_match_settings(unsigned char *blk)
{
    int diff = -1, match = -1, life = -1, round = -1;
    switch (s_room) {
    case LOBBY_TYPE_SINGLES: case LOBBY_TYPE_FREEPLAY: match = 2; life = 4; round = 3; break;   /* 3 points, largest, 60 */
    case LOBBY_TYPE_TAG:       match = 1; life = 4; round = 4; break;                          /* 2 points, largest, 99 */
    case LOBBY_TYPE_SURVIVAL: diff = 3; life = 4; break;                                     /* Very Hard, largest */
    default: return;                                                                          /* Time Attack, Sparring: as saved */
    }
    if (diff >= 0) blk[0x00] = blk[0x02] = blk[0x03] = blk[0x04] = (unsigned char)diff;
    if (match >= 0) blk[0x3E] = blk[0x42] = (unsigned char)match;
    if (life >= 0) blk[0x3A] = blk[0x3C] = blk[0x3B] = blk[0x39] = (unsigned char)life;
    if (round >= 0) blk[0x06] = blk[0x0A] = blk[0x09] = (unsigned char)round;
    fprintf(stderr, "[NETBOOT] room type %d: match settings difficulty %d, match point %d, life gauge %d, round time %d (indexes; -1 as saved)\n",
            s_room, diff, match, life, round);
}

int netboot_apply_save_config(void)
{
    unsigned char *blk;
    int p;
    if (!s_on) return 0;
    blk = (unsigned char *)xbox_GetMemoryBase() + 0x59D088u;
    room_match_settings(blk);   /* rollback.245 */
    /* Apply this PC's own offline Music/SFX/Voice levels in all non-Free-Play
     * netplay rooms and for all spectators/replays. Purely local; audio volume
     * bytes and derived audio-only globals are masked in hash_canonical(). */
    if (s_room != LOBBY_TYPE_FREEPLAY || s_spec || s_replay) {
        unsigned char aud[3];
        if (read_own_audio(aud)) {
            blk[SAVE_AUDIO_MUSIC] = aud[0];
            blk[SAVE_AUDIO_SFX]   = aud[1];
            blk[SAVE_AUDIO_VOICE] = aud[2];
            fprintf(stderr, "[NETBOOT] local audio channels from DOA3SAVE.DAT: music %u, sfx %u, voice %u\n",
                    (unsigned)aud[0], (unsigned)aud[1], (unsigned)aud[2]);
        }
    }
    for (p = 0; p < s_np; p++) {   /* rollback.251: every player's port */
        const nb_pcfg *c = &s_cfg[p];
        unsigned i;
        if (!c->valid) continue;
        for (i = 0; i < sizeof c->map; i++) blk[SAVE_MAP + p * 10 + i] = c->map[i];
        blk[SAVE_VIB + p] = c->vib;
        blk[SAVE_ANALOG + p] = c->analog;
        blk[SAVE_TYPE + p] = c->type;
    }
    fprintf(stderr, "[NETBOOT] controller settings: player 1 %s type %u, player 2 %s type %u\n",
            s_cfg[0].valid ? "save" : "default", s_cfg[0].type, s_cfg[1].valid ? "save" : "default", s_cfg[1].type);
    fflush(stderr);
    return s_cfg[0].valid || s_cfg[1].valid || (s_np == 4 && (s_cfg[2].valid || s_cfg[3].valid));   /* rollback.103: the caller rebuilds the maps */
}

int netboot_connect(void)
{
    WSADATA w;
    struct sockaddr_in a;
    u_long nb = 1;
    DWORD t0, last = 0;
    int tries;
    if (!s_on) return 1;
    if (s_replay && !s_spec) {
        /* 2.1.0.44 (Matt): no notice ("Running a recorded session.") */
        return 1;
    }
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) {
        MessageBoxA(NULL, "Netplay: networking could not start.", DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
        return 0;
    }
    s_wsa = 1;
    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(s_local_port);
    /* the old game may still be closing its socket on this port */
    for (tries = 0; tries < 50; tries++) {
        if (s_sock != INVALID_SOCKET && bind(s_sock, (struct sockaddr *)&a, sizeof a) == 0) break;
        Sleep(100);
    }
    if (s_sock == INVALID_SOCKET || tries == 50) {
        MessageBoxA(NULL, "Netplay: could not open the UDP port again after the restart.", DOA3_GAME_TITLE,
                    MB_OK | MB_ICONERROR);
        return 0;
    }
    ioctlsocket(s_sock, FIONBIO, &nb);
    {   /* no ICMP port-unreachable resets on Windows UDP sockets */
        BOOL f = FALSE; DWORD br = 0;
        WSAIoctl(s_sock, SIO_UDP_CONNRESET, &f, sizeof f, NULL, 0, &br, NULL, NULL);
    }
    if (s_spec) return spec_connect();   /* rollback.218 */
    s_disc = xbox_path_disc_fingerprint();
    /* rollback.98: each player's own Player 1 controller type (Escape menu)
     * is the type of their guest port, on every game */
    {   int j; for (j = 0; j < NB_MAXP; j++) s_sub[j] = 0x01; }
    s_sub[s_slot] = xbox_InputGuestSubtype(0);
    memset(s_cfg, 0, sizeof s_cfg);
    read_own_config(&s_cfg[s_slot]);
    s_keys[s_slot] = s_my_key;
    t0 = GetTickCount();
    s_last_rx = t0;
    {   char who[160];   /* rollback.354 */
        fprintf(stderr, "[NETBOOT] waiting for %s...\n", log_others(who, sizeof who)); }
    fflush(stderr);
    /* rollback.251: the joiners and the host send HELLO until each has seen
     * the other and knows it was seen; then the host, with every joiner in,
     * sends the roster (each slot's type, settings and key) with `all`, and
     * starts once every joiner has answered that it has it (seen 2). Two
     * players: the same, with one joiner. */
    {
        int seen[NB_MAXP] = { 0 }, they[NB_MAXP] = { 0 }, all = 0, done = 0;
        for (;;) {
            uint8_t buf[1500];
            DWORD now = GetTickCount();
            int j;
            if (s_slot == 0) {   /* the host: all in when every joiner has seen us and we them */
                int ok = 1;
                for (j = 1; j < s_np; j++) if (!VACANT(j) && (!seen[j] || !they[j])) ok = 0;
                if (ok) all = 1;
                if (all) { done = 1; for (j = 1; j < s_np; j++) if (!VACANT(j) && they[j] < 2) done = 0; }
            }
            if (done) break;
            if (!last || now - last >= 100) {
                nb_hello4 h;
                memset(&h, 0, sizeof h);
                h.h.build = netplay_build_stamp(); h.h.host = (uint8_t)(s_slot == 0); h.h.delay = (uint8_t)s_delay;
                h.h.subtype = s_sub[s_slot]; h.h.disc = s_disc; h.h.cfg = s_cfg[s_slot]; h.h.key = s_my_key;
                h.slot = (uint8_t)s_slot; h.np = (uint8_t)s_np; h.all = (uint8_t)all;
                memcpy(h.sub, s_sub, sizeof h.sub); memcpy(h.cfg, s_cfg, sizeof h.cfg); memcpy(h.key, s_keys, sizeof h.key);
                for (j = 0; j < s_np; j++) {
                    if (!is_peer(j)) continue;
                    h.h.seen = (uint8_t)(s_slot == 0 ? seen[j] : (all ? 2 : seen[0]));
                    send_to(j, NB_HELLO, &h, sizeof h);
                }
                last = now;
            }
            for (;;) {
                struct sockaddr_in from;
                int fl = sizeof from, n = recvfrom(s_sock, (char *)buf, sizeof buf, 0, (struct sockaddr *)&from, &fl);
                nb_hdr hd; nb_hello4 hl;
                int k;
                if (n < 0) { if (WSAGetLastError() == WSAECONNRESET) continue; break; }
                if (n < (int)(sizeof hd + sizeof hl)) continue;
                memcpy(&hd, buf, sizeof hd);
                if (hd.magic != NB_MAGIC || hd.token != s_token || hd.type != NB_HELLO) continue;
                memcpy(&hl, buf + sizeof hd, sizeof hl);
                if (hl.h.build != netplay_build_stamp()) {
                    MessageBoxA(NULL, s_np > 2 ? "Netplay: another player is running a different application version."
                                               : "Netplay: the other player is running a different application version.",
                                DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
                    return 0;
                }
                k = hl.slot;
                if (!is_peer(k) || hl.np != (uint8_t)s_np) continue;   /* not a peer of ours */
                if (hl.h.disc != s_disc) {
                    /* rollback.97: the same files in HDD\D on every PC */
                    fprintf(stderr, "[NETBOOT] disc files differ: mine %08X player %d's %08X\n", s_disc, k + 1, hl.h.disc);
                    fflush(stderr);
                    MessageBoxA(NULL, "Netplay: the game files in HDD\\D are not the same on every PC "
                                      "(a different or modified disc image). All players need the same files.",
                                DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
                    return 0;
                }
                s_pr[k].a = from; s_pr[k].on = 1; s_pr[k].last_rx = GetTickCount();
                if (k == (s_slot == 0 ? 1 : 0)) s_peer = from;
                /* rollback.98: that player's controller type on their port */
                if (hl.h.subtype) s_sub[k] = hl.h.subtype;
                s_cfg[k] = hl.h.cfg;
                s_keys[k] = hl.h.key;
                seen[k] = 1;
                if (hl.h.seen > they[k]) they[k] = hl.h.seen;
                if (s_slot != 0 && hl.all && !all) {   /* a joiner: the roster */
                    int q;
                    for (q = 0; q < s_np; q++) {
                        if (q == s_slot) continue;
                        if (hl.sub[q]) s_sub[q] = hl.sub[q];
                        s_cfg[q] = hl.cfg[q]; s_keys[q] = hl.key[q];
                    }
                    all = 1;
                }
            }
            if (s_slot != 0 && all) {   /* a joiner: tell the host a few times, then go */
                nb_hello4 h;
                int i;
                memset(&h, 0, sizeof h);
                h.h.build = netplay_build_stamp(); h.h.host = 0; h.h.delay = (uint8_t)s_delay; h.h.seen = 2;
                h.h.subtype = s_sub[s_slot]; h.h.disc = s_disc; h.h.cfg = s_cfg[s_slot]; h.h.key = s_my_key;
                h.slot = (uint8_t)s_slot; h.np = (uint8_t)s_np;
                for (i = 0; i < 5; i++) send_to(0, NB_HELLO, &h, sizeof h);
                break;
            }
            doa3_pump_messages();
            if (now - t0 > NB_CONNECT_MS) {
                MessageBoxA(NULL, s_np > 2 ? "Netplay: not every game came back after the restart."
                                           : "Netplay: the other game did not come back after the restart.",
                            DOA3_GAME_TITLE, MB_OK | MB_ICONERROR);
                return 0;
            }
            Sleep(5);
        }
        if (s_slot == 0) {   /* the host: the roster a few more times */
            nb_hello4 h;
            int i, j;
            memset(&h, 0, sizeof h);
            h.h.build = netplay_build_stamp(); h.h.host = 1; h.h.delay = (uint8_t)s_delay; h.h.seen = 1;
            h.h.subtype = s_sub[0]; h.h.disc = s_disc; h.h.cfg = s_cfg[0]; h.h.key = s_my_key;
            h.slot = 0; h.np = (uint8_t)s_np; h.all = 1;
            memcpy(h.sub, s_sub, sizeof h.sub); memcpy(h.cfg, s_cfg, sizeof h.cfg); memcpy(h.key, s_keys, sizeof h.key);
            for (i = 0; i < 5; i++) for (j = 1; j < s_np; j++) if (!VACANT(j)) send_to(j, NB_HELLO, &h, sizeof h);
        }
    }
    s_peer_key = s_keys[s_slot == 0 ? 1 : 0];
    /* polls below the delay read neutral on every game */
    memset(s_in, 0, sizeof s_in);
    {   int j; for (j = 0; j < NB_MAXP; j++) s_have[j] = (uint32_t)s_delay; }
    s_last_rx = GetTickCount();
    {   int j; for (j = 0; j < s_np; j++) s_pr[j].last_rx = s_last_rx; }
    {   char who[160];   /* rollback.354 */
        fprintf(stderr, "[NETBOOT] connected to %s after %lu ms (%d players, this game player %d); starting\n", log_others(who, sizeof who),
                (unsigned long)(GetTickCount() - t0), s_np, s_slot + 1); }
    fflush(stderr);
    /* 2.0.1.43 (Matt): no notice ("Netplay: connected.") */
    {   /* rollback.196: always, to Replays\ (was doa3_netplay_<side>_inputs.bin with logging on) */
        char name[MAX_PATH];
        nb_rec_hdr h;
        SYSTEMTIME t;
        GetSystemTime(&t);
        _snprintf(s_rec_stamp, sizeof s_rec_stamp - 1, "%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay,
                  t.wHour, t.wMinute, t.wSecond);
        s_rec_stamp[sizeof s_rec_stamp - 1] = 0;
        if (netboot_save_replays() && rec_dir()) {   /* rollback.216: the Save replays setting */
            _snprintf(name, sizeof name - 1, "%s%s_%08X_%08X.part", s_rec_dir, s_rec_stamp, s_keys[0], s_keys[1]);
            name[sizeof name - 1] = 0;
            s_rec = fopen(name, "wb");
        }
        if (s_rec) {
            memset(&h, 0, sizeof h);
            h.magic = NB_REC_MAGIC; h.version = 1; h.build = netplay_build_stamp(); h.delay = (uint8_t)s_delay;
            h.sub[0] = s_sub[0]; h.sub[1] = s_sub[1]; h.cfg[0] = s_cfg[0]; h.cfg[1] = s_cfg[1];
            h.coop = coop_byte();
            h.version = 4;   /* rollback.246: the names follow; rollback.251: then players 3 and 4; 2.0.0: then the game version */
            fwrite(&h, sizeof h, 1, s_rec);
            {   nb_rec_names nm;
                nb_rec_more mo;
                memset(&nm, 0, sizeof nm);
                memcpy(nm.name, s_names, sizeof nm.name);
                fwrite(&nm, sizeof nm, 1, s_rec);
                memset(&mo, 0, sizeof mo);
                if (s_np == 4) {
                    mo.sub[0] = s_sub[2]; mo.sub[1] = s_sub[3]; mo.cfg[0] = s_cfg[2]; mo.cfg[1] = s_cfg[3];
                    memcpy(mo.name, s_names[2], sizeof mo.name);
                    mo.key[0] = s_keys[2]; mo.key[1] = s_keys[3];
                }
                fwrite(&mo, sizeof mo, 1, s_rec);
                rec_write_game(s_rec);   /* 2.0.0 */
            }
            s_rec_n = 0;
            fprintf(stderr, "[NETBOOT] saving the session to %s\n", name);
        } else if (netboot_save_replays()) {
            fprintf(stderr, "[NETBOOT] could not save the session to the Replays folder\n");
        }
    }
    if (s_is_host && s_lb_on) {   /* rollback.220: keep the lobby room (state: in a match) */
        lobby_init();
        lobby_attach(s_sock, s_local_port, "");
        lobby_set_room_kind(s_lb_type, s_lb_players);
        lobby_set_doa2u(s_d2);   /* rollback.402 */
        lobby_set_players_in(s_np);   /* 2.0.1.24 */
        lobby_host(2, 0, s_lb_priv, s_lb_pin, s_sess_token);
        s_lb_specs = 0;
        fprintf(stderr, "[NETBOOT] keeping the lobby room%s\n", s_lb_priv ? " (private)" : "");
        fflush(stderr);
    }
    {   extern int netboot_register_exit(void);
        netboot_register_exit(); }
    return 1;
}

DWORD netboot_input_state(DWORD port, struct XBOX_INPUT_STATE *out)
{
    extern unsigned g_doa3_frames_presented;
    if (g_doa3_frames_presented != s_cur_frame) {
        s_cur_frame = g_doa3_frames_presented;
        step();
        aux_from(s_cur);   /* 2.0.1.9 */
    }
    if (port >= (DWORD)s_np) return ERROR_DEVICE_NOT_CONNECTED;   /* rollback.251 */
    if (out) pad_for_game(out, &s_cur[port]);
    return ERROR_SUCCESS;
}

/* rollback.116: what the memory check leaves out. A rollback restores the
 * game but keeps the GPU side as it is (the push-buffer ring, the D3D
 * device block: the GPU has already read them), so on the side that rolled
 * back the resimulated frames write further on in the ring, kick it off
 * more often, and stamp resources with later fence times. Nothing in the
 * fight reads those, but they differed after every rollback and the check
 * called it a desync (rb115, Matt and Gultigargar: no desync felt, and the
 * images differ only there). Left out:
 *   the ring [lo, hi) and the device block (0x2400 bytes), the ring entry
 *   below lo, 0x9B23A0 (all kept across a restore, as preserve() does);
 *   the main stack and everything from 0x05000000 (fiber stacks, TDATA
 *   tables): dead stack words;
 *   0x587EF0..0x588040, the camera and light matrices (their near-zero
 *   elements differed in the last bits), and the XInput packets
 *   0x73C6F0..0x73C800;
 * and, as single dwords: pointers into the ring or just past it, and fence
 * times: D3D's are odd and grow by about 25 a frame. The bound is fixed
 * (odd values from 0x2000 to 0x02000000, hours of fences; rollback.119:
 * from 0x2000, not 0x8000, as resources last used early in the session
 * keep older stamps: rb118, 0x7E79 against 0x7F5D at frame 2400, the only
 * difference), not the
 * device's current time (+0x30), which differs between the two games and
 * would leave a value out on one side only. Checked on Matt and
 * Gultigargar's rb115 images (frames 3000 and 4200, 259 000 dwords apart):
 * with these rules nothing differs. */
static uint32_t s_h_dev, s_h_lo, s_h_hi, s_h_tnow;
/* rollback.121: rb120 images (Matt and Gultigargar, three sessions): the
 * mismatches left are render bookkeeping too. A pointer in the game's data
 * (0xB58D7C, after a matrix) into one of the four 4.8 MB screen workspaces
 * (heap blocks of 0x498000 bytes), which one and where differing; and in
 * the CRT heap (the first 1 MB heap block), D3D's light records (the
 * device's +0x390 list): a link to another record or a pointer into the
 * 14 MB pool, set on the side that rolled back, 0 on the other. Values
 * pointing into a workspace are left out everywhere, and heap pointers are
 * left out inside the CRT heap block (its data still counts). rollback.123:
 * and pointers into the game image there too (a light record's +0x10 held
 * 0x5A86D0 on one side, 0 on the other: rb122, frame 4800). */
#define NB_WS_MAX 8
static uint32_t s_h_ws[NB_WS_MAX]; static int s_h_ws_n;
static uint32_t s_h_crt, s_h_crt_end;
static void hash_prepare(void)
{
    extern volatile uint32_t g_doa3_pb_dev;
    const unsigned char *ram = (const unsigned char *)xbox_GetMemoryBase();
    uint32_t mem = (uint32_t)xbox_GetMemorySize();
    s_h_dev = g_doa3_pb_dev; s_h_lo = s_h_hi = s_h_tnow = 0;
    if (s_h_dev && s_h_dev < mem - 0x2400u) {
        memcpy(&s_h_lo, ram + s_h_dev + 0x24, 4);
        memcpy(&s_h_hi, ram + s_h_dev + 0x28, 4); s_h_hi += 4;
        memcpy(&s_h_tnow, ram + s_h_dev + 0x30, 4);
        if (s_h_lo >= mem || s_h_hi > mem || s_h_hi <= s_h_lo) s_h_lo = s_h_hi = 0;
    } else s_h_dev = 0;
    {   extern int xbox_heap_blocks_sized(uint32_t size, uint32_t *va, int max);
        extern uint32_t xbox_HeapBlockSize(uint32_t va);
        extern uint64_t xbox_heap_mutation_gen(void);
        static uint64_t s_heap_cached_gen;
        uint64_t gen = xbox_heap_mutation_gen();
        if (gen != s_heap_cached_gen) {
            s_h_ws_n = xbox_heap_blocks_sized(0x498000u, s_h_ws, NB_WS_MAX);
            s_h_crt = 0x00D00000u; s_h_crt_end = s_h_crt + xbox_HeapBlockSize(s_h_crt);
            if (s_h_crt_end == s_h_crt || s_h_crt_end > 0x01000000u) s_h_crt = s_h_crt_end = 0;
            s_heap_cached_gen = gen;
        } }
}
static void zero_range(unsigned char *buf, uint32_t at, uint32_t n, uint32_t lo, uint32_t hi)
{
    uint32_t a = lo > at ? lo : at, b = hi < at + n ? hi : at + n;
    if (a < b) memset(buf + (a - at), 0, b - a);
}
extern int doa3_native_frame_active(void);
static void hash_canonical(unsigned char *buf, uint32_t at, uint32_t n)
{
    uint32_t *w = (uint32_t *)buf, i, cnt = n / 4, ptr_hi;
    zero_range(buf, at, n, 0x251620u, 0x251624u);
    zero_range(buf, at, n, 0xA48C58u, 0xA48CE0u);
    zero_range(buf, at, n, 0x9B23A0u, 0x9B23A4u);
    zero_range(buf, at, n, 0x00CC0000u, 0x00D00000u);
    zero_range(buf, at, n, 0x05000000u, 0xFFFFFFFFu);
    zero_range(buf, at, n, 0x587EF0u, 0x588040u);
    zero_range(buf, at, n, 0x73C6F0u, 0x73C800u);
    /* rollback.143: 0x59CEF8..0x59CF24, just before the fighter array
     * (player 1 at 0x59CF58, 0x68 apart): model drawing's working state,
     * used only by 0x17D900..0x181200 (and 0x12FC74) per Matt's Ghidra
     * export; it follows what each screen draws (rb141 replays, 32:9
     * against 16:9: 0x59CEFC, CF00, CF10, CF24 differ on and off from
     * frame 3000, the fighters never). */
    zero_range(buf, at, n, 0x59CEF8u, 0x59CF28u);
    /* rollback.147: model drawing's matrix scratch inside the fighters'
     * range: 0x588850 (to 0x58C000: filled by 0x481A0, 0x487B0, 0x489E0,
     * 0x4AB30, 0x92570, then handed to the model drawing 0x17F1A0, with
     * 0x58B410 the second list) and 0x58C850 (0x92570). 0x92570 culls with
     * the view test first, so a wider view fills it with other objects: rb146
     * session, X Octagon, frame 27900, the lists one entry apart between
     * 32:9 and 16:9 and nothing else of the fighters' data different. */
    zero_range(buf, at, n, 0x588850u, 0x58C000u);
    zero_range(buf, at, n, 0x58C850u, 0x58CA00u);
    /* Per-frame render arenas and cursors (0xA538F0..0xAD38F0, list block
     * 0xAD38F0..0xAD8A78, 0xAD8A78..0xB58A88, 0xB58A88..0xC58A94): reset every
     * frame by 0x180490 before tasks run and already untracked by
     * xbox_ram_delta_untrack() in rollback_fight_checkpoint.c. Hidden-frame
     * guest-render skip leaves older allocations here until the next draw. */
    zero_range(buf, at, n, 0xA538F0u, 0xC58A94u);
    {   /* rollback.130: what the aspect ratio changes from the title screen
         * on (rb129, 4:3 against 32:9, frame 900): the projection and
         * camera matrices, the 2D screen rectangle, the screen-space data,
         * the widescreen flags. Left out, the blocks holding them (0x590000
         * with the players' data among them) are compared again, and a
         * game-state difference there shows as a newly differing block. */
        static const uint32_t r[][2] = {
            { 0x4DB020u, 0x4DB094u }, { 0x4DBCA0u, 0x4DBD14u }, { 0x4DC920u, 0x4DC994u },
            { 0x4DD5A0u, 0x4DD614u }, { 0x4DE220u, 0x4DE294u },
            { 0x591FACu, 0x591FB0u }, { 0x598AF4u, 0x598AF8u }, { 0x598C30u, 0x598C64u },
            { 0x5A25D8u, 0x5A25DCu }, { 0x5A2680u, 0x5A2684u },
            { 0x73C31Cu, 0x73C368u },
            { 0xA48C58u, 0xA48C7Cu }, { 0xA48CDCu, 0xA48CE0u }, { 0xA494E8u, 0xA494ECu },
            { 0xB592D8u, 0xB72974u },
            { 0xC58A90u, 0xC58A94u }, { 0xC65C34u, 0xC65F08u },
            /* rollback.201: 4:3 against a wide aspect. The drawing camera
             * itself differs there (farther back), not just its projection;
             * the game plays on the hidden 16:9 camera (rollback.199, in the
             * main stack, left out above). rb199 session, Gultigargar 4:3,
             * frame 10200: the alert's block 0x590000 differed only in what
             * sub_00029E30 copies from the active slot (eye 0x59C5B4 /
             * 0x5A27BC / 0x596AD8, view 0x598B30, view-projection to
             * 0x598C70, ...) and the replays at 4:3 and 16:9 kept every
             * fighter identical. So the camera block and everything
             * sub_00029E30 writes are left out. */
            { 0x4DAE70u, 0x4E0340u },
            { 0x59C5B4u, 0x59C5B8u }, { 0x5A27BCu, 0x5A27C0u }, { 0x596AD8u, 0x596ADCu },
            { 0x5A26C4u, 0x5A26C8u }, { 0x591F58u, 0x591F5Cu }, { 0x5964F4u, 0x5964F8u },
            { 0x5A0CC0u, 0x5A0CC4u }, { 0x5964ACu, 0x5964B0u }, { 0x5A2720u, 0x5A2724u },
            { 0x5A2817u, 0x5A2818u }, { 0x593016u, 0x593017u }, { 0x598B1Cu, 0x598B20u },
            { 0x596AC8u, 0x596AC9u }, { 0x598B30u, 0x598B70u }, { 0x5A2680u, 0x5A26C0u },
            { 0x598C30u, 0x598C70u }, { 0x5964B0u, 0x5964F0u }, { 0x596494u, 0x596498u },
            { 0x596990u, 0x596994u }, { 0x596A4Cu, 0x596A50u },
            /* Local-only Music/SFX/Voice channel levels (applied per-PC from
             * each player's offline DOA3SAVE.DAT in non-Free-Play rooms) and
             * their derived audio-only guest state (never read by gameplay):
             *   0x59D094..0x59D097  save block Music / SFX / Voice percent
             *   0x2D3E9C..0x2D3EA8  live Music / SFX / Voice globals
             *   0x5CF364, 0x5CF400, 0x72B770  centibel / float music & SFX levels
             *   0x7FD1C0, 0x7FD3C8..0x7FE2D4  DirectSound voice slot volumes & pause dampen
             *   0xC7B220..0xC7BC60, 0xC800A0..0xC80B20  CRI MWRNA & ADXT stream volume pools */
            { 0x59D094u, 0x59D097u },
            { 0x2D3E9Cu, 0x2D3EA8u },
            { 0x5CF364u, 0x5CF368u }, { 0x5CF400u, 0x5CF404u }, { 0x72B770u, 0x72B774u },
            { 0x7FD1C0u, 0x7FD1C4u }, { 0x7FD3C8u, 0x7FE2D4u },
            { 0xC7B220u, 0xC7BC60u }, { 0xC800A0u, 0xC80B20u },
        };
        unsigned k;
        for (k = 0; k < sizeof r / sizeof r[0]; k++) zero_range(buf, at, n, r[k][0], r[k][1]);
    }
    if (s_h_dev) zero_range(buf, at, n, s_h_dev, s_h_dev + 0x2400u);
    if (s_h_lo) {
        zero_range(buf, at, n, s_h_lo, s_h_hi);
        if (s_h_lo >= 0x1000u) zero_range(buf, at, n, s_h_lo - 0x1000u, s_h_lo - 0xFFCu);
    }
    ptr_hi = s_h_hi ? s_h_hi + 0x200000u : 0;
    for (i = 0; i < cnt; i++) {
        uint32_t v = w[i], va = at + i * 4u;
        int k;
        if (s_h_lo && v >= s_h_lo && v < ptr_hi) { w[i] = 0; continue; }
        if ((v & 1u) && v >= 0x2000u && v < 0x02000000u) { w[i] = 0; continue; }
        if (va >= s_h_crt && va < s_h_crt_end && v >= 0x00010000u && v < 0x05000000u) { w[i] = 0; continue; }
        /* rollback.140: rb138 session (Matt 32:9 host, Gultigargar 16:9),
         * from the first stage load on (frame 9600, Pancratium) every
         * check differed in one dword: a field of a 0xE8-byte effect record
         * in the array at 0x9B8xxx (0x9B84DC, 0x9B8B34, 0x9B8C1C...) held
         * 0x05181FA0 on one side and 0x00D017B0 (a D3D record in the CRT
         * heap) on the other, swapped from record to record: one of two
         * D3D buffers, picked by GPU-side state that a rollback keeps.
         * Pointers into what the check already leaves out (from 0x05000000)
         * and into the CRT heap block are left out everywhere; what they
         * point to inside the CRT heap still counts. */
        if (v >= 0x05000000u && v < 0x08000000u) { w[i] = 0; continue; }
        if (s_h_crt && v >= s_h_crt && v < s_h_crt_end) { w[i] = 0; continue; }
        if (v >= 0x01000000u)
            for (k = 0; k < s_h_ws_n; k++)
                if (v >= s_h_ws[k] && v < s_h_ws[k] + 0x498000u) { w[i] = 0; break; }
    }
}

void netboot_frame(unsigned frame)
{
    if (!s_on) return;
    if (s_spec) { drain(); spec_ack(0); }   /* rollback.218 */
    if (s_replay) {
        /* rollback.134: DOA3_REPLAY_PAGES=a-b: every frame from a to b, the
         * memory check's hash of each 4 KB page of the game image
         * (0x200000..0xC40000, the same parts left out), to
         * doa3_replay_pages.bin (frame, then 2624 hashes): two replays at
         * different aspect ratios then show, page by page, the first frame
         * each differs, and the order they start in */
        {   static int s_pg_init; static unsigned s_pg_a, s_pg_b; static FILE *s_pg;
            if (!s_pg_init) {
                const char *e = getenv("DOA3_REPLAY_PAGES");
                s_pg_init = 1;
                if (e && sscanf(e, "%u-%u", &s_pg_a, &s_pg_b) == 2 && s_pg_b > s_pg_a)
                    s_pg = fopen("doa3_replay_pages.bin", "wb");
            }
            if (s_pg && frame >= s_pg_a && frame <= s_pg_b) {
                enum { PG_LO = 0x200000, PG_HI = 0xC40000, PG_N = (PG_HI - PG_LO) / 0x1000 };
                static unsigned char *copy;
                static uint32_t hs[PG_N];
                unsigned i;
                if (!copy) copy = (unsigned char *)malloc(PG_HI - PG_LO);
                if (copy) {
                    hash_prepare();
                    memcpy(copy, (const unsigned char *)xbox_GetMemoryBase() + PG_LO, PG_HI - PG_LO);
                    hash_canonical(copy, PG_LO, PG_HI - PG_LO);
                    for (i = 0; i < PG_N; i++) hs[i] = (uint32_t)doa3_hash_bytes(copy + i * 0x1000u, 0x1000);
                    fwrite(&frame, 4, 1, s_pg);
                    fwrite(hs, 4, PG_N, s_pg);
                    if (frame == s_pg_b) { fclose(s_pg); s_pg = NULL; fprintf(stderr, "[NETBOOT] replay: page hashes done\n"); fflush(stderr); }
                }
            }
        }
        {   /* rollback.248: DOA3_REPLAY_DUMP_FRAMES=f1,f2,...: guest RAM at
             * those frames (doa3_replay_frame<f>.bin, 128 MB each, as read)
             * with the heap's blocks (doa3_replay_frame<f>_heap.txt) */
            static int s_df_init;
            static unsigned s_df[16], s_df_n;
            unsigned k;
            if (!s_df_init) {
                const char *e = getenv("DOA3_REPLAY_DUMP_FRAMES");
                s_df_init = 1;
                while (e && *e && s_df_n < 16) {
                    unsigned v = (unsigned)strtoul(e, (char **)&e, 10);
                    if (v) s_df[s_df_n++] = v;
                    while (*e && (*e < '0' || *e > '9')) e++;
                }
                if (s_df_n) { fprintf(stderr, "[NETBOOT] replay: guest RAM dumps at %u frame(s)\n", s_df_n); fflush(stderr); }
            }
            for (k = 0; k < s_df_n; k++) if (frame == s_df[k]) {
                extern void xbox_heap_write_map(const char *path);
                char name[64], map[72];
                FILE *f;
                _snprintf(name, sizeof name - 1, "doa3_replay_frame%u.bin", frame); name[sizeof name - 1] = 0;
                _snprintf(map, sizeof map - 1, "doa3_replay_frame%u_heap.txt", frame); map[sizeof map - 1] = 0;
                f = fopen(name, "wb");
                if (f) { fwrite(xbox_GetMemoryBase(), 1, xbox_GetMemorySize(), f); fclose(f); }
                xbox_heap_write_map(map);
                fprintf(stderr, "[NETBOOT] replay: guest RAM at frame %u written to %s%s\n", frame, name, f ? "" : " (FAILED)");
                fflush(stderr);
            }
        }
        if (s_rp_blocks_every && frame && frame % s_rp_blocks_every == 0 && !doa3_native_frame_active()) {   /* rollback.264: never a resimulated frame */
            static unsigned char *copy;
            static uint32_t hs[NB_FINE_N];
            const unsigned char *ram = (const unsigned char *)xbox_GetMemoryBase();
            size_t size = xbox_GetMemorySize(), slice = size / NB_HASHES, i, b;
            unsigned nb = (unsigned)(size / NB_FINE_BLOCK);
            if (nb > NB_FINE_N) nb = NB_FINE_N;
            if (!copy) copy = (unsigned char *)malloc(slice);
            if (!s_rp_blocks) s_rp_blocks = fopen("doa3_replay_blocks.bin", "wb");
            if (copy && s_rp_blocks) {
                hash_prepare();
                for (i = 0; i < NB_HASHES; i++) {
                    memcpy(copy, ram + i * slice, slice);
                    hash_canonical(copy, (uint32_t)(i * slice), (uint32_t)slice);
                    for (b = 0; b < slice / NB_FINE_BLOCK; b++) {
                        size_t k = i * slice / NB_FINE_BLOCK + b;
                        if (k < nb) hs[k] = (uint32_t)doa3_hash_bytes(copy + b * NB_FINE_BLOCK, NB_FINE_BLOCK);
                    }
                }
                fwrite(&frame, 4, 1, s_rp_blocks);
                fwrite(hs, 4, nb, s_rp_blocks);
                if (frame % (s_rp_blocks_every * 20u) == 0) fflush(s_rp_blocks);
            }
        }
        return;
    }
    drain();
    spec_service();   /* rollback.218: also after the other player left */
    if (!s_gone) fh_service();   /* rollback.232 */
    if (!s_gone && GetTickCount() - s_last_send >= 100) send_inputs();   /* keeps acks moving in menus without polls */
    if (!s_gone && (!s_ping_sent || GetTickCount() - s_ping_sent >= 500)) {
        nb_ping p;
        p.t = ping_ms();
        send_pkt(NB_PING, &p, sizeof p);
        s_ping_sent = p.t ? p.t : 1;
    }
    if (s_dump_at && frame == s_dump_at && !nb_dumps()) s_dump_at = 0;   /* rollback.248 */
    if (s_dump_at && frame == s_dump_at) {
        char name[96];
        FILE *f;
        _snprintf(name, sizeof name - 1, "doa3_netplay_%s_frame%u.bin", s_is_host ? "host" : "join", frame);
        name[sizeof name - 1] = 0;
        f = fopen(name, "wb");
        if (f) { fwrite(xbox_GetMemoryBase(), 1, xbox_GetMemorySize(), f); fclose(f); }
        fprintf(stderr, "[NETBOOT] guest RAM at frame %u written to %s%s\n", frame, name, f ? "" : " (FAILED)");
        fflush(stderr);
        s_dump_at = 0;
    }
    /* rollback.124: the check is spread over 16 frames, one 8 MB slice a
     * frame (frames F..F+15, F a multiple of 300), instead of all 128 MB
     * (and, with logging on, a 128 MB snapshot) in one frame: on
     * Gultigargar's PC that frame took about 100 ms every 5 seconds, when
     * he felt inputs dropped. Both games hash the same slice at the same
     * frame. A step that stands on a prediction skips the whole check. */
    if (frame && frame % NB_HASH_EVERY == 0) {
        s_hp_frame = frame; s_hp_next = 0; s_hp_bad = 0;
        memset(&s_hp, 0, sizeof s_hp); s_hp.frame = frame;
        s_fine_nblocks = (unsigned)(xbox_GetMemorySize() / NB_FINE_BLOCK);
        if (s_fine_nblocks > NB_FINE_N) s_fine_nblocks = NB_FINE_N;
        if (s_snap_on < 0) { extern int doa3_log_enabled(void); s_snap_on = doa3_log_enabled() && nb_dumps() ? 1 : 0; }   /* rollback.248 */
        /* rollback.128: a new check releases the last one's snapshot. It
         * used to keep it until the other side's blocks arrived; when the
         * other side skipped that check (a prediction), this side then had
         * no snapshot for the next check either, and wrote no blocks for it
         * (rb127: Matt's side wrote frame 27600, Gultigargar's did not). */
        s_snap_frame = 0;
        s_hp_snap = 0;
        if (s_snap_on && !s_snap_frame) {
            /* rollback.98: keep this check's RAM until the other side's hash
             * matches it; an unmatched one is kept, not replaced */
            if (!s_snap) s_snap = (unsigned char *)malloc(xbox_GetMemorySize());
            if (s_snap) { s_snap_frame = frame; s_hp_snap = 1; }
        }
    }
    if (s_hp_frame && frame >= s_hp_frame && frame - s_hp_frame < NB_HASHES) {
        unsigned i = frame - s_hp_frame;
        const unsigned char *ram = (const unsigned char *)xbox_GetMemoryBase();
        size_t size = xbox_GetMemorySize(), slice = size / NB_HASHES;
        static unsigned char *copy;
        if (i < s_hp_next) return;                  /* this frame again (an undone frame) */
        if (i > s_hp_next) s_hp_bad = 1;            /* a frame was not seen */
        s_hp_next = i + 1;
        if (confirmed_n() < s_polls || s_unchecked < s_polls) s_hp_bad = 1;   /* rollback.106: may stand on a prediction */
        if (!copy) copy = (unsigned char *)malloc(slice);
        if (!s_hp_bad && copy) {
            size_t at = i * slice, b;
            uint64_t part = 0;
            hash_prepare();
            memcpy(copy, ram + at, slice);
            if (s_hp_snap && s_snap) memcpy(s_snap + at, copy, slice);
            hash_canonical(copy, (uint32_t)at, (uint32_t)slice);
            /* rollback.123: per 64 KB block, the slice's hash made of them */
            for (b = 0; b < slice / NB_FINE_BLOCK; b++) {
                size_t k = at / NB_FINE_BLOCK + b;
                uint32_t bh = (uint32_t)doa3_hash_bytes(copy + b * NB_FINE_BLOCK, NB_FINE_BLOCK);
                if (k < NB_FINE_N) s_fine_mine[k] = bh;
                part = part * 0x100000001B3ull ^ bh;
            }
            s_hp.part[i] = (uint32_t)(part ^ (part >> 32));
            s_hp.all = s_hp.all * 0x100000001B3ull ^ s_hp.part[i];
        }
        if (i + 1 < NB_HASHES) return;
        /* the last slice: the check is complete */
        {   unsigned hf = s_hp_frame;
            int slot = (int)((hf / NB_HASH_EVERY) & 7u);
            s_hp_frame = 0;
            if (s_hp_bad) {
                s_hash_skipped++;
                if (s_hp_snap && s_snap_frame == hf) s_snap_frame = 0;
                return;
            }
            s_fine_mine_frame = hf;
            s_mine[slot] = s_hp; s_have_mine[slot] = 1;
            send_pkt(NB_HASH, &s_hp, sizeof s_hp);
            send_pkt(NB_HASH, &s_hp, sizeof s_hp);
            {   unsigned first;
                for (first = 0; first < s_fine_nblocks; first += NB_FINE_PER) {
                    nb_fine fp;
                    unsigned cnt = s_fine_nblocks - first < NB_FINE_PER ? s_fine_nblocks - first : NB_FINE_PER;
                    fp.frame = hf; fp.first = (uint16_t)first; fp.count = (uint16_t)cnt;
                    memcpy(fp.h, s_fine_mine + first, cnt * 4u);
                    send_pkt(NB_FINE, &fp, (unsigned)(sizeof fp - sizeof fp.h + cnt * 4u));
                }
            }
            compare_hashes(slot);
            fine_compare();
        }
    }
}

int netboot_banner(char *buf, int cap)
{
    if (!s_on || !buf || cap < 2) return 0;
    if (s_stalling && !s_gone) { _snprintf(buf, cap - 1, "Waiting for the other player..."); buf[cap - 1] = 0; return 1; }
    if (s_banner[0] && (!s_banner_until || tick_diff(s_banner_until, GetTickCount()) > 0)) {
        _snprintf(buf, cap - 1, "%s", s_banner); buf[cap - 1] = 0; return 1;
    }
    return 0;
}

/* rollback.258: who the other side is, for the screen (never an address) */
static const char *peer_label(void)
{
    if (s_spec) return "the session";
    if (s_replay) return "a recording";
    if (s_np > 2) return "the other players";
    {   const char *n = s_names[s_slot == 0 ? 1 : 0];
        return n[0] ? n : s_is_host ? "the other player" : "the host"; }
}

void netboot_status(char *buf, int cap)
{
    if (!buf || cap < 2) return;
    if (!s_on) { buf[0] = 0; return; }
    if (s_spec) {   /* rollback.218 */
        uint32_t latest = s_spec_ended ? s_log_n : s_spec_total;
        _snprintf(buf, cap - 1, "Spectating %s: poll %u, %u behind the host%s.", peer_label(), s_polls,
                  latest > s_polls ? latest - s_polls : 0,
                  s_gone ? "; the session has ended" : s_spec_ff ? "; fast forward" :
                  s_spec_lost ? "; the host's game stopped answering" : s_spec_ended ? "; the players have left" : "");
        buf[cap - 1] = 0;
        return;
    }
    _snprintf(buf, cap - 1, "Netplay running as the %s with %s, input delay %d. Polls %u, hash checks matched %u%s.",
              s_is_host ? "host (Player 1)" : "joiner (Player 2)", peer_label(), s_delay, s_polls, s_hash_ok,
              s_gone ? "; the other player has left" : s_game_desync ? "; OUT OF SYNC" : "");
    buf[cap - 1] = 0;
}

int netboot_coop(void) { return s_on && s_coop; }
/* rollback.234; rollback.235: DOA3_ROOM_TEST=0..5 gives an offline game
 * that room type, to try the Press Start shortcut without netplay */
int netboot_room_players(void) { return s_on && s_room_four ? (s_vacant ? 3 : 4) : 2; }   /* rollback.236; rollback.334 */
int netboot_room(void)
{
    static int s_test = -2;
    if (s_on) return s_room;
    if (s_test == -2) {
        const char *v = getenv("DOA3_ROOM_TEST");
        s_test = v && *v >= '0' && *v <= '5' && !v[1] ? *v - '0' : -1;
        if (s_test >= 0) { fprintf(stderr, "[SHORTCUT] DOA3_ROOM_TEST: offline as room type %d\n", s_test); fflush(stderr); }
    }
    return s_test;
}

/* rollback.441: restarts keep the running game version (doa3pp.c) */
extern int doa3_version_running(void);
extern int doa3_version_home(void);
extern const char *doa3_version_name(int v);
extern int doa3_version_forced(void);   /* rollback.451 */
static int s_restart_version = -1;   /* netboot_restart_as: another version */
static int s_session_version = -1;   /* rollback.445: a room of another version being joined / watched */
static const char *restart_version(void)
{
    return doa3_version_name(s_restart_version >= 0 ? s_restart_version :
                             s_session_version >= 0 ? s_session_version : doa3_version_running());
}
static int s_restart_home = -1;   /* 2.0.0: a version picked in Settings becomes the new home */
static const char *home_version(void) { return doa3_version_name(s_restart_home >= 0 ? s_restart_home : doa3_version_home()); }
void netboot_set_session_version(int v) { s_session_version = v; }
int netboot_session_version(void) { return s_session_version >= 0 ? s_session_version : doa3_version_running(); }

extern int doa3_spawn_game(wchar_t *cmdline);   /* window_host.c, rollback.449 */

void netboot_relaunch(int host, unsigned short local_port, const char *peer, uint32_t token, int delay, int fight_delay, int coop)
{
    wchar_t exe[MAX_PATH], cmd[1024];
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    memset(&pi, 0, sizeof pi);
    if (!GetModuleFileNameW(NULL, exe, MAX_PATH)) return;
    {   wchar_t lb[48] = L"", rm[32] = L"", nm[260] = L"";
        {   char a[64], b[64], c[64], d[64];   /* rollback.246; rollback.251: four, and a joiner's slot */
            name_hex(s_names[0], a, sizeof a); name_hex(s_names[1], b, sizeof b);
            name_hex(s_names[2], c, sizeof c); name_hex(s_names[3], d, sizeof d);
            if (coop & 0x10) _snwprintf(nm, 259, L" names %hs %hs %hs %hs", a, b, c, d);
            else _snwprintf(nm, 259, L" names %hs %hs", a, b);
            nm[259] = 0;
            if (!host) { size_t l = wcslen(nm); _snwprintf(nm + l, 259 - l, L" slot %d", s_next_slot); nm[259] = 0; }
        }
        if (host && s_lb_on) _snwprintf(lb, 47, L" lobby %d %d %d %d", s_lb_priv, s_lb_pin, s_lb_type, s_lb_players);   /* rollback.220/226 */
        if ((coop >> 1) & 7) _snwprintf(rm, 15, L" room %d %d", ((coop >> 1) & 7) - 1, (coop & 0x10) ? ((coop & 0x20) ? 3 : 4) : 2);   /* rollback.234/236; rollback.334 */
        if (coop & 0x40) { size_t l = wcslen(rm); _snwprintf(rm + l, 31 - l, L" doa2u"); rm[31] = 0; }   /* rollback.401 */
        if (coop & 0x80) { size_t l = wcslen(rm); _snwprintf(rm + l, 31 - l, L" pp3cos"); rm[31] = 0; }   /* rollback.474 */
        _snwprintf(cmd, 1023, L"\"%ls\" --version=%hs --version-lock=%d --home-version=%hs --netboot %ls %u %hs %08X %d:%d%ls%ls%ls%hs%ls%ls", exe, restart_version(), doa3_version_forced(), home_version(), host ? L"host" : L"join",
                   (unsigned)local_port, peer, token, delay, fight_delay, (coop & 1) ? L" coop" : L"", rm,
                   host && s_spec_code[0] ? L" code " : L"", host && s_spec_code[0] ? s_spec_code : "", lb, nm);   /* rollback.218 */
    }
    cmd[1023] = 0;
    fprintf(stderr, "[NETBOOT] restarting into netplay as the %s\n", host ? "host" : "joiner");   /* rollback.354: the command line holds the addresses */
    fflush(stderr);
    /* rollback.194: let the restarted game take the foreground (its window
     * otherwise opens behind the active one) */
    (void)si; (void)pi;
    if (doa3_spawn_game(cmd)) ExitProcess(0);   /* rollback.449: the same window, with a host */
    fprintf(stderr, "[NETBOOT] could not restart (error %lu)\n", (unsigned long)GetLastError());
    fflush(stderr);
}

/* A clean exit tells the other game (main.c's exit path does not know us). */
int netboot_register_exit(void);
static void __cdecl nb_atexit(void);
/* rollback.200: closing the window ends the process with ExitProcess, which
 * skips atexit; netplay_shutdown calls this, so the other player is told and
 * the session's replay is finished (it stayed a .part) */
void netboot_shutdown(void) { nb_atexit(); }
static void __cdecl nb_atexit(void)
{
    static int done;
    if (done) return;
    done = 1;
    if (s_on && !s_gone && !s_replay) { send_pkt(NB_BYE, NULL, 0); send_pkt(NB_BYE, NULL, 0); }
    if (s_on) spec_bye_all();   /* rollback.218 */
    if (s_on && s_lb_on && lobby_attached()) lobby_detach();   /* rollback.220: the room closes */
    rec_finish();   /* rollback.196 */
    srec_finish();  /* rollback.330 */
}
int netboot_register_exit(void) { return atexit(nb_atexit); }

/* rollback.95: the connection bar's numbers */
void netboot_hud(netboot_hud_info *o)
{
    memset(o, 0, sizeof *o);
    if (!s_on) return;
    o->active = 1;
    o->host = s_is_host;
    o->ping_ms = s_rtt_n ? (int)(s_rtt + 0.5f) : -1;
    o->delay = s_delay;
    o->peer_delay = s_peer_delay;
    o->ahead = s_adv;
    o->rollback = (int)(s_rb_recent > s_rb_window ? s_rb_recent : s_rb_window);   /* rollback.106: longest in the last 300 polls */
    o->polls = s_polls;
    o->waits_recent = s_wait_recent;
    o->longest_wait_ms = s_max_wait_ms;
    o->hash_ok = s_hash_ok;
    o->desync = s_game_desync;
    o->desync_frame = s_game_desync_frame;
    o->stalling = s_stalling;
    o->gone = s_gone;
    o->silent_ms = s_last_rx ? GetTickCount() - s_last_rx : 0;
    {   extern unsigned g_doa3_frames_presented;
        o->frame = g_doa3_frames_presented; }
    strncpy(o->peer, peer_label(), sizeof o->peer - 1);   /* rollback.258 */
}

/* rollback.98: the guest subtype (controller type) of a lockstep port. */
unsigned char netboot_subtype(unsigned port)
{
    return port < (unsigned)s_np ? s_sub[port] : 0x01;
}
/* rollback.251: the guest's connected-port mask in netplay */
unsigned netboot_port_mask(void) { return s_np == 4 ? (0xFu & ~s_vacant) : 0x3u; }   /* rollback.334: no controller on the empty port */

/* ── rollback.106: prediction and correction (game/rollback_fight_window.c) ── */

void netboot_predict_allow(int on) { s_predict_ok = on ? 1 : 0; }
/* rollback.190: the fight window wants the fight's input delay (1) or the
 * menus' (0); it takes effect at the next new poll */
void netboot_fight_delay(int on) { s_fight_delay_wanted = on ? 1 : 0; }
/* rollback.233: frames this game can resimulate within one frame (the fight
 * window measures it), sent with the inputs for the other side's Auto */
void netboot_set_resim_capacity(int frames)
{
    if (frames < 0) frames = 0;
    if (frames > 8) frames = 8;
    if (frames != s_my_cap) {
        fprintf(stderr, "[NETBOOT] this game can resimulate %d frame%s within one frame\n", frames, frames == 1 ? "" : "s");
        fflush(stderr);
    }
    s_my_cap = frames;
}
uint32_t netboot_polls(void) { return s_polls; }
/* the poll + 1 whose inputs the game reads now (input tape tag) */
uint32_t netboot_poll_tag(void) { return s_polls; }
int netboot_remote_port(void) { return s_is_host ? 1 : 0; }
/* rollback.251: this game's own guest port, and the ports in play */
int netboot_local_port(void) { return s_slot; }
/* rollback.427: player k's name (k = the guest port), "" if none */
const char *netboot_player_name(int k) { return s_on && k >= 0 && k < s_np && k < NB_MAXP ? s_names[k] : ""; }
int netboot_ports(void) { return s_on ? s_np : 2; }

/* The first poll that ran on a prediction now known to be wrong, or -1.
 * Polls whose prediction was right are marked checked. rollback.251: each
 * player's inputs are checked as far as they are in. */
int netboot_mispredicted(uint32_t *poll)
{
    uint32_t bad = 0xFFFFFFFFu, upto;
    int j;
    drain();
    for (j = 0; j < s_np; j++) {
        uint32_t k;
        if (j == s_slot) continue;
        for (k = s_unchecked; k < s_polls && k < s_have[j]; k++) {
            uint32_t r = k & (NB_RING - 1);
            if (s_predicted[j][r] && memcmp(&s_pred[j][r], &s_in[j][r], sizeof(np_pad)) != 0) { if (k < bad) bad = k; break; }
        }
    }
    if (bad != 0xFFFFFFFFu) {
        /* rollback.266: s_unchecked stays. It is one mark for every player:
         * moved up to the first wrong guess of one player, it took the polls
         * below it as checked for the others too, whose inputs for them may
         * not have come yet, and a wrong guess there was never compared nor
         * corrected (four players: the games split by which of them had
         * guessed right; two players have one guess to check and never
         * showed it). The rollback from `bad` lowers it where needed
         * (netboot_rolled_back); polls below it are checked again, which
         * finds nothing new for this player. */
        if (poll) *poll = bad;
        return 1;
    }
    for (j = 0; j < s_np; j++) {
        uint32_t k;
        if (j == s_slot) continue;
        for (k = s_unchecked; k < s_polls && k < s_have[j]; k++) s_predicted[j][k & (NB_RING - 1)] = 0;
    }
    upto = confirmed_n();
    if (upto > s_polls) upto = s_polls;
    if (upto > s_unchecked) s_unchecked = upto;
    /* nothing predicted is outstanding below the first unconfirmed poll */
    if (s_unchecked > s_polls) s_unchecked = s_polls;
    return 0;
}

/* A player's input for poll k on a replay: the real one when it is in, else
 * a prediction (their last known input). Changes nothing (a refused
 * rollback leaves every prediction as the frames used it). */
static np_pad remote_value(int j, uint32_t k)
{
    np_pad v;
    if (j == s_slot) return s_local[k & (NB_RING - 1)];
    if (k < s_have[j]) v = s_in[j][k & (NB_RING - 1)];
    else if (s_gone) memset(&v, 0, sizeof v);
    else if (s_have[j]) v = s_in[j][(s_have[j] - 1) & (NB_RING - 1)];
    else memset(&v, 0, sizeof v);
    return v;
}
void netboot_remote_input(uint32_t k, struct XBOX_INPUT_STATE *out)
{
    np_pad v = remote_value(s_slot == 0 ? 1 : 0, k);
    pad_for_game(out, &v);
}

/* rollback.114: inputs on a replay come from here (the input tape is
 * lenient): the polls start again where the first replayed frame began and
 * advance as the live ones do, at the first controller read after a
 * present. */
static uint32_t s_rp_poll;
static unsigned s_rp_cur_frame;
static np_pad   s_rp_cur[NB_MAXP];
unsigned netboot_cur_frame(void) { return s_cur_frame; }
static uint32_t s_rp_begin;   /* rollback.266: the first poll the last resimulation ran */
void netboot_replay_begin(uint32_t poll, unsigned cur_frame)
{
    int j;
    s_rp_poll = poll; s_rp_cur_frame = cur_frame;
    s_rp_begin = poll;
    if (poll) {   /* the reads before the first new poll use the one before */
        uint32_t k = poll - 1;
        for (j = 0; j < s_np; j++) s_rp_cur[j] = remote_value(j, k);
    } else memset(s_rp_cur, 0, sizeof s_rp_cur);
    memcpy(s_aux_live, s_aux, sizeof s_aux);   /* 2.0.1.9 */
    aux_from(s_rp_cur);
}
uint32_t netboot_replay_end(void) { return s_rp_poll; }
void netboot_replay_cancel(void) { memcpy(s_aux, s_aux_live, sizeof s_aux); }
DWORD netboot_replay_input_state(DWORD port, struct XBOX_INPUT_STATE *out)
{
    extern unsigned g_doa3_frames_presented;
    if (g_doa3_frames_presented != s_rp_cur_frame) {
        uint32_t k = s_rp_poll;
        int j;
        s_rp_cur_frame = g_doa3_frames_presented;
        for (j = 0; j < s_np; j++) s_rp_cur[j] = remote_value(j, k);
        s_rp_poll = k + 1;
        aux_from(s_rp_cur);   /* 2.0.1.9 */
    }
    if (port >= (DWORD)s_np) return ERROR_DEVICE_NOT_CONNECTED;
    if (out) pad_for_game(out, &s_rp_cur[port]);
    return ERROR_SUCCESS;
}

/* After a rollback replayed the frames from poll `from` on. */
void netboot_rolled_back(uint32_t from, unsigned frames)
{
    if (s_replay && s_rp_wrong_at != 0xFFFFFFFFu && from <= s_rp_wrong_at) s_rp_wrong_at = 0xFFFFFFFFu;   /* rollback.265: corrected */
    {   uint32_t q;   /* rollback.261 */
        for (q = from; q < s_polls && q - from < NB_RING; q++) if (s_resims[q & (NB_RING - 1)] < 0xFFFF) s_resims[q & (NB_RING - 1)]++; }
    s_rb_count++; s_rb_frames += frames;
    if (frames > s_rb_window) s_rb_window = frames;
    if (frames > s_rb_max) s_rb_max = frames;
    s_rb_last = frames;
    if (from > s_rp_begin) from = s_rp_begin;   /* rollback.266: the frame's polls before the wrong one ran again too, on the guesses of now */
    if (s_unchecked > from) s_unchecked = from;
    {   /* what the replay used is now what each poll ran on */
        uint32_t q;
        int j;
        for (j = 0; j < s_np; j++) {
            if (j == s_slot) continue;
            for (q = from; q < s_polls; q++) {
                uint32_t r = q & (NB_RING - 1);
                if (q < s_have[j]) s_predicted[j][r] = 0;
                else { s_pred[j][r] = remote_value(j, q); s_predicted[j][r] = 1; }
            }
        }
    }
    if (s_polls) {
        /* reads of the current poll still to come in this frame use what the
         * replay used (the real input, or the fresh prediction) */
        uint32_t r = (s_polls - 1) & (NB_RING - 1);
        int j;
        for (j = 0; j < s_np; j++) {
            if (j == s_slot) continue;
            s_cur[j] = (s_polls - 1 < s_have[j]) ? s_in[j][r] : s_pred[j][r];
            if (s_gone && s_polls - 1 >= s_have[j]) memset(&s_cur[j], 0, sizeof(np_pad));
        }
    }
    aux_from(s_cur);   /* 2.0.1.9: the live pads again */
    /* the replayed polls below what is in are now right */
    netboot_mispredicted(NULL);
}

/* rollback.117: the frame that began at poll `poll` (netboot_cur_frame()
 * then `cur_frame`) has been undone and runs again: its polls are taken back
 * and run again from the same inputs (settled first, so all of them are the
 * real ones; this side's own were sent and stay as they are). */
void netboot_undo_polls(uint32_t poll, unsigned cur_frame)
{
    uint32_t q;
    int j;
    if (poll > s_polls) return;
    for (j = 0; j < NB_MAXP; j++) for (q = poll; q < s_polls; q++) s_predicted[j][q & (NB_RING - 1)] = 0;
    s_polls = poll;
    if (s_unchecked > poll) s_unchecked = poll;
    s_cur_frame = cur_frame;
    if (poll) {
        uint32_t k = poll - 1;
        for (j = 0; j < s_np; j++) s_cur[j] = remote_value(j, k);
    } else memset(s_cur, 0, sizeof s_cur);
    aux_from(s_cur);   /* 2.0.1.9 */
}

/* All polls so far confirmed (and checked): blocks like a lockstep wait. */
int netboot_settle(void)
{
    DWORD t0 = GetTickCount(), last_present = t0;
    while (!s_gone && confirmed_n() < s_polls) {
        DWORD now;
        drain();
        if (confirmed_n() >= s_polls) break;
        now = GetTickCount();
        if (now - s_last_send >= NB_RESEND_MS) send_inputs();
        if (now - t0 > NB_STALL_MS) s_stalling = 1;
        if (tick_diff(now, oldest_rx()) > (int32_t)NB_TIMEOUT_MS && left_timed_out()) continue;   /* rollback.383 */
        if (tick_diff(now, oldest_rx()) > (int32_t)NB_TIMEOUT_MS) {
            s_gone = 1;
            banner(s_np > 2 ? "Lost the connection to a player. Netplay has ended." :
                   "Lost the connection to the other player. Netplay has ended.", 0);
            fprintf(stderr, "[NETBOOT] connection lost while settling (poll %u)\n", s_polls);
            fflush(stderr);
            break;
        }
        if (now - last_present > 50) { d3d8_PresentHold(); last_present = now; }
        doa3_pump_messages();
        Sleep(1);
    }
    s_stalling = 0;
    return !s_gone;
}

/* A rollback that was needed but could not be done: the games now differ. */
void netboot_rollback_failed(const char *why, uint32_t poll)
{
    char t[200];
    fprintf(stderr, "[NETBOOT] rollback to poll %u not possible (%s): the games will differ from here\n", poll, why);
    fflush(stderr);
    if (!s_desync) {
        _snprintf(t, sizeof t - 1, "Netplay could not correct a prediction (%s); the games are out of sync.", why);
        t[sizeof t - 1] = 0;
        banner(t, 15000);
    }
    /* rollback.118: the wrong prediction stays as it ran. Until now it also
     * stayed unchecked, and every memory check after it was skipped as
     * standing on a prediction (rb116, Matt's side: none of the 82 after
     * poll 5251 ran), so whether the games really differed was never seen.
     * Every poll is settled and taken as it ran: the checks go on and show
     * a difference if there is one. */
    netboot_settle();
    {   uint32_t q;
        int j;
        for (j = 0; j < NB_MAXP; j++) for (q = s_unchecked; q < s_polls; q++) s_predicted[j][q & (NB_RING - 1)] = 0;
        s_unchecked = s_polls; }
}


/* ── rollback.196: player key, replays, leaving ─────────────────────── */

/* A random key made once per install ([Online] PlayerKey), naming this
 * player in replay file names until the lobby gives players names. */
uint32_t netboot_player_key(void)
{
    const char *ini = doa3_settings_ini_path();
    char v[16];
    uint32_t k = 0;
    GetPrivateProfileStringA("Online", "PlayerKey", "", v, sizeof v, ini);
    if (v[0]) k = (uint32_t)strtoul(v, NULL, 16);
    if (!k) {
        LARGE_INTEGER q;
        QueryPerformanceCounter(&q);
        k = (uint32_t)q.QuadPart ^ (uint32_t)(q.QuadPart >> 32) ^ (GetCurrentProcessId() << 16) ^ GetTickCount();
        k = k * 2654435761u ^ (k >> 15);
        if (!k) k = 1;
        _snprintf(v, sizeof v - 1, "%08X", k); v[sizeof v - 1] = 0;
        WritePrivateProfileStringA("Online", "PlayerKey", v, ini);
    }
    return k;
}

/* rollback.216: [Online] SaveReplays (0/1, default 0): whether a netplay
 * session is recorded to Replays\. Read when the session connects. */
int netboot_save_replays(void)
{
    return GetPrivateProfileIntA("Online", "SaveReplays", 0, doa3_settings_ini_path()) != 0;
}
void netboot_set_save_replays(int on)
{
    WritePrivateProfileStringA("Online", "SaveReplays", on ? "1" : "0", doa3_settings_ini_path());
}

int netboot_is_replay(void) { return s_on && s_replay; }
int netboot_doa2u(void) { return s_on && s_d2; }   /* rollback.401: this session uses the DOA2U costumes */
int netboot_3ppcos(void) { return s_on && s_pp3; }   /* rollback.474: and the DOA3++ ones */

static int replay_newer(const void *a, const void *b)
{
    return strcmp(((const netboot_replay *)b)->file, ((const netboot_replay *)a)->file);
}

int netboot_replay_list(netboot_replay *out, int max)
{
    char pat[MAX_PATH], path[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int n = 0;
    if (!rec_dir()) return 0;
    /* a session that did not end cleanly: count its frames from its size */
    _snprintf(pat, sizeof pat - 1, "%s*.part", s_rec_dir); pat[sizeof pat - 1] = 0;
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            uint64_t size = ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            char cur[MAX_PATH];
            if (s_rec && s_rec_stamp[0] && strncmp(fd.cFileName, s_rec_stamp, strlen(s_rec_stamp)) == 0) continue;
            uint64_t hs = sizeof(nb_rec_hdr);
            unsigned pads = 2;
            _snprintf(cur, sizeof cur - 1, "%s", fd.cFileName); cur[sizeof cur - 1] = 0;
            {   nb_rec_hdr hh;   /* rollback.246: version 2 has the names after it */
                FILE *pf;
                _snprintf(path, sizeof path - 1, "%s%s", s_rec_dir, cur); path[sizeof path - 1] = 0;
                pf = fopen(path, "rb");
                if (pf) {
                    if (fread(&hh, sizeof hh, 1, pf) == 1) {
                        if (hh.version >= 2) hs += sizeof(nb_rec_names);
                        if (hh.version >= 3) hs += sizeof(nb_rec_more);
                        if (hh.version >= 4) hs += sizeof(nb_rec_game);   /* 2.0.0 */
                        if (hh.version >= 3 && (hh.coop & 0x10)) pads = 4;   /* rollback.251 */
                    }
                    fclose(pf);
                }
            }
            rec_rename(cur, size > hs ? (uint32_t)((size - hs) / (pads * sizeof(np_pad))) : 0);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    _snprintf(pat, sizeof pat - 1, "%s*.bin", s_rec_dir); pat[sizeof pat - 1] = 0;
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        netboot_replay *r;
        unsigned y, mo, d, hh, mi, ss, frames, p1, p2;
        if (n >= max) break;
        if (sscanf(fd.cFileName, "%4u%2u%2u-%2u%2u%2u_%u_%8X_%8X.bin", &y, &mo, &d, &hh, &mi, &ss,
                   &frames, &p1, &p2) != 9) continue;
        r = &out[n++];
        memset(r, 0, sizeof *r);
        _snprintf(path, sizeof path - 1, "%s", fd.cFileName); path[sizeof path - 1] = 0;
        strncpy(r->file, path, sizeof r->file - 1);
        {   SYSTEMTIME u, l;
            memset(&u, 0, sizeof u);
            u.wYear = (WORD)y; u.wMonth = (WORD)mo; u.wDay = (WORD)d; u.wHour = (WORD)hh; u.wMinute = (WORD)mi; u.wSecond = (WORD)ss;
            if (!SystemTimeToTzSpecificLocalTime(NULL, &u, &l)) l = u;
            r->year = l.wYear; r->month = l.wMonth; r->day = l.wDay; r->hour = l.wHour; r->minute = l.wMinute; }
        r->frames = frames; r->p1 = p1; r->p2 = p2;
        r->mine = p1 == netboot_player_key() ? 1 : p2 == netboot_player_key() ? 2 : 0;
        r->room = -1;
        r->players = 2;
        r->game = -1;   /* 2.0.0 */
        {   /* rollback.246: the room type and, from version 2, the names */
            nb_rec_hdr hh;
            FILE *pf;
            char full[MAX_PATH];
            _snprintf(full, sizeof full - 1, "%s%s", s_rec_dir, fd.cFileName); full[sizeof full - 1] = 0;
            pf = fopen(full, "rb");
            if (pf) {
                if (fread(&hh, sizeof hh, 1, pf) == 1 && hh.magic == NB_REC_MAGIC) {
                    r->room = (int)((hh.coop >> 1) & 7) - 1;
                    r->d2 = (hh.coop & 0x40) != 0;   /* rollback.402 */
                    r->players = (hh.version >= 3 && (hh.coop & 0x10)) ? ((hh.coop & 0x20) ? 3 : 4) : 2;   /* rollback.251; rollback.334: 3 */
                    if (hh.version >= 2) {
                        nb_rec_names nm;
                        if (fread(&nm, sizeof nm, 1, pf) == 1) {
                            memcpy(r->name1, nm.name[0], sizeof r->name1); r->name1[sizeof r->name1 - 1] = 0;
                            memcpy(r->name2, nm.name[1], sizeof r->name2); r->name2[sizeof r->name2 - 1] = 0;
                        }
                    }
                    if (hh.version >= 3 && r->players >= 3) {
                        nb_rec_more mo;
                        if (fread(&mo, sizeof mo, 1, pf) == 1) {
                            memcpy(r->name3, mo.name[0], sizeof r->name3); r->name3[sizeof r->name3 - 1] = 0;
                            memcpy(r->name4, mo.name[1], sizeof r->name4); r->name4[sizeof r->name4 - 1] = 0;
                            if (!r->mine) r->mine = mo.key[0] == netboot_player_key() ? 3 : mo.key[1] == netboot_player_key() ? 4 : 0;
                        }
                    }
                    r->game = rec_game(pf, &hh);   /* 2.0.0 */
                }
                fclose(pf);
            }
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(out, (size_t)n, sizeof *out, replay_newer);
    return n;
}

static void restart_with(const wchar_t *args)
{
    wchar_t exe[MAX_PATH], cmd[1200];
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    memset(&pi, 0, sizeof pi);
    if (!GetModuleFileNameW(NULL, exe, MAX_PATH)) return;
    _snwprintf(cmd, 1199, L"\"%ls\" --version=%hs --version-lock=%d --home-version=%hs%ls", exe, restart_version(), doa3_version_forced(), home_version(), args); cmd[1199] = 0;   /* rollback.441/445/451 */
    {   int i;   /* rollback.250: the netplay profile stays with this process */
        for (i = 0; i < s_env_n; i++)
            SetEnvironmentVariableA(s_env_was[i].name, s_env_was[i].had ? s_env_was[i].value : NULL);
    }
    fprintf(stderr, "[NETBOOT] restarting\n");   /* rollback.354: the command line can hold addresses */
    fflush(stderr);
    (void)si; (void)pi;
    if (doa3_spawn_game(cmd)) {   /* rollback.449: the same window, with a host */
        nb_atexit();   /* the other player is told, the session is saved */
        ExitProcess(0);
    }
    fprintf(stderr, "[NETBOOT] could not restart (error %lu)\n", (unsigned long)GetLastError());
    fflush(stderr);
}

void netboot_play_replay(const char *file)
{
    wchar_t args[1100];
    char path[MAX_PATH];
    if (!rec_dir()) return;
    _snprintf(path, sizeof path - 1, "%s%s", s_rec_dir, file); path[sizeof path - 1] = 0;
    _snwprintf(args, 1099, L" --replay \"%hs\"", path); args[1099] = 0;
    {   /* 2.0.0: play it on the version it was recorded on; closing it goes home */
        nb_rec_hdr h;
        FILE *f = fopen(path, "rb");
        int g = -1;
        if (f) {
            if (fread(&h, sizeof h, 1, f) == 1 && h.magic == NB_REC_MAGIC) g = rec_game(f, &h);
            fclose(f);
        }
        s_session_version = g;
    }
    restart_with(args);
    s_session_version = -1;
}

void netboot_return_offline(void) { s_restart_version = doa3_version_home(); restart_with(L""); s_restart_version = -1; }   /* rollback.445: back to the version started with */
/* rollback.441: restart offline as another game version (GAME > Game version) */
void netboot_restart_as(int version) { s_restart_version = s_restart_home = version; restart_with(L""); s_restart_version = s_restart_home = -1; }   /* 2.0.0: the chosen version is home from now on */

/* rollback.382: the replay again from its start (the game restarts with it, as the Replays screen does) */
int netboot_can_restart_replay(void) { return s_on && s_replay && s_rp_path[0]; }
void netboot_restart_replay(void)
{
    wchar_t args[1100];
    if (!netboot_can_restart_replay()) return;
    fprintf(stderr, "[NETBOOT] replay: restarting from the start (at poll %u)\n", s_polls);
    fflush(stderr);
    _snwprintf(args, 1099, L" --replay \"%hs\"", s_rp_path); args[1099] = 0;
    restart_with(args);
}

/* ── rollback.218: spectators, public ───────────────────────────────── */

/* the offline game's host code, passed on to the restarted host game */
void netboot_set_spectate_code(const char *code)
{
    size_t i, n = 0;
    s_spec_code[0] = 0;
    if (!code) return;
    for (i = 0; code[i] && n < sizeof s_spec_code - 1; i++)   /* letters, digits and dashes only (a command line) */
        if ((code[i] >= 'A' && code[i] <= 'Z') || (code[i] >= 'a' && code[i] <= 'z') ||
            (code[i] >= '0' && code[i] <= '9') || code[i] == '-' || code[i] == '.' || code[i] == ':')
            s_spec_code[n++] = code[i];
    s_spec_code[n] = 0;
}
const char *netboot_spectate_code(void) { return s_on && s_is_host && !s_replay ? s_spec_code : ""; }
/* rollback.220: the offline host's lobby room, kept by the restarted game */
void netboot_set_lobby(int on, int priv, int pin) { s_lb_on = on != 0; s_lb_priv = priv & 3; s_lb_pin = pin; }
void netboot_set_lobby_kind(int type, int players) { s_lb_type = type; s_lb_players = players == 4 || players == 3 ? players : 2; }   /* rollback.226; rollback.334 */
const char *netboot_room_code(void)
{
    static lobby_info li;
    if (!s_on || !s_is_host || s_replay || !s_lb_on) return "";
    lobby_get(&li);
    return li.code;
}
/* rollback.221: the lobby's Watch answered with its relay */
int netboot_watch_relay(uint32_t id, unsigned short port)
{
    wchar_t args[96];
    if (!id) return 0;
    _snwprintf(args, 95, L" --watch %lu %u", (unsigned long)id, (unsigned)port); args[95] = 0;
    restart_with(args);
    return 0;
}

/* the lobby's Watch: restart as a spectator from this port (where the lobby
 * saw us), with the host's code (its secret included) */
int netboot_spectate_at(const char *code, unsigned short port)
{
    wchar_t args[200];
    if (!code || !code[0]) return 0;
    _snwprintf(args, 199, L" --spectate %hs %u", code, (unsigned)port); args[199] = 0;
    restart_with(args);
    return 0;
}
int netboot_spectators(void)
{
    int i, n = 0;
    for (i = 0; i < NB_SPEC_MAX; i++) n += s_specs[i].on;
    return n;
}
int netboot_is_spectator(void) { return s_on && s_spec; }
int netboot_is_replay_viewer(void) { return s_on && s_replay && !s_spec; }   /* 2.0.1.43: a saved replay (no socket of its own) */
/* Online > Watch with copied code: restart this game as a spectator */
int netboot_spectate(const char *code)
{
    join_endpoint eps[JOIN_CODE_MAX_EP];
    char clean[JOIN_CODE_LEN];
    wchar_t args[200];
    size_t i, n = 0;
    if (!code) return 0;
    for (i = 0; code[i] && n < sizeof clean - 1; i++)
        if ((code[i] >= 'A' && code[i] <= 'Z') || (code[i] >= 'a' && code[i] <= 'z') ||
            (code[i] >= '0' && code[i] <= '9') || code[i] == '-' || code[i] == '.' || code[i] == ':')
            clean[n++] = code[i];
    clean[n] = 0;
    if (join_code_parse(clean, 7000, eps, JOIN_CODE_MAX_EP) <= 0) return 0;
    _snwprintf(args, 199, L" --spectate %hs", clean); args[199] = 0;
    restart_with(args);
    return 0;
}
