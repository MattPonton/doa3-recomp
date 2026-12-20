/*
 * rar_extract.h - reading files out of a RAR archive (2.0.1.28).
 *
 * The DEAD OR ALIVE 3++ team release the mod as a RAR (RAR5) archive of its
 * files. These read one with UnRAR (third_party/unrar, the UnRAR license),
 * linked static through its unrar.dll interface. Extract only.
 */
#ifndef DOA3_RAR_EXTRACT_H
#define DOA3_RAR_EXTRACT_H

#include <windows.h>
#include "xiso_extract.h"   /* XisoProgress, XisoWanted */

#ifdef __cplusplus
extern "C" {
#endif

/* 1 when the file starts with a RAR signature (RAR 1.5-4 or RAR5). */
int rar_is_archive(const WCHAR *path);

/* One file in an archive, from its header (nothing is unpacked). */
typedef struct RarEntry {
    char name[MAX_PATH];        /* its path in the archive, '\\' between folders */
    unsigned long long size;    /* unpacked */
    unsigned int crc;           /* CRC32 of the unpacked file, when has_crc */
    int has_crc;
} RarEntry;

/* The archive's files (folders left out), up to max. Returns how many there
 * are (may exceed max), or -1 with err filled when it is not a readable RAR
 * archive. `what` names the game in messages. */
int rar_list(const WCHAR *arc, RarEntry *e, int max, const char *what, char *err, size_t errlen);
/* The entry named `name` among e[0..n), matched on its path, or on its file
 * name alone when `name` has no folder. NULL when there is none. */
const RarEntry *rar_find(const RarEntry *e, int n, const char *name);

/* Unpack one file into memory (malloc'd; the caller frees), refusing one
 * over `max` bytes. Returns 1, or 0 with err filled. */
int rar_read(const WCHAR *arc, const char *name, size_t max, unsigned char **data, size_t *size,
             const char *what, char *err, size_t errlen);

/* xiso_import's twin for a RAR archive: each wanted file (matched as
 * rar_find does) must have its size, is written as <name>.importing in
 * dst_dir while its FNV-1a 64 is taken, and renamed only once every file
 * matched. Blocking: run on a worker thread and poll prog. */
int rar_import(const WCHAR *arc, const XisoWanted *want, int n, const WCHAR *dst_dir,
               const char *what, XisoProgress *prog, char *err, size_t errlen);

#ifdef __cplusplus
}
#endif

#endif
