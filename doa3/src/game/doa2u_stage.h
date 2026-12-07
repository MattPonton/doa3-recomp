/* DOA2 Ultimate's Yozakura stage, served from memory (rollback.480).
 *
 * The stage is stage_NC.xpr / sNC_dat.bin, entries of datahdd.afs on the
 * DOA2 Ultimate disc (DOA2.xbe: STAGE_ID_YOZAKURA 0x30, file ids 724 / 725).
 * The player imports datahdd.afs into HDD\D_2U next to the costume archives.
 * The game opens the two files as T:\@2stgNC.xpr and T:\@2sNC_dat.bin; the
 * kernel's memory-file layer (xbox_vfile_provider) hands it these bytes,
 * converted to DOA3's layout the first time they are opened:
 *
 *   stgNC.xpr  objects re-laid from DOA2U's (0xA0-byte header, byte-sized
 *              material records, vertex slot 1) to DOA3's (0x60-byte header,
 *              dword-sized records with strips, vertex stream 2); vertex,
 *              index and texture data as they are.
 *   sNC_dat    section 0: the main ground in DOA3's form {grid, wall vertices
 *              (x, z), wall definitions, end}; sections 1-5: DOA2U's sections
 *              1-5 as they are; section 6: the raised ground (the bridge) in
 *              the same form as section 0.
 *
 * Host-side only: no guest memory is touched in this file. */
#ifndef DOA2U_STAGE_H
#define DOA2U_STAGE_H

#include <stddef.h>
#include <stdint.h>

/* The third DOA2 Ultimate archive (the stages), checked like the other two. */
#define DOA2U_HDD_NAME   "datahdd.afs"
#define DOA2U_HDD_SIZE   267153408u
#define DOA2U_HDD_FNV    0x4952FA68B3A0FB91ull

/* Yozakura's DOA3 stage id: one of the stage ids whose file table row points
 * at dmy.bin (0x4E-0x5D), never loaded by the game itself. */
#define D2S_STAGE_ID     0x58u

/* The two file names, as written in the T: name table (16 bytes each). */
#define D2S_XPR_NAME     "@2stgNC.xpr"
#define D2S_DAT_NAME     "@2sNC_dat.bin"

/* DOA2U's ground for Yozakura (DOA2.xbe 0x140FA0): the main ground and the
 * raised one. Height = (cell & 0xFFF) / 1024 + ref_y + 1, as in DOA3. */
typedef struct D2SGround {
    float cell, ref_y, min_x, min_z, max_x, max_z;
    uint32_t count_x, count_z, walls;
} D2SGround;

#ifdef __cplusplus
extern "C" {
#endif

/* The two grounds, read from the player's DOA2.xbe (doa2u_xbe.h) the first
 * time; NULL when it cannot be read. */
const D2SGround *doa2u_stage_ground(void);

/* datahdd.afs and DOA2.xbe are in HDD\D_2U with the right sizes. */
int doa2u_stage_imported(void);
/* datahdd.afs alone. */
int doa2u_stage_archive_imported(void);
/* Deletes HDD\D_2U\datahdd.afs and DOA2.xbe (a file already gone counts). */
int doa2u_stage_remove(char *err, size_t errlen);
/* Finds the two entries in datahdd.afs and installs the memory-file
 * provider (once). 1 when the stage can be served. */
int doa2u_stage_init(void);

/* rollback.480: Yozakura's Stage Select name and preview from DOA2U's own
 * Stage Select sprites (spStgsel.xpr in datahdd.afs), as linear images: the
 * name as alpha (149 x 14 used, right-aligned like DOA3's names), the preview
 * as B, G, R, A (90 x 64 used). 1 when both were found. */
#define D2S_NAME_W 256
#define D2S_NAME_H 16
#define D2S_PREV_W 128
#define D2S_PREV_H 64
int doa2u_stage_select_art(uint8_t name_a8[D2S_NAME_W * D2S_NAME_H], uint8_t preview_bgra[D2S_PREV_W * D2S_PREV_H * 4]);

/* The converters, for tools and tests too. On success *out is malloc'd. */
int doa2u_stage_convert_xpr(const uint8_t *in, size_t n, uint8_t **out, size_t *out_n, char *err, size_t errlen);
int doa2u_stage_convert_dat(const uint8_t *in, size_t n, uint8_t **out, size_t *out_n, char *err, size_t errlen);

#ifdef __cplusplus
}
#endif

#endif
