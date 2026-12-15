/**
 * lobby.h - the online lobby client (rollback.220). Talks to doa3_server
 * (tools/doa3_server, PROTOCOL.md) from the socket the game uses for
 * netplay, so the address the server introduces is the one that works.
 *
 * The owner (netplay.c offline, netboot.c in a hosted netplay session)
 * attaches its socket, passes every received packet to lobby_handle()
 * first, and calls lobby_pump() every frame. UI calls are queued for the
 * owner's thread where it matters; the getters copy.
 */
#ifndef DOA3_LOBBY_H
#define DOA3_LOBBY_H

#include <stdint.h>
#include <winsock2.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LOBBY_NAME_MAX  20
#define LOBBY_NAME_LEN  12   /* rollback.442/444 (Matt): a player's own name (16, then 13, now 12) */
#define LOBBY_CODE_LEN  6
#define LOBBY_NO_PIN    0xFFFFu
#define LOBBY_LIST_MAX  120

enum { LOBBY_JOIN = 1, LOBBY_WATCH = 2 };

typedef struct {
    uint32_t session, key;
    uint8_t  state;          /* 1 open, 2 in a match */
    uint8_t  specs;
    uint8_t  priv;
    uint8_t  type;           /* rollback.226: LOBBY_TYPE_* */
    uint8_t  players;        /* 2 or 4 */
    uint8_t  watch_open;     /* rollback.244: private, but watching needs no PIN */
    uint8_t  d2;             /* rollback.402: the session uses the DOA2U costumes (flags bit 7) */
    uint8_t  variant;        /* rollback.432: LOBBY_VARIANT_* (another variant's room: seen, not joinable) */
    uint8_t  in;             /* 2.0.1.24: players in the room, the host too; 0 not said (a server before 5) */
    char     name[LOBBY_NAME_MAX + 1];
} lobby_entry;

/* rollback.226: what a room is for (shown in the list) */
enum { LOBBY_TYPE_SINGLES = 0, LOBBY_TYPE_TAG, LOBBY_TYPE_TIMEATTACK, LOBBY_TYPE_SURVIVAL, LOBBY_TYPE_SPARRING,
       LOBBY_TYPE_FREEPLAY, LOBBY_TYPES };   /* rollback.234: FREE PLAY */
extern const char *const lobby_type_names[LOBBY_TYPES];

/* rollback.432: the game variants sharing the lobby (server 4): 3.1 the
 * JAPAN disc, 3.2 the PAL disc, 3++ the mod. This build
 * is LOBBY_VARIANT_THIS; rooms of the others show in the list, tagged. */
enum { LOBBY_VARIANT_31 = 0, LOBBY_VARIANT_32, LOBBY_VARIANT_3PP, LOBBY_VARIANTS };
#define LOBBY_VARIANT_UNKNOWN 0xFF   /* rollback.443: an older server's list does not say */
extern int g_doa3_plus;   /* doa3pp.c: rollback.441, DEAD OR ALIVE 3++ running */
#define LOBBY_VARIANT_THIS (g_doa3_plus ? LOBBY_VARIANT_3PP : LOBBY_VARIANT_31)
extern const char *const lobby_variant_tags[LOBBY_VARIANTS];    /* rollback.433/445: "JPN", "EUR", "3++" */
/* rollback.445: announce another variant (a join / watch that restarts as the
 * room's version); -1: the running one again */
void lobby_set_variant(int v);
extern const char *const lobby_variant_needs[LOBBY_VARIANTS];   /* "This room requires ..." */

typedef struct {
    int      mode;           /* LOBBY_JOIN / LOBBY_WATCH */
    int      role;           /* 0: they come to me (I host); 1: I go to them */
    uint32_t key, token;     /* token: the host's session secret (role 1) */
    char     name[LOBBY_NAME_MAX + 1];
    uint8_t  pub_ip[4], lan_ip[4];
    uint16_t pub_port, lan_port;
} lobby_intro;

typedef struct {
    int  configured;         /* a server is set */
    int  online;             /* the server answered lately */
    int  games, hosting;     /* as it last said */
    int  host_on;            /* our session is listed */
    char code[LOBBY_CODE_LEN + 1];   /* its room code */
    int  wrong_pins;         /* wrong PIN tries on our session */
    char message[160];       /* the latest answer worth showing (errors), for 8 s */
} lobby_info;

void lobby_init(void);                   /* settings */
const char *lobby_server(void);          /* "host:port" or "" */
void lobby_set_server(const char *text);
const char *lobby_name(void);
void lobby_set_name(const char *name);

void lobby_attach(SOCKET s, uint16_t lan_port, const char *lan_ip);
void lobby_detach(void);                 /* says BYE first */
void lobby_detach_ex(int bye);           /* bye 0: keep the room for the restarted game */
int  lobby_attached(void);
void lobby_pump(void);                   /* every frame */
int  lobby_handle(const uint8_t *buf, int n, const struct sockaddr_in *from);   /* 1: a lobby packet */

void lobby_host(int state, int specs, int priv, int pin, uint32_t token);   /* priv: bit 0 private, bit 1 watching needs no PIN (rollback.244) */
void lobby_set_players_in(int n);   /* 2.0.1.24: players in the hosted room, the host too */
/* 2.0.1.36 (Matt): new public rooms, for the offline notice (server 6). With
 * notify on, HELLO asks the server for them (ROOMNEW); each is queued (4 at
 * most) for lobby_take_room_new. lobby_announce_next_host: the next room this
 * game hosts was made in Create room, so the server tells the others. */
typedef struct {
    uint32_t session, key;
    uint8_t  type;           /* LOBBY_TYPE_* */
    uint8_t  players;        /* 2-4 */
    uint8_t  variant;        /* LOBBY_VARIANT_* */
    char     name[LOBBY_NAME_MAX + 1];
} lobby_room_new;
void lobby_set_notify(int on);
void lobby_announce_next_host(void);
int  lobby_take_room_new(lobby_room_new *out);
void lobby_set_doa2u(int on);   /* rollback.402: the hosted session uses the DOA2U costumes (shown in the list) */
void lobby_set_room_kind(int type, int players);   /* rollback.226: sent with HOST */
void lobby_unhost(void);
void lobby_kick(uint32_t key);           /* rollback.333: host: refuse this player's joins while the room is open */
void lobby_refresh(void);                /* ask for the session list */
int  lobby_list(lobby_entry *out, int max);
void lobby_connect(uint32_t session, const char *code, int mode, int pin);
int  lobby_take_intro(lobby_intro *out);
/* the room asked for a PIN (private, or a wrong one): the last connect's target */
int  lobby_take_pin_needed(uint32_t *session, char code[LOBBY_CODE_LEN + 1], int *mode);
void lobby_get(lobby_info *out);

/* rollback.221: the relay. A host in a match uploads its session (36-byte
 * input pairs and a header of up to 64 bytes) once; spectators download it
 * from the server. */
typedef void (*lobby_relay_head_fn)(const uint8_t *blob, int len);
typedef void (*lobby_relay_data_fn)(uint32_t first, uint32_t total, int ended, const uint8_t *pairs, int n);
void lobby_relay_header(const void *blob, int len);                 /* host */
void lobby_relay_feed(const void *pairs, uint32_t total, int ended);   /* host, every frame */
uint32_t lobby_relay_uploaded(void);                                /* host: pairs the server has */
int  lobby_take_relay(uint32_t *id);                                /* offline: Watch answered with a relay */
void lobby_relay_watch(uint32_t id, lobby_relay_head_fn on_head, lobby_relay_data_fn on_data);   /* spectator */
void lobby_relay_get(uint32_t have);                                /* spectator: also its keepalive */
int  lobby_ready(void);
/* rollback.224: the last refusal's error code (PROTOCOL.md), once; 0 none */
int  lobby_take_error(void);
void lobby_clear_message(void);                                             /* attached and the server's address known */

#ifdef __cplusplus
}
#endif

#endif /* DOA3_LOBBY_H */
