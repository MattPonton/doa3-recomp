#include "save_compat.h"
#include "../kernel/kernel.h"
#include "../kernel/xbox_memory_layout.h"
#include <stdio.h>
#include <string.h>
#include <windows.h>

extern const char *doa3_settings_ini_path(void);

extern ptrdiff_t g_xbox_mem_offset;
static unsigned char s_retail[16], s_zero_derived[16];
static int s_ready;

static unsigned read32(const unsigned char *p)
{
    return p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

static void select_key(const unsigned char key[16])
{
    memcpy(xbox_SignatureKey, key, 16);
    memcpy((void *)((uintptr_t)(XBOX_KERNEL_DATA_BASE + KDATA_SIGNATURE_KEY) + g_xbox_mem_offset), key, 16);
}

int doa3_save_keys_init(const void *header, size_t size)
{
    /* Retail Xbox certificate root; per-title signing material comes from
     * the user's own XBE. Derivation is HMAC-SHA1(root, certificate key)[:16]. */
    static const unsigned char retail_root[16] = {
        0x5c,0x07,0x33,0xae,0x04,0x01,0xf7,0xe8,0xba,0x79,0x93,0xfd,0xcd,0x2f,0x1f,0xe0
    };
    static const unsigned char zero[16];
    unsigned char digest[20];
    const unsigned char *xbe = header;
    unsigned base, certificate, offset, certificate_size;
    s_ready = 0;
    if (!xbe || size < 0x11c || memcmp(xbe, "XBEH", 4)) return 0;
    base = read32(xbe + 0x104);
    certificate = read32(xbe + 0x118);
    if (certificate < base) return 0;
    offset = certificate - base;
    if (offset > size || size - offset < 0xd0) return 0;
    certificate_size = read32(xbe + offset);
    if (certificate_size < 0xd0 || certificate_size > size - offset ||
        (read32(xbe + offset + 8) != 0x54430001 && read32(xbe + offset + 8) != 0x54430000 &&
         read32(xbe + offset + 8) != 0x4D53002D)) return 0;   /* JAPAN/USA/KOREA, DOA3++, EUROPE */
    xbox_XcHMAC(retail_root, 16, xbe + offset + 0xc0, 16, NULL, 0, digest);
    memcpy(s_retail, digest, 16);
    xbox_XcHMAC(zero, 16, xbe + offset + 0xc0, 16, NULL, 0, digest);
    memcpy(s_zero_derived, digest, 16);
    select_key(s_retail);
    s_ready = 1;
    return 1;
}

int doa3_save_accept_compatible(const void *buffer, size_t size)
{
    static const unsigned char zero[16];
    static const unsigned char marker[16] = "DEAD OR ALIVE 3";
    const unsigned char *save = buffer;
    const unsigned char *keys[] = {s_retail, s_zero_derived, zero};
    if (!s_ready || !save || size != 0x3c48 || memcmp(save + 0x3bfa, marker, sizeof(marker))) return 0;
    for (unsigned k = 0; k < 3; ++k) {
        unsigned char digest[20];
        unsigned difference = 0;
        xbox_XcHMAC(keys[k], 16, save, 0x3c34, NULL, 0, digest);
        for (unsigned i = 0; i < 20; ++i) difference |= digest[i] ^ save[0x3c34 + i];
        if (!difference) {
            /* Keep imported title-derived signing conventions for round trips.
             * Old PC saves migrate to the retail key when the game next saves. */
            select_key(k == 1 ? s_zero_derived : s_retail);
            fprintf(stderr, "[SAVE] Verified %s save signature\n",
                k == 0 ? "retail" : k == 1 ? "zero-root title-derived" : "legacy PC");
            return 1;
        }
    }
    return 0;
}

int doa3_save_sync_enabled(void)
{
    /* 2.1.0.76: off unless switched on (it replaces a version's save) */
    return GetPrivateProfileIntA("Game", "SyncSaves", 0, doa3_settings_ini_path()) != 0;
}

void doa3_save_sync_set_enabled(int on)
{
    WritePrivateProfileStringA("Game", "SyncSaves", on ? "1" : "0", doa3_settings_ini_path());
}

static void make_parent_dirs(const WCHAR *file_path)
{
    WCHAR tmp[MAX_PATH];
    WCHAR *last = NULL, *p;
    wcscpy_s(tmp, MAX_PATH, file_path);
    for (p = tmp; *p; ++p) if (*p == L'\\' || *p == L'/') last = p;
    if (!last) return;
    *last = 0;
    for (p = tmp + 3; *p; ++p) {
        if (*p == L'\\' || *p == L'/') {
            WCHAR c = *p;
            *p = 0;
            CreateDirectoryW(tmp, NULL);
            *p = c;
        }
    }
    CreateDirectoryW(tmp, NULL);
}

static int read_valid_save(const WCHAR *path, unsigned char buf[0x3c48], FILETIME *mtime)
{
    static const unsigned char marker[16] = "DEAD OR ALIVE 3";
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER sz;
    DWORD got = 0;
    int ok = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (GetFileSizeEx(h, &sz) && sz.QuadPart == 0x3c48 &&
        ReadFile(h, buf, 0x3c48, &got, NULL) && got == 0x3c48 &&
        memcmp(buf + 0x3bfa, marker, sizeof(marker)) == 0 &&
        GetFileTime(h, NULL, NULL, mtime)) {
        ok = 1;
    }
    CloseHandle(h);
    return ok;
}

void doa3_save_sync_on_boot(void)
{
    static const uint32_t k_titles[] = {
        0x54430001u,   /* DEAD OR ALIVE 3 (JAPAN / AMERICA / KOREA) */
        0x54430000u,   /* DEAD OR ALIVE 3++ */
        0x4D53002Du,   /* DEAD OR ALIVE 3 (EUROPE) */
    };
    uint32_t active_id, best_id = 0;
    WCHAR active_path[MAX_PATH], tmp_path[MAX_PATH];
    unsigned char active_buf[0x3c48], cand_buf[0x3c48], best_buf[0x3c48];
    FILETIME active_mtime = {0, 0}, best_mtime = {0, 0};
    int has_active, found = 0;
    unsigned i;
    HANDLE h;
    DWORD wrote = 0;

    if (!s_ready || !doa3_save_sync_enabled()) return;
    active_id = xbox_path_title_id();
    xbox_path_offline_save_for(active_id, active_path, MAX_PATH);
    has_active = read_valid_save(active_path, active_buf, &active_mtime);
    if (has_active) best_mtime = active_mtime;

    for (i = 0; i < (unsigned)(sizeof(k_titles) / sizeof(k_titles[0])); ++i) {
        WCHAR cand_path[MAX_PATH];
        FILETIME cand_mtime;
        if (k_titles[i] == active_id) continue;
        xbox_path_offline_save_for(k_titles[i], cand_path, MAX_PATH);
        if (!read_valid_save(cand_path, cand_buf, &cand_mtime)) continue;
        if ((!has_active && !found) || CompareFileTime(&cand_mtime, &best_mtime) > 0) {
            memcpy(best_buf, cand_buf, sizeof(best_buf));
            best_mtime = cand_mtime;
            best_id = k_titles[i];
            found = 1;
        }
    }
    if (!found) return;

    /* Re-sign with the running version's derived retail key so cross-TitleID
     * saves (e.g. JAPAN <-> DOA3++ <-> EUROPE) verify cleanly on boot and on
     * real hardware / Cxbx-R. */
    xbox_XcHMAC(s_retail, 16, best_buf, 0x3c34, NULL, 0, best_buf + 0x3c34);
    make_parent_dirs(active_path);
    swprintf_s(tmp_path, MAX_PATH, L"%s.tmp", active_path);
    h = CreateFileW(tmp_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    if (WriteFile(h, best_buf, 0x3c48, &wrote, NULL) && wrote == 0x3c48) {
        SetFileTime(h, NULL, NULL, &best_mtime);
        CloseHandle(h);
        if (MoveFileExW(tmp_path, active_path, MOVEFILE_REPLACE_EXISTING)) {
            fprintf(stderr, "[SAVE] Synced newer save from %08x to %08x (re-signed)\n",
                    (unsigned)best_id, (unsigned)active_id);
        } else {
            DeleteFileW(tmp_path);
        }
    } else {
        CloseHandle(h);
        DeleteFileW(tmp_path);
    }
}
