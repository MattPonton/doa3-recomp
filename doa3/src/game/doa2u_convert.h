/* DOA2 Ultimate character XPR + CAT -> DOA3 layout (1.0.4).
 *
 * A C port of doa2u_work/tools/doau2doa3.py with the options the converted
 * costumes were made with (--skel, --hip-fade=0.15, --ref-cat; cloth,
 * joints, leg joints, glow and reflection on). Same bytes out as the Python
 * tool for the same input. Plain C, no OS calls: the caller supplies the
 * archive entries and the two DOA3 references, both read from the player's
 * own DOA3 data:
 *   skel    the character's bone offsets, rows 0-14 (x, y, z), from the
 *           DOA3 executable's skeleton table (DOA2U and DOA3 share them),
 *           and rows 15/16, its eyes (Leifang's and Kasumi's differ)
 *   ref_cat the character's DOA3 costume 00 CAT (face morph channels and
 *           the morph parameters table come from it)
 */
#ifndef DOA2U_CONVERT_H
#define DOA2U_CONVERT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Decrypt a DOA2U .xpr (is_cat 0) or .cat (1) in place. Returns 0 when the
 * data does not look like one. */
int doa2u_decrypt(uint8_t *d, size_t n, int is_cat);

typedef struct D2ConvertIn {
    const uint8_t *xpr; size_t xpr_n;   /* decrypted */
    const uint8_t *cat; size_t cat_n;   /* decrypted */
    float skel[17][3];   /* rows 15, 16: the eyes (rb326; zero = left as they are) */
    const uint8_t *ref_cat; size_t ref_cat_n;   /* NULL: no face morphs */
    /* DOA3 hand pose k <- DOAU pose hand_map[k] (Ayane's was picked by
     * rendering both sets); NULL: each DOA3 pose takes the DOAU pose whose
     * motion matches it best (the reference CAT's own pose count) */
    const int *hand_map; int hand_map_n;
    /* rb307: DOA2.xbe's FIGHTER_ID + 1 (0 = none): its built-in material
     * records (everyone's, then the fighter's) follow the CAT's own */
    int doau_fighter;
    /* rb377: 1 = the hips keep DOAU's own skin weights; 0 = the 0.15 hip
     * fade every costume gets (Ayane's mid-thigh, aya22). A per-costume
     * value like rb285's aya06 skirt: Matt picked DOA2U's own blend for
     * Helena's bare-legged hel10/hel11. */
    int doau_hip_blend;
    int skirt_grow;   /* rb396: this costume's skirt thigh capsules 0.5 cm thicker */
    int hand_point;   /* rb415: build DOA3 hand poses 11 / 12 (index finger out) from DOAU fist + open (Lei Fang) */
} D2ConvertIn;

/* Converts. On success *xpr_out / *cat_out are malloc'd (free() them) and 1
 * is returned; on failure 0 and `err` says why. `log` (may be NULL) gets the
 * converter's summary lines. */
int doa2u_convert(const D2ConvertIn *in, uint8_t **xpr_out, size_t *xpr_n,
                  uint8_t **cat_out, size_t *cat_n, char *err, size_t errlen,
                  char *log, size_t loglen);
/* rb305: the DOAU -> DOA3 frame of bone b (row-major 3x3, v3 = R v; the
 * identity for bones that keep DOAU's frame). */
void doa2u_limb_frame(int b, float R[9]);

#ifdef __cplusplus
}
#endif

#endif
