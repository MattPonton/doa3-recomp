/*
 * kernel_path.c - Xbox→Windows Path Translation
 *
 * The console's drives live in an "HDD" folder next to the exe, one folder
 * per partition, the way Cxbx-Reloaded lays out its emulated hard disk:
 *
 *   HDD\D\                       D:, \Device\CdRom0   the ripped disc (XISO)
 *   HDD\C\                       C:, Partition2        system
 *   HDD\E\                       E:, Partition1        data
 *   HDD\E\TDATA\<title id>\       T:                   title data
 *   HDD\E\UDATA\<title id>\       U:                   saved games
 *   HDD\X\  HDD\Y\  HDD\Z\          X: Y: Z:, Partition3-5  cache partitions (never created)
 *   HDD\F\  HDD\G\                 F: G:, Partition6-7   extended partitions
 *
 * <title id> is the XBE's (DOA3_TITLE_ID), lower-case hex, so a save from a
 * real console or from Cxbx-R can be dropped straight into UDATA. The game
 * maps its cache drive Z: itself; on the console its first-boot install
 * copies the archives there. This build reads them from the disc instead
 * (direct_afs), so the cache folders are never made.
 *
 * rollback.67, the netplay profile (DOA3_NETPLAY_PROFILE=1, later set by a
 * netplay session): E: (and T:, U: inside it) is HDD\NETPLAY instead of
 * HDD\E, emptied at every boot, so both players start from no save and no
 * storage costumes, and the game opens the same files on both sides (even
 * the number of files it opens ends up in guest memory). HDD\E is never
 * read or written in that mode.
 */

#include "kernel.h"
#include <stdio.h>
#include <string.h>
#include <wctype.h>
#include <stdlib.h>

/* Base directories - set at init */
static WCHAR s_game_dir[MAX_PATH];    /* D: (the disc) */
static WCHAR s_hdd_dir[MAX_PATH];     /* HDD root: one folder per partition */
static WCHAR s_e_dir[MAX_PATH];       /* E: -- HDD\E, or HDD\NETPLAY (rollback.67) */
static int   s_netplay_profile;
static BOOL  s_initialized = FALSE;
static volatile LONG s_title_redirect = 0;   /* see xbox_path_set_title_redirect */

static void copy_dir_files(const WCHAR *from, const WCHAR *to)
{
    WCHAR pat[MAX_PATH], src[MAX_PATH], dst[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE h;
    CreateDirectoryW(to, NULL);
    swprintf_s(pat, MAX_PATH, L"%s\\*", from);
    h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        swprintf_s(src, MAX_PATH, L"%s\\%s", from, fd.cFileName);
        swprintf_s(dst, MAX_PATH, L"%s\\%s", to, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) copy_dir_files(src, dst);
        else CopyFileW(src, dst, FALSE);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

/* rollback.441: the running game version's title ID (DOA3++: 0x54430000,
 * its own saves) and its own files' folder over HDD\\D (DOA3++: HDD\\D_3PP) */
static uint32_t s_title_id = 0x54430001u;
static WCHAR s_overlay[MAX_PATH];
void xbox_path_set_version(uint32_t title_id, const WCHAR *overlay_dir)
{
    s_title_id = title_id ? title_id : DOA3_TITLE_ID;
    if (overlay_dir && overlay_dir[0]) wcscpy_s(s_overlay, MAX_PATH, overlay_dir);
    else s_overlay[0] = 0;
}
uint32_t xbox_path_title_id(void) { return s_title_id; }

static void tdata_dir(WCHAR *out, int netplay)
{
    swprintf_s(out, MAX_PATH, L"%s\\TDATA\\%08x%s", s_e_dir,
               (unsigned)s_title_id, netplay ? L"_netplay" : L"");
}

/* Create every directory along `dir` (absolute path). */
static void make_dirs(const WCHAR *dir)
{
    WCHAR tmp[MAX_PATH];
    size_t i, n;
    wcscpy_s(tmp, MAX_PATH, dir);
    n = wcslen(tmp);
    for (i = 3; i < n; i++) {
        if (tmp[i] == L'\\') {
            tmp[i] = 0;
            CreateDirectoryW(tmp, NULL);
            tmp[i] = L'\\';
        }
    }
    CreateDirectoryW(tmp, NULL);
}

int xbox_path_netplay_profile(void)
{
    if (!s_initialized) xbox_path_init(NULL, NULL);
    return s_netplay_profile;
}

/* rollback.67: deletes everything inside HDD\NETPLAY (never the folder's
 * parent): only a path that is <HDD root>\NETPLAY or below it, links are
 * removed as links and never followed. */
static void empty_netplay_dir(const WCHAR *dir, int depth)
{
    WCHAR root[MAX_PATH], pat[MAX_PATH], path[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE h;
    size_t n;
    swprintf_s(root, MAX_PATH, L"%s\\NETPLAY", s_hdd_dir);
    n = wcslen(root);
    if (depth > 16 || _wcsnicmp(dir, root, n) != 0 || (dir[n] != 0 && dir[n] != L'\\') ||
        wcsstr(dir + n, L"..")) return;
    swprintf_s(pat, MAX_PATH, L"%s\\*", dir);
    h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        swprintf_s(path, MAX_PATH, L"%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                empty_netplay_dir(path, depth + 1);
            RemoveDirectoryW(path);
        } else {
            SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(path);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

void xbox_path_set_title_redirect(int on)
{
    if (!s_initialized)
        xbox_path_init(NULL, NULL);
    if (on) {
        WCHAR real_dir[MAX_PATH], copy_dir[MAX_PATH];
        tdata_dir(real_dir, 0);
        tdata_dir(copy_dir, 1);
        make_dirs(real_dir);
        copy_dir_files(real_dir, copy_dir);
    }
    InterlockedExchange(&s_title_redirect, on ? 1 : 0);
    xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "TitleData redirect %s", on ? "ON" : "OFF");
}

int xbox_path_title_redirect_on(void)
{
    return s_title_redirect != 0;
}

/* Small FNV-1a 64 helper used only during one-time legacy layout migration
 * to detect whether an existing HDD\D\Default.xbe is EUROPE or JAPAN. */
static uint64_t path_file_fnv64(const WCHAR *path)
{
    FILE *f = NULL;
    unsigned char buf[1 << 16];
    uint64_t h = 0xCBF29CE484222325ull;
    size_t r;
    if (_wfopen_s(&f, path, L"rb") || !f) return 0;
    while ((r = fread(buf, 1, sizeof buf, f)) > 0)
        for (size_t k = 0; k < r; k++) h = (h ^ buf[k]) * 0x100000001B3ull;
    fclose(f);
    return h;
}

static void move_dir_contents(const WCHAR *from, const WCHAR *to)
{
    WCHAR pat[MAX_PATH], src[MAX_PATH], dst[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE h;
    make_dirs(to);
    swprintf_s(pat, MAX_PATH, L"%s\\*", from);
    h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        swprintf_s(src, MAX_PATH, L"%s\\%s", from, fd.cFileName);
        swprintf_s(dst, MAX_PATH, L"%s\\%s", to, fd.cFileName);
        if (GetFileAttributesW(dst) != INVALID_FILE_ATTRIBUTES) continue;
        if (MoveFileExW(src, dst, 0))
            xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "migrated %ls -> %ls", src, dst);
        else
            xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "could not migrate %ls -> %ls (error %lu)",
                     src, dst, GetLastError());
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    RemoveDirectoryW(from);
}

/* One-time same-volume migration from the older HDD\D + HDD\D_3PP + HDD\D_2U
 * layout into HDD\D\{JP,EU,PP,2U} (shared 23 disc files stay in HDD\D). */
static void migrate_legacy_disc_layout(void)
{
    static LONG s_migrated;
    DWORD ga;
    if (InterlockedExchange(&s_migrated, 1)) return;
    ga = GetFileAttributesW(s_game_dir);
    if (ga == INVALID_FILE_ATTRIBUTES || !(ga & FILE_ATTRIBUTE_DIRECTORY)) return;

    /* 1) HDD\D_2U -> HDD\D\2U (and very old HDD\D\datahdd2.afs, datadvd.afs) */
    {
        WCHAR old2u[MAX_PATH], new2u[MAX_PATH];
        DWORD a;
        swprintf_s(old2u, MAX_PATH, L"%s\\D_2U", s_hdd_dir);
        swprintf_s(new2u, MAX_PATH, L"%s\\2U", s_game_dir);
        a = GetFileAttributesW(old2u);
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) {
            if (GetFileAttributesW(new2u) == INVALID_FILE_ATTRIBUTES) {
                if (MoveFileW(old2u, new2u))
                    xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "migrated %ls -> %ls", old2u, new2u);
                else
                    move_dir_contents(old2u, new2u);
            } else {
                move_dir_contents(old2u, new2u);
            }
        }
        {
            static const WCHAR *const k[2] = { L"datahdd2.afs", L"datadvd.afs" };
            for (int i = 0; i < 2; i++) {
                WCHAR from[MAX_PATH], to[MAX_PATH];
                swprintf_s(from, MAX_PATH, L"%s\\%s", s_game_dir, k[i]);
                swprintf_s(to, MAX_PATH, L"%s\\%s", new2u, k[i]);
                if (GetFileAttributesW(from) == INVALID_FILE_ATTRIBUTES ||
                    GetFileAttributesW(to) != INVALID_FILE_ATTRIBUTES)
                    continue;
                make_dirs(new2u);
                if (MoveFileExW(from, to, 0))
                    xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "migrated %ls -> %ls", from, to);
            }
        }
    }

    /* 2) HDD\D_3PP -> HDD\D\PP */
    {
        WCHAR old3pp[MAX_PATH], new3pp[MAX_PATH];
        DWORD a;
        swprintf_s(old3pp, MAX_PATH, L"%s\\D_3PP", s_hdd_dir);
        swprintf_s(new3pp, MAX_PATH, L"%s\\PP", s_game_dir);
        a = GetFileAttributesW(old3pp);
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) {
            if (GetFileAttributesW(new3pp) == INVALID_FILE_ATTRIBUTES) {
                if (MoveFileW(old3pp, new3pp))
                    xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "migrated %ls -> %ls", old3pp, new3pp);
                else
                    move_dir_contents(old3pp, new3pp);
            } else {
                move_dir_contents(old3pp, new3pp);
            }
        }
    }

    /* 3) Root HDD\D\Default.xbe + loadfile.afs -> HDD\D\JP (or HDD\D\EU) */
    {
        WCHAR root_xbe[MAX_PATH], root_afs[MAX_PATH], dst_dir[MAX_PATH], dst_xbe[MAX_PATH], dst_afs[MAX_PATH];
        DWORD ax = INVALID_FILE_ATTRIBUTES;
        swprintf_s(root_xbe, MAX_PATH, L"%s\\Default.xbe", s_game_dir);
        ax = GetFileAttributesW(root_xbe);
        if (ax != INVALID_FILE_ATTRIBUTES && !(ax & FILE_ATTRIBUTE_DIRECTORY)) {
            /* EUROPE Default.xbe FNV-1a 64 = 0x7611143500851317; otherwise JAPAN */
            uint64_t fnv = path_file_fnv64(root_xbe);
            const WCHAR *sub = (fnv == 0x7611143500851317ull) ? L"EU" : L"JP";
            swprintf_s(dst_dir, MAX_PATH, L"%s\\%s", s_game_dir, sub);
            swprintf_s(dst_xbe, MAX_PATH, L"%s\\Default.xbe", dst_dir);
            swprintf_s(root_afs, MAX_PATH, L"%s\\loadfile.afs", s_game_dir);
            swprintf_s(dst_afs, MAX_PATH, L"%s\\loadfile.afs", dst_dir);
            make_dirs(dst_dir);
            if (GetFileAttributesW(dst_xbe) == INVALID_FILE_ATTRIBUTES) {
                if (MoveFileExW(root_xbe, dst_xbe, 0))
                    xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "migrated %ls -> %ls", root_xbe, dst_xbe);
                else
                    xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "could not migrate %ls -> %ls (error %lu)",
                             root_xbe, dst_xbe, GetLastError());
            }
            if (GetFileAttributesW(root_afs) != INVALID_FILE_ATTRIBUTES &&
                GetFileAttributesW(dst_afs) == INVALID_FILE_ATTRIBUTES) {
                if (MoveFileExW(root_afs, dst_afs, 0))
                    xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "migrated %ls -> %ls", root_afs, dst_afs);
                else
                    xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "could not migrate %ls -> %ls (error %lu)",
                             root_afs, dst_afs, GetLastError());
            }
        }
    }
}

/* The HDD root next to the exe, and the disc inside it. A pre-HDD install
 * (an "assets" folder next to the exe) is moved to HDD\D once: a rename on
 * the same volume, nothing is copied or deleted. */
const WCHAR *xbox_path_disc_dir(void)
{
    if (!s_initialized)
        xbox_path_init(NULL, NULL);
    return s_game_dir;
}

/* HDD\D\JP: JAPAN unique files (Default.xbe and loadfile.afs). */
const WCHAR *xbox_path_jp_dir(void)
{
    static WCHAR s_dir[MAX_PATH];
    if (!s_initialized)
        xbox_path_init(NULL, NULL);
    if (!s_dir[0]) swprintf_s(s_dir, MAX_PATH, L"%s\\JP", s_game_dir);
    return s_dir;
}

/* HDD\D\EU: EUROPE unique files (Default.xbe and loadfile.afs). */
const WCHAR *xbox_path_eu_dir(void)
{
    static WCHAR s_dir[MAX_PATH];
    if (!s_initialized)
        xbox_path_init(NULL, NULL);
    if (!s_dir[0]) swprintf_s(s_dir, MAX_PATH, L"%s\\EU", s_game_dir);
    return s_dir;
}

/* HDD\D\2U: DOA2 Ultimate add-on archives. */
const WCHAR *xbox_path_doa2u_dir(void)
{
    static WCHAR s_dir[MAX_PATH];
    if (!s_initialized)
        xbox_path_init(NULL, NULL);
    if (!s_dir[0]) swprintf_s(s_dir, MAX_PATH, L"%s\\2U", s_game_dir);
    return s_dir;
}

/* HDD\D\PP: DEAD OR ALIVE 3++ files (Default.xbe, loadfile.afs, costumes.afs). */
const WCHAR *xbox_path_3pp_dir(void)
{
    static WCHAR s_dir[MAX_PATH];
    if (!s_initialized)
        xbox_path_init(NULL, NULL);
    if (!s_dir[0]) swprintf_s(s_dir, MAX_PATH, L"%s\\PP", s_game_dir);
    return s_dir;
}

/* rollback.97: the disc as the netplay profile shows it.
 *
 * The game lists D:\ at boot and opens every file it finds there (the CRI
 * cache scanner), so the number of files in HDD\D ends up in guest memory:
 * each open takes the next guest file handle, and handle values sit in RAM
 * that the netplay hash compares. Two players whose HDD\D folders differ by a
 * single extra file (a backup copy of Default.xbe, a desktop.ini) desynced
 * during the legal text. In the netplay profile only the disc's own files are
 * listed, so anything else in HDD\D is invisible to the game. */
static const WCHAR *const s_disc_files[] = {
    L"bgm.afs", L"Default.xbe", L"dsstdfx.bin", L"loadfile.afs",
    L"mv_ay.sfd", L"mv_ba.sfd", L"mv_fa.sfd", L"mv_go.sfd", L"mv_gy.sfd",
    L"mv_hi.sfd", L"mv_kl.sfd", L"mv_km.sfd", L"mv_ko.sfd", L"mv_ks.sfd",
    L"mv_le.sfd", L"mv_lu.sfd", L"mv_ni.sfd", L"mv_op.sfd", L"mv_sa.sfd",
    L"mv_st.sfd", L"mv_su.sfd", L"mv_tn.sfd", L"ninja.aix", L"ninja.sfd",
    L"voice.afs",
};
#define DISC_FILES ((int)(sizeof s_disc_files / sizeof s_disc_files[0]))

static int disc_file_index(const WCHAR *name)
{
    int i;
    for (i = 0; i < DISC_FILES; i++)
        if (!_wcsicmp(name, s_disc_files[i])) return i;
    return -1;
}

/* The disc folder as GetFinalPathNameByHandleW spells it (no \\?\ prefix). */
static const WCHAR *disc_final_path(void)
{
    static WCHAR s_final[MAX_PATH];
    static int s_done;
    if (!s_done) {
        HANDLE h = CreateFileW(xbox_path_disc_dir(), FILE_READ_ATTRIBUTES,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                               OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        s_done = 1;
        if (h != INVALID_HANDLE_VALUE) {
            DWORD n = GetFinalPathNameByHandleW(h, s_final, MAX_PATH, FILE_NAME_NORMALIZED);
            CloseHandle(h);
            if (n == 0 || n >= MAX_PATH) s_final[0] = 0;
            else if (!wcsncmp(s_final, L"\\\\?\\", 4)) memmove(s_final, s_final + 4, (wcslen(s_final + 4) + 1) * sizeof(WCHAR));
        }
        {   size_t n = wcslen(s_final);
            if (n > 0 && s_final[n - 1] == L'\\') s_final[n - 1] = 0; }
    }
    return s_final;
}

static int same_dir(const WCHAR *dir, const WCHAR *d)
{
    size_t n = wcslen(d);
    if (!n || _wcsnicmp(dir, d, n) != 0) return 0;
    if (dir[n] == L'\\') n++;
    return dir[n] == 0;
}

int xbox_path_netplay_disc_root(const WCHAR *dir)
{
    if (!dir || !xbox_path_netplay_profile()) return 0;
    if (!wcsncmp(dir, L"\\\\?\\", 4)) dir += 4;
    return same_dir(dir, disc_final_path()) || same_dir(dir, xbox_path_disc_dir());
}

/* An open of <disc root>\<name> that the netplay profile refuses. */
int xbox_path_netplay_disc_open_hidden(const WCHAR *win_path)
{
    WCHAR dir[MAX_PATH];
    WCHAR *sep;
    if (!win_path || !xbox_path_netplay_profile()) return 0;
    wcscpy_s(dir, MAX_PATH, win_path);
    sep = wcsrchr(dir, L'\\');
    {
        WCHAR *fsep = wcsrchr(dir, L'/');
        if (fsep && (!sep || fsep > sep)) sep = fsep;
    }
    if (!sep || !sep[1]) return 0;
    *sep = 0;
    if (!xbox_path_netplay_disc_root(dir)) return 0;
    return xbox_path_disc_name_hidden(sep + 1);
}

/* A disc file's name as the disc spells it (the host folder's letter case
 * can differ between installs, and the name lands in guest memory). */
void xbox_path_disc_canonical_name(WCHAR *name, size_t cap)
{
    int i = name ? disc_file_index(name) : -1;
    if (i >= 0) wcscpy_s(name, cap, s_disc_files[i]);
}

int xbox_path_disc_name_hidden(const WCHAR *name)
{
    if (!name || disc_file_index(name) >= 0) return 0;
    {   static int s_logged;
        if (s_logged < 16) {
            s_logged++;
            xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "netplay: HDD\\D\\%S is not a disc file; the game does not see it", name);
        }
    }
    return 1;
}

/* rollback.441: a disc file's host path: the running version's own copy
 * (HDD\\D_3PP) when it has one, else HDD\\D's */
void xbox_path_disc_file(const WCHAR *name, WCHAR *out, size_t cap)
{
    if (s_overlay[0]) {
        swprintf_s(out, cap, L"%s\\%s", s_overlay, name);
        if (GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES) return;
    }
    swprintf_s(out, cap, L"%s\\%s", xbox_path_disc_dir(), name);
}
/* A disc root listing's entry with the version's own copy's size and times */
void xbox_path_disc_overlay_find(WIN32_FIND_DATAW *fd)
{
    WCHAR p[MAX_PATH];
    WIN32_FIND_DATAW o;
    HANDLE h;
    if (!s_overlay[0] || !fd) return;
    swprintf_s(p, MAX_PATH, L"%s\\%s", s_overlay, fd->cFileName);
    h = FindFirstFileW(p, &o);
    if (h == INVALID_HANDLE_VALUE) return;
    FindClose(h);
    fd->nFileSizeLow = o.nFileSizeLow; fd->nFileSizeHigh = o.nFileSizeHigh;
    fd->ftLastWriteTime = o.ftLastWriteTime; fd->ftCreationTime = o.ftCreationTime; fd->ftLastAccessTime = o.ftLastAccessTime;
}
int xbox_path_disc_is_root(const WCHAR *dir)
{
    if (!dir) return 0;
    if (!wcsncmp(dir, L"\\\\?\\", 4)) dir += 4;
    return same_dir(dir, disc_final_path()) || same_dir(dir, xbox_path_disc_dir());
}

/* The next disc file that exists, from index *next - 1 (0 = from the
 * start); *next becomes 1 + the following index. 0 when there is none. */
int xbox_path_disc_list_next(int *next, WIN32_FIND_DATAW *fd)
{
    int i = *next > 0 ? *next - 1 : 0;
    for (; i < DISC_FILES; i++) {
        WCHAR p[MAX_PATH];
        HANDLE h;
        xbox_path_disc_file(s_disc_files[i], p, MAX_PATH);   /* rollback.441 */
        h = FindFirstFileW(p, fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        FindClose(h);
        if (fd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        wcscpy_s(fd->cFileName, MAX_PATH, s_disc_files[i]);   /* the disc's spelling */
        fd->cAlternateFileName[0] = 0;
        *next = i + 2;
        return 1;
    }
    *next = DISC_FILES + 1;
    return 0;
}

/* rollback.99: the player's own save (HDD\\E), even in the netplay profile. */
void xbox_path_offline_save_for(uint32_t title_id, WCHAR *out, size_t cap)
{
    if (!s_initialized) xbox_path_init(NULL, NULL);
    swprintf_s(out, cap, L"%s\\E\\TDATA\\%08x\\DOA3SAVE.DAT", s_hdd_dir, (unsigned)title_id);
}

void xbox_path_offline_save(WCHAR *out, size_t cap)
{
    xbox_path_offline_save_for(s_title_id, out, cap);
}

uint32_t xbox_path_disc_fingerprint(void)
{
    return xbox_path_disc_fingerprint_for(s_overlay);
}

/* 2.0.1.42: the files a version would run with (overlay: its folder under
 * HDD\D, e.g. HDD\D\JP, HDD\D\EU, HDD\D\PP; NULL/"" defaults to JAPAN). */
uint32_t xbox_path_disc_fingerprint_for(const WCHAR *overlay)
{
    uint32_t h = 2166136261u;
    int i;
    if (!overlay || !overlay[0]) overlay = xbox_path_jp_dir();
    for (i = 0; i < DISC_FILES; i++) {
        WCHAR p[MAX_PATH];
        WIN32_FILE_ATTRIBUTE_DATA a;
        uint32_t v[2] = { 0xFFFFFFFFu, 0xFFFFFFFFu };      /* missing */
        int k;
        p[0] = 0;
        if (overlay && overlay[0]) {
            swprintf_s(p, MAX_PATH, L"%s\\%s", overlay, s_disc_files[i]);
            if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES) p[0] = 0;
        }
        if (!p[0]) swprintf_s(p, MAX_PATH, L"%s\\%s", xbox_path_disc_dir(), s_disc_files[i]);
        if (GetFileAttributesExW(p, GetFileExInfoStandard, &a) &&
            !(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            v[0] = a.nFileSizeLow; v[1] = a.nFileSizeHigh;
        }
        for (k = 0; k < 8; k++) {
            h ^= ((const uint8_t *)v)[k];
            h *= 16777619u;
        }
    }
    return h;
}

void xbox_path_init(const char* game_dir, const char* save_dir)
{
    WCHAR exe_dir[MAX_PATH];
    GetCurrentDirectoryW(MAX_PATH, exe_dir);         /* main() runs from the exe's folder */

    if (save_dir) MultiByteToWideChar(CP_UTF8, 0, save_dir, -1, s_hdd_dir, MAX_PATH);
    else          swprintf_s(s_hdd_dir, MAX_PATH, L"%s\\HDD", exe_dir);
    {   size_t len = wcslen(s_hdd_dir);
        if (len > 0 && s_hdd_dir[len - 1] == L'\\') s_hdd_dir[len - 1] = 0; }
    CreateDirectoryW(s_hdd_dir, NULL);

    if (game_dir) {
        MultiByteToWideChar(CP_UTF8, 0, game_dir, -1, s_game_dir, MAX_PATH);
    } else {
        WCHAR old_assets[MAX_PATH];
        swprintf_s(s_game_dir, MAX_PATH, L"%s\\D", s_hdd_dir);
        swprintf_s(old_assets, MAX_PATH, L"%s\\assets", exe_dir);
        if (GetFileAttributesW(s_game_dir) == INVALID_FILE_ATTRIBUTES &&
            (GetFileAttributesW(old_assets) & FILE_ATTRIBUTE_DIRECTORY) &&
            GetFileAttributesW(old_assets) != INVALID_FILE_ATTRIBUTES) {
            if (MoveFileW(old_assets, s_game_dir))
                xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "Moved %S to %S", old_assets, s_game_dir);
            else
                xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "Could not move %S to %S (error %lu)",
                         old_assets, s_game_dir, GetLastError());
        }
    }
    {   size_t len = wcslen(s_game_dir);
        if (len > 0 && s_game_dir[len - 1] == L'\\') s_game_dir[len - 1] = 0; }

    {   const char *e = getenv("DOA3_NETPLAY_PROFILE");
        s_netplay_profile = e && e[0] == '1';
    }
    if (s_netplay_profile) {
        /* rollback.93: netplay from boot gives each role its own folder
         * inside (DOA3_NETPLAY_SLOT), so two games on one PC never share
         * or empty each other's E: */
        const char *slot = getenv("DOA3_NETPLAY_SLOT");
        swprintf_s(s_e_dir, MAX_PATH, L"%s\\NETPLAY", s_hdd_dir);
        CreateDirectoryW(s_e_dir, NULL);
        if (slot && (!strcmp(slot, "HOST") || !strcmp(slot, "JOIN") || !strcmp(slot, "SPEC"))) {   /* rollback.218: SPEC */
            swprintf_s(s_e_dir, MAX_PATH, L"%s\\NETPLAY\\%S", s_hdd_dir, slot);
            CreateDirectoryW(s_e_dir, NULL);
        }
        empty_netplay_dir(s_e_dir, 0);
        xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "Netplay profile: E: is %S, emptied", s_e_dir);
    } else {
        swprintf_s(s_e_dir, MAX_PATH, L"%s\\E", s_hdd_dir);
    }
    s_initialized = TRUE;
    migrate_legacy_disc_layout();
    xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "Path init: disc=%S, hdd=%S", s_game_dir, s_hdd_dir);
}

/*
 * Helper: check if an ANSI string starts with a prefix (case-insensitive).
 * Returns the number of chars consumed from the prefix, or 0 if no match.
 */
static int match_prefix(const char* path, const char* prefix)
{
    int i = 0;
    while (prefix[i]) {
        if (tolower((unsigned char)path[i]) != tolower((unsigned char)prefix[i]))
            return 0;
        i++;
    }
    return i;
}

/* 1.0.2: is `win_path` one of the cache partitions (HDD\X, HDD\Y, HDD\Z)
 * or inside one? Those folders are never created; see xbox_translate_path. */
int xbox_path_is_cache_dir(const WCHAR *win_path)
{
    size_t n;
    if (!win_path) return 0;
    if (!s_initialized) xbox_path_init(NULL, NULL);
    n = wcslen(s_hdd_dir);
    if (_wcsnicmp(win_path, s_hdd_dir, n) != 0 || win_path[n] != L'\\') return 0;
    {
        WCHAR c = (WCHAR)towupper(win_path[n + 1]);
        WCHAR after = win_path[n + 2];
        return (c == L'X' || c == L'Y' || c == L'Z') && (after == 0 || after == L'\\');
    }
}

/* Host directory for an Xbox drive letter, or 0 if it is not one we map. */
static int drive_dir(char letter, WCHAR *out)
{
    letter = (char)toupper((unsigned char)letter);
    switch (letter) {
    case 'D': wcscpy_s(out, MAX_PATH, s_game_dir); return 1;
    case 'T': tdata_dir(out, s_title_redirect != 0); return 1;
    case 'U': swprintf_s(out, MAX_PATH, L"%s\\UDATA\\%08x", s_e_dir, (unsigned)s_title_id); return 1;
    case 'E': wcscpy_s(out, MAX_PATH, s_e_dir); return 1;
    /* 2026-12-20: HDD\\D_2U, DOA2 Ultimate's imported files, for the ADX
     * partitions of its bgm.afs / voice.afs (game/recomp/d2s_audio.c). DOA3
     * never names W:. */
    case 'W': wcscpy_s(out, MAX_PATH, xbox_path_doa2u_dir()); return 1;
    case 'C': case 'F': case 'G': case 'X': case 'Y': case 'Z':
        swprintf_s(out, MAX_PATH, L"%s\\%c", s_hdd_dir, letter); return 1;
    default: return 0;
    }
}

BOOL xbox_translate_path(const char* xbox_path, WCHAR* win_path_buf, DWORD buf_size)
{
    static const struct { const char *prefix; char drive; } devices[] = {
        { "\\Device\\CdRom0\\",             'D' },
        { "\\Device\\Harddisk0\\Partition1\\", 'E' },
        { "\\Device\\Harddisk0\\Partition2\\", 'C' },
        { "\\Device\\Harddisk0\\Partition3\\", 'X' },
        { "\\Device\\Harddisk0\\Partition4\\", 'Y' },
        { "\\Device\\Harddisk0\\Partition5\\", 'Z' },
        { "\\Device\\Harddisk0\\Partition6\\", 'F' },
        { "\\Device\\Harddisk0\\Partition7\\", 'G' },
    };
    const char* remainder = NULL;
    const char* p;
    WCHAR base[MAX_PATH];
    size_t k;

    if (!xbox_path || !win_path_buf || buf_size == 0)
        return FALSE;
    if (!s_initialized)
        xbox_path_init(NULL, NULL);

    for (k = 0; k < sizeof devices / sizeof devices[0]; k++) {
        int skip = match_prefix(xbox_path, devices[k].prefix);
        if (skip) {
            drive_dir(devices[k].drive, base);
            remainder = xbox_path + skip;
            goto translate;
        }
    }
    /* X:\ or the NT object-manager form \??\X:\ */
    p = xbox_path;
    if (match_prefix(p, "\\??\\")) p += 4;
    if (p[0] && p[1] == ':' && (p[2] == '\\' || p[2] == '/') && drive_dir(p[0], base)) {
        remainder = p + 3;
        goto translate;
    }

    /* Unrecognized path - try to use as-is by converting to wide */
    xbox_log(XBOX_LOG_WARN, XBOX_LOG_PATH, "Unrecognized Xbox path: %s", xbox_path);
    MultiByteToWideChar(CP_ACP, 0, xbox_path, -1, win_path_buf, buf_size);
    return TRUE;

translate:
    {
        WCHAR remainder_wide[MAX_PATH];
        {   /* name each Xbox prefix -> host folder once, so a game that reaches
             * the same partition through two spellings shows up in the log */
            static WCHAR s_seen[16][MAX_PATH]; static int s_nseen;
            int j, seen = 0;
            for (j = 0; j < s_nseen; j++) if (!wcscmp(s_seen[j], base)) { seen = 1; break; }
            if (!seen && s_nseen < 16) {
                wcscpy_s(s_seen[s_nseen++], MAX_PATH, base);
                xbox_log(XBOX_LOG_INFO, XBOX_LOG_PATH, "%.*s -> %S",
                         (int)(remainder - xbox_path), xbox_path, base);
            }
        }
        MultiByteToWideChar(CP_ACP, 0, remainder, -1, remainder_wide, MAX_PATH);
        for (WCHAR* q = remainder_wide; *q; q++)
            if (*q == L'/') *q = L'\\';
        swprintf_s(win_path_buf, buf_size, L"%s\\%s", base, remainder_wide);
        if (s_overlay[0] && wcscmp(base, s_game_dir) == 0) {   /* rollback.441: the version's own file */
            WCHAR ov[MAX_PATH];
            swprintf_s(ov, MAX_PATH, L"%s\\%s", s_overlay, remainder_wide);
            if (remainder_wide[0] && GetFileAttributesW(ov) != INVALID_FILE_ATTRIBUTES &&
                wcslen(ov) < buf_size) wcscpy_s(win_path_buf, buf_size, ov);
        }
        /* The writable partitions are created on first use; the disc is not.
         * 1.0.2: nor are the cache partitions (X: Y: Z:). The PC build reads
         * the archives straight from the disc (direct_afs) and never copies
         * anything to Z:, so an HDD\Z folder would only ever sit empty. The
         * CRI's cache scan of z:\ now finds no folder and reports every file
         * "not in cache", which is what it reported for the empty one. */
        if (wcscmp(base, s_game_dir) != 0 && !xbox_path_is_cache_dir(base))
            make_dirs(base);
        XBOX_TRACE(XBOX_LOG_PATH, "%s -> %S", xbox_path, win_path_buf);
        return TRUE;
    }
}
