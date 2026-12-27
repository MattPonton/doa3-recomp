/* DEAD OR ALIVE 3++ costumes (rollback.474). See doa3pp_costumes.h. */
#include "doa3pp_costumes.h"
#include "rar_extract.h"   /* 2.0.1.28 */
#include "video_settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* kernel.h (kept out: this file is host-only) */
typedef const unsigned char *(*xbox_vfile_provider)(const char *xbox_path, uint32_t *size);
void xbox_vfile_set_provider(xbox_vfile_provider fn);
int xbox_vfile_in_use(const unsigned char *data);   /* kernel_bridge.c */
const WCHAR *xbox_path_3pp_dir(void);               /* kernel_path.c: HDD\D\PP */
const WCHAR *xbox_path_disc_dir(void);              /* kernel_path.c: HDD\D (shared) */
void xbox_path_disc_file(const WCHAR *name, WCHAR *out, size_t cap);
extern void (*g_xbox_read_overlay)(void *handle, unsigned long long off, void *buf, unsigned long n);   /* kernel_bridge.c */

/* Matt's arrangement (rollback.474). cos: the COS number as the select
 * screen lists it with every disc costume unlocked and no DOA2U costumes
 * (a number past the character's disc slots is a new slot; with DOA2U
 * costumes imported the new slots follow those). alt: 0 the costume,
 * 1 X, 2 Y, 3 L. proxy: the disc costume whose CAT the file shares (the
 * same model), 0xFF for a new model.
 * Not here: tin01 / tin02 (Matt: COS.1 / COS.1 X, "original with abs"),
 * 3++'s upgrade of those disc costumes' textures: see k_replace. */
/* rollback.479: hair 1 = the slot's alternates differ only by hairstyle
 * (a random pick treats them as one outfit, as Kasumi's disc slots):
 * marked on any one file of the slot. */
/* 2.0.1.18: nosword 1 = a Kasumi costume without a sword whose proxy has
 * one (her win pose that draws it is skipped, as for kas08 / 12 / 15). */
static const struct { const char *name; unsigned char cos, alt, proxy, hair, nosword; } k_place[] = {
    { "ayaD0", 4, 0, 0x01 }, { "ayaD1", 4, 1, 0x01 }, { "ayaD2", 5, 0, 0x03 },
    { "basD0", 1, 1, 0x00 },   /* DOA5 default */
    { "basD1", 3, 1, 0x04, 1 },   /* viking silver (rollback.479, Matt: a hairstyle slot until a 3++ release separates the palettes more) */
    { "basD2", 4, 0, 0x02 },   /* barbed wire */
    { "basD3", 5, 0, 0x00 },   /* cowboy biker */
    { "basD4", 6, 0, 0xFF },   /* concept art */
    { "basD5", 6, 1, 0xFF },   /* concept art */
    { "basD6", 7, 0, 0x03 },   /* King Bass */
    { "bayD0", 2, 1, 0x01 },   /* C2 beige */
    { "bayD1", 4, 0, 0x02 },   /* C1 alt shirtless */
    { "bayD2", 5, 0, 0x00 },   /* DOA4 C2 */
    { "genD0", 4, 0, 0x01 },   /* DOAD C2 (hat) */
    { "genD1", 5, 0, 0x00 },   /* Eliot DOA6 alt */
    { "gokD0", 1, 1, 0x00 }, { "gokD1", 4, 0, 0x01 }, { "gokD2", 5, 0, 0x04 },
    { "gokD3", 5, 1, 0x03 }, { "gokD4", 6, 0, 0x00 },
    { "hikD0", 1, 1, 0x01 }, { "hikD1", 3, 1, 0x03 },
    { "janD0", 3, 1, 0x04 },   /* black tuxedo (rollback.477, Matt: on COS.3 X, not its own slot) */
    { "janD1", 4, 0, 0x04 },   /* Kiryu */
    { "janD2", 5, 0, 0x01 },   /* DOA4 C1 gold/black */
    { "janD3", 6, 0, 0x00 },   /* DOA4 C2 */
    { "kasD0", 6, 0, 0x06 },   /* Usagi red/black concept (hair down) */
    { "kasD1", 7, 0, 0x05 },   /* DOA4 C4 (black C1, ponytail) */
    { "kasD2", 7, 1, 0x04 },   /* DOA4 C4 (black C1, braid) */
    { "kasD3", 7, 2, 0x01 },   /* DOA4 C4 (black C1, hair down) */
    { "kasD4", 8, 0, 0x05, 0, 1 },   /* Usagi DOA4 C7 (ponytail); a new model, posed as the ponytail 05; no sword (Matt) */
    { "kasD5", 9, 0, 0x05 },   /* NGS2 (ponytail) */
    { "kasD6", 9, 1, 0x04 },   /* NGS2 (braid) */
    { "kasD7", 9, 2, 0x01 },   /* NGS2 (hair down) */
    { "korD0", 5, 0, 0x02 },   /* blue gi */
    { "korD1", 6, 0, 0x04 },   /* DOA4 tank top */
    { "korD2", 7, 0, 0x09 },   /* DOA5 jacket */
    { "kteD0", 4, 0, 0x01 }, { "kteD1", 5, 0, 0x00 }, { "kteD2", 5, 1, 0x00 },
    { "leiD0", 5, 0, 0x03 },   /* yellow C1 (short skirt) */
    { "leiD1", 6, 0, 0x04 },   /* yellow C2 (Enter the Dragon variant) */
    { "leiD2", 6, 1, 0x04 },   /* red C2 */
    { "leiD3", 7, 0, 0x03 },   /* UsagiZ DOAX cheongsam */
    { "leiD4", 7, 1, 0x02 },   /* UsagiZ DOAX cheongsam */
    { "leiD5", 8, 0, 0x05 },   /* UsagiZ concept art */
    { "leiD6", 8, 1, 0x05 },   /* UsagiZ concept art */
    { "ninD0", 1, 1, 0x01 }, { "ninD1", 2, 2, 0x02 }, { "ninD2", 2, 3, 0x00 },
    { "ninD3", 3, 1, 0x03 }, { "ninD4", 4, 0, 0x00 }, { "ninD5", 4, 1, 0x00 },
    { "ninD6", 5, 0, 0x03 }, { "ninD7", 6, 0, 0x00 }, { "ninD8", 7, 0, 0x01 },
    { "ryuD0", 2, 2, 0x02 },   /* blue ninja (rollback.478, Matt: COS.2 Y, his list's COS.3 was a typo) */
    { "ryuD1", 4, 0, 0x03 },   /* cinematic */
    { "samD0", 4, 0, 0x00 },   /* DOA4 C1 */
    { "samD1", 5, 0, 0x00 },   /* DOAD C3 (C1 alt) */
    { "suiD0", 1, 1, 0x00 }, { "suiD1", 2, 2, 0x02 }, { "suiD2", 4, 0, 0x00 },
    { "suiD3", 5, 0, 0x02 }, { "suiD4", 6, 0, 0x04 }, { "suiD5", 7, 0, 0x03 },
    { "tinD0", 4, 0, 0x01, 1 },   /* DOA2U young Tina (rollback.479, Matt: hairstyles, one change between them) */
    { "tinD1", 4, 1, 0x01, 1 },   /* DOA2U young Tina, full shirt */
    { "tinD2", 5, 0, 0x03 },   /* cowboy C3 */
    { "zacD0", 1, 1, 0x00 },   /* DOA4 C2 dreadless */
    { "zacD1", 4, 1, 0x03 },
    { "zacD2", 5, 0, 0x01 },   /* ending white outfit */
};
#define N_PLACE ((int)(sizeof k_place / sizeof k_place[0]))

/* rollback.475 (Matt): tin01 / tin02 replace Tina's COS.1 / COS.1 X
 * textures. 3++'s loadfile.afs already carries them (its entries 178 / 183
 * are these bytes); on 3.1 the reads of the loadfile.afs entries holding
 * them (178 / 183, the same sizes) get these bytes instead, so everything
 * that knows those costumes by number keeps working. Their CATs are the
 * disc's (179 / 184 on both). */
static const struct { const char *name; unsigned entry; } k_replace[] = {
    { "tin01.xpr", 178 }, { "tin02.xpr", 183 },
};
#define N_REPLACE ((int)(sizeof k_replace / sizeof k_replace[0]))

/* rollback.475: the archive stays open for the session, shared for delete,
 * so Remove imported costumes works while they are in use (they stay in
 * the lists, readable, until the restart) */
static HANDLE s_arc = INVALID_HANDLE_VALUE;

/* ── the archive in HDD\D_3PP ───────────────────────────────────────────── */
static int arc_path(WCHAR *out, size_t cap)
{
    const WCHAR *d = xbox_path_3pp_dir();
    return d && _snwprintf_s(out, cap, _TRUNCATE, L"%s\\%S", d, PP3_COS_NAME) > 0;
}
int doa3pp_costumes_imported(void)
{
    WCHAR p[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!arc_path(p, MAX_PATH) || !GetFileAttributesExW(p, GetFileExInfoStandard, &fa)) return 0;
    return !(fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fa.nFileSizeHigh == 0 && fa.nFileSizeLow == PP3_COS_SIZE;
}
static volatile LONG g_pp3cos_loaded;
static volatile LONG g_pp3cos_on = 1;
static void pp3cos_load_enabled(void)
{
    if (g_pp3cos_loaded) return;
    g_pp3cos_on = GetPrivateProfileIntA("Content", "Costumes3PP", 1, doa3_settings_ini_path()) != 0;
    g_pp3cos_loaded = 1;
}
int doa3pp_costumes_enabled(void)
{
    pp3cos_load_enabled();
    return g_pp3cos_on != 0;
}
void doa3pp_costumes_set_enabled(int on)
{
    pp3cos_load_enabled();
    g_pp3cos_on = on ? 1 : 0;
    WritePrivateProfileStringA("Content", "Costumes3PP", g_pp3cos_on ? "1" : "0", doa3_settings_ini_path());
}
int doa3pp_costumes_active(void)
{
    return doa3pp_costumes_imported() && doa3pp_costumes_enabled();
}

int doa3pp_costumes_remove(char *err, size_t errlen)
{
    WCHAR p[MAX_PATH];
    DWORD le;
    err[0] = 0;
    if (!arc_path(p, MAX_PATH)) return 1;
    SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL);
    if (DeleteFileW(p)) return 1;
    le = GetLastError();
    if (le == ERROR_FILE_NOT_FOUND || le == ERROR_PATH_NOT_FOUND) return 1;
    if (le == ERROR_SHARING_VIOLATION || le == ERROR_LOCK_VIOLATION)
        _snprintf_s(err, errlen, _TRUNCATE, "costumes.afs in the game's D_3PP folder is in use by another program. "
                    "Close it and try again.");
    else
        _snprintf_s(err, errlen, _TRUNCATE, "costumes.afs could not be deleted (error %lu).", le);
    return 0;
}

/* The loose file: copied in 1 MB steps, hashed on the way, renamed when it matched. */
static int import_loose(const WCHAR *file, XisoProgress *prog, char *err, size_t errlen)
{
    WCHAR dst[MAX_PATH], tmp[MAX_PATH];
    FILE *in = NULL, *out = NULL;
    unsigned char *buf;
    uint64_t h = 0xCBF29CE484222325ull, done = 0;
    size_t r, k;
    int ok = 0;
    if (!arc_path(dst, MAX_PATH)) { _snprintf_s(err, errlen, _TRUNCATE, "The DEAD OR ALIVE 3++ folder is not known."); return 0; }
    _snwprintf_s(tmp, MAX_PATH, _TRUNCATE, L"%s.importing", dst);
    if (_wfopen_s(&in, file, L"rb") || !in) {
        _snprintf_s(err, errlen, _TRUNCATE, "The selected file could not be opened.");
        return 0;
    }
    _fseeki64(in, 0, SEEK_END);
    if (_ftelli64(in) != (__int64)PP3_COS_SIZE) {
        fclose(in);
        _snprintf_s(err, errlen, _TRUNCATE, "The selected costumes.afs is not the DEAD OR ALIVE 3++ 1.49 version.");
        return 0;
    }
    _fseeki64(in, 0, SEEK_SET);
    buf = (unsigned char *)malloc(1u << 20);
    if (!buf || _wfopen_s(&out, tmp, L"wb") || !out) {
        fclose(in); free(buf);
        _snprintf_s(err, errlen, _TRUNCATE, "costumes.afs could not be written to the game's D_3PP folder.");
        return 0;
    }
    prog->bytes_total = PP3_COS_SIZE; prog->files_total = 1;
    _snprintf_s(prog->current_name, sizeof prog->current_name, _TRUNCATE, "%s", PP3_COS_NAME);
    while ((r = fread(buf, 1, 1u << 20, in)) > 0) {
        if (prog->cancel) { _snprintf_s(err, errlen, _TRUNCATE, "The import was cancelled."); goto out; }
        for (k = 0; k < r; k++) h = (h ^ buf[k]) * 0x100000001B3ull;
        if (fwrite(buf, 1, r, out) != r) {
            _snprintf_s(err, errlen, _TRUNCATE, "costumes.afs could not be written (is the drive full?).");
            goto out;
        }
        done += r;
        prog->bytes_done = (LONG64)done;
    }
    if (done != PP3_COS_SIZE || h != PP3_COS_FNV) {
        _snprintf_s(err, errlen, _TRUNCATE, "The selected costumes.afs is not the DEAD OR ALIVE 3++ 1.49 version.");
        goto out;
    }
    ok = 1;
out:
    fclose(in);
    if (fclose(out) != 0) ok = 0;
    free(buf);
    if (ok && !MoveFileExW(tmp, dst, MOVEFILE_REPLACE_EXISTING)) {
        _snprintf_s(err, errlen, _TRUNCATE, "costumes.afs could not be put in place (error %lu).", GetLastError());
        ok = 0;
    }
    if (!ok) DeleteFileW(tmp);
    else prog->files_done = 1;
    return ok;
}

int doa3pp_cos_in_use(void) { return s_arc != INVALID_HANDLE_VALUE; }   /* rollback.481 */
int doa3pp_costumes_import(const WCHAR *file, XisoProgress *prog, char *err, size_t errlen)
{
    unsigned char magic[4] = { 0 };
    FILE *f = NULL;
    const WCHAR *d = xbox_path_3pp_dir();
    err[0] = 0;
    if (doa3pp_cos_in_use()) {   /* rollback.481: removed this session; the game still holds the old file */
        _snprintf_s(err, errlen, _TRUNCATE, "The costumes removed this session are still in use. Restart the game, "
                    "then import them again.");
        return 0;
    }
    if (!d || (!CreateDirectoryW(d, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)) {
        _snprintf_s(err, errlen, _TRUNCATE, "The folder for DEAD OR ALIVE 3++ could not be made (error %lu).", GetLastError());
        return 0;
    }
    if (_wfopen_s(&f, file, L"rb") || !f) {
        _snprintf_s(err, errlen, _TRUNCATE, "The selected file could not be opened.");
        return 0;
    }
    if (fread(magic, 1, 4, f) != 4) magic[0] = 0;
    fclose(f);
    if (!memcmp(magic, "AFS\0", 4)) return import_loose(file, prog, err, errlen);
    {
        static const XisoWanted kWant[1] = { { PP3_COS_NAME, PP3_COS_SIZE, PP3_COS_FNV } };
        if (rar_is_archive(file))   /* 2.0.1.28: the release archive */
            return rar_import(file, kWant, 1, d, "DEAD OR ALIVE 3++", prog, err, errlen);
        return xiso_import(file, kWant, 1, d, "DEAD OR ALIVE 3++", prog, err, errlen);   /* a disc image */
    }
}

/* ── the costumes, served from memory ───────────────────────────────────── */
static struct {
    int ent[2];                   /* the archive's entries: [0] xpr, [1] cat; -1 none */
    unsigned char *data[2];
    uint32_t size[2];
    unsigned last;
} s_cos[N_PLACE];
static uint32_t *s_off, *s_size, s_n;
static unsigned s_tick;
static size_t s_loaded;           /* bytes held */
#define PP3_CACHE_MAX (96u << 20)
static int read_at(FILE *f, uint32_t off, void *buf, uint32_t n)
{
    return _fseeki64(f, (__int64)off, SEEK_SET) == 0 && fread(buf, 1, n, f) == n;
}
static int arc_read(uint32_t off, void *buf, uint32_t n)
{
    OVERLAPPED ov;
    DWORD got = 0;
    if (s_arc == INVALID_HANDLE_VALUE) return 0;
    memset(&ov, 0, sizeof ov);
    ov.Offset = off;
    return ReadFile(s_arc, buf, n, &got, &ov) && got == n;
}

/* Frees the least recently opened costumes until the cache has room
 * (never one an open file still reads, nor `keep`). */
static void cache_trim(int keep)
{
    while (s_loaded > PP3_CACHE_MAX) {
        int i, best = -1;
        for (i = 0; i < N_PLACE; i++) {
            if (i == keep || (!s_cos[i].data[0] && !s_cos[i].data[1])) continue;
            if (xbox_vfile_in_use(s_cos[i].data[0]) || xbox_vfile_in_use(s_cos[i].data[1])) continue;
            if (best < 0 || s_cos[i].last < s_cos[best].last) best = i;
        }
        if (best < 0) return;
        for (i = 0; i < 2; i++) {
            if (s_cos[best].data[i]) { s_loaded -= s_cos[best].size[i]; free(s_cos[best].data[i]); }
            s_cos[best].data[i] = NULL;
        }
    }
}

/* kernel memory-file provider: path "...\@3ayaD0.xpr" */
static const unsigned char *provide(const char *xbox_path, uint32_t *size)
{
    const char *base = xbox_path, *p;
    int i, ext;
    size_t bl;
    for (p = xbox_path; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') base = p + 1;
    if (base[0] != '@' || base[1] != '3') return NULL;
    base += 2;
    bl = strlen(base);
    if (bl != 9 || base[5] != '.') return NULL;
    if (!_stricmp(base + 6, "xpr")) ext = 0;
    else if (!_stricmp(base + 6, "cat")) ext = 1;
    else return NULL;
    for (i = 0; i < N_PLACE && _strnicmp(k_place[i].name, base, 5); i++) {}
    if (i >= N_PLACE || s_cos[i].ent[ext] < 0) return NULL;
    if (!s_cos[i].data[ext]) {
        uint32_t e = (uint32_t)s_cos[i].ent[ext], n = s_size[e];
        unsigned char *b = n && n <= (64u << 20) ? (unsigned char *)malloc(n) : NULL;
        if (b && !arc_read(s_off[e], b, n)) { free(b); b = NULL; }
        if (!b) {
            fprintf(stderr, "[DOA3++] could not read %s from costumes.afs\n", base);
            fflush(stderr);
            return NULL;
        }
        s_cos[i].data[ext] = b; s_cos[i].size[ext] = n;
        s_loaded += n;
        cache_trim(i);
    }
    s_cos[i].last = ++s_tick;
    *size = s_cos[i].size[ext];
    return s_cos[i].data[ext];
}

static int s_rep_ent[N_REPLACE];   /* the archive's entry of each replacement, -1 none */
int doa3pp_cos_init(void)
{
    static int s_done, s_found;
    WCHAR path[MAX_PATH];
    FILE *f = NULL;
    uint32_t hdr[2], nt[2], i, *tab = NULL;
    char *names = NULL;
    int k;
    if (s_done) return s_found;
    s_done = 1;
    for (k = 0; k < N_PLACE; k++) s_cos[k].ent[0] = s_cos[k].ent[1] = -1;
    for (k = 0; k < N_REPLACE; k++) s_rep_ent[k] = -1;
    if (!doa3pp_costumes_imported() || !arc_path(path, MAX_PATH)) return 0;
    s_arc = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (s_arc == INVALID_HANDLE_VALUE || _wfopen_s(&f, path, L"rb") || !f) return 0;
    if (!read_at(f, 0, hdr, 8) || hdr[0] != 0x00534641u || (s_n = hdr[1]) == 0 || s_n > 4096) goto out;
    tab = (uint32_t *)malloc((size_t)s_n * 8 + 8);
    s_off = (uint32_t *)malloc(4 * (size_t)s_n);
    s_size = (uint32_t *)malloc(4 * (size_t)s_n);
    if (!tab || !s_off || !s_size || !read_at(f, 8, tab, s_n * 8 + 8)) goto out;
    for (i = 0; i < s_n; i++) { s_off[i] = tab[2 * i]; s_size[i] = tab[2 * i + 1]; }
    nt[0] = tab[s_n * 2]; nt[1] = tab[s_n * 2 + 1];
    if (!nt[0] && !read_at(f, 0x7F8, nt, 8)) goto out;
    if (!nt[0] || nt[1] < s_n * 0x30u || nt[1] >= 0x100000u) goto out;
    names = (char *)malloc(nt[1]);
    if (!names || !read_at(f, nt[0], names, nt[1])) goto out;
    for (i = 0; i < s_n; i++) {
        char nm[33];
        size_t l;
        memcpy(nm, names + 0x30 * i, 32); nm[32] = 0;
        l = strlen(nm);
        for (k = 0; k < N_REPLACE; k++) if (!_stricmp(nm, k_replace[k].name)) s_rep_ent[k] = (int)i;
        if (l != 9 || nm[5] != '.') continue;
        for (k = 0; k < N_PLACE; k++)
            if (!_strnicmp(k_place[k].name, nm, 5)) {
                if (!_stricmp(nm + 6, "xpr")) s_cos[k].ent[0] = (int)i;
                else if (!_stricmp(nm + 6, "cat")) s_cos[k].ent[1] = (int)i;
            }
    }
    for (k = 0; k < N_PLACE; k++)
        if (s_cos[k].ent[0] >= 0 && s_cos[k].ent[1] >= 0) s_found++;
        else { fprintf(stderr, "[DOA3++] costumes.afs has no %s.xpr / .cat\n", k_place[k].name); }
out:
    free(names);
    free(tab);
    fclose(f);
    if (s_found) xbox_vfile_set_provider(provide);
    fprintf(stderr, "[DOA3++] costumes.afs: %d of %d costumes\n", s_found, N_PLACE);
    fflush(stderr);
    return s_found;
}

int doa3pp_cos_entry(int k, char prefix[4], int *cos, int *alt, int *proxy,
                     char xpr[PP3_NAME_MAX], char cat[PP3_NAME_MAX])
{
    if (k < 0 || k >= N_PLACE) return 0;
    memcpy(prefix, k_place[k].name, 3); prefix[3] = 0;
    *cos = k_place[k].cos; *alt = k_place[k].alt; *proxy = k_place[k].proxy;
    xpr[0] = cat[0] = 0;
    if (s_cos[k].ent[0] >= 0 && s_cos[k].ent[1] >= 0) {
        _snprintf_s(xpr, PP3_NAME_MAX, _TRUNCATE, "@3%.5s.xpr", k_place[k].name);
        _snprintf_s(cat, PP3_NAME_MAX, _TRUNCATE, "@3%.5s.cat", k_place[k].name);
    }
    return 1;
}

/* ── rollback.475: the replacements, over the 3.1 loadfile.afs ──────────── */
static unsigned char *s_rep_data[N_REPLACE];
static uint32_t s_rep_off[N_REPLACE], s_rep_n[N_REPLACE];   /* where in loadfile.afs */
static uint64_t s_lf_size;
static struct { DWORD vol, hi, lo; int is; } s_known[16];
static int s_nknown;

/* Is this host file a 3.1 loadfile.afs (HDD\D's, or the game's z:\ cache
 * copy of it)? By name and size, remembered per file id. */
static int is_loadfile(HANDLE h)
{
    BY_HANDLE_FILE_INFORMATION fi;
    WCHAR p[MAX_PATH + 8];
    DWORD n;
    int i, is = 0;
    if (!GetFileInformationByHandle(h, &fi)) return 0;
    for (i = 0; i < s_nknown; i++)
        if (s_known[i].vol == fi.dwVolumeSerialNumber && s_known[i].hi == fi.nFileIndexHigh && s_known[i].lo == fi.nFileIndexLow)
            return s_known[i].is;
    if (!fi.nFileSizeHigh && fi.nFileSizeLow == s_lf_size) {
        n = GetFinalPathNameByHandleW(h, p, MAX_PATH, 0);
        if (n >= 12 && n < MAX_PATH && !_wcsicmp(p + n - 12, L"loadfile.afs")) is = 1;
    }
    if (s_nknown < 16) {
        s_known[s_nknown].vol = fi.dwVolumeSerialNumber; s_known[s_nknown].hi = fi.nFileIndexHigh;
        s_known[s_nknown].lo = fi.nFileIndexLow; s_known[s_nknown].is = is; s_nknown++;
    }
    return is;
}
static void read_overlay(void *handle, unsigned long long off, void *buf, unsigned long n)
{
    int k;
    for (k = 0; k < N_REPLACE; k++) {
        uint64_t a = s_rep_off[k], b = a + s_rep_n[k], lo, hi;
        if (!s_rep_data[k] || off >= b || off + n <= a) continue;
        if (!is_loadfile((HANDLE)handle)) return;
        lo = off > a ? off : a;
        hi = off + n < b ? off + n : b;
        memcpy((unsigned char *)buf + (lo - off), s_rep_data[k] + (lo - a), (size_t)(hi - lo));
    }
}

int doa3pp_cos_replace_on(void)
{
    WCHAR path[MAX_PATH];
    FILE *f = NULL;
    uint32_t hdr[2];
    int k, n = 0;
    if (g_xbox_read_overlay) return 1;
    if (!doa3pp_cos_init()) return 0;
    xbox_path_disc_file(L"loadfile.afs", path, MAX_PATH);
    if (_wfopen_s(&f, path, L"rb") || !f) return 0;
    _fseeki64(f, 0, SEEK_END); s_lf_size = (uint64_t)_ftelli64(f);
    if (read_at(f, 0, hdr, 8) && hdr[0] == 0x00534641u)
        for (k = 0; k < N_REPLACE; k++) {
            uint32_t e[2], ae = (uint32_t)s_rep_ent[k];
            if (s_rep_ent[k] < 0 || k_replace[k].entry >= hdr[1] || !read_at(f, 8 + k_replace[k].entry * 8u, e, 8)) continue;
            if (e[1] != s_size[ae]) {
                fprintf(stderr, "[DOA3++] %s: loadfile.afs entry %u is %u bytes, not %u; not replaced\n",
                        k_replace[k].name, k_replace[k].entry, e[1], s_size[ae]);
                continue;
            }
            s_rep_data[k] = (unsigned char *)malloc(e[1]);
            if (!s_rep_data[k] || !arc_read(s_off[ae], s_rep_data[k], e[1])) { free(s_rep_data[k]); s_rep_data[k] = NULL; continue; }
            s_rep_off[k] = e[0]; s_rep_n[k] = e[1]; n++;
            fprintf(stderr, "[DOA3++] %s over loadfile.afs entry %u\n", k_replace[k].name, k_replace[k].entry);
        }
    fclose(f);
    fflush(stderr);
    if (n) g_xbox_read_overlay = read_overlay;
    return n > 0;
}

int doa3pp_cos_hair(int k) { return k >= 0 && k < N_PLACE ? k_place[k].hair : 0; }   /* rollback.479 */
int doa3pp_cos_no_sword(int k) { return k >= 0 && k < N_PLACE ? k_place[k].nosword : 0; }   /* 2.0.1.18 */
