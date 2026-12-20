/**
 * Check for updates (see update_check.h).
 */
#include <windows.h>
#ifdef _WIN32
#include <winhttp.h>
#else
#include <dlfcn.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "update_check.h"
#include "video_settings.h"
#include "doa3_version.h"

#define UPDATE_HOST L"api.github.com"
#define UPDATE_PATH L"/repos/MattPonton/doa3-recomp/releases/latest"

static int g_enabled = 1;
static volatile LONG g_state;          /* see update_check_state */
static volatile LONG g_running;
static char g_tag[64];
static char g_url[256];
/* 2.1.0.86: the release's archive for this platform, for the updater
 * (update_install.c): its download link, file name, size and digest */
static char g_asset_url[512];
static char g_asset_name[128];
static char g_asset_digest[96];
static unsigned long long g_asset_size;
#ifdef _WIN32
#define ASSET_SUFFIX "-win64.zip"
#else
#define ASSET_SUFFIX "-linux-x64.tar.gz"
#endif

int update_check_enabled(void) { return g_enabled; }
void update_check_set_enabled(int on) { g_enabled = on ? 1 : 0; }
int update_check_save(void)
{
    return WritePrivateProfileStringA("General", "CheckUpdates", g_enabled ? "1" : "0",
                                      doa3_settings_ini_path());
}
int update_check_state(void) { return (int)g_state; }
const char *update_check_latest(void) { return g_tag; }
const char *update_check_url(void) { return g_url; }
const char *update_check_asset_url(void) { return g_asset_url; }
const char *update_check_asset_name(void) { return g_asset_name; }
const char *update_check_asset_digest(void) { return g_asset_digest; }
unsigned long long update_check_asset_size(void) { return g_asset_size; }

/* "v1.2.3" / "1.2.3" / "v0.2.16-rc1" -> 1 if it is newer than this build. */
static int newer_than_this(const char *tag)
{
    unsigned a = 0, b = 0, c = 0, mine[3] = { DOA3_VER_MAJOR, DOA3_VER_MINOR, DOA3_VER_UPDATE };
    while (*tag && (*tag < '0' || *tag > '9')) ++tag;
    if (sscanf(tag, "%u.%u.%u", &a, &b, &c) < 2) return 0;
    if (a != mine[0]) return a > mine[0];
    if (b != mine[1]) return b > mine[1];
    if (c != mine[2]) return c > mine[2];
    return DOA3_VER_BUILD != 0;   /* a test build of this version: the release is newer */
}

/* The value of "key":"value" in a small JSON object (no escapes expected). */
static int json_string(const char *json, const char *key, char *out, size_t n)
{
    char pat[64];
    const char *p, *q;
    _snprintf_s(pat, sizeof pat, _TRUNCATE, "\"%s\"", key);
    p = strstr(json, pat);
    if (!p) return 0;
    p = strchr(p + strlen(pat), ':');
    if (!p) return 0;
    p = strchr(p, '"');
    if (!p) return 0;
    q = strchr(++p, '"');
    if (!q || (size_t)(q - p) >= n) return 0;
    memcpy(out, p, (size_t)(q - p));
    out[q - p] = 0;
    return 1;
}
int update_check_is_newer(const char *tag) { return tag && tag[0] && newer_than_this(tag); }

/* 2.1.0.86: within one JSON object (no nesting assumed for these keys):
 * the string value of "key", only when the value is a string ("digest"
 * may be null) */
static int json_str_strict(const char *obj, const char *key, char *out, size_t n)
{
    char pat[64];
    const char *p, *q;
    _snprintf_s(pat, sizeof pat, _TRUNCATE, "\"%s\"", key);
    p = strstr(obj, pat);
    if (!p) return 0;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
    if (*p++ != ':') return 0;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
    if (*p++ != '"') return 0;
    q = strchr(p, '"');
    if (!q || (size_t)(q - p) >= n) return 0;
    memcpy(out, p, (size_t)(q - p));
    out[q - p] = 0;
    return 1;
}

/* The end of the JSON value that starts at p (an object or array), or NULL */
static const char *json_skip(const char *p)
{
    int depth = 0;
    for (; *p; ++p) {
        if (*p == '"') {
            for (++p; *p && *p != '"'; ++p) if (*p == '\\' && p[1]) ++p;
            if (!*p) return NULL;
        } else if (*p == '{' || *p == '[') ++depth;
        else if (*p == '}' || *p == ']') { if (--depth == 0) return p + 1; }
    }
    return NULL;
}

/* 2.1.0.86: the release asset whose name ends in ASSET_SUFFIX */
static void find_asset(const char *body)
{
    const char *p = strstr(body, "\"assets\"");
    g_asset_url[0] = g_asset_name[0] = g_asset_digest[0] = 0;
    g_asset_size = 0;
    if (!p || !(p = strchr(p, '['))) return;
    for (++p; *p && *p != ']'; ) {
        const char *end, *s;
        char *obj, name[128], num[32];
        size_t len, sl = strlen(ASSET_SUFFIX);
        if (*p != '{') { ++p; continue; }
        end = json_skip(p);
        if (!end) return;
        len = (size_t)(end - p);
        obj = (char *)malloc(len + 1);
        if (!obj) return;
        memcpy(obj, p, len);
        obj[len] = 0;
        p = end;
        if (json_str_strict(obj, "name", name, sizeof name) && strlen(name) > sl &&
            !strcmp(name + strlen(name) - sl, ASSET_SUFFIX) &&
            json_str_strict(obj, "browser_download_url", g_asset_url, sizeof g_asset_url) &&
            !strncmp(g_asset_url, "https://", 8)) {
            strcpy_s(g_asset_name, sizeof g_asset_name, name);
            if (!json_str_strict(obj, "digest", g_asset_digest, sizeof g_asset_digest))
                g_asset_digest[0] = 0;
            s = strstr(obj, "\"size\"");
            if (s && (s = strchr(s, ':')) != NULL) {
                _snprintf_s(num, sizeof num, _TRUNCATE, "%s", s + 1);
                g_asset_size = strtoull(num, NULL, 10);
            }
            free(obj);
            return;
        }
        g_asset_url[0] = 0;
        free(obj);
    }
}

#ifndef _WIN32
typedef struct { char *buf; size_t len, cap; } CurlBuf;
static size_t curl_write_cb(void *ptr, size_t size, size_t nmemb, void *userdata)
{
    size_t n = size * nmemb;
    CurlBuf *b = (CurlBuf *)userdata;
    if (b->len + n + 1 > (1u << 20)) return 0;
    if (b->len + n + 1 > b->cap) {
        size_t ncap = (b->len + n + 1) * 2;
        char *nb = (char *)realloc(b->buf, ncap);
        if (!nb) return 0;
        b->buf = nb; b->cap = ncap;
    }
    memcpy(b->buf + b->len, ptr, n);
    b->len += n;
    b->buf[b->len] = 0;
    return n;
}
#endif

static DWORD WINAPI check_thread(LPVOID unused)
{
    char *body = NULL;
    int ok = 0;
    (void)unused;
#ifdef _WIN32
    HINTERNET s = NULL, c = NULL, r = NULL;
    size_t len = 0, cap = 0;
    s = WinHttpOpen(L"DOA3-recomp", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (s) WinHttpSetTimeouts(s, 5000, 5000, 5000, 5000);
    if (s) c = WinHttpConnect(s, UPDATE_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (c) r = WinHttpOpenRequest(c, L"GET", UPDATE_PATH, NULL, WINHTTP_NO_REFERER,
                                  WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (r && WinHttpSendRequest(r, L"Accept: application/vnd.github+json\r\n", (DWORD)-1L,
                                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(r, NULL)) {
        DWORD status = 0, size = sizeof status;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
        for (;;) {
            DWORD avail = 0, got = 0;
            if (!WinHttpQueryDataAvailable(r, &avail) || !avail) break;
            if (len + avail + 1 > cap) {
                char *nb;
                cap = (len + avail + 1) * 2;
                if (cap > (1u << 20)) break;                   /* a release page is a few KB */
                nb = (char *)realloc(body, cap);
                if (!nb) break;
                body = nb;
            }
            if (!WinHttpReadData(r, body + len, avail, &got)) break;
            len += got;
        }
        if (body) body[len] = 0;
        if (status == 200 && body &&
            json_string(body, "tag_name", g_tag, sizeof g_tag) &&
            json_string(body, "html_url", g_url, sizeof g_url))
            ok = 1;
        else if (status == 404) {                             /* no release published yet */
            g_tag[0] = 0; ok = 2;
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
#else
    /* Runtime dlopen of libcurl so the binary has zero distro-specific
     * libcurl-gnutls / libcurl-openssl link dependency (works on SteamOS,
     * Arch, Ubuntu, Fedora, and degrades gracefully if absent). */
    void *lib = dlopen("libcurl.so.4", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) lib = dlopen("libcurl-gnutls.so.4", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) lib = dlopen("libcurl.so", RTLD_LAZY | RTLD_LOCAL);
    if (lib) {
        typedef void *(*fn_init)(void);
        typedef int (*fn_setopt)(void *, int, ...);
        typedef int (*fn_perform)(void *);
        typedef int (*fn_getinfo)(void *, int, ...);
        typedef void (*fn_cleanup)(void *);
        typedef void *(*fn_slist_append)(void *, const char *);
        typedef void (*fn_slist_free)(void *);

        fn_init p_init = (fn_init)dlsym(lib, "curl_easy_init");
        fn_setopt p_setopt = (fn_setopt)dlsym(lib, "curl_easy_setopt");
        fn_perform p_perform = (fn_perform)dlsym(lib, "curl_easy_perform");
        fn_getinfo p_getinfo = (fn_getinfo)dlsym(lib, "curl_easy_getinfo");
        fn_cleanup p_cleanup = (fn_cleanup)dlsym(lib, "curl_easy_cleanup");
        fn_slist_append p_slist_append = (fn_slist_append)dlsym(lib, "curl_slist_append");
        fn_slist_free p_slist_free = (fn_slist_free)dlsym(lib, "curl_slist_free_all");

        if (p_init && p_setopt && p_perform && p_getinfo && p_cleanup && p_slist_append && p_slist_free) {
            void *curl = p_init();
            if (curl) {
                CurlBuf cb = { NULL, 0, 0 };
                void *hdrs = p_slist_append(NULL, "Accept: application/vnd.github+json");
                p_setopt(curl, 10002 /* CURLOPT_URL */, "https://api.github.com/repos/MattPonton/doa3-recomp/releases/latest");
                p_setopt(curl, 10018 /* CURLOPT_USERAGENT */, "DOA3-recomp");
                p_setopt(curl, 10023 /* CURLOPT_HTTPHEADER */, hdrs);
                p_setopt(curl, 13    /* CURLOPT_TIMEOUT */, 5L);
                p_setopt(curl, 52    /* CURLOPT_FOLLOWLOCATION */, 1L);
                p_setopt(curl, 20011 /* CURLOPT_WRITEFUNCTION */, curl_write_cb);
                p_setopt(curl, 10001 /* CURLOPT_WRITEDATA */, &cb);
                if (p_perform(curl) == 0 /* CURLE_OK */) {
                    long status = 0;
                    p_getinfo(curl, 0x200002 /* CURLINFO_RESPONSE_CODE */, &status);
                    body = cb.buf;
                    if (status == 200 && body &&
                        json_string(body, "tag_name", g_tag, sizeof g_tag) &&
                        json_string(body, "html_url", g_url, sizeof g_url))
                        ok = 1;
                    else if (status == 404) {
                        g_tag[0] = 0; ok = 2;
                    }
                } else {
                    body = cb.buf;
                }
                p_slist_free(hdrs);
                p_cleanup(curl);
            }
        }
        dlclose(lib);
    }
#endif
    if (ok == 1 && body) find_asset(body);
    free(body);
    if (ok == 1) {
        int newer = newer_than_this(g_tag);
        fprintf(stderr, "[UPDATE] latest release %s (this build %s): %s\n", g_tag, DOA3_VER_FULL_STR,
                newer ? "an update is available" : "up to date");
        InterlockedExchange(&g_state, newer ? 3 : 2);
    } else if (ok == 2) {
        fprintf(stderr, "[UPDATE] no release published yet\n");
        InterlockedExchange(&g_state, 2);
    } else {
        fprintf(stderr, "[UPDATE] could not check for updates (offline or GitHub unreachable)\n");
        InterlockedExchange(&g_state, 4);
    }
    fflush(stderr);
    InterlockedExchange(&g_running, 0);
    return 0;
}

void update_check_now(void)
{
    HANDLE t;
    if (InterlockedCompareExchange(&g_running, 1, 0)) return;
    InterlockedExchange(&g_state, 1);
    t = CreateThread(NULL, 0, check_thread, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else { InterlockedExchange(&g_state, 4); InterlockedExchange(&g_running, 0); }
}

void update_check_init(void)
{
    g_enabled = GetPrivateProfileIntA("General", "CheckUpdates", 1, doa3_settings_ini_path()) != 0;
    if (g_enabled) update_check_now();
}
