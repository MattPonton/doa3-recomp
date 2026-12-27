/* Runtime XBE layout for single-executable multi-region builds (JAPAN + EUROPE).
 *
 * Replaces per-region compile-time gen/xbe_layout.h headers so one DOA3.exe
 * runs JAPAN, DOA3++, and EUROPE without separate region DLLs.
 * Call doa3_xbe_layout_select(is_pal) right after doa3_version_boot() and
 * before xbox_MemoryLayoutInit(). */
#ifndef DOA3_XBE_LAYOUT_H
#define DOA3_XBE_LAYOUT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Doa3ExtraSection {
    const char *name;
    uint32_t va;
    uint32_t raw_size;
    uint32_t raw_offset;
} Doa3ExtraSection;

typedef struct Doa3XbeLayout {
    int is_pal;
    const char *release;
    const char *region;
    const char *md5;
    uint32_t title_id;
    uint64_t xbe_fnv64;
    uint32_t entry_point;
    uint32_t image_end;

    uint32_t text_vsize, text_raw_size;
    uint32_t rdata_va, rdata_vsize, rdata_raw_size;
    uint32_t data_va, data_vsize, data_raw_size;

    uint32_t fake_tls_va, fake_rwdata_va, kernel_data_va, stack_base;
    uint32_t kernel_thunk_addr;
    uint32_t crt_xi_lo, crt_xi_hi, crt_xc_lo, crt_xc_hi;
    uint32_t crt_locktable, crt_cs_buffer;
    uint32_t d3d_pdevice_va;

    uint32_t sec_text_end;
    uint32_t sec_d3d_va, sec_d3d_end;
    uint32_t sec_d3dx_va, sec_d3dx_end;
    uint32_t sec_xgrph_va, sec_xgrph_end;
    uint32_t sec_dsound_va, sec_dsound_end;
    uint32_t sec_psgsfd00_va, sec_psgsfd00_end;
    uint32_t sec_psgsfdi_va, sec_psgsfdi_end;
    uint32_t sec_psgsfdb_va, sec_psgsfdb_end;
    uint32_t sec_psgsfdp_va, sec_psgsfdp_end;
    uint32_t sec_xpp_va, sec_xpp_end;
    uint32_t sec_rdata_end, sec_data_end;
    uint32_t sec_dolby_va, sec_dolby_end;
    uint32_t sec_xtimage_va, sec_xtimage_end;

    uint32_t seh_prolog, seh_epilog, ftol2;

    const Doa3ExtraSection *extra_sections;
    int extra_section_count;
} Doa3XbeLayout;

extern const Doa3XbeLayout *g_doa3_layout;
void doa3_xbe_layout_select(int is_pal);
uint32_t doa3_eu_va(uint32_t jp_va);

#ifdef __cplusplus
}
#endif

/* Both JAPAN (3.1) and EUROPE (3.2) are built into the same executable. */
#define DOA3_XBE_ID_JAPAN   1
#define DOA3_XBE_ID_3_1     1
#define DOA3_XBE_ID_EUROPE  1
#define DOA3_XBE_ID_MULTI   1
#define DOA3_IS_PAL()       (g_doa3_layout->is_pal != 0)
#define DOA3_VA(jp_va)      (DOA3_IS_PAL() ? doa3_eu_va((uint32_t)(jp_va)) : (uint32_t)(jp_va))

/* Constants identical across JAPAN and EUROPE */
#define DOA3_XBE_FILE_SIZE        4218880u
#define DOA3_IMAGE_BASE           0x00010000u
#define DOA3_TEXT_VA              0x00011000u
#define DOA3_TEXT_RAW_OFFSET      0x00001000u
#define DOA3_RDATA_RAW_OFFSET     0x0020B000u
#define DOA3_DATA_RAW_OFFSET      0x00246000u
#define DOA3_SEC_TEXT_VA          0x00011000u
#define DOA3_CRT_LOCKTABLE_N      36
#define DOA3_D3D_VBLANK_EVENT_OFS 0x2430u
#define DOA3_D3D_VBLANK_COUNT_OFS 0x245Cu
#define DOA3_KERNEL_THUNK_COUNT   116
#define DOA3_KERNEL_THUNK_ORDINALS \
    190, 289, 236, 219, 226, 187, 211, 202, 184, 199, \
    217, 233, 218, 198, 232, 200, 196, 178, 165, 164, \
    171, 301,  49, 215, 203, 336, 335, 337, 323, 325, \
    354, 207,  24, 356,  40,  67, 166, 180, 182, 179, \
      5, 128, 305, 156, 304,  16, 225, 234,  99, 294, \
    277, 250, 143, 246, 259, 124, 144, 231, 224, 302, \
    238, 258, 255, 161, 129,  65,  14, 145, 159, 113, \
    107,  74,  95, 169, 170, 149,  97, 269, 291,  17, \
     83,  87,  81, 359, 358, 125, 322, 360, 279, 327, \
    328,  44, 160,  47,  98, 109, 151, 173, 175, 119, \
    176,   1,   2,   3,   4,   8,  46, 100, 168, 142, \
    139,  23,  15, 137, 153, 312,

/* Per-region fields resolved at runtime via g_doa3_layout */
#define DOA3_XBE_RELEASE          (g_doa3_layout->release)
#define DOA3_XBE_REGION           (g_doa3_layout->region)
#define DOA3_XBE_MD5              (g_doa3_layout->md5)
#define DOA3_TITLE_ID             (g_doa3_layout->title_id)
#define DOA3_XBE_FNV64            (g_doa3_layout->xbe_fnv64)
#define DOA3_ENTRY_POINT          (g_doa3_layout->entry_point)
#define DOA3_IMAGE_END            (g_doa3_layout->image_end)

#define DOA3_TEXT_VSIZE           (g_doa3_layout->text_vsize)
#define DOA3_TEXT_RAW_SIZE        (g_doa3_layout->text_raw_size)
#define DOA3_RDATA_VA             (g_doa3_layout->rdata_va)
#define DOA3_RDATA_VSIZE          (g_doa3_layout->rdata_vsize)
#define DOA3_RDATA_RAW_SIZE       (g_doa3_layout->rdata_raw_size)
#define DOA3_DATA_VA              (g_doa3_layout->data_va)
#define DOA3_DATA_VSIZE           (g_doa3_layout->data_vsize)
#define DOA3_DATA_RAW_SIZE        (g_doa3_layout->data_raw_size)

#define DOA3_FAKE_TLS_VA          (g_doa3_layout->fake_tls_va)
#define DOA3_FAKE_RWDATA_VA       (g_doa3_layout->fake_rwdata_va)
#define DOA3_KERNEL_DATA_VA       (g_doa3_layout->kernel_data_va)
#define DOA3_STACK_BASE           (g_doa3_layout->stack_base)
#define DOA3_KERNEL_THUNK_ADDR    (g_doa3_layout->kernel_thunk_addr)

#define DOA3_CRT_XI_LO            (g_doa3_layout->crt_xi_lo)
#define DOA3_CRT_XI_HI            (g_doa3_layout->crt_xi_hi)
#define DOA3_CRT_XC_LO            (g_doa3_layout->crt_xc_lo)
#define DOA3_CRT_XC_HI            (g_doa3_layout->crt_xc_hi)
#define DOA3_CRT_LOCKTABLE        (g_doa3_layout->crt_locktable)
#define DOA3_CRT_CS_BUFFER        (g_doa3_layout->crt_cs_buffer)
#define DOA3_D3D_PDEVICE_VA       (g_doa3_layout->d3d_pdevice_va)

#define DOA3_SEC_TEXT_END         (g_doa3_layout->sec_text_end)
#define DOA3_SEC_D3D_VA           (g_doa3_layout->sec_d3d_va)
#define DOA3_SEC_D3D_END          (g_doa3_layout->sec_d3d_end)
#define DOA3_SEC_D3DX_VA          (g_doa3_layout->sec_d3dx_va)
#define DOA3_SEC_D3DX_END         (g_doa3_layout->sec_d3dx_end)
#define DOA3_SEC_XGRPH_VA         (g_doa3_layout->sec_xgrph_va)
#define DOA3_SEC_XGRPH_END        (g_doa3_layout->sec_xgrph_end)
#define DOA3_SEC_DSOUND_VA        (g_doa3_layout->sec_dsound_va)
#define DOA3_SEC_DSOUND_END       (g_doa3_layout->sec_dsound_end)
#define DOA3_SEC_PSGSFD00_VA      (g_doa3_layout->sec_psgsfd00_va)
#define DOA3_SEC_PSGSFD00_END     (g_doa3_layout->sec_psgsfd00_end)
#define DOA3_SEC_PSGSFDI_VA       (g_doa3_layout->sec_psgsfdi_va)
#define DOA3_SEC_PSGSFDI_END      (g_doa3_layout->sec_psgsfdi_end)
#define DOA3_SEC_PSGSFDB_VA       (g_doa3_layout->sec_psgsfdb_va)
#define DOA3_SEC_PSGSFDB_END      (g_doa3_layout->sec_psgsfdb_end)
#define DOA3_SEC_PSGSFDP_VA       (g_doa3_layout->sec_psgsfdp_va)
#define DOA3_SEC_PSGSFDP_END      (g_doa3_layout->sec_psgsfdp_end)
#define DOA3_SEC_XPP_VA           (g_doa3_layout->sec_xpp_va)
#define DOA3_SEC_XPP_END          (g_doa3_layout->sec_xpp_end)
#define DOA3_SEC_RDATA_VA         (g_doa3_layout->rdata_va)
#define DOA3_SEC_RDATA_END        (g_doa3_layout->sec_rdata_end)
#define DOA3_SEC_DATA_VA          (g_doa3_layout->data_va)
#define DOA3_SEC_DATA_END         (g_doa3_layout->sec_data_end)
#define DOA3_SEC_DOLBY_VA         (g_doa3_layout->sec_dolby_va)
#define DOA3_SEC_DOLBY_END        (g_doa3_layout->sec_dolby_end)
#define DOA3_SEC_XTIMAGE_VA       (g_doa3_layout->sec_xtimage_va)
#define DOA3_SEC_XTIMAGE_END      (g_doa3_layout->sec_xtimage_end)

#define DOA3_SEH_PROLOG           (g_doa3_layout->seh_prolog)
#define DOA3_SEH_EPILOG           (g_doa3_layout->seh_epilog)
#define DOA3_FTOL2                (g_doa3_layout->ftol2)

#endif /* DOA3_XBE_LAYOUT_H */
