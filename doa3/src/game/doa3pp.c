/*
 * doa3pp.c - the DEAD OR ALIVE 3++ mod as a game version (rollback.437).
 * See doa3pp.h.
 */
#include "doa3pp.h"
#include "doa3_title.h"   /* rollback.482: DOA3_GAME_TITLE */
#include "doa3pp_costumes.h"   /* rollback.474 */
#include "rar_extract.h"       /* 2.0.1.28 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

const WCHAR *xbox_path_disc_dir(void);   /* kernel_path.c: HDD\D (shared disc files) */
const WCHAR *xbox_path_jp_dir(void);     /* kernel_path.c: HDD\D\JP */
const WCHAR *xbox_path_eu_dir(void);     /* kernel_path.c: HDD\D\EU */
const WCHAR *xbox_path_3pp_dir(void);    /* kernel_path.c: HDD\D\PP */

/* Base region disc files (Default.xbe + loadfile.afs in HDD\D\JP or HDD\D\EU). */
static const struct {
    int version;
    const char *region;
    uint32_t xbe_size; uint64_t xbe_fnv;
    uint32_t afs_size; uint64_t afs_fnv;
} k_regions[2] = {
    { DOA3_VERSION_JAPAN, "JAPAN",  4218880u, 0x8219CF3EC3C08681ull, 438065152u, 0x68F708976B1FC033ull },
    { DOA3_VERSION_PAL,   "EUROPE", 4218880u, 0x7611143500851317ull, 438292480u, 0xC6A9BE4A2187BC0Cull },
};

/* Every 3++ release we know: its Default.xbe and loadfile.afs (size,
 * FNV-1a 64 of the whole file). Matt's DOA3++v1_49 files. 2.0.1.28: and
 * their CRC32s, which the team's release archive (DOA3++v1_49.rar) lists
 * for each file, so it is recognised before anything is unpacked. */
static const struct {
    const char *version;
    uint32_t xbe_size; uint64_t xbe_fnv; uint32_t xbe_crc;
    uint32_t afs_size; uint64_t afs_fnv; uint32_t afs_crc;
} k_releases[] = {
    { "1.49", 4218880u, 0xD097B061B7AB1F3Bull, 0xD7B9E1DCu, 438128640u, 0xBF6B02FDF86C96D8ull, 0xA71E1E8Cu },
};
#define N_RELEASES ((int)(sizeof k_releases / sizeof k_releases[0]))

/* The 3.1 disc files a 3++ disc carries unchanged (all but Default.xbe and
 * loadfile.afs): each must be on the image with the size of the installed
 * HDD\D copy. */
static const char *const k_shared[] = {
    "bgm.afs", "dsstdfx.bin", "voice.afs", "ninja.aix", "ninja.sfd",
    "mv_ay.sfd", "mv_ba.sfd", "mv_fa.sfd", "mv_go.sfd", "mv_gy.sfd", "mv_hi.sfd", "mv_kl.sfd",
    "mv_km.sfd", "mv_ko.sfd", "mv_ks.sfd", "mv_le.sfd", "mv_lu.sfd", "mv_ni.sfd", "mv_op.sfd",
    "mv_sa.sfd", "mv_st.sfd", "mv_su.sfd", "mv_tn.sfd",
};
#define N_SHARED ((int)(sizeof k_shared / sizeof k_shared[0]))

static int file_size(const WCHAR *dir, const char *name, uint32_t *size)
{
    WCHAR p[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!dir || _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%s\\%S", dir, name) <= 0) return 0;
    if (!GetFileAttributesExW(p, GetFileExInfoStandard, &fa) || (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        fa.nFileSizeHigh) return 0;
    *size = fa.nFileSizeLow;
    return 1;
}

static int file_fnv(const WCHAR *dir, const char *name, uint64_t *out)
{
    WCHAR p[MAX_PATH];
    FILE *f = NULL;
    static unsigned char buf[1 << 16];
    uint64_t h = 0xCBF29CE484222325ull;
    size_t r;
    if (_snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%s\\%S", dir, name) <= 0 || _wfopen_s(&f, p, L"rb") || !f) return 0;
    while ((r = fread(buf, 1, sizeof buf, f)) > 0)
        for (size_t k = 0; k < r; k++) h = (h ^ buf[k]) * 0x100000001B3ull;
    fclose(f);
    *out = h;
    return 1;
}

const char *doa3pp_installed(void)
{
    static uint32_t s_xs = 0xFFFFFFFFu, s_as;
    static const char *s_ver;
    const WCHAR *d = xbox_path_3pp_dir();
    uint32_t xs, as;
    uint64_t h;
    int i;
    if (!file_size(d, "Default.xbe", &xs) || !file_size(d, "loadfile.afs", &as)) { s_xs = 0xFFFFFFFFu; return NULL; }
    if (xs == s_xs && as == s_as) return s_ver;   /* hashed already */
    s_xs = xs; s_as = as; s_ver = NULL;
    if (!file_fnv(d, "Default.xbe", &h)) return NULL;
    for (i = 0; i < N_RELEASES; i++)
        if (xs == k_releases[i].xbe_size && h == k_releases[i].xbe_fnv && as == k_releases[i].afs_size)
            s_ver = k_releases[i].version;
    return s_ver;
}

/* rollback.439: the certificate's title, and the version from the game's
 * own information text ("Dead or Alive 3++ v1.49" in .rdata) */
static void xbe_title_version(const unsigned char *d, uint32_t n, char *title, size_t tcap, char *ver, size_t vcap)
{
    uint32_t base, cert, i;
    title[0] = ver[0] = 0;
    if (!d || n < 0x200 || memcmp(d, "XBEH", 4)) return;
    memcpy(&base, d + 0x104, 4);
    memcpy(&cert, d + 0x118, 4);
    if (cert >= base && (uint64_t)cert - base + 0xC + 80 <= n) {
        const unsigned char *t = d + (cert - base) + 0xC;
        size_t k;
        for (k = 0; k < 40 && k + 1 < tcap && (t[2 * k] || t[2 * k + 1]); k++)
            title[k] = t[2 * k + 1] ? '?' : (char)t[2 * k];
        title[k] = 0;
    }
    for (i = 0; i + 20 < n; i++) {
        static const char k_tag[] = "Alive 3++ v";
        if (memcmp(d + i, k_tag, sizeof k_tag - 1) == 0) {
            size_t k = 0;
            const unsigned char *v = d + i + sizeof k_tag - 1;
            while (k + 1 < vcap && ((v[k] >= '0' && v[k] <= '9') || v[k] == '.')) { ver[k] = (char)v[k]; k++; }
            ver[k] = 0;
            if (k) return;
        }
    }
}

/* A Default.xbe that is no release we know: say which version it is.
 * rollback.439 (Matt): the version the disc has; rollback.440 (Matt): one
 * message, older or newer. 2.0.1.28: for the release archive too. */
static void unsupported(const unsigned char *xbe, uint32_t size, const char *not_3pp, char *err, size_t errlen)
{
    char title[64], ver[16];
    const char *latest = k_releases[N_RELEASES - 1].version;
    xbe_title_version(xbe, size, title, sizeof title, ver, sizeof ver);
    if (strcmp(title, "Dead or Alive 3++") != 0)
        _snprintf_s(err, errlen, _TRUNCATE, "%s", not_3pp);
    else if (!ver[0])
        _snprintf_s(err, errlen, _TRUNCATE, "The selected version of DEAD OR ALIVE 3++ is not the supported "
                    "version (%s).", latest);
    else
        _snprintf_s(err, errlen, _TRUNCATE, "The selected version of DEAD OR ALIVE 3++ (%s) is not the supported "
                    "version (%s).", ver, latest);
}

/* The 23 shared disc files (identical between JAPAN, EUROPE and 3++) must be in HDD\D. */
static int shared_installed(char *err, size_t errlen)
{
    int i;
    for (i = 0; i < N_SHARED; i++) {
        uint32_t have;
        if (!file_size(xbox_path_disc_dir(), k_shared[i], &have)) {
            if (err && errlen)
                _snprintf_s(err, errlen, _TRUNCATE, "The shared game files in HDD\\D are not fully installed (%s "
                            "is missing). Install the game from its disc first.", k_shared[i]);
            return 0;
        }
    }
    return 1;
}

static int region_installed_idx(int idx)
{
    static uint32_t s_xs[2] = { 0xFFFFFFFFu, 0xFFFFFFFFu }, s_as[2];
    static int s_ok[2];
    const WCHAR *d = (idx == 0) ? xbox_path_jp_dir() : xbox_path_eu_dir();
    uint32_t xs, as;
    uint64_t h;
    if (!file_size(d, "Default.xbe", &xs) || !file_size(d, "loadfile.afs", &as)) {
        s_xs[idx] = 0xFFFFFFFFu;
        return 0;
    }
    if (xs == s_xs[idx] && as == s_as[idx]) return s_ok[idx];
    s_xs[idx] = xs; s_as[idx] = as; s_ok[idx] = 0;
    if (xs == k_regions[idx].xbe_size && as == k_regions[idx].afs_size &&
        file_fnv(d, "Default.xbe", &h) && h == k_regions[idx].xbe_fnv)
        s_ok[idx] = 1;
    return s_ok[idx];
}

int doa3_japan_installed(void)  { return shared_installed(NULL, 0) && region_installed_idx(0); }
int doa3_europe_installed(void) { return shared_installed(NULL, 0) && region_installed_idx(1); }

int doa3_europe_runtime_supported(void)
{
    /* Both JAPAN and EUROPE are compiled into the single DOA3 executable. */
    return 1;
}

int doa3_version_installed(int v)
{
    if (v == DOA3_VERSION_JAPAN) return doa3_japan_installed();
    if (v == DOA3_VERSION_PAL)   return doa3_europe_installed();
    if (v == DOA3_VERSION_PLUS)  return doa3pp_installed() != NULL;
    return 0;
}

int doa3_region_install(int v, const WCHAR *image, XisoProgress *prog, char *err, size_t errlen)
{
    int idx = (v == DOA3_VERSION_PAL) ? 1 : (v == DOA3_VERSION_JAPAN) ? 0 : -1;
    XisoProbe probe[2 + N_SHARED];
    XisoWanted want[2];
    const WCHAR *dst;
    char title[64];
    int i;
    err[0] = 0;
    if (idx < 0) {
        _snprintf_s(err, errlen, _TRUNCATE, "Unknown game version.");
        return 0;
    }
    if (!shared_installed(err, errlen)) return 0;
    _snprintf_s(title, sizeof title, _TRUNCATE, "DEAD OR ALIVE 3 (%s)", k_regions[idx].region);
    memset(probe, 0, sizeof probe);
    probe[0].path = "Default.xbe";
    probe[0].hash = 1;
    probe[1].path = "loadfile.afs";
    for (i = 0; i < N_SHARED; i++) probe[2 + i].path = k_shared[i];
    if (!xiso_probe(image, probe, 2 + N_SHARED, title, err, errlen)) return 0;
    if (!probe[0].found) {
        _snprintf_s(err, errlen, _TRUNCATE, "This disc image has no Default.xbe, so it is not an Xbox game disc.");
        return 0;
    }
    if (probe[0].size != k_regions[idx].xbe_size || probe[0].fnv != k_regions[idx].xbe_fnv) {
        _snprintf_s(err, errlen, _TRUNCATE, "The selected disc is not the unmodified %s release.", title);
        return 0;
    }
    if (!probe[1].found || probe[1].size != k_regions[idx].afs_size) {
        _snprintf_s(err, errlen, _TRUNCATE, "This disc image's loadfile.afs is %s.",
                    probe[1].found ? "the wrong size" : "missing");
        return 0;
    }
    for (i = 0; i < N_SHARED; i++) {
        uint32_t have;
        if (!file_size(xbox_path_disc_dir(), k_shared[i], &have) ||
            !probe[2 + i].found || probe[2 + i].size != have) {
            _snprintf_s(err, errlen, _TRUNCATE, "This disc image's %s does not match the installed game files.",
                        k_shared[i]);
            return 0;
        }
    }
    dst = (idx == 0) ? xbox_path_jp_dir() : xbox_path_eu_dir();
    if (!CreateDirectoryW(dst, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        _snprintf_s(err, errlen, _TRUNCATE, "The folder for %s could not be made (error %lu).",
                    title, GetLastError());
        return 0;
    }
    want[0].path = "Default.xbe";  want[0].size = k_regions[idx].xbe_size; want[0].fnv = k_regions[idx].xbe_fnv;
    want[1].path = "loadfile.afs"; want[1].size = k_regions[idx].afs_size; want[1].fnv = k_regions[idx].afs_fnv;
    return xiso_import(image, want, 2, dst, title, prog, err, errlen);
}

int doa3_region_remove(int v, char *err, size_t errlen)
{
    static const char *const names[2] = { "Default.xbe", "loadfile.afs" };
    const WCHAR *d = (v == DOA3_VERSION_PAL) ? xbox_path_eu_dir() :
                     (v == DOA3_VERSION_JAPAN) ? xbox_path_jp_dir() : NULL;
    const char *folder = (v == DOA3_VERSION_PAL) ? "HDD\\D\\EU" : "HDD\\D\\JP";
    int i;
    err[0] = 0;
    if (!d) return 0;
    if (v == DOA3_VERSION_JAPAN && !doa3_europe_installed()) {
        _snprintf_s(err, errlen, _TRUNCATE, "Cannot remove DEAD OR ALIVE 3 (JAPAN) unless DEAD OR ALIVE 3 (EUROPE) is installed.");
        return 0;
    }
    if (v == DOA3_VERSION_PAL && !doa3_japan_installed()) {
        _snprintf_s(err, errlen, _TRUNCATE, "Cannot remove DEAD OR ALIVE 3 (EUROPE) unless DEAD OR ALIVE 3 (JAPAN) is installed.");
        return 0;
    }
    for (i = 0; i < 2; i++) {
        WCHAR p[MAX_PATH];
        DWORD le;
        _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%s\\%S", d, names[i]);
        SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileW(p)) continue;
        le = GetLastError();
        if (le == ERROR_FILE_NOT_FOUND || le == ERROR_PATH_NOT_FOUND) continue;
        if (le == ERROR_SHARING_VIOLATION || le == ERROR_LOCK_VIOLATION)
            _snprintf_s(err, errlen, _TRUNCATE, "%s in the game's %s folder is in use by another program. "
                        "Close it and try again.", names[i], folder);
        else
            _snprintf_s(err, errlen, _TRUNCATE, "%s could not be deleted (error %lu).", names[i], le);
        return 0;
    }
    RemoveDirectoryW(d);
    return 1;
}

/* 2.0.1.28 (Matt): install from the 3++ team's release archive (a RAR of
 * Default.xbe, loadfile.afs, costumes.afs and 3.1's mv_op.sfd). The release
 * is recognised by the CRC32 the archive lists for each file, before
 * anything is unpacked; the unpacked files are then checked as a disc's
 * are (size and FNV-1a 64). An unknown Default.xbe is unpacked into memory
 * only, to name its version. */
static int install_rar(const WCHAR *arc, XisoProgress *prog, char *err, size_t errlen)
{
    static const char kWhat[] = "DEAD OR ALIVE 3++";
    RarEntry list[64];
    const RarEntry *xbe, *afs, *cos;
    XisoWanted want[3];
    const WCHAR *d3pp = xbox_path_3pp_dir();
    char title[64];
    int n, i, rel = -1, nwant = 2;

    n = rar_list(arc, list, 64, kWhat, err, errlen);
    if (n < 0) return 0;
    if (n > 64) n = 64;
    xbe = rar_find(list, n, "Default.xbe");
    afs = rar_find(list, n, "loadfile.afs");
    cos = rar_find(list, n, PP3_COS_NAME);
    if (!xbe) {
        _snprintf_s(err, errlen, _TRUNCATE, "The selected archive has no Default.xbe, so it is not a DEAD OR ALIVE 3++ "
                    "release.");
        return 0;
    }
    for (i = 0; i < N_RELEASES; i++)
        if (xbe->size == k_releases[i].xbe_size && xbe->has_crc && xbe->crc == k_releases[i].xbe_crc) rel = i;
    if (rel < 0) {
        unsigned char *data = NULL;
        size_t size = 0;
        if (xbe->size > 64u * 1024 * 1024) {
            _snprintf_s(err, errlen, _TRUNCATE, "The selected archive is not a DEAD OR ALIVE 3++ release.");
            return 0;
        }
        if (!rar_read(arc, xbe->name, 64u * 1024 * 1024, &data, &size, kWhat, err, errlen)) return 0;
        unsupported(data, (uint32_t)size, "The selected archive is not a DEAD OR ALIVE 3++ release.", err, errlen);
        free(data);
        return 0;
    }
    if (!afs) {
        _snprintf_s(err, errlen, _TRUNCATE, "The selected archive has no loadfile.afs, so it is not a complete DEAD OR "
                    "ALIVE 3++ release.");
        return 0;
    }
    if (afs->size != k_releases[rel].afs_size || !afs->has_crc || afs->crc != k_releases[rel].afs_crc) {
        _snprintf_s(err, errlen, _TRUNCATE, "The selected archive's loadfile.afs is not the DEAD OR ALIVE 3++ %s file: it "
                    "is modified or a different version.", k_releases[rel].version);
        return 0;
    }
    if (!shared_installed(err, errlen)) return 0;
    if (!CreateDirectoryW(d3pp, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        _snprintf_s(err, errlen, _TRUNCATE, "The folder for DEAD OR ALIVE 3++ could not be made (error %lu).", GetLastError());
        return 0;
    }
    want[0].path = xbe->name; want[0].size = k_releases[rel].xbe_size; want[0].fnv = k_releases[rel].xbe_fnv;
    want[1].path = afs->name; want[1].size = k_releases[rel].afs_size; want[1].fnv = k_releases[rel].afs_fnv;
    /* its costumes too, as from a disc (rollback.474 / .481) */
    if (cos && cos->size == PP3_COS_SIZE && cos->has_crc && cos->crc == PP3_COS_CRC &&
        !doa3pp_costumes_imported() && !doa3pp_cos_in_use()) {
        want[2].path = cos->name; want[2].size = PP3_COS_SIZE; want[2].fnv = PP3_COS_FNV;
        nwant = 3;
    }
    _snprintf_s(title, sizeof title, _TRUNCATE, "DEAD OR ALIVE 3++ %s", k_releases[rel].version);
    return rar_import(arc, want, nwant, d3pp, title, prog, err, errlen);
}

int doa3pp_install(const WCHAR *image, XisoProgress *prog, char *err, size_t errlen)
{
    XisoProbe probe[2 + N_SHARED];   /* rollback.474: + costumes.afs */
    XisoWanted want[3];
    int nwant = 2;
    const WCHAR *d31 = xbox_path_disc_dir(), *d3pp = xbox_path_3pp_dir();
    char title[64];
    int i, rel = -1;

    err[0] = 0;
    if (rar_is_archive(image)) return install_rar(image, prog, err, errlen);   /* 2.0.1.28 */
    memset(probe, 0, sizeof probe);
    probe[0].path = "Default.xbe";
    probe[0].hash = 2;   /* rollback.439: its bytes too, for the title and version */
    for (i = 0; i < N_SHARED; i++) probe[1 + i].path = k_shared[i];
    probe[1 + N_SHARED].path = PP3_COS_NAME;
    if (!xiso_probe(image, probe, 2 + N_SHARED, "DEAD OR ALIVE 3++", err, errlen)) return 0;
    if (!probe[0].found) {
        _snprintf_s(err, errlen, _TRUNCATE, "This disc image has no Default.xbe, so it is not an Xbox game disc.");
        return 0;
    }
    for (i = 0; i < N_RELEASES; i++)
        if (probe[0].size == k_releases[i].xbe_size && probe[0].fnv == k_releases[i].xbe_fnv) rel = i;
    if (rel < 0) {
        unsupported(probe[0].data, probe[0].size, "The selected disc is not a DEAD OR ALIVE 3++ disc.", err, errlen);
        free(probe[0].data);
        return 0;
    }
    free(probe[0].data);
    /* the rest of the disc must be the installed 3.1's */
    for (i = 0; i < N_SHARED; i++) {
        uint32_t have;
        if (!file_size(d31, k_shared[i], &have)) {
            _snprintf_s(err, errlen, _TRUNCATE, "The DEAD OR ALIVE 3 (JAPAN) files are not fully installed (%s "
                        "is missing). Install the game from its disc first.", k_shared[i]);
            return 0;
        }
        if (!probe[1 + i].found || probe[1 + i].size != have) {
            _snprintf_s(err, errlen, _TRUNCATE, "This disc image's %s is not the DEAD OR ALIVE 3 (JAPAN) file, "
                        "so it is not a valid DEAD OR ALIVE 3++ disc.", k_shared[i]);
            return 0;
        }
    }
    if (!CreateDirectoryW(d3pp, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        _snprintf_s(err, errlen, _TRUNCATE, "The folder for DEAD OR ALIVE 3++ could not be made (error %lu).", GetLastError());
        return 0;
    }
    want[0].path = "Default.xbe";  want[0].size = k_releases[rel].xbe_size; want[0].fnv = k_releases[rel].xbe_fnv;
    want[1].path = "loadfile.afs"; want[1].size = k_releases[rel].afs_size; want[1].fnv = k_releases[rel].afs_fnv;
    /* rollback.474: its costumes too. rollback.481 (Matt: reinstalling 3++
     * failed with "permission ... denied"): not when they are already
     * imported, or open this session (the game holds the archive while it
     * runs, so it cannot be replaced) */
    if (probe[1 + N_SHARED].found && probe[1 + N_SHARED].size == PP3_COS_SIZE &&
        !doa3pp_costumes_imported() && !doa3pp_cos_in_use()) {
        want[2].path = PP3_COS_NAME; want[2].size = PP3_COS_SIZE; want[2].fnv = PP3_COS_FNV;
        nwant = 3;
    }
    _snprintf_s(title, sizeof title, _TRUNCATE, "DEAD OR ALIVE 3++ %s", k_releases[rel].version);
    return xiso_import(image, want, nwant, d3pp, title, prog, err, errlen);
}

int doa3pp_remove(char *err, size_t errlen)
{
    static const char *const names[2] = { "Default.xbe", "loadfile.afs" };   /* rollback.475: the costumes stay (3.1 uses them too) */
    const WCHAR *d = xbox_path_3pp_dir();
    int i;
    err[0] = 0;
    for (i = 0; i < 2; i++) {
        WCHAR p[MAX_PATH];
        DWORD le;
        _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%s\\%S", d, names[i]);
        SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileW(p)) continue;
        le = GetLastError();
        if (le == ERROR_FILE_NOT_FOUND || le == ERROR_PATH_NOT_FOUND) continue;
        if (le == ERROR_SHARING_VIOLATION || le == ERROR_LOCK_VIOLATION)
            _snprintf_s(err, errlen, _TRUNCATE, "%s in the game's HDD\\D\\PP folder is in use by another program. "
                        "Close it and try again.", names[i]);
        else
            _snprintf_s(err, errlen, _TRUNCATE, "%s could not be deleted (error %lu).", names[i], le);
        return 0;
    }
    RemoveDirectoryW(d);   /* only if nothing else is in it */
    return 1;
}

/* ── rollback.441: the version to run ─────────────────────────────────── */
const char *doa3_settings_ini_path(void);
void xbox_path_set_version(uint32_t title_id, const WCHAR *overlay_dir);

int g_doa3_plus;
static int s_running = DOA3_VERSION_JAPAN, s_forced, s_home = -1;
/* rollback.445: the version the player started with (--home-version, kept
 * through netplay restarts), to return to after a session in another one */
int doa3_version_home(void) { return s_home >= 0 ? s_home : s_running; }

int doa3_version_parse(const char *n)
{
    if (!n) return -1;
    if (!_stricmp(n, "japan") || !_stricmp(n, "jpn") || !strcmp(n, "3.1")) return DOA3_VERSION_JAPAN;
    if (!_stricmp(n, "pal") || !_stricmp(n, "europe") || !_stricmp(n, "eur") || !strcmp(n, "3.2")) return DOA3_VERSION_PAL;
    if (!_stricmp(n, "plus") || !strcmp(n, "3++")) return DOA3_VERSION_PLUS;
    return -1;
}
const char *doa3_version_name(int v)
{
    return v == DOA3_VERSION_PLUS ? "plus" : v == DOA3_VERSION_PAL ? "pal" : "japan";
}
const char *doa3_version_title(int v)
{
    return v == DOA3_VERSION_PLUS ? "DEAD OR ALIVE 3++" : v == DOA3_VERSION_PAL ? "DEAD OR ALIVE 3 (EUROPE)" :
           "DEAD OR ALIVE 3 (JAPAN)";
}
int doa3_version_running(void) { return s_running; }
int doa3_version_forced(void) { return s_forced; }
int doa3_version_setting(void)
{
    char v[32];
    int r;
    GetPrivateProfileStringA("Game", "Version", "japan", v, sizeof v, doa3_settings_ini_path());
    r = doa3_version_parse(v);
    return r < 0 ? DOA3_VERSION_JAPAN : r;
}
void doa3_version_set_setting(int v)
{
    WritePrivateProfileStringA("Game", "Version", doa3_version_name(v), doa3_settings_ini_path());
}

/* --version=<name> (or --version <name>) on the command line, or -1 */
static int version_arg_named(const wchar_t *key, char *raw, size_t cap)
{
    const wchar_t *c = GetCommandLineW(), *p = c;
    size_t kl = wcslen(key);
    raw[0] = 0;
    while ((p = wcsstr(p, key)) != NULL) {
        const wchar_t *v = p + kl;
        size_t k = 0;
        if (p > c && p[-1] != L' ' && p[-1] != L'\t' && p[-1] != L'"') { p = v; continue; }
        if (*v != L'=' && *v != L' ') { p = v; continue; }   /* --version vs --version-x */
        v++;
        while (*v == L' ') v++;
        while (*v && *v != L' ' && *v != L'"' && k + 1 < cap) raw[k++] = (char)*v++;
        raw[k] = 0;
        return doa3_version_parse(raw);
    }
    return -1;
}
static int version_arg(char *raw, size_t cap) { return version_arg_named(L"--version", raw, cap); }

const char *doa3_version_boot(void)
{
    char raw[32], msg[300];
    int want = version_arg(raw, sizeof raw);
    {   char h[32]; s_home = version_arg_named(L"--home-version", h, sizeof h); }
    s_forced = want >= 0;
    {   /* rollback.451: the game's own restarts name the version too; --version-lock
         * says whether the player's own launch option set it (1) or the setting did (0) */
        const wchar_t *k = wcsstr(GetCommandLineW(), L"--version-lock=");
        if (k) s_forced = want >= 0 && k[15] == L'1';
    }
    if (raw[0] && want < 0) {
        _snprintf_s(msg, sizeof msg, _TRUNCATE, "The launch option --version=%s names no game version this game "
                    "knows (japan, europe or plus). Starting the installed default.", raw);
        MessageBoxA(NULL, msg, DOA3_GAME_TITLE, MB_OK | MB_ICONWARNING);
    }
    if (want < 0) want = doa3_version_setting();
    {
        static char s_xbe[MAX_PATH];
        if (want == DOA3_VERSION_PLUS) {
            if (doa3pp_installed()) {
                WideCharToMultiByte(CP_ACP, 0, xbox_path_3pp_dir(), -1, s_xbe, MAX_PATH, NULL, NULL);
                strcat_s(s_xbe, MAX_PATH, "\\Default.xbe");
                s_running = DOA3_VERSION_PLUS;
                g_doa3_plus = 1;
                xbox_path_set_version(0x54430000u, xbox_path_3pp_dir());   /* 3++'s own title ID: its own saves */
                fprintf(stderr, "[VERSION] DEAD OR ALIVE 3++ %s (%s)\n", doa3pp_installed(), s_forced ? "launch option" : "setting");
                fflush(stderr);
                return s_xbe;
            }
            if (s_forced)
                MessageBoxA(NULL, "DEAD OR ALIVE 3++ is not installed, or its files failed their check.\n\n"
                            "Install it under GAME > DEAD OR ALIVE 3++.",
                            DOA3_GAME_TITLE, MB_OK | MB_ICONWARNING);
            else
                doa3_version_set_setting(doa3_japan_installed() ? DOA3_VERSION_JAPAN : DOA3_VERSION_PAL);
            fprintf(stderr, "[VERSION] DEAD OR ALIVE 3++ asked for but not installed\n");
        } else if (want == DOA3_VERSION_PAL) {
            if (doa3_europe_installed() && doa3_europe_runtime_supported()) {
                WideCharToMultiByte(CP_ACP, 0, xbox_path_eu_dir(), -1, s_xbe, MAX_PATH, NULL, NULL);
                strcat_s(s_xbe, MAX_PATH, "\\Default.xbe");
                s_running = DOA3_VERSION_PAL;
                g_doa3_plus = 0;
                xbox_path_set_version(0x4D53002Du, xbox_path_eu_dir());   /* EUROPE title ID: its own saves */
                fprintf(stderr, "[VERSION] DEAD OR ALIVE 3 (EUROPE) (%s)\n", s_forced ? "launch option" : "setting");
                fflush(stderr);
                return s_xbe;
            }
            if (s_forced || !doa3_japan_installed())
                MessageBoxA(NULL,
                            "DEAD OR ALIVE 3 (EUROPE) is not installed, or its files failed their check.\n\n"
                            "Install it under GAME > Game version.",
                            DOA3_GAME_TITLE, MB_OK | MB_ICONWARNING);
            else
                doa3_version_set_setting(DOA3_VERSION_JAPAN);
            fprintf(stderr, "[VERSION] EUROPE asked for but not installed\n");
        }
        /* Default / fallback: JAPAN if installed, else 3++, else EUROPE */
        if (doa3_japan_installed()) {
            WideCharToMultiByte(CP_ACP, 0, xbox_path_jp_dir(), -1, s_xbe, MAX_PATH, NULL, NULL);
            strcat_s(s_xbe, MAX_PATH, "\\Default.xbe");
            s_running = DOA3_VERSION_JAPAN;
            g_doa3_plus = 0;
            xbox_path_set_version(0x54430001u, xbox_path_jp_dir());
            fprintf(stderr, "[VERSION] DEAD OR ALIVE 3 (JAPAN)\n");
            fflush(stderr);
            return s_xbe;
        }
        if (doa3pp_installed()) {
            WideCharToMultiByte(CP_ACP, 0, xbox_path_3pp_dir(), -1, s_xbe, MAX_PATH, NULL, NULL);
            strcat_s(s_xbe, MAX_PATH, "\\Default.xbe");
            s_running = DOA3_VERSION_PLUS;
            g_doa3_plus = 1;
            xbox_path_set_version(0x54430000u, xbox_path_3pp_dir());
            fprintf(stderr, "[VERSION] DEAD OR ALIVE 3++ %s (fallback)\n", doa3pp_installed());
            fflush(stderr);
            return s_xbe;
        }
        WideCharToMultiByte(CP_ACP, 0, xbox_path_eu_dir(), -1, s_xbe, MAX_PATH, NULL, NULL);
        strcat_s(s_xbe, MAX_PATH, "\\Default.xbe");
        s_running = DOA3_VERSION_PAL;
        g_doa3_plus = 0;
        xbox_path_set_version(0x4D53002Du, xbox_path_eu_dir());
        fprintf(stderr, "[VERSION] DEAD OR ALIVE 3 (EUROPE) (fallback)\n");
        fflush(stderr);
        return s_xbe;
    }
}
