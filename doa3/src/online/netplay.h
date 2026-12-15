/**
 * netplay.h - online VS play: the connection between two machines and the
 * lockstep input exchange (GekkoNet, delay-based, no rollback).
 *
 *   Offline -> Hosting -> Connected -> In match -> Connected ...
 *   Offline -> Connecting -> Connected -> ...
 *
 * No router setup: each side asks a public STUN server what its address
 * looks like from the internet and hands that to the other player as a join
 * code (public address, LAN address, and the router mapping when UPnP gave
 * one). Both sides send to every address in the other's code, which opens
 * their NATs and firewalls from the inside (UDP hole punching). Usually the
 * host's code alone is enough; when the host's network only passes packets
 * to addresses it has already sent to, the host pastes the joiner's code as
 * well. Once connected, both players open Versus and pick the same battle
 * type; the match starts when both reach character select, and the session
 * core (netplay_session.c) keeps the two games identical from there. Leaving
 * Versus ends the match; the connection stays for a rematch.
 *
 * Everything runs on the game thread: netplay_poll() from the input tick,
 * the Online tab from the overlay at present time. UI actions are queued
 * and applied by the next poll.
 */
#ifndef DOA3_NETPLAY_H
#define DOA3_NETPLAY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { NPL_OFFLINE = 0, NPL_HOSTING, NPL_CONNECTING, NPL_CONNECTED, NPL_INMATCH };

typedef struct {
    int   state;              /* NPL_* */
    int   is_host;
    char  status[160];        /* one line for the tab's status row */
    char  event[200];         /* the latest notable event (refusal, disconnect, desync) */
    char  hint[240];          /* what to do next, when something is needed */
    unsigned short port;      /* the UDP port in use */
    char  peer[64];           /* the other player, for the screen (rollback.258: a name, never the address) */
    char  my_code[40];        /* this machine's join code (empty until a socket is open) */
    char  my_code_note[120];  /* what the code covers (public address found / LAN only) */
    float ping_ms;            /* round trip, averaged */
    int   delay;              /* input delay in frames in use (or that would be used) */
    int   delay_auto;
    int   match_tag;          /* 0 Single, 1 Tag */
    uint32_t match_frame;
    float frames_ahead;       /* GekkoNet: how far this side runs ahead */
    int   stalling;           /* waiting on the other side's input */
    int   desynced;
    /* rollback.244: connected: the other player's name (from its game, or
     * the lobby's introduction), whether it said it is ready (the host
     * always is), whether this game is */
    char  peer_name[24];
    int   peer_info, peer_ready, my_ready;
    /* rollback.251: the room's players (2 or 4; 0 the host): in, ready,
     * names (a joiner: from the host's roster); all_ready: the host may start */
    int   players, all_ready;
    char  pname[4][24];
    int   pin[4], pready[4];
    /* rollback.401: each player has the DOA2U costumes imported; d2_all: every
     * player in the room has (the session then uses them) */
    int   pd2[4], d2_all;
    /* rollback.480: the same for DEAD OR ALIVE 3++'s costumes.afs (the 3++ tag) */
    int   ppp[4], ppp_all;
    int   plink[4];    /* rollback.466: each player's connection: 1 wired, 2 Wi-Fi, 0 unknown, -1 not in */
    float pping[4];    /* rollback.466: the round trip from this game to each player, -1 unknown (a joiner knows the host's only) */
    int   room_type;   /* rollback.465: lobby.h's LOBBY_TYPE_*; -1 a joiner before the host's roster */
    /* rollback.108: the connection check (empty until a socket is open) */
    int   nat;                /* 0 checking / unknown, 1 open, 2 moderate, 3 strict */
    char  nat_line[160];      /* "NAT: Moderate. Port 7000: opened by UPnP." */
    char  nat_tip[200];       /* what to do about it, when something can be done */
} npl_status;

void netplay_init(void);       /* at startup: settings, winsock */
void netplay_shutdown(void);   /* at exit: leave, close the router port */
void netplay_poll(void);       /* every input tick, before netplay_input_tick */

/* Online tab actions (queued; applied by the next poll). */
void netplay_host(unsigned short port);
/* Offline: join the player whose code this is. Hosting: reach out to the
 * joiner whose code this is (for networks that drop unsolicited packets). */
void netplay_use_code(const char *code_or_address);
void netplay_disconnect(void);
/* rollback.89, host while connected: both games restart into netplay from boot. */
void netplay_start_netboot(void);

/* rollback.220: the lobby. The Online screen calls netplay_lobby_open()
 * every frame it shows (the socket opens offline when a server is set);
 * privacy applies to the next Host (PIN 0..9999). */
void netplay_lobby_open(void);
void netplay_set_host_privacy(int priv, int pin);
int  netplay_host_private(void);
int  netplay_host_pin(void);
/* rollback.244: a private room's spectators and its replay need the PIN too
 * (default on; ini [Online] PrivateReplay); the joiner's Ready (the host's
 * Start netplay waits for it); a notice for the host over the game ("<name>
 * joined your lobby", "<name> is ready"), once each: 1 when there is one. */
void netplay_set_replay_private(int on);
int  netplay_replay_private(void);
void netplay_set_ready(int on);
void netplay_kick(int slot);          /* rollback.333: host, before the start: remove player slot+1 (1-3) from the room for as long as it is open */
int  netplay_take_kicked(void);       /* rollback.333: 1 once after the host removed this game */
int  netplay_take_files_refused(void);   /* 2.0.1.42: 1 once after the host refused this game: different game files */
/* rollback.244: the host's room notices; 2.0.1.36: queued, each with its kind */
/* 2.0.1.42: FAIL, a joiner's error (could not join, the room closed), shown over the menu too */
enum { NPL_TOAST_INFO = 0, NPL_TOAST_JOINED, NPL_TOAST_READY, NPL_TOAST_LEFT, NPL_TOAST_KICKED, NPL_TOAST_FAIL };
/* 2.0.1.40: key, the player's lobby key (0: unknown) */
int  netplay_take_toast(char *buf, int cap, int *kind, uint32_t *key);
/* 2.0.1.36 (Matt): [Online] Notifications, on by default: offline, a notice
 * when someone makes a public room (saved by netplay_settings_save) */
int  netplay_notifications(void);
void netplay_set_notifications(int on);
/* rollback.226: the room's type (lobby.h LOBBY_TYPE_*) and player count (2 / 4) */
void netplay_set_room_kind(int type, int players);
void netplay_host_update_lobby(void);   /* rollback.465: Room options changed the privacy / PIN */
int  netplay_room_type(void);
int  netplay_room_players(void);

void netplay_get(npl_status *out);
/* Text to show over the game (waiting, disconnected, desync); 0 = none. */
int  netplay_banner(char *buf, int cap);
/* 2.0.1.42: the same, with its severity (the notices') */
enum { NPL_SEV_SUCCESS = 0, NPL_SEV_ERROR, NPL_SEV_WARNING, NPL_SEV_INFO };
int  netplay_banner_ex(char *buf, int cap, int *sev);

/* Settings ([Online] in doa3_settings.ini). */
unsigned short netplay_port(void);
void netplay_set_port(unsigned short port);
int  netplay_delay_auto(void);
int  netplay_delay_manual(void);
void netplay_set_delay(int automatic, int manual);
/* rollback.156: Co-Op session (host's choice; ini [Online] CoOp). The other
 * player takes the Sparring dummy or the tag partner. For the lobby later. */
int  netplay_coop(void);
void netplay_set_coop(int on);
const char *netplay_last_join(void);
/* Diagnostic logs (events file, digest logs, desync region report); off by default. */
int  netplay_diag(void);
void netplay_set_diag(int on);
int  netplay_settings_load(void);
int  netplay_settings_save(void);

/* Frame pacing (recomp_manual.c): extra wait this frame, in microseconds,
 * so the side that runs ahead drifts back instead of stalling. */
int  netplay_pacing_extra_us(void);

#ifdef __cplusplus
}
#endif

#endif /* DOA3_NETPLAY_H */
