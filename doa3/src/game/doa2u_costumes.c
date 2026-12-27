/* DOA2 Ultimate costumes served from memory (1.0.4). See doa2u_costumes.h. */
#include "doa2u_costumes.h"
#include "doa2u_convert.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doa3_version.h"
#include "video_settings.h"

/* kernel.h (kept out: this file is host-only) */
typedef const unsigned char *(*xbox_vfile_provider)(const char *xbox_path, uint32_t *size);
void xbox_vfile_set_provider(xbox_vfile_provider fn);
int xbox_vfile_in_use(const unsigned char *data);   /* kernel_bridge.c */
const wchar_t *xbox_path_doa2u_dir(void);  /* kernel_path.c: HDD\D_2U (rollback.436) */
void xbox_path_disc_file(const wchar_t *name, wchar_t *out, size_t cap);   /* kernel_path.c, rollback.441 */

/* Groups whose conversion has been checked against the Python converter
 * (doa2u_work/tools/doau2doa3.py): only these come from the archives. The
 * others follow as their alternates and skeletons are worked out. */
static const char *const k_from_afs[] = {
    "aya", "kte", "jan", "zac", "tin", "ryu", "kas", "gen", "hik", "bay", "bas", "lei", "sam", "kor",
};

/* DOA2U file prefixes that are another name in DOA3 (DOA2U's "bay" is
 * Bayman, DOA3's "sam"; DOA3's "bay" is Leon, DOA2U's "leo"). */
static const char *const k_alias[][2] = {
    { "ein", "kte" }, { "hel", "hik" }, { "leo", "bay" }, { "bay", "sam" },
};

enum { SRC_NONE, SRC_DEV, SRC_AFS };

/* an AFS archive's table */
typedef struct {
    const char *name;
    uint32_t n;
    uint32_t *off, *size;
    char (*names)[33];
} Afs;

typedef struct {
    int num;                      /* the NN of the file name */
    unsigned char have[4][2];     /* option a: [0] xpr, [1] cat found */
    int afs[4], ent[4][2];        /* SRC_AFS: archive and entries */
    unsigned char *data[4][2];    /* loaded / converted on first open */
    uint32_t size[4][2];
    unsigned char failed[4];      /* conversion failed: not tried again */
    unsigned last[4];             /* when option a was last opened (s_tick) */
    unsigned char style;          /* rollback.418: its X / Y / L are 1 colours, 2 hairstyles (order file), 0 not said */
} d2_costume;

static char s_prefix[DOA2U_GROUPS][4];
static d2_costume s_cos[DOA2U_GROUPS][DOA2U_PER_GRP];
static int s_n[DOA2U_GROUPS];
static D2GroupRef s_ref[DOA2U_GROUPS];
static unsigned char *s_refcat[DOA2U_GROUPS];
static size_t s_refcat_n[DOA2U_GROUPS];
static char s_dir[MAX_PATH];
static int s_src;
static int s_done;
static Afs s_afs[2] = { { DOA2U_HDD2_NAME }, { DOA2U_DVD_NAME } };
static const char k_opt[4] = { 0, 'x', 'y', 'l' };

static int hexv(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c |= 0x20;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}
static int ieq(const char *a, const char *b, int n)
{
    int i;
    for (i = 0; i < n; i++) if ((a[i] | 0x20) != (b[i] | 0x20) || !a[i] || !b[i]) return 0;
    return 1;
}
/* "<prefix><NN>[.x|.y|.l].<xpr|cat>" -> group, NN, option, ext (0 xpr, 1 cat) */
static int parse_name(const char *nm, int *grp, int *num, int *opt, int *ext)
{
    int g, h1, h2, len = (int)strlen(nm);
    const char *e;
    for (g = 0; g < DOA2U_GROUPS; g++)
        if (s_prefix[g][0] && ieq(nm, s_prefix[g], 3)) break;
    if (g >= DOA2U_GROUPS || len < 9) return 0;
    h1 = hexv(nm[3]); h2 = hexv(nm[4]);
    if (h1 < 0 || h2 < 0 || nm[5] != '.') return 0;
    *opt = 0;
    e = nm + 6;
    if (strlen(e) == 5 && e[1] == '.') {   /* x.xpr */
        int c = e[0] | 0x20;
        *opt = c == 'x' ? 1 : c == 'y' ? 2 : c == 'l' ? 3 : -1;
        if (*opt < 0) return 0;
        e += 2;
    }
    if (strlen(e) != 3) return 0;
    if (ieq(e, "xpr", 3)) *ext = 0;
    else if (ieq(e, "cat", 3)) *ext = 1;
    else return 0;
    *grp = g; *num = h1 * 16 + h2;
    return 1;
}
/* rollback.418: DOA2U files worn as a DOA3 disc costume's X / Y / L (the
 * order file's "doa3" lines): not in the DOA2U list; num = the DOA2U disc
 * number (as hex digits), d3num / d3alt = the DOA3 file and button */
#define D2_EXT_MAX 32
static d2_costume s_ext[DOA2U_GROUPS][D2_EXT_MAX];
static int s_next[DOA2U_GROUPS], s_ext_d3[DOA2U_GROUPS][D2_EXT_MAX][2];
static d2_costume *find(int grp, int num)
{
    int i;
    for (i = 0; i < s_n[grp]; i++) if (s_cos[grp][i].num == num) return &s_cos[grp][i];
    for (i = 0; i < s_next[grp]; i++) if (s_ext[grp][i].num == num) return &s_ext[grp][i];
    return NULL;
}
/* DOA2U's character select lists a character's costumes in its own order,
 * not the files' (Matt): k_order[file number] = place in the list, 1 first,
 * the file number read as decimal ("aya13" -> 13; num holds the digits as
 * hex, 0x13). Files not in a table follow, by number. */
static const struct { const char *prefix; unsigned char order[32]; } k_order[] = {
    { "aya", { 2, 3, 1, 4, 5, 6, 7, 8, 9, 10, 11, 15, 13, 17, 16, 14, 18, 19, 20, 12 } },
};
static int s_sort_grp;
/* rollback.416 (Matt: trying orders): DOA3_DOA2U_ORDER = a text file, one line
 * a character: its three letters, then file numbers in the order wanted
 * ("lei 05 01 02"). Those come first; the rest follow in the usual order.
 * Local only: it changes which costume a slot number names, so it is not read
 * in a netplay session (DOA3_DOA2U_ORDER_TEST.bat sets it). */
static unsigned char s_user_order[DOA2U_GROUPS][256];   /* [num] = place, 1 first */
/* rollback.417 (Matt: a costume as another's palette): "02/05/07/09" = 02
 * with 05 on X, 07 on Y, 09 on L; "-" or nothing keeps that button's own
 * alternate ("02/-/07"). A costume moved onto another leaves the list. */
static struct { int grp, base, alt[3]; } s_user_alt[256];
/* rollback.418: "doa2 lei 20/37/21/38 19/39 ...": the group's DOA2U list
 * built from DOA2U disc files (numbers as on the disc), base/X/Y/L */
static int s_disc_row[DOA2U_GROUPS][64][4], s_disc_nrow[DOA2U_GROUPS];
static unsigned char s_disc_col[DOA2U_GROUPS][64];   /* a trailing '*': the alternates are colours */
/* rollback.419: "doa3" tokens with alternates: the DOA3 costume's file
 * number and 1 colours ('*') / 2 hairstyles */
static int s_d3_style[DOA2U_GROUPS][32][2], s_nd3_style[DOA2U_GROUPS];
static int s_user_nalt;
static unsigned char s_user_line[DOA2U_GROUPS];   /* rollback.420: a plain line lists the group's costumes */
static int order_num(const char *t, size_t n)
{
    int d = 0;
    size_t i;
    if (!n || n > 2) return -1;
    for (i = 0; i < n; i++) { if (t[i] < '0' || t[i] > '9') return -1; d = d * 10 + (t[i] - '0'); }
    return (d / 10) * 16 + d % 10;   /* "05" -> 0x05, as the file names read */
}
/* rollback.421: Matt's DOA3_DOA2U_ORDER.txt (rollback.420), the order every
 * build uses; same syntax (see the release folder's DOA3_DOA2U_ORDER.txt) */
static const char *const k_builtin_order[] = {
    "zac 00 01/05 06/02 03 04 07",
    "tin 01 02/03/13 05 08/04/10 06 07 15 09 16 12 14",
    "jan 00/01 02 03 04/07 05 06",
    "doa3 kte 00 01/_04 02/_02",   /* rollback.422: Ein's DOA2U 04 / 02 as hairstyles of DOA3 01 / 02 */
    "doa2 kte 00 01 03 05 06",
    "ryu 06 00/01 02/03 04/05 07 08",
    "kas 00 01 02 03 06 16 07 08 19 09 10 11 12 15 14 17 13 18",
    "doa3 kas 12/13/11/_45 15/16/14/_44",   /* rollback.423/424: DOA2U kas05 / kas04's low ponytail on L of DOA3 12 / 15 (the same outfits) */
    "gen 01/04/00 02 03 05/06 07",
    "hik 00 02 04 07/05 08 06 12 13 10 11",
    "bay 00 01 02 04/06 05",
    "bas 00 01 02 04/03 05 07 06",
    "doa3 lei 00/01/02/03* 04/_43/_23 05 06/_27",
    "doa2 lei 20/37/21/38* 19/39 02/22 11/31 04/24 06/46/66/26 05/45/65/25 10/50/70/30 08/28 12/32 09/29 14/34 16/36 13/33 15/35",
    "aya 02 01/00 03/04 05 06 07 08/17 09 10/12 19 15 11 14 13 16 18",
    "sam 02/00 01 03 06 05",
    "doa3 kor 05/04* 02/_02 09 10/11*",
    "doa2 kor 00 07 14/15* 06 08 09/11* 10",
};
/* One line of the order (rollback.421: from the built-in order or a file). */
static void order_line(char *line, const char *from)
{
    char *t = strtok(line, " \t\r\n,");
    int g, place = 1, mode = 0;   /* 0: converted numbers; 2: "doa2" disc numbers; 3: "doa3" disc costumes */
    if (t && !_stricmp(t, "doa2")) { mode = 2; t = strtok(NULL, " \t\r\n,"); }
    else if (t && !_stricmp(t, "doa3")) { mode = 3; t = strtok(NULL, " \t\r\n,"); }
    if (!t || t[0] == '#' || strlen(t) != 3) return;
    for (g = 0; g < DOA2U_GROUPS; g++) if (s_prefix[g][0] && !_stricmp(s_prefix[g], t)) break;
    if (g == DOA2U_GROUPS) return;
    if (mode) {   /* rollback.418 */
        while ((t = strtok(NULL, " \t\r\n,")) != NULL) {
            char *part[4] = { t, NULL, NULL, NULL };
            int np = 1, pi, num[4], col = 0;
            char *sl;
            size_t tl = strlen(t);
            if (tl && t[tl - 1] == '*') { t[tl - 1] = 0; col = 1; }
            while (np < 4 && (sl = strchr(part[np - 1], '/')) != NULL) { *sl = 0; part[np++] = sl + 1; }
            for (pi = 0; pi < 4; pi++) {
                const char *pt = pi < np ? part[pi] : "";
                int und = pt[0] == '_';
                num[pi] = order_num(pt + und, strlen(pt + und));
                if (mode == 3 && pi > 0 && num[pi] >= 0 && !und) num[pi] = -2;   /* a DOA3 file: the disc's own */
            }
            if (num[0] < 0) continue;
            /* rollback.419: DOA3's own files are numbered in decimal by
             * costume id (Hitomi kor10 = id 0x0A), DOA2U's are not ids */
            if (mode == 3) num[0] = (num[0] >> 4) * 10 + (num[0] & 15);
            if (mode == 2) {
                if (s_disc_nrow[g] < 64) {
                    for (pi = 0; pi < 4; pi++) s_disc_row[g][s_disc_nrow[g]][pi] = num[pi] < 0 ? -1 : num[pi];
                    s_disc_col[g][s_disc_nrow[g]] = (unsigned char)col;
                    s_disc_nrow[g]++;
                }
            } else {
                if (np > 1 && s_nd3_style[g] < 32) {
                    s_d3_style[g][s_nd3_style[g]][0] = num[0];
                    s_d3_style[g][s_nd3_style[g]][1] = col ? 1 : 2;
                    s_nd3_style[g]++;
                }
                for (pi = 1; pi < 4; pi++)
                    if (num[pi] >= 0 && s_next[g] < D2_EXT_MAX) {
                        s_ext_d3[g][s_next[g]][0] = num[0]; s_ext_d3[g][s_next[g]][1] = pi;
                        memset(&s_ext[g][s_next[g]], 0, sizeof s_ext[g][0]);
                        s_ext[g][s_next[g]].num = num[pi];
                        s_next[g]++;
                    }
            }
        }
        fprintf(stderr, "[DOA2U] %s: %s line read from %s\n", s_prefix[g], mode == 2 ? "doa2" : "doa3", from);
        fflush(stderr);
        return;
    }
    while ((t = strtok(NULL, " \t\r\n,")) != NULL && place < 255) {
        const char *sl = strchr(t, '/');
        int num = order_num(t, sl ? (size_t)(sl - t) : strlen(t)), a2;
        if (num < 0) continue;
        if (!s_user_order[g][num]) s_user_order[g][num] = (unsigned char)place++;
        if (sl && s_user_nalt < 256) {
            s_user_alt[s_user_nalt].grp = g; s_user_alt[s_user_nalt].base = num;
            for (a2 = 0; a2 < 3; a2++) {
                const char *nx;
                s_user_alt[s_user_nalt].alt[a2] = -1;
                if (!sl) continue;
                sl++;
                nx = strchr(sl, '/');
                s_user_alt[s_user_nalt].alt[a2] = order_num(sl, nx ? (size_t)(nx - sl) : strlen(sl));
                sl = nx;
            }
            s_user_nalt++;
        }
    }
    s_user_line[g] = 1;
    fprintf(stderr, "[DOA2U] %s: order from %s (%d listed; the rest hidden)\n", s_prefix[g], from, place - 1);
    fflush(stderr);
}
/* rollback.421 (Matt): the order is built in (k_builtin_order, his
 * DOA3_DOA2U_ORDER.txt); DOA3_DOA2U_ORDER names a file to use instead
 * (offline only). */
static void read_user_order(void)
{
    const char *path = getenv("DOA3_DOA2U_ORDER");
    char line[512];
    FILE *f;
    extern int xbox_path_netplay_profile(void);
    if (path && *path && xbox_path_netplay_profile()) {
        fprintf(stderr, "[DOA2U] DOA3_DOA2U_ORDER ignored in a netplay session (the built-in order is used)\n");
        fflush(stderr);
        path = NULL;
    }
    if (path && *path) {
        if ((f = fopen(path, "r")) != NULL) {
            while (fgets(line, sizeof line, f)) order_line(line, path);
            fclose(f);
            return;
        }
        fprintf(stderr, "[DOA2U] could not open the order file %s; the built-in order is used\n", path);
        fflush(stderr);
    }
    {
        size_t k;
        for (k = 0; k < sizeof k_builtin_order / sizeof k_builtin_order[0]; k++) {
            strncpy(line, k_builtin_order[k], sizeof line - 1);
            line[sizeof line - 1] = 0;
            order_line(line, "the built-in order");
        }
    }
}
static int sort_key_default(int num)
{
    size_t k;
    int dec = (num >> 4) * 10 + (num & 15);
    if (s_src == SRC_AFS && (num >> 4) <= 9 && (num & 15) <= 9 && dec < 32)
        for (k = 0; k < sizeof k_order / sizeof k_order[0]; k++)
            if (!strcmp(s_prefix[s_sort_grp], k_order[k].prefix) && k_order[k].order[dec])
                return k_order[k].order[dec];
    return 1000 + num;
}
static int sort_key(int num)
{
    if (num >= 0 && num < 256 && s_user_order[s_sort_grp][num]) return s_user_order[s_sort_grp][num];
    return 500 + sort_key_default(num);   /* listed ones first (places 1-255) */
}
static int by_num(const void *a, const void *b)
{
    return sort_key(((const d2_costume *)a)->num) - sort_key(((const d2_costume *)b)->num);
}

/* ── files in HDD\D_2U (rollback.436; HDD\D before) ──────────────────────────────────────────────────────── */
static int disc_path(const char *name, wchar_t *out, size_t cap)
{
    /* rollback.438: DOA3's own loadfile.afs (the reference costumes) stays in
     * HDD\D; rb436 looked for it in D_2U too, so every conversion failed and
     * the costume select waited forever (Matt: Kasumi's COS.23) */
    const wchar_t *d;
    if (!_stricmp(name, "loadfile.afs")) {   /* rollback.441: the running version's (3++: HDD\\D_3PP) */
        xbox_path_disc_file(L"loadfile.afs", out, cap);
        return out[0] != 0;
    }
    d = xbox_path_doa2u_dir();
    if (!d) return 0;
    return _snwprintf_s(out, cap, _TRUNCATE, L"%s\\%S", d, name) > 0;
}
static FILE *disc_open(const char *name)
{
    wchar_t p[MAX_PATH];
    FILE *f = NULL;
    if (!disc_path(name, p, MAX_PATH) || _wfopen_s(&f, p, L"rb")) return NULL;
    return f;
}
static int file_has_size(const char *name, uint32_t size)
{
    wchar_t p[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!disc_path(name, p, MAX_PATH) || !GetFileAttributesExW(p, GetFileExInfoStandard, &fa)) return 0;
    return !(fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fa.nFileSizeHigh == 0 && fa.nFileSizeLow == size;
}
int doa2u_imported(void)
{
    return file_has_size(DOA2U_HDD2_NAME, DOA2U_HDD2_SIZE) && file_has_size(DOA2U_DVD_NAME, DOA2U_DVD_SIZE);
}
static volatile LONG g_d2cos_loaded;
static volatile LONG g_d2cos_on = 1;
static void d2cos_load_enabled(void)
{
    if (g_d2cos_loaded) return;
    g_d2cos_on = GetPrivateProfileIntA("Content", "Costumes2U", 1, doa3_settings_ini_path()) != 0;
    g_d2cos_loaded = 1;
}
int doa2u_costumes_enabled(void)
{
    d2cos_load_enabled();
    return g_d2cos_on != 0;
}
void doa2u_costumes_set_enabled(int on)
{
    d2cos_load_enabled();
    g_d2cos_on = on ? 1 : 0;
    WritePrivateProfileStringA("Content", "Costumes2U", g_d2cos_on ? "1" : "0", doa3_settings_ini_path());
}
int doa2u_active(void)
{
    return doa2u_imported() && doa2u_costumes_enabled();
}
int doa2u_remove(char *err, size_t errlen)
{
    static const char *const names[2] = { DOA2U_HDD2_NAME, DOA2U_DVD_NAME };
    int i;
    for (i = 0; i < 2; i++) {
        wchar_t p[MAX_PATH];
        DWORD le;
        if (!disc_path(names[i], p, MAX_PATH)) {
            _snprintf_s(err, errlen, _TRUNCATE, "The game's D_2U folder could not be found.");
            return 0;
        }
        if (DeleteFileW(p)) continue;
        le = GetLastError();
        if (le == ERROR_FILE_NOT_FOUND || le == ERROR_PATH_NOT_FOUND) continue;
        if (le == ERROR_ACCESS_DENIED || le == ERROR_PRIVILEGE_NOT_HELD)
            _snprintf_s(err, errlen, _TRUNCATE, "The costumes could not be removed: permission to change "
                        "the game's folder was denied. Check that %s is not read-only and that the "
                        "game is not in Program Files or any other protected folder.", names[i]);
        else if (le == ERROR_SHARING_VIOLATION || le == ERROR_LOCK_VIOLATION)
            _snprintf_s(err, errlen, _TRUNCATE, "%s in the game's D_2U folder is in use by another program. "
                        "Close it and try again.", names[i]);
        else if (le == ERROR_WRITE_PROTECT)
            _snprintf_s(err, errlen, _TRUNCATE, "The costumes could not be removed: the drive the game "
                        "is on is write-protected.");
        else
            _snprintf_s(err, errlen, _TRUNCATE, "The costumes could not be removed (%s, error %lu).", names[i], le);
        return 0;
    }
    return 1;
}
static int read_at(FILE *f, uint32_t off, void *buf, uint32_t n)
{
    return _fseeki64(f, (__int64)off, SEEK_SET) == 0 && fread(buf, 1, n, f) == n;
}

/* An AFS archive's table: "AFS\0", u32 count, count x (u32 offset, u32 size),
 * then (u32 offset, u32 size) of the name table -- or, when that is zero,
 * the same pair just before the first file. Names are 0x30-byte records
 * whose first 32 bytes are the name. */
static int afs_read(Afs *a, int want_names)
{
    FILE *f = disc_open(a->name);
    uint32_t hdr[2], i, nt[2], *tab = NULL;
    char *names = NULL;
    int ok = 0;
    if (!f) return 0;
    if (!read_at(f, 0, hdr, 8) || hdr[0] != 0x00534641u || (a->n = hdr[1]) == 0 || a->n > 100000) goto out;
    tab = (uint32_t *)malloc((size_t)a->n * 8 + 8);
    if (!tab || !read_at(f, 8, tab, a->n * 8 + 8)) goto out;
    a->off = (uint32_t *)malloc(4 * (size_t)a->n);
    a->size = (uint32_t *)malloc(4 * (size_t)a->n);
    if (!a->off || !a->size) goto out;
    for (i = 0; i < a->n; i++) { a->off[i] = tab[2 * i]; a->size[i] = tab[2 * i + 1]; }
    if (want_names) {
        nt[0] = tab[a->n * 2]; nt[1] = tab[a->n * 2 + 1];
        if (!nt[0] && tab[0] >= 8 && !read_at(f, tab[0] - 8, nt, 8)) goto out;
        if (!nt[0] || nt[1] < a->n * 0x30u || nt[1] >= 0x1000000u) goto out;
        names = (char *)malloc(nt[1]);
        a->names = (char (*)[33])malloc(33 * (size_t)a->n);
        if (!names || !a->names || !read_at(f, nt[0], names, nt[1])) goto out;
        for (i = 0; i < a->n; i++) { memcpy(a->names[i], names + 0x30 * i, 32); a->names[i][32] = 0; }
    }
    ok = 1;
out:
    free(names);
    free(tab);
    fclose(f);
    return ok;
}
static unsigned char *afs_entry(const char *archive, const Afs *a, uint32_t i, size_t *n)
{
    FILE *f;
    unsigned char *b;
    if (i >= a->n || a->size[i] == 0 || a->size[i] > (64u << 20)) return NULL;
    f = disc_open(archive);
    if (!f) return NULL;
    b = (unsigned char *)malloc(a->size[i]);
    if (b && !read_at(f, a->off[i], b, a->size[i])) { free(b); b = NULL; }
    fclose(f);
    if (b) *n = a->size[i];
    return b;
}

/* ── conversion ─────────────────────────────────────────────────────────── */
static Afs s_lf = { "loadfile.afs" };
static unsigned char *loadfile_entry(uint32_t i, size_t *n)
{
    static int s_read;
    if (!s_read) { s_read = 1; if (!afs_read(&s_lf, 1)) s_lf.n = 0; }   /* rb308: names too */
    return afs_entry(s_lf.name, &s_lf, i, n);
}
unsigned char *doa3_loadfile_entry(unsigned i, size_t *n) { return loadfile_entry(i, n); }   /* rollback.343 */
static int afs_find(const Afs *a, const char *name);
/* rb309: how many morph targets a DOA3 CAT's LNK container holds (section C;
 * the header words are obfuscated unless word 1 is 0x14): every channel's
 * target count summed, 0 without LNK */
static uint32_t rd32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t lnk_targets(const unsigned char *d, size_t n)
{
    uint32_t h[5], key, nch, i, sum = 0, t;
    const unsigned char *C;
    size_t cn;
    if (!d || n < 20) return 0;
    for (i = 0; i < 5; i++) h[i] = rd32(d + 4 * i);
    key = h[1] == 0x14 ? 0 : h[0] >> 5;
    for (i = 1; i < 5; i++) { h[i] ^= key; key = (uint32_t)(((uint64_t)key * 5 & 0xFFFFFFFFu) / 7); }
    if (h[3] >= n || h[4] > n || h[4] < h[3] + 0x18) return 0;
    C = d + h[3]; cn = h[4] - h[3];
    if (memcmp(C, "LNK", 4)) return 0;
    t = rd32(C + 0x10);
    if (t + 4 > cn) return 0;
    nch = rd32(C + t);
    for (i = 0; i < nch && i < 64 && t + 8 + 4 * i <= cn; i++) {
        int32_t o = (int32_t)rd32(C + t + 4 + 4 * i);
        if (o < 0 || (size_t)t + (uint32_t)o + 4 > cn) continue;
        sum += rd32(C + t + (uint32_t)o);
    }
    return sum;
}
/* The morph reference (face and hand poses): the character's DOA3 costume
 * with the most morph targets, costume 00 (the table's) on ties. Hitomi's
 * kor00 is her cinematic-only model with no morphs, and kor01's mouth has
 * 2 targets where kor02.. have 7 (her converted costumes did not talk in
 * intros): she gets kor02. Everyone else's costume 00 already has the most.
 * s_ref_xpr_alt: the same costume's XPR for fallback() (-1: costume 00). */
static int s_ref_xpr_alt[DOA2U_GROUPS] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static const unsigned char *ref_cat(int grp, size_t *n)
{
    if (!s_refcat[grp]) {
        s_refcat[grp] = loadfile_entry(s_ref[grp].ref_cat_entry, &s_refcat_n[grp]);
        if (!s_refcat[grp]) {
            fprintf(stderr, "[DOA2U] %s: could not read the DOA3 costume 00 CAT (loadfile.afs entry %u)\n",
                    s_prefix[grp], s_ref[grp].ref_cat_entry);
            fflush(stderr);
        } else {
            uint32_t best = lnk_targets(s_refcat[grp], s_refcat_n[grp]);
            int nn;
            for (nn = 0; nn < 20; nn++) {
                char nm[16], nx[16];
                int e, ex;
                unsigned char *d;
                size_t dn = 0;
                uint32_t sc;
                snprintf(nm, sizeof nm, "%s%02d.cat", s_prefix[grp], nn);
                snprintf(nx, sizeof nx, "%s%02d.xpr", s_prefix[grp], nn);
                if ((e = afs_find(&s_lf, nm)) < 0 || (uint32_t)e == s_ref[grp].ref_cat_entry) continue;
                if ((ex = afs_find(&s_lf, nx)) < 0) continue;
                d = loadfile_entry((uint32_t)e, &dn);
                sc = lnk_targets(d, dn);
                if (sc <= best) { free(d); continue; }
                free(s_refcat[grp]);
                s_refcat[grp] = d; s_refcat_n[grp] = dn; best = sc;
                s_ref_xpr_alt[grp] = ex;
                fprintf(stderr, "[DOA2U] %s: face and hand poses follow %s (%u morph targets)\n", s_prefix[grp], nm, sc);
                fflush(stderr);
            }
        }
    }
    *n = s_refcat_n[grp];
    return s_refcat[grp];
}
static int convert(int grp, d2_costume *c, int opt)
{
    static char log[8192];
    char err[256];
    unsigned char *x, *k, *xo, *co;
    size_t xn = 0, kn = 0, xon, con;
    D2ConvertIn in;
    LARGE_INTEGER t0, t1, fq;
    char sfx[4];
    int ok;
    const Afs *a = &s_afs[c->afs[opt]];
    QueryPerformanceCounter(&t0);
    x = afs_entry(a->name, a, (uint32_t)c->ent[opt][0], &xn);
    k = afs_entry(a->name, a, (uint32_t)c->ent[opt][1], &kn);
    if (!x || !k || !doa2u_decrypt(x, xn, 0) || !doa2u_decrypt(k, kn, 1)) {
        fprintf(stderr, "[DOA2U] %s%02X: could not read it from %s\n", s_prefix[grp], c->num, a->name);
        fflush(stderr);
        free(x); free(k);
        return 0;
    }
    memset(&in, 0, sizeof in);
    in.xpr = x; in.xpr_n = xn; in.cat = k; in.cat_n = kn;
    memcpy(in.skel, s_ref[grp].skel, sizeof in.skel);
    in.ref_cat = ref_cat(grp, &in.ref_cat_n);
    {   /* rb307: DOA2.xbe's FIGHTER_ID for this group (its built-in material
         * records); DOA3's group prefixes, k_alias read backwards */
        static const struct { const char *p; int id; } k_fid[] = {
            { "zac", 0 }, { "tin", 1 }, { "jan", 2 }, { "kte", 3 }, { "ryu", 4 }, { "kas", 5 },
            { "gen", 6 }, { "hik", 7 }, { "bay", 8 }, { "bas", 9 }, { "lei", 12 }, { "aya", 13 },
            { "kor", 21 }, { "sam", 24 },
        };
        int f;
        for (f = 0; f < (int)(sizeof k_fid / sizeof k_fid[0]); f++)
            if (!strcmp(s_prefix[grp], k_fid[f].p)) in.doau_fighter = k_fid[f].id + 1;
    }
    /* rb377: per-costume hip blend (Matt, hip tests 2026-11-28): Helena's
     * bare-legged hel10 / hel11 keep DOA2U's own hip weights; everyone else
     * gets the hip fade (0.15 tuned on Ayane; 0.25 since rb394). (rb384 gave Gultigargar's
     * bare-thighed list DOA2U's own weights; rb392 undid it: Matt found the
     * fade better on all of them, DOA3_DOA2U_THIGHS_TEST.bat.) */
    if (!strcmp(s_prefix[grp], "hik") && opt == 0 && (c->num == 0x10 || c->num == 0x11)) in.doau_hip_blend = 1;
    /* rb396 (Matt and Gultigargar, after rb395 thickened every skirt's thigh
     * capsules): only these skirts clipped into the thigh; hel13, kor14,
     * kor15, lei15 (and its alternate lei35) */
    if ((!strcmp(s_prefix[grp], "hik") && c->num == 0x13) ||
        (!strcmp(s_prefix[grp], "kor") && (c->num == 0x14 || c->num == 0x15)) ||
        (!strcmp(s_prefix[grp], "lei") && c->num == 0x15)) in.skirt_grow = 1;
    if (!strcmp(s_prefix[grp], "lei")) in.hand_point = 1;   /* rb415: the finger wag (11-pose DOAU hands only) */
    if (!strcmp(s_prefix[grp], "aya")) {   /* picked by rendering both pose sets (doau2doa3.py) */
        static const int k_aya_hands[12] = { 12, 3, 1, 0, 10, 8, 9, 7, 5, 0, 6, 7 };
        in.hand_map = k_aya_hands; in.hand_map_n = 12;
    }
    ok = in.ref_cat && doa2u_convert(&in, &xo, &xon, &co, &con, err, sizeof err, log, sizeof log);
    free(x); free(k);
    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&fq);
    snprintf(sfx, sizeof sfx, opt ? ".%c" : "", k_opt[opt]);
    if (!ok) {
        fprintf(stderr, "[DOA2U] %s%02X%s: conversion failed: %s\n", s_prefix[grp], c->num, sfx,
                in.ref_cat ? err : "no reference CAT");
        fflush(stderr);
        return 0;
    }
    c->data[opt][0] = xo; c->size[opt][0] = (uint32_t)xon;
    c->data[opt][1] = co; c->size[opt][1] = (uint32_t)con;
    fprintf(stderr, "[DOA2U] %s%02X%s converted in %.0f ms: %zu + %zu bytes\n%s", s_prefix[grp], c->num, sfx,
            (t1.QuadPart - t0.QuadPart) * 1000.0 / fq.QuadPart, xon, con, log);
    fflush(stderr);
    return 1;
}
/* A costume that could not be converted gets the character's DOA3 costume
 * 00 instead, so the game never opens a file that is not there. */
static int fallback(int grp, d2_costume *c, int opt)
{
    size_t xn = 0, kn = 0;
    /* rb309: the morph reference's costume when it is not costume 00
     * (Hitomi's costume 00 is a cinematic-only model) */
    unsigned char *x, *k;
    size_t rn;
    (void)ref_cat(grp, &rn);
    if (s_ref_xpr_alt[grp] >= 0) {
        x = loadfile_entry((uint32_t)s_ref_xpr_alt[grp], &xn);
        k = (unsigned char *)malloc(rn ? rn : 1);
        if (k && s_refcat[grp]) { memcpy(k, s_refcat[grp], rn); kn = rn; } else { free(k); k = NULL; }
    } else {
        x = loadfile_entry(s_ref[grp].ref_xpr_entry, &xn); k = loadfile_entry(s_ref[grp].ref_cat_entry, &kn);
    }
    if (!x || !k) { free(x); free(k); return 0; }
    c->data[opt][0] = x; c->size[opt][0] = (uint32_t)xn;
    c->data[opt][1] = k; c->size[opt][1] = (uint32_t)kn;
    fprintf(stderr, "[DOA2U] %s%02X: showing a DOA3 costume in its place\n", s_prefix[grp], c->num);
    fflush(stderr);
    return 1;
}

/* Converted costumes kept in memory (rb294): with every character's
 * costumes (248 with the alternates, about 2.3 MB each) a session that
 * looks at all of them would hold over 500 MB. Before a conversion, the
 * least recently opened ones beyond D2_KEEP are freed, unless an open
 * memory file still reads from them; a freed one is converted again when
 * it is next opened (about 10 ms since 2.0.1.15, was 20). */
#define D2_KEEP 32
static unsigned s_tick;
static void cache_trim(const d2_costume *keep, int keep_opt)
{
    for (;;) {
        int g, i, a, held = 0, bg = -1, bi = 0, ba = 0;
        unsigned best = 0;
        for (g = 0; g < DOA2U_GROUPS; g++)
            for (i = 0; i < s_n[g]; i++)
                for (a = 0; a < 4; a++) {
                    d2_costume *c = &s_cos[g][i];
                    if (!c->data[a][0] && !c->data[a][1]) continue;
                    held++;
                    if (c == keep && a == keep_opt) continue;
                    if (xbox_vfile_in_use(c->data[a][0]) || xbox_vfile_in_use(c->data[a][1])) continue;
                    if (bg < 0 || c->last[a] < best) { bg = g; bi = i; ba = a; best = c->last[a]; }
                }
        if (held < D2_KEEP || bg < 0) return;
        {   d2_costume *c = &s_cos[bg][bi];
            free(c->data[ba][0]); free(c->data[ba][1]);
            c->data[ba][0] = c->data[ba][1] = NULL;
            c->size[ba][0] = c->size[ba][1] = 0;
        }
    }
}

/* rollback.393: the test files just loaded, for a notice on screen. Names
 * loaded within 3 s of each other go in one notice (both players' at a
 * fight's start); the costume select loads them too. */
static char s_notice[240];
static int s_notice_all = -1;   /* rollback.416: DOA3_DOA2U_NOTICE=1, every DOA2U costume */
static volatile LONG s_notice_n;
static DWORD s_notice_t;
static void notice_add(const char *base)
{
    char nm[DOA2U_NAME + 4];
    size_t k, at;
    DWORD now = GetTickCount();
    snprintf(nm, sizeof nm, "%s", base);
    k = strlen(nm);
    if (k > 4 && !_stricmp(nm + k - 4, ".xpr")) nm[k - 4] = 0;
    if (s_notice_n && now - s_notice_t < 3000 && s_notice[0]) {
        if (strstr(s_notice, nm)) { s_notice_t = now; return; }
        at = strlen(s_notice);
        if (at + strlen(nm) + 3 < sizeof s_notice) snprintf(s_notice + at, sizeof s_notice - at, ", %s", nm);
    } else snprintf(s_notice, sizeof s_notice, "%s loaded: %s", s_src == SRC_DEV ? "Test costume" : "DOA2U costume", nm);
    s_notice_t = now;
    InterlockedIncrement(&s_notice_n);
}
int doa2u_take_notice(char *buf, int cap)
{
    static LONG s_seen;
    LONG n = s_notice_n;
    if (n == s_seen || !buf || cap <= 0) return 0;
    s_seen = n;
    snprintf(buf, (size_t)cap, "%s", s_notice);
    return 1;
}

/* kernel memory-file provider: path "...\@2aya30.x.xpr" */
static const unsigned char *provide(const char *xbox_path, uint32_t *size)
{
    const char *base = xbox_path, *p;
    int grp, num, opt, ext;
    d2_costume *c;
    for (p = xbox_path; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') base = p + 1;
    if (base[0] != '@' || base[1] != '2' || !parse_name(base + 2, &grp, &num, &opt, &ext)) return NULL;
    c = find(grp, num);
    if (!c || !c->have[opt][0] || !c->have[opt][1]) return NULL;
    if (!c->data[opt][ext] && s_src == SRC_AFS) {
        cache_trim(c, opt);
        if (c->failed[opt] || !convert(grp, c, opt)) {
            /* (a fallback freed by cache_trim is loaded again) */
            c->failed[opt] = 1;
            if (!fallback(grp, c, opt)) return NULL;
        }
    }
    if (!c->data[opt][ext] && s_src == SRC_DEV) {
        char path[MAX_PATH];
        FILE *f;
        long n;
        unsigned char *buf;
        snprintf(path, sizeof path, "%s\\%s", s_dir, base + 2);
        f = fopen(path, "rb");
        if (!f) {
            fprintf(stderr, "[DOA2U] could not open %s\n", path);
            fflush(stderr);
            return NULL;
        }
        fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
        buf = n > 0 ? (unsigned char *)malloc((size_t)n) : NULL;
        if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) {
            fclose(f); free(buf);
            fprintf(stderr, "[DOA2U] could not read %s\n", path);
            fflush(stderr);
            return NULL;
        }
        fclose(f);
        c->data[opt][ext] = buf; c->size[opt][ext] = (uint32_t)n;
        fprintf(stderr, "[DOA2U] %s: %ld bytes in memory\n", base + 2, n);
        fflush(stderr);
    }
    if (!c->data[opt][ext]) return NULL;
    if (s_notice_all < 0) { const char *e = getenv("DOA3_DOA2U_NOTICE"); s_notice_all = e && *e && *e != '0'; }
    if (s_src == SRC_DEV && ext == 0) notice_add(base + 2);   /* rollback.393 */
    else if (s_notice_all && ext == 0) {
        /* rollback.416: which file, its place in the character's DOA2U list,
         * and the DOA2U disc file it came from */
        char lab[120], src[40] = "";
        int place = c >= s_cos[grp] && c < s_cos[grp] + s_n[grp] ? (int)(c - s_cos[grp]) + 1 : 0;
        if (s_src == SRC_AFS && c->afs[opt] >= 0 && c->afs[opt] < 2 && c->ent[opt][0] >= 0 && (uint32_t)c->ent[opt][0] < s_afs[c->afs[opt]].n) {
            char an[33];
            size_t al;
            memcpy(an, s_afs[c->afs[opt]].names[c->ent[opt][0]], 33); an[32] = 0;
            al = strlen(an);
            if (al > 4 && !_stricmp(an + al - 4, ".xpr")) an[al - 4] = 0;
            snprintf(src, sizeof src, ", DOA2U %s", an);
        }
        if (place) snprintf(lab, sizeof lab, "%.*s (#%d of %d%s)", (int)(strlen(base + 2) > 4 ? strlen(base + 2) - 4 : strlen(base + 2)), base + 2, place, s_n[grp], src);
        else snprintf(lab, sizeof lab, "%.*s (on a DOA3 costume%s)", (int)(strlen(base + 2) > 4 ? strlen(base + 2) - 4 : strlen(base + 2)), base + 2, src);
        notice_add(lab);
    }
    c->last[opt] = ++s_tick;
    *size = c->size[opt][ext];
    return c->data[opt][ext];
}

static d2_costume *add(int grp, int num)
{
    d2_costume *c = find(grp, num);
    if (c) return c;
    if (s_n[grp] >= DOA2U_PER_GRP) return NULL;
    c = &s_cos[grp][s_n[grp]++];
    memset(c, 0, sizeof *c);
    c->num = num;
    return c;
}

static int scan_dev(void)
{
    char pat[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    DWORD n = GetEnvironmentVariableA("DOA3_DOA2U_DEV", s_dir, sizeof s_dir);
    if (!n || n >= sizeof s_dir) { s_dir[0] = 0; return 0; }
    while (n && (s_dir[n - 1] == '\\' || s_dir[n - 1] == '/')) s_dir[--n] = 0;
    snprintf(pat, sizeof pat, "%s\\*.*", s_dir);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "[DOA2U] DOA3_DOA2U_DEV=%s: no files there\n", s_dir);
        fflush(stderr);
        return 0;
    }
    do {
        int grp, num, opt, ext;
        d2_costume *c;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (strlen(fd.cFileName) + 2 >= DOA2U_NAME) continue;   /* "@2" + name must fit */
        if (!parse_name(fd.cFileName, &grp, &num, &opt, &ext)) continue;
        if ((c = add(grp, num)) != NULL) c->have[opt][ext] = 1;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return 1;
}

/* An entry of an archive by name ("kas52.xpr"), -1 if none. */
static int afs_find(const Afs *a, const char *name)
{
    uint32_t i;
    size_t len = strlen(name);
    for (i = 0; i < a->n; i++)
        if (strlen(a->names[i]) == len && ieq(a->names[i], name, (int)len)) return (int)i;
    return -1;
}
/* Option `opt` of costume c from datadvd.afs's "<doau><NN>" (NN decimal);
 * both files needed. */
static void dvd_opt(d2_costume *c, int opt, const char *doau, int nn)
{
    char nx[16], nc[16];
    int ex, ec;
    if (nn < 0 || nn > 99) return;
    snprintf(nx, sizeof nx, "%s%02d.xpr", doau, nn);
    snprintf(nc, sizeof nc, "%s%02d.cat", doau, nn);
    ex = afs_find(&s_afs[1], nx); ec = afs_find(&s_afs[1], nc);
    if (ex < 0 || ec < 0) return;
    c->have[opt][0] = c->have[opt][1] = 1; c->afs[opt] = 1; c->ent[opt][0] = ex; c->ent[opt][1] = ec;
}
/* Kasumi's and Lei Fang's alternates are hairstyles, in datadvd.afs
 * (DOAU_NOTES.md, Matt's decisions 2026-11-25; the file numbers are decimal):
 *   Kasumi n: A = ponytail n+20, X = braid n+60, Y = hair down n (the
 *     datahdd2 file), L = low ponytail n+40. kas12 (the hat) has no
 *     ponytail: A = low ponytail 52, X = braid 72, L none. kas18: A = 38,
 *     no braid or low ponytail. (kas32/58/78 in datadvd.afs are copies of
 *     kas00/kas18 standing in for the missing ones: never used.)
 *   Lei Fang n: A = n, X = n+20, Y = n+40, L = n+60, where they exist. */
static void dvd_alternates(void)
{
    int g, i;
    for (g = 0; g < DOA2U_GROUPS; g++) {
        int kas = !strcmp(s_prefix[g], "kas"), lei = !strcmp(s_prefix[g], "lei");
        if (!kas && !lei) continue;
        for (i = 0; i < s_n[g]; i++) {
            d2_costume *c = &s_cos[g][i];
            int n = (c->num >> 4) * 10 + (c->num & 15);
            if ((c->num >> 4) > 9 || (c->num & 15) > 9 || n > 19) continue;
            if (lei) {
                dvd_opt(c, 1, "lei", n + 20); dvd_opt(c, 2, "lei", n + 40); dvd_opt(c, 3, "lei", n + 60);
                continue;
            }
            /* Kasumi: the datahdd2 file (hair down) becomes Y */
            c->have[2][0] = c->have[0][0]; c->have[2][1] = c->have[0][1];
            c->afs[2] = c->afs[0]; c->ent[2][0] = c->ent[0][0]; c->ent[2][1] = c->ent[0][1];
            c->have[0][0] = c->have[0][1] = 0;
            if (n == 12) { dvd_opt(c, 0, "kas", 52); dvd_opt(c, 1, "kas", 72); }
            else if (n == 18) dvd_opt(c, 0, "kas", 38);
            else { dvd_opt(c, 0, "kas", n + 20); dvd_opt(c, 1, "kas", n + 60); dvd_opt(c, 3, "kas", n + 40); }
            if (!c->have[0][0] || !c->have[0][1]) {   /* no ponytail file: hair down stays the costume */
                c->have[0][0] = c->have[2][0]; c->have[0][1] = c->have[2][1];
                c->afs[0] = c->afs[2]; c->ent[0][0] = c->ent[2][0]; c->ent[0][1] = c->ent[2][1];
                c->have[2][0] = c->have[2][1] = 0;
            }
        }
    }
}
/* The archives' costumes, for the groups in k_from_afs: datahdd2.afs's
 * "<prefix><NN>.xpr/.cat" (two hex digits). Numbers from 0xA0 ("ayaA0" in
 * datadvd.afs) are DOA3's own booster pack costumes, already on the DOA3
 * disc and unlockable there: never imported. */
static int scan_afs(void)
{
    int a;
    uint32_t i;
    if (!doa2u_imported()) return 0;
    for (a = 0; a < 2; a++)
        if (!afs_read(&s_afs[a], 1)) {
            fprintf(stderr, "[DOA2U] %s: could not read its table\n", s_afs[a].name);
            fflush(stderr);
            return 0;
        }
    for (i = 0; i < s_afs[0].n; i++) {
        char nm[33];
        int grp, num, opt, ext, k, ok = 0;
        d2_costume *c;
        memcpy(nm, s_afs[0].names[i], 33);
        for (k = 0; k < (int)(sizeof k_alias / sizeof k_alias[0]); k++)
            if (ieq(nm, k_alias[k][0], 3)) { memcpy(nm, k_alias[k][1], 3); break; }
        if (!parse_name(nm, &grp, &num, &opt, &ext) || opt) continue;
        for (k = 0; k < (int)(sizeof k_from_afs / sizeof k_from_afs[0]); k++) ok |= !strcmp(s_prefix[grp], k_from_afs[k]);
        if (!ok || !s_ref[grp].ok || num >= 0xA0) continue;
        if ((c = add(grp, num)) == NULL) continue;
        c->have[0][ext] = 1; c->afs[0] = 0; c->ent[0][ext] = (int)i;
    }
    dvd_alternates();
    return 1;
}

/* rollback.418: a DOA2U disc file "<doau prefix><NN>.xpr/.cat" in either
 * archive, NN as on the disc (num: its digits as hex) */
static int disc_file(int grp, int num, int *afs, int ent[2])
{
    char nx[16], nc[16];
    const char *doau = s_prefix[grp];
    int k, a;
    for (k = 0; k < (int)(sizeof k_alias / sizeof k_alias[0]); k++)
        if (!strcmp(k_alias[k][1], s_prefix[grp])) { doau = k_alias[k][0]; break; }
    snprintf(nx, sizeof nx, "%s%02X.xpr", doau, num);
    snprintf(nc, sizeof nc, "%s%02X.cat", doau, num);
    for (a = 0; a < 2; a++) {
        int ex = afs_find(&s_afs[a], nx), ec = afs_find(&s_afs[a], nc);
        if (ex >= 0 && ec >= 0) { *afs = a; ent[0] = ex; ent[1] = ec; return 1; }
    }
    return 0;
}
static void set_disc_opt(int grp, d2_costume *c, int opt, int num)
{
    int afs, ent[2];
    if (!disc_file(grp, num, &afs, ent)) {
        fprintf(stderr, "[DOA2U] order file: %s disc file %02X not found\n", s_prefix[grp], num);
        return;
    }
    c->have[opt][0] = c->have[opt][1] = 1; c->afs[opt] = afs; c->ent[opt][0] = ent[0]; c->ent[opt][1] = ent[1];
}
static void apply_disc_rows(void)
{
    int g, r, a, e;
    for (g = 0; g < DOA2U_GROUPS; g++) {
        if (!s_prefix[g][0]) continue;
        if (s_disc_nrow[g]) {
            int place = 1;
            s_n[g] = 0;
            memset(s_user_order[g], 0, sizeof s_user_order[g]);
            for (r = 0; r < s_disc_nrow[g]; r++) {
                d2_costume *c;
                if (find(g, s_disc_row[g][r][0])) {
                    fprintf(stderr, "[DOA2U] order file: %s disc file %02X listed twice\n", s_prefix[g], s_disc_row[g][r][0]);
                    continue;
                }
                if ((c = add(g, s_disc_row[g][r][0])) == NULL) break;
                for (a = 0; a < 4; a++) if (s_disc_row[g][r][a] >= 0) set_disc_opt(g, c, a, s_disc_row[g][r][a]);
                if (s_disc_row[g][r][1] >= 0 || s_disc_row[g][r][2] >= 0 || s_disc_row[g][r][3] >= 0)
                    c->style = s_disc_col[g][r] ? 1 : 2;   /* rollback.419: hairstyles unless '*' */
                if (c->num < 256 && !s_user_order[g][c->num]) s_user_order[g][c->num] = (unsigned char)place++;
            }
            fprintf(stderr, "[DOA2U] %s: list built from the order file's doa2 line (%d costumes)\n", s_prefix[g], s_n[g]);
        }
        for (e = 0; e < s_next[g]; e++) {
            d2_costume *c = &s_ext[g][e];
            int n = c->num;
            set_disc_opt(g, c, 0, n);
            if (c->have[0][0])
                fprintf(stderr, "[DOA2U] order file: DOA2U disc %s%02X on %c of the DOA3 costume %s%02d\n", s_prefix[g], n,
                        "XYL"[s_ext_d3[g][e][1] - 1], s_prefix[g], s_ext_d3[g][e][0]);
        }
    }
    fflush(stderr);
}
/* rollback.418: the DOA2U files worn on DOA3 disc costumes (i: 0..), their
 * DOA3 file number and button (1 X, 2 Y, 3 L); 0 past the last */
int doa2u_d3_extra(int grp, int i, int *d3num, int *d3alt, char xpr[DOA2U_NAME], char cat[DOA2U_NAME])
{
    const d2_costume *c;
    if (grp < 0 || grp >= DOA2U_GROUPS || i < 0 || i >= s_next[grp]) return 0;
    c = &s_ext[grp][i];
    *d3num = s_ext_d3[grp][i][0]; *d3alt = s_ext_d3[grp][i][1];
    if (!c->have[0][0] || !c->have[0][1]) { xpr[0] = cat[0] = 0; return 1; }
    snprintf(xpr, DOA2U_NAME, "@2%s%02X.xpr", s_prefix[grp], c->num);
    snprintf(cat, DOA2U_NAME, "@2%s%02X.cat", s_prefix[grp], c->num);
    return 1;
}

int doa2u_init(const char *const prefixes[DOA2U_GROUPS], const D2GroupRef refs[DOA2U_GROUPS])
{
    int g, total = 0;
    if (s_done) {
        for (g = 0; g < DOA2U_GROUPS; g++) total += s_n[g];
        return total;
    }
    s_done = 1;
    for (g = 0; g < DOA2U_GROUPS; g++) {
        s_prefix[g][0] = 0;
        if (prefixes[g] && strlen(prefixes[g]) == 3) memcpy(s_prefix[g], prefixes[g], 4);
        s_ref[g] = refs[g];
    }
    read_user_order();   /* rollback.416 (before the sort; after the prefixes) */
    if (scan_dev()) s_src = SRC_DEV;
    else if (scan_afs()) {
        s_src = SRC_AFS;
        fprintf(stderr, "[DOA2U] imported from the DOA2 Ultimate disc: " DOA2U_HDD2_NAME " (%u entries) and "
                DOA2U_DVD_NAME " (%u entries) in the D_2U folder\n", s_afs[0].n, s_afs[1].n);
        fflush(stderr);
    }
    if (s_src == SRC_AFS) apply_disc_rows();   /* rollback.418 */
    if (s_src == SRC_AFS) {   /* rollback.417: the order file's alternates */
        int u;
        static const char kBtn[3] = { 'X', 'Y', 'L' };
        for (u = 0; u < s_user_nalt; u++) {
            int gg = s_user_alt[u].grp, a2, e2;
            d2_costume *A = find(gg, s_user_alt[u].base);
            if (!A) continue;
            for (a2 = 0; a2 < 3; a2++) {
                d2_costume *B;
                if (s_user_alt[u].alt[a2] < 0) continue;
                B = find(gg, s_user_alt[u].alt[a2]);
                if (!B || B == A || !B->have[0][0] || !B->have[0][1]) {
                    fprintf(stderr, "[DOA2U] order file: %s%02x on %c of %s%02x: no such costume\n",
                            s_prefix[gg], s_user_alt[u].alt[a2], kBtn[a2], s_prefix[gg], s_user_alt[u].base);
                    continue;
                }
                A->afs[a2 + 1] = B->afs[0];
                for (e2 = 0; e2 < 2; e2++) { A->have[a2 + 1][e2] = 1; A->ent[a2 + 1][e2] = B->ent[0][e2]; }
                A->failed[a2 + 1] = 0;
                B->have[0][0] = 0;   /* leaves the list below (with its own alternates) */
                fprintf(stderr, "[DOA2U] order file: %s%02x is now %c of %s%02x\n", s_prefix[gg], s_user_alt[u].alt[a2],
                        kBtn[a2], s_prefix[gg], s_user_alt[u].base);
            }
        }
        fflush(stderr);
    }
    for (g = 0; g < DOA2U_GROUPS; g++) {
        int i, k = 0;
        /* a costume needs its own xpr + cat; alternates need both too */
        for (i = 0; i < s_n[g]; i++) {
            const d2_costume *c = &s_cos[g][i];
            if (!c->have[0][0] || !c->have[0][1]) continue;
            /* rollback.420 (Matt): a costume the order file's line leaves
             * out is not shown (with its alternates); a doa2 line sets the
             * order the same way */
            if ((s_user_line[g] || s_disc_nrow[g]) && (c->num >= 256 || !s_user_order[g][c->num])) {
                fprintf(stderr, "[DOA2U] order file: %s%02x not listed, hidden\n", s_prefix[g], c->num);
                continue;
            }
            s_cos[g][k++] = *c;
        }
        s_n[g] = k;
        s_sort_grp = g;
        qsort(s_cos[g], (size_t)k, sizeof(d2_costume), by_num);
        total += k;
        if (k) {
            int alts = 0, a;
            for (i = 0; i < k; i++)
                for (a = 1; a < 4; a++) alts += s_cos[g][i].have[a][0] && s_cos[g][i].have[a][1];
            fprintf(stderr, "[DOA2U] %s: %d costume(s), %d alternate(s), %s\n", s_prefix[g], k, alts,
                    s_src == SRC_DEV ? s_dir : "converted from the archives on first use");
            fflush(stderr);
        }
    }
    if (total) xbox_vfile_set_provider(provide);
    return total;
}

int doa2u_count(int grp)
{
    return grp >= 0 && grp < DOA2U_GROUPS ? s_n[grp] : 0;
}

int doa2u_names(int grp, int i, int a, char xpr[DOA2U_NAME], char cat[DOA2U_NAME])
{
    const d2_costume *c;
    if (grp < 0 || grp >= DOA2U_GROUPS || i < 0 || i >= s_n[grp] || a < 0 || a > 3) return 0;
    c = &s_cos[grp][i];
    if (!c->have[a][0] || !c->have[a][1]) return 0;
    if (a) {
        snprintf(xpr, DOA2U_NAME, "@2%s%02X.%c.xpr", s_prefix[grp], c->num, k_opt[a]);
        snprintf(cat, DOA2U_NAME, "@2%s%02X.%c.cat", s_prefix[grp], c->num, k_opt[a]);
    } else {
        snprintf(xpr, DOA2U_NAME, "@2%s%02X.xpr", s_prefix[grp], c->num);
        snprintf(cat, DOA2U_NAME, "@2%s%02X.cat", s_prefix[grp], c->num);
    }
    return 1;
}

/* rollback.418/419: what the order file says DOA2U costume i's alternates
 * are: 1 colours ('*'), 2 hairstyles (a doa2 line without '*'), 0 nothing */
int doa2u_d2_style(int grp, int i)
{
    return grp >= 0 && grp < DOA2U_GROUPS && i >= 0 && i < s_n[grp] ? s_cos[grp][i].style : 0;
}
/* rollback.419: the order file's doa3 tokens with alternates (k: 0..): the
 * DOA3 costume's file number and 1 colours / 2 hairstyles; -1 past the last */
int doa2u_d3_style(int grp, int k, int *d3num)
{
    if (grp < 0 || grp >= DOA2U_GROUPS || k < 0 || k >= s_nd3_style[grp]) return -1;
    *d3num = s_d3_style[grp][k][0];
    return s_d3_style[grp][k][1];
}

int doa2u_number(int grp, int i)
{
    return grp >= 0 && grp < DOA2U_GROUPS && i >= 0 && i < s_n[grp] ? s_cos[grp][i].num : -1;
}

/* Tools of local test builds (doa2u_local.inc, not in the repository);
 * without it, doa2u_local_tools does nothing. */
#if defined(__has_include)
#if __has_include("doa2u_local.inc")
#define DOA2U_HAVE_LOCAL_TOOLS 1
#include "doa2u_local.inc"
#endif
#endif
#ifndef DOA2U_HAVE_LOCAL_TOOLS
void doa2u_local_tools(void) {}
#endif
