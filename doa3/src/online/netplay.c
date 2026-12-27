/*
 * netplay.c - online VS play: finding each other, the start-parameter
 * transfer and the GekkoNet lockstep input exchange (see netplay.h).
 *
 * One UDP socket carries everything. Packets that start with "DOA3" are the
 * port's own lobby protocol (hello/welcome, punch, pings, ready, the reliable
 * start-parameter message, leave/bye); STUN answers are recognised by their
 * cookie; everything else from the peer is handed to GekkoNet through the
 * adapter below. The session core (netplay_session.c) drives this module
 * through the np_provider callbacks: it asks whether both sides are ready at
 * character select, exchanges one frame of input at a time and reports the
 * frame digest, which goes out as GekkoNet's checksum for desync detection.
 *
 * Reaching each other: a STUN request from the game socket gives the
 * public address; the join code carries it plus the LAN address, and the
 * joiner sends hellos to both (and on the local network).
 */
#include "../game/exe_path.h"
#include "../game/doa3_version.h"
/* rollback.251 (netboot.h) */
void netboot_set_slot(int slot, int players);
void netboot_set_names4(const char *const names[4]);
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <windows.h>
#include <iphlpapi.h>   /* rollback.466: wired or Wi-Fi */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdarg.h>
#include <math.h>
#include "netplay.h"
#include "netplay_session.h"
#include "net_upnp.h"
#include "join_code.h"
#include "lobby.h"   /* rollback.220 */
#include "gekkonet.h"

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)   /* mstcpip.h hides it without _WIN32_WINNT */
#endif

long d3d8_PresentHold(void);          /* d3d8_device.c: redraw the last frame + overlay */
void doa3_pump_messages(void);        /* main.c */

#define PROTO_VERSION      2u
#define PK_MAGIC           0x33414F44u  /* "DOA3" */
#define CHUNK_BYTES        1200
#define MAX_CHUNKS         64
#define DEFAULT_PORT       7000
#define PING_MS            500
#define HELLO_MS           400
#define PUNCH_MS           300
#define CONNECT_TIMEOUT_MS 90000
#define PEER_TIMEOUT_MS    20000        /* no packets at all; a stage load must not trip it */
#define READY_FRESH_MS     600
#define RETX_MS            150
#define TX_TIMEOUT_MS      15000
#define STALL_FIRST_MS     30000        /* frame 0: the start parameters are still in flight */
#define STALL_MS           12000
#define GK_RX_MAX          256
#define STUN_RETRY_MS      500
#define STUN_REFRESH_MS    15000        /* keeps the NAT mapping alive while waiting */
#define STUN_GIVEUP_MS     4000

enum { PK_HELLO = 1, PK_WELCOME, PK_PING, PK_PONG, PK_READY, PK_CHUNK, PK_ACK, PK_LEAVE, PK_BYE, PK_PUNCH, PK_DIGEST,
       PK_NETBOOT, PK_NETBOOT_ACK,     /* rollback.89: restart both games into netplay from boot */
       PK_PEER,                        /* rollback.244: name and ready, every PING_MS while connected */
       PK_ROSTER,                      /* rollback.251: the host to its joiners: who is in, who is ready */
       PK_KICK };                      /* rollback.333: the host to a joiner: removed from the room */
enum { MSG_START = 1, MSG_RESYNC = 2 };
enum { LEAVE_LEFT = 0, LEAVE_CANCEL, LEAVE_DESYNC, LEAVE_MISMATCH, LEAVE_BADSTART };

#pragma pack(push, 1)
typedef struct { uint32_t magic; uint8_t type; uint8_t flags; uint16_t len; } pk_hdr;
/* rollback.104: the version text follows the old fields, so an older build
 * still reads its part (and a shorter packet from one has no text). */
typedef struct { uint32_t proto, build; uint8_t layout[10]; uint8_t laysel; char ver[24]; uint32_t token; uint32_t disc; } pk_hello;   /* rollback.220: token, the host's session secret; 2.0.1.42: disc, the room version's files (xbox_path_disc_fingerprint_for) */
typedef struct { uint32_t proto, build; uint8_t accept; char reason[96]; char ver[24]; uint8_t code; } pk_welcome;   /* 2.0.1.42: code, WELCOME_FILES */
#define WELCOME_FILES 1   /* 2.0.1.42: refused: the game files differ from the host's */
#define PK_HELLO_OLD   (offsetof(pk_hello, ver))
#define PK_WELCOME_OLD (offsetof(pk_welcome, ver))
typedef struct { uint32_t t; } pk_ping;
typedef struct { uint8_t tag; } pk_ready;
typedef struct { uint32_t id; uint8_t msg_type; uint8_t nchunks; uint8_t idx; uint8_t pad; } pk_chunk;
typedef struct { uint32_t id; uint64_t have; } pk_ack;
typedef struct { uint32_t token; uint8_t reason; } pk_leave;   /* token: the match's, from START */
typedef struct { uint32_t frame; uint32_t n; } pk_digest;      /* + n x uint32 region hashes */
typedef struct { uint32_t token; uint8_t delay, coop, fight_delay, slot; } pk_netboot;   /* rollback.251: slot, the joiner's player (1-3) */
typedef struct { uint8_t players, ready[4]; char name[4][LOBBY_NAME_MAX + 1]; uint8_t d2[4]; uint8_t type; uint8_t link[4]; } pk_roster;   /* rollback.465: type, the room's (shown to the joiners) */   /* rollback.251; rollback.401: d2 */
typedef struct { uint8_t ready; char name[LOBBY_NAME_MAX + 1]; uint8_t d2; uint8_t link; } pk_peer;   /* rollback.466: link, the sender's (0 ?, 1 wired, 2 Wi-Fi) */   /* rollback.401: d2, the sender has the DOA2U costumes */   /* rollback.244 */   /* rollback.156: coop; rollback.190: delay = the menus' (Auto), fight_delay = the host's Input delay setting (rollback.191: the host's own only) */
#pragma pack(pop)

/* ── state ─────────────────────────────────────────────────────────── */

static int      s_state = NPL_OFFLINE;
static int      s_is_host;
static int      s_wsa;
static SOCKET   s_sock = INVALID_SOCKET;
static unsigned short s_port = DEFAULT_PORT;      /* setting */
static unsigned short s_bound_port;               /* what the socket got */
static struct sockaddr_in s_peer;
static char     s_peer_str[64];
static int      s_have_peer;
static DWORD    s_peer_last_rx, s_peer_conn_t, s_hello_sent, s_punch_sent, s_ping_sent, s_connect_t0, s_host_t0;
static uint8_t  s_peer_layout[10], s_peer_laysel;
/* rollback.251: a four-player room's players 3 and 4, on the host. Player 2
 * is s_peer as before; these connect the same way (the lobby's
 * introduction, HELLO, WELCOME) while the room is not full. A joiner learns
 * who is in from PK_ROSTER. */
typedef struct {
    int on, ready, info, rtt_n, acked, d2, link;   /* rollback.401: d2; rollback.466: link */
    uint32_t key;                    /* rollback.333: the lobby's player key (from its introduction) */
    struct sockaddr_in a;
    char str[64], name[LOBBY_NAME_MAX + 1];
    DWORD last_rx, toast_t;
    float rtt;
} np_xpeer;
static np_xpeer s_xp[2];
static pk_roster s_roster;           /* a joiner: the host's last roster */
static int      s_roster_got;
static unsigned s_nb_acked;          /* host: the joiners that answered the start (bit = slot) */
static int xp_find(const struct sockaddr_in *a)
{
    int i;
    for (i = 0; i < 2; i++) if (s_xp[i].on && a->sin_addr.s_addr == s_xp[i].a.sin_addr.s_addr && a->sin_port == s_xp[i].a.sin_port) return i;
    return -1;
}
static int xp_count(void) { return s_xp[0].on + s_xp[1].on; }
static void toast(int kind, const char *fmt, ...);
/* 2.0.1.42: the files the room's version runs with: the room's version is
 * set before the HELLO (OpConnect / Create room), else the running one */
static uint32_t room_files(void)
{
    extern int netboot_session_version(void);
    extern uint32_t xbox_path_disc_fingerprint_for(const wchar_t *overlay);
    extern const wchar_t *xbox_path_jp_dir(void);
    extern const wchar_t *xbox_path_eu_dir(void);
    extern const wchar_t *xbox_path_3pp_dir(void);
    int v = netboot_session_version();
    return xbox_path_disc_fingerprint_for(v == 2 /* DOA3_VERSION_PLUS */ ? xbox_path_3pp_dir()
                                        : v == 1 /* DOA3_VERSION_PAL */  ? xbox_path_eu_dir()
                                                                         : xbox_path_jp_dir());
}
static void toast_k(int kind, uint32_t key, const char *fmt, ...);
static float    s_rtt_avg;
static int      s_rtt_n;
static int      s_delay_auto = 1, s_delay_manual = 3, s_delay_used = 2;
static int      s_coop;     /* rollback.156: the host's Co-Op choice for Start netplay */
static int      s_diag;               /* diagnostic logs on/off (developer setting) */
static char     s_last_join[128];
static char     s_lan_ip[64];

/* where the other side may be reached (from their code) */
static join_endpoint s_cand[JOIN_CODE_MAX_EP];
static int      s_ncand;
static int      s_punching;                       /* host: sending punches to s_cand */
/* rollback.220: the session secret. The host picks a new one each time it
 * hosts; its direct code and the lobby carry it; a HELLO without it is
 * refused, so a code someone learned once stops working. */
static uint32_t s_sess_token;                     /* host: this hosting's */
static uint32_t s_join_token;                     /* joiner: the host's, from its code or the lobby */
static int      s_host_priv, s_host_pin;          /* the lobby: private, PIN */
static int      s_replay_priv = 1;                /* rollback.244: a private room's spectators and replay need the PIN too ([Online] PrivateReplay) */
/* rollback.244: the other player's name and ready, the toast for the host */
static int      s_my_ready, s_peer_ready_up, s_peer_info;
static int      s_peer_d2;   /* rollback.401: the other player (the host: player 2) has the DOA2U costumes */
/* rollback.401: bit 0 the DOA2U costumes imported; rollback.474: bit 1
 * DEAD OR ALIVE 3++'s costumes.afs imported (pd2 / the 2U badge: bit 0) */
static int my_d2(void)
{
    extern int doa2u_active(void);
    extern int doa3pp_costumes_active(void);
    return (doa2u_active() ? 1 : 0) | (doa3pp_costumes_active() ? 2 : 0);
}
/* rollback.466: how this PC reaches the internet: the adapter Windows routes
 * 8.8.8.8 through: 1 wired (Ethernet), 2 Wi-Fi, 0 anything else / unknown.
 * Looked up again every 30 s at most. */
static int my_link(void)
{
    static int v = -1;
    static DWORD t;
    DWORD now = GetTickCount();
    if (v >= 0 && now - t < 30000) return v;
    t = now; v = 0;
#ifdef _WIN32
    DWORD idx = 0;
    if (GetBestInterface(0x08080808u, &idx) == NO_ERROR) {
        ULONG sz = 16384;
        IP_ADAPTER_ADDRESSES *a = (IP_ADAPTER_ADDRESSES *)malloc(sz), *p;
        ULONG fl = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
        ULONG r = a ? GetAdaptersAddresses(AF_UNSPEC, fl, NULL, a, &sz) : ERROR_NOT_ENOUGH_MEMORY;
        if (r == ERROR_BUFFER_OVERFLOW) {
            IP_ADAPTER_ADDRESSES *b = (IP_ADAPTER_ADDRESSES *)realloc(a, sz);
            if (b) { a = b; r = GetAdaptersAddresses(AF_UNSPEC, fl, NULL, a, &sz); }
        }
        if (r == NO_ERROR)
            for (p = a; p; p = p->Next)
                if (p->IfIndex == idx) { v = p->IfType == IF_TYPE_IEEE80211 ? 2 : p->IfType == IF_TYPE_ETHERNET_CSMACD ? 1 : 0; break; }
        free(a);
    }
#else
    /* Linux / Steam Deck: find default-route interface in /proc/net/route and
     * check /sys/class/net/<iface>/wireless to distinguish Wi-Fi (2) vs Wired (1). */
    FILE *f = fopen("/proc/net/route", "r");
    if (f) {
        char line[256];
        if (fgets(line, sizeof line, f)) { /* skip header */
            while (fgets(line, sizeof line, f)) {
                char iface[64]; unsigned long dest = 1;
                if (sscanf(line, "%63s %lx", iface, &dest) == 2 && dest == 0) {
                    char wpath[128];
                    snprintf(wpath, sizeof wpath, "/sys/class/net/%s/wireless", iface);
                    v = (access(wpath, F_OK) == 0) ? 2 : 1;
                    break;
                }
            }
        }
        fclose(f);
    }
#endif
    return v;
}
static int s_peer_link;   /* rollback.466: player 2's (the host's, on a joiner) */
static char     s_peer_name[LOBBY_NAME_MAX + 1], s_intro_name[LOBBY_NAME_MAX + 1];
/* rollback.333: kicking. The host keeps who it removed while its room is
 * open (their player keys, told to the lobby too, and their addresses), and
 * refuses them; a removed joiner returns to the lobby with a notice. */
static uint32_t s_peer_key, s_intro_key;
static uint32_t s_kick_key[16];
static struct sockaddr_in s_kick_addr[16];
static int      s_nkick;
static volatile LONG s_req_kick;     /* the UI: the slot (1-3) to remove */
static volatile LONG s_kicked_note;  /* a joiner: removed (the UI takes it) */
static int kicked_key(uint32_t k) { int i; for (i = 0; i < s_nkick; i++) if (k && s_kick_key[i] == k) return 1; return 0; }
static int kicked_addr(const struct sockaddr_in *a)
{
    int i;
    for (i = 0; i < s_nkick; i++)
        if (s_kick_addr[i].sin_addr.s_addr == a->sin_addr.s_addr && s_kick_addr[i].sin_port == a->sin_port) return 1;
    return 0;
}
static DWORD    s_join_toast_t;                   /* host: someone connected, the toast not given yet */
/* 2.0.1.36: the notices queue (two in one poll both show), each with its kind */
#define NPL_TOAST_Q 8
static struct { char text[96]; int kind; uint32_t key; } s_tq[NPL_TOAST_Q];   /* 2.0.1.40: key */
static int      s_tq_n;
static SRWLOCK  s_tq_lock = SRWLOCK_INIT;
static int      s_drop_bye;                       /* 2.0.1.42: drop_peer: the other side said BYE */
static volatile LONG s_files_note;                /* 2.0.1.42: refused, different game files (the Online screen's alert) */
static int      s_notify = 1;                     /* 2.0.1.36: [Online] Notifications (new public rooms, offline) */
static int      s_room_type = LOBBY_TYPE_SINGLES, s_room_players = 2;  /* rollback.226: the room's type and player count; rollback.346: VS Singles until one is chosen (was FREE PLAY, rollback.234) */
static volatile LONG s_req_lobby;                 /* the Online screen wants the lobby (socket open offline) */

/* STUN: this machine's address as the internet sees it */
static CRITICAL_SECTION s_stun_cs;
static int      s_stun_cs_init;
static struct sockaddr_in s_stun_srv[4];
static int      s_stun_nsrv;                      /* resolved servers (written by the thread) */
static int      s_stun_resolving;
static HANDLE   s_stun_thread;
static uint8_t  s_stun_tid[12];
static DWORD    s_stun_sent, s_stun_t0, s_stun_ok_t;
static int      s_stun_valid;
/* rollback.108: the public port each STUN server saw (the NAT check) */
static int      s_nat_got[4];
static uint8_t  s_nat_ip[4][4];
static uint16_t s_nat_port[4];
static join_endpoint s_pub;

static DWORD    s_peer_ready_t;
static int      s_peer_ready_tag;
static DWORD    s_ready_sent;
static uint32_t s_match_serial;
static uint32_t s_match_token;        /* random per match, chosen by the host, carried by START and LEAVE */
static uint32_t s_start_token;        /* joiner: token of the pending START */
static DWORD    s_banner_set;         /* when the current timed banner went up */
static int      s_need_leave;         /* after a desync: no new match until character select is left */
static int      s_match_tag;
static uint32_t s_match_frame;
static float    s_frames_ahead;
static int      s_stalling, s_desynced;
static int      s_peer_left, s_end_reason;
static int      s_leave_repeat;
static int      s_in_exchange;

/* reliable message in flight (one each way is enough: only START uses it) */
static struct {
    int active; uint32_t id; uint8_t type; uint8_t *data; uint32_t len;
    int nchunks; uint64_t acked; DWORD last_send, t0;
} s_tx;
static struct {
    int active, done; uint32_t id; uint8_t type; uint8_t *data;
    int nchunks; uint64_t have; uint32_t last_len;
} s_rx;
static uint32_t s_msg_id;

/* start parameters received by a joiner, applied at its barrier */
static uint8_t *s_start_blob;
static uint32_t s_start_len;
static int      s_start_pending, s_start_tag, s_start_delay;

/* transition resync received by a joiner (applied at that transition) */
static uint8_t *s_resync_blob;
static uint32_t s_resync_len, s_resync_index;
static int      s_resync_pending;

/* GekkoNet */
static GekkoSession *s_gk;
static int      s_gk_local = -1, s_gk_remote = -1, s_gk_started;
static GekkoNetResult *s_gk_rx[GK_RX_MAX];
static int      s_gk_rx_n;
static unsigned *s_save_checksum, *s_save_len;
static unsigned char *s_save_state;
static int      s_save_frame = -2;

/* UI */
static char     s_event[200];
static char     s_banner[160];
static DWORD    s_banner_until;       /* 0 = until cleared */
static volatile LONG s_req_host, s_req_code, s_req_disconnect, s_req_netboot;
static pk_netboot s_netboot;          /* host: the start being offered */
static DWORD    s_netboot_t0, s_netboot_sent;
static unsigned short s_req_port;
static char     s_req_code_text[128];

/* ── small helpers ─────────────────────────────────────────────────── */

/* Signed 32-bit tick difference: DWORD is uint32_t on both Windows and Linux,
 * while (long) is 64-bit on LP64 Linux and zero-extends uint32_t wraparound. */
static int32_t tick_diff(DWORD a, DWORD b) { return (int32_t)(a - b); }

static void set_event(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(s_event, sizeof(s_event) - 1, fmt, ap);
    va_end(ap);
    s_event[sizeof(s_event) - 1] = 0;
    fprintf(stderr, "[NETPLAY] %s\n", s_event);
    if (s_diag) {   /* a readable history next to the game */
        FILE *f = fopen("netplay_events.txt", "a");
        if (f) {
            SYSTEMTIME t;
            GetLocalTime(&t);
            fprintf(f, "%02u:%02u:%02u.%03u %s%s frame %u: %s\n", t.wHour, t.wMinute, t.wSecond,
                    t.wMilliseconds, s_is_host ? "host" : "joiner",
                    s_state == NPL_INMATCH ? " match" : "", s_match_frame, s_event);
            fclose(f);
        }
    }
}

static void set_banner(const char *text, DWORD ms)
{
    DWORD now = GetTickCount();
    if (!text) text = "";
    /* A timed banner stays readable: a new timed one waits until the current
     * one has been up for 4 s (unless it is the same text, or the old one
     * has expired). Persistent banners (ms == 0) replace at once. */
    if (ms && s_banner[0] && s_banner_until && tick_diff(s_banner_until, now) > 0 &&
        now - s_banner_set < 4000 && strcmp(s_banner, text) != 0)
        return;
    if (strcmp(s_banner, text) != 0 || !s_banner_until) s_banner_set = now;
    strncpy(s_banner, text, sizeof(s_banner) - 1);
    s_banner[sizeof(s_banner) - 1] = 0;
    s_banner_until = ms ? now + ms : 0;
}

static void clear_persistent_banner(void)
{
    if (s_banner_until == 0) s_banner[0] = 0;
}

static void addr_str(const struct sockaddr_in *a, char *buf, int cap)
{
    const uint8_t *b = (const uint8_t *)&a->sin_addr.s_addr;
    _snprintf(buf, cap - 1, "%u.%u.%u.%u:%u",
              (unsigned)b[0], (unsigned)b[1], (unsigned)b[2], (unsigned)b[3],
              (unsigned)ntohs(a->sin_port));
    buf[cap - 1] = 0;
}

static int same_addr(const struct sockaddr_in *a, const struct sockaddr_in *b)
{
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

static void ep_to_sa(const join_endpoint *ep, struct sockaddr_in *sa)
{
    memset(sa, 0, sizeof(*sa));
    sa->sin_family = AF_INET;
    memcpy(&sa->sin_addr, ep->ip, 4);
    sa->sin_port = htons(ep->port);
}

static int is_candidate(const struct sockaddr_in *a)
{
    int i;
    for (i = 0; i < s_ncand; i++) {
        struct sockaddr_in c;
        ep_to_sa(&s_cand[i], &c);
        if (same_addr(a, &c)) return 1;
    }
    return 0;
}

static void detect_lan_ip(void)
{
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a, me;
    int l = sizeof(me);
    s_lan_ip[0] = 0;
    if (s == INVALID_SOCKET) return;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(53);
    a.sin_addr.s_addr = inet_addr("8.8.8.8");
    /* connect() on a UDP socket sends nothing; it only picks the interface */
    if (connect(s, (struct sockaddr *)&a, sizeof(a)) == 0 &&
        getsockname(s, (struct sockaddr *)&me, &l) == 0)
        strncpy(s_lan_ip, inet_ntoa(me.sin_addr), sizeof(s_lan_ip) - 1);
    closesocket(s);
}

static int sock_open(unsigned short port, int must)
{
    struct sockaddr_in a;
    u_long nb = 1;
    DWORD b = FALSE, ret = 0;
    if (s_sock != INVALID_SOCKET) { lobby_detach(); closesocket(s_sock); s_sock = INVALID_SOCKET; }
    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_sock == INVALID_SOCKET) return 0;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = INADDR_ANY;
    a.sin_port = htons(port);
    if (bind(s_sock, (struct sockaddr *)&a, sizeof(a)) != 0) {
        if (must) { closesocket(s_sock); s_sock = INVALID_SOCKET; return 0; }
        a.sin_port = 0;
        if (bind(s_sock, (struct sockaddr *)&a, sizeof(a)) != 0) {
            closesocket(s_sock); s_sock = INVALID_SOCKET; return 0;
        }
    }
    {
        int l = sizeof(a);
        if (getsockname(s_sock, (struct sockaddr *)&a, &l) == 0) s_bound_port = ntohs(a.sin_port);
        else s_bound_port = port;
    }
    ioctlsocket(s_sock, FIONBIO, &nb);
    {   /* the joiner also calls out on the local network (see poll_network) */
        BOOL on = TRUE;
        setsockopt(s_sock, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof(on));
    }
    /* an ICMP "port unreachable" from a peer that is gone must not make
     * recvfrom fail with WSAECONNRESET for every later packet */
    WSAIoctl(s_sock, SIO_UDP_CONNRESET, &b, sizeof(b), NULL, 0, &ret, NULL, NULL);
    detect_lan_ip();
    lobby_attach(s_sock, s_bound_port, s_lan_ip);   /* rollback.220 */
    return 1;
}

static void sock_close(void)
{
    if (s_sock != INVALID_SOCKET) lobby_detach();
    if (s_sock != INVALID_SOCKET) { closesocket(s_sock); s_sock = INVALID_SOCKET; }
    s_stun_valid = 0;
    s_stun_sent = 0;
}

static void send_raw(const struct sockaddr_in *to, uint8_t type, const void *body, unsigned len)
{
    uint8_t buf[1500];
    pk_hdr h;
    if (s_sock == INVALID_SOCKET || len + sizeof(h) > sizeof(buf)) return;
    h.magic = PK_MAGIC;
    h.type = type;
    h.flags = 0;
    h.len = (uint16_t)len;
    memcpy(buf, &h, sizeof(h));
    if (len) memcpy(buf + sizeof(h), body, len);
    sendto(s_sock, (const char *)buf, (int)(sizeof(h) + len), 0, (const struct sockaddr *)to, sizeof(*to));
}

static void send_peer(uint8_t type, const void *body, unsigned len)
{
    if (s_have_peer) send_raw(&s_peer, type, body, len);
}

static void send_candidates(uint8_t type, const void *body, unsigned len)
{
    int i;
    for (i = 0; i < s_ncand; i++) {
        struct sockaddr_in sa;
        ep_to_sa(&s_cand[i], &sa);
        send_raw(&sa, type, body, len);
    }
}

static void send_leave(uint32_t token, uint8_t reason)
{
    pk_leave l;
    l.token = token;
    l.reason = reason;
    send_peer(PK_LEAVE, &l, sizeof(l));
}

/* Desync forensics: the side that notices sends its per-region hashes for
 * that frame; the receiver names the regions that differ from its own, so
 * the events file says what went different without swapping log files. */
static void send_digest(uint32_t frame)
{
    if (!s_diag) return;
    uint8_t buf[sizeof(pk_digest) + NP_MAX_REGIONS * 4];
    pk_digest d;
    uint32_t h[NP_MAX_REGIONS];
    int n = netplay_session_frame_regions(frame, h, NP_MAX_REGIONS), i;
    if (n <= 0) return;
    d.frame = frame;
    d.n = (uint32_t)n;
    memcpy(buf, &d, sizeof(d));
    memcpy(buf + sizeof(d), h, (size_t)n * 4);
    /* plus the raw selection bytes now: side 0/1 (char, costume, side) and
     * the per-player pick tables, so the report shows the values themselves */
    netplay_session_peek(0x484C49u, buf + sizeof(d) + (size_t)n * 4, 3);
    netplay_session_peek(0x484CB1u, buf + sizeof(d) + (size_t)n * 4 + 3, 3);
    netplay_session_peek(0x484C34u, buf + sizeof(d) + (size_t)n * 4 + 6, 10);
    for (i = 0; i < 2; i++) send_peer(PK_DIGEST, buf, (unsigned)(sizeof(d) + (size_t)n * 4 + 16));
}

static void hex16(const uint8_t *b, char *out)
{
    int i;
    for (i = 0; i < 16; i++) sprintf(out + i * 2 + (i >= 6 ? 1 : 0) + (i >= 3 ? 1 : 0), "%02X", b[i]);
    out[6] = ' '; out[13] = ' ';
    out[35] = 0;
}

static void compare_digest(uint32_t frame, const uint32_t *theirs, int n, const uint8_t *raw_theirs)
{
    if (!s_diag) return;
    uint32_t ours[NP_MAX_REGIONS];
    char line[480], a[40], b[40];
    uint8_t raw[16];
    int m = netplay_session_frame_regions(frame, ours, NP_MAX_REGIONS), k, len = 0, nd = 0;
    netplay_session_peek(0x484C49u, raw, 3);
    netplay_session_peek(0x484CB1u, raw + 3, 3);
    netplay_session_peek(0x484C34u, raw + 6, 10);
    hex16(raw, a);
    if (raw_theirs) hex16(raw_theirs, b); else strcpy(b, "?");
    if (m <= 0) {
        set_event("Desync at frame %u: no record of that frame here. sel/picks ours %s theirs %s", frame, a, b);
        return;
    }
    if (n < m) m = n;
    len = _snprintf(line, sizeof(line) - 1, "Desync at frame %u, regions that differ:", frame);
    for (k = 0; k < m && len < (int)sizeof(line) - 120; k++) {
        if (ours[k] != theirs[k]) {
            len += _snprintf(line + len, sizeof(line) - 1 - len, " %s(%08X/%08X)",
                             netplay_session_region_name(k), ours[k], theirs[k]);
            nd++;
        }
    }
    if (!nd) len += _snprintf(line + len, sizeof(line) - 1 - len, " none (same hashes: the frame numbering differs)");
    _snprintf(line + len, sizeof(line) - 1 - len, " | sel/picks ours %s theirs %s", a, b);
    line[sizeof(line) - 1] = 0;
    set_event("%s", line);
    netplay_session_set_end_note(line);
}

static int auto_delay(void)
{
    int d;
    if (!s_rtt_n) return 2;
    d = (int)ceilf((s_rtt_avg * 0.5f) / 16.667f) + 1;
    if (d < 1) d = 1;
    if (d > 8) d = 8;
    return d;
}

/* ── STUN: what the internet sees ──────────────────────────────────── */

static const char *k_stun_hosts[] = { "stun.l.google.com:19302", "stun1.l.google.com:19302",
                                      "stun.cloudflare.com:3478", "stun2.l.google.com:19302" };

static DWORD WINAPI stun_resolve_thread(LPVOID arg)
{
    struct sockaddr_in found[4];
    int n = 0, i;
    (void)arg;
    for (i = 0; i < 4 && n < 4; i++) {
        char host[64], *colon;
        struct addrinfo hints, *res = NULL;
        strncpy(host, k_stun_hosts[i], sizeof(host) - 1);
        host[sizeof(host) - 1] = 0;
        colon = strchr(host, ':');
        if (!colon) continue;
        *colon = 0;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(host, colon + 1, &hints, &res) == 0 && res) {
            memcpy(&found[n], res->ai_addr, sizeof(struct sockaddr_in));
            n++;
            freeaddrinfo(res);
        }
    }
    EnterCriticalSection(&s_stun_cs);
    memcpy(s_stun_srv, found, sizeof(found));
    s_stun_nsrv = n;
    s_stun_resolving = 0;
    LeaveCriticalSection(&s_stun_cs);
    return 0;
}

static void stun_start(void)
{
    if (!s_stun_cs_init) { InitializeCriticalSection(&s_stun_cs); s_stun_cs_init = 1; }
    s_stun_valid = 0;
    s_stun_sent = 0;
    memset(s_nat_got, 0, sizeof s_nat_got);
    s_stun_t0 = GetTickCount();
    s_stun_ok_t = 0;
    EnterCriticalSection(&s_stun_cs);
    if (!s_stun_nsrv && !s_stun_resolving) {
        s_stun_resolving = 1;
        if (s_stun_thread) CloseHandle(s_stun_thread);
        s_stun_thread = CreateThread(NULL, 0, stun_resolve_thread, NULL, 0, NULL);
        if (!s_stun_thread) s_stun_resolving = 0;
    }
    LeaveCriticalSection(&s_stun_cs);
}

static void stun_send(void)
{
    uint8_t req[20];
    int i, n;
    struct sockaddr_in srv[4];
    if (s_sock == INVALID_SOCKET || !s_stun_cs_init) return;   /* rollback.222: before stun_start (the lobby's socket) */
    EnterCriticalSection(&s_stun_cs);
    n = s_stun_nsrv;
    memcpy(srv, s_stun_srv, sizeof(srv));
    LeaveCriticalSection(&s_stun_cs);
    if (!n) return;
    for (i = 0; i < 12; i++) s_stun_tid[i] = (uint8_t)(rand() & 0xFF);
    memset(req, 0, sizeof(req));
    req[0] = 0x00; req[1] = 0x01;            /* binding request */
    req[4] = 0x21; req[5] = 0x12; req[6] = 0xA4; req[7] = 0x42;
    memcpy(req + 8, s_stun_tid, 12);
    for (i = 0; i < n; i++)
        sendto(s_sock, (const char *)req, sizeof(req), 0, (const struct sockaddr *)&srv[i], sizeof(srv[i]));
    s_stun_sent = GetTickCount() ? GetTickCount() : 1;
}

/* A STUN message: cookie at bytes 4..7. Returns 1 when consumed. */
static int stun_handle(const uint8_t *d, int n, const struct sockaddr_in *from)
{
    uint16_t mt, ml;
    int p;
    if (n < 20 || d[4] != 0x21 || d[5] != 0x12 || d[6] != 0xA4 || d[7] != 0x42) return 0;
    mt = (uint16_t)((d[0] << 8) | d[1]);
    ml = (uint16_t)((d[2] << 8) | d[3]);
    if (mt != 0x0101 || memcmp(d + 8, s_stun_tid, 12) != 0) return 1;
    if (20 + ml > n) ml = (uint16_t)(n - 20);
    p = 20;
    while (p + 4 <= 20 + ml) {
        uint16_t at = (uint16_t)((d[p] << 8) | d[p + 1]);
        uint16_t al = (uint16_t)((d[p + 2] << 8) | d[p + 3]);
        const uint8_t *v = d + p + 4;
        if (p + 4 + al > 20 + ml) break;
        if ((at == 0x0020 || at == 0x0001) && al >= 8 && v[1] == 0x01) {
            join_endpoint ep;
            uint16_t port = (uint16_t)((v[2] << 8) | v[3]);
            memcpy(ep.ip, v + 4, 4);
            if (at == 0x0020) {
                port ^= 0x2112;
                ep.ip[0] ^= 0x21; ep.ip[1] ^= 0x12; ep.ip[2] ^= 0xA4; ep.ip[3] ^= 0x42;
            }
            ep.port = port;
            s_pub = ep;
            {   /* rollback.108: which server saw it */
                int i;
                EnterCriticalSection(&s_stun_cs);
                for (i = 0; i < s_stun_nsrv && i < 4; i++)
                    if (from && s_stun_srv[i].sin_addr.s_addr == from->sin_addr.s_addr &&
                        s_stun_srv[i].sin_port == from->sin_port) {
                        s_nat_got[i] = 1; memcpy(s_nat_ip[i], ep.ip, 4); s_nat_port[i] = port;
                    }
                LeaveCriticalSection(&s_stun_cs);
            }
            s_stun_valid = 1;
            s_stun_ok_t = GetTickCount() ? GetTickCount() : 1;
            if (at == 0x0020) return 1;   /* the XOR form is authoritative */
        }
        p += 4 + ((al + 3) & ~3);
    }
    return 1;
}

static void stun_pump(DWORD now)
{
    if (s_sock == INVALID_SOCKET) return;
    if (!s_stun_valid) {
        if (!s_stun_sent || now - s_stun_sent >= STUN_RETRY_MS) stun_send();
    } else if (!s_have_peer && now - s_stun_sent >= STUN_REFRESH_MS) {
        stun_send();              /* keeps the NAT mapping alive while waiting */
    }
}

/* This machine's join code: public (STUN), router mapping (UPnP) and LAN. */
static int my_endpoints(join_endpoint *eps)
{
    /* Two addresses in one code: public (STUN) then LAN. A router drops
     * packets sent from inside to its own public address, so the LAN one
     * has to travel too. */
    int n = 0;
    if (s_sock == INVALID_SOCKET) return 0;
    if (s_stun_valid) eps[n++] = s_pub;
    if (s_lan_ip[0] && join_endpoint_from_text(s_lan_ip, s_bound_port, &eps[n]) &&
        !(n && memcmp(&eps[n], &eps[0], sizeof(eps[0])) == 0))
        n++;
    return n;
}

/* ── reliable message (chunks + ack bitmap) ────────────────────────── */

static void tx_reset(void) { free(s_tx.data); memset(&s_tx, 0, sizeof(s_tx)); }
static void rx_reset(void) { free(s_rx.data); memset(&s_rx, 0, sizeof(s_rx)); }
static void start_reset(void)
{
    free(s_start_blob); s_start_blob = NULL; s_start_len = 0; s_start_pending = 0;
    free(s_resync_blob); s_resync_blob = NULL; s_resync_len = 0; s_resync_pending = 0;
}

static int tx_begin(uint8_t type, const void *data, uint32_t len)
{
    int n = (int)((len + CHUNK_BYTES - 1) / CHUNK_BYTES);
    if (n < 1 || n > MAX_CHUNKS) return 0;
    tx_reset();
    s_tx.data = (uint8_t *)malloc(len);
    if (!s_tx.data) return 0;
    memcpy(s_tx.data, data, len);
    s_tx.len = len;
    s_tx.type = type;
    s_tx.nchunks = n;
    s_tx.id = ++s_msg_id;
    s_tx.acked = 0;
    s_tx.t0 = GetTickCount();
    s_tx.last_send = 0;
    s_tx.active = 1;
    return 1;
}

static void tx_send_missing(void)
{
    int i;
    uint8_t buf[sizeof(pk_chunk) + CHUNK_BYTES];
    for (i = 0; i < s_tx.nchunks; i++) {
        pk_chunk c;
        uint32_t off = (uint32_t)i * CHUNK_BYTES, n = s_tx.len - off;
        if (s_tx.acked & (1ull << i)) continue;
        if (n > CHUNK_BYTES) n = CHUNK_BYTES;
        c.id = s_tx.id; c.msg_type = s_tx.type; c.nchunks = (uint8_t)s_tx.nchunks;
        c.idx = (uint8_t)i; c.pad = 0;
        memcpy(buf, &c, sizeof(c));
        memcpy(buf + sizeof(c), s_tx.data + off, n);
        send_peer(PK_CHUNK, buf, (unsigned)(sizeof(c) + n));
    }
}

static void drop_peer(const char *why);

static void tx_pump(DWORD now)
{
    if (!s_tx.active) return;
    if (now - s_tx.t0 > TX_TIMEOUT_MS) {
        tx_reset();
        drop_peer("Connection lost while sending the match start data.");
        return;
    }
    if (!s_tx.last_send || now - s_tx.last_send >= RETX_MS) {
        tx_send_missing();
        s_tx.last_send = now;
    }
}

static void rx_deliver(void)
{
    uint32_t total = (uint32_t)(s_rx.nchunks - 1) * CHUNK_BYTES + s_rx.last_len;
    if (s_rx.type == MSG_START) {
        if (s_is_host || s_state != NPL_CONNECTED || total < 6) return;
        start_reset();
        s_start_tag = s_rx.data[0];
        s_start_delay = s_rx.data[1];
        memcpy(&s_start_token, s_rx.data + 2, 4);
        s_start_len = total - 6;
        s_start_blob = (uint8_t *)malloc(s_start_len);
        if (!s_start_blob) { s_start_len = 0; return; }
        memcpy(s_start_blob, s_rx.data + 6, s_start_len);
        s_start_pending = 1;
    } else if (s_rx.type == MSG_RESYNC) {
        if (s_is_host || total < 4) return;
        free(s_resync_blob);
        memcpy(&s_resync_index, s_rx.data, 4);
        s_resync_len = total - 4;
        s_resync_blob = (uint8_t *)malloc(s_resync_len);
        if (!s_resync_blob) { s_resync_len = 0; s_resync_pending = 0; return; }
        memcpy(s_resync_blob, s_rx.data + 4, s_resync_len);
        s_resync_pending = 1;
    }
}

static void rx_chunk(const pk_chunk *c, const uint8_t *payload, unsigned plen)
{
    pk_ack a;
    if (c->nchunks < 1 || c->nchunks > MAX_CHUNKS || c->idx >= c->nchunks || plen > CHUNK_BYTES) return;
    if (!s_rx.active || s_rx.id != c->id) {
        rx_reset();
        s_rx.data = (uint8_t *)malloc((size_t)c->nchunks * CHUNK_BYTES);
        if (!s_rx.data) return;
        s_rx.active = 1;
        s_rx.id = c->id;
        s_rx.type = c->msg_type;
        s_rx.nchunks = c->nchunks;
    }
    if (!s_rx.done) {
        memcpy(s_rx.data + (size_t)c->idx * CHUNK_BYTES, payload, plen);
        s_rx.have |= 1ull << c->idx;
        if (c->idx == c->nchunks - 1) s_rx.last_len = plen;
        if (s_rx.have == ((s_rx.nchunks == 64) ? ~0ull : ((1ull << s_rx.nchunks) - 1))) {
            s_rx.done = 1;
            rx_deliver();
        }
    }
    a.id = s_rx.id;
    a.have = s_rx.have;
    send_peer(PK_ACK, &a, sizeof(a));
}

/* ── GekkoNet ──────────────────────────────────────────────────────── */

static void gk_destroy(void)
{
    int i;
    if (s_gk) gekko_destroy(&s_gk);
    s_gk = NULL;
    s_gk_started = 0;
    s_gk_local = s_gk_remote = -1;
    s_save_checksum = s_save_len = NULL;
    s_save_state = NULL;
    s_save_frame = -2;
    for (i = 0; i < s_gk_rx_n; i++) {
        free(s_gk_rx[i]->addr.data);
        free(s_gk_rx[i]->data);
        free(s_gk_rx[i]);
    }
    s_gk_rx_n = 0;
}

static void drain(void);

static void ad_send(GekkoNetAddress *addr, const char *data, int length)
{
    (void)addr;   /* the only remote actor is the peer */
    if (s_sock == INVALID_SOCKET || !s_have_peer) return;
    sendto(s_sock, data, length, 0, (const struct sockaddr *)&s_peer, sizeof(s_peer));
}

static GekkoNetResult **ad_receive(int *length)
{
    drain();
    *length = s_gk_rx_n;
    s_gk_rx_n = 0;          /* GekkoNet frees every entry it was handed */
    return s_gk_rx;
}

static void ad_free(void *p) { free(p); }

static GekkoNetAdapter k_adapter = { ad_send, ad_receive, ad_free };

static int gk_create(void)
{
    GekkoConfig cfg;
    GekkoNetAddress addr;
    gk_destroy();
    if (!s_have_peer) return 0;
    memset(&cfg, 0, sizeof(cfg));
    cfg.num_players = 2;
    cfg.max_spectators = 0;
    cfg.input_prediction_window = 0;     /* pure delay-based lockstep */
    cfg.spectator_delay = 0;
    cfg.input_size = sizeof(np_pad);
    cfg.state_size = 8;                  /* the frame digest */
    cfg.limited_saving = false;
    cfg.desync_detection = true;
    cfg.check_distance = 0;
    if (!gekko_create(&s_gk, GekkoGameSession)) { s_gk = NULL; return 0; }
    gekko_start(s_gk, &cfg);
    gekko_net_adapter_set(s_gk, &k_adapter);
    addr.data = s_peer_str;
    addr.size = (unsigned)strlen(s_peer_str);
    /* handle 0 is the host (guest port 0), handle 1 the joiner (port 1) */
    if (s_is_host) {
        s_gk_local = gekko_add_actor(s_gk, GekkoLocalPlayer, NULL);
        s_gk_remote = gekko_add_actor(s_gk, GekkoRemotePlayer, &addr);
    } else {
        s_gk_remote = gekko_add_actor(s_gk, GekkoRemotePlayer, &addr);
        s_gk_local = gekko_add_actor(s_gk, GekkoLocalPlayer, NULL);
    }
    gekko_set_disconnect_timeout(s_gk, PEER_TIMEOUT_MS);
    gekko_set_local_delay(s_gk, s_gk_local, (unsigned char)s_delay_used);
    return 1;
}

/* Session events after an update. Returns 0 when the match must end. */
static int gk_session_events(void)
{
    int n, i, ok = 1;
    GekkoSessionEvent **se = gekko_session_events(s_gk, &n);
    for (i = 0; i < n; i++) {
        switch (se[i]->type) {
        case GekkoSessionStarted:
            s_gk_started = 1;
            break;
        case GekkoPlayerDisconnected:
            /* drop_peer destroys the session, and `se` with it */
            drop_peer("The other player's connection timed out.");
            return 0;
        case GekkoDesyncDetected:
            if (s_state == NPL_INMATCH) {
                set_event("Desync at frame %d (this side %08X, other side %08X). The match was "
                          "ended; the digest logs are next to the game.",
                          se[i]->data.desynced.frame, se[i]->data.desynced.local_checksum,
                          se[i]->data.desynced.remote_checksum);
                netplay_session_set_end_note(s_event);
                send_digest((uint32_t)se[i]->data.desynced.frame);
                s_desynced = 1;
                s_end_reason = LEAVE_DESYNC;
                ok = 0;
            }
            break;
        default:
            break;
        }
    }
    return ok;
}

/* Lobby-time update: lets the handshake and keepalives run. */
static void gk_lobby_update(void)
{
    int n, i;
    GekkoGameEvent **ev;
    /* During a match only the exchange may update the session: an update
     * here (between two frames) would consume the Advance event the next
     * exchange waits for. */
    if (!s_gk || s_in_exchange || s_state == NPL_INMATCH) return;
    ev = gekko_update_session(s_gk, &n);
    for (i = 0; i < n; i++) {
        if (ev[i]->type == GekkoSaveEvent) {
            *ev[i]->data.save.checksum = 0;
            *ev[i]->data.save.state_len = 0;
        }
    }
    gk_session_events();
}

/* ── peer / connection ─────────────────────────────────────────────── */

static void banner_for_event(DWORD ms) { set_banner(s_event, ms); }

static void drop_peer(const char *why)
{
    int was_match = s_state == NPL_INMATCH;
    int host_room = s_is_host && s_state == NPL_CONNECTED;   /* 2.0.1.41: the Left notice says it, no banner */
    int joined_room = !s_is_host && s_state == NPL_CONNECTED;   /* 2.0.1.42 */
    int bye = s_drop_bye;
    s_drop_bye = 0;
    if (s_is_host && s_state == NPL_CONNECTED && xp_count()) {
        /* rollback.251: player 2 left a four-player room: player 3 moves up */
        int i = s_xp[0].on ? 0 : 1;
        np_xpeer x = s_xp[i];
        if (why && !bye && s_have_peer) { send_peer(PK_BYE, NULL, 0); send_peer(PK_BYE, NULL, 0); }
        if (why) set_event("%s", why);
        if (why) toast(NPL_TOAST_LEFT, "%s left your room", s_peer_name[0] ? s_peer_name : "A player");   /* 2.0.1.39: not a kick */
        memset(&s_xp[i], 0, sizeof s_xp[i]);
        s_peer = x.a;
        strncpy(s_peer_str, x.str, sizeof s_peer_str - 1); s_peer_str[sizeof s_peer_str - 1] = 0;
        strcpy(s_peer_name, x.name);
        s_peer_key = x.key;
        s_peer_ready_up = x.ready; s_peer_info = x.info; s_peer_d2 = x.d2; s_peer_link = x.link;   /* rollback.466 */
        s_peer_last_rx = x.last_rx;
        s_rtt_avg = x.rtt; s_rtt_n = x.rtt_n;
        s_join_toast_t = 0;
        memset(&s_netboot, 0, sizeof s_netboot);
        return;
    }
    if (why && !bye && s_have_peer) { send_peer(PK_BYE, NULL, 0); send_peer(PK_BYE, NULL, 0); }
    if (why) set_event("%s", why);
    if (was_match && why) netplay_session_set_end_note(why);
    /* 2.0.1.39 (Matt): the host's notice when the only other player leaves a
     * room (a reason: not the host's kick or its own leaving) */
    if (why && s_is_host && s_state == NPL_CONNECTED && s_have_peer)
        toast(NPL_TOAST_LEFT, "%s left your room", s_peer_name[0] ? s_peer_name : "A player");
    s_have_peer = 0;
    s_peer_str[0] = 0;
    s_peer_ready_t = 0;
    s_my_ready = s_peer_ready_up = s_peer_info = s_peer_d2 = s_peer_link = 0;   /* rollback.244; rollback.401 */
    s_peer_name[0] = 0;
    s_peer_key = 0;
    s_join_toast_t = 0;
    s_roster_got = 0;   /* rollback.251 */
    memset(&s_netboot, 0, sizeof(s_netboot));
    tx_reset();
    rx_reset();
    start_reset();
    gk_destroy();
    s_ncand = 0;
    s_punching = 0;
    s_state = s_is_host ? NPL_HOSTING : NPL_OFFLINE;
    s_host_t0 = GetTickCount();
    if (!s_is_host) {   /* rollback.445: a joined room of another version is over */
        extern void netboot_set_session_version(int v);
        netboot_set_session_version(-1);
        lobby_set_variant(-1);
    }
    if (!s_is_host) sock_close();
    netplay_set_armed(0, s_is_host ? NP_ROLE_HOST : NP_ROLE_JOINER);
    if (was_match) s_peer_left = 1;     /* the exchange loop ends the session */
    if (why && joined_room) {   /* 2.0.1.42 (Matt): a notice, over the menu too (was a banner) */
        toast(NPL_TOAST_FAIL, "%s", bye ? "The host closed the room." : "Lost the connection to the host. The room has closed.");
        clear_persistent_banner();
    } else if (why && !host_room) banner_for_event(6000);
    else clear_persistent_banner();
}

static void go_offline(void)
{
    if (s_is_host) lobby_unhost();   /* rollback.220 */
    {   int i;   /* rollback.251: players 3 and 4 too */
        for (i = 0; i < 2; i++) if (s_xp[i].on) { send_raw(&s_xp[i].a, PK_BYE, NULL, 0); send_raw(&s_xp[i].a, PK_BYE, NULL, 0); }
        memset(s_xp, 0, sizeof s_xp);
    }
    if (s_have_peer) { send_peer(PK_BYE, NULL, 0); send_peer(PK_BYE, NULL, 0); }
    drop_peer(NULL);
    if (s_is_host) upnp_unmap();
    sock_close();
    s_is_host = 0;
    s_state = NPL_OFFLINE;
    netplay_set_provider(NULL);
    {   extern void netboot_set_session_version(int v); netboot_set_session_version(-1); }   /* rollback.445 */
    lobby_set_variant(-1);
}

/* rollback.258: who the other player is, for the screen: their name, never
 * their address (anyone streaming or sharing a screenshot showed it) */
static const char *peer_label(void)
{
    return s_peer_name[0] ? s_peer_name : s_is_host ? "the other player" : "the host";
}
/* rollback.354: a player for the log: the name and the player key, never
 * the address (logs get shared, and an address locates someone) */
static const char *log_who(char *buf, int cap, const char *name, uint32_t key, const char *none)
{
    if (name && name[0] && key) _snprintf(buf, cap - 1, "%s (%08X)", name, key);
    else if (name && name[0]) _snprintf(buf, cap - 1, "%s", name);
    else if (key) _snprintf(buf, cap - 1, "%s (%08X)", none, key);
    else _snprintf(buf, cap - 1, "%s", none);
    buf[cap - 1] = 0;
    return buf;
}

static void on_connected(const struct sockaddr_in *from)
{
    s_peer = *from;
    addr_str(&s_peer, s_peer_str, sizeof(s_peer_str));
    s_have_peer = 1;
    s_peer_last_rx = GetTickCount();
    s_peer_conn_t = s_peer_last_rx;
    s_ping_sent = 0;
    s_rtt_n = 0;
    s_rtt_avg = 0;
    s_peer_ready_t = 0;
    s_my_ready = s_peer_ready_up = s_peer_info = s_peer_d2 = s_peer_link = 0;   /* rollback.244; rollback.401 */
    strcpy(s_peer_name, s_is_host ? s_intro_name : "");
    s_peer_key = s_is_host ? s_intro_key : 0;
    s_intro_name[0] = 0; s_intro_key = 0;
    s_join_toast_t = s_is_host ? (GetTickCount() ? GetTickCount() : 1) : 0;
    s_desynced = 0;
    s_match_frame = 0;
    s_punching = 0;
    s_delay_used = s_delay_auto ? auto_delay() : s_delay_manual;
    s_state = NPL_CONNECTED;
    gk_create();
    /* rollback.89: no Versus-barrier session any more; netplay runs from
     * boot after both games restart (Start, on the host's Online screen) */
    {   char w[64];   /* rollback.354: who, not where */
        fprintf(stderr, "[NETPLAY] connected to %s\n", log_who(w, sizeof w, s_peer_name, s_peer_key, s_is_host ? "the other player" : "the host")); }
    set_event("Connected.");   /* rollback.258: no addresses on screen */
    s_event[0] = 0;   /* the status line already says it */
    /* 2.0.1.41 (Matt): no banner here any more ("A player has joined..." /
     * "Joined a room..."): the host has the Joined notice, and the joiner
     * is looking at the room */
}


/* rollback.104/105: a build for the version message, by its release
 * version ("1.0.4", what players see on a release); a build too old to send
 * one is "an older version". Two builds of the same release show the same
 * number: on the development branch that means one side needs rebuilding. */
static void build_name(const char *ver, char *out, size_t cap)
{
    _snprintf(out, cap - 1, "%s", ver && ver[0] ? ver : "an older version");
    out[cap - 1] = 0;
}

/* rollback.244: a short notice for the host over the game (doa3_ui.cpp).
 * 2.0.1.36: queued, with its kind (NPL_TOAST_*) */
static void toast_v(int kind, uint32_t key, const char *fmt, va_list ap)
{
    AcquireSRWLockExclusive(&s_tq_lock);
    if (s_tq_n < NPL_TOAST_Q) {
        char *t = s_tq[s_tq_n].text;
        _vsnprintf(t, sizeof s_tq[0].text - 1, fmt, ap);
        t[sizeof s_tq[0].text - 1] = 0;
        s_tq[s_tq_n].kind = kind;
        s_tq[s_tq_n].key = key;
        s_tq_n++;
    }
    ReleaseSRWLockExclusive(&s_tq_lock);
}
static void toast(int kind, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    toast_v(kind, 0, fmt, ap);
    va_end(ap);
}
/* 2.0.1.40: with the player's key (the UI shows one Ready a player) */
static void toast_k(int kind, uint32_t key, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    toast_v(kind, key, fmt, ap);
    va_end(ap);
}

static void handle_control(const struct sockaddr_in *from, const pk_hdr *h, const uint8_t *body, unsigned blen)
{
    DWORD now = GetTickCount();
    int from_peer = s_have_peer && same_addr(from, &s_peer);
    int xi = s_is_host ? xp_find(from) : -1;   /* rollback.251: player 3 or 4 */
    if (from_peer) s_peer_last_rx = now;
    if (xi >= 0) s_xp[xi].last_rx = now;

    switch (h->type) {
    case PK_HELLO: {
        pk_hello hl;
        pk_welcome w;
        if (blen < PK_HELLO_OLD || !s_is_host || s_state == NPL_OFFLINE) return;
        memset(&hl, 0, sizeof(hl));
        memcpy(&hl, body, blen < sizeof(hl) ? blen : sizeof(hl));
        hl.ver[sizeof(hl.ver) - 1] = 0;
        memset(&w, 0, sizeof(w));
        w.proto = PROTO_VERSION;
        w.build = netplay_build_stamp();
        strcpy(w.ver, DOA3_VER_STR);
        if (!from_peer && xi < 0 && kicked_addr(from)) {   /* rollback.333 */
            w.accept = 0;
            strcpy(w.reason, "The host removed you from this room.");
            send_raw(from, PK_WELCOME, &w, sizeof(w));
            return;
        }
        if (s_have_peer && !from_peer && !(s_room_players >= 3 && (xi >= 0 || xp_count() < s_room_players - 2))) {
            w.accept = 0;
            strcpy(w.reason, s_room_players >= 3 ? "The room is full." : "The host already has an opponent.");
            send_raw(from, PK_WELCOME, &w, sizeof(w));
            return;
        }
        if (hl.proto != PROTO_VERSION || hl.build != netplay_build_stamp()) {
            char mine[48], theirs[48];
            build_name(DOA3_VER_STR, mine, sizeof mine);
            build_name(hl.ver, theirs, sizeof theirs);
            w.accept = 0;
            _snprintf(w.reason, sizeof(w.reason) - 1,
                      "Different application version (host %s, yours %s).",
                      mine, theirs);
            send_raw(from, PK_WELCOME, &w, sizeof(w));
            fprintf(stderr, "[NETPLAY] refusing a player: different version\n");   /* rollback.354: no address in the log either */
            set_event("Refused a player: different version (%s, yours %s).", theirs, mine);
            return;
        }
        if (!from_peer && (blen < sizeof(hl) || (hl.token & 0xFFFFFFu) != s_sess_token)) {   /* rollback.220 */
            w.accept = 0;
            strcpy(w.reason, "That code is old: ask the host for their current code.");
            send_raw(from, PK_WELCOME, &w, sizeof(w));
            fprintf(stderr, "[NETPLAY] refusing a player: an old code\n");
            set_event("Refused a player: Old code was used.");
            return;
        }
        if (!from_peer && xi < 0 && hl.disc != room_files()) {   /* 2.0.1.42: found before the restart, not after it */
            w.accept = 0;
            w.code = WELCOME_FILES;
            strcpy(w.reason, "The game files in HDD\\D are not the same as the host's.");
            send_raw(from, PK_WELCOME, &w, sizeof(w));
            fprintf(stderr, "[NETPLAY] refusing a player: different game files (mine %08X, theirs %08X)\n", room_files(), hl.disc);
            set_event("Refused a player: different game files.");
            return;
        }
        if (!s_have_peer) {
            memcpy(s_peer_layout, hl.layout, 10);
            s_peer_laysel = hl.laysel;
            on_connected(from);
        } else if (from_peer && s_peer_info && tick_diff(now, s_peer_conn_t) > 2000) {
            /* The same address left (with lost PK_BYE) and rejoined fresh: reset stale state. */
            memcpy(s_peer_layout, hl.layout, 10);
            s_peer_laysel = hl.laysel;
            s_peer_ready_up = 0;
            s_peer_info = 0;
            memset(&s_netboot, 0, sizeof s_netboot);
            s_peer_conn_t = now;
            gk_create();
        } else if (!from_peer && xi < 0) {   /* rollback.251: player 3 or 4 */
            int i = s_xp[0].on ? 1 : 0;
            memset(&s_xp[i], 0, sizeof s_xp[i]);
            s_xp[i].on = 1;
            s_xp[i].a = *from;
            addr_str(from, s_xp[i].str, sizeof s_xp[i].str);
            s_xp[i].last_rx = now;
            _snprintf(s_xp[i].name, sizeof s_xp[i].name - 1, "%s", s_intro_name);
            s_xp[i].key = s_intro_key;
            s_intro_name[0] = 0; s_intro_key = 0;
            s_xp[i].toast_t = now ? now : 1;
            s_punching = 0;
            memset(&s_netboot, 0, sizeof s_netboot);   /* a start under way waits for everyone again */
            {   char w[64];   /* rollback.354 */
                fprintf(stderr, "[NETPLAY] player %d is %s\n", i + 3, log_who(w, sizeof w, s_xp[i].name, s_xp[i].key, "a player")); }
            set_event("Player %d connected%s%s.", i + 3, s_xp[i].name[0] ? ": " : "", s_xp[i].name);
        }
        w.accept = 1;
        send_raw(from, PK_WELCOME, &w, sizeof(w));
        break;
    }
    case PK_WELCOME: {
        pk_welcome w;
        if (blen < PK_WELCOME_OLD || s_is_host || s_state != NPL_CONNECTING) return;
        /* the answer may come from the host's LAN address when the code
         * carried its public one (same-network case) */
        (void)is_candidate;
        memset(&w, 0, sizeof(w));
        memcpy(&w, body, blen < sizeof(w) ? blen : sizeof(w));
        w.reason[sizeof(w.reason) - 1] = 0;
        w.ver[sizeof(w.ver) - 1] = 0;
        if (!w.accept && w.build != netplay_build_stamp()) {
            /* rollback.104: written here from the welcome's version (the
             * host's reason text has room for 95 characters) */
            char mine[48], theirs[48];
            build_name(w.ver, theirs, sizeof theirs);
            build_name(DOA3_VER_STR, mine, sizeof mine);
            set_event("Different application version (host %s, yours %s).", theirs, mine);
            go_offline();
            toast(NPL_TOAST_FAIL, "%s", s_event);   /* 2.0.1.42 (Matt): a notice, over the menu too (was a banner) */
            return;
        }
        if (!w.accept && w.code == WELCOME_FILES) {   /* 2.0.1.42 (Matt): an alert on the Online screen */
            set_event("%s", w.reason);
            go_offline();
            InterlockedExchange(&s_files_note, 1);
            return;
        }
        if (!w.accept) {
            set_event("%s", w.reason[0] ? w.reason : "The host refused the connection.");
            go_offline();
            toast(NPL_TOAST_FAIL, "%s", s_event);   /* 2.0.1.42 */
            return;
        }
        on_connected(from);
        break;
    }
    case PK_PUNCH:
        /* the host reaching out to us: answer where the packet came from */
        if (!s_is_host && s_state == NPL_CONNECTING && (from_peer || is_candidate(from))) {
            pk_hello hl;
            memset(&hl, 0, sizeof hl);
            hl.proto = PROTO_VERSION;
            hl.build = netplay_build_stamp();
            strcpy(hl.ver, DOA3_VER_STR);
            hl.token = s_join_token;
            hl.disc = room_files();   /* 2.0.1.42 */
            netplay_local_layout(hl.layout, &hl.laysel);
            send_raw(from, PK_HELLO, &hl, sizeof(hl));
        }
        break;
    case PK_PING: {
        pk_ping p;
        if (blen < sizeof(p)) return;
        if (!from_peer && xi < 0) {
            /* Tell a peer that missed our kick or bye so it leaves the room immediately. */
            if (s_is_host && s_state != NPL_OFFLINE && kicked_addr(from)) send_raw(from, PK_KICK, NULL, 0);
            else if (s_state != NPL_CONNECTING) send_raw(from, PK_BYE, NULL, 0);
            return;
        }
        memcpy(&p, body, sizeof(p));
        send_raw(from, PK_PONG, &p, sizeof(p));
        break;
    }
    case PK_PONG: {
        pk_ping p;
        int32_t dt;
        float rtt;
        if (blen < sizeof(p) || (!from_peer && xi < 0)) return;
        memcpy(&p, body, sizeof(p));
        dt = tick_diff(now, p.t);
        rtt = dt > 0 ? (float)dt : 0.0f;
        if (xi >= 0) {   /* rollback.251 */
            s_xp[xi].rtt = s_xp[xi].rtt_n ? s_xp[xi].rtt * 0.8f + rtt * 0.2f : rtt;
            s_xp[xi].rtt_n++;
            break;
        }
        s_rtt_avg = s_rtt_n ? s_rtt_avg * 0.8f + rtt * 0.2f : rtt;
        s_rtt_n++;
        break;
    }
    case PK_READY: {
        pk_ready r;
        if (blen < sizeof(r) || !from_peer || s_state != NPL_CONNECTED) return;
        memcpy(&r, body, sizeof(r));
        s_peer_ready_t = now ? now : 1;
        s_peer_ready_tag = r.tag ? 1 : 0;
        break;
    }
    case PK_CHUNK: {
        pk_chunk c;
        if (blen < sizeof(c) || !from_peer) return;
        memcpy(&c, body, sizeof(c));
        rx_chunk(&c, body + sizeof(c), blen - (unsigned)sizeof(c));
        break;
    }
    case PK_ACK: {
        pk_ack a;
        if (blen < sizeof(a) || !from_peer || !s_tx.active) return;
        memcpy(&a, body, sizeof(a));
        if (a.id != s_tx.id) return;
        s_tx.acked |= a.have;
        if (s_tx.acked == ((s_tx.nchunks == 64) ? ~0ull : ((1ull << s_tx.nchunks) - 1)))
            tx_reset();
        break;
    }
    case PK_LEAVE: {
        pk_leave l;
        if (blen < sizeof(l) || !from_peer) return;
        memcpy(&l, body, sizeof(l));
        /* Only a leave for the match we are in counts. The token is random
         * per match and travels in START, so a late leave from an earlier
         * match (or for a start the other side refused) cannot end a new one. */
        if (s_state != NPL_INMATCH || l.token != s_match_token) return;
        s_peer_left = 1;
        switch (l.reason) {
        case LEAVE_LEFT:     set_event("The other player left Versus mode."); break;
        case LEAVE_DESYNC:   set_event("The other player's game reported a desync. The match was ended."); break;
        case LEAVE_MISMATCH: set_event("The other player chose a different battle type. Both pick the same one."); break;
        case LEAVE_BADSTART: set_event("The other player could not use the match start data (different build?)."); break;
        default:             set_event("The other player ended the match."); break;
        }
        netplay_session_set_end_note(s_event);
        banner_for_event(6000);
        break;
    }
    case PK_DIGEST: {
        pk_digest d;
        uint32_t theirs[NP_MAX_REGIONS];
        if (blen < sizeof(d) || !from_peer) return;
        memcpy(&d, body, sizeof(d));
        if (d.n > NP_MAX_REGIONS || blen < sizeof(d) + d.n * 4) return;
        memcpy(theirs, body + sizeof(d), (size_t)d.n * 4);
        compare_digest(d.frame, theirs, (int)d.n,
                       blen >= sizeof(d) + d.n * 4 + 16 ? body + sizeof(d) + d.n * 4 : NULL);
        break;
    }
    case PK_NETBOOT: {
        pk_netboot nbt;
        int i;
        if (blen < sizeof(nbt) || !from_peer || s_is_host || s_state != NPL_CONNECTED) return;
        memcpy(&nbt, body, sizeof(nbt));
        for (i = 0; i < 4; i++) send_peer(PK_NETBOOT_ACK, &nbt, sizeof(nbt));
        {
            char peer[64];
            unsigned short port = s_bound_port;
            extern void netboot_relaunch(int host, unsigned short local_port, const char *peer, uint32_t token, int delay, int fight_delay, int coop);
            strncpy(peer, s_peer_str, sizeof peer - 1); peer[sizeof peer - 1] = 0;
            sock_close();
            /* rollback.191: each player's own Input delay for the fights (the
             * host's fight_delay is for the host); the menus' Auto is the host's */
            {   extern void netboot_set_names(const char *host, const char *join);   /* rollback.246: for the replay */
                netboot_set_names(s_peer_name, lobby_name()); }
            {   /* rollback.251: this game's player, and everyone's names from the roster */
                int slot = nbt.slot >= 1 && nbt.slot <= 3 ? nbt.slot : 1;
                netboot_set_slot(slot, (nbt.coop & 0x10) ? ((nbt.coop & 0x20) ? 3 : 4) : 2);   /* rollback.334: bit 5 three */
                if (s_roster_got) {
                    const char *nm[4];
                    int k;
                    for (k = 0; k < 4; k++) { s_roster.name[k][LOBBY_NAME_MAX] = 0; nm[k] = s_roster.name[k]; }
                    nm[slot] = lobby_name();
                    netboot_set_names4(nm);
                }
            }
            netboot_relaunch(0, port, peer, nbt.token, nbt.delay,
                             s_delay_auto ? -1 : s_delay_manual, nbt.coop);   /* rollback.233: -1 = Auto; rollback.234: the whole byte */
            set_event("Could not restart the game for netplay.");
        }
        break;
    }
    case PK_NETBOOT_ACK: {
        pk_netboot nbt;
        if (blen < sizeof(nbt) || (!from_peer && xi < 0) || !s_is_host || !s_netboot.token) return;
        memcpy(&nbt, body, sizeof(nbt));
        if (nbt.token != s_netboot.token) return;
        s_nb_acked |= 1u << (from_peer ? 1 : 2 + xi);   /* rollback.251: every joiner first */
        if (s_room_players == 4 && s_nb_acked != 0xEu) return;
        if (s_room_players == 3 && s_nb_acked != 0x6u) return;   /* rollback.334 */
        {
            char peer[200];
            unsigned short port = s_bound_port;
            extern void netboot_relaunch(int host, unsigned short local_port, const char *peer, uint32_t token, int delay, int fight_delay, int coop);
            if (s_room_players == 4) _snprintf(peer, sizeof peer - 1, "%s,%s,%s", s_peer_str, s_xp[0].str, s_xp[1].str);   /* slots 1, 2, 3 */
            else if (s_room_players == 3) _snprintf(peer, sizeof peer - 1, "%s,%s", s_peer_str, s_xp[0].str);   /* rollback.334: slot 3 empty */
            else _snprintf(peer, sizeof peer - 1, "%s", s_peer_str);
            peer[sizeof peer - 1] = 0;
            {   /* rollback.218: the host's code goes with it, for spectators */
                extern void netboot_set_spectate_code(const char *code);
                join_endpoint eps[JOIN_CODE_MAX_EP];
                char code[JOIN_CODE_LEN];
                int neps = my_endpoints(eps);
                code[0] = 0;
                if (neps) join_code_make_tok(eps, neps, s_sess_token, code);   /* rollback.220: with the secret */
                netboot_set_spectate_code(code);
            }
            {   /* rollback.220: the restarted game keeps the room in the lobby */
                extern void netboot_set_lobby(int on, int priv, int pin);
                lobby_info li;
                lobby_get(&li);
                netboot_set_lobby(li.host_on, s_host_priv ? (s_replay_priv ? 1 : 3) : 0, s_host_pin);   /* rollback.244 */
                {   extern void netboot_set_lobby_kind(int type, int players);
                    netboot_set_lobby_kind(s_room_type, s_room_players); }
                lobby_detach_ex(0);
            }
            sock_close();   /* the UPnP mapping stays: the restarted game uses the same port */
            {   extern void netboot_set_names(const char *host, const char *join);   /* rollback.246: for the replay */
                netboot_set_names(lobby_name(), s_peer_name); }
            if (s_room_players >= 3) {   /* rollback.251 */
                const char *nm[4];
                nm[0] = lobby_name(); nm[1] = s_peer_name; nm[2] = s_xp[0].name; nm[3] = s_room_players == 4 ? s_xp[1].name : "";
                netboot_set_names4(nm);
            }
            netboot_relaunch(1, port, peer, s_netboot.token, s_netboot.delay,
                             s_netboot.fight_delay == 0xFF ? -1 : s_netboot.fight_delay, s_netboot.coop);   /* rollback.233; rollback.234 */
            set_event("Could not restart the game for netplay.");
        }
        break;
    }
    case PK_ROSTER: {   /* rollback.251: a joiner hears who is in */
        int k, i;
        if (blen < sizeof(s_roster) || s_is_host) return;
        if (!from_peer) {
            if (s_state == NPL_OFFLINE) send_raw(from, PK_BYE, NULL, 0);
            return;
        }
        memcpy(&s_roster, body, sizeof s_roster);
        for (k = 0; k < 4; k++) {
            s_roster.name[k][LOBBY_NAME_MAX] = 0;
            for (i = 0; s_roster.name[k][i]; i++)
                if ((unsigned char)s_roster.name[k][i] < 0x20 || (unsigned char)s_roster.name[k][i] > 0x7E) s_roster.name[k][i] = '?';
        }
        if (s_roster.players != 4 && s_roster.players != 3) s_roster.players = 2;   /* rollback.401: three too (a joiner showed two) */
        s_roster_got = 1;
        break;
    }
    case PK_PEER: {   /* rollback.244 */
        pk_peer pp;
        int was_ready = s_peer_ready_up;
        if (blen < sizeof(pp)) return;
        if (!from_peer && xi < 0) {
            if (s_is_host && s_state != NPL_OFFLINE && kicked_addr(from)) send_raw(from, PK_KICK, NULL, 0);
            else if (s_state != NPL_CONNECTING) send_raw(from, PK_BYE, NULL, 0);
            return;
        }
        if (s_state != NPL_CONNECTED) return;
        memcpy(&pp, body, sizeof(pp));
        pp.name[LOBBY_NAME_MAX] = 0;
        {   int i;
            for (i = 0; pp.name[i]; i++) if ((unsigned char)pp.name[i] < 0x20 || (unsigned char)pp.name[i] > 0x7E) pp.name[i] = '?';
        }
        if (xi >= 0) {   /* rollback.251: player 3 or 4 */
            np_xpeer *x = &s_xp[xi];
            int was = x->ready;
            if (pp.name[0]) strcpy(x->name, pp.name);
            x->info = 1;
            x->ready = pp.ready ? 1 : 0;
            x->d2 = pp.d2 & 3;   /* rollback.401; rollback.474: bit 1 3++ */
            x->link = pp.link <= 2 ? pp.link : 0;   /* rollback.466 */
            if (x->toast_t) { x->toast_t = 0; toast(NPL_TOAST_JOINED, "%s joined your room", x->name[0] ? x->name : "A player"); }
            if (x->ready && !was) toast_k(NPL_TOAST_READY, x->key, "%s is ready", x->name[0] ? x->name : "A player");
            break;
        }
        if (pp.name[0]) strcpy(s_peer_name, pp.name);
        s_peer_info = 1;
        s_peer_ready_up = pp.ready ? 1 : 0;
        s_peer_d2 = pp.d2 & 3;   /* rollback.401; rollback.474: bit 1 3++ */
        s_peer_link = pp.link <= 2 ? pp.link : 0;   /* rollback.466 */
        if (s_is_host && s_join_toast_t) {
            s_join_toast_t = 0;
            toast(NPL_TOAST_JOINED, "%s joined your room", s_peer_name[0] ? s_peer_name : "A player");
        }
        if (s_is_host && s_peer_ready_up && !was_ready) toast_k(NPL_TOAST_READY, s_peer_key, "%s is ready", s_peer_name[0] ? s_peer_name : "The other player");
        break;
    }
    case PK_KICK:   /* rollback.333: the host removed us */
        if (s_is_host || !from_peer || s_state == NPL_INMATCH) break;
        fprintf(stderr, "[NETPLAY] the host removed this game from the room\n");
        go_offline();
        set_event("The host removed you from the room.");
        InterlockedExchange(&s_kicked_note, 1);
        break;
    case PK_BYE:
        if (xi >= 0) {   /* rollback.251 */
            set_event("%s left.", s_xp[xi].name[0] ? s_xp[xi].name : "A player");
            toast(NPL_TOAST_LEFT, "%s left your room", s_xp[xi].name[0] ? s_xp[xi].name : "A player");
            memset(&s_xp[xi], 0, sizeof s_xp[xi]);
            memset(&s_netboot, 0, sizeof s_netboot);
            break;
        }
        if (from_peer) { s_drop_bye = 1; drop_peer("The other player disconnected."); }   /* 2.0.1.42: s_drop_bye, it said goodbye */
        break;
    default:
        break;
    }
}

static void drain(void)
{
    uint8_t buf[2048];
    if (s_sock == INVALID_SOCKET) return;
    for (;;) {
        struct sockaddr_in from;
        int fl = sizeof(from);
        int n = recvfrom(s_sock, (char *)buf, sizeof(buf), 0, (struct sockaddr *)&from, &fl);
        if (n < 0) {
            int e = WSAGetLastError();
            if (e == WSAECONNRESET || e == WSAEMSGSIZE) continue;
            break;
        }
        if (s_sock == INVALID_SOCKET) break;
        if (lobby_handle(buf, n, &from)) continue;   /* rollback.220 */
        if (n >= (int)sizeof(pk_hdr) && ((const pk_hdr *)buf)->magic == PK_MAGIC) {
            pk_hdr h;
            memcpy(&h, buf, sizeof(h));
            handle_control(&from, &h, buf + sizeof(h), (unsigned)n - (unsigned)sizeof(h));
        } else if (stun_handle(buf, n, &from)) {
            continue;
        } else if (s_gk && s_have_peer && same_addr(&from, &s_peer) && s_gk_rx_n < GK_RX_MAX) {
            GekkoNetResult *r = (GekkoNetResult *)malloc(sizeof(*r));
            s_peer_last_rx = GetTickCount();   /* match traffic is proof of life too */
            if (!r) continue;
            r->addr.size = (unsigned)strlen(s_peer_str);
            r->addr.data = malloc(r->addr.size);
            r->data_len = (unsigned)n;
            r->data = malloc((size_t)n);
            if (!r->addr.data || !r->data) { free(r->addr.data); free(r->data); free(r); continue; }
            memcpy(r->addr.data, s_peer_str, r->addr.size);
            memcpy(r->data, buf, (size_t)n);
            s_gk_rx[s_gk_rx_n++] = r;
        }
    }
}

/* rollback.220: from candidates (s_cand) and the host's token, start calling
 * the host (the code path and the lobby's introduction) */
static void start_connecting(const char *label)
{
    s_have_peer = 0;
    s_is_host = 0;
    s_state = NPL_CONNECTING;
    s_connect_t0 = GetTickCount();
    s_hello_sent = 0;
    stun_start();
    strncpy(s_last_join, label, sizeof(s_last_join) - 1);
    set_event("Connecting to %s (%d address%s)...", label, s_ncand, s_ncand == 1 ? "" : "es");
    set_banner("", 0);
}

static uint32_t new_token(void)
{
    LARGE_INTEGER q;
    uint32_t t;
    QueryPerformanceCounter(&q);
    t = ((uint32_t)q.QuadPart * 2654435761u) ^ ((uint32_t)rand() << 12) ^ GetTickCount() ^ (uint32_t)GetCurrentProcessId();
    t &= 0xFFFFFFu;
    return t ? t : 1;
}

/* rollback.220: the lobby introduced us to another game */
static void lobby_intros(void)
{
    lobby_intro in;
    uint32_t relay;
    if (lobby_take_relay(&relay) && s_state == NPL_OFFLINE) {   /* rollback.221: watch from the server */
        extern int netboot_watch_relay(uint32_t id, unsigned short port);
        set_event("Watching room...");
        lobby_detach_ex(0);
        netboot_watch_relay(relay, s_bound_port);
        return;
    }
    if (!lobby_take_intro(&in)) return;
    if (in.role == 0) {   /* they come to us: open our router to both their addresses */
        if (in.mode != LOBBY_JOIN) return;
        if (kicked_key(in.key)) { lobby_kick(in.key); return; }   /* rollback.333: removed (an older server let them through) */
        if (s_state != NPL_HOSTING && !(s_state == NPL_CONNECTED && s_is_host && s_room_players >= 3 && xp_count() < s_room_players - 2)) return;   /* rollback.251 (rollback.333: three players) */
        memcpy(s_cand[0].ip, in.pub_ip, 4); s_cand[0].port = in.pub_port;
        s_ncand = 1;
        if (in.lan_port && (in.lan_ip[0] | in.lan_ip[1] | in.lan_ip[2] | in.lan_ip[3])) {
            memcpy(s_cand[1].ip, in.lan_ip, 4); s_cand[1].port = in.lan_port;
            s_ncand = 2;
        }
        s_punching = 1;
        s_punch_sent = 0;
        _snprintf(s_intro_name, sizeof(s_intro_name) - 1, "%s", in.name);   /* rollback.244 */
        s_intro_key = in.key;   /* rollback.333 */
        set_event("%s is joining...", in.name[0] ? in.name : "A player");
        return;
    }
    if (s_state != NPL_OFFLINE) return;   /* we go to them: only from the lobby, offline */
    memcpy(s_cand[0].ip, in.pub_ip, 4); s_cand[0].port = in.pub_port;
    s_ncand = 1;
    if (in.lan_port && (in.lan_ip[0] | in.lan_ip[1] | in.lan_ip[2] | in.lan_ip[3])) {
        memcpy(s_cand[1].ip, in.lan_ip, 4); s_cand[1].port = in.lan_port;
        s_ncand = 2;
    }
    if (in.mode == LOBBY_WATCH) {   /* the spectator restarts, from this port, with the host's code */
        extern int netboot_spectate_at(const char *code, unsigned short port);
        char code[JOIN_CODE_LEN];
        join_code_make_tok(s_cand, s_ncand, in.token, code);
        set_event("Watching room...");
        lobby_detach_ex(0);
        netboot_spectate_at(code, s_bound_port);
        return;
    }
    s_join_token = in.token & 0xFFFFFFu;
    start_connecting(in.name[0] ? in.name : "the host");
}

/* Socket traffic and timers. Called from the per-frame poll and from inside
 * the lockstep wait. */
static void poll_network(void)
{
    DWORD now = GetTickCount();

    {   LONG k = InterlockedExchange(&s_req_kick, 0);   /* rollback.333 */
        if (k && s_is_host && s_state == NPL_CONNECTED) {
            struct sockaddr_in a;
            uint32_t key = 0;
            char name[LOBBY_NAME_MAX + 1] = "";
            int ok = 0, j;
            if (k == 1 && s_have_peer) { a = s_peer; key = s_peer_key; strcpy(name, s_peer_name); ok = 1; }
            else if (k >= 2 && k <= 3 && s_xp[k - 2].on) { a = s_xp[k - 2].a; key = s_xp[k - 2].key; strcpy(name, s_xp[k - 2].name); ok = 1; }
            if (ok) {
                if (s_nkick < 16) { s_kick_key[s_nkick] = key; s_kick_addr[s_nkick] = a; s_nkick++; }
                for (j = 0; j < 3; j++) send_raw(&a, PK_KICK, NULL, 0);
                if (key) lobby_kick(key);
                fprintf(stderr, "[NETPLAY] removed %s from the room (key %08X)\n", name[0] ? name : "a player", key);
                if (k == 1) drop_peer(NULL);
                else { memset(&s_xp[k - 2], 0, sizeof s_xp[k - 2]); memset(&s_netboot, 0, sizeof s_netboot); }
                set_event("%s was removed from the room.", name[0] ? name : "A player");
            }
        }
    }
    if (s_req_disconnect) {
        InterlockedExchange(&s_req_disconnect, 0);
        if (s_state != NPL_OFFLINE) {
            go_offline();
            set_event("Disconnected.");
            set_banner("", 0);
        }
    }
    if (s_sock == INVALID_SOCKET) return;
    drain();
    if (s_sock == INVALID_SOCKET) return;
    stun_pump(now);
    lobby_pump();   /* rollback.220 */
    lobby_intros();
    if (s_sock == INVALID_SOCKET) return;
    now = GetTickCount();   /* refresh after drain()/lobby_intros() so fresh timestamps are never newer than `now` */

    switch (s_state) {
    case NPL_HOSTING:
        if (s_punching && s_ncand && (!s_punch_sent || now - s_punch_sent >= PUNCH_MS)) {
            send_candidates(PK_PUNCH, NULL, 0);
            s_punch_sent = now ? now : 1;
        }
        break;
    case NPL_CONNECTING:
        if (!s_hello_sent || now - s_hello_sent >= HELLO_MS) {
            pk_hello hl;
            memset(&hl, 0, sizeof hl);
            hl.proto = PROTO_VERSION;
            hl.build = netplay_build_stamp();
            strcpy(hl.ver, DOA3_VER_STR);
            hl.token = s_join_token;
            hl.disc = room_files();   /* 2.0.1.42 */
            netplay_local_layout(hl.layout, &hl.laysel);
            send_candidates(PK_HELLO, &hl, sizeof(hl));
            {   /* also call out on the local network (usual ports) */
                struct sockaddr_in bc;
                int i;
                memset(&bc, 0, sizeof(bc));
                bc.sin_family = AF_INET;
                bc.sin_addr.s_addr = INADDR_BROADCAST;
                for (i = 0; i < s_ncand; i++) {
                    bc.sin_port = htons(s_cand[i].port);
                    send_raw(&bc, PK_HELLO, &hl, sizeof(hl));
                }
                for (i = 0; i < 10; i++) {
                    bc.sin_port = htons((unsigned short)(DEFAULT_PORT + i));
                    send_raw(&bc, PK_HELLO, &hl, sizeof(hl));
                }
                if (s_port < DEFAULT_PORT || s_port >= DEFAULT_PORT + 10) {
                    bc.sin_port = htons(s_port);
                    send_raw(&bc, PK_HELLO, &hl, sizeof(hl));
                }
            }
            s_hello_sent = now ? now : 1;
        }
        if (tick_diff(now, s_connect_t0) > (int32_t)CONNECT_TIMEOUT_MS) {
            go_offline();
            set_event("Could not reach the host. Check the code and that the host is still hosting.");
            toast(NPL_TOAST_FAIL, "%s", s_event);   /* 2.0.1.42 */
        }
        break;
    case NPL_CONNECTED:
    case NPL_INMATCH:
        if (s_punching && s_ncand && s_is_host && (!s_punch_sent || now - s_punch_sent >= PUNCH_MS)) {   /* rollback.251: player 3 or 4 coming */
            send_candidates(PK_PUNCH, NULL, 0);
            s_punch_sent = now ? now : 1;
        }
        if (!s_ping_sent || now - s_ping_sent >= PING_MS) {
            pk_ping p;
            int i;
            p.t = now;
            send_peer(PK_PING, &p, sizeof(p));
            for (i = 0; i < 2; i++) if (s_xp[i].on) send_raw(&s_xp[i].a, PK_PING, &p, sizeof p);   /* rollback.251 */
            s_ping_sent = now ? now : 1;
            if (s_state == NPL_CONNECTED) {   /* rollback.244 */
                pk_peer pp;
                memset(&pp, 0, sizeof pp);
                pp.ready = (uint8_t)(s_is_host ? 1 : s_my_ready);
                _snprintf(pp.name, sizeof(pp.name) - 1, "%s", lobby_name());
                pp.d2 = (uint8_t)my_d2();   /* rollback.401 */
                pp.link = (uint8_t)my_link();   /* rollback.466 */
                send_peer(PK_PEER, &pp, sizeof pp);
                for (i = 0; i < 2; i++) if (s_xp[i].on) send_raw(&s_xp[i].a, PK_PEER, &pp, sizeof pp);
                if (s_is_host) {   /* rollback.251: the roster, to every joiner */
                    pk_roster r;
                    memset(&r, 0, sizeof r);
                    r.players = (uint8_t)s_room_players;   /* rollback.334: 2, 3 or 4 */
                    r.type = (uint8_t)s_room_type;         /* rollback.465 */
                    _snprintf(r.name[0], LOBBY_NAME_MAX, "%s", lobby_name()); r.ready[0] = 1; r.d2[0] = (uint8_t)my_d2();
                    r.link[0] = (uint8_t)my_link();   /* rollback.466 */
                    if (s_have_peer) { _snprintf(r.name[1], LOBBY_NAME_MAX, "%s", s_peer_name[0] ? s_peer_name : "Player 2"); r.ready[1] = (uint8_t)s_peer_ready_up; r.d2[1] = (uint8_t)s_peer_d2; r.link[1] = (uint8_t)s_peer_link; }
                    for (i = 0; i < 2; i++) if (s_xp[i].on) {
                        _snprintf(r.name[2 + i], LOBBY_NAME_MAX, "%s", s_xp[i].name[0] ? s_xp[i].name : (i ? "Player 4" : "Player 3"));
                        r.ready[2 + i] = (uint8_t)s_xp[i].ready;
                        r.d2[2 + i] = (uint8_t)s_xp[i].d2;   /* rollback.401 */
                        r.link[2 + i] = (uint8_t)s_xp[i].link;   /* rollback.466 */
                    }
                    send_peer(PK_ROSTER, &r, sizeof r);
                    for (i = 0; i < 2; i++) if (s_xp[i].on) send_raw(&s_xp[i].a, PK_ROSTER, &r, sizeof r);
                }
            }
        }
        {   int i;   /* rollback.251: players 3 and 4 that went quiet */
            for (i = 0; i < 2; i++) {
                if (!s_xp[i].on) continue;
                if (s_xp[i].toast_t && tick_diff(now, s_xp[i].toast_t) > 2000) { s_xp[i].toast_t = 0; toast(NPL_TOAST_JOINED, "%s joined your room", s_xp[i].name[0] ? s_xp[i].name : "A player"); }
                if (tick_diff(now, s_xp[i].last_rx) > (int32_t)PEER_TIMEOUT_MS) {
                    send_raw(&s_xp[i].a, PK_BYE, NULL, 0);
                    send_raw(&s_xp[i].a, PK_BYE, NULL, 0);
                    set_event("Connection to %s lost.", s_xp[i].name[0] ? s_xp[i].name : "a player");
                    if (s_state == NPL_CONNECTED)   /* 2.0.1.42: as player 2's (drop_peer) */
                        toast(NPL_TOAST_LEFT, "%s left your room", s_xp[i].name[0] ? s_xp[i].name : "A player");
                    memset(&s_xp[i], 0, sizeof s_xp[i]);
                    memset(&s_netboot, 0, sizeof s_netboot);
                }
            }
        }
        if (s_is_host && s_join_toast_t && tick_diff(now, s_join_toast_t) > 2000) {   /* an older build: no name */
            s_join_toast_t = 0;
            toast(NPL_TOAST_JOINED, "%s joined your room", s_peer_name[0] ? s_peer_name : "A player");
        }
        /* signed 32-bit: drain() above may have stamped a packet newer than `now` */
        if (tick_diff(now, s_peer_last_rx) > (int32_t)PEER_TIMEOUT_MS) {
            drop_peer("Connection to the other player lost.");
            return;
        }
        if (s_leave_repeat > 0) { send_leave(s_match_serial, (uint8_t)s_end_reason); s_leave_repeat--; }
        tx_pump(now);
        if (s_req_netboot) {
            InterlockedExchange(&s_req_netboot, 0);
            if (s_is_host && s_state == NPL_CONNECTED && !s_netboot.token && s_room_players >= 3 && xp_count() < s_room_players - 2) {   /* rollback.251 */
                set_event("Wait for every player to ready up.");
            } else if (s_is_host && s_state == NPL_CONNECTED && !s_netboot.token &&
                       (!s_peer_ready_up || (s_room_players >= 3 && !s_xp[0].ready) || (s_room_players == 4 && !s_xp[1].ready))) {   /* rollback.244 */
                set_event("Wait for every player to ready up.");
            } else if (s_is_host && s_state == NPL_CONNECTED && !s_netboot.token) {
                LARGE_INTEGER q;
                QueryPerformanceCounter(&q);
                s_netboot.token = (uint32_t)q.QuadPart ^ ((uint32_t)rand() << 16) ^ now;
                if (!s_netboot.token) s_netboot.token = 1;
                /* rollback.190: the menus (lockstep) always on Auto; the
                 * Input delay setting is the fights' (rollback) */
                s_netboot.delay = (uint8_t)auto_delay();
                s_netboot.fight_delay = (uint8_t)(s_delay_auto ? 0xFF : s_delay_manual);   /* rollback.233: 0xFF = Auto (netboot's) */
                /* rollback.234: bits 1-3 the room's type + 1 (0: none, from
                 * an older recording), for the Press Start shortcut into
                 * the room's mode */
                s_netboot.coop = (uint8_t)((s_coop ? 1 : 0) | (((s_room_type + 1) & 7) << 1) |
                                           (s_room_players == 4 ? 0x10 : s_room_players == 3 ? 0x30 : 0));   /* rollback.236: bit 4 four players; rollback.334: and bit 5, three */
                {   /* rollback.401: bit 6, every player has the DOA2U costumes */
                    int all = my_d2() & s_peer_d2, i;
                    for (i = 0; i < 2; i++) if (s_xp[i].on) all &= s_xp[i].d2;
                    if (all & 1) s_netboot.coop |= 0x40;
                    if (all & 2) s_netboot.coop |= 0x80;   /* rollback.474: bit 7, every player has the 3++ costumes */
                    fprintf(stderr, "[NETPLAY] start: DOA2U costumes %s; DOA3++ costumes %s\n",
                            (all & 1) ? "on (every player has them)" : "off (not every player has them)",
                            (all & 2) ? "on (every player has them)" : "off (not every player has them)");
                }
                s_netboot_t0 = now ? now : 1;
                s_netboot_sent = 0;
                s_nb_acked = 0;   /* rollback.251 */
                set_event("Starting netplay...");
            }
        }
        if (s_netboot.token && s_is_host) {
            if (!s_netboot_sent || now - s_netboot_sent >= 100) {
                pk_netboot nb = s_netboot;
                int i;
                nb.slot = 1;
                send_peer(PK_NETBOOT, &nb, sizeof(nb));
                for (i = 0; i < 2; i++) if (s_xp[i].on) { nb.slot = (uint8_t)(2 + i); send_raw(&s_xp[i].a, PK_NETBOOT, &nb, sizeof nb); }   /* rollback.251 */
                s_netboot_sent = now ? now : 1;
            }
            if (now - s_netboot_t0 > 5000) {
                memset(&s_netboot, 0, sizeof(s_netboot));
                set_event("The other game did not answer the start. Try Start again.");
            }
        }
        break;
    default:
        break;
    }
}

/* ── provider: the session core's view of this module ─────────────── */

static int pv_barrier(int at_barrier, int tag)
{
    DWORD now = GetTickCount();
    int peer_ready;

    static DWORD s_ab_first, s_ab_last;   /* the barrier flickers while previews load */

    if (s_state != NPL_CONNECTED) return -1;
    if (at_barrier) {
        if (!s_ab_first) s_ab_first = now ? now : 1;
        s_ab_last = now ? now : 1;
        if (!s_ready_sent || now - s_ready_sent >= 100) {
            pk_ready r;
            r.tag = (uint8_t)tag;
            send_peer(PK_READY, &r, sizeof(r));
            s_ready_sent = now ? now : 1;
        }
    } else {
        /* only forget the waiting text once the screen has really been
         * left (no settled frame for 1.5 s), not on every preview load */
        if (s_ab_last && now - s_ab_last > 1500) {
            clear_persistent_banner();
            s_ab_first = s_ab_last = 0;
            s_need_leave = 0;
        }
        return 0;
    }
    if (s_need_leave) {
        /* after a desync both games are still on this screen: do not restart
         * a match every second, make the players back out first */
        set_banner("The match went out of sync. Both players: leave character select and come back to retry.", 0);
        return 0;
    }
    peer_ready = s_peer_ready_t && (now - s_peer_ready_t) < READY_FRESH_MS;
    if (!peer_ready && now - s_ab_first < 500) return 0;   /* settle before saying anything */
    if (peer_ready && s_peer_ready_tag != tag) {
        char t[160];
        _snprintf(t, sizeof(t) - 1, "The other player chose %s Battle - go back and pick the same mode.",
                  s_peer_ready_tag ? "Tag" : "Single");
        t[sizeof(t) - 1] = 0;
        set_banner(t, 0);
        return 0;
    }
    if (!peer_ready) {
        set_banner("Waiting for the other player to reach character select...", 0);
        return 0;
    }
    if (!s_gk_started) {
        set_banner("Waiting for the connection to settle...", 0);
        return 0;
    }
    if (s_is_host) {
        const uint8_t *blob;
        uint32_t len;
        uint8_t *msg;
        if (s_tx.active) return 0;            /* a previous start still in flight */
        if (!netplay_params_capture(&blob, &len, s_peer_layout, s_peer_laysel)) {
            set_event("Could not capture the match start data.");
            return 0;
        }
        s_delay_used = s_delay_auto ? auto_delay() : s_delay_manual;
        {
            LARGE_INTEGER q;
            QueryPerformanceCounter(&q);
            s_match_token = (uint32_t)q.QuadPart ^ ((uint32_t)rand() << 16) ^ now;
            if (!s_match_token) s_match_token = 1;
        }
        msg = (uint8_t *)malloc(len + 6);
        if (!msg) return 0;
        msg[0] = (uint8_t)tag;
        msg[1] = (uint8_t)s_delay_used;
        memcpy(msg + 2, &s_match_token, 4);
        memcpy(msg + 6, blob, len);
        if (!tx_begin(MSG_START, msg, len + 6)) {
            free(msg);
            set_event("The match start data is too large to send.");
            return 0;
        }
        free(msg);
    } else {
        if (!s_start_pending) {
            set_banner("Waiting for the host to start the match...", 0);
            return 0;
        }
        if (s_start_tag != tag) {
            send_leave(s_start_token, LEAVE_MISMATCH);
            start_reset();
            set_banner("The host started a different battle type - both pick the same one.", 6000);
            return 0;
        }
        if (!netplay_params_load(s_start_blob, s_start_len)) {
            send_leave(s_start_token, LEAVE_BADSTART);
            start_reset();
            set_event("The match start data from the host was invalid (different build?).");
            banner_for_event(6000);
            return 0;
        }
        s_delay_used = s_start_delay ? s_start_delay : 1;
        s_match_token = s_start_token;
        start_reset();
    }
    gekko_set_local_delay(s_gk, s_gk_local, (unsigned char)s_delay_used);
    s_state = NPL_INMATCH;
    s_match_serial++;
    s_match_tag = tag;
    s_match_frame = 0;
    s_frames_ahead = 0;
    s_peer_left = 0;
    s_end_reason = LEAVE_LEFT;
    s_desynced = 0;
    s_stalling = 0;
    s_peer_ready_t = 0;
    set_banner("", 0);
    set_event("%s Battle started online (input delay %d).", tag ? "Tag" : "Single", s_delay_used);
    return 1;
}

static int pv_exchange(const np_pad *local, np_pad out[2])
{
    DWORD t0 = GetTickCount(), last_present = t0;
    int got = 0;

    if (!s_gk || s_state != NPL_INMATCH) return 0;
    s_in_exchange = 1;
    s_save_checksum = s_save_len = NULL;
    s_save_state = NULL;
    s_save_frame = -2;
    gekko_add_local_input(s_gk, s_gk_local, (void *)local);
    for (;;) {
        int n, i;
        GekkoGameEvent **ev;
        DWORD now;

        poll_network();
        if (!s_gk || s_peer_left || s_state != NPL_INMATCH) break;
        ev = gekko_update_session(s_gk, &n);
        for (i = 0; i < n; i++) {
            GekkoGameEvent *e = ev[i];
            if (e->type == GekkoAdvanceEvent) {
                if (e->data.adv.input_len >= 2 * sizeof(np_pad)) {
                    memcpy(&out[0], e->data.adv.inputs, sizeof(np_pad));
                    memcpy(&out[1], e->data.adv.inputs + sizeof(np_pad), sizeof(np_pad));
                    got = 1;
                    s_save_frame = e->data.adv.frame;
                }
            } else if (e->type == GekkoSaveEvent) {
                if (got && e->data.save.frame == s_save_frame) {
                    s_save_checksum = e->data.save.checksum;
                    s_save_len = e->data.save.state_len;
                    s_save_state = e->data.save.state;
                } else {
                    *e->data.save.checksum = 0;
                    *e->data.save.state_len = 0;
                }
            } else if (e->type == GekkoLoadEvent) {
                /* lockstep never rolls back; a load means the library is
                 * not in the mode we configured */
                set_event("Internal error: the netcode asked for a rollback. The match was ended.");
                s_end_reason = LEAVE_CANCEL;
                s_peer_left = 1;
            }
        }
        if (!gk_session_events()) break;
        if (s_peer_left) break;
        if (got) {
            s_frames_ahead = gekko_frames_ahead(s_gk);
            s_stalling = 0;
            s_in_exchange = 0;
            return 1;
        }
        now = GetTickCount();
        if (now - t0 > (s_match_frame == 0 ? STALL_FIRST_MS : STALL_MS)) {
            drop_peer("The other player stopped responding. The match was ended.");
            break;
        }
        if (now - t0 > 1000) s_stalling = 1;
        if (now - last_present > 50) {
            d3d8_PresentHold();
            last_present = now;
        }
        doa3_pump_messages();
        Sleep(1);
    }
    s_stalling = 0;
    s_in_exchange = 0;
    return 0;
}

static void pv_digest(uint32_t frame, uint64_t digest)
{
    if (s_save_checksum && s_save_frame == (int)frame) {
        *s_save_checksum = (unsigned)(digest ^ (digest >> 32));
        *s_save_len = 8;
        memcpy(s_save_state, &digest, 8);
    }
    s_save_checksum = s_save_len = NULL;
    s_save_state = NULL;
    s_match_frame = frame + 1;
}

static void pv_end(void)
{
    if (s_state == NPL_INMATCH) {
        /* this side ended the match (left Versus, desync, cancel) */
        send_leave(s_match_token, (uint8_t)s_end_reason);
        s_leave_repeat = 3;
        s_state = NPL_CONNECTED;
        if (s_desynced || s_end_reason == LEAVE_DESYNC || s_peer_left)
            s_need_leave = 1;   /* both must leave character select before a new match */
        if (s_peer_left) {
            /* the other side ended it: its reason is already in s_event */
            char t[200];
            _snprintf(t, sizeof(t) - 1, "%s You are now playing separately. Leave Versus and start again.", s_event);
            t[sizeof(t) - 1] = 0;
            set_banner(t, 15000);
        } else if (s_end_reason == LEAVE_LEFT) {
            set_event("Match over. Still connected: play again from Versus.");
            set_banner("Match over. Still connected - both open Versus again for a rematch.", 6000);
        } else if (s_end_reason == LEAVE_DESYNC) {
            set_banner("The two games went out of sync; the match was ended on both sides. "
                       "Leave Versus and start again.", 15000);
        }
    }
    tx_reset();
    rx_reset();
    start_reset();
    s_save_checksum = s_save_len = NULL;
    s_save_state = NULL;
    s_match_frame = 0;
    s_stalling = 0;
    s_peer_ready_t = 0;
    s_peer_left = 0;
    if (s_state == NPL_CONNECTED && s_have_peer) {
        /* a fresh session (frame counter from 0) for the rematch */
        s_delay_used = s_delay_auto ? auto_delay() : s_delay_manual;
        gk_create();
    } else {
        netplay_set_provider(NULL);
    }
}

/* Screen transition inside the match (same lockstep frame on both sides):
 * the host sends its fight-state regions, the joiner waits for them and
 * applies them before the frame goes on. */
static int pv_transition(uint32_t index)
{
    DWORD t0 = GetTickCount(), last_present = t0;
    if (s_state != NPL_INMATCH) return 1;
    if (s_is_host) {
        const uint8_t *blob;
        uint32_t len;
        uint8_t *msg;
        /* a previous message still in flight (the start, or the last resync)
         * must finish first: the channel carries one at a time */
        while (s_tx.active) {
            poll_network();
            if (s_state != NPL_INMATCH || s_peer_left) return 0;
            if (GetTickCount() - t0 > 15000) { drop_peer("The other player stopped responding (resync)."); return 0; }
            doa3_pump_messages();
            Sleep(1);
        }
        if (!netplay_sync_capture(&blob, &len)) return 1;
        msg = (uint8_t *)malloc(len + 4);
        if (!msg) return 1;
        memcpy(msg, &index, 4);
        memcpy(msg + 4, blob, len);
        tx_begin(MSG_RESYNC, msg, len + 4);
        free(msg);
        return 1;
    }
    for (;;) {
        DWORD now;
        poll_network();
        if (s_state != NPL_INMATCH || s_peer_left) return 0;
        if (s_resync_pending && s_resync_index == index) {
            int ok = netplay_sync_apply(s_resync_blob, s_resync_len);
            s_resync_pending = 0;
            if (!ok) set_event("Transition resync %u had the wrong size (different build?).", index);
            return 1;
        }
        if (s_resync_pending && s_resync_index > index) return 1;   /* already past it */
        now = GetTickCount();
        if (now - t0 > 15000) { drop_peer("The other player stopped responding (resync)."); return 0; }
        if (now - t0 > 1000) s_stalling = 1;
        if (now - last_present > 50) { d3d8_PresentHold(); last_present = now; }
        doa3_pump_messages();
        Sleep(1);
    }
}

const np_provider k_provider = { pv_barrier, pv_exchange, pv_digest, pv_end, pv_transition };

/* ── per-frame poll and UI requests ────────────────────────────────── */

static int parse_code(const char *text)
{
    join_endpoint eps[JOIN_CODE_MAX_EP];
    uint32_t tok = 0;
    int n = join_code_parse_tok(text, s_port, eps, JOIN_CODE_MAX_EP, &tok);
    if (n <= 0) return 0;
    memcpy(s_cand, eps, sizeof(eps));
    s_ncand = n;
    if (s_state != NPL_HOSTING) s_join_token = tok;   /* rollback.220 */
    return n;
}

void netplay_poll(void)
{
    if (s_in_exchange) return;

    {   /* 2.0.1.36: offline with Notifications on, the lobby says when someone
         * makes a public room, so its socket opens without the Online screen
         * (tried again each 30 s while the server is unset or the port busy) */
        extern int netboot_active(void);
        extern int netboot_is_replay_viewer(void);
        static DWORD s_notify_try;
        /* 2.0.1.43 (Matt): watching a saved replay counts as offline */
        int offline = s_state == NPL_OFFLINE && (!netboot_active() || netboot_is_replay_viewer());
        DWORD now = GetTickCount();
        if (s_notify && offline && s_sock == INVALID_SOCKET && !s_req_lobby &&
            (!s_notify_try || now - s_notify_try >= 30000)) {
            s_notify_try = now;
            InterlockedExchange(&s_req_lobby, 1);
        }
        lobby_set_notify(s_notify && offline);
    }
    if (s_req_lobby) {   /* rollback.220: the lobby needs the socket, also offline */
        InterlockedExchange(&s_req_lobby, 0);
        if (s_wsa && s_sock == INVALID_SOCKET && s_state == NPL_OFFLINE && lobby_server()[0] && sock_open(s_port, 0))
            stun_start();   /* rollback.222: the socket's STUN state (stun_pump runs on any open socket) */
    }

    if (s_req_host) {
        unsigned short port = s_req_port ? s_req_port : s_port;
        InterlockedExchange(&s_req_host, 0);
        if (s_state != NPL_OFFLINE) go_offline();
        if (!s_wsa) { set_event("Networking is not available: Winsock failed to start."); }
        else if ((s_sock == INVALID_SOCKET || s_bound_port != port) && !sock_open(port, 0)) {
            set_event("Could not open a UDP socket.");
        } else {
            s_is_host = 1;
            s_port = port;
            s_state = NPL_HOSTING;
            s_host_t0 = GetTickCount();
            s_ncand = 0;
            s_punching = 0;
            s_sess_token = new_token();   /* rollback.220: a new code each time */
            s_nkick = 0;                  /* rollback.333: a new room: nobody removed yet */
            stun_start();
            upnp_map_async(s_bound_port);       /* a bonus when the router offers it; silent otherwise */
            lobby_host(1, 0, s_host_priv ? (s_replay_priv ? 1 : 3) : 0, s_host_pin, s_sess_token);   /* rollback.244: bit 1 watching open */
            set_event("Hosting on UDP port %u.", (unsigned)s_bound_port);
            set_banner("", 0);
        }
    }
    if (s_req_code) {
        char text[128];
        InterlockedExchange(&s_req_code, 0);
        strncpy(text, s_req_code_text, sizeof(text) - 1);
        text[sizeof(text) - 1] = 0;
        if (!s_wsa) {
            set_event("Networking is not available: Winsock failed to start.");
        } else if (s_state == NPL_HOSTING) {
            set_event("You are hosting. Click Disconnect first to join someone else.");
        } else if (s_state == NPL_OFFLINE || s_state == NPL_CONNECTING) {
            if (s_state != NPL_OFFLINE) go_offline();
            if (!parse_code(text)) {
                set_event("That is not a direct code.");
            } else if ((s_sock == INVALID_SOCKET || s_bound_port != s_port) && !sock_open(s_port, 0)) {
                set_event("Could not open a UDP socket.");
            } else {
                start_connecting("the host (a direct code)");   /* rollback.354: the code holds the address */
            }
        } else {
            set_event("Already connected. Disconnect first to connect to someone else.");
        }
    }
    poll_network();
    gk_lobby_update();
    {   /* 2.0.1.24: the hosted room's players in, the host too (the room
         * list's PLAYERS); lobby.c sends it when it changes */
        int in = 0, k;
        if (s_is_host && (s_state == NPL_HOSTING || s_state == NPL_CONNECTED)) {
            in = 1 + (s_have_peer ? 1 : 0);
            for (k = 0; k < 2; k++) in += s_xp[k].on ? 1 : 0;
        }
        lobby_set_players_in(in);
    }
}

void netplay_host(unsigned short port)
{
    {   extern void netboot_set_session_version(int v); netboot_set_session_version(-1); }   /* rollback.445: our own room, our version */
    lobby_set_variant(-1);
    s_req_port = port;
    InterlockedExchange(&s_req_host, 1);
}

void netplay_use_code(const char *text)
{
    if (!text) return;
    strncpy(s_req_code_text, text, sizeof(s_req_code_text) - 1);
    s_req_code_text[sizeof(s_req_code_text) - 1] = 0;
    InterlockedExchange(&s_req_code, 1);
}

void netplay_start_netboot(void) { InterlockedExchange(&s_req_netboot, 1); }

/* rollback.220 */
void netplay_lobby_open(void) { InterlockedExchange(&s_req_lobby, 1); }
void netplay_set_host_privacy(int priv, int pin)
{
    s_host_priv = priv ? 1 : 0;
    s_host_pin = pin >= 0 && pin <= 9999 ? pin : 0;
}
int netplay_host_private(void) { return s_host_priv; }
/* rollback.465: Room options while the room is open: the lobby lists its new
 * privacy and PIN (the type and players go with netplay_set_room_kind) */
void netplay_host_update_lobby(void)
{
    if (s_is_host && (s_state == NPL_HOSTING || s_state == NPL_CONNECTED) && !s_netboot.token)
        lobby_host(1, 0, s_host_priv ? (s_replay_priv ? 1 : 3) : 0, s_host_pin, s_sess_token);
}
/* rollback.244 */
void netplay_set_replay_private(int on) { s_replay_priv = on ? 1 : 0; }
int  netplay_replay_private(void) { return s_replay_priv; }
void netplay_set_ready(int on) { s_my_ready = on ? 1 : 0; s_ping_sent = 0; }   /* sent at the next poll */
int  netplay_take_toast(char *buf, int cap, int *kind, uint32_t *key)
{
    int got = 0;
    if (!buf || cap <= 0) return 0;
    AcquireSRWLockExclusive(&s_tq_lock);
    if (s_tq_n > 0) {
        _snprintf(buf, (size_t)cap - 1, "%s", s_tq[0].text);
        buf[cap - 1] = 0;
        if (kind) *kind = s_tq[0].kind;
        if (key) *key = s_tq[0].key;
        memmove(s_tq, s_tq + 1, sizeof s_tq[0] * (size_t)(s_tq_n - 1));
        s_tq_n--;
        got = 1;
    }
    ReleaseSRWLockExclusive(&s_tq_lock);
    return got;
}
/* 2.0.1.36 (Matt): the Online screen's Notifications switch */
int  netplay_notifications(void) { return s_notify; }
void netplay_set_notifications(int on) { s_notify = on ? 1 : 0; }
/* rollback.226: the room's type (lobby.h's LOBBY_TYPE_*) and player count.
 * The co-op types and Sparring turn the Co-Op session on (the other player
 * takes the partner or the dummy), the VS ones off. Four players are listed
 * as such; netplay itself still plays two. */
void netplay_set_room_kind(int type, int players)
{
    s_room_type = type >= 0 && type < LOBBY_TYPES ? type : 0;
    s_room_players = players == 4 ? 4 : players == 3 ? 3 : 2;   /* rollback.334 */
    s_coop = s_room_type == LOBBY_TYPE_TIMEATTACK || s_room_type == LOBBY_TYPE_SURVIVAL || s_room_type == LOBBY_TYPE_SPARRING ||
             s_room_type == LOBBY_TYPE_FREEPLAY;   /* rollback.234 */
    lobby_set_room_kind(s_room_type, s_room_players);
}
int netplay_room_type(void) { return s_room_type; }
int netplay_room_players(void) { return s_room_players; }
int netplay_host_pin(void) { return s_host_pin; }

void netplay_kick(int slot) { if (slot >= 1 && slot <= 3) InterlockedExchange(&s_req_kick, slot); }   /* rollback.333 */
int  netplay_take_kicked(void) { return InterlockedExchange(&s_kicked_note, 0) != 0; }
int  netplay_take_files_refused(void) { return InterlockedExchange(&s_files_note, 0) != 0; }   /* 2.0.1.42 */
void netplay_disconnect(void)
{
    InterlockedExchange(&s_req_disconnect, 1);
}

int netplay_pacing_extra_us(void)
{
    return (s_state == NPL_INMATCH && s_gk && s_frames_ahead > 1.0f) ? 1000 : 0;
}

/* ── status for the Online tab ─────────────────────────────────────── */

/* rollback.108: the connection check on the Online screen. STUN from two
 * or more servers at different addresses: the same public port from each
 * means the router keeps one mapping for this socket (a "Their code" punch
 * can get through); a different port per server is a strict (symmetric)
 * NAT. Open: the public address is this PC's own, or UPnP opened the port.
 * Without a server of our own this cannot test how the router filters
 * packets, so "Moderate" covers the easy and the fussy routers both. */
static int cgnat_address(const char *ip)
{
    unsigned a = 0, b = 0;
    return ip && sscanf(ip, "%u.%u", &a, &b) == 2 && a == 100 && b >= 64 && b <= 127;   /* 100.64.0.0/10 */
}

static void nat_check(npl_status *out, DWORD now)
{
    upnp_result u;
    char port_text[96] = "";
    int i, n = 0, same = 1, first = -1, own = 0;
    struct sockaddr_in srv[4];
    if (s_sock == INVALID_SOCKET || !s_stun_cs_init) return;
    upnp_get(&u);
    EnterCriticalSection(&s_stun_cs);
    memcpy(srv, s_stun_srv, sizeof srv);
    for (i = 0; i < s_stun_nsrv && i < 4; i++) {
        int j, dup = 0;
        if (!s_nat_got[i]) continue;
        for (j = 0; j < i; j++) if (s_nat_got[j] && srv[j].sin_addr.s_addr == srv[i].sin_addr.s_addr) dup = 1;
        if (dup) continue;
        if (first < 0) first = i;
        else if (s_nat_port[i] != s_nat_port[first] || memcmp(s_nat_ip[i], s_nat_ip[first], 4) != 0) same = 0;
        n++;
    }
    LeaveCriticalSection(&s_stun_cs);
    char pub[32] = "";
    int upnp_elsewhere = 0;
    if (first >= 0) {
        _snprintf(pub, sizeof pub - 1, "%u.%u.%u.%u", s_nat_ip[first][0], s_nat_ip[first][1], s_nat_ip[first][2], s_nat_ip[first][3]);
        pub[sizeof pub - 1] = 0;
        own = u.lan_ip[0] && strcmp(pub, u.lan_ip) == 0;
        /* rollback.109: the router UPnP opened is not the one the internet
         * sees (a VPN, or a second router in front) */
        upnp_elsewhere = u.state == UPNP_OK && u.external_ip[0] && strcmp(pub, u.external_ip) != 0;
    }
    if (u.state == UPNP_OK) _snprintf(port_text, sizeof port_text - 1, " Port %u: opened by UPnP.", (unsigned)s_bound_port);
    else if (u.state == UPNP_FAILED) _snprintf(port_text, sizeof port_text - 1, " Port %u: the router did not open it (UPnP off or not offered).", (unsigned)s_bound_port);
    else if (u.state == UPNP_WORKING) _snprintf(port_text, sizeof port_text - 1, " Port %u: asking the router...", (unsigned)s_bound_port);
    port_text[sizeof port_text - 1] = 0;
    if (!n) {
        out->nat = 0;
        _snprintf(out->nat_line, sizeof out->nat_line - 1, "%s%s",
                  now - s_stun_t0 < STUN_GIVEUP_MS ? "NAT: checking..." : "NAT: unknown (no STUN server answered).", port_text);
    } else if (upnp_elsewhere && cgnat_address(u.external_ip)) {
        /* rollback.111: the router's own outside address is in the ISP's
         * shared range: carrier-grade NAT (Gultigargar) */
        out->nat = 3;
        _snprintf(out->nat_line, sizeof out->nat_line - 1,
                  "NAT: Carrier-grade (CGNAT): your provider shares one public address.");
        strcpy(out->nat_tip, "Other players cannot reach you while you host: let them host, or ask your provider for a public IP address.");
    } else if (upnp_elsewhere) {
        out->nat = 3;
        _snprintf(out->nat_line, sizeof out->nat_line - 1,
                  "NAT: the router opened port %u, but the internet sees you at another address.",
                  (unsigned)s_bound_port);
        strcpy(out->nat_tip, "A VPN or a second router is in the way: turn the VPN off (or forward the port on the outer router), "
                             "or let the other player host.");
    } else if (own || u.state == UPNP_OK) {
        out->nat = 1;
        _snprintf(out->nat_line, sizeof out->nat_line - 1, "NAT: Open.%s", port_text);
        strcpy(out->nat_tip, "If the other player still cannot reach you, allow the application through Windows Firewall "
                             "(Private and Public networks): the router port alone is not enough.");
    } else if (n == 1) {
        out->nat = 0;
        _snprintf(out->nat_line, sizeof out->nat_line - 1, "NAT: Moderate or Strict (one STUN server answered so far).%s", port_text);
    } else if (same) {
        out->nat = 2;
        _snprintf(out->nat_line, sizeof out->nat_line - 1, "NAT: Moderate.%s", port_text);
        strcpy(out->nat_tip, "If the other player cannot reach you, have them copy their code to you and choose \"Their code\", or forward the UDP port on your router.");
    } else {
        out->nat = 3;
        _snprintf(out->nat_line, sizeof out->nat_line - 1, "NAT: Strict (a new public port for every address).%s", port_text);
        strcpy(out->nat_tip, "Forward the UDP port on your router to this PC, or let a player with an open NAT host.");
    }
    out->nat_line[sizeof out->nat_line - 1] = 0;
}

void netplay_get(npl_status *out)
{
    DWORD now = GetTickCount();
    join_endpoint eps[JOIN_CODE_MAX_EP];
    int neps;
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->state = s_state;
    out->is_host = s_is_host;
    out->port = s_state == NPL_OFFLINE ? s_port : s_bound_port;
    strncpy(out->event, s_event, sizeof(out->event) - 1);
    strncpy(out->peer, peer_label(), sizeof(out->peer) - 1);   /* rollback.258: a name, never the address */
    neps = my_endpoints(eps);
    if (neps) {
        join_code_make_tok(eps, neps, s_is_host ? s_sess_token : 0, out->my_code);   /* rollback.220 */
        if (s_stun_valid)
            out->my_code_note[0] = 0;
        else if (now - s_stun_t0 < STUN_GIVEUP_MS)
            out->my_code_note[0] = 0;
        else
            strcpy(out->my_code_note, "Local network only");
    }
    out->delay_auto = s_delay_auto;
    out->delay = (s_state == NPL_INMATCH) ? s_delay_used
               : (s_delay_auto ? auto_delay() : s_delay_manual);
    out->ping_ms = s_rtt_avg;
    if (s_state == NPL_INMATCH && s_gk && s_gk_remote >= 0) {
        GekkoNetworkStats st;
        memset(&st, 0, sizeof(st));
        gekko_network_stats(s_gk, s_gk_remote, &st);
        if (st.avg_ping > 0) out->ping_ms = st.avg_ping;
    }
    {   /* rollback.251: the room's players (1 the host), joined and ready */
        int k;
        out->players = s_is_host ? s_room_players : (s_roster_got ? s_roster.players : 2);
        out->room_type = s_is_host ? s_room_type : (s_roster_got && s_roster.type < LOBBY_TYPES ? s_roster.type : -1);   /* rollback.465 */
        memset(out->pname, 0, sizeof out->pname); memset(out->pready, 0, sizeof out->pready); memset(out->pin, 0, sizeof out->pin);
        memset(out->pd2, 0, sizeof out->pd2);
        for (k = 0; k < 4; k++) { out->plink[k] = -1; out->pping[k] = -1.0f; }   /* rollback.466 */
        if (s_is_host) {
            out->plink[0] = my_link();
            if (s_have_peer) { out->plink[1] = s_peer_link; out->pping[1] = out->ping_ms; }
            for (k = 0; k < 2; k++) if (s_xp[k].on) { out->plink[2 + k] = s_xp[k].link; out->pping[2 + k] = s_xp[k].rtt_n ? s_xp[k].rtt : -1.0f; }
            _snprintf(out->pname[0], sizeof out->pname[0] - 1, "%s", lobby_name()); out->pin[0] = out->pready[0] = 1;
            out->pd2[0] = my_d2() & 1; out->ppp[0] = (my_d2() & 2) != 0;
            if (s_have_peer) { _snprintf(out->pname[1], sizeof out->pname[1] - 1, "%s", s_peer_name); out->pin[1] = 1; out->pready[1] = s_peer_ready_up; out->pd2[1] = s_peer_d2 & 1; out->ppp[1] = (s_peer_d2 & 2) != 0; }
            for (k = 0; k < 2; k++) if (s_xp[k].on) {
                _snprintf(out->pname[2 + k], sizeof out->pname[2 + k] - 1, "%s", s_xp[k].name); out->pin[2 + k] = 1; out->pready[2 + k] = s_xp[k].ready; out->pd2[2 + k] = s_xp[k].d2 & 1; out->ppp[2 + k] = (s_xp[k].d2 & 2) != 0; }
        } else if (s_roster_got) {
            for (k = 0; k < 4; k++) out->plink[k] = s_roster.link[k] <= 2 && s_roster.name[k][0] ? s_roster.link[k] : -1;   /* rollback.466 */
            out->pping[0] = out->ping_ms;   /* the host's, from this game */
            for (k = 0; k < 4; k++) {
                _snprintf(out->pname[k], sizeof out->pname[k] - 1, "%s", s_roster.name[k]);
                out->pin[k] = s_roster.name[k][0] != 0; out->pready[k] = s_roster.ready[k]; out->pd2[k] = (s_roster.d2[k] & 1) != 0; out->ppp[k] = (s_roster.d2[k] & 2) != 0;
            }
        } else {   /* rollback.401: a two-player room's joiner: the host (from its PK_PEER) and this game */
            out->pd2[0] = s_peer_d2 & 1; out->pd2[1] = my_d2() & 1;
            out->ppp[0] = (s_peer_d2 & 2) != 0; out->ppp[1] = (my_d2() & 2) != 0;   /* rollback.480 */
            out->plink[0] = s_peer_link; out->plink[1] = my_link(); out->pping[0] = out->ping_ms;   /* rollback.466 */
        }
        {   /* rollback.401: the session uses the DOA2U costumes when every player has them */
            int np = out->players >= 3 && out->players <= 4 ? out->players : 2, all = 1;
            for (k = 0; k < np; k++) if (!out->pd2[k]) all = 0;
            out->d2_all = all;
            for (all = 1, k = 0; k < np; k++) if (!out->ppp[k]) all = 0;   /* rollback.480 */
            out->ppp_all = all;
        }
        out->all_ready = s_have_peer && s_peer_ready_up &&
                         (out->players < 3 || (s_xp[0].on && s_xp[0].ready)) &&
                         (out->players != 4 || (s_xp[1].on && s_xp[1].ready));   /* rollback.334: three */
    }
    out->my_ready = s_my_ready;   /* rollback.244 */
    out->peer_ready = s_peer_ready_up;
    out->peer_info = s_peer_info;
    strncpy(out->peer_name, s_peer_name, sizeof(out->peer_name) - 1);
    out->match_tag = s_match_tag;
    out->match_frame = s_match_frame;
    out->frames_ahead = s_frames_ahead;
    out->stalling = s_stalling;
    out->desynced = s_desynced;
    nat_check(out, now);
    switch (s_state) {
    case NPL_OFFLINE:
        strcpy(out->status, "Offline");
        out->hint[0] = 0;
        break;
    case NPL_HOSTING:
        _snprintf(out->status, sizeof(out->status) - 1, "Hosting - waiting for the other player to join");
        break;
    case NPL_CONNECTING:
        _snprintf(out->status, sizeof(out->status) - 1, "Connecting to the host...");
        break;
    case NPL_CONNECTED:
        _snprintf(out->status, sizeof(out->status) - 1,
                  "Connected to %s (ping %.0f ms, input delay %d)", peer_label(), out->ping_ms, out->delay);
        /* what used to flash over the game (waiting / mismatch) is read here */
        if (s_banner[0] && !s_banner_until) strncpy(out->hint, s_banner, sizeof(out->hint) - 1);
        else out->hint[0] = 0;
        break;
    case NPL_INMATCH:
        _snprintf(out->status, sizeof(out->status) - 1,
                  "In match: %s Battle, input delay %d, ping %.0f ms%s",
                  s_match_tag ? "Tag" : "Single", s_delay_used, out->ping_ms,
                  s_stalling ? " - waiting for the other side" : "");
        break;
    }
    out->status[sizeof(out->status) - 1] = 0;
}

int netplay_banner(char *buf, int cap)
{
    /* Text over the game, shown for at least MIN_SHOW_MS so it can be read:
     * a message is never replaced or removed before that, and the stall
     * line only appears once a stall has lasted a second. */
    #define MIN_SHOW_MS 5000
    static char s_shown[160];
    static DWORD s_shown_since;
    DWORD now = GetTickCount();
    const char *want = NULL;
    if (!buf || cap < 2) return 0;
    buf[0] = 0;
    {   extern int netboot_banner(char *buf, int cap);
        if (netboot_banner(buf, cap)) return 1; }   /* rollback.89: netplay from boot */
    if (s_stalling && s_state == NPL_INMATCH) want = "Waiting for the other player...";
    else if (s_banner[0] && (!s_banner_until || tick_diff(s_banner_until, now) > 0)) want = s_banner;
    if (s_shown[0] && now - s_shown_since < MIN_SHOW_MS) {
        want = s_shown;                       /* hold the current one */
    } else if (want && strcmp(want, s_shown) != 0) {
        strncpy(s_shown, want, sizeof(s_shown) - 1);
        s_shown[sizeof(s_shown) - 1] = 0;
        s_shown_since = now;
    } else if (!want) {
        s_shown[0] = 0;
        if (s_banner_until && s_banner[0] && tick_diff(s_banner_until, now) <= 0) s_banner[0] = 0;
        return 0;
    }
    _snprintf(buf, cap - 1, "%s", want);
    buf[cap - 1] = 0;
    return 1;
}

/* 2.0.1.42 (Matt): the banners show as notices at the bottom center (was a
 * box at the top); their color by what they say: errors (out of sync, a
 * lost connection, a room or session that cannot go on), warnings (waiting,
 * a player left, a match or replay over), the rest information. One table
 * here for the texts of netplay.c and netboot.c both. */
static int banner_severity(const char *t)
{
    static const char *const err[] = {
        "The match went out of sync", "The two games went out of sync", "Netplay could not correct",
        "Lost the connection", "The connection to the host ended", "The room has closed",
        "This session requires", "The match was played on a different", "The session already has",
        "The host is running a different", "The game files", "The given code", "The match start data",
        "The other player's game reported a desync", "The other player could not use",
        "The other player stopped responding", "Connection lost", "Connection to the other player lost",
        "The other player's connection timed out", "Different application version", "Could not reach",
        "The host refused", NULL };
    static const char *const warn[] = {
        "Waiting", "Match over", "The host started a different battle type", "The other player chose",
        "The other player left", "The other player ended", "The other player disconnected",
        "The session has ended", "The replay has ended", "Player ", NULL };
    int i;
    if (!t) return NPL_SEV_INFO;
    if (strstr(t, "out of sync") || strstr(t, "playing separately")) return NPL_SEV_ERROR;
    for (i = 0; err[i]; i++) if (!strncmp(t, err[i], strlen(err[i]))) return NPL_SEV_ERROR;
    for (i = 0; warn[i]; i++) if (!strncmp(t, warn[i], strlen(warn[i]))) return NPL_SEV_WARNING;
    return NPL_SEV_INFO;
}
int netplay_banner_ex(char *buf, int cap, int *sev)
{
    int on = netplay_banner(buf, cap);
    if (sev) *sev = on ? banner_severity(buf) : NPL_SEV_INFO;
    return on;
}

/* ── settings ──────────────────────────────────────────────────────── */

static const char *ini_path(void)
{
    static char path[MAX_PATH];
    if (path[0]) return path;
    doa3_exe_file_ansi("doa3_settings.ini", path, sizeof path);   /* 1.0.2: non-ANSI folders */
    return path;
}

unsigned short netplay_port(void) { return s_port; }
void netplay_set_port(unsigned short port) { if (port) s_port = port; }
int  netplay_delay_auto(void) { return s_delay_auto; }
int  netplay_delay_manual(void) { return s_delay_manual; }
void netplay_set_delay(int automatic, int manual)
{
    s_delay_auto = automatic ? 1 : 0;
    if (manual < 0) manual = 0;   /* rollback.168: 0 frames allowed */
    if (manual > 8) manual = 8;
    s_delay_manual = manual;
}
const char *netplay_last_join(void) { return s_last_join; }
int  netplay_diag(void) { return s_diag; }
int  netplay_coop(void) { return s_coop; }
void netplay_set_coop(int on) { s_coop = on ? 1 : 0; }
void netplay_set_diag(int on) { s_diag = on ? 1 : 0; }

int netplay_settings_load(void)
{
    const char *p = ini_path();
    int port = (int)GetPrivateProfileIntA("Online", "Port", DEFAULT_PORT, p);
    int da = (int)GetPrivateProfileIntA("Online", "DelayAuto", 1, p);
    int d = (int)GetPrivateProfileIntA("Online", "Delay", 3, p);
    GetPrivateProfileStringA("Online", "LastJoin", "", s_last_join, sizeof(s_last_join), p);
    s_diag = GetPrivateProfileIntA("Online", "DiagLogs", 0, p) ? 1 : 0;
    s_coop = GetPrivateProfileIntA("Online", "CoOp", 0, p) ? 1 : 0;
    s_replay_priv = GetPrivateProfileIntA("Online", "PrivateReplay", 1, p) ? 1 : 0;   /* rollback.244 */
    s_notify = GetPrivateProfileIntA("Online", "Notifications", 1, p) ? 1 : 0;   /* 2.0.1.36 */
    s_port = (port > 0 && port < 65536) ? (unsigned short)port : DEFAULT_PORT;
    netplay_set_delay(da, d);
    return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES;
}

int netplay_settings_save(void)
{
    const char *p = ini_path();
    char v[16];
    int ok;
    sprintf(v, "%u", (unsigned)s_port);
    ok = WritePrivateProfileStringA("Online", "Port", v, p);
    ok = WritePrivateProfileStringA("Online", "DelayAuto", s_delay_auto ? "1" : "0", p) && ok;
    sprintf(v, "%d", s_delay_manual);
    ok = WritePrivateProfileStringA("Online", "Delay", v, p) && ok;
    ok = WritePrivateProfileStringA("Online", "LastJoin", s_last_join, p) && ok;
    ok = WritePrivateProfileStringA("Online", "DiagLogs", s_diag ? "1" : "0", p) && ok;
    ok = WritePrivateProfileStringA("Online", "CoOp", s_coop ? "1" : "0", p) && ok;
    ok = WritePrivateProfileStringA("Online", "PrivateReplay", s_replay_priv ? "1" : "0", p) && ok;   /* rollback.244 */
    ok = WritePrivateProfileStringA("Online", "Notifications", s_notify ? "1" : "0", p) && ok;   /* 2.0.1.36 */
    return ok;
}

/* ── lifetime ──────────────────────────────────────────────────────── */

void netplay_init(void)
{
    WSADATA wd;
    s_wsa = WSAStartup(MAKEWORD(2, 2), &wd) == 0;
    netplay_settings_load();
    lobby_init();   /* rollback.220 */
}

void netplay_shutdown(void)
{
    static int done;
    if (done) return;
    done = 1;
    { extern void netboot_shutdown(void); netboot_shutdown(); }   /* rollback.200 */
    if (s_have_peer) { send_peer(PK_BYE, NULL, 0); send_peer(PK_BYE, NULL, 0); }
    s_have_peer = 0;
    gk_destroy();
    sock_close();
    upnp_shutdown();
    s_state = NPL_OFFLINE;
    if (s_wsa) WSACleanup();
}
