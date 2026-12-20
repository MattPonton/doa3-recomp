/**
 * In-game updater (see update_install.h). 2.1.0.86.
 *
 * Paths are UTF-8 here; on Windows they are converted to UTF-16 at each file
 * call, so a folder name outside the system code page works.
 */
#include <windows.h>
#ifdef _WIN32
#include <winhttp.h>
#include <wintrust.h>
#include <softpub.h>
#include <wincrypt.h>
#else
#include <dlfcn.h>
#include <dirent.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "update_install.h"
#include "update_check.h"
#include "doa3_version.h"
#include "../online/netboot.h"
#include "miniz/miniz.h"

#ifdef _WIN32
#pragma comment(lib, "wintrust.lib")
#pragma comment(lib, "crypt32.lib")
#define MAIN_EXE "DOA3.exe"
#else
#define MAIN_EXE "DOA3"
void doa3_close_inherited_fds(void);   /* window_host.c */
#endif

#define PATH_N 1024
#define MAX_FILES 16

static volatile LONG g_state;
static volatile LONG g_running;
static volatile LONG g_cancel;
static volatile LONG g_restart;
static volatile LONGLONG g_done, g_total;
static char g_msg[192];
static char g_tag[64];

/* ── paths and files ──────────────────────────────────────────────────── */

#ifdef _WIN32
static int to_w(const char *s, wchar_t *w, int n)
{
    return MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n) > 0;
}
static FILE *p_fopen(const char *path, const char *mode)
{
    wchar_t w[PATH_N], m[8];
    if (!to_w(path, w, PATH_N) || !to_w(mode, m, 8)) return NULL;
    return _wfopen(w, m);
}
static int p_rename(const char *a, const char *b)
{
    wchar_t wa[PATH_N], wb[PATH_N];
    if (!to_w(a, wa, PATH_N) || !to_w(b, wb, PATH_N)) return 0;
    return MoveFileExW(wa, wb, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}
static int p_remove(const char *p)
{
    wchar_t w[PATH_N];
    return to_w(p, w, PATH_N) && DeleteFileW(w);
}
static int p_mkdir(const char *p)
{
    wchar_t w[PATH_N];
    return to_w(p, w, PATH_N) && (CreateDirectoryW(w, NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
}
static int p_exists(const char *p)
{
    wchar_t w[PATH_N];
    return to_w(p, w, PATH_N) && GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES;
}
static int exe_path(char *out, size_t n)
{
    wchar_t w[PATH_N];
    DWORD k = GetModuleFileNameW(NULL, w, PATH_N);
    out[0] = 0;
    if (!k || k >= PATH_N) return 0;
    return WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)n, NULL, NULL) > 0;
}
#else
static FILE *p_fopen(const char *path, const char *mode) { return fopen(path, mode); }
static int p_rename(const char *a, const char *b) { return rename(a, b) == 0; }
static int p_remove(const char *p) { return unlink(p) == 0; }
static int p_mkdir(const char *p) { struct stat st; return mkdir(p, 0755) == 0 || (stat(p, &st) == 0 && S_ISDIR(st.st_mode)); }
static int p_exists(const char *p) { return access(p, F_OK) == 0; }
static int exe_path(char *out, size_t n)
{
    ssize_t k = readlink("/proc/self/exe", out, n - 1);
    if (k <= 0) { out[0] = 0; return 0; }
    out[k] = 0;
    return 1;
}
#endif

/* the exe's folder, with a trailing separator */
static int exe_dir(char *out, size_t n)
{
    char *s1, *s2;
    if (!exe_path(out, n)) return 0;
    s1 = strrchr(out, '\\');
    s2 = strrchr(out, '/');
    if (s2 && (!s1 || s2 > s1)) s1 = s2;
    if (!s1) return 0;
    s1[1] = 0;
    return 1;
}

static int join(char *out, size_t n, const char *a, const char *b)
{
    int k = snprintf(out, n, "%s%s", a, b);
    return k > 0 && (size_t)k < n;
}

#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

/* <exe folder>Update[<sub>] */
static int update_dir(char *out, size_t n, const char *sub)
{
    char d[PATH_N];
    if (!exe_dir(d, sizeof d)) return 0;
    return snprintf(out, n, "%sUpdate%s%s", d, sub && sub[0] ? SEP : "", sub ? sub : "") < (int)n;
}

/* Deletes the Update folder's contents and the folder itself (two levels
 * deep at most: Update\new\lib\x). Only ever called on update_dir(). */
static void remove_tree(const char *dir, int depth)
{
#ifdef _WIN32
    wchar_t w[PATH_N], pat[PATH_N];
    WIN32_FIND_DATAW fd;
    HANDLE h;
    if (!to_w(dir, w, PATH_N)) return;
    _snwprintf_s(pat, PATH_N, _TRUNCATE, L"%s\\*", w);
    h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            wchar_t full[PATH_N];
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            _snwprintf_s(full, PATH_N, _TRUNCATE, L"%s\\%s", w, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (depth < 3 && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                    char sub[PATH_N];
                    if (WideCharToMultiByte(CP_UTF8, 0, full, -1, sub, PATH_N, NULL, NULL) > 0)
                        remove_tree(sub, depth + 1);
                }
            } else {
                SetFileAttributesW(full, FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(full);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(w);
#else
    DIR *d = opendir(dir);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            char full[PATH_N];
            struct stat st;
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            if (snprintf(full, sizeof full, "%s/%s", dir, e->d_name) >= (int)sizeof full) continue;
            if (lstat(full, &st) != 0) continue;
            if (S_ISDIR(st.st_mode)) { if (depth < 3) remove_tree(full, depth + 1); }
            else unlink(full);
        }
        closedir(d);
    }
    rmdir(dir);
#endif
}

static void set_msg(const char *m)
{
    snprintf(g_msg, sizeof g_msg, "%s", m);
    fprintf(stderr, "[UPDATE] %s\n", m);
    fflush(stderr);
}

/* ── SHA-256 ──────────────────────────────────────────────────────────── */

typedef struct { uint32_t h[8]; uint64_t len; uint8_t buf[64]; size_t n; } Sha256;

static const uint32_t K256[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};
#define ROR32(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha_block(Sha256 *s, const uint8_t *p)
{
    uint32_t w[64], a, b, c, d, e, f, g, h;
    int i;
    for (i = 0; i < 16; ++i)
        w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (i = 16; i < 64; ++i) {
        uint32_t s0 = ROR32(w[i - 15], 7) ^ ROR32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = ROR32(w[i - 2], 17) ^ ROR32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = s->h[0]; b = s->h[1]; c = s->h[2]; d = s->h[3];
    e = s->h[4]; f = s->h[5]; g = s->h[6]; h = s->h[7];
    for (i = 0; i < 64; ++i) {
        uint32_t t1 = h + (ROR32(e, 6) ^ ROR32(e, 11) ^ ROR32(e, 25)) + ((e & f) ^ (~e & g)) + K256[i] + w[i];
        uint32_t t2 = (ROR32(a, 2) ^ ROR32(a, 13) ^ ROR32(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d;
    s->h[4] += e; s->h[5] += f; s->h[6] += g; s->h[7] += h;
}
static void sha_init(Sha256 *s)
{
    static const uint32_t h0[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                                    0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    memcpy(s->h, h0, sizeof h0);
    s->len = 0;
    s->n = 0;
}
static void sha_update(Sha256 *s, const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    s->len += len;
    while (len) {
        size_t k = 64 - s->n;
        if (k > len) k = len;
        memcpy(s->buf + s->n, p, k);
        s->n += k; p += k; len -= k;
        if (s->n == 64) { sha_block(s, s->buf); s->n = 0; }
    }
}
static void sha_final(Sha256 *s, uint8_t out[32])
{
    uint64_t bits = s->len * 8;
    uint8_t pad = 0x80, z = 0, l[8];
    int i;
    sha_update(s, &pad, 1);
    while (s->n != 56) sha_update(s, &z, 1);
    for (i = 0; i < 8; ++i) l[i] = (uint8_t)(bits >> (56 - i * 8));
    sha_update(s, l, 8);
    for (i = 0; i < 8; ++i) {
        out[i * 4] = (uint8_t)(s->h[i] >> 24); out[i * 4 + 1] = (uint8_t)(s->h[i] >> 16);
        out[i * 4 + 2] = (uint8_t)(s->h[i] >> 8); out[i * 4 + 3] = (uint8_t)s->h[i];
    }
}

/* ── download ─────────────────────────────────────────────────────────── */

typedef struct { FILE *f; Sha256 sha; unsigned long long limit; int failed; } Sink;   /* failed: 1 too big, 2 write */

static const char *sink_error(const Sink *k)
{
    return k->failed == 1 ? "The download is larger than the release says; nothing was installed."
                          : "Could not write the download (disk full?).";
}

static int sink_write(Sink *k, const void *p, size_t n)
{
    if (g_cancel) return 0;
    if (k->limit && (unsigned long long)g_done + n > k->limit) { k->failed = 1; return 0; }
    if (fwrite(p, 1, n, k->f) != n) { k->failed = 2; return 0; }
    sha_update(&k->sha, p, n);
    InterlockedExchange64(&g_done, g_done + (LONGLONG)n);
    return 1;
}

#ifdef _WIN32
static int http_download(const char *url, Sink *k, char *err, size_t en)
{
    wchar_t wurl[PATH_N], host[256], path[2048], extra[1024];
    URL_COMPONENTS uc;
    HINTERNET s = NULL, c = NULL, r = NULL;
    DWORD status = 0, sz = sizeof status;
    int ok = 0;
    static char buf[1 << 16];
    if (!to_w(url, wurl, PATH_N)) { snprintf(err, en, "Bad download link."); return 0; }
    memset(&uc, 0, sizeof uc);
    uc.dwStructSize = sizeof uc;
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2048;
    uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = 1024;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) {
        snprintf(err, en, "Bad download link."); return 0;
    }
    if (uc.dwExtraInfoLength) wcsncat_s(path, 2048, extra, _TRUNCATE);
    s = WinHttpOpen(L"DOA3-recomp", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (s) WinHttpSetTimeouts(s, 15000, 15000, 30000, 30000);
    if (s) c = WinHttpConnect(s, host, uc.nPort, 0);
    if (c) r = WinHttpOpenRequest(c, L"GET", path, NULL, WINHTTP_NO_REFERER,
                                  WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!r || !WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(r, NULL)) {
        snprintf(err, en, "Could not reach GitHub (error %lu).", (unsigned long)GetLastError());
        goto done;
    }
    WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
    if (status != 200) { snprintf(err, en, "The download failed (HTTP %lu).", (unsigned long)status); goto done; }
    for (;;) {
        DWORD got = 0;
        if (g_cancel) goto done;
        if (!WinHttpReadData(r, buf, sizeof buf, &got)) {
            snprintf(err, en, "The download was interrupted (error %lu).", (unsigned long)GetLastError());
            goto done;
        }
        if (!got) break;
        if (!sink_write(k, buf, got)) {
            if (!g_cancel) snprintf(err, en, "%s", k->failed ? sink_error(k) : "Download stopped.");
            goto done;
        }
    }
    ok = 1;
done:
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return ok;
}
#else
static size_t curl_sink(void *ptr, size_t size, size_t nmemb, void *userdata)
{
    size_t n = size * nmemb;
    return sink_write((Sink *)userdata, ptr, n) ? n : 0;
}
static int http_download(const char *url, Sink *k, char *err, size_t en)
{
    typedef void *(*fn_init)(void);
    typedef int (*fn_setopt)(void *, int, ...);
    typedef int (*fn_perform)(void *);
    typedef int (*fn_getinfo)(void *, int, ...);
    typedef void (*fn_cleanup)(void *);
    void *lib = dlopen("libcurl.so.4", RTLD_LAZY | RTLD_LOCAL);
    int ok = 0;
    if (!lib) lib = dlopen("libcurl-gnutls.so.4", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) lib = dlopen("libcurl.so", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) { snprintf(err, en, "libcurl is not installed."); return 0; }
    {
        fn_init p_init = (fn_init)dlsym(lib, "curl_easy_init");
        fn_setopt p_setopt = (fn_setopt)dlsym(lib, "curl_easy_setopt");
        fn_perform p_perform = (fn_perform)dlsym(lib, "curl_easy_perform");
        fn_getinfo p_getinfo = (fn_getinfo)dlsym(lib, "curl_easy_getinfo");
        fn_cleanup p_cleanup = (fn_cleanup)dlsym(lib, "curl_easy_cleanup");
        void *curl;
        if (!p_init || !p_setopt || !p_perform || !p_getinfo || !p_cleanup || !(curl = p_init())) {
            snprintf(err, en, "libcurl could not start.");
            dlclose(lib);
            return 0;
        }
        p_setopt(curl, 10002 /* CURLOPT_URL */, url);
        p_setopt(curl, 10018 /* CURLOPT_USERAGENT */, "DOA3-recomp");
        p_setopt(curl, 52    /* CURLOPT_FOLLOWLOCATION */, 1L);
        p_setopt(curl, 10318 /* CURLOPT_PROTOCOLS_STR */, "https");
        p_setopt(curl, 10319 /* CURLOPT_REDIR_PROTOCOLS_STR */, "https");
        p_setopt(curl, 45    /* CURLOPT_FAILONERROR */, 1L);
        p_setopt(curl, 99    /* CURLOPT_NOSIGNAL */, 1L);
        p_setopt(curl, 78    /* CURLOPT_CONNECTTIMEOUT */, 15L);
        p_setopt(curl, 19    /* CURLOPT_LOW_SPEED_LIMIT */, 1L);
        p_setopt(curl, 20    /* CURLOPT_LOW_SPEED_TIME */, 30L);
        p_setopt(curl, 20011 /* CURLOPT_WRITEFUNCTION */, curl_sink);
        p_setopt(curl, 10001 /* CURLOPT_WRITEDATA */, k);
        {
            int rc = p_perform(curl);
            long status = 0;
            p_getinfo(curl, 0x200002 /* CURLINFO_RESPONSE_CODE */, &status);
            if (rc == 0 && status == 200) ok = 1;
            else if (g_cancel) {}
            else if (k->failed) snprintf(err, en, "%s", sink_error(k));
            else if (status && status != 200) snprintf(err, en, "The download failed (HTTP %ld).", status);
            else snprintf(err, en, "Could not reach GitHub (curl error %d).", rc);
        }
        p_cleanup(curl);
    }
    dlclose(lib);
    return ok;
}
#endif

/* ── unpacking ────────────────────────────────────────────────────────── */

/* An archive entry this updater installs, as a path relative to the exe's
 * folder: Windows DOA3.exe; Linux DOA3 and lib/<shared library>. Returns 1
 * for those, 0 for any other file (skipped, so a later release can add files
 * without older games refusing it) and -1 for an unsafe name ("..", an
 * absolute path, a drive), which refuses the whole archive. */
static int allowed_entry(const char *in, char *rel, size_t n)
{
    while (in[0] == '.' && in[1] == '/') in += 2;
    if (!in[0] || strstr(in, "..") || strchr(in, '\\') || strchr(in, ':') || in[0] == '/') return -1;
    if (!strcmp(in, MAIN_EXE)) { snprintf(rel, n, "%s", in); return 1; }
#ifndef _WIN32
    if (!strncmp(in, "lib/", 4) && in[4] && !strchr(in + 4, '/') && strstr(in + 4, ".so")) {
        snprintf(rel, n, "%s", in);
        return 1;
    }
#endif
    return 0;
}

typedef struct { char rel[MAX_FILES][128]; int n; } FileList;

/* Update/new/<rel>, making lib/ when needed */
static FILE *open_staged(const char *rel, char *full, size_t n)
{
    char nd[PATH_N], sub[PATH_N];
    if (!update_dir(nd, sizeof nd, "new") || !p_mkdir(nd)) return NULL;
    if (!strncmp(rel, "lib/", 4)) {
        if (!join(sub, sizeof sub, nd, SEP "lib") || !p_mkdir(sub)) return NULL;
    }
    if (snprintf(full, n, "%s" SEP "%s", nd, rel) >= (int)n) return NULL;
#ifdef _WIN32
    { char *p; for (p = full; *p; ++p) if (*p == '/') *p = '\\'; }
#endif
    return p_fopen(full, "wb");
}

static int add_file(FileList *fl, const char *rel)
{
    int i;
    for (i = 0; i < fl->n; ++i) if (!strcmp(fl->rel[i], rel)) return 0;   /* listed twice */
    if (fl->n >= MAX_FILES) return 0;
    snprintf(fl->rel[fl->n++], sizeof fl->rel[0], "%s", rel);
    return 1;
}

static size_t zip_write_cb(void *opaque, mz_uint64 ofs, const void *buf, size_t n)
{
    (void)ofs;
    if (g_cancel) return 0;
    return fwrite(buf, 1, n, (FILE *)opaque);
}

static int unpack_zip(const char *archive, FileList *fl, char *err, size_t en)
{
    mz_zip_archive z;
    FILE *f = p_fopen(archive, "rb");
    long long size;
    mz_uint i, n;
    int ok = 1;
    if (!f) { snprintf(err, en, "Could not open the download."); return 0; }
#ifdef _WIN32
    _fseeki64(f, 0, SEEK_END); size = _ftelli64(f); _fseeki64(f, 0, SEEK_SET);
#else
    fseeko(f, 0, SEEK_END); size = (long long)ftello(f); fseeko(f, 0, SEEK_SET);
#endif
    memset(&z, 0, sizeof z);
    if (size <= 0 || !mz_zip_reader_init_cfile(&z, f, (mz_uint64)size, 0)) {
        fclose(f);
        snprintf(err, en, "The download is not a valid archive.");
        return 0;
    }
    n = mz_zip_reader_get_num_files(&z);
    for (i = 0; i < n && ok; ++i) {
        mz_zip_archive_file_stat st;
        char rel[128], full[PATH_N];
        FILE *out;
        if (!mz_zip_reader_file_stat(&z, i, &st)) { ok = 0; break; }
        if (st.m_is_directory) continue;
        {
            const int a = allowed_entry(st.m_filename, rel, sizeof rel);
            if (a < 0) { snprintf(err, en, "The archive has an unsafe file name (%.60s).", st.m_filename); ok = 0; break; }
            if (a == 0) continue;   /* not something the updater installs */
        }
        if (!add_file(fl, rel)) { snprintf(err, en, "The archive lists %.60s twice.", rel); ok = 0; break; }
        out = open_staged(rel, full, sizeof full);
        if (!out) { snprintf(err, en, "Could not write to the Update folder."); ok = 0; break; }
        if (!mz_zip_reader_extract_to_callback(&z, i, zip_write_cb, out, 0)) {
            if (!g_cancel) snprintf(err, en, "Could not unpack %.60s.", rel);
            ok = 0;
        }
        if (fclose(out) != 0) ok = 0;
    }
    mz_zip_reader_end(&z);
    fclose(f);
    return ok;
}

#ifndef _WIN32
static unsigned long long octal(const char *p, int n)
{
    unsigned long long v = 0;
    int i;
    for (i = 0; i < n && (p[i] == ' ' || p[i] == 0); ++i) {}
    for (; i < n && p[i] >= '0' && p[i] <= '7'; ++i) v = v * 8 + (unsigned)(p[i] - '0');
    return v;
}

/* A .tar.gz: the gzip member inflated as a stream, the tar records read as
 * they come (regular files and directories only; a GNU long name is kept
 * for the next record; pax headers are skipped). */
typedef struct {
    unsigned char hdr[512];
    size_t hn;                    /* bytes of the header so far */
    unsigned long long left;      /* data bytes of the current entry still to come */
    unsigned long long pad;       /* then padding to 512 */
    int kind;                     /* 0 skip, 1 file (out), 2 long name */
    FILE *out;
    char longname[256];
    size_t ln;
    unsigned mode;
    char full[PATH_N];
    int ended;
} Tar;

static int tar_feed(Tar *t, const unsigned char *p, size_t n, FileList *fl, char *err, size_t en)
{
    while (n && !t->ended) {
        if (t->left) {
            size_t k = (size_t)(t->left < n ? t->left : n);
            if (t->kind == 1 && fwrite(p, 1, k, t->out) != k) { snprintf(err, en, "Could not write to the Update folder."); return 0; }
            if (t->kind == 2) {
                size_t c = k;
                if (t->ln + c >= sizeof t->longname) c = sizeof t->longname - 1 - t->ln;
                memcpy(t->longname + t->ln, p, c);
                t->ln += c;
                t->longname[t->ln] = 0;
            }
            t->left -= k; p += k; n -= k;
            if (!t->left && t->kind == 1) {
                if (fclose(t->out) != 0) { t->out = NULL; snprintf(err, en, "Could not write to the Update folder."); return 0; }
                t->out = NULL;
                chmod(t->full, (t->mode & 0777) | 0400);
            }
            continue;
        }
        if (t->pad) {
            size_t k = (size_t)(t->pad < n ? t->pad : n);
            t->pad -= k; p += k; n -= k;
            continue;
        }
        {
            size_t k = 512 - t->hn;
            if (k > n) k = n;
            memcpy(t->hdr + t->hn, p, k);
            t->hn += k; p += k; n -= k;
            if (t->hn < 512) continue;
            t->hn = 0;
        }
        {
            const char *h = (const char *)t->hdr;
            char name[512], rel[128];
            unsigned long long size;
            char type = h[156];
            int i, zero = 1;
            for (i = 0; i < 512; ++i) if (h[i]) { zero = 0; break; }
            if (zero) { t->ended = 1; break; }
            size = octal(h + 124, 12);
            t->mode = (unsigned)octal(h + 100, 8);
            t->left = size;
            t->pad = (512 - size % 512) % 512;
            t->kind = 0;
            if (type == 'L') { t->kind = 2; t->ln = 0; t->longname[0] = 0; continue; }
            if (t->ln) { snprintf(name, sizeof name, "%s", t->longname); t->ln = 0; }
            else if (!memcmp(h + 257, "ustar", 5) && h[345])
                snprintf(name, sizeof name, "%.155s/%.100s", h + 345, h);
            else
                snprintf(name, sizeof name, "%.100s", h);
            if (type == '5' || type == 'x' || type == 'g') continue;   /* directory, pax header */
            {
                const int a = allowed_entry(name, rel, sizeof rel);
                if (a < 0) { snprintf(err, en, "The archive has an unsafe file name (%.60s).", name); return 0; }
                if (a == 0) continue;   /* not something the updater installs: its data is skipped */
            }
            /* a link or device under a name we install can't be installed as one */
            if (type != '0' && type != 0) { snprintf(err, en, "The archive has an unexpected entry (%.60s).", name); return 0; }
            if (!add_file(fl, rel)) { snprintf(err, en, "The archive lists %.60s twice.", rel); return 0; }
            t->out = open_staged(rel, t->full, sizeof t->full);
            if (!t->out) { snprintf(err, en, "Could not write to the Update folder."); return 0; }
            t->kind = 1;
            if (!size) { fclose(t->out); t->out = NULL; chmod(t->full, (t->mode & 0777) | 0400); }
        }
    }
    return 1;
}

static int unpack_targz(const char *archive, FileList *fl, char *err, size_t en)
{
    static unsigned char in[1 << 16], out[1 << 16];
    FILE *f = p_fopen(archive, "rb");
    mz_stream s;
    Tar t;
    size_t got;
    int ok = 1, rc = MZ_OK;
    unsigned char g[10];
    if (!f) { snprintf(err, en, "Could not open the download."); return 0; }
    if (fread(g, 1, 10, f) != 10 || g[0] != 0x1f || g[1] != 0x8b || g[2] != 8) {
        fclose(f); snprintf(err, en, "The download is not a valid archive."); return 0;
    }
    if (g[3] & 4) { unsigned char x[2]; if (fread(x, 1, 2, f) != 2) ok = 0; else fseek(f, x[0] | x[1] << 8, SEEK_CUR); }
    if (g[3] & 8) { int c; while ((c = fgetc(f)) != EOF && c) {} }
    if (g[3] & 16) { int c; while ((c = fgetc(f)) != EOF && c) {} }
    if (g[3] & 2) fseek(f, 2, SEEK_CUR);
    memset(&s, 0, sizeof s);
    memset(&t, 0, sizeof t);
    if (!ok || mz_inflateInit2(&s, -MZ_DEFAULT_WINDOW_BITS) != MZ_OK) {
        fclose(f); snprintf(err, en, "The download is not a valid archive."); return 0;
    }
    while (ok && rc != MZ_STREAM_END && !t.ended) {
        if (g_cancel) { ok = 0; break; }
        if (!s.avail_in) {
            got = fread(in, 1, sizeof in, f);
            if (!got) { snprintf(err, en, "The download is incomplete."); ok = 0; break; }
            s.next_in = in;
            s.avail_in = (unsigned)got;
        }
        s.next_out = out;
        s.avail_out = sizeof out;
        rc = mz_inflate(&s, MZ_SYNC_FLUSH);
        if (rc != MZ_OK && rc != MZ_STREAM_END && rc != MZ_BUF_ERROR) {
            snprintf(err, en, "The download is damaged."); ok = 0; break;
        }
        if (!tar_feed(&t, out, sizeof out - s.avail_out, fl, err, en)) ok = 0;
    }
    if (t.out) { fclose(t.out); ok = 0; }
    if (ok && t.left) { snprintf(err, en, "The download is incomplete."); ok = 0; }
    mz_inflateEnd(&s);
    fclose(f);
    return ok;
}
#endif

/* ── signature (Windows) ──────────────────────────────────────────────── */

#ifdef _WIN32
/* 1 when the file has a valid Authenticode signature; *who = the signer's
 * "<common name> | <organization>" */
static int file_signer(const char *path, int check_revocation, char *who, size_t n)
{
    wchar_t w[PATH_N];
    WINTRUST_FILE_INFO fi;
    WINTRUST_DATA wd;
    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    LONG st;
    int ok = 0;
    who[0] = 0;
    if (!to_w(path, w, PATH_N)) return 0;
    memset(&fi, 0, sizeof fi);
    fi.cbStruct = sizeof fi;
    fi.pcwszFilePath = w;
    memset(&wd, 0, sizeof wd);
    wd.cbStruct = sizeof wd;
    wd.dwUIChoice = WTD_UI_NONE;
    wd.fdwRevocationChecks = check_revocation ? WTD_REVOKE_WHOLECHAIN : WTD_REVOKE_NONE;
    wd.dwUnionChoice = WTD_CHOICE_FILE;
    wd.pFile = &fi;
    wd.dwStateAction = WTD_STATEACTION_VERIFY;
    wd.dwProvFlags = check_revocation ? WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT : 0;
    st = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &action, &wd);
    if (st == ERROR_SUCCESS) {
        CRYPT_PROVIDER_DATA *pd = WTHelperProvDataFromStateData(wd.hWVTStateData);
        CRYPT_PROVIDER_SGNR *sg = pd ? WTHelperGetProvSignerFromChain(pd, 0, FALSE, 0) : NULL;
        if (sg && sg->csCertChain && sg->pasCertChain && sg->pasCertChain[0].pCert) {
            PCCERT_CONTEXT c = sg->pasCertChain[0].pCert;
            wchar_t cn[256], org[256];
            char a[256], b[256];
            cn[0] = org[0] = 0;
            CertGetNameStringW(c, CERT_NAME_ATTR_TYPE, 0, (void *)szOID_COMMON_NAME, cn, 256);
            CertGetNameStringW(c, CERT_NAME_ATTR_TYPE, 0, (void *)szOID_ORGANIZATION_NAME, org, 256);
            WideCharToMultiByte(CP_UTF8, 0, cn, -1, a, sizeof a, NULL, NULL);
            WideCharToMultiByte(CP_UTF8, 0, org, -1, b, sizeof b, NULL, NULL);
            snprintf(who, n, "%s | %s", a, b);
            ok = cn[0] != 0;
        }
    }
    wd.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &action, &wd);
    return ok;
}
#endif

/* ── the job ──────────────────────────────────────────────────────────── */

static int hexval(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c = tolower(c);
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* digest "sha256:<64 hex>" -> 32 bytes */
static int parse_digest(const char *d, uint8_t out[32])
{
    int i;
    if (strncmp(d, "sha256:", 7)) return 0;
    d += 7;
    for (i = 0; i < 32; ++i) {
        int hi = hexval((unsigned char)d[i * 2]), lo = hi < 0 ? -1 : hexval((unsigned char)d[i * 2 + 1]);
        if (hi < 0 || lo < 0) return 0;
        out[i] = (uint8_t)(hi << 4 | lo);
    }
    return d[64] == 0;
}

static int write_marker(const char *tag, const FileList *fl)
{
    char path[PATH_N];
    FILE *f;
    int i, ok;
    if (!update_dir(path, sizeof path, "ready.txt") || !(f = p_fopen(path, "wb"))) return 0;
    fprintf(f, "%s\n", tag);
    for (i = 0; i < fl->n; ++i) fprintf(f, "%s\n", fl->rel[i]);
    ok = fclose(f) == 0;
    return ok;
}

/* reads Update/ready.txt: the tag and the files, all present in Update/new */
static int read_marker(char *tag, size_t tn, FileList *fl)
{
    char path[PATH_N], line[256];
    FILE *f;
    int first = 1;
    memset(fl, 0, sizeof *fl);
    if (!update_dir(path, sizeof path, "ready.txt") || !(f = p_fopen(path, "rb"))) return 0;
    while (fgets(line, sizeof line, f)) {
        char rel[128], full[PATH_N], nd[PATH_N];
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!l) continue;
        if (first) { snprintf(tag, tn, "%s", line); first = 0; continue; }
        if (allowed_entry(line, rel, sizeof rel) != 1 || !add_file(fl, rel) ||
            !update_dir(nd, sizeof nd, "new") || snprintf(full, sizeof full, "%s" SEP "%s", nd, rel) >= (int)sizeof full) {
            fclose(f); return 0;
        }
#ifdef _WIN32
        { char *p; for (p = full; *p; ++p) if (*p == '/') *p = '\\'; }
#endif
        if (!p_exists(full)) { fclose(f); return 0; }
    }
    fclose(f);
    if (first || !fl->n) return 0;
    {   /* the exe must be among them */
        int i, has = 0;
        for (i = 0; i < fl->n; ++i) if (!strcmp(fl->rel[i], MAIN_EXE)) has = 1;
        return has;
    }
}

static char s_url[512], s_name[128], s_digest[96];
static unsigned long long s_size;

static DWORD WINAPI install_thread(LPVOID unused)
{
    char dir[PATH_N], archive[PATH_N], err[192];
    Sink k;
    FileList fl;
    uint8_t want[32], got[32];
    int have_digest, ok = 0;
    (void)unused;
    err[0] = 0;
    dir[0] = 0;
    memset(&fl, 0, sizeof fl);
    have_digest = parse_digest(s_digest, want);
#ifndef _WIN32
    if (!have_digest) { set_msg("This release has no checksum to check the download against."); goto fail; }
#endif
    if (!update_dir(dir, sizeof dir, NULL)) { set_msg("Could not find the game's folder."); goto fail; }
    remove_tree(dir, 0);   /* anything left from an earlier try */
    if (!p_mkdir(dir) || !join(archive, sizeof archive, dir, SEP "download.part")) {
        set_msg("Could not create the Update folder."); goto fail;
    }
    memset(&k, 0, sizeof k);
    sha_init(&k.sha);
    k.limit = s_size ? s_size : (512ull << 20);
    k.f = p_fopen(archive, "wb");
    if (!k.f) { set_msg("Could not create the download file."); goto fail; }
    fprintf(stderr, "[UPDATE] downloading %s (%llu bytes)\n", s_name, s_size);
    fflush(stderr);
    ok = http_download(s_url, &k, err, sizeof err);
    if (fclose(k.f) != 0) ok = 0;
    if (g_cancel) goto cancelled;
    if (!ok) { set_msg(err[0] ? err : "The download failed."); goto fail; }
    InterlockedExchange(&g_state, UPDATE_INSTALL_VERIFYING);
    if (s_size && (unsigned long long)g_done != s_size) { set_msg("The download is incomplete."); goto fail; }
    sha_final(&k.sha, got);
    if (have_digest && memcmp(want, got, 32)) {
        set_msg("The download does not match its checksum; nothing was installed.");
        goto fail;
    }
#ifdef _WIN32
    ok = unpack_zip(archive, &fl, err, sizeof err);
#else
    ok = unpack_targz(archive, &fl, err, sizeof err);
#endif
    if (g_cancel) goto cancelled;
    if (!ok) { set_msg(err[0] ? err : "Could not unpack the download."); goto fail; }
    {
        int i, has = 0;
        for (i = 0; i < fl.n; ++i) if (!strcmp(fl.rel[i], MAIN_EXE)) has = 1;
        if (!has) { set_msg("The download has no " MAIN_EXE "."); goto fail; }
    }
#ifdef _WIN32
    {   /* the new exe must be signed, and by this exe's publisher when this one is */
        char mine[PATH_N], staged[PATH_N], nd[PATH_N], me[600], them[600];
        if (!exe_path(mine, sizeof mine) || !update_dir(nd, sizeof nd, "new") ||
            snprintf(staged, sizeof staged, "%s\\" MAIN_EXE, nd) >= (int)sizeof staged) {
            set_msg("Could not check the download's signature."); goto fail;
        }
        if (!file_signer(staged, 1, them, sizeof them)) {
            set_msg("The downloaded " MAIN_EXE " is not validly signed; nothing was installed.");
            goto fail;
        }
        if (file_signer(mine, 0, me, sizeof me) && strcmp(me, them)) {
            char m[192];
            snprintf(m, sizeof m, "The downloaded " MAIN_EXE " is signed by a different publisher (%.80s); nothing was installed.", them);
            set_msg(m);
            goto fail;
        }
        fprintf(stderr, "[UPDATE] signature OK: %s\n", them);
    }
#endif
    p_remove(archive);
    if (!write_marker(g_tag, &fl)) { set_msg("Could not write to the Update folder."); goto fail; }
    fprintf(stderr, "[UPDATE] %s is ready; it installs when the game closes\n", g_tag);
    fflush(stderr);
    g_msg[0] = 0;
    InterlockedExchange(&g_state, UPDATE_INSTALL_READY);
    InterlockedExchange(&g_running, 0);
    return 0;
cancelled:
    set_msg("Download canceled.");
    remove_tree(dir, 0);
    g_msg[0] = 0;
    InterlockedExchange(&g_state, UPDATE_INSTALL_IDLE);
    InterlockedExchange(&g_running, 0);
    return 0;
fail:
    if (dir[0]) remove_tree(dir, 0);
    InterlockedExchange(&g_state, UPDATE_INSTALL_FAILED);
    InterlockedExchange(&g_running, 0);
    return 0;
}

/* ── public ───────────────────────────────────────────────────────────── */

int update_install_state(void) { return (int)g_state; }
const char *update_install_message(void) { return g_msg; }
const char *update_install_version(void) { return g_tag; }
void update_install_progress(unsigned long long *done, unsigned long long *total)
{
    if (done) *done = (unsigned long long)g_done;
    if (total) *total = (unsigned long long)g_total;
}

int update_install_can_start(const char **why)
{
    extern unsigned long g_doa3_folder_write_error;   /* main.c */
    const char *w = NULL;
    if (g_running || g_state == UPDATE_INSTALL_READY) w = "";
    else if (update_check_state() != 3) w = "";
    else if (!update_check_asset_url()[0]) w = "This release has no download for this system.";
    else if (netboot_active()) w = "Not during an online session.";
    else if (g_doa3_folder_write_error) w = "The game's folder cannot be written to.";
    if (why) *why = w ? w : "";
    return w == NULL;
}

void update_install_start(void)
{
    HANDLE t;
    if (!update_install_can_start(NULL)) return;
    if (InterlockedCompareExchange(&g_running, 1, 0)) return;
    snprintf(s_url, sizeof s_url, "%s", update_check_asset_url());
    snprintf(s_name, sizeof s_name, "%s", update_check_asset_name());
    snprintf(s_digest, sizeof s_digest, "%s", update_check_asset_digest());
    snprintf(g_tag, sizeof g_tag, "%s", update_check_latest());
    s_size = update_check_asset_size();
    g_msg[0] = 0;
    InterlockedExchange(&g_cancel, 0);
    InterlockedExchange64(&g_done, 0);
    InterlockedExchange64(&g_total, (LONGLONG)s_size);
    InterlockedExchange(&g_state, UPDATE_INSTALL_DOWNLOADING);
    t = CreateThread(NULL, 0, install_thread, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else {
        set_msg("Could not start the download.");
        InterlockedExchange(&g_state, UPDATE_INSTALL_FAILED);
        InterlockedExchange(&g_running, 0);
    }
}

void update_install_cancel(void) { if (g_running) InterlockedExchange(&g_cancel, 1); }
void update_install_request_restart(void) { InterlockedExchange(&g_restart, 1); }

void update_install_init(void)
{
    FileList fl;
    char tag[64], dir[PATH_N];
    if (read_marker(tag, sizeof tag, &fl)) {
        if (update_check_is_newer(tag)) {
            snprintf(g_tag, sizeof g_tag, "%s", tag);
            InterlockedExchange(&g_state, UPDATE_INSTALL_READY);
            fprintf(stderr, "[UPDATE] %s was downloaded earlier; it installs when the game closes\n", tag);
            fflush(stderr);
            return;
        }
        if (update_dir(dir, sizeof dir, NULL)) remove_tree(dir, 0);   /* this version or older */
    }
}

/* the running exe's "<path>.old" and, on Linux, lib/<x>.old */
static void delete_old_files(void)
{
    char exe[PATH_N], old[PATH_N];
    if (exe_path(exe, sizeof exe) && join(old, sizeof old, exe, ".old") && p_exists(old)) {
        int i;
        for (i = 0; i < 20 && !p_remove(old); ++i) Sleep(100);   /* the old process may still be closing */
        fprintf(stderr, "[UPDATE] %s the replaced %s\n", p_exists(old) ? "could not delete" : "deleted", old);
    }
#ifndef _WIN32
    {
        char dir[PATH_N], lib[PATH_N];
        DIR *d;
        if (exe_dir(dir, sizeof dir) && join(lib, sizeof lib, dir, "lib") && (d = opendir(lib)) != NULL) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                size_t l = strlen(e->d_name);
                char full[PATH_N];
                if (l > 4 && !strcmp(e->d_name + l - 4, ".old") &&
                    snprintf(full, sizeof full, "%s/%s", lib, e->d_name) < (int)sizeof full)
                    unlink(full);
            }
            closedir(d);
        }
    }
#endif
}

void update_install_boot(void)
{
    const char *w = getenv("DOA3_UPDATE_WAIT");
    if (w && w[0]) {
        unsigned long a = 0, b = 0;
        sscanf(w, "%lu,%lu", &a, &b);
#ifdef _WIN32
        {
            unsigned long pids[2];
            int i;
            pids[0] = a; pids[1] = b;
            for (i = 0; i < 2; ++i) {
                HANDLE h;
                if (!pids[i] || pids[i] == GetCurrentProcessId()) continue;
                h = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pids[i]);
                if (h) { WaitForSingleObject(h, 20000); CloseHandle(h); }
            }
        }
        _putenv_s("DOA3_UPDATE_WAIT", "");   /* the CRT copy and the OS one, so the game's child doesn't wait */
#else
        {   /* started by the old process: wait until it has gone */
            int i;
            for (i = 0; i < 200 && a && (unsigned long)getppid() == a; ++i) usleep(50000);
        }
        unsetenv("DOA3_UPDATE_WAIT");
#endif
    }
    delete_old_files();
}

/* Starts <exe> again for "Restart and update": Windows, as a fresh window
 * host that waits for this game and its host to end; Linux, forked from
 * this process, which it waits for. */
static void relaunch(const char *exe)
{
#ifdef _WIN32
    extern HWND doa3_host_window(void);
    DWORD host = 0;
    HWND hw = doa3_host_window();
    char env[64];
    wchar_t wexe[PATH_N], cmd[PATH_N + 4];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    if (hw) GetWindowThreadProcessId(hw, &host);
    snprintf(env, sizeof env, "%lu,%lu", (unsigned long)GetCurrentProcessId(), (unsigned long)host);
    SetEnvironmentVariableA("DOA3_UPDATE_WAIT", env);
    if (!to_w(exe, wexe, PATH_N)) return;
    _snwprintf_s(cmd, PATH_N + 4, _TRUNCATE, L"\"%s\"", wexe);
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    memset(&pi, 0, sizeof pi);
    AllowSetForegroundWindow(ASFW_ANY);
    if (CreateProcessW(wexe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        AllowSetForegroundWindow(pi.dwProcessId);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        fprintf(stderr, "[UPDATE] restarting\n");
    } else
        fprintf(stderr, "[UPDATE] could not restart (error %lu)\n", (unsigned long)GetLastError());
#else
    char env[32];
    pid_t pid;
    snprintf(env, sizeof env, "%lu", (unsigned long)getpid());
    setenv("DOA3_UPDATE_WAIT", env, 1);
    pid = fork();
    if (pid == 0) {
        char *argv[2];
        argv[0] = (char *)exe;
        argv[1] = NULL;
        doa3_close_inherited_fds();   /* window_host.c: no sockets or files into the new game */
        execv(exe, argv);
        _exit(127);
    }
    fprintf(stderr, pid > 0 ? "[UPDATE] restarting\n" : "[UPDATE] could not restart\n");
#endif
    fflush(stderr);
}

void update_install_on_quit(void)
{
    static int once;
    FileList fl;
    char tag[64], exe[PATH_N], dir[PATH_N], nd[PATH_N];
    char dst[MAX_FILES][PATH_N];
    int had_old[MAX_FILES];
    int i, done = 0, ok = 1;
    if (once) return;
    once = 1;
    if (g_running) { InterlockedExchange(&g_cancel, 1); return; }   /* a download still going: dropped */
    if (!read_marker(tag, sizeof tag, &fl) || !update_check_is_newer(tag)) return;
    if (!exe_path(exe, sizeof exe) || !exe_dir(dir, sizeof dir) || !update_dir(nd, sizeof nd, "new")) return;
    for (i = 0; i < fl.n && ok; ++i) {
        char src[PATH_N], old[PATH_N];
        if (!strcmp(fl.rel[i], MAIN_EXE)) snprintf(dst[i], PATH_N, "%s", exe);   /* whatever the exe is called */
        else if (snprintf(dst[i], PATH_N, "%s%s", dir, fl.rel[i]) >= PATH_N) { ok = 0; break; }
        if (snprintf(src, sizeof src, "%s" SEP "%s", nd, fl.rel[i]) >= (int)sizeof src ||
            !join(old, sizeof old, dst[i], ".old")) { ok = 0; break; }
#ifdef _WIN32
        { char *p; for (p = src; *p; ++p) if (*p == '/') *p = '\\'; for (p = dst[i]; *p; ++p) if (*p == '/') *p = '\\'; }
#else
        if (!strncmp(fl.rel[i], "lib/", 4)) {
            char ld[PATH_N];
            if (!join(ld, sizeof ld, dir, "lib") || !p_mkdir(ld)) { ok = 0; break; }
        }
#endif
        p_remove(old);
        had_old[i] = p_exists(dst[i]);
        if (had_old[i] && !p_rename(dst[i], old)) { ok = 0; break; }
        if (!p_rename(src, dst[i])) {
            if (had_old[i]) p_rename(old, dst[i]);
            ok = 0;
            break;
        }
        done = i + 1;
    }
    if (!ok) {   /* put back what was replaced */
        for (i = done - 1; i >= 0; --i) {
            char old[PATH_N];
            if (had_old[i] && join(old, sizeof old, dst[i], ".old")) p_rename(old, dst[i]);
        }
        fprintf(stderr, "[UPDATE] could not install %s; the current version is unchanged\n", tag);
        fflush(stderr);
    } else {
        if (update_dir(nd, sizeof nd, NULL)) remove_tree(nd, 0);
        fprintf(stderr, "[UPDATE] installed %s (%d file%s)\n", tag, fl.n, fl.n == 1 ? "" : "s");
        fflush(stderr);
    }
    if (g_restart) relaunch(exe);   /* the new version; the current one if it could not be installed */
}
