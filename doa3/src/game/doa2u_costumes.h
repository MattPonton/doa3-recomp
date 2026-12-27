/* DOA2 Ultimate costumes served from memory (1.0.4).
 *
 * The costumes are files the game never sees on disk: each one has a name
 * "@2<prefix><NN>[.x|.y|.l].<xpr|cat>" in the storage-costume name table, the
 * game opens it as T:\@2..., and the kernel's memory-file layer
 * (xbox_vfile_provider) hands it these bytes.
 *
 * The bytes: the costume's entries in datahdd2.afs / datadvd.afs (imported
 * from the player's disc into HDD\\D), decrypted and converted to DOA3's
 * layout (doa2u_convert.c) the first time the game opens them. For
 * development, DOA3_DOA2U_DEV names a folder of already-converted files
 * named like storage costumes (aya30.xpr + aya30.cat, aya30.x.xpr + ...),
 * used instead.
 *
 * Host-side only: no guest memory is touched in this file. */
#ifndef DOA2U_COSTUMES_H
#define DOA2U_COSTUMES_H

#include <stdint.h>
#include <stddef.h>

#define DOA2U_GROUPS   19   /* the storage-costume character groups (0x302C58) */
#define DOA2U_PER_GRP  96   /* costumes per group */
#define DOA2U_NAME     16   /* bytes per name-table entry, NUL included */

/* The two archives copied from the DOA2 Ultimate disc into HDD\\D (step 2).
 * The same bytes on every region's disc (checked on the US/JP and EU
 * images): size and FNV-1a 64 of the whole file. */
#define DOA2U_DISC_DIR       "DOA2"
#define DOA2U_HDD2_NAME      "datahdd2.afs"
#define DOA2U_HDD2_SIZE      415268864u
#define DOA2U_HDD2_FNV       0x6FB5450E3DC8244Bull
#define DOA2U_DVD_NAME       "datadvd.afs"
#define DOA2U_DVD_SIZE       381280256u
#define DOA2U_DVD_FNV        0x90D3D12BE1CDA438ull

#ifdef __cplusplus
extern "C" {
#endif

/* Both archives are in HDD\\D with the right sizes (checked at import by
 * hash; at boot by size). */
int doa2u_imported(void);
/* [Content] Costumes2U in doa3_settings.ini (default 1). */
int doa2u_costumes_enabled(void);
void doa2u_costumes_set_enabled(int on);
/* Imported on disk AND enabled in settings. */
int doa2u_active(void);
/* Deletes the imported datahdd2.afs and datadvd.afs from HDD\D (Game menu,
 * "Remove costumes"). 1 on success (a file already gone counts); 0 with the
 * reason in err. Costumes converted this session stay until the restart. */
int doa2u_remove(char *err, size_t errlen);

/* What converting a group's DOA2U costumes takes from the player's DOA3 data
 * (doa2u_convert.h): the character's skeleton rows and the loadfile.afs
 * entry of its costume 00 CAT. ok 0 = this group is not converted. */
typedef struct D2GroupRef {
    int ok;
    float skel[17][3];   /* rows 15, 16: the eyes (rb326) */
    unsigned ref_cat_entry, ref_xpr_entry;   /* the costume 00 files */
} D2GroupRef;

/* Find the costumes (once) and install the memory-file provider. prefixes[g]
 * is group g's three-letter file prefix ("zac", ... "gok"; NULL or "" = none).
 * The costumes come from the archives imported into HDD\\D, converted on
 * first use; DOA3_DOA2U_DEV (a folder of already-converted files) replaces
 * them for development. Returns how many costumes were found, alternates
 * not counted. */
int doa2u_init(const char *const prefixes[DOA2U_GROUPS], const D2GroupRef refs[DOA2U_GROUPS]);

/* Costumes of group g (0 when none were found). */
int doa2u_count(int grp);

/* Costume i of group g, option a (0 = the costume itself, 1-3 = its X, Y, L
 * alternate): the file names without "T:\" (each < DOA2U_NAME bytes).
 * Returns 0 when that option does not exist. */
int doa2u_names(int grp, int i, int a, char xpr[DOA2U_NAME], char cat[DOA2U_NAME]);
/* rollback.418: DOA2U files worn as a DOA3 disc costume's X / Y / L (order
 * file "doa3" lines): its DOA3 file number and button; names empty if the
 * file is missing; 0 past the last */
int doa2u_d2_style(int grp, int i);              /* rollback.418/419 */
int doa2u_d3_style(int grp, int k, int *d3num);   /* rollback.419 */
int doa2u_d3_extra(int grp, int i, int *d3num, int *d3alt, char xpr[DOA2U_NAME], char cat[DOA2U_NAME]);
/* Tools of local test builds (see doa2u_costumes.c); otherwise nothing.
 * Called once doa2u_init has run (or was skipped). */
void doa2u_local_tools(void);

/* The two hex digits of costume i's file name (for logs), or -1. */
int doa2u_number(int grp, int i);
/* rollback.393: while DOA3_DOA2U_DEV serves test files, the file names the
 * game has just loaded ("aya64, kas50"), for a notice on screen; 1 when new */
int doa2u_take_notice(char *buf, int cap);

/* rollback.343: entry i of the player's loadfile.afs (HDD\\D), malloc'd
 * (free() it), its size in *n; NULL when it cannot be read. The online
 * menu's pictures come from here, never from files of ours. */
unsigned char *doa3_loadfile_entry(unsigned i, size_t *n);

#ifdef __cplusplus
}
#endif

#endif
