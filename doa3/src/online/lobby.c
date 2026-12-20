/* lobby.c - see lobby.h. Network data is untrusted: every length is
 * checked, names are cleaned, and only packets from the server count. */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include "lobby.h"

#define LB_MAGIC    0x424C3344u   /* "D3LB" */
#define LB_PROTO    3   /* rollback.221: the relay */
#define LB_PORT     3030
#define LB_HELLO_MS 5000
#define LB_RETRY_MS 1000
#define LB_DEAD_MS  15000
#define LB_NAME     24

enum { T_HELLO = 1, T_LIST, T_HOST, T_UNHOST, T_CONNECT, T_BYE = 7, T_RHEAD, T_UPLOAD, T_RGET, T_KICK,   /* rollback.333: KICK */
       T_WELCOME = 101, T_LISTR, T_HOSTED, T_INTRO = 105, T_ERROR, T_NOTICE, T_UPACK, T_RDATA, T_RELAY, T_RHEADR,
       T_ROOMNEW };   /* 2.0.1.36: 112, server 6 */
#define LB_PAIR      36
#define LB_RELAY_PER 32

extern uint32_t netplay_build_stamp(void);
extern uint32_t netboot_player_key(void);
extern const char *doa3_settings_ini_path(void);

#ifndef DOA3_LOBBY_SERVER
#define DOA3_LOBBY_SERVER ""   /* CMake: -DDOA3_LOBBY_SERVER from the environment at configure */
#endif

static CRITICAL_SECTION s_cs;
static int      s_cs_init;
static char     s_server[128];
static char     s_name[LOBBY_NAME_MAX + 1];
static SOCKET   s_sock = INVALID_SOCKET;
static uint16_t s_lan_port;
static uint8_t  s_lan_ip[4];
static struct sockaddr_in s_srv;
static volatile LONG s_srv_ok;           /* resolved */
static volatile LONG s_resolving;
static DWORD    s_resolve_t;
static DWORD    s_hello_t, s_rx_t, s_host_t, s_list_t;
static uint16_t s_seq;
static int      s_games, s_hosting_n;
/* hosting */
static int      s_want_host, s_h_state, s_h_specs, s_h_priv, s_h_pin;
static int      s_h_type, s_h_four;      /* rollback.226 */
static int      s_h_in;                  /* 2.0.1.24: players in the room, the host too (0: not said) */
static int      s_srv_ver;               /* 2.0.1.24: the server's version (WELCOME); 5 lists the players in */
static int      s_h_d2;                  /* rollback.402 */
/* 2.0.1.36: new public rooms (server 6): asked for in HELLO while s_notify;
 * this game's own next room is announced when s_h_announce (Create room) */
static int      s_notify;
static int      s_h_announce;
#define LB_ROOMNEW_Q 4
static lobby_room_new s_rn[LB_ROOMNEW_Q];
static int      s_rn_n;
/* rollback.234: renamed (VS / CO-OP first), FREE PLAY added */
const char *const lobby_type_names[LOBBY_TYPES] = { "VS Singles", "VS Tag", "CO-OP Time Attack", "CO-OP Survival", "Sparring", "FREE PLAY" };
/* rollback.432/433 (Matt): 3.1 is the JAPAN disc, 3.2 the PAL disc, 3++ the mod */
const char *const lobby_variant_tags[LOBBY_VARIANTS] = { "JPN", "EUR", "3++" };   /* rollback.445: EUR, as the disc check names it */
const char *const lobby_variant_needs[LOBBY_VARIANTS] = {
    "This room requires the DEAD OR ALIVE 3 (JAPAN) region disc to be installed.",
    "This room requires the DEAD OR ALIVE 3 (EUROPE) region disc to be installed.",
    "This room requires the DEAD OR ALIVE 3++ mod to be installed." };   /* rollback.446: the title in capitals (Matt) */
static uint32_t s_h_token;
static int      s_host_on;
static char     s_code[LOBBY_CODE_LEN + 1];
static int      s_wrong_pins;
/* list */
static lobby_entry s_list[LOBBY_LIST_MAX];
static int      s_list_n, s_list_pages;
static lobby_entry s_list_new[LOBBY_LIST_MAX];
static int      s_list_new_n;
/* intro / message */
static lobby_intro s_intro;
static int      s_intro_ready;
static char     s_msg[160];
static DWORD    s_msg_t;
static int      s_err;                   /* rollback.224: the last refusal's code, until taken */
static int      s_said_online;           /* rollback.225: the log says once when the lobby answers, or does not */
static DWORD    s_attach_t;
/* the last connect, to ask for a PIN and try again */
static uint32_t s_c_session;
static char     s_c_code[LOBBY_CODE_LEN + 1];
static int      s_c_mode, s_pin_needed;
/* rollback.221: the relay. Host: what the server stored, and the upload.
 * Spectator: the relay it watches, and where its data goes. */
static uint8_t  s_up_head[128];   /* rollback.251: was 64 (a four-player session's is 70) */
static int      s_up_head_len, s_up_head_ok;
static uint32_t s_up_acked, s_up_sent;
static DWORD    s_up_t, s_up_head_t, s_up_progress_t;
static int      s_up_ended_acked;
static uint32_t s_watch_id;
static lobby_relay_head_fn s_on_head;
static lobby_relay_data_fn s_on_data;
static int      s_relay_ready;
static uint32_t s_relay_id, s_relay_total;

static void lock(void)   { if (!s_cs_init) { InitializeCriticalSection(&s_cs); s_cs_init = 1; } EnterCriticalSection(&s_cs); }
static void unlock(void) { LeaveCriticalSection(&s_cs); }

static void set_msg(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(s_msg, sizeof s_msg - 1, fmt, ap);
    va_end(ap);
    s_msg[sizeof s_msg - 1] = 0;
    s_msg_t = GetTickCount();
    fprintf(stderr, "[LOBBY] %s\n", s_msg);
    fflush(stderr);
}

static void clean_name(const char *in, char *out)
{
    int n = 0;
    for (; in && *in && n < LOBBY_NAME_LEN; in++)   /* rollback.442/444: 12 (a longer saved name is cut) */
        if (*in >= 0x20 && *in <= 0x7E) out[n++] = *in;
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    {   int lead = 0;
        while (out[lead] == ' ') lead++;
        if (lead) memmove(out, out + lead, (size_t)(n - lead + 1)); }
}

void lobby_init(void)
{
    char buf[128];
    lock();
    GetPrivateProfileStringA("Online", "Server", DOA3_LOBBY_SERVER, buf, sizeof buf, doa3_settings_ini_path());
    {   /* rollback.254: a blank Server= (an older build wrote one) is the default too */
        const char *q = buf;
        while (*q == ' ' || *q == '\t') q++;
        if (!*q) _snprintf(buf, sizeof buf - 1, "%s", DOA3_LOBBY_SERVER);
        buf[sizeof buf - 1] = 0;
    }
    strncpy(s_server, buf, sizeof s_server - 1);
    GetPrivateProfileStringA("Online", "Name", "", buf, sizeof buf, doa3_settings_ini_path());
    clean_name(buf, s_name);
    unlock();
}
const char *lobby_server(void) { return s_server; }
void lobby_set_server(const char *text)
{
    lock();
    strncpy(s_server, text ? text : "", sizeof s_server - 1);
    s_server[sizeof s_server - 1] = 0;
    InterlockedExchange(&s_srv_ok, 0);
    s_resolve_t = 0;
    unlock();
    WritePrivateProfileStringA("Online", "Server", s_server, doa3_settings_ini_path());
}
const char *lobby_name(void) { return s_name; }
void lobby_set_name(const char *name)
{
    lock();
    clean_name(name, s_name);
    s_hello_t = 0;   /* tell the server soon */
    unlock();
    WritePrivateProfileStringA("Online", "Name", s_name, doa3_settings_ini_path());
}

/* the server's address, looked up off the game thread */
static DWORD WINAPI resolve_thread(LPVOID arg)
{
    char host[128], *colon;
    unsigned port = LB_PORT;
    struct addrinfo hints, *res = NULL;
    (void)arg;
    lock();
    strncpy(host, s_server, sizeof host - 1);
    host[sizeof host - 1] = 0;
    unlock();
    colon = strrchr(host, ':');
    if (colon) { port = (unsigned)atoi(colon + 1); *colon = 0; if (!port || port > 65535) port = LB_PORT; }
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (host[0] && getaddrinfo(host, NULL, &hints, &res) == 0 && res) {
        struct sockaddr_in a;
        memcpy(&a, res->ai_addr, sizeof a);
        a.sin_port = htons((u_short)port);
        lock();
        s_srv = a;
        unlock();
        InterlockedExchange(&s_srv_ok, 1);
        freeaddrinfo(res);
    }
    InterlockedExchange(&s_resolving, 0);
    return 0;
}

static void send_lb(uint8_t type, const void *body, int len)
{
    /* rollback.256: room for a full relay upload (7 + 32 pairs). It was 256
     * bytes, and anything longer was dropped without a word: an upload of
     * more than 6 pairs never left. Until rollback.255 each frame's pair went
     * on its own and fit (only catching up was lost); rollback.255 batched
     * them, so after the first 5 pairs the relay got nothing (Puppy watching
     * Matt's session: 5 inputs there, then waiting forever). */
    uint8_t buf[8 + 7 + LB_RELAY_PER * LB_PAIR];
    static int s_said_big;
    if (s_sock == INVALID_SOCKET || !s_srv_ok || len < 0) return;
    if (len + 8 > (int)sizeof buf) {
        if (!s_said_big) { s_said_big = 1; fprintf(stderr, "[LOBBY] a packet of %d bytes (type %u) is too long to send\n", len + 8, (unsigned)type); fflush(stderr); }
        return;
    }
    {   uint32_t m = LB_MAGIC; memcpy(buf, &m, 4); }
    buf[4] = type; buf[5] = LB_PROTO;
    s_seq++;
    memcpy(buf + 6, &s_seq, 2);
    if (len) memcpy(buf + 8, body, (size_t)len);
    sendto(s_sock, (const char *)buf, len + 8, 0, (const struct sockaddr *)&s_srv, sizeof s_srv);
}

/* rollback.445: the variant HELLO announces: the running one, or the room's
 * for a join / watch that restarts as another version (lobby_set_variant) */
static int s_variant_as = -1;
static void send_hello(void)
{
    uint8_t b[4 + 4 + 1 + LB_NAME + 4 + 2 + 1];   /* rollback.432: + the variant */
    uint32_t build = netplay_build_stamp(), key = netboot_player_key();
    memset(b, 0, sizeof b);
    memcpy(b, &build, 4);
    memcpy(b + 4, &key, 4);
    strncpy((char *)b + 9, s_name, LB_NAME - 1);
    memcpy(b + 9 + LB_NAME, s_lan_ip, 4);
    memcpy(b + 9 + LB_NAME + 4, &s_lan_port, 2);
    b[9 + LB_NAME + 4 + 2] = (uint8_t)(s_variant_as >= 0 ? s_variant_as : LOBBY_VARIANT_THIS);
    b[8] = (uint8_t)(s_notify ? 1 : 0);   /* 2.0.1.36: flags bit 0, send me ROOMNEW */
    send_lb(T_HELLO, b, sizeof b);
}

static void send_host(void)
{
    uint8_t b[11];   /* 2.0.1.24: + the players in (a server before 5 reads the first 9); 2.0.1.36: + announce */
    uint16_t pin = (uint16_t)(s_h_priv ? s_h_pin : LOBBY_NO_PIN);
    b[0] = (uint8_t)s_h_state; b[1] = (uint8_t)s_h_specs;
    b[2] = (uint8_t)((s_h_priv ? 1 : 0) | ((s_h_type & 7) << 1) | (s_h_four ? 0x10 : 0) | (s_h_four == 3 ? 0x40 : 0) |   /* rollback.334: 3 players: bits 4 and 6 */
                     ((s_h_priv & 2) ? 0x20 : 0) |   /* rollback.244: bit 5 watching needs no PIN */
                     (s_h_d2 ? 0x80 : 0));   /* rollback.402: bit 7 the DOA2U costumes */
    memcpy(b + 3, &pin, 2);
    memcpy(b + 5, &s_h_token, 4);
    b[9] = (uint8_t)(s_h_in >= 0 && s_h_in <= 4 ? s_h_in : 0);
    b[10] = (uint8_t)(s_h_announce ? 1 : 0);
    send_lb(T_HOST, b, sizeof b);
}

void lobby_attach(SOCKET s, uint16_t lan_port, const char *lan_ip)
{
    lock();
    s_sock = s;
    s_lan_port = lan_port;
    memset(s_lan_ip, 0, 4);
    if (lan_ip && lan_ip[0]) {
        unsigned a, b, c, d;
        if (sscanf(lan_ip, "%u.%u.%u.%u", &a, &b, &c, &d) == 4 && a < 256 && b < 256 && c < 256 && d < 256) {
            s_lan_ip[0] = (uint8_t)a; s_lan_ip[1] = (uint8_t)b; s_lan_ip[2] = (uint8_t)c; s_lan_ip[3] = (uint8_t)d;
        }
    }
    s_hello_t = 0;
    s_rx_t = 0;
    s_host_on = 0;
    s_said_online = 0;
    s_attach_t = GetTickCount();
    unlock();
}

void lobby_detach(void) { lobby_detach_ex(1); }
/* bye = 0: the game restarts into netplay and registers again from the same
 * port, keeping its room (rollback.220) */
void lobby_detach_ex(int bye)
{
    lock();
    if (s_sock != INVALID_SOCKET && bye) { send_lb(T_BYE, NULL, 0); }
    s_sock = INVALID_SOCKET;
    s_rx_t = 0;
    s_host_on = 0;
    s_want_host = 0;
    s_code[0] = 0;
    unlock();
}

int lobby_attached(void) { return s_sock != INVALID_SOCKET; }

void lobby_pump(void)
{
    DWORD now = GetTickCount();
    if (s_sock == INVALID_SOCKET || !s_server[0]) return;
    if (!s_srv_ok) {
        if (!s_resolving && (!s_resolve_t || now - s_resolve_t > 10000)) {
            HANDLE h;
            s_resolve_t = now ? now : 1;
            InterlockedExchange(&s_resolving, 1);
            h = CreateThread(NULL, 0, resolve_thread, NULL, 0, NULL);
            if (h) CloseHandle(h); else InterlockedExchange(&s_resolving, 0);
        }
        return;
    }
    lock();
    {
        int online = s_rx_t && now - s_rx_t < LB_DEAD_MS;
        if (!s_hello_t || now - s_hello_t >= (online ? LB_HELLO_MS : LB_RETRY_MS)) {
            send_hello();
            if (s_want_host) send_host();
            s_hello_t = now ? now : 1;
        }
        if (!online) s_host_on = 0;
        if (!online && s_said_online != 2 && now - s_attach_t > 10000) {   /* rollback.225 */
            s_said_online = 2;
            fprintf(stderr, "[LOBBY] no answer yet from the lobby server (Server= under [Online]): is doa3_server running there, and UDP %u open?\n",
                    (unsigned)ntohs(s_srv.sin_port));   /* rollback.354: no addresses in the log */
            fflush(stderr);
        }
    }
    unlock();
}

static void clean_fixed(const uint8_t *b, char *out)
{
    char tmp[LB_NAME + 1];
    memcpy(tmp, b, LB_NAME);
    tmp[LB_NAME] = 0;
    clean_name(tmp, out);
}

int lobby_handle(const uint8_t *buf, int n, const struct sockaddr_in *from)
{
    uint32_t m;
    const uint8_t *b;
    int len;
    if (n < 8) return 0;
    memcpy(&m, buf, 4);
    if (m != LB_MAGIC) return 0;
    if (!s_srv_ok || from->sin_addr.s_addr != s_srv.sin_addr.s_addr || from->sin_port != s_srv.sin_port) return 1;
    if (buf[5] != LB_PROTO) {
        set_msg("The lobby server runs a different version: update the application.");
        return 1;
    }
    b = buf + 8; len = n - 8;
    lock();
    s_rx_t = GetTickCount();
    switch (buf[4]) {
    case T_WELCOME:
        if (len >= 16) {
            uint16_t g, h;
            memcpy(&g, b + 12, 2); memcpy(&h, b + 14, 2);
            s_games = g; s_hosting_n = h;
            s_srv_ver = b[6] | (b[7] << 8);
            if (s_said_online != 1) {   /* rollback.225 */
                fprintf(stderr, "[LOBBY] reached the lobby (server protocol %u): %u online, %u hosting\n",   /* rollback.354: not our address, nor the server's */
                        (unsigned)(b[6] | (b[7] << 8)), (unsigned)g, (unsigned)h);
                fflush(stderr);
                s_said_online = 1;
            }
        }
        break;
    case T_HOSTED:
        if (len >= 4 + LOBBY_CODE_LEN && s_want_host) {
            int i, ok = 1;
            char code[LOBBY_CODE_LEN + 1];
            for (i = 0; i < LOBBY_CODE_LEN; i++) {
                code[i] = (char)b[4 + i];
                if (!((code[i] >= '0' && code[i] <= '9') || (code[i] >= 'A' && code[i] <= 'Z'))) ok = 0;
            }
            code[LOBBY_CODE_LEN] = 0;
            if (ok) {
                if (strcmp(code, s_code) != 0) {
                    fprintf(stderr, "[LOBBY] hosting: room code %s\n", code);
                    fflush(stderr);
                }
                strcpy(s_code, code);
                s_host_on = 1;
                s_h_announce = 0;   /* 2.0.1.36: told once (the server announces the room's first HOST) */
            }
        }
        break;
    case T_LISTR:
        if (len >= 3) {
            int page = b[0], pages = b[1], cnt = b[2], i;
            /* rollback.432: a server 4 answers the long list (the variant after
             * the name); an older one the short form. 2.0.1.24: a server 5,
             * asked for long = 2, adds the players in after the variant */
            int E = 4 + 4 + 3 + LB_NAME;
            const int lng = cnt > 0 && (len - 3) / cnt >= E + 1;
            const int lng2 = cnt > 0 && (len - 3) / cnt >= E + 2;
            if (lng) E++;
            if (lng2) E++;
            if (len < 3 + cnt * E) break;
            if (page == 0) s_list_new_n = 0;
            for (i = 0; i < cnt && s_list_new_n < LOBBY_LIST_MAX; i++) {
                const uint8_t *e = b + 3 + i * E;
                lobby_entry *o = &s_list_new[s_list_new_n++];
                memcpy(&o->session, e, 4);
                memcpy(&o->key, e + 4, 4);
                o->state = e[8]; o->specs = e[9]; o->priv = (uint8_t)(e[10] & 1);
                o->watch_open = (uint8_t)((e[10] & 0x20) ? 1 : 0);   /* rollback.244 */
                o->d2 = (uint8_t)((e[10] & 0x80) ? 1 : 0);   /* rollback.402 */
                o->type = (uint8_t)((e[10] >> 1) & 7);
                if (o->type >= LOBBY_TYPES) o->type = 0;
                o->players = (e[10] & 0x10) ? ((e[10] & 0x40) ? 3 : 4) : 2;   /* rollback.334: 3 */
                clean_fixed(e + 11, o->name);
                /* rollback.443: an older server's short list gives no variant (was taken as this game's, so a
                 * JPN room showed 3++ to a 3++ game, Matt): unknown, no tag, joinable as before */
                o->variant = lng ? e[11 + LB_NAME] : LOBBY_VARIANT_UNKNOWN;
                o->in = lng2 && e[12 + LB_NAME] <= 4 ? e[12 + LB_NAME] : 0;   /* 2.0.1.24 */
                if (lng && o->variant >= LOBBY_VARIANTS) o->variant = LOBBY_VARIANTS;   /* a later one: shown as "?" */
                if (!o->name[0]) _snprintf(o->name, sizeof o->name - 1, "Player %04X", o->key & 0xFFFF);
            }
            if (page + 1 < pages && page + 1 < 4) {   /* the next page (up to 120 sessions) */
                uint8_t p[2] = { (uint8_t)(page + 1), (uint8_t)(s_srv_ver >= 5 ? 2 : 1) };   /* 2.0.1.24: 2 = with the players in */
                send_lb(T_LIST, p, 2);
            } else {
                memcpy(s_list, s_list_new, sizeof(lobby_entry) * (size_t)s_list_new_n);
                s_list_n = s_list_new_n;
                s_list_pages = pages;
            }
        }
        break;
    case T_INTRO:
        if (len >= 2 + 4 + LB_NAME + 12 + 4 + 4) {
            lobby_intro in;
            const uint8_t *o = b + 6 + LB_NAME;
            memset(&in, 0, sizeof in);
            in.mode = b[0]; in.role = b[1];
            memcpy(&in.key, b + 2, 4);
            clean_fixed(b + 6, in.name);
            memcpy(in.pub_ip, o, 4); memcpy(&in.pub_port, o + 4, 2);
            memcpy(in.lan_ip, o + 6, 4); memcpy(&in.lan_port, o + 10, 2);
            memcpy(&in.token, o + 16, 4);
            if ((in.mode == LOBBY_JOIN || in.mode == LOBBY_WATCH) && (in.role == 0 || in.role == 1) && in.pub_port) {
                s_intro = in;
                s_intro_ready = 1;
                fprintf(stderr, "[LOBBY] introduced to %s (%s, %s)\n", in.name[0] ? in.name : "a player",
                        in.mode == LOBBY_JOIN ? "join" : "watch", in.role ? "we go to them" : "they come to us");
                fflush(stderr);
            }
        }
        break;
    case T_ROOMNEW:   /* 2.0.1.36: session u32, key u32, flags u8, variant u8, name[24] */
        if (len >= 10 + LB_NAME && s_notify && s_rn_n < LB_ROOMNEW_Q) {
            lobby_room_new *r = &s_rn[s_rn_n];
            memcpy(&r->session, b, 4);
            memcpy(&r->key, b + 4, 4);
            r->type = (uint8_t)((b[8] >> 1) & 7);
            if (r->type >= LOBBY_TYPES) r->type = 0;
            r->players = (uint8_t)((b[8] & 0x10) ? ((b[8] & 0x40) ? 3 : 4) : 2);
            r->variant = b[9];
            clean_fixed(b + 10, r->name);
            fprintf(stderr, "[LOBBY] %s made a public room (%s, %s)\n", r->name, lobby_type_names[r->type],
                    r->variant < LOBBY_VARIANTS ? lobby_variant_tags[r->variant] : "?");
            fflush(stderr);
            if (r->key != netboot_player_key()) s_rn_n++;
        }
        break;
    case T_NOTICE:
        if (len >= 2) {
            uint16_t w;
            memcpy(&w, b, 2);
            s_wrong_pins = w;
            set_msg("Someone entered a wrong PIN for your room (%u so far).", (unsigned)w);
        }
        break;
    case T_UPACK:
        if (len >= 4) {
            uint32_t have;
            memcpy(&have, b, 4);
            s_up_head_ok = 1;
            if (have > s_up_acked) { s_up_acked = have; s_up_progress_t = GetTickCount(); }
            else if (have < s_up_acked) {
                /* rollback.254: the server has less than it said before (it
                 * restarted, or dropped the relay): start again from what it
                 * has, header first. Before, the upload waited for the old
                 * count forever and spectators stopped there. */
                s_up_acked = s_up_sent = have;
                s_up_ended_acked = 0;
                s_up_head_t = 0;
                s_up_progress_t = GetTickCount();
            }
            if (s_up_sent < s_up_acked) s_up_sent = s_up_acked;
        }
        break;
    case T_RELAY:
        if (len >= 9) {
            memcpy(&s_relay_id, b, 4);
            memcpy(&s_relay_total, b + 4, 4);
            if (s_relay_id) {
                s_relay_ready = 1;
                fprintf(stderr, "[LOBBY] watch from the relay %u (%u inputs so far%s)\n", s_relay_id, s_relay_total,
                        b[8] ? ", the match ended" : "");
                fflush(stderr);
            }
        }
        break;
    case T_RHEADR:
        if (s_watch_id && s_on_head && len > 0 && len <= 128) {
            lobby_relay_head_fn f = s_on_head;
            unlock();
            f(b, len);
            return 1;
        }
        break;
    case T_RDATA:
        if (s_watch_id && s_on_data && len >= 12) {
            uint32_t first, total;
            uint16_t cnt;
            lobby_relay_data_fn f = s_on_data;
            memcpy(&first, b, 4); memcpy(&total, b + 4, 4); memcpy(&cnt, b + 8, 2);
            if (cnt > LB_RELAY_PER || len < 12 + cnt * LB_PAIR || first > total || cnt > total - first) break;
            unlock();
            f(first, total, b[10] != 0, b + 12, cnt);
            return 1;
        }
        break;
    case T_ERROR:
        if (len >= 2) {
            uint16_t arg = 0;
            if (len >= 4) memcpy(&arg, b + 2, 2);
            if (b[0] != 6) s_err = b[0];
            switch (b[0]) {
            case 1:  set_msg("That room is gone (or the code is wrong)."); break;
            case 2:  set_msg("That room is in a match: watch instead."); break;
            case 3:  set_msg("The selected room is using a different version of this application."); break;   /* rollback.447 (Matt) */
            case 4:  set_msg("Slow down: try again in a moment."); break;
            case 5:  set_msg("The lobby is full, or too many games are online from your address."); break;
            case 6:  s_hello_t = 0; break;   /* the server forgot us: register again */
            case 7:  set_msg("That is your own room."); break;
            case 8:  set_msg("Wrong PIN. %u %s left.", (unsigned)arg, arg == 1 ? "try" : "tries"); s_pin_needed = 1; break;
            case 9:  set_msg("Too many wrong PINs: try again in %u s.", (unsigned)arg); break;
            case 10: set_msg("That room has no match on yet: join it, or watch once it starts."); break;
            case 11: set_msg("That room is private: enter its PIN."); s_pin_needed = 1; break;
            case 12: set_msg("The host removed you from that room. You can still watch its match."); break;   /* rollback.333 */
            default: set_msg("The lobby refused (error %u).", (unsigned)b[0]); break;
            }
            /* rollback.447: a refused join / watch of another version's room is
             * over (a PIN question keeps it): announce the running version again
             * and drop the restart version (Matt: it lingered after error 3) */
            if (len >= 2 && b[1] == T_CONNECT && b[0] != 8 && b[0] != 11 && b[0] != 6) {
                extern void netboot_set_session_version(int v);
                if (s_variant_as >= 0) { s_variant_as = -1; send_hello(); }
                netboot_set_session_version(-1);
            }
        }
        break;
    default:
        break;
    }
    unlock();
    return 1;
}

void lobby_host(int state, int specs, int priv, int pin, uint32_t token)
{
    lock();
    if (!s_want_host) { s_code[0] = 0; s_wrong_pins = 0; }
    s_want_host = 1;
    s_h_state = state; s_h_specs = specs; s_h_priv = (priv & 1) && pin >= 0 && pin <= 9999 ? (priv & 3) : 0;   /* rollback.244: bit 1 watching open */ s_h_pin = pin;
    s_h_token = token;
    send_host();
    s_host_t = GetTickCount();
    unlock();
}

/* rollback.333: the host removed a player: the server refuses their joins
 * to this room while it is open (watching stays allowed) */
void lobby_kick(uint32_t key)
{
    uint8_t b[4];
    memcpy(b, &key, 4);
    lock();
    if (s_want_host) send_lb(T_KICK, b, 4);
    unlock();
}
void lobby_unhost(void)
{
    lock();
    if (s_want_host) send_lb(T_UNHOST, NULL, 0);
    s_want_host = 0;
    s_host_on = 0;
    s_code[0] = 0;
    unlock();
}

void lobby_refresh(void)
{
    uint8_t p[2] = { 0, (uint8_t)(s_srv_ver >= 5 ? 2 : 1) };   /* rollback.432: page 0, the long list; 2.0.1.24: 2 = with the players in (server 5) */
    lock();
    s_list_t = GetTickCount();
    send_lb(T_LIST, p, 2);
    unlock();
}

int lobby_list(lobby_entry *out, int max)
{
    int n;
    lock();
    n = s_list_n < max ? s_list_n : max;
    if (n > 0) memcpy(out, s_list, sizeof(lobby_entry) * (size_t)n);
    unlock();
    return n;
}

void lobby_set_variant(int v)
{
    lock();
    s_variant_as = v;
    if (s_sock != INVALID_SOCKET) send_hello();   /* before the CONNECT that follows */
    unlock();
}

void lobby_connect(uint32_t session, const char *code, int mode, int pin)
{
    uint8_t b[4 + LOBBY_CODE_LEN + 1 + 2];
    uint16_t p = (uint16_t)(pin >= 0 && pin <= 9999 ? pin : LOBBY_NO_PIN);
    int i;
    memset(b, 0, sizeof b);
    memcpy(b, &session, 4);
    for (i = 0; code && code[i] && i < LOBBY_CODE_LEN; i++) b[4 + i] = (uint8_t)code[i];
    b[4 + LOBBY_CODE_LEN] = (uint8_t)mode;
    memcpy(b + 5 + LOBBY_CODE_LEN, &p, 2);
    lock();
    s_c_session = session; s_c_mode = mode;
    memset(s_c_code, 0, sizeof s_c_code);
    for (i = 0; code && code[i] && i < LOBBY_CODE_LEN; i++) s_c_code[i] = code[i];
    s_pin_needed = 0;
    send_lb(T_CONNECT, b, sizeof b);
    unlock();
}

int lobby_take_pin_needed(uint32_t *session, char code[LOBBY_CODE_LEN + 1], int *mode)
{
    int r = 0;
    lock();
    if (s_pin_needed) {
        *session = s_c_session; memcpy(code, s_c_code, LOBBY_CODE_LEN + 1); *mode = s_c_mode;
        s_pin_needed = 0; r = 1;
    }
    unlock();
    return r;
}

int lobby_take_intro(lobby_intro *out)
{
    int r = 0;
    lock();
    if (s_intro_ready) { *out = s_intro; s_intro_ready = 0; r = 1; }
    unlock();
    return r;
}

void lobby_get(lobby_info *out)
{
    DWORD now = GetTickCount();
    memset(out, 0, sizeof *out);
    lock();
    out->configured = s_server[0] != 0;
    out->online = s_sock != INVALID_SOCKET && s_rx_t && now - s_rx_t < LB_DEAD_MS;
    out->games = s_games; out->hosting = s_hosting_n;
    out->host_on = s_host_on && out->online;
    strcpy(out->code, s_host_on ? s_code : "");
    out->wrong_pins = s_wrong_pins;
    if (s_msg[0] && now - s_msg_t < 8000) strcpy(out->message, s_msg);
    unlock();
}

/* ── rollback.221: the relay ─────────────────────────────────────────── */

void lobby_relay_header(const void *blob, int len)
{
    lock();
    if (len > 0 && len <= (int)sizeof s_up_head) {
        memcpy(s_up_head, blob, (size_t)len);
        s_up_head_len = len;
    }
    unlock();
}

/* host: pairs [0, total) of the session; sends what the server lacks, a
 * window at a time, again from its count when it stops moving */
void lobby_relay_feed(const void *pairs, uint32_t total, int ended)
{
    DWORD now = GetTickCount();
    int k;
    lock();
    if (s_sock == INVALID_SOCKET || !s_srv_ok || !s_want_host || s_h_state != 2) { unlock(); return; }
    if (s_up_head_len && (!s_up_head_ok || now - s_up_head_t > 10000) && now - s_up_head_t > 500) {
        send_lb(T_RHEAD, s_up_head, s_up_head_len);
        s_up_head_t = now;
    }
    if (s_up_sent > s_up_acked && now - s_up_progress_t > 300) { s_up_sent = s_up_acked; s_up_progress_t = now; }
    /* rollback.255: a packet at most every 50 ms, and while caught up only a
     * full one or every 250 ms. Each frame's new pair went in a packet of
     * its own (60 a second, plus up to 8 a frame when resending): with the
     * lobby's keepalives that ran past the server's limit of 60 packets a
     * second from one address (120 in reserve), about 40 seconds into a
     * session (Puppy watching Matt's: the relay stopped at 2556 pairs), and
     * once the keepalives were dropped too the server let the host go and
     * ended the relay. Catching up still goes 20 packets (640 pairs) a
     * second. */
    if (now - s_up_t < 50 || (total - s_up_sent < LB_RELAY_PER && now - s_up_t < 250 && !ended)) k = 1;
    else k = 0;
    for (; k < 1 && s_up_sent < total && s_up_sent - s_up_acked < 8u * LB_RELAY_PER; k++) {
        uint8_t buf[7 + LB_RELAY_PER * LB_PAIR];
        uint32_t n = total - s_up_sent;
        uint16_t n16;
        if (n > LB_RELAY_PER) n = LB_RELAY_PER;
        n16 = (uint16_t)n;
        memcpy(buf, &s_up_sent, 4);
        memcpy(buf + 4, &n16, 2);
        buf[6] = (uint8_t)(ended && s_up_sent + n >= total);
        memcpy(buf + 7, (const uint8_t *)pairs + (size_t)s_up_sent * LB_PAIR, (size_t)n * LB_PAIR);
        send_lb(T_UPLOAD, buf, 7 + (int)n * LB_PAIR);
        s_up_sent += n;
        s_up_t = now;
    }
    {   /* rollback.256: how the relay upload goes, every 60 seconds */
        static DWORD s_said_t;
        if (!s_said_t || now - s_said_t >= 60000) {
            if (s_said_t || s_up_acked) {
                fprintf(stderr, "[LOBBY] relay upload: %u inputs here, %u sent, the server has %u\n",
                        (unsigned)total, (unsigned)s_up_sent, (unsigned)s_up_acked);
                fflush(stderr);
            }
            s_said_t = now ? now : 1;
        }
    }
    if (ended && s_up_acked >= total && !s_up_ended_acked && now - s_up_t > 250) {   /* the end, said once more */
        uint8_t buf[7];
        uint16_t z = 0;
        memcpy(buf, &total, 4); memcpy(buf + 4, &z, 2); buf[6] = 1;
        send_lb(T_UPLOAD, buf, 7);
        s_up_t = now;
        s_up_ended_acked = 1;
    }
    unlock();
}

uint32_t lobby_relay_uploaded(void) { return s_up_acked; }

int lobby_take_relay(uint32_t *id)
{
    int r = 0;
    lock();
    if (s_relay_ready) { *id = s_relay_id; s_relay_ready = 0; r = 1; }
    unlock();
    return r;
}

void lobby_relay_watch(uint32_t id, lobby_relay_head_fn on_head, lobby_relay_data_fn on_data)
{
    lock();
    s_watch_id = id; s_on_head = on_head; s_on_data = on_data;
    unlock();
}

void lobby_relay_get(uint32_t have)
{
    uint8_t b[8];
    lock();
    memcpy(b, &s_watch_id, 4);
    memcpy(b + 4, &have, 4);
    if (s_watch_id) send_lb(T_RGET, b, 8);
    unlock();
}

int lobby_ready(void) { return s_sock != INVALID_SOCKET && s_srv_ok; }

int lobby_take_error(void)
{
    int e;
    lock();
    e = s_err; s_err = 0;
    unlock();
    return e;
}

void lobby_clear_message(void)
{
    lock();
    s_msg[0] = 0;
    unlock();
}

void lobby_set_doa2u(int on)
{
    lock();
    s_h_d2 = on ? 1 : 0;
    if (s_want_host) send_host();
    unlock();
}
/* 2.0.1.24: how many players are in the hosted room, the host too (the
 * room list's PLAYERS column); sent when it changes */
void lobby_set_players_in(int n)
{
    lock();
    if (n < 0 || n > 4) n = 0;
    if (n != s_h_in) {
        s_h_in = n;
        if (s_want_host) send_host();
    }
    unlock();
}
/* 2.0.1.36: new public rooms (see lobby.h) */
void lobby_set_notify(int on)
{
    lock();
    on = on ? 1 : 0;
    if (on != s_notify) {
        s_notify = on;
        if (!on) s_rn_n = 0;
        if (s_sock != INVALID_SOCKET && s_srv_ok) send_hello();   /* the server hears it now */
    }
    unlock();
}
void lobby_announce_next_host(void)
{
    lock();
    s_h_announce = 1;
    unlock();
}
int lobby_take_room_new(lobby_room_new *out)
{
    int got = 0;
    lock();
    if (s_rn_n > 0) {
        *out = s_rn[0];
        memmove(s_rn, s_rn + 1, sizeof s_rn[0] * (size_t)(s_rn_n - 1));
        s_rn_n--;
        got = 1;
    }
    unlock();
    return got;
}
void lobby_set_room_kind(int type, int players)
{
    lock();
    s_h_type = type >= 0 && type < LOBBY_TYPES ? type : 0;
    s_h_four = players == 4 ? 1 : players == 3 ? 3 : 0;   /* rollback.334 */
    if (s_want_host) send_host();
    unlock();
}
