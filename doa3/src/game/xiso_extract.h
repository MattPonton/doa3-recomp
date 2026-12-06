/*
 * xiso_extract.h - first-run asset install from a Dead or Alive 3 disc image.
 *
 * Reads the Xbox XDVDFS filesystem directly (the format extract-xiso
 * handles) from either an .xiso / .xiso.iso or a full redump .iso, checks
 * the image really is the release this port was recompiled from, and copies
 * its files into the assets folder next to the exe.
 */

#ifndef DOA3_XISO_EXTRACT_H
#define DOA3_XISO_EXTRACT_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct XisoProgress {
    volatile LONG64 bytes_done;
    volatile LONG64 bytes_total;
    volatile LONG   files_done;
    volatile LONG   files_total;
    volatile LONG   cancel;           /* set by the caller to abort */
    char            current_name[64]; /* file being written (display only) */
} XisoProgress;

/* Non-zero when every file the game needs is present in assets_dir. */
int xiso_assets_ready(const WCHAR *assets_dir);

/* Validate `image`, extract it into `assets_dir` and verify the result.
 * Blocking; run it on a worker thread and poll `prog`. Returns 1 on success.
 * On failure writes a user-facing explanation to err. */
int xiso_install(const WCHAR *image, const WCHAR *assets_dir,
                 XisoProgress *prog, char *err, size_t errlen);

/* 1.0.4: copy some files of another game's disc image (DOA2 Ultimate's
 * costume archives) into dst_dir under their own names. `path` is the file's
 * path inside the image ("DOA2\\datahdd2.afs"); each must have exactly
 * `size` bytes and FNV-1a 64 `fnv`, checked while it is copied. A file is
 * written as <name>.importing and renamed only once it matched, so a failed
 * or cancelled import leaves nothing that looks imported. Blocking. `what`
 * names the game in messages. */
typedef struct XisoWanted {
    const char *path;
    unsigned int size;
    unsigned long long fnv;
} XisoWanted;
int xiso_import(const WCHAR *image, const XisoWanted *want, int n, const WCHAR *dst_dir,
                const char *what, XisoProgress *prog, char *err, size_t errlen);

/* rollback.437: look at files in a disc image without copying them. For each
 * probe, `path` (as in XisoWanted) is looked up: found, size, and with `hash`
 * set the FNV-1a 64 of the whole file. Returns 0 (err filled) only when the
 * file is not a readable Xbox disc image; a missing file is found = 0. */
typedef struct XisoProbe {
    const char *path;
    int hash;               /* 1: fnv; 2: fnv and the bytes in data (malloc'd; the caller frees) */
    int found;
    unsigned int size;
    unsigned long long fnv;
    unsigned char *data;
} XisoProbe;
int xiso_probe(const WCHAR *image, XisoProbe *p, int n, const char *what, char *err, size_t errlen);

#ifdef __cplusplus
}
#endif

#endif /* DOA3_XISO_EXTRACT_H */
