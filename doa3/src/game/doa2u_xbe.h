/* DOA2 Ultimate's own executable, DOA2.xbe, read from the player's disc.
 *
 * The DOA2U import copies it from the disc image's root into HDD\D_2U next
 * to the three archives. Whatever the DOA2U costumes and the Yozakura stage
 * take from DOA2U's code and tables (stage tables, lights, fog, skeleton
 * rows, material records, the river's vertex shader...) is read from it here
 * at run time, by the address it has in DOA2.xbe: none of DOA2U's data is
 * part of this program.
 *
 * Host-side only: no guest memory is touched in this file. */
#ifndef DOA2U_XBE_H
#define DOA2U_XBE_H

#include <stddef.h>
#include <stdint.h>

/* On the disc: the image's root (not the DOA2 folder the archives are in). */
#define DOA2U_XBE_NAME   "DOA2.xbe"
#define DOA2U_XBE_SIZE   8228864u
#define DOA2U_XBE_FNV    0xC41B3B1159968AC9ull

#ifdef __cplusplus
extern "C" {
#endif

/* HDD\D_2U\DOA2.xbe is there with the right size. */
int doa2u_xbe_imported(void);
/* Deletes it (a file already gone counts). */
int doa2u_xbe_remove(char *err, size_t errlen);
/* Loads and checks it (size and FNV-1a 64) the first time; 1 when it can be
 * read. Thread-safe; later calls return the first answer. */
int doa2u_xbe_load(void);
/* `n` bytes at virtual address `va` of DOA2.xbe (inside one section's
 * initialised data), or NULL when it is not loaded or the range is not. */
const void *doa2u_xbe_at(uint32_t va, uint32_t n);
/* Copies them out: 1 on success, 0 (out zeroed) otherwise. */
int doa2u_xbe_read(uint32_t va, void *out, uint32_t n);
uint32_t doa2u_xbe_u32(uint32_t va);   /* 0 when unreadable */
float doa2u_xbe_f32(uint32_t va);      /* 0 when unreadable */

#ifdef __cplusplus
}
#endif

#endif
