/**
 * netboot.h - netplay from boot (rollback.89).
 *
 * Two players connect from the Online screen; the host presses Start and
 * both games restart (netboot_relaunch) with "--netboot ..." on the command
 * line. The restarted games find each other again on the same UDP ports
 * before the first guest instruction (netboot_connect), run the netplay
 * profile on the controlled clock from boot, and from then on every frame
 * in which the game reads its controllers is a lockstep frame: each side's
 * Player 1 (its own Escape-menu binding) goes to guest port 1 for the host
 * and port 2 for the joiner, delayed a fixed number of frames. A hash of
 * guest RAM is compared every 300 frames.
 */
#ifndef DOA3_NETBOOT_H
#define DOA3_NETBOOT_H

#include <stdint.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* main(): "--netboot host|join <local port> <peer a.b.c.d:port> <token hex> <delay>".
 * Sets the environment the netplay profile needs. Returns 1 when present. */
int  netboot_parse_args(int argc, char **argv);
/* main(), before the guest starts: finds the other game again. 0 = failed
 * (a message box has said why; the caller exits). */
int  netboot_connect(void);
int  netboot_active(void);

/* Input hooks (rollback_input_tape.c). */
struct XBOX_INPUT_STATE;
DWORD netboot_input_state(DWORD port, struct XBOX_INPUT_STATE *out);
/* rollback.98: each player's own controller type on their port */
unsigned char netboot_subtype(unsigned port);
/* rollback.99: each player's own controller settings into the save block,
 * after the boot loader (doa3_tdata_alloc, the start of the TDATA scan) */
int  netboot_apply_save_config(void);   /* 1 = changed something */

/* Each presented frame on the controlled clock (recomp_manual.c). */
void netboot_frame(unsigned frame);

/* Text over the game (waiting, disconnected, desync); 0 = none. */
int  netboot_banner(char *buf, int cap);
/* rollback.95: numbers for the connection bar shown over the game. */
typedef struct {
    int active, host;
    int ping_ms;              /* -1 until measured */
    int delay, rollback;      /* rollback frames: the longest in the last 300 polls (rollback.106) */
    unsigned polls, waits_recent, longest_wait_ms, hash_ok, desync_frame, silent_ms;
    int desync, stalling, gone;
    unsigned frame;           /* rollback.133: the frame from boot (60 a second), the same on both sides */
    int peer_delay;           /* rollback.192: the other player's input delay now, -1 until heard */
    float ahead;              /* rollback.192: this game's average lead over the other, in frames */
    char peer[64];
} netboot_hud_info;
void netboot_hud(netboot_hud_info *out);

/* One status line for the Online screen. */
void netboot_status(char *buf, int cap);

/* The Online screen's Start: restart this game into netplay. Does not return
 * on success. */
void netboot_relaunch(int host, unsigned short local_port, const char *peer,
                      uint32_t token, int delay, int fight_delay, int coop);
/* rollback.156: 1 in a Co-Op session (the host's choice, sent before the
 * restart; in a recording's header). The other player takes the Sparring
 * dummy or the tag partner (training_dummy.c). */
int netboot_coop(void);

/* rollback.196: replays. Every netplay session is saved to Replays\ next
 * to the exe as "<UTC start>_<frames>_<P1 key>_<P2 key>.bin". */
typedef struct {
    char file[96];                 /* the name in Replays\ */
    unsigned year, month, day, hour, minute;   /* the start, local time */
    unsigned frames;
    uint32_t p1, p2;               /* player keys */
    int mine;                      /* 1 or 2: this install's key is that player */
    char name1[24], name2[24];     /* rollback.246: the players' names ("" in older replays) */
    char name3[24], name4[24];     /* rollback.251: a four-player session's 3 and 4 */
    int players;                   /* rollback.251: 2 or 4 */
    int room;                      /* rollback.246: the room type (lobby.h LOBBY_TYPE_*), -1 none */
    int d2;                        /* rollback.402: the session used the DOA2U costumes */
    int game;                      /* 2.0.0: DOA3_VERSION_* it was played on, -1 unknown (older replays) */
} netboot_replay;
void netboot_set_names(const char *host, const char *join);   /* rollback.246: before netboot_relaunch */
void netboot_set_names4(const char *const names[4]);           /* rollback.251: players 1-4 */
void netboot_set_slot(int slot, int players);                  /* rollback.251: a joiner's player (1-3), before netboot_relaunch */
int  netboot_local_port(void);                                  /* rollback.251: this game's guest port */
int  netboot_ports(void);                                       /* rollback.251: 2 or 4 */
void netboot_restart_as(int version);                           /* rollback.441: offline, as DOA3_VERSION_* */
void netboot_set_session_version(int version);                  /* rollback.445: restarts for the joined / watched room; -1 off */
int  netboot_session_version(void);                              /* 2.0.1.30: the room's version (DOA3_VERSION_*): that one, else the running one */
const char *netboot_player_name(int k);                         /* rollback.427: by guest port, "" if none */
unsigned netboot_port_mask(void);                               /* rollback.251 */
uint32_t netboot_player_key(void);           /* this install's ([Online] PlayerKey) */
/* rollback.218: spectators. The host's game sends the session's inputs to
 * up to 8 spectators, who join at any time with the host's code and watch
 * a few seconds behind. */
void netboot_set_spectate_code(const char *code);   /* offline host: its code, before the restart */
const char *netboot_spectate_code(void);   /* the host's game in netplay: that code, or "" */
int  netboot_spectators(void);              /* watching now */
int  netboot_is_spectator(void);
int  netboot_is_replay_viewer(void);   /* 2.0.1.43: watching a saved replay (offline: new room notices too) */
int  netboot_spectate(const char *code);    /* restarts as a spectator; 0 if the code is not one */
int  netboot_fast_forward(void);            /* a spectator catching up: frames unpaced */
/* rollback.330: the viewer (a spectator or a saved replay): pause, fast
 * forward (the menu's switch; Right / RT held does it too), and a
 * spectator's Save replay (to Replays\, finished when the session ends) */
int  netboot_view_paused(void);
void netboot_view_set_paused(int on);
int  netboot_view_ff(void);
void netboot_view_set_ff(int on);
void netboot_view_step(void);    /* rollback.381: one frame while paused */
int  netboot_view_ended(void);   /* rollback.381: paused at the end for good */
int  netboot_can_restart_replay(void);   /* rollback.382 */
void netboot_restart_replay(void);
int  netboot_spec_save_replay(void);         /* 1: saving (or saved) */
int  netboot_spec_saving(void);            /* 0 no, 1 saving, 2 saved (rollback.331) */
/* rollback.220: the lobby */
void netboot_set_lobby(int on, int priv, int pin);   /* offline host: keep its room after the restart */
const char *netboot_room_code(void);        /* the host's game in netplay: its room code, or "" */
int  netboot_spectate_at(const char *code, unsigned short port);   /* the lobby's Watch: restart as a spectator */
int  netboot_save_replays(void);           /* rollback.216: [Online] SaveReplays (default off) */
void netboot_set_save_replays(int on);
int  netboot_replay_list(netboot_replay *out, int max);   /* newest first */
void netboot_play_replay(const char *file);  /* restarts the game into it */
int  netboot_is_replay(void);                /* this game is playing a replay */
int  netboot_doa2u(void);                    /* rollback.401: the session uses the DOA2U costumes */
int  netboot_3ppcos(void);                   /* rollback.474: the session uses the DOA3++ costumes */
void netboot_return_offline(void);           /* restarts the game offline (tells the other player) */


/* rollback.106: rollback in the fights (game/rollback_fight_window.c). */
void     netboot_predict_allow(int on);     /* the window can roll back from here */
void     netboot_fight_delay(int on);       /* rollback.190: 1 = the fight's input delay, 0 = the menus' */
uint32_t netboot_polls(void);               /* polls done */
uint32_t netboot_poll_tag(void);            /* poll + 1 of the inputs read now */
int      netboot_remote_port(void);         /* the other player's guest port */
int      netboot_mispredicted(uint32_t *poll);   /* first wrong prediction, 1 = found */
void     netboot_remote_input(uint32_t poll, struct XBOX_INPUT_STATE *out);
void     netboot_rolled_back(uint32_t from_poll, unsigned frames);
/* rollback.114: replays take their inputs from netboot */
unsigned netboot_cur_frame(void);
long long netboot_pace_extra(long long period);   /* rollback.114: the side ahead runs slower */
void     netboot_replay_begin(uint32_t poll, unsigned cur_frame);
uint32_t netboot_replay_end(void);
void     netboot_replay_cancel(void);       /* 2.0.1.9: a rollback begun with netboot_replay_begin was refused */
/* 2.0.1.9: the high byte of guest port `port`'s pad buttons (no Xbox pad
 * sets it; CO-OP Tag Sparring's shared Stagger Escape rides there, see
 * training_dummy.c) as the game's last read had it, a resimulation's
 * included. The game itself never sees the byte. */
int      netboot_pad_aux(int port);
/* rollback.232: the fight check, after each fight-window frame (native or
 * resimulated) with the polls that frame has used */
void netboot_fight_hash(uint32_t polls);
/* rollback.233: frames this game can resimulate within one frame (the
 * fights' Auto delay of the other side uses it) */
void netboot_set_resim_capacity(int frames);
/* rollback.234: the host's room type (lobby.h LOBBY_TYPE_*), -1 none */
int netboot_room(void);
int netboot_room_players(void);   /* rollback.236: the room's player count (2 or 4) */
DWORD    netboot_replay_input_state(DWORD port, struct XBOX_INPUT_STATE *out);
int      netboot_settle(void);              /* waits until every poll is confirmed */
void     netboot_undo_polls(uint32_t poll, unsigned cur_frame);   /* rollback.117: a frame undone */
void     netboot_rollback_failed(const char *why, uint32_t poll);

#ifdef __cplusplus
}
#endif
#endif
