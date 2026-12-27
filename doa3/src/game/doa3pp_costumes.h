/* DEAD OR ALIVE 3++ costumes (rollback.474).
 *
 * The 3++ release ships costumes.afs: 74 extra costumes as DOA3 storage
 * costume files ("ayaD0.xpr" + "ayaD0.cat", ... "zacD2"), which a real Xbox
 * loads from its hard disk. GAME > DEAD OR ALIVE 3++ copies the archive into
 * HDD\D_3PP (from the 3++ disc image, or the loose file), and its costumes
 * are served from memory like the DOA2U ones, on 3.1 as on 3++ (rollback.475): each file is
 * named "@3<name>" in the storage-costume name table, the game opens it as
 * T:\@3..., and the kernel's memory-file layer asks this file for the bytes
 * (straight from the archive: they are DOA3 files, nothing is converted).
 *
 * Where each costume goes is Matt's arrangement (k_place in the .c): on a
 * free X / Y / L button of a disc costume, or as a new costume slot (with
 * its own alternates) after the disc costumes and any DOA2U ones.
 *
 * Host-side only: no guest memory is touched in this file. */
#ifndef DOA3PP_COSTUMES_H
#define DOA3PP_COSTUMES_H

#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include "xiso_extract.h"

#define PP3_COS_NAME  "costumes.afs"
#define PP3_COS_SIZE  146941952u
#define PP3_COS_FNV   0xBB949892B7E9A60Cull   /* FNV-1a 64 of the 1.49 file */
#define PP3_COS_CRC   0xD1DB71B2u             /* 2.0.1.28: its CRC32, as the release archive lists it */
#define PP3_NAME_MAX  16                      /* bytes per name-table entry, NUL included */

#ifdef __cplusplus
extern "C" {
#endif

/* HDD\D_3PP\costumes.afs is there with the 1.49 size. */
int doa3pp_costumes_imported(void);
/* [Content] Costumes3PP in doa3_settings.ini (default 1). */
int doa3pp_costumes_enabled(void);
void doa3pp_costumes_set_enabled(int on);
/* Imported on disk AND enabled in settings. */
int doa3pp_costumes_active(void);
/* Import from a 3++ disc image, or from the loose costumes.afs (either is
 * accepted: the file's first bytes tell). Checked by size and hash while
 * it is copied; written as .importing and renamed once it matched.
 * Blocking (a worker thread; poll prog). 1 on success; err explains. */
int doa3pp_costumes_import(const WCHAR *file, XisoProgress *prog, char *err, size_t errlen);
/* Delete HDD\D_3PP\costumes.afs. 1 on success (already gone counts). */
int doa3pp_costumes_remove(char *err, size_t errlen);

/* Read the archive's table (once) and install the memory-file provider.
 * Returns how many of the arrangement's costumes the archive has. */
int doa3pp_cos_init(void);
/* Costume k of the arrangement (0 = first): its character's file prefix
 * ("aya"), COS number (1 = the first costume slot, counting every disc
 * slot), button (0 = the costume itself, 1-3 = X, Y, L), the disc costume
 * id whose model it shares (0xFF: a new model), and its two file names
 * without "T:\" (empty when the archive lacks them). 0 past the end. */
int doa3pp_cos_entry(int k, char prefix[4], int *cos, int *alt, int *proxy,
                     char xpr[PP3_NAME_MAX], char cat[PP3_NAME_MAX]);
/* rollback.475: on DEAD OR ALIVE 3 (JAPAN), 3++'s tin01 / tin02 textures
 * replace Tina's COS.1 / COS.1 X ones (the reads of loadfile.afs get the
 * archive's bytes there; 3++'s own loadfile.afs already has them). 1 when on. */
int doa3pp_cos_replace_on(void);
/* rollback.479: costume k's slot has hairstyle alternates (Matt's list). */
int doa3pp_cos_hair(int k);
int doa3pp_cos_no_sword(int k);   /* 2.0.1.18: entry k is a Kasumi costume without a sword */
/* rollback.481: the archive is open this session (it cannot be replaced). */
int doa3pp_cos_in_use(void);

#ifdef __cplusplus
}
#endif

#endif
