/* Runtime XBE layout tables for JAPAN (3.1 / 3++) and EUROPE (3.2). */
#include "xbe_layout.h"

static const Doa3ExtraSection k_extra_jp[11] = {
    { "D3D",       0x001DC340u, 0x0000E9FCu, 0x001CD000u },
    { "D3DX",      0x001EE0A0u, 0x00002EA0u, 0x001DC000u },
    { "XGRPH",     0x001F0F60u, 0x000002FCu, 0x001DF000u },
    { "DSOUND",    0x001F1260u, 0x0001B214u, 0x001E0000u },
    { "PSGSFD00",  0x0020C6C0u, 0x00003390u, 0x001FC000u },
    { "PSGSFD_I",  0x0020FA60u, 0x000001F0u, 0x00200000u },
    { "PSGSFD_B",  0x0020FC60u, 0x000006C0u, 0x00201000u },
    { "PSGSFD_P",  0x00210320u, 0x00000430u, 0x00202000u },
    { "XPP",       0x00210760u, 0x0000729Cu, 0x00203000u },
    { "DOLBY",     0x00CA2560u, 0x00006D84u, 0x003FC000u },
    { "$$XTIMAGE", 0x00CA9300u, 0x00002800u, 0x00403000u },
};

static const Doa3ExtraSection k_extra_eu[11] = {
    { "D3D",       0x001DCC80u, 0x0000E9FCu, 0x001CD000u },
    { "D3DX",      0x001EE9E0u, 0x00002EA0u, 0x001DC000u },
    { "XGRPH",     0x001F18A0u, 0x000002FCu, 0x001DF000u },
    { "DSOUND",    0x001F1BA0u, 0x0001B214u, 0x001E0000u },
    { "PSGSFD00",  0x0020D000u, 0x00003390u, 0x001FC000u },
    { "PSGSFD_I",  0x002103A0u, 0x000001F0u, 0x00200000u },
    { "PSGSFD_B",  0x002105A0u, 0x000006C0u, 0x00201000u },
    { "PSGSFD_P",  0x00210C60u, 0x00000430u, 0x00202000u },
    { "XPP",       0x002110A0u, 0x0000729Cu, 0x00203000u },
    { "DOLBY",     0x00C5D5C0u, 0x00006D84u, 0x003FC000u },
    { "$$XTIMAGE", 0x00C64360u, 0x00002800u, 0x00403000u },
};

static const Doa3XbeLayout k_layout_jp = {
    /* is_pal */        0,
    /* release */       "JAPAN",
    /* region */        "JAPAN",
    /* md5 */           "4d1a10a16b8ad2065ad9dee65e951f08",
    /* title_id */      0x54430001u,
    /* xbe_fnv64 */     0x8219CF3EC3C08681ull,
    /* entry_point */   0x0018CB89u,
    /* image_end */     0x00CABB00u,

    /* text */          0x001CB330u, 0x001CB330u,
    /* rdata */         0x00217A00u, 0x0003A658u, 0x0003A650u,
    /* data */          0x00252060u, 0x00A504FCu, 0x001B5040u,

    /* runtime VAs */   0x00CAC000u, 0x00CB0000u, 0x00CB4000u, 0x00CC0000u,
    /* kernel_thunk */  0x00217A00u,
    /* crt xi/xc */     0x00252060u, 0x0025206Cu, 0x00252070u, 0x0025216Cu,
    /* crt locks */     0x002587E0u, 0x004D9EF0u,
    /* d3d_pdevice */   0x001EDE80u,

    /* sec bounds */    0x001DC330u,
    0x001DC340u, 0x001EE0A0u,
    0x001EE0A0u, 0x001F0F48u,
    0x001F0F60u, 0x001F125Cu,
    0x001F1260u, 0x0020C6A4u,
    0x0020C6C0u, 0x0020FA50u,
    0x0020FA60u, 0x0020FC50u,
    0x0020FC60u, 0x00210320u,
    0x00210320u, 0x00210750u,
    0x00210760u, 0x002179FCu,
    0x00252058u, 0x00CA255Cu,
    0x00CA2560u, 0x00CA92F8u,
    0x00CA9300u, 0x00CABB00u,

    /* seh/ftol2 */     0x001B84A4u, 0x001B84DDu, 0x001B8B98u,
    k_extra_jp, 11
};

static const Doa3XbeLayout k_layout_eu = {
    /* is_pal */        1,
    /* release */       "EUROPE",
    /* region */        "EUROPE",
    /* md5 */           "045481052505d9cc73f89d7d4ca41f3b",
    /* title_id */      0x4D53002Du,
    /* xbe_fnv64 */     0x7611143500851317ull,
    /* entry_point */   0x0018D4F9u,
    /* image_end */     0x00C66B60u,

    /* text */          0x001CBC70u, 0x001CBC70u,
    /* rdata */         0x00218340u, 0x0003A708u, 0x0003A700u,
    /* data */          0x00252A60u, 0x00A0AB5Cu, 0x001B5094u,

    /* runtime VAs */   0x00C67000u, 0x00C6B000u, 0x00C6F000u, 0x00C70000u,
    /* kernel_thunk */  0x00218340u,
    /* crt xi/xc */     0x00252A60u, 0x00252A6Cu, 0x00252A70u, 0x00252B6Cu,
    /* crt locks */     0x002591E0u, 0x004DA930u,
    /* d3d_pdevice */   0x001EE7C0u,

    /* sec bounds */    0x001DCC70u,
    0x001DCC80u, 0x001EE9E0u,
    0x001EE9E0u, 0x001F1888u,
    0x001F18A0u, 0x001F1B9Cu,
    0x001F1BA0u, 0x0020CFE4u,
    0x0020D000u, 0x00210390u,
    0x002103A0u, 0x00210590u,
    0x002105A0u, 0x00210C60u,
    0x00210C60u, 0x00211090u,
    0x002110A0u, 0x0021833Cu,
    0x00252A48u, 0x00C5D5BCu,
    0x00C5D5C0u, 0x00C64358u,
    0x00C64360u, 0x00C66B60u,

    /* seh/ftol2 */     0x001B8E14u, 0x001B8E4Du, 0x001B9508u,
    k_extra_eu, 11
};

const Doa3XbeLayout *g_doa3_layout = &k_layout_jp;

void doa3_xbe_layout_select(int is_pal)
{
    g_doa3_layout = is_pal ? &k_layout_eu : &k_layout_jp;
}

/* Empirically verified piecewise JP (3.1) -> EU (3.2) static VA delta bands
 * derived from 6,338 exact-matched functions across gen/ and gen_eu/. */
static const struct { uint32_t jp_start; int32_t delta; } k_eu_va_bands[] = {
    { 0x001B0000u, +0x000970 },
    { 0x001C7360u, +0x000940 },
    { 0x0021E128u, +0x000944 },
    { 0x0021E388u, +0x000940 },
    { 0x00250BA8u, +0x0009E0 },
    { 0x00251158u, +0x0009D8 },
    { 0x002511B4u, +0x0009E0 },
    { 0x00251298u, +0x0009E4 },
    { 0x00251368u, +0x0009FC },
    { 0x002513F0u, +0x0009F8 },
    { 0x002514F0u, +0x0009F4 },
    { 0x00251528u, +0x0009F8 },
    { 0x002517F0u, +0x000A00 },
    { 0x0025182Cu, +0x0009FC },
    { 0x00251858u, +0x000A00 },
    { 0x00251898u, +0x0009FC },
    { 0x002518E8u, +0x000A00 },
    { 0x00251920u, +0x0009F8 },
    { 0x00251994u, +0x0009F4 },
    { 0x00251A40u, +0x0009F0 },
    { 0x00251B18u, +0x0009F4 },
    { 0x00251B50u, +0x0009F0 },
    { 0x00252060u, +0x000A00 },
    { 0x00275CD4u, +0x000A10 },
    { 0x0029E36Cu, +0x000A08 },
    { 0x002D3178u, +0x000A00 },
    { 0x00309300u, +0x000A10 },
    { 0x003D0260u, +0x000A58 },
    { 0x003FA390u, +0x000A60 },
    { 0x00406F68u, +0x000A54 },
    { 0x004070C8u, +0x000A40 },
    { 0x005B1E34u, +0x000A50 },
    { 0x005C944Cu, +0x000A54 },
    { 0x005C9498u, +0x000A50 },
    { 0x0072B618u, -0x044FB0 },
    { 0x0073B780u, -0x044FA0 },
    { 0x009DC14Cu, -0x044F98 },
    { 0x009DE200u, -0x044F90 },
    { 0x00C5910Cu, -0x044F8C },
    { 0x00C59158u, -0x044F88 },
    { 0x00C5A150u, -0x044F90 },
    { 0x00C6B9A0u, -0x044FA0 },
};

uint32_t doa3_eu_va(uint32_t jp_va)
{
    unsigned lo = 0, hi = (unsigned)(sizeof(k_eu_va_bands) / sizeof(k_eu_va_bands[0]));
    if (jp_va < k_eu_va_bands[0].jp_start || jp_va >= 0x00CAC000u)
        return jp_va;
    while (lo + 1u < hi) {
        unsigned mid = (lo + hi) >> 1;
        if (k_eu_va_bands[mid].jp_start <= jp_va)
            lo = mid;
        else
            hi = mid;
    }
    return (uint32_t)((int32_t)jp_va + k_eu_va_bands[lo].delta);
}
