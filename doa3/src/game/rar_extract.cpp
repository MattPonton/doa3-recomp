/*
 * rar_extract.cpp - reading files out of a RAR archive (2.0.1.28). See
 * rar_extract.h.
 *
 * UnRAR (third_party/unrar) is used through its unrar.dll interface, built
 * into a static library: each file is "tested" (RAR_TEST), which unpacks it
 * and checks its CRC without writing anything, and the unpacked bytes come
 * to us through the UCM_PROCESSDATA callback, so we choose where they go.
 *
 * UnRAR source code may be used in any software to handle RAR archives
 * without limitations free of charge, but cannot be used to develop RAR
 * (WinRAR) compatible archiver and to re-create RAR compression algorithm,
 * which is proprietary. Distribution of modified UnRAR source code in
 * separate form or as a part of other software is permitted, provided that
 * full text of this paragraph, starting from "UnRAR source code" words, is
 * included in license, or in documentation if license is not available, and
 * in source code comments of resulting package.
 */
#include "rar_extract.h"
#include "../../third_party/unrar/dll.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>

/* UnRAR keeps some state in globals (its error handler), so one archive is
 * read at a time. */
static SRWLOCK g_rar_lock = SRWLOCK_INIT;

namespace {

enum Why { WHY_NONE, WHY_CANCEL, WHY_WRITE, WHY_TOO_BIG, WHY_PASSWORD, WHY_VOLUME, WHY_MEMORY };

/* Where the unpacked bytes of the file being tested go. */
struct Sink {
    HANDLE out = INVALID_HANDLE_VALUE;   /* a file, or */
    unsigned char *mem = nullptr;        /* memory, mem_cap bytes */
    size_t mem_cap = 0;
    uint64_t got = 0;                    /* bytes so far */
    uint64_t fnv = 0xCBF29CE484222325ull;
    XisoProgress *prog = nullptr;
    Why why = WHY_NONE;
    DWORD le = 0;

    void begin(HANDLE h, unsigned char *m, size_t cap)
    {
        out = h; mem = m; mem_cap = cap; got = 0; fnv = 0xCBF29CE484222325ull; why = WHY_NONE; le = 0;
    }
};

int CALLBACK rar_callback(UINT msg, LPARAM user, LPARAM p1, LPARAM p2)
{
    Sink *s = (Sink *)user;
    switch (msg) {
    case UCM_PROCESSDATA: {
        const unsigned char *a = (const unsigned char *)p1;
        const size_t n = (size_t)p2;
        if (s->prog && s->prog->cancel) { s->why = WHY_CANCEL; return -1; }
        for (size_t k = 0; k < n; k++) s->fnv = (s->fnv ^ a[k]) * 0x100000001B3ull;
        if (s->out != INVALID_HANDLE_VALUE) {
            const unsigned char *p = a;
            size_t left = n;
            while (left) {
                DWORD chunk = left > (1u << 30) ? (1u << 30) : (DWORD)left, wrote = 0;
                if (!WriteFile(s->out, p, chunk, &wrote, NULL) || wrote != chunk) {
                    s->le = GetLastError();
                    s->why = WHY_WRITE;
                    return -1;
                }
                p += chunk;
                left -= chunk;
            }
        } else if (s->mem) {
            if (s->got + n > s->mem_cap) { s->why = WHY_TOO_BIG; return -1; }
            memcpy(s->mem + s->got, a, n);
        }
        s->got += n;
        if (s->prog) InterlockedExchangeAdd64(&s->prog->bytes_done, (LONG64)n);
        return 1;
    }
    case UCM_NEEDPASSWORD:
    case UCM_NEEDPASSWORDW:
        s->why = WHY_PASSWORD;
        return -1;
    case UCM_CHANGEVOLUME:
    case UCM_CHANGEVOLUMEW:
        if (p2 == RAR_VOL_ASK) { s->why = WHY_VOLUME; return -1; }   /* the next part is missing */
        return 1;
    case UCM_LARGEDICT:
        s->why = WHY_MEMORY;   /* a dictionary over UnRAR's default limit: refuse */
        return 0;
    }
    return 0;
}

int fail(char *err, size_t errlen, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, errlen, fmt, ap);
    va_end(ap);
    return 0;
}

/* An archive open for reading, the sink its callback writes into. */
struct RarArc {
    HANDLE h = NULL;
    unsigned flags = 0;
    Sink sink;
    RARHeaderDataEx *hd = nullptr;
    ~RarArc()
    {
        if (h) RARCloseArchive(h);
        free(hd);
    }
};

int open_arc(RarArc &a, const WCHAR *path, unsigned mode, const char *what, char *err, size_t errlen)
{
    RAROpenArchiveDataEx od;
    memset(&od, 0, sizeof od);
    od.ArcNameW = (wchar_t *)path;
    od.OpenMode = mode;
    od.Callback = rar_callback;
    od.UserData = (LPARAM)&a.sink;
    od.OpFlags = ROADOF_SHARED;
    a.hd = (RARHeaderDataEx *)calloc(1, sizeof *a.hd);
    if (!a.hd) return fail(err, errlen, "Not enough memory to read the selected archive.");
    a.h = RAROpenArchiveEx(&od);
    if (!a.h || od.OpenResult != ERAR_SUCCESS) {
        unsigned r = od.OpenResult;
        if (a.h) { RARCloseArchive(a.h); a.h = NULL; }
        switch (r) {
        case ERAR_EOPEN:
            return fail(err, errlen, "The selected file could not be opened. Check it is not in use by another program.");
        case ERAR_NO_MEMORY:
            return fail(err, errlen, "Not enough memory to read the selected archive.");
        case ERAR_MISSING_PASSWORD: case ERAR_BAD_PASSWORD:
            return fail(err, errlen, "The selected archive is password protected. Select the %s release archive.", what);
        case ERAR_EREAD:
            return fail(err, errlen, "The selected archive could not be read.");
        default:
            return fail(err, errlen, "The selected file is not a readable RAR archive, or it is damaged.");
        }
    }
    a.flags = od.Flags;
    if (od.Flags & ROADF_VOLUME)
        return fail(err, errlen, "The selected archive is one part of a multi-part archive, which is not supported. "
                                 "Select the %s release archive.", what);
    return 1;
}

void entry_name(const RARHeaderDataEx *hd, char *out, size_t cap)
{
    if (!WideCharToMultiByte(CP_UTF8, 0, hd->FileNameW, -1, out, (int)cap, NULL, NULL))
        _snprintf_s(out, cap, _TRUNCATE, "%s", hd->FileName);
    for (char *c = out; *c; c++) if (*c == '/') *c = '\\';
}

/* Why testing a file failed. */
int process_fail(const RarArc &a, int r, const char *name, const char *what, char *err, size_t errlen)
{
    switch (a.sink.why) {
    case WHY_CANCEL:   return fail(err, errlen, "The import was cancelled.");
    case WHY_TOO_BIG:  return fail(err, errlen, "The selected archive's %s is not the %s file.", name, what);
    case WHY_PASSWORD: return fail(err, errlen, "The selected archive is password protected. Select the %s release archive.", what);
    case WHY_VOLUME:   return fail(err, errlen, "The selected archive is one part of a multi-part archive, which is not supported.");
    case WHY_MEMORY:   return fail(err, errlen, "The selected archive needs more memory to unpack than this game allows, so it is "
                                                "not the %s release archive.", what);
    case WHY_WRITE: {
        const DWORD le = a.sink.le;
        if (le == ERROR_DISK_FULL || le == ERROR_HANDLE_DISK_FULL)
            return fail(err, errlen, "Storage ran out of free space while importing. Free some space and try again.");
        if (le == ERROR_ACCESS_DENIED)
            return fail(err, errlen, "The files could not be saved: permission to write in the game's folder was denied.");
        return fail(err, errlen, "The files could not be saved (%s, error %lu).", name, le);
    }
    default: break;
    }
    switch (r) {
    case ERAR_BAD_DATA:
        return fail(err, errlen, "The selected archive is damaged: %s failed its check. Download it again.", name);
    case ERAR_EREAD:
        return fail(err, errlen, "The selected archive could not be read: the drive it is on reported an error or "
                                 "was disconnected.");
    case ERAR_NO_MEMORY:
        return fail(err, errlen, "Not enough memory to unpack %s.", name);
    case ERAR_MISSING_PASSWORD: case ERAR_BAD_PASSWORD:
        return fail(err, errlen, "The selected archive is password protected. Select the %s release archive.", what);
    default:
        return fail(err, errlen, "%s could not be unpacked from the selected archive (error %d).", name, r);
    }
}

int name_match(const char *entry, const char *want)
{
    const char *leaf;
    if (!_stricmp(entry, want)) return 1;
    if (strchr(want, '\\')) return 0;
    leaf = strrchr(entry, '\\');
    return leaf && !_stricmp(leaf + 1, want);
}

}   /* namespace */

extern "C" int rar_is_archive(const WCHAR *path)
{
    static const unsigned char k_sig[6] = { 'R', 'a', 'r', '!', 0x1A, 0x07 };
    unsigned char b[6] = { 0 };
    DWORD got = 0;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    ReadFile(h, b, sizeof b, &got, NULL);
    CloseHandle(h);
    return got == sizeof b && !memcmp(b, k_sig, sizeof b);
}

extern "C" const RarEntry *rar_find(const RarEntry *e, int n, const char *name)
{
    for (int i = 0; i < n; i++)
        if (name_match(e[i].name, name)) return &e[i];
    return NULL;
}

extern "C" int rar_list(const WCHAR *arc, RarEntry *e, int max, const char *what, char *err, size_t errlen)
{
    int n = -1, r;
    err[0] = 0;
    AcquireSRWLockExclusive(&g_rar_lock);
    {
        RarArc a;
        if (open_arc(a, arc, RAR_OM_LIST, what, err, errlen)) {
            n = 0;
            while ((r = RARReadHeaderEx(a.h, a.hd)) == ERAR_SUCCESS) {
                if (!(a.hd->Flags & RHDF_DIRECTORY)) {
                    if (n < max) {
                        RarEntry *o = &e[n];
                        entry_name(a.hd, o->name, sizeof o->name);
                        o->size = (unsigned long long)a.hd->UnpSize | ((unsigned long long)a.hd->UnpSizeHigh << 32);
                        o->has_crc = a.hd->HashType == RAR_HASH_CRC32 || a.hd->HashType == RAR_HASH_NONE;
                        o->crc = o->has_crc ? a.hd->FileCRC : 0;
                    }
                    n++;
                }
                if ((r = RARProcessFileW(a.h, RAR_SKIP, NULL, NULL)) != ERAR_SUCCESS) break;
            }
            if (r == ERAR_MISSING_PASSWORD || r == ERAR_BAD_PASSWORD || a.sink.why == WHY_PASSWORD) {
                fail(err, errlen, "The selected archive is password protected. Select the %s release archive.", what);
                n = -1;
            } else if (r != ERAR_END_ARCHIVE) {
                fail(err, errlen, "The selected archive is damaged (error %d). Download it again.", r);
                n = -1;
            }
        }
    }
    ReleaseSRWLockExclusive(&g_rar_lock);
    return n;
}

extern "C" int rar_read(const WCHAR *arc, const char *name, size_t max, unsigned char **data, size_t *size,
                        const char *what, char *err, size_t errlen)
{
    int ok = 0, r;
    err[0] = 0;
    *data = NULL;
    *size = 0;
    AcquireSRWLockExclusive(&g_rar_lock);
    {
        RarArc a;
        if (open_arc(a, arc, RAR_OM_EXTRACT, what, err, errlen)) {
            int found = 0;
            while ((r = RARReadHeaderEx(a.h, a.hd)) == ERAR_SUCCESS) {
                char nm[MAX_PATH];
                entry_name(a.hd, nm, sizeof nm);
                if (!found && !(a.hd->Flags & RHDF_DIRECTORY) && name_match(nm, name)) {
                    const unsigned long long sz = (unsigned long long)a.hd->UnpSize |
                                                  ((unsigned long long)a.hd->UnpSizeHigh << 32);
                    unsigned char *buf;
                    found = 1;
                    if (sz > max) { fail(err, errlen, "The selected archive's %s is not the %s file.", name, what); break; }
                    buf = (unsigned char *)malloc(sz ? (size_t)sz : 1);
                    if (!buf) { fail(err, errlen, "Not enough memory to unpack %s.", name); break; }
                    a.sink.begin(INVALID_HANDLE_VALUE, buf, (size_t)sz);
                    r = RARProcessFileW(a.h, RAR_TEST, NULL, NULL);
                    if (r != ERAR_SUCCESS || a.sink.got != sz) {
                        process_fail(a, r, name, what, err, errlen);
                        free(buf);
                        break;
                    }
                    *data = buf;
                    *size = (size_t)sz;
                    ok = 1;
                    break;
                }
                if ((r = RARProcessFileW(a.h, RAR_SKIP, NULL, NULL)) != ERAR_SUCCESS) {
                    fail(err, errlen, "The selected archive is damaged (error %d). Download it again.", r);
                    break;
                }
            }
            if (!ok && !err[0]) fail(err, errlen, "The selected archive has no %s.", name);
        }
    }
    ReleaseSRWLockExclusive(&g_rar_lock);
    return ok;
}

extern "C" int rar_import(const WCHAR *arc, const XisoWanted *want, int n, const WCHAR *dst_dir,
                          const char *what, XisoProgress *prog, char *err, size_t errlen)
{
    RarEntry list[64];
    WCHAR tmp[8][MAX_PATH], dst[8][MAX_PATH];
    HANDLE out[8];
    const char *leaf[8];
    int done[8] = { 0 };
    uint64_t total = 0;
    ULARGE_INTEGER avail;
    DWORD attrs;
    int ok = 0, made = 0, cnt, r;

    err[0] = 0;
    for (int i = 0; i < 8; i++) out[i] = INVALID_HANDLE_VALUE;
    if (n < 1 || n > 8) return fail(err, errlen, "Nothing to import.");
    cnt = rar_list(arc, list, 64, what, err, errlen);
    if (cnt < 0) return 0;
    if (cnt > 64) cnt = 64;
    for (int i = 0; i < n; i++) {
        const RarEntry *e = rar_find(list, cnt, want[i].path);
        WCHAR wl[64];
        leaf[i] = strrchr(want[i].path, '\\');
        leaf[i] = leaf[i] ? leaf[i] + 1 : want[i].path;
        if (!e) return fail(err, errlen, "The selected archive has no %s, so it is not a %s release archive.", leaf[i], what);
        if (e->size != want[i].size)
            return fail(err, errlen, "The selected archive's %s is not the %s file: it is modified or a different version.",
                        leaf[i], what);
        MultiByteToWideChar(CP_ACP, 0, leaf[i], -1, wl, 64);
        swprintf_s(dst[i], MAX_PATH, L"%s\\%s", dst_dir, wl);
        swprintf_s(tmp[i], MAX_PATH, L"%s\\%s.importing", dst_dir, wl);
        total += want[i].size;
    }
    prog->bytes_total = (LONG64)total;
    prog->files_total = n;

    attrs = GetFileAttributesW(dst_dir);
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY))
        return fail(err, errlen, "The game's folder for the files could not be found.");
    if (GetDiskFreeSpaceExW(dst_dir, &avail, NULL, NULL) && avail.QuadPart < total + 64ull * 1024 * 1024)
        return fail(err, errlen, "Not enough free space in storage: the files need %.0f MB and the drive has %.0f MB free.",
                    (total + 64ull * 1024 * 1024) / 1048576.0, avail.QuadPart / 1048576.0);

    AcquireSRWLockExclusive(&g_rar_lock);
    {
        RarArc a;
        /* make every file first, so a folder that cannot be written fails now */
        for (int i = 0; i < n; i++) {
            out[i] = CreateFileW(tmp[i], GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                 FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
            if (out[i] == INVALID_HANDLE_VALUE) {
                a.sink.why = WHY_WRITE;
                a.sink.le = GetLastError();
                process_fail(a, 0, leaf[i], what, err, errlen);
                goto unlock;
            }
            made = i + 1;
        }
        if (!open_arc(a, arc, RAR_OM_EXTRACT, what, err, errlen)) goto unlock;
        a.sink.prog = prog;
        while ((r = RARReadHeaderEx(a.h, a.hd)) == ERAR_SUCCESS) {
            char nm[MAX_PATH];
            int which = -1;
            entry_name(a.hd, nm, sizeof nm);
            if (!(a.hd->Flags & RHDF_DIRECTORY))
                for (int i = 0; i < n; i++)
                    if (!done[i] && name_match(nm, want[i].path)) { which = i; break; }
            if (which < 0) {
                if ((r = RARProcessFileW(a.h, RAR_SKIP, NULL, NULL)) != ERAR_SUCCESS) {
                    fail(err, errlen, "The selected archive is damaged (error %d). Download it again.", r);
                    goto unlock;
                }
                continue;
            }
            if (prog->cancel) { fail(err, errlen, "The import was cancelled."); goto unlock; }
            strcpy_s(prog->current_name, sizeof prog->current_name, leaf[which]);
            a.sink.begin(out[which], NULL, 0);
            r = RARProcessFileW(a.h, RAR_TEST, NULL, NULL);
            if (r != ERAR_SUCCESS) { process_fail(a, r, leaf[which], what, err, errlen); goto unlock; }
            if (!FlushFileBuffers(out[which])) {
                a.sink.why = WHY_WRITE;
                a.sink.le = GetLastError();
                process_fail(a, 0, leaf[which], what, err, errlen);
                goto unlock;
            }
            CloseHandle(out[which]);
            out[which] = INVALID_HANDLE_VALUE;
            if (a.sink.got != want[which].size || a.sink.fnv != want[which].fnv) {
                fail(err, errlen, "The selected archive's %s is not the %s file: it is modified or damaged.", leaf[which], what);
                goto unlock;
            }
            done[which] = 1;
            InterlockedIncrement(&prog->files_done);
        }
        for (int i = 0; i < n; i++)
            if (!done[i]) {
                fail(err, errlen, "%s could not be unpacked from the selected archive.", leaf[i]);
                goto unlock;
            }
        for (int i = 0; i < n; i++) {
            SetFileAttributesW(dst[i], FILE_ATTRIBUTE_NORMAL);
            if (!MoveFileExW(tmp[i], dst[i], MOVEFILE_REPLACE_EXISTING)) {
                a.sink.why = WHY_WRITE;
                a.sink.le = GetLastError();
                if (a.sink.le == ERROR_SHARING_VIOLATION || a.sink.le == ERROR_LOCK_VIOLATION)
                    fail(err, errlen, "%s in the game's folder is in use by another program. Close it and try again.", leaf[i]);
                else
                    process_fail(a, 0, leaf[i], what, err, errlen);
                goto unlock;
            }
        }
        made = 0;
        ok = 1;
    unlock:;
    }
    ReleaseSRWLockExclusive(&g_rar_lock);
    for (int i = 0; i < 8; i++) if (out[i] != INVALID_HANDLE_VALUE) CloseHandle(out[i]);
    for (int i = 0; i < made; i++) DeleteFileW(tmp[i]);   /* only our own .importing files */
    prog->current_name[0] = 0;
    return ok;
}
