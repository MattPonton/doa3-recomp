/* DOA2 Ultimate's DOA2.xbe, read from the import (see doa2u_xbe.h). */
#include "doa2u_xbe.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const wchar_t *xbox_path_doa2u_dir(void);   /* kernel_path.c: HDD\D_2U */

static uint8_t *s_img;      /* the whole file */
static uint32_t s_size;
static uint32_t s_nsec;
static struct { uint32_t va, vsize, raw, rsize; } s_sec[64];

static int xbe_path(wchar_t *p, size_t cap)
{
    const wchar_t *dir = xbox_path_doa2u_dir();
    if (!dir || !dir[0]) return 0;
    return swprintf_s(p, cap, L"%s\\%S", dir, DOA2U_XBE_NAME) > 0;
}

int doa2u_xbe_imported(void)
{
    wchar_t p[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!xbe_path(p, MAX_PATH) || !GetFileAttributesExW(p, GetFileExInfoStandard, &fa)) return 0;
    return !(fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fa.nFileSizeHigh == 0 && fa.nFileSizeLow == DOA2U_XBE_SIZE;
}

int doa2u_xbe_remove(char *err, size_t errlen)
{
    wchar_t p[MAX_PATH];
    DWORD le;
    if (!xbe_path(p, MAX_PATH)) { _snprintf_s(err, errlen, _TRUNCATE, "The game's D_2U folder could not be found."); return 0; }
    if (DeleteFileW(p)) return 1;
    le = GetLastError();
    if (le == ERROR_FILE_NOT_FOUND || le == ERROR_PATH_NOT_FOUND) return 1;
    _snprintf_s(err, errlen, _TRUNCATE, "%s could not be removed (error %lu).", DOA2U_XBE_NAME, le);
    return 0;
}

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static const char *load(void)
{
    wchar_t p[MAX_PATH];
    FILE *f = NULL;
    uint8_t *d;
    uint64_t h = 0xCBF29CE484222325ull;
    uint32_t i, base, hdr_va, n;
    if (!doa2u_xbe_imported()) return "not imported";
    if (!xbe_path(p, MAX_PATH) || _wfopen_s(&f, p, L"rb") || !f) return "cannot be opened";
    d = (uint8_t *)malloc(DOA2U_XBE_SIZE);
    if (!d) { fclose(f); return "no memory"; }
    n = (uint32_t)fread(d, 1, DOA2U_XBE_SIZE, f);
    fclose(f);
    if (n != DOA2U_XBE_SIZE) { free(d); return "short read"; }
    for (i = 0; i < n; i++) h = (h ^ d[i]) * 0x100000001B3ull;
    if (h != DOA2U_XBE_FNV) { free(d); return "not the DOA2 Ultimate release this port reads (FNV mismatch)"; }
    if (memcmp(d, "XBEH", 4)) { free(d); return "not an XBE"; }
    base = rd32(d + 0x104);
    s_nsec = rd32(d + 0x11C);
    hdr_va = rd32(d + 0x120);
    if (s_nsec > 64 || hdr_va < base || hdr_va - base + s_nsec * 0x38u > n) { free(d); return "bad section table"; }
    for (i = 0; i < s_nsec; i++) {
        const uint8_t *s = d + (hdr_va - base) + i * 0x38u;
        s_sec[i].va = rd32(s + 4); s_sec[i].vsize = rd32(s + 8);
        s_sec[i].raw = rd32(s + 0xC); s_sec[i].rsize = rd32(s + 0x10);
        if (s_sec[i].raw > n || s_sec[i].rsize > n - s_sec[i].raw) s_sec[i].rsize = 0;
    }
    s_img = d;
    s_size = n;
    return NULL;
}

static INIT_ONCE s_once = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK once(PINIT_ONCE o, PVOID a, PVOID *c)
{
    const char *why = load();
    (void)o; (void)a; (void)c;
    fprintf(stderr, "[DOA2U] %s: %s\n", DOA2U_XBE_NAME, why ? why : "loaded");
    fflush(stderr);
    return TRUE;
}

int doa2u_xbe_load(void)
{
    InitOnceExecuteOnce(&s_once, once, NULL, NULL);
    return s_img != NULL;
}

const void *doa2u_xbe_at(uint32_t va, uint32_t n)
{
    uint32_t i;
    if (!doa2u_xbe_load()) return NULL;
    for (i = 0; i < s_nsec; i++) {
        uint32_t o = va - s_sec[i].va;
        if (va < s_sec[i].va || o >= s_sec[i].rsize) continue;
        if (n > s_sec[i].rsize - o) return NULL;
        return s_img + s_sec[i].raw + o;
    }
    return NULL;
}

int doa2u_xbe_read(uint32_t va, void *out, uint32_t n)
{
    const void *p = doa2u_xbe_at(va, n);
    if (!p) { memset(out, 0, n); return 0; }
    memcpy(out, p, n);
    return 1;
}

uint32_t doa2u_xbe_u32(uint32_t va) { uint32_t v; doa2u_xbe_read(va, &v, 4); return v; }
float doa2u_xbe_f32(uint32_t va) { float v; doa2u_xbe_read(va, &v, 4); return v; }
