/**
 * Dead or Alive 3 - Recompiled code chunk 7
 * Functions: 245 (0x0020E7C0 - 0xDB087FBB)
 */

#define RECOMP_GENERATED_CODE
#include "recomp_funcs.h"
#include <math.h>

/**
 * sub_0020E7C0
 * Original: 0x0020E7C0 - 0x0020E850 (144 bytes, 47 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020E7C0(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_0020E7C0: ;
    eax = MEM32(esp + 4);
    ecx = MEM32(eax + 0x29C);
    ecx = eax + ecx * 2 + 0xC68;
    PUSH32(esp, ebx);
    ebx = (uint32_t)(int32_t)SMEM16(eax + 0x20E);
    PUSH32(esp, esi);
    esi = (uint32_t)(int32_t)SMEM8(ecx);
    PUSH32(esp, edi);
    edi = (uint32_t)(int32_t)SMEM8(ecx + 1);
    ecx = (uint32_t)(int32_t)SMEM16(eax + 0x20C);
    esi = esi << 3;
    ecx = (uint32_t)((int32_t)ecx * (int32_t)esi);
    esi = esi + esi;
    esi = (uint32_t)((int32_t)esi * (int32_t)ebx);
    edi = edi << 3;
    ecx = ecx + edi;
    esi = esi + edi * 2;
    edi = MEM32(eax + 0x200);
    edi = edi + ecx;
    edx = eax + 0xF8;
    MEM32(edx + 4) = edi;
    edi = MEM32(eax + 0x204);
    edi = edi + ecx;
    MEM32(edx + 0xC) = edi;
    ecx = MEM32(eax + 0x208);
    ecx = ecx + esi;
    MEM32(edx + 0x14) = ecx;
    ecx = ecx + 8;
    MEM32(edx + 0x1C) = ecx;
    ecx = MEM32(edx + 0x14);
    ecx = ecx + ebx * 8;
    MEM32(edx + 0x24) = ecx;
    ecx = ecx + 8;
    MEM32(edx + 0x2C) = ecx;
    esi = MEM32(eax + 0x38);
    ecx = eax + 0x2E0;
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0020D620(); /* call 0x0020D620 */

loc_0020E846: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_0020E850
 * Original: 0x0020E850 - 0x0020EA29 (473 bytes, 161 insns)
 * Category: game_vtable
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020E850_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020E850: ;
    esp = esp - 0x14;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = eax;
    eax = MEM32(esp + 0x28);
    ecx = MEM32(eax + 0x174);
    edx = MEM32(eax + 0x29C);
    edx = eax + edx * 2 + 0xC68;
    eax = (uint32_t)(int32_t)SMEM8(edx);
    edx = (uint32_t)(int32_t)SMEM8(edx + 1);
    esi = MEM32(esp + 0x30);
    eax = eax << 3;
    MEM32(esp + 0x10) = ecx;
    ecx = MEM32(esp + 0x34);
    ebp = (uint32_t)(int32_t)SMEM16(ecx + 0xE);
    ecx = (uint32_t)(int32_t)SMEM16(ecx + 0xC);
    edx = edx << 3;
    ebx = ecx;
    ebx = (uint32_t)((int32_t)ebx * (int32_t)eax);
    eax = eax + eax;
    eax = (uint32_t)((int32_t)eax * (int32_t)ebp);
    ebx = ebx + edx;
    edx = eax + edx * 2;
    MEM32(esi + 4) = edx;
    MEM32(esi) = ebx;
    ebx = MEM32(edi + 0x1C);
    eax = MEM32(edi + 0x18);
    edi = ebx;
    edi = (uint32_t)((int32_t)edi >> 1);
    edi = (uint32_t)((int32_t)edi * (int32_t)ebp);
    esi = eax;
    edx = edx + edi;
    esi = (uint32_t)((int32_t)esi >> 1);
    esi = esi + edx;
    edx = MEM32(esp + 0x10);
    MEM32(esp + 0x1C) = esi;
    edi = eax;
    edx = edx + edx;
    esi = ebx;
    esi = esi & 1;
    esi = esi + edx;
    edi = edi & 1;
    edx = edi + esi * 2;
    edx = MEM32(edx * 4 + 0x21BC20);
    MEM32(esp + 0x20) = edx;
    edx = ((int32_t)eax < 0) ? 0xFFFFFFFF : 0; /* cdq */
    eax = eax - edx;
    esi = eax;
    eax = ebx;
    edx = ((int32_t)eax < 0) ? 0xFFFFFFFF : 0; /* cdq */
    eax = eax - edx;
    eax = (uint32_t)((int32_t)eax >> 1);
    ebx = eax;
    ebx = (uint32_t)((int32_t)ebx >> 1);
    ebx = (uint32_t)((int32_t)ebx * (int32_t)ecx);
    esi = (uint32_t)((int32_t)esi >> 1);
    edx = esi;
    edx = (uint32_t)((int32_t)edx >> 1);
    ebx = ebx + edx;
    edx = MEM32(esp + 0x30);
    ebx = ebx + MEM32(edx);
    esi = esi & 1;
    edx = esi;
    esi = MEM32(esp + 0x10);
    eax = eax & 1;
    esi = esi + esi;
    eax = eax + esi;
    esi = MEM32(esp + 0x10);
    eax = edx + eax * 2;
    eax = MEM32(eax * 4 + 0x21BC20);
    edx = edx & esi;
    esi = MEM32(esp + 0x28);
    MEM32(esp + 0x30) = eax;
    eax = MEM32(esp + 0x2C);
    esi = esi + 0xC4;
    MEM32(esi + 8) = eax;
    eax = MEM32(esp + 0x34);
    MEM32(esp + 0x18) = ecx;
    MEM32(esp + 0x14) = edx;
    MEM32(esi + 0x10) = ecx;
    eax = MEM32(eax);
    eax = eax + ebx;
    MEM32(esi + 0x14) = eax;
    eax = eax + edx;
    eax = eax + ecx;
    PUSH32(esp, esi);
    MEM32(esi + 0x18) = eax;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(esp + 0x34); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0020E956: ;
    ecx = MEM32(esp + 0x30);
    edx = MEM32(esp + 0x38);
    ecx = ecx + 0x40;
    MEM32(esi + 8) = ecx;
    eax = MEM32(edx + 4);
    ecx = MEM32(esp + 0x18);
    eax = eax + ebx;
    MEM32(esi + 0x14) = eax;
    eax = eax + ecx;
    eax = eax + MEM32(esp + 0x1C);
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    MEM32(esi + 0x18) = eax;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(MEM32(esp + 0x1C)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(esp + 0x38); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0020E97E: ;
    ebx = MEM32(esp + 0x34);
    eax = MEM32(esp + 0x3C);
    ecx = MEM32(esp + 0x24);
    edx = ebx + 0x80;
    MEM32(esi + 8) = edx;
    edx = MEM32(esp + 0x18);
    MEM32(esi + 0x10) = ebp;
    eax = MEM32(eax + 8);
    edi = edi & edx;
    eax = eax + ecx;
    edi = edi + eax;
    edi = edi + ebp;
    MEM32(esi + 0x18) = edi;
    edi = MEM32(esp + 0x28);
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    MEM32(esi + 0x14) = eax;
    { uint32_t _icall_t = edi; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0020E9B2: ;
    edx = MEM32(esi + 0x14);
    ecx = ebx + 0xC0;
    MEM32(esi + 8) = ecx;
    ecx = MEM32(esi + 0x18);
    eax = 8;
    edx = edx + eax;
    ecx = ecx + eax;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    MEM32(esi + 0x14) = edx;
    MEM32(esi + 0x18) = ecx;
    _fs4 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = edi; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0020E9D3: ;
    ecx = MEM32(esi + 0x14);
    eax = ebp * 8 + -8;
    ecx = ecx + eax;
    edx = ebx + 0x100;
    MEM32(esi + 8) = edx;
    edx = MEM32(esi + 0x18);
    MEM32(esi + 0x14) = ecx;
    ecx = ebp * 8 + -8;
    edx = edx + ecx;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    MEM32(esi + 0x18) = edx;
    _fs6 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs7 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = edi; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0020E9FD: ;
    edx = MEM32(esi + 0x18);
    ebx = ebx + 0x140;
    MEM32(esi + 8) = ebx;
    ebx = MEM32(esi + 0x14);
    eax = 8;
    ebx = ebx + eax;
    edx = edx + eax;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    MEM32(esi + 0x14) = ebx;
    MEM32(esi + 0x18) = edx;
    _fs8 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs9 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = edi; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0020EA1E: ;
    esp = esp + 0x18;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    esp = esp + 0x14;
    esp += 4; return; /* ret */

}

/**
 * sub_0020EA30
 * Original: 0x0020EA30 - 0x0020EAB0 (128 bytes, 56 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020EA30(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020EA30: ;
    esp = esp - 8;
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    ebp = MEM32(esp + 0x14);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x20);
    edi--;
    esi = ebp + 0x1D0;
    ebx = esi + 0x10;
    if ((edi == 0)) goto loc_0020EA9A; /* je: equal / zero */

loc_0020EA4B: ;
    goto loc_0020EA50;

    /* nop */

loc_0020EA50: ;
    eax = MEM32(ebp + 0x29C);
    edx = (uint32_t)(int32_t)SMEM16(esi + 0xC);
    eax = eax - edi;
    ecx = ebp + eax * 2 + 0xC68;
    eax = (uint32_t)(int32_t)SMEM8(ecx);
    ecx = (uint32_t)(int32_t)SMEM8(ecx + 1);
    eax = eax << 3;
    edx = (uint32_t)((int32_t)edx * (int32_t)eax);
    ecx = ecx << 3;
    edx = edx + ecx;
    MEM32(esp + 0x10) = edx;
    edx = (uint32_t)(int32_t)SMEM16(esi + 0xE);
    eax = eax + eax;
    eax = (uint32_t)((int32_t)eax * (int32_t)edx);
    eax = eax + ecx * 2;
    ecx = esp + 0x10;
    PUSH32(esp, esi);
    PUSH32(esp, ecx);
    MEM32(esp + 0x1C) = eax;
    PUSH32(esp, 0); sub_0020E310(); /* call 0x0020E310 */

loc_0020EA94: ;
    esp = esp + 8;
    edi--;
    if ((edi != 0)) goto loc_0020EA50; /* jne: not equal / not zero */

loc_0020EA9A: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    esp = esp + 8;
    esp += 4; return; /* ret */

}

/**
 * sub_0020EAB0
 * Original: 0x0020EAB0 - 0x0020EB40 (144 bytes, 43 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020EAB0(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */

loc_0020EAB0: ;
    esp = esp - 8;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    PUSH32(esp, edi);
    ecx = esi + 0x1D0;
    PUSH32(esp, ecx);
    ecx = MEM32(esi + 0xF0);
    edx = esp + 0xC;
    edi = esi + 0xE8;
    PUSH32(esp, edx);
    PUSH32(esp, ecx);
    eax = esi + 0x254;
    PUSH32(esp, esi);
    _fs0 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0020E850(); /* call 0x0020E850 */

loc_0020EADE: ;
    edx = MEM32(esi + 0x200);
    eax = MEM32(esp + 0x18);
    edx = edx + eax;
    ecx = esi + 0xF8;
    MEM32(ecx + 4) = edx;
    edx = MEM32(esi + 0x204);
    edx = edx + eax;
    MEM32(ecx + 0xC) = edx;
    eax = MEM32(esi + 0x208);
    edx = MEM32(esp + 0x1C);
    eax = eax + edx;
    MEM32(ecx + 0x14) = eax;
    edx = MEM32(ecx + 0x14);
    eax = eax + 8;
    MEM32(ecx + 0x1C) = eax;
    eax = (uint32_t)(int32_t)SMEM16(esi + 0x20E);
    eax = edx + eax * 8;
    MEM32(ecx + 0x24) = eax;
    eax = eax + 8;
    MEM32(ecx + 0x2C) = eax;
    eax = MEM32(esi + 0x2A8);
    PUSH32(esp, eax);
    eax = edi;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0020D8D0(); /* call 0x0020D8D0 */

loc_0020EB37: ;
    esp = esp + 0x14;
    POP32(esp, edi);
    POP32(esp, esi);
    esp = esp + 8;
    esp += 4; return; /* ret */

}

/**
 * sub_0020EB40
 * Original: 0x0020EB40 - 0x0020EBD0 (144 bytes, 43 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020EB40(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */

loc_0020EB40: ;
    esp = esp - 8;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    PUSH32(esp, edi);
    ecx = esi + 0x1E0;
    PUSH32(esp, ecx);
    ecx = MEM32(esi + 0xF0);
    edx = esp + 0xC;
    edi = esi + 0xE8;
    PUSH32(esp, edx);
    PUSH32(esp, ecx);
    eax = esi + 0x278;
    PUSH32(esp, esi);
    _fs0 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0020E850(); /* call 0x0020E850 */

loc_0020EB6E: ;
    edx = MEM32(esi + 0x200);
    eax = MEM32(esp + 0x18);
    edx = edx + eax;
    ecx = esi + 0xF8;
    MEM32(ecx + 4) = edx;
    edx = MEM32(esi + 0x204);
    edx = edx + eax;
    MEM32(ecx + 0xC) = edx;
    eax = MEM32(esi + 0x208);
    edx = MEM32(esp + 0x1C);
    eax = eax + edx;
    MEM32(ecx + 0x14) = eax;
    edx = MEM32(ecx + 0x14);
    eax = eax + 8;
    MEM32(ecx + 0x1C) = eax;
    eax = (uint32_t)(int32_t)SMEM16(esi + 0x20E);
    eax = edx + eax * 8;
    MEM32(ecx + 0x24) = eax;
    eax = eax + 8;
    MEM32(ecx + 0x2C) = eax;
    eax = MEM32(esi + 0x2A8);
    PUSH32(esp, eax);
    eax = edi;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0020D8D0(); /* call 0x0020D8D0 */

loc_0020EBC7: ;
    esp = esp + 0x14;
    POP32(esp, edi);
    POP32(esp, esi);
    esp = esp + 8;
    esp += 4; return; /* ret */

}

/**
 * sub_0020EBD0
 * Original: 0x0020EBD0 - 0x0020EC80 (176 bytes, 59 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020EBD0(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */

loc_0020EBD0: ;
    esp = esp - 8;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x14);
    edx = MEM32(esi + 0xF0);
    PUSH32(esp, edi);
    ebx = esi + 0x1D0;
    PUSH32(esp, ebx);
    ecx = esp + 0x10;
    edi = esi + 0xE8;
    PUSH32(esp, ecx);
    PUSH32(esp, edx);
    eax = esi + 0x254;
    PUSH32(esp, esi);
    _fs0 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0020E850(); /* call 0x0020E850 */

loc_0020EBFF: ;
    edx = MEM32(edi + 0xC);
    ebx = ebx + 0x10;
    PUSH32(esp, ebx);
    ecx = esp + 0x20;
    PUSH32(esp, ecx);
    PUSH32(esp, edx);
    eax = esi + 0x278;
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_0020E850(); /* call 0x0020E850 */

loc_0020EC18: ;
    ecx = MEM32(esi + 0x200);
    eax = MEM32(esp + 0x2C);
    ecx = ecx + eax;
    edx = esi + 0xF8;
    MEM32(edx + 4) = ecx;
    ecx = MEM32(esi + 0x204);
    ecx = ecx + eax;
    MEM32(edx + 0xC) = ecx;
    eax = MEM32(esi + 0x208);
    ecx = MEM32(esp + 0x30);
    eax = eax + ecx;
    MEM32(edx + 0x14) = eax;
    ecx = MEM32(edx + 0x14);
    eax = eax + 8;
    MEM32(edx + 0x1C) = eax;
    eax = (uint32_t)(int32_t)SMEM16(esi + 0x20E);
    eax = ecx + eax * 8;
    MEM32(edx + 0x24) = eax;
    eax = eax + 8;
    MEM32(edx + 0x2C) = eax;
    eax = MEM32(esi + 0x2A8);
    PUSH32(esp, eax);
    eax = edi;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0020DC30(); /* call 0x0020DC30 */

loc_0020EC71: ;
    esp = esp + 0x24;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = esp + 8;
    esp += 4; return; /* ret */

}

/**
 * sub_0020EC80
 * Original: 0x0020EC80 - 0x0020EDD0 (336 bytes, 115 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020EC80(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020EC80: ;
    esp = esp - 0x24;
    PUSH32(esp, ebx);
    ebx = MEM32(esp + 0x2C);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    eax = 0; /* xor self */
    esi = ebx + 0x3C;
    ebp = ebx + 0x2E0;
    ecx = 0xC0;
    edi = ebp;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    eax = MEM32(ebx + 0x250);
    ecx = ebx + 0x5E0;
    MEM32(esi + 0x24) = eax;
    MEM32(esi + 0x20) = ecx;
    MEM32(esi + 0x30) = 0;
    edx = MEM32(0xC3F780);
    eax = ebx + 0x2AC;
    PUSH32(esp, esi);
    edi = ebx + 0x3E0;
    PUSH32(esp, ebx);
    MEM32(esi + 0x2C) = edx;
    MEM32(esi + 0x28) = eax;
    MEM32(esi + 0x1C) = edi;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_001B15B0(); /* call 0x001B15B0 */

loc_0020ECDA: ;
    MEM32(esp + 0x2C) = eax;
    eax = ebx + 0x460;
    PUSH32(esp, esi);
    PUSH32(esp, ebx);
    MEM32(esp + 0x20) = eax;
    MEM32(esi + 0x1C) = eax;
    PUSH32(esp, 0); sub_001B15B0(); /* call 0x001B15B0 */

loc_0020ECF2: ;
    MEM32(esp + 0x38) = eax;
    eax = ebx + 0x4E0;
    PUSH32(esp, esi);
    PUSH32(esp, ebx);
    MEM32(esp + 0x2C) = eax;
    MEM32(esi + 0x1C) = eax;
    PUSH32(esp, 0); sub_001B15B0(); /* call 0x001B15B0 */

loc_0020ED0A: ;
    MEM32(esp + 0x44) = eax;
    eax = ebx + 0x560;
    PUSH32(esp, esi);
    PUSH32(esp, ebx);
    MEM32(esp + 0x38) = eax;
    MEM32(esi + 0x1C) = eax;
    PUSH32(esp, 0); sub_001B15B0(); /* call 0x001B15B0 */

loc_0020ED22: ;
    ecx = MEM32(0xC3FB40);
    edx = ebx + 0x2B0;
    PUSH32(esp, esi);
    PUSH32(esp, ebx);
    MEM32(esp + 0x58) = eax;
    MEM32(esi + 0x2C) = ecx;
    MEM32(esi + 0x28) = edx;
    MEM32(esi + 0x1C) = ebp;
    PUSH32(esp, 0); sub_001B15B0(); /* call 0x001B15B0 */

loc_0020ED42: ;
    MEM32(esp + 0x44) = eax;
    eax = ebx + 0x2B4;
    MEM32(esi + 0x28) = eax;
    eax = ebx + 0x360;
    PUSH32(esp, esi);
    PUSH32(esp, ebx);
    MEM32(esp + 0x68) = eax;
    MEM32(esi + 0x1C) = eax;
    PUSH32(esp, 0); sub_001B15B0(); /* call 0x001B15B0 */

loc_0020ED63: ;
    ecx = MEM32(esp + 0x4C);
    PUSH32(esp, ecx);
    PUSH32(esp, ebp);
    esi = eax;
    PUSH32(esp, 0); sub_001B0D30(); /* call 0x001B0D30 */

loc_0020ED70: ;
    edx = MEM32(esp + 0x70);
    PUSH32(esp, esi);
    PUSH32(esp, edx);
    PUSH32(esp, 0); sub_001B0D30(); /* call 0x001B0D30 */

loc_0020ED7B: ;
    eax = MEM32(esp + 0x64);
    esp = esp + 0x40;
    PUSH32(esp, eax);
    PUSH32(esp, edi);
    _fs1 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_001B0D30(); /* call 0x001B0D30 */

loc_0020ED89: ;
    ecx = MEM32(esp + 0x30);
    edx = MEM32(esp + 0x18);
    PUSH32(esp, ecx);
    PUSH32(esp, edx);
    PUSH32(esp, 0); sub_001B0D30(); /* call 0x001B0D30 */

loc_0020ED98: ;
    eax = MEM32(esp + 0x3C);
    ecx = MEM32(esp + 0x24);
    PUSH32(esp, eax);
    PUSH32(esp, ecx);
    PUSH32(esp, 0); sub_001B0D30(); /* call 0x001B0D30 */

loc_0020EDA7: ;
    edx = MEM32(esp + 0x48);
    eax = MEM32(esp + 0x30);
    PUSH32(esp, edx);
    PUSH32(esp, eax);
    PUSH32(esp, 0); sub_001B0D30(); /* call 0x001B0D30 */

loc_0020EDB6: ;
    esp = esp + 0x20;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    eax = 0; /* xor self */
    POP32(esp, ebx);
    esp = esp + 0x24;
    esp += 4; return; /* ret */

}

/**
 * sub_0020EDD0
 * Original: 0x0020EDD0 - 0x0020EE80 (176 bytes, 64 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020EDD0(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020EDD0: ;
    esp = esp - 0x20;
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x30);
    eax = MEM32(esi + 0x250);
    PUSH32(esp, edi);
    edi = esi + 0x3C;
    ecx = esi + 0x620;
    MEM32(edi + 0x24) = eax;
    MEM32(edi + 0x20) = ecx;
    MEM32(edi + 0x30) = 1;
    ebp = MEM32(esi + 0x2A8);
    ebp = ebp << 2;
    eax = esi + 0x2B8;
    MEM32(esp + 0x34) = ebp;
    ebx = 0; /* xor self */
    MEM32(esp + 0x14) = eax;
    MEM32(esp + 0x10) = eax;

loc_0020EE14: ;
    eax = MEM32(esp + 0x34);
    if (CMP_GE(eax & eax, 0)) goto loc_0020EE33; /* jge: greater or equal (signed >=) */

loc_0020EE1C: ;
    edx = MEM32(esp + 0x10);
    eax = MEM32(edx);
    PUSH32(esp, edi);
    PUSH32(esp, esi);
    MEM32(edi + 0x1C) = eax;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_001B4920(); /* call 0x001B4920 */

loc_0020EE2C: ;
    esp = esp + 8;
    MEM32(esp + ebx * 4 + 0x18) = eax;

loc_0020EE33: ;
    eax = MEM32(esp + 0x34);
    ecx = MEM32(esp + 0x10);
    eax = eax << 1;
    ebx++;
    ecx = ecx + 4;
    /* cmp ebx, 6 - flags set for next jcc */
    MEM32(esp + 0x34) = eax;
    MEM32(esp + 0x10) = ecx;
    if (CMP_L(ebx, 6)) goto loc_0020EE14; /* jl: less (signed <) */

loc_0020EE4E: ;
    edi = MEM32(esp + 0x14);
    esi = 0; /* xor self */

loc_0020EE54: ;
    if (CMP_GE(ebp & ebp, 0)) goto loc_0020EE68; /* jge: greater or equal (signed >=) */

loc_0020EE58: ;
    ecx = MEM32(esp + esi * 4 + 0x18);
    edx = MEM32(edi);
    PUSH32(esp, ecx);
    PUSH32(esp, edx);
    PUSH32(esp, 0); sub_001B0D30(); /* call 0x001B0D30 */

loc_0020EE65: ;
    esp = esp + 8;

loc_0020EE68: ;
    ebp = ebp << 1;
    esi++;
    edi = edi + 4;
    if (CMP_L(esi, 6)) goto loc_0020EE54; /* jl: less (signed <) */

loc_0020EE73: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    eax = 0; /* xor self */
    POP32(esp, ebx);
    esp = esp + 0x20;
    esp += 4; return; /* ret */

}

/**
 * sub_0020EE80
 * Original: 0x0020EE80 - 0x0020F280 (1024 bytes, 318 insns)
 * Category: game_vtable
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020EE80(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020EE80: ;
    edx = MEM32(esp + 4);
    eax = MEM32(edx + 0x14);
    ecx = MEM32(edx + 0x18);
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    esi = MEM32(edx + 8);
    PUSH32(esp, edi);
    edi = MEM32(edx + 0x10);
    ebp = 2;
    /* nop */

loc_0020EEA0: ;
    ebx = ZX8(MEM8(eax));
    edx = ZX8(MEM8(ecx));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 1));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 1));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 2));
    edx = ZX8(MEM8(eax + 2));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 1));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 1));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 1) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 2));
    edx = ZX8(MEM8(eax + 2));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 3));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 3));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 2) = LO8(edx);
    ebx = ZX8(MEM8(eax + 3));
    edx = ZX8(MEM8(ecx + 4));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 3));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 4));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 3) = LO8(edx);
    ebx = ZX8(MEM8(eax + 5));
    edx = ZX8(MEM8(ecx + 4));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 5));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 4));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 4) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 5));
    edx = ZX8(MEM8(eax + 5));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 6));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 6));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 5) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 6));
    edx = ZX8(MEM8(eax + 6));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 7));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 7));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 6) = LO8(edx);
    ebx = ZX8(MEM8(eax + 8));
    edx = ZX8(MEM8(ecx + 8));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 7));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 7));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 7) = LO8(edx);
    ebx = ZX8(MEM8(eax + edi));
    edx = ZX8(MEM8(ecx + edi));
    eax = eax + edi;
    ecx = ecx + edi;
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 1));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 1));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 8) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 2));
    edx = ZX8(MEM8(eax + 2));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 1));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 1));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 9) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 2));
    edx = ZX8(MEM8(eax + 2));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 3));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 3));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0xA) = LO8(edx);
    ebx = ZX8(MEM8(eax + 3));
    edx = ZX8(MEM8(ecx + 4));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 3));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 4));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0xB) = LO8(edx);
    ebx = ZX8(MEM8(eax + 5));
    edx = ZX8(MEM8(ecx + 4));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 5));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 4));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0xC) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 5));
    edx = ZX8(MEM8(eax + 5));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 6));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 6));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0xD) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 6));
    edx = ZX8(MEM8(eax + 6));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 7));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 7));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0xE) = LO8(edx);
    ebx = ZX8(MEM8(eax + 8));
    edx = ZX8(MEM8(ecx + 8));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 7));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 7));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0xF) = LO8(edx);
    ebx = ZX8(MEM8(eax + edi));
    edx = ZX8(MEM8(ecx + edi));
    ecx = ecx + edi;
    eax = eax + edi;
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 1));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 1));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x10) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 2));
    edx = ZX8(MEM8(eax + 2));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 1));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 1));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x11) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 2));
    edx = ZX8(MEM8(eax + 2));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 3));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 3));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x12) = LO8(edx);
    ebx = ZX8(MEM8(eax + 3));
    edx = ZX8(MEM8(ecx + 4));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 3));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 4));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x13) = LO8(edx);
    ebx = ZX8(MEM8(eax + 5));
    edx = ZX8(MEM8(ecx + 4));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 5));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 4));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x14) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 5));
    edx = ZX8(MEM8(eax + 5));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 6));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 6));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x15) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 6));
    edx = ZX8(MEM8(eax + 6));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 7));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 7));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x16) = LO8(edx);
    ebx = ZX8(MEM8(eax + 8));
    edx = ZX8(MEM8(ecx + 8));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 7));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 7));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x17) = LO8(edx);
    ebx = ZX8(MEM8(eax + edi));
    edx = ZX8(MEM8(ecx + edi));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + edi + 1));
    eax = eax + edi;
    ecx = ecx + edi;
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 1));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x18) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 2));
    edx = ZX8(MEM8(eax + 2));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 1));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 1));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x19) = LO8(edx);
    edx = ZX8(MEM8(eax + 2));
    ebx = ZX8(MEM8(ecx + 2));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 3));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 3));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x1A) = LO8(edx);
    ebx = ZX8(MEM8(eax + 3));
    edx = ZX8(MEM8(ecx + 4));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 3));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 4));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x1B) = LO8(edx);
    ebx = ZX8(MEM8(eax + 5));
    edx = ZX8(MEM8(ecx + 4));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 5));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 4));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x1C) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 5));
    edx = ZX8(MEM8(eax + 5));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 6));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 6));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x1D) = LO8(edx);
    ebx = ZX8(MEM8(ecx + 6));
    edx = ZX8(MEM8(eax + 6));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 7));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 7));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x1E) = LO8(edx);
    ebx = ZX8(MEM8(eax + 8));
    edx = ZX8(MEM8(ecx + 8));
    edx = edx + ebx;
    ebx = ZX8(MEM8(eax + 7));
    edx = edx + ebx;
    ebx = ZX8(MEM8(ecx + 7));
    edx = edx + ebx + 2;
    edx = (uint32_t)((int32_t)edx >> 2);
    MEM8(esi + 0x1F) = LO8(edx);
    eax = eax + edi;
    ecx = ecx + edi;
    esi = esi + 0x20;
    ebp--;
    if ((ebp != 0)) goto loc_0020EEA0; /* jne: not equal / not zero */

loc_0020F278: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_0020F280
 * Original: 0x0020F280 - 0x0020F330 (176 bytes, 67 insns)
 * Category: game_vtable
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020F280(void)
{
    uint64_t mm0;

loc_0020F280: ;
    esp = esp - 0xC;
    eax = MEM32(esp + 0x10);
    ecx = MEM32(eax + 0x10);
    edx = MEM32(eax + 0x14);
    MEM32(esp + 0x10) = ecx;
    ecx = MEM32(eax + 0x18);
    MEM32(esp + 8) = edx;
    edx = MEM32(eax + 8);
    PUSH32(esp, ebx);
    MEM32(esp + 8) = ecx;
    MEM32(esp + 4) = edx;
    eax = MEM32(esp + 0xC);
    ebx = MEM32(esp + 8);
    ecx = MEM32(esp + 4);
    edx = MEM32(esp + 0x14);
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(ebx)); /* pavgb */
    MMQ_STORE(ecx, mm0); /* movq */
    eax = eax + edx;
    ebx = ebx + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(ebx)); /* pavgb */
    MMQ_STORE(ecx + 8, mm0); /* movq */
    eax = eax + edx;
    ebx = ebx + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(ebx)); /* pavgb */
    MMQ_STORE(ecx + 0x10, mm0); /* movq */
    eax = eax + edx;
    ebx = ebx + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(ebx)); /* pavgb */
    MMQ_STORE(ecx + 0x18, mm0); /* movq */
    eax = eax + edx;
    ebx = ebx + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(ebx)); /* pavgb */
    MMQ_STORE(ecx + 0x20, mm0); /* movq */
    eax = eax + edx;
    ebx = ebx + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(ebx)); /* pavgb */
    MMQ_STORE(ecx + 0x28, mm0); /* movq */
    eax = eax + edx;
    ebx = ebx + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(ebx)); /* pavgb */
    MMQ_STORE(ecx + 0x30, mm0); /* movq */
    eax = eax + edx;
    ebx = ebx + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(ebx)); /* pavgb */
    MMQ_STORE(ecx + 0x38, mm0); /* movq */
    /* emms */
    POP32(esp, ebx);
    esp = esp + 0xC;
    esp += 4; return; /* ret */

}

/**
 * sub_0020F330
 * Original: 0x0020F330 - 0x0020F3D0 (160 bytes, 58 insns)
 * Category: game_vtable
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020F330(void)
{
    uint64_t mm0;

loc_0020F330: ;
    esp = esp - 8;
    eax = MEM32(esp + 0xC);
    ecx = MEM32(eax + 0x10);
    edx = MEM32(eax + 0x14);
    eax = MEM32(eax + 8);
    MEM32(esp + 0xC) = ecx;
    MEM32(esp + 4) = edx;
    MEM32(esp) = eax;
    eax = MEM32(esp + 4);
    ecx = MEM32(esp);
    edx = MEM32(esp + 0xC);
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(eax + 1)); /* pavgb */
    MMQ_STORE(ecx, mm0); /* movq */
    eax = eax + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(eax + 1)); /* pavgb */
    MMQ_STORE(ecx + 8, mm0); /* movq */
    eax = eax + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(eax + 1)); /* pavgb */
    MMQ_STORE(ecx + 0x10, mm0); /* movq */
    eax = eax + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(eax + 1)); /* pavgb */
    MMQ_STORE(ecx + 0x18, mm0); /* movq */
    eax = eax + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(eax + 1)); /* pavgb */
    MMQ_STORE(ecx + 0x20, mm0); /* movq */
    eax = eax + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(eax + 1)); /* pavgb */
    MMQ_STORE(ecx + 0x28, mm0); /* movq */
    eax = eax + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(eax + 1)); /* pavgb */
    MMQ_STORE(ecx + 0x30, mm0); /* movq */
    eax = eax + edx;
    mm0 = MMQ_LOAD(eax); /* movq */
    mm0 = mmx_pavgb(mm0, MMQ_LOAD(eax + 1)); /* pavgb */
    MMQ_STORE(ecx + 0x38, mm0); /* movq */
    /* emms */
    esp = esp + 8;
    esp += 4; return; /* ret */

}

/**
 * sub_0020F3D0
 * Original: 0x0020F3D0 - 0x0020F460 (144 bytes, 59 insns)
 * Category: game_vtable
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020F3D0(void)
{
    uint64_t mm0, mm1, mm2, mm3, mm4, mm5, mm6, mm7;

loc_0020F3D0: ;
    esp = esp - 8;
    eax = MEM32(esp + 0xC);
    ecx = MEM32(eax + 0x14);
    edx = MEM32(eax + 8);
    eax = MEM32(eax + 0x10);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    MEM32(esp + 0xC) = ecx;
    MEM32(esp + 0x14) = edx;
    MEM32(esp + 8) = eax;
    esi = MEM32(esp + 0xC);
    eax = MEM32(esp + 8);
    edi = MEM32(esp + 0x14);
    mm0 = MMQ_LOAD(esi); /* movq */
    MMQ_STORE(edi, mm0); /* movq */
    esi = esi + eax;
    edi = edi + 8;
    mm1 = MMQ_LOAD(esi); /* movq */
    MMQ_STORE(edi, mm1); /* movq */
    esi = esi + eax;
    edi = edi + 8;
    mm2 = MMQ_LOAD(esi); /* movq */
    MMQ_STORE(edi, mm2); /* movq */
    esi = esi + eax;
    edi = edi + 8;
    mm3 = MMQ_LOAD(esi); /* movq */
    MMQ_STORE(edi, mm3); /* movq */
    esi = esi + eax;
    edi = edi + 8;
    mm4 = MMQ_LOAD(esi); /* movq */
    MMQ_STORE(edi, mm4); /* movq */
    esi = esi + eax;
    edi = edi + 8;
    mm5 = MMQ_LOAD(esi); /* movq */
    MMQ_STORE(edi, mm5); /* movq */
    esi = esi + eax;
    edi = edi + 8;
    mm6 = MMQ_LOAD(esi); /* movq */
    MMQ_STORE(edi, mm6); /* movq */
    esi = esi + eax;
    edi = edi + 8;
    mm7 = MMQ_LOAD(esi); /* movq */
    MMQ_STORE(edi, mm7); /* movq */
    /* emms */
    POP32(esp, edi);
    POP32(esp, esi);
    esp = esp + 8;
    esp += 4; return; /* ret */

}

/**
 * sub_0020F460
 * Original: 0x0020F460 - 0x0020F5DA (378 bytes, 126 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020F460_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_0020F460: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp & 0xFFFFFFF8u;
    esp = esp - 0x1C;
    eax = MEM32(ebp + 0x10);
    ecx = MEM32(eax);
    edx = MEM32(ebp + 0x14);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    MEM32(esp + 0x18) = ecx;
    ecx = 6;
    PUSH32(esp, edi);
    edi = MEM32(ebp + 0xC);
    esi = eax + 4;
    eax = MEM32(ebp + 8);
    MEM32(esp + 0x18) = ecx;
    goto loc_0020F490;

loc_0020F48C: ;
    esi = MEM32(esp + 0x20);

loc_0020F490: ;
    if (CMP_NE(ecx, MEM32(esp + 0x1C))) goto loc_0020F499; /* jne: not equal / not zero */

loc_0020F496: ;
    edx = edx - 0x10;

loc_0020F499: ;
    ecx = MEM32(esi);
    ebx = MEM32(esi + 4);
    /* TODO: prefetcht0 byte ptr [ecx] */
    esi = esi + 4;
    esi = esi + 4;
    MEM32(esp + 0x20) = esi;
    MEM32(esp + 0x14) = ebx;
    _fs0 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    esi = ecx;
    MEM32(esp + 0x10) = 8;
    /* nop */

loc_0020F4C0: ;
    ebx = MEM32(esp + 0x14);
    /* TODO: prefetcht0 byte ptr [ebx + ecx] */
    ebx = ebx + ecx;
    MEM32(esp + 0x24) = ebx;
    ebx = (uint32_t)(int32_t)SMEM16(eax);
    SET_LO8(ebx, MEM8(ebx + edx));
    MEM8(ecx) = LO8(ebx);
    ebx = (uint32_t)(int32_t)SMEM16(eax + 2);
    SET_LO8(ebx, MEM8(ebx + edx));
    eax = eax + 2;
    MEM8(ecx + 1) = LO8(ebx);
    ebx = (uint32_t)(int32_t)SMEM16(eax + 2);
    SET_LO8(ebx, MEM8(ebx + edx));
    eax = eax + 2;
    MEM8(ecx + 2) = LO8(ebx);
    ebx = (uint32_t)(int32_t)SMEM16(eax + 2);
    SET_LO8(ebx, MEM8(ebx + edx));
    eax = eax + 2;
    MEM8(ecx + 3) = LO8(ebx);
    ebx = (uint32_t)(int32_t)SMEM16(eax + 2);
    SET_LO8(ebx, MEM8(ebx + edx));
    eax = eax + 2;
    MEM8(ecx + 4) = LO8(ebx);
    ebx = (uint32_t)(int32_t)SMEM16(eax + 2);
    SET_LO8(ebx, MEM8(ebx + edx));
    eax = eax + 2;
    MEM8(ecx + 5) = LO8(ebx);
    ebx = (uint32_t)(int32_t)SMEM16(eax + 2);
    SET_LO8(ebx, MEM8(ebx + edx));
    eax = eax + 2;
    MEM8(ecx + 6) = LO8(ebx);
    ebx = (uint32_t)(int32_t)SMEM16(eax + 2);
    SET_LO8(ebx, MEM8(ebx + edx));
    eax = eax + 2;
    MEM8(ecx + 7) = LO8(ebx);
    ebx = MEM32(esp + 0x10);
    ecx = MEM32(esp + 0x24);
    eax = eax + 2;
    ebx--;
    MEM32(esp + 0x10) = ebx;
    if ((ebx != 0)) goto loc_0020F4C0; /* jne: not equal / not zero */

loc_0020F547: ;
    ecx = MEM32(esi);
    MEM32(edi) = ecx;
    ecx = MEM32(esi + 4);
    MEM32(edi + 4) = ecx;
    ecx = MEM32(esp + 0x14);
    ecx = ecx >> 3;
    ecx = ecx << 3;
    ebx = MEM32(esi + ecx);
    MEM32(edi + 8) = ebx;
    ebx = MEM32(esi + ecx + 4);
    MEM32(edi + 0xC) = ebx;
    esi = esi + ecx;
    ebx = MEM32(esi + ecx);
    MEM32(edi + 0x10) = ebx;
    ebx = MEM32(esi + ecx + 4);
    MEM32(edi + 0x14) = ebx;
    esi = esi + ecx;
    ebx = MEM32(esi + ecx);
    MEM32(edi + 0x18) = ebx;
    ebx = MEM32(esi + ecx + 4);
    MEM32(edi + 0x1C) = ebx;
    esi = esi + ecx;
    ebx = MEM32(esi + ecx);
    edi = edi + 0x20;
    esi = esi + ecx;
    MEM32(edi) = ebx;
    ebx = MEM32(esi + 4);
    esi = esi + ecx;
    MEM32(edi + 4) = ebx;
    ebx = MEM32(esi);
    MEM32(edi + 8) = ebx;
    ebx = MEM32(esi + 4);
    esi = esi + ecx;
    MEM32(edi + 0xC) = ebx;
    ebx = MEM32(esi);
    MEM32(edi + 0x10) = ebx;
    ebx = MEM32(esi + 4);
    MEM32(edi + 0x14) = ebx;
    ebx = MEM32(ecx + esi);
    MEM32(edi + 0x18) = ebx;
    ecx = MEM32(ecx + esi + 4);
    MEM32(edi + 0x1C) = ecx;
    ecx = MEM32(esp + 0x18);
    edi = edi + 0x20;
    ecx--;
    /* test ecx, ecx - flags set for next jcc */
    MEM32(esp + 0x18) = ecx;
    if (CMP_G(ecx & ecx, 0)) goto loc_0020F48C; /* jg: greater (signed >) */

loc_0020F5D3: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp);
    esp += 4; return; /* ret */

}

/**
 * sub_0020F5E0
 * Original: 0x0020F5E0 - 0x0020F8A3 (707 bytes, 238 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020F5E0_gen(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020F5E0: ;
    ecx = MEM32(esp + 8);
    eax = MEM32(esp + 4);
    edx = MEM32(ecx + 4);
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    ebp = MEM32(ecx);
    PUSH32(esp, esi);
    MEM32(esp + 0x10) = eax;
    eax = MEM32(ecx + 8);
    PUSH32(esp, edi);
    MEM32(esp + 0x18) = 6;

loc_0020F600: ;
    ecx = MEM32(esp + 0x1C);
    if (TEST_S(ecx, ecx)) goto loc_0020F613; /* jl: less (signed <) */

loc_0020F608: ;
    edx = edx + 0x80;
    goto loc_0020F872;

loc_0020F613: ;
    esi = 2;

loc_0020F618: ;
    edi = (uint32_t)(int32_t)SMEM16(edx);
    ecx = ZX8(MEM8(eax));
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 1));
    MEM8(eax) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 2);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 2));
    MEM8(eax + 1) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 4);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 3));
    MEM8(eax + 2) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 6);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 4));
    MEM8(eax + 3) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 8);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 5));
    MEM8(eax + 4) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xA);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 6));
    MEM8(eax + 5) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xC);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 7));
    MEM8(eax + 6) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xE);
    eax = eax + 8;
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    MEM8(eax + -1) = LO8(ecx);
    edi = (uint32_t)(int32_t)SMEM16(edx + 0x10);
    ecx = ZX8(MEM8(eax));
    edx = edx + 0x10;
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 1));
    MEM8(eax) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 2);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 2));
    MEM8(eax + 1) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 4);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 3));
    MEM8(eax + 2) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 6);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 4));
    MEM8(eax + 3) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 8);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    MEM8(eax + 4) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xA);
    edi = ZX8(MEM8(eax + 5));
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 6));
    MEM8(eax + 5) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xC);
    eax = eax + 8;
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + -1));
    MEM8(eax + -2) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xE);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    MEM8(eax + -1) = LO8(ecx);
    edi = (uint32_t)(int32_t)SMEM16(edx + 0x10);
    ecx = ZX8(MEM8(eax));
    edx = edx + 0x10;
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 1));
    MEM8(eax) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 2);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 2));
    MEM8(eax + 1) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 4);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 3));
    MEM8(eax + 2) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 6);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 4));
    MEM8(eax + 3) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 8);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 5));
    MEM8(eax + 4) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xA);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 6));
    MEM8(eax + 5) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xC);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 7));
    MEM8(eax + 6) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xE);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(eax + 8));
    edi = (uint32_t)(int32_t)SMEM16(edx + 0x10);
    eax = eax + 8;
    edx = edx + 0x10;
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 1));
    MEM8(eax) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 2);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    MEM8(eax + 1) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 4);
    edi = ZX8(MEM8(eax + 2));
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 3));
    MEM8(eax + 2) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 6);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 4));
    MEM8(eax + 3) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 8);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 5));
    MEM8(eax + 4) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xA);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 6));
    MEM8(eax + 5) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xC);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    edi = ZX8(MEM8(eax + 7));
    MEM8(eax + 6) = LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM16(edx + 0xE);
    ebx = ebp;
    ebx = ebx + ecx;
    SET_LO8(ecx, MEM8(edi + ebx));
    MEM8(eax + 7) = LO8(ecx);
    eax = eax + 8;
    edx = edx + 0x10;
    esi--;
    if ((esi != 0)) goto loc_0020F618; /* jne: not equal / not zero */

loc_0020F86F: ;
    eax = eax - 0x40;

loc_0020F872: ;
    MEM32(esp + 0x1C) = MEM32(esp + 0x1C) << 1;
    ebx = MEM32(esp + 0x14);
    esi = eax;
    edi = ebx;
    ecx = 0x10;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    ecx = MEM32(esp + 0x18);
    ebx = ebx + 0x40;
    eax = eax + 0x40;
    ecx--;
    MEM32(esp + 0x14) = ebx;
    MEM32(esp + 0x18) = ecx;
    if ((ecx != 0)) goto loc_0020F600; /* jne: not equal / not zero */

loc_0020F89E: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_0020F8B0
 * Original: 0x0020F8B0 - 0x0020FB2F (639 bytes, 191 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020F8B0(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020F8B0: ;
    PUSH32(esp, ecx);
    ecx = MEM32(esp + 0xC);
    eax = MEM32(esp + 8);
    edx = MEM32(ecx + 0xC);
    PUSH32(esp, ebx);
    ebx = MEM32(ecx);
    PUSH32(esp, ebp);
    ebp = MEM32(ecx + 4);
    PUSH32(esp, esi);
    MEM32(esp + 0x14) = eax;
    eax = MEM32(ecx + 8);
    PUSH32(esp, edi);
    MEM32(esp + 0x10) = 6;
    ecx = MEM32(esp + 0x20);
    if (TEST_S(ecx, ecx)) { g_seh_ebp = ebp; sub_0020FB2F(); return; } /* jl: less (signed <) */

loc_0020F8E0: ;
    ebp = ebp + 0x80;
    esi = 2;
    goto loc_0020F8F0;

    /* nop */

loc_0020F8F0: ;
    ecx = ZX8(MEM8(edx));
    edi = ZX8(MEM8(eax));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 1));
    edi = ZX8(MEM8(eax + 1));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    edi = ZX8(MEM8(eax + 2));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    edi = ZX8(MEM8(eax + 3));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    edi = ZX8(MEM8(eax + 4));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    edi = ZX8(MEM8(eax + 5));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 6));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 7));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 8));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 8));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 9));
    eax = eax + 8;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 9));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 2));
    edx = edx + 8;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 3));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 4));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 5));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 6));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 7));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 8));
    edi = ZX8(MEM8(eax + 8));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 8) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 9));
    edi = ZX8(MEM8(eax + 9));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 9) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 0xA));
    eax = eax + 8;
    edi = ZX8(MEM8(eax + 2));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 0xB));
    edx = edx + 8;
    edi = ZX8(MEM8(eax + 3));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    edi = ZX8(MEM8(eax + 4));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 5));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 6));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 7));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 8));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 8));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 9));
    eax = eax + 8;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edx = edx + 8;
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 1));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 2));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 3));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 4));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 5));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 6));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    edi = ZX8(MEM8(eax + 7));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 7) = LO8(ecx);
    eax = eax + 8;
    edx = edx + 8;
    esi--;
    if ((esi != 0)) goto loc_0020F8F0; /* jne: not equal / not zero */

loc_0020FB2A: ;
    g_seh_ebp = ebp; sub_0020FEED(); return; /* tail jmp 0x0020FEED */

}

/**
 * sub_0020F8D4
 * Original: 0x0020F8D4 - 0x0020FB2F (603 bytes, 178 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020F8D4(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020F8D4: ;
    ecx = MEM32(esp + 0x20);
    if (TEST_S(ecx, ecx)) { g_seh_ebp = ebp; sub_0020FB2F(); return; } /* jl: less (signed <) */

loc_0020F8E0: ;
    ebp = ebp + 0x80;
    esi = 2;
    goto loc_0020F8F0;

    /* nop */

loc_0020F8F0: ;
    ecx = ZX8(MEM8(edx));
    edi = ZX8(MEM8(eax));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 1));
    edi = ZX8(MEM8(eax + 1));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    edi = ZX8(MEM8(eax + 2));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    edi = ZX8(MEM8(eax + 3));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    edi = ZX8(MEM8(eax + 4));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    edi = ZX8(MEM8(eax + 5));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 6));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 7));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 8));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 8));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 9));
    eax = eax + 8;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 9));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 2));
    edx = edx + 8;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 3));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 4));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 5));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 6));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 7));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 8));
    edi = ZX8(MEM8(eax + 8));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 8) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 9));
    edi = ZX8(MEM8(eax + 9));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 9) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 0xA));
    eax = eax + 8;
    edi = ZX8(MEM8(eax + 2));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 0xB));
    edx = edx + 8;
    edi = ZX8(MEM8(eax + 3));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    edi = ZX8(MEM8(eax + 4));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 5));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 6));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 7));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 8));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 8));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 9));
    eax = eax + 8;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edx = edx + 8;
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 1));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 2));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 3));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 4));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 5));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + edi + 1;
    edi = ZX8(MEM8(eax + 6));
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    edi = ZX8(MEM8(eax + 7));
    ecx = ecx + edi + 1;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    MEM8(eax + 7) = LO8(ecx);
    eax = eax + 8;
    edx = edx + 8;
    esi--;
    if ((esi != 0)) goto loc_0020F8F0; /* jne: not equal / not zero */

loc_0020FB2A: ;
    g_seh_ebp = ebp; sub_0020FEED(); return; /* tail jmp 0x0020FEED */

}

/**
 * sub_0020FB2F
 * Original: 0x0020FB2F - 0x0020FEED (958 bytes, 307 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020FB2F(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020FB2F: ;
    MEM32(esp + 0x1C) = 2;
    goto loc_0020FB40;

    /* nop */

loc_0020FB40: ;
    ecx = ZX8(MEM8(edx));
    esi = ZX8(MEM8(eax));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 1));
    esi = ZX8(MEM8(eax + 1));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 2);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    esi = ZX8(MEM8(eax + 2));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 4);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 3));
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 6);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 4));
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 8);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 5));
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xA);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 6));
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xC);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 7));
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xE);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 8));
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 8));
    eax = eax + 8;
    edx = edx + 8;
    ebp = ebp + 0x10;
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 1));
    esi = ZX8(MEM8(eax + 1));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 2);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    esi = ZX8(MEM8(eax + 2));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 4);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 3));
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 6);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 4));
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 8);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 5));
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xA);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 6));
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xC);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 7));
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xE);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 8));
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 8));
    eax = eax + 8;
    edx = edx + 8;
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0x10);
    ebp = ebp + 0x10;
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 1));
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 1));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 2);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    esi = ZX8(MEM8(eax + 2));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 4);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    esi = ZX8(MEM8(eax + 3));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 6);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 4));
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 8);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 5));
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xA);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 6));
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xC);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 7));
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xE);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 8));
    MEM8(eax + 7) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 8));
    eax = eax + 8;
    edx = edx + 8;
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0x10);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    ebp = ebp + 0x10;
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 1));
    MEM8(eax) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 1));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 2);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    MEM8(eax + 1) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 2));
    esi = ZX8(MEM8(eax + 2));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 4);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 3));
    MEM8(eax + 2) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 3));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 6);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 4));
    MEM8(eax + 3) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 4));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 8);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 5));
    MEM8(eax + 4) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 5));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xA);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 6));
    MEM8(eax + 5) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 6));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xC);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    esi = ZX8(MEM8(eax + 7));
    MEM8(eax + 6) = LO8(ecx);
    ecx = ZX8(MEM8(edx + 7));
    ecx = ecx + esi + 1;
    esi = (uint32_t)(int32_t)SMEM16(ebp + 0xE);
    ecx = (uint32_t)((int32_t)ecx >> 1);
    edi = ebx;
    edi = edi + ecx;
    SET_LO8(ecx, MEM8(esi + edi));
    MEM8(eax + 7) = LO8(ecx);
    ecx = MEM32(esp + 0x1C);
    eax = eax + 8;
    edx = edx + 8;
    ebp = ebp + 0x10;
    ecx--;
    MEM32(esp + 0x1C) = ecx;
    if ((ecx != 0)) goto loc_0020FB40; /* jne: not equal / not zero */

    g_seh_ebp = ebp; sub_0020FEED(); return; /* DOA3: restored dropped fall-through to sub_0020FEED */
}

/**
 * sub_0020FEED
 * Original: 0x0020FEED - 0x0020FF30 (67 bytes, 28 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020FEED(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0020FEED: ;
    ecx = MEM32(esp + 0x20);
    edi = MEM32(esp + 0x18);
    ecx = ecx << 1;
    eax = eax - 0x40;
    MEM32(esp + 0x20) = ecx;
    esi = eax;
    ecx = 0x10;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    edi = MEM32(esp + 0x18);
    ecx = MEM32(esp + 0x10);
    edi = edi + 0x40;
    eax = eax + 0x40;
    ecx--;
    MEM32(esp + 0x18) = edi;
    MEM32(esp + 0x10) = ecx;
    if ((ecx != 0)) { g_seh_ebp = ebp; sub_0020F8D4(); return; } /* jne: not equal / not zero */

loc_0020FF24: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    POP32(esp, ecx);
    esp += 4; return; /* ret */

}

/**
 * sub_0020FF30
 * Original: 0x0020FF30 - 0x00210297 (871 bytes, 303 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0020FF30_gen(void)
{

loc_0020FF30: ;
    PUSH32(esp, ebx);
    ebx = MEM32(esp + 0xC);
    ecx = MEM32(ebx);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x14);
    eax = MEM32(esi);
    edx = (uint32_t)(int32_t)SMEM16(esi + 0xC);
    ecx = ecx + eax;
    eax = MEM32(esp + 0xC);
    PUSH32(esp, edi);
    edi = MEM32(eax);
    MEM32(ecx) = edi;
    edi = MEM32(eax + 4);
    MEM32(ecx + 4) = edi;
    edi = MEM32(eax + 8);
    eax = eax + 8;
    eax = eax + 8;
    edx = edx >> 3;
    edx = edx << 3;
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + -4);
    MEM32(ecx + edx + 4) = edi;
    edi = MEM32(eax);
    ecx = ecx + edx;
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + 4);
    MEM32(ecx + edx + 4) = edi;
    edi = MEM32(eax + 8);
    ecx = ecx + edx;
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + 0xC);
    MEM32(ecx + edx + 4) = edi;
    eax = eax + 8;
    edi = MEM32(eax + 8);
    ecx = ecx + edx;
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + 0xC);
    MEM32(ecx + edx + 4) = edi;
    eax = eax + 8;
    edi = MEM32(eax + 8);
    ecx = ecx + edx;
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + 0xC);
    MEM32(ecx + edx + 4) = edi;
    eax = eax + 8;
    edi = MEM32(eax + 8);
    ecx = ecx + edx;
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + 0xC);
    MEM32(ecx + edx + 4) = edi;
    eax = eax + 8;
    edi = MEM32(eax + 8);
    ecx = ecx + edx;
    MEM32(edx + ecx) = edi;
    edi = MEM32(eax + 0xC);
    MEM32(edx + ecx + 4) = edi;
    edi = MEM32(ebx);
    ecx = MEM32(esi + 4);
    eax = eax + 8;
    ecx = ecx + edi;
    edi = MEM32(eax + 8);
    MEM32(ecx) = edi;
    edi = MEM32(eax + 0xC);
    eax = eax + 8;
    MEM32(ecx + 4) = edi;
    edi = MEM32(eax + 8);
    eax = eax + 8;
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + 4);
    ecx = ecx + edx;
    MEM32(ecx + 4) = edi;
    edi = MEM32(eax + 8);
    eax = eax + 8;
    ecx = ecx + edx;
    MEM32(ecx) = edi;
    edi = MEM32(eax + 4);
    MEM32(ecx + 4) = edi;
    edi = MEM32(eax + 8);
    eax = eax + 8;
    ecx = ecx + edx;
    MEM32(ecx) = edi;
    edi = MEM32(eax + 4);
    MEM32(ecx + 4) = edi;
    edi = MEM32(eax + 8);
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + 0xC);
    MEM32(ecx + edx + 4) = edi;
    ecx = ecx + edx;
    eax = eax + 8;
    edi = MEM32(eax + 8);
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + 0xC);
    MEM32(ecx + edx + 4) = edi;
    ecx = ecx + edx;
    eax = eax + 8;
    edi = MEM32(eax + 8);
    MEM32(ecx + edx) = edi;
    edi = MEM32(eax + 0xC);
    MEM32(ecx + edx + 4) = edi;
    ecx = ecx + edx;
    eax = eax + 8;
    edi = MEM32(eax + 8);
    MEM32(edx + ecx) = edi;
    edi = MEM32(eax + 0xC);
    MEM32(edx + ecx + 4) = edi;
    ecx = MEM32(ebx + 4);
    edx = MEM32(esi + 8);
    edi = (uint32_t)(int32_t)SMEM16(esi + 0xE);
    eax = eax + 8;
    ebx = MEM32(eax + 8);
    MEM32(ecx + edx) = ebx;
    ebx = MEM32(eax + 0xC);
    MEM32(ecx + edx + 4) = ebx;
    ecx = ecx + edx;
    eax = eax + 8;
    ebx = MEM32(eax + 0x40);
    MEM32(ecx + 8) = ebx;
    ebx = MEM32(eax + 0x44);
    MEM32(ecx + 0xC) = ebx;
    ebx = MEM32(eax + 8);
    edx = eax + 0x40;
    esi = ecx + 8;
    eax = eax + 8;
    edi = edi >> 3;
    edi = edi << 3;
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 4);
    MEM32(ecx + edi + 4) = ebx;
    ebx = MEM32(edx + 8);
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0xC);
    MEM32(esi + edi + 4) = ebx;
    ebx = MEM32(eax + 8);
    ecx = ecx + edi;
    edx = edx + 8;
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 0xC);
    esi = esi + edi;
    MEM32(ecx + edi + 4) = ebx;
    ebx = MEM32(edx + 8);
    eax = eax + 8;
    ecx = ecx + edi;
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0xC);
    edx = edx + 8;
    esi = esi + edi;
    MEM32(esi + 4) = ebx;
    ebx = MEM32(eax + 8);
    eax = eax + 8;
    ecx = ecx + edi;
    MEM32(ecx) = ebx;
    ebx = MEM32(eax + 4);
    MEM32(ecx + 4) = ebx;
    ebx = MEM32(edx + 8);
    edx = edx + 8;
    esi = esi + edi;
    MEM32(esi) = ebx;
    ebx = MEM32(edx + 4);
    eax = eax + 8;
    ecx = ecx + edi;
    MEM32(esi + 4) = ebx;
    edx = edx + 8;
    ebx = MEM32(eax);
    MEM32(ecx) = ebx;
    ebx = MEM32(eax + 4);
    MEM32(ecx + 4) = ebx;
    ebx = MEM32(edx);
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 4);
    MEM32(esi + edi + 4) = ebx;
    ebx = MEM32(eax + 8);
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 0xC);
    MEM32(ecx + edi + 4) = ebx;
    ebx = MEM32(edx + 8);
    esi = esi + edi;
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0xC);
    MEM32(esi + edi + 4) = ebx;
    eax = eax + 8;
    ebx = MEM32(eax + 8);
    ecx = ecx + edi;
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 0xC);
    MEM32(ecx + edi + 4) = ebx;
    edx = edx + 8;
    ebx = MEM32(edx + 8);
    esi = esi + edi;
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0xC);
    MEM32(esi + edi + 4) = ebx;
    eax = eax + 8;
    ebx = MEM32(eax + 8);
    ecx = ecx + edi;
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 0xC);
    MEM32(ecx + edi + 4) = ebx;
    edx = edx + 8;
    ebx = MEM32(edx + 8);
    esi = esi + edi;
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0xC);
    MEM32(esi + edi + 4) = ebx;
    eax = eax + 8;
    ebx = MEM32(eax + 0x48);
    ecx = ecx + edi;
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 0x4C);
    MEM32(ecx + edi + 4) = ebx;
    edx = edx + 8;
    ebx = MEM32(edx + 0x48);
    esi = esi + edi;
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0x4C);
    eax = eax + 0x48;
    ecx = ecx + edi;
    MEM32(esi + edi + 4) = ebx;
    ebx = MEM32(eax + 8);
    edx = edx + 0x48;
    esi = esi + edi;
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 0xC);
    eax = eax + 8;
    MEM32(ecx + edi + 4) = ebx;
    ebx = MEM32(edx + 8);
    ecx = ecx + edi;
    edx = edx + 8;
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 4);
    esi = esi + edi;
    MEM32(esi + 4) = ebx;
    ebx = MEM32(eax + 8);
    eax = eax + 8;
    ecx = ecx + edi;
    MEM32(ecx) = ebx;
    ebx = MEM32(eax + 4);
    edx = edx + 8;
    MEM32(ecx + 4) = ebx;
    ebx = MEM32(edx);
    esi = esi + edi;
    eax = eax + 8;
    ecx = ecx + edi;
    MEM32(esi) = ebx;
    ebx = MEM32(edx + 4);
    MEM32(esi + 4) = ebx;
    ebx = MEM32(eax);
    MEM32(ecx) = ebx;
    ebx = MEM32(eax + 4);
    MEM32(ecx + 4) = ebx;
    ebx = MEM32(edx + 8);
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0xC);
    MEM32(esi + edi + 4) = ebx;
    ebx = MEM32(eax + 8);
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 0xC);
    MEM32(ecx + edi + 4) = ebx;
    edx = edx + 8;
    ebx = MEM32(edx + 8);
    esi = esi + edi;
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0xC);
    MEM32(esi + edi + 4) = ebx;
    eax = eax + 8;
    ebx = MEM32(eax + 8);
    ecx = ecx + edi;
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 0xC);
    MEM32(ecx + edi + 4) = ebx;
    edx = edx + 8;
    ebx = MEM32(edx + 8);
    esi = esi + edi;
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0xC);
    MEM32(esi + edi + 4) = ebx;
    eax = eax + 8;
    ebx = MEM32(eax + 8);
    ecx = ecx + edi;
    edx = edx + 8;
    MEM32(ecx + edi) = ebx;
    ebx = MEM32(eax + 0xC);
    esi = esi + edi;
    MEM32(ecx + edi + 4) = ebx;
    ebx = MEM32(edx + 8);
    eax = eax + 8;
    ecx = ecx + edi;
    MEM32(esi + edi) = ebx;
    ebx = MEM32(edx + 0xC);
    edx = edx + 8;
    esi = esi + edi;
    MEM32(esi + 4) = ebx;
    ebx = MEM32(eax + 8);
    MEM32(edi + ecx) = ebx;
    eax = MEM32(eax + 0xC);
    MEM32(edi + ecx + 4) = eax;
    ecx = MEM32(edx + 8);
    MEM32(edi + esi) = ecx;
    edx = MEM32(edx + 0xC);
    MEM32(edi + esi + 4) = edx;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_002102A0
 * Original: 0x002102A0 - 0x0021038E (238 bytes, 84 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002102A0_gen(void)
{

loc_002102A0: ;
    eax = MEM32(esp + 8);
    PUSH32(esp, esi);
    esi = MEM32(esp + 8);
    ecx = MEM32(esi + 0x14);
    edx = MEM32(esi + 0xC);
    edx = edx >> 3;
    edx = edx << 3;
    PUSH32(esp, edi);
    edi = MEM32(ecx);
    MEM32(eax) = edi;
    edi = MEM32(ecx + 4);
    MEM32(eax + 4) = edi;
    edi = MEM32(ecx + edx);
    MEM32(eax + 8) = edi;
    edi = MEM32(ecx + edx + 4);
    ecx = ecx + edx;
    MEM32(eax + 0xC) = edi;
    edi = MEM32(ecx + edx);
    MEM32(eax + 0x10) = edi;
    edi = MEM32(ecx + edx + 4);
    ecx = ecx + edx;
    MEM32(eax + 0x14) = edi;
    edi = MEM32(ecx + edx);
    MEM32(eax + 0x18) = edi;
    edi = MEM32(ecx + edx + 4);
    ecx = ecx + edx;
    MEM32(eax + 0x1C) = edi;
    edi = MEM32(ecx + edx);
    MEM32(eax + 0x20) = edi;
    edi = MEM32(ecx + edx + 4);
    ecx = ecx + edx;
    MEM32(eax + 0x24) = edi;
    edi = MEM32(ecx + edx);
    ecx = ecx + edx;
    MEM32(eax + 0x28) = edi;
    edi = MEM32(ecx + 4);
    MEM32(eax + 0x2C) = edi;
    edi = MEM32(ecx + edx);
    ecx = ecx + edx;
    MEM32(eax + 0x30) = edi;
    edi = MEM32(ecx + 4);
    MEM32(eax + 0x34) = edi;
    edi = MEM32(edx + ecx);
    MEM32(eax + 0x38) = edi;
    ecx = MEM32(edx + ecx + 4);
    edx = MEM32(eax);
    MEM32(eax + 0x3C) = ecx;
    ecx = MEM32(esi + 4);
    MEM32(ecx) = edx;
    edx = MEM32(eax + 4);
    MEM32(ecx + 4) = edx;
    edx = MEM32(eax + 8);
    MEM32(ecx + 8) = edx;
    edx = MEM32(eax + 0xC);
    MEM32(ecx + 0xC) = edx;
    edx = MEM32(eax + 0x10);
    MEM32(ecx + 0x10) = edx;
    edx = MEM32(eax + 0x14);
    MEM32(ecx + 0x14) = edx;
    edx = MEM32(eax + 0x18);
    MEM32(ecx + 0x18) = edx;
    edx = MEM32(eax + 0x1C);
    MEM32(ecx + 0x1C) = edx;
    edx = MEM32(eax + 0x20);
    ecx = ecx + 0x20;
    MEM32(ecx) = edx;
    edx = MEM32(eax + 0x24);
    MEM32(ecx + 4) = edx;
    edx = MEM32(eax + 0x28);
    MEM32(ecx + 8) = edx;
    edx = MEM32(eax + 0x2C);
    MEM32(ecx + 0xC) = edx;
    edx = MEM32(eax + 0x30);
    MEM32(ecx + 0x10) = edx;
    edx = MEM32(eax + 0x34);
    MEM32(ecx + 0x14) = edx;
    edx = MEM32(eax + 0x38);
    MEM32(ecx + 0x18) = edx;
    eax = MEM32(eax + 0x3C);
    MEM32(ecx + 0x1C) = eax;
    eax = ecx + 0x20;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_002103A0
 * Original: 0x002103A0 - 0x00210590 (496 bytes, 177 insns)
 * Category: game_vtable
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002103A0_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_002103A0: ;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    ebp = MEM32(esp + 0x10);
    PUSH32(esp, esi);
    PUSH32(esp, edi);

loc_002103A9: ;
    edi = MEM32(ebp);
    edx = MEM32(ebp + 8);
    ebx = MEM32(ebp + 4);
    eax = MEM32(ebp + 0xC);
    ecx = edi;
    ecx = ecx >> 9;
    /* cmp edx, 9 - flags set for next jcc */
    MEM32(esp + 0x18) = ebx;
    MEM32(esp + 0x10) = ecx;
    if (CMP_LE(edx, 9)) goto loc_002103D8; /* jle: less or equal (signed <=) */

loc_002103C7: ;
    ecx = 0x29;
    ecx = ecx - edx;
    esi = ebx;
    esi = esi >> LO8(ecx);
    ecx = MEM32(esp + 0x10);
    ecx = ecx | esi;

loc_002103D8: ;
    if (TEST_Z(ecx, ecx)) goto loc_0021054B; /* je: equal / zero */

loc_002103E0: ;
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    ecx = MEM32(ebp + 0x29C);
    MEM32(esp + 0x10) = ecx;
    /* nop */

loc_002103F0: ;
    esi = edi;
    esi = esi >> 0x14;
    if (CMP_LE(edx, 0x14)) goto loc_00210409; /* jle: less or equal (signed <=) */

loc_002103FA: ;
    ecx = 0x34;
    ecx = ecx - edx;
    ebx = ebx >> LO8(ecx);
    esi = esi | ebx;
    _fs1 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    ebx = MEM32(esp + 0x18);

loc_00210409: ;
    if (TEST_NZ(esi, 0xFFFFFF00u)) goto loc_00210419; /* jne: not equal / not zero */

loc_00210411: ;
    ecx = MEM32(0xC3FB44);
    goto loc_00210422;

loc_00210419: ;
    ecx = MEM32(0xC3F820);
    esi = esi >> 6;

loc_00210422: ;
    esi = (uint32_t)(int32_t)SMEM16(ecx + esi * 2);
    ecx = esi;
    ecx = ecx & 0xF;
    edx = edx + ecx;
    if (CMP_L(edx, 0x20)) goto loc_00210465; /* jl: less (signed <) */

loc_00210432: ;
    edx = edx - 0x20;
    edi = ebx;
    ebx = ZX8(MEM8(eax + 1));
    ecx = edx;
    edi = edi << LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM8(eax);
    eax++;
    ecx = ecx << 8;
    ecx = ecx | ebx;
    ebx = ZX8(MEM8(eax + 1));
    eax++;
    ecx = ecx << 8;
    ecx = ecx | ebx;
    ebx = ZX8(MEM8(eax + 1));
    eax++;
    ecx = ecx << 8;
    ecx = ecx | ebx;
    ebx = ecx;
    MEM32(esp + 0x18) = ebx;
    eax++;
    goto loc_00210467;

loc_00210465: ;
    edi = edi << LO8(ecx);

loc_00210467: ;
    ecx = esi;
    ecx = ecx >> 2;
    ecx = ZX8(LO8(ecx));
    ecx = ecx >> 2;
    if (CMP_EQ(ecx, 0x22)) goto loc_002103F0; /* je: equal / zero */

loc_0021047B: ;
    if (CMP_NE(ecx, 0x23)) goto loc_0021048C; /* jne: not equal / not zero */

loc_00210480: ;
    MEM32(ebp + 0x29C) = MEM32(ebp + 0x29C) + 0x21;
    goto loc_002103F0;

loc_0021048C: ;
    if (CMP_EQ(ecx, 0x24)) goto loc_0021054B; /* je: equal / zero */

loc_00210495: ;
    MEM32(ebp + 0x29C) = MEM32(ebp + 0x29C) + ecx;
    ecx = MEM32(ebp + 0x29C);
    esi = esi >> 0xA;
    MEM32(ebp + 0x2A4) = esi;
    if (CMP_G(ecx, MEM32(ebp + 0x2A0))) goto loc_0021054B; /* jg: greater (signed >) */

loc_002104B6: ;
    ecx = ecx - MEM32(esp + 0x10);
    if (CMP_EQ(ecx, 0xFFFFFFFEu)) goto loc_0021054B; /* je: equal / zero */

loc_002104C3: ;
    if (TEST_Z(MEM8(ebp + 0x2A4), 0x10)) goto loc_00210529; /* je: equal / zero */

loc_002104CC: ;
    if (CMP_L(edx, 0x1B)) goto loc_00210518; /* jl: less (signed <) */

loc_002104D1: ;
    edx = edx - 0x1B;
    if ((edx == 0)) goto loc_002104EC; /* je: equal / zero */

loc_002104D6: ;
    ecx = 5;
    ecx = ecx - edx;
    esi = ebx;
    esi = esi >> LO8(ecx);
    ecx = edx;
    esi = esi | edi;
    esi = esi >> 0x1B;
    ebx = ebx << LO8(ecx);
    goto loc_002104F1;

loc_002104EC: ;
    esi = edi;
    esi = esi >> 0x1B;

loc_002104F1: ;
    ecx = (uint32_t)(int32_t)SMEM8(eax);
    eax++;
    ecx = ecx << 8;
    edi = ebx;
    ebx = ZX8(MEM8(eax));
    ecx = ecx | ebx;
    ebx = ZX8(MEM8(eax + 1));
    eax++;
    ecx = ecx << 8;
    ecx = ecx | ebx;
    ebx = ZX8(MEM8(eax + 1));
    eax++;
    ecx = ecx << 8;
    ecx = ecx | ebx;
    ebx = ecx;
    eax++;
    goto loc_00210523;

loc_00210518: ;
    esi = edi;
    edx = edx + 5;
    esi = esi >> 0x1B;
    edi = edi << 5;

loc_00210523: ;
    MEM32(ebp + 0x250) = esi;

loc_00210529: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    MEM32(ebp) = edi;
    MEM32(ebp + 4) = ebx;
    MEM32(ebp + 8) = edx;
    MEM32(ebp + 0xC) = eax;
    { uint32_t _icall_t = MEM32(ebp + 0x234); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021053C: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    { uint32_t _icall_t = MEM32(ebp + 0x23C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00210543: ;
    esp = esp + 8;
    goto loc_002103A9;

loc_0021054B: ;
    esi = MEM32(esp + 0x24);
    edi = MEM32(esi);
    edx = edx + 7;
    edx = (uint32_t)((int32_t)edx >> 3);
    ecx = edx + eax + -8;
    edx = MEM32(esp + 0x1C);
    ebx = MEM32(edx);
    eax = ecx;
    eax = eax - ebx;
    edi = edi + eax;
    MEM32(esi) = edi;
    edi = MEM32(esp + 0x20);
    ebp = MEM32(edi);
    PUSH32(esp, esi);
    ebp = ebp - eax;
    PUSH32(esp, edi);
    MEM32(edi) = ebp;
    PUSH32(esp, edx);
    MEM32(edx) = ecx;
    _fs3 = (uint32_t)(ebp); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_001AAA10(); /* call 0x001AAA10 */

loc_0021057D: ;
    esp = esp + 0xC;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    POP32(esp, ecx);
    esp += 4; return; /* ret */

}

/**
 * sub_002105A0
 * Original: 0x002105A0 - 0x002105B3 (19 bytes, 7 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002105A0_gen(void)
{

loc_002105A0: ;
    eax = MEM32(esp + 4);
    ecx = 0; /* xor self */
    MEM32(eax + 0x10) = ecx;
    MEM32(eax + 0x14) = ecx;
    MEM32(eax + 0x18) = ecx;
    MEM32(eax + 0x1C) = ecx;
    esp += 4; return; /* ret */

}

/**
 * sub_002105C0
 * Original: 0x002105C0 - 0x002105DC (28 bytes, 6 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002105C0_gen(void)
{

loc_002105C0: ;
    eax = MEM32(esp + 4);
    ecx = 0x400;
    MEM32(eax + 0x2AC) = ecx;
    MEM32(eax + 0x2B4) = ecx;
    MEM32(eax + 0x2B0) = ecx;
    esp += 4; return; /* ret */

}

/**
 * sub_002105E0
 * Original: 0x002105E0 - 0x00210793 (435 bytes, 159 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002105E0_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_002105E0: ;
    esp = esp - 8;
    eax = MEM32(esp + 0xC);
    edx = MEM32(eax + 0xC);
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    ebp = MEM32(eax + 4);
    PUSH32(esp, esi);
    esi = MEM32(eax + 8);
    PUSH32(esp, edi);
    edi = MEM32(eax);
    ebx = edi;
    ebx = ebx >> 0x15;
    /* cmp esi, 0x15 - flags set for next jcc */
    MEM32(esp + 0x14) = 0;
    if (CMP_LE(esi, 0x15)) goto loc_00210619; /* jle: less or equal (signed <=) */

loc_00210608: ;
    ecx = 0x35;
    ecx = ecx - esi;
    eax = ebp;
    eax = eax >> LO8(ecx);
    ebx = ebx | eax;
    _fs0 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = MEM32(esp + 0x1C);

loc_00210619: ;
    if (TEST_NZ(ebx, 0xFFFFFF80u)) goto loc_00210629; /* jne: not equal / not zero */

loc_00210621: ;
    ecx = MEM32(0xC3FB48);
    goto loc_00210632;

loc_00210629: ;
    ecx = MEM32(0xC3F02C);
    ebx = ebx >> 6;

loc_00210632: ;
    ecx = (uint32_t)(int32_t)SMEM16(ecx + ebx * 2);
    ebx = SX8(LO8(ecx));
    /* cmp ebx, 0x7F - flags set for next jcc */
    MEM32(esp + 0x1C) = ebx;
    if (CMP_NE(ebx, 0x7F)) goto loc_0021064F; /* jne: not equal / not zero */

loc_00210642: ;
    MEM32(esp + 0x14) = 0xFFFFFFFFu;
    goto loc_0021077C;

loc_0021064F: ;
    ecx = ecx >> 8;
    ecx = ZX8(LO8(ecx));
    esi = esi + ecx;
    if (CMP_L(esi, 0x20)) goto loc_0021068B; /* jl: less (signed <) */

loc_0021065C: ;
    esi = esi - 0x20;
    edi = ebp;
    ebp = ZX8(MEM8(edx + 1));
    ecx = esi;
    edi = edi << LO8(ecx);
    ecx = (uint32_t)(int32_t)SMEM8(edx);
    edx++;
    ecx = ecx << 8;
    ecx = ecx | ebp;
    ebp = ZX8(MEM8(edx + 1));
    edx++;
    ecx = ecx << 8;
    ecx = ecx | ebp;
    ebp = ZX8(MEM8(edx + 1));
    edx++;
    ecx = ecx << 8;
    ecx = ecx | ebp;
    ebp = ecx;
    edx++;
    goto loc_0021068D;

loc_0021068B: ;
    edi = edi << LO8(ecx);

loc_0021068D: ;
    if (TEST_NZ(ebx, ebx)) goto loc_002106A2; /* jne: not equal / not zero */

loc_00210691: ;
    ecx = MEM32(esp + 0x28);
    ebx = MEM32(ecx);
    ecx = MEM32(esp + 0x24);
    MEM32(ecx) = ebx;
    goto loc_00210771;

loc_002106A2: ;
    ecx = MEM32(esp + 0x20);
    ebx = MEM32(ecx + 4);
    if (TEST_Z(ebx, ebx)) goto loc_00210745; /* je: equal / zero */

loc_002106B1: ;
    ecx = 0x20;
    ecx = ecx - ebx;
    /* cmp esi, ecx - flags set for next jcc */
    MEM32(esp + 0x10) = ecx;
    if (CMP_L(esi, ecx)) goto loc_00210709; /* jl: less (signed <) */

loc_002106C0: ;
    esi = esi + ebx + -32;
    if (TEST_Z(esi, esi)) goto loc_002106DE; /* je: equal / zero */

loc_002106C8: ;
    ecx = ebx;
    ecx = ecx - esi;
    ebx = ebp;
    ebx = ebx >> LO8(ecx);
    ecx = MEM32(esp + 0x10);
    ebx = ebx | edi;
    ebx = ebx >> LO8(ecx);
    ecx = esi;
    ebp = ebp << LO8(ecx);
    goto loc_002106E2;

loc_002106DE: ;
    ebx = edi;
    ebx = ebx >> LO8(ecx);

loc_002106E2: ;
    ecx = (uint32_t)(int32_t)SMEM8(edx);
    edx++;
    ecx = ecx << 8;
    edi = ebp;
    ebp = ZX8(MEM8(edx));
    ecx = ecx | ebp;
    ebp = ZX8(MEM8(edx + 1));
    edx++;
    ecx = ecx << 8;
    ecx = ecx | ebp;
    ebp = ZX8(MEM8(edx + 1));
    edx++;
    ecx = ecx << 8;
    ecx = ecx | ebp;
    ebp = ecx;
    edx++;
    goto loc_00210718;

loc_00210709: ;
    esi = esi + ebx;
    ebx = edi;
    ebx = ebx >> LO8(ecx);
    ecx = MEM32(esp + 0x20);
    ecx = MEM32(ecx + 4);
    edi = edi << LO8(ecx);

loc_00210718: ;
    ecx = MEM32(esp + 0x20);
    ecx = MEM32(ecx + 0xC);
    ecx = ecx - ebx;
    ebx = MEM32(esp + 0x1C);
    ecx--;
    MEM32(esp + 0x10) = ecx;
    ecx = MEM32(esp + 0x20);
    ecx = MEM32(ecx + 4);
    ebx = ebx << LO8(ecx);
    ecx = MEM32(esp + 0x10);
    if (CMP_LE(ebx & ebx, 0)) goto loc_0021073F; /* jle: less or equal (signed <=) */

loc_0021073B: ;
    ebx = ebx - ecx;
    goto loc_00210741;

loc_0021073F: ;
    ebx = ebx + ecx;

loc_00210741: ;
    MEM32(esp + 0x1C) = ebx;

loc_00210745: ;
    ecx = MEM32(esp + 0x28);
    ebx = MEM32(ecx);
    ebx = ebx + MEM32(esp + 0x1C);
    ecx = MEM32(esp + 0x20);
    ecx = MEM32(ecx + 8);
    ebx = ebx << LO8(ecx);
    ecx = MEM32(esp + 0x20);
    ecx = MEM32(ecx + 8);
    ebx = (uint32_t)((int32_t)ebx >> LO8(ecx));
    _fs2 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    ecx = MEM32(esp + 0x24);
    MEM32(ecx) = ebx;
    ecx = MEM32(esp + 0x28);
    MEM32(ecx) = ebx;
    ecx = MEM32(esp + 0x24);

loc_00210771: ;
    ebx = MEM32(esp + 0x20);
    if (CMP_EQ(MEM32(ebx), 0)) goto loc_0021077C; /* je: equal / zero */

loc_0021077A: ;
    MEM32(ecx) = MEM32(ecx) << 1;

loc_0021077C: ;
    MEM32(eax) = edi;
    POP32(esp, edi);
    MEM32(eax + 8) = esi;
    POP32(esp, esi);
    MEM32(eax + 4) = ebp;
    POP32(esp, ebp);
    MEM32(eax + 0xC) = edx;
    eax = MEM32(esp + 8);
    POP32(esp, ebx);
    esp = esp + 8;
    esp += 4; return; /* ret */

}

/**
 * sub_002107A0
 * Original: 0x002107A0 - 0x00210C60 (1216 bytes, 392 insns)
 * Category: game_vtable
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002107A0_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0, _fs10 = 0, _fs11 = 0, _fs12 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_002107A0: ;
    esp = esp - 0xC;
    _fs0 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x1C);
    edx = MEM32(esi + 4);
    PUSH32(esp, edi);
    MEM32(esp + 0x14) = 1;
    MEM32(esp + 0x20) = edx;

loc_002107BA: ;
    ebx = MEM32(esi);
    ebp = MEM32(esi + 8);
    edi = MEM32(esi + 0xC);
    eax = ebx;
    eax = eax >> 9;
    /* cmp ebp, 9 - flags set for next jcc */
    MEM32(esp + 0x10) = eax;
    if (CMP_LE(ebp, 9)) goto loc_002107E3; /* jle: less or equal (signed <=) */

loc_002107D0: ;
    ecx = 0x29;
    ecx = ecx - ebp;
    eax = edx;
    eax = eax >> LO8(ecx);
    ecx = eax;
    eax = MEM32(esp + 0x10);
    eax = eax | ecx;

loc_002107E3: ;
    if (TEST_Z(eax, eax)) goto loc_00210C1A; /* je: equal / zero */

loc_002107EB: ;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = MEM32(esi + 0x29C);
    MEM32(esp + 0x18) = eax;

loc_002107F5: ;
    eax = ebx;
    eax = eax >> 0x15;
    if (CMP_LE(ebp, 0x15)) goto loc_0021080E; /* jle: less or equal (signed <=) */

loc_002107FF: ;
    ecx = 0x35;
    ecx = ecx - ebp;
    edx = edx >> LO8(ecx);
    eax = eax | edx;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    edx = MEM32(esp + 0x20);

loc_0021080E: ;
    if (TEST_NZ(eax, 0xFFFFFF80u)) goto loc_00210825; /* jne: not equal / not zero */

loc_00210815: ;
    ecx = MEM32(0xC3F660);
    eax = (uint32_t)(int32_t)SMEM16(ecx + eax * 2);
    MEM32(esp + 0x10) = eax;
    goto loc_00210836;

loc_00210825: ;
    ecx = MEM32(0xC3F444);
    eax = eax >> 6;
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = (uint32_t)(int32_t)SMEM16(ecx + eax * 2);
    MEM32(esp + 0x10) = eax;

loc_00210836: ;
    ecx = eax;
    ecx = ecx & 0xF;
    ebp = ebp + ecx;
    if (CMP_L(ebp, 0x20)) goto loc_00210879; /* jl: less (signed <) */

loc_00210842: ;
    eax = (uint32_t)(int32_t)SMEM8(edi);
    ebp = ebp - 0x20;
    ebx = edx;
    ecx = ebp;
    ebx = ebx << LO8(ecx);
    ecx = ZX8(MEM8(edi + 1));
    eax = eax << 8;
    edi++;
    edx = ZX8(MEM8(edi + 1));
    eax = eax | ecx;
    edi++;
    ecx = ZX8(MEM8(edi + 1));
    eax = eax << 8;
    eax = eax | edx;
    edi++;
    eax = eax << 8;
    eax = eax | ecx;
    MEM32(esp + 0x20) = eax;
    edx = eax;
    eax = MEM32(esp + 0x10);
    edi++;
    goto loc_0021087B;

loc_00210879: ;
    ebx = ebx << LO8(ecx);

loc_0021087B: ;
    ecx = eax;
    ecx = ecx >> 2;
    ecx = ZX8(LO8(ecx));
    ecx = ecx >> 2;
    if (CMP_EQ(ecx, 0x22)) goto loc_002107F5; /* je: equal / zero */

loc_0021088F: ;
    if (CMP_NE(ecx, 0x23)) goto loc_002108A0; /* jne: not equal / not zero */

loc_00210894: ;
    MEM32(esi + 0x29C) = MEM32(esi + 0x29C) + 0x21;
    goto loc_002107F5;

loc_002108A0: ;
    if (CMP_EQ(ecx, 0x24)) goto loc_00210C1A; /* je: equal / zero */

loc_002108A9: ;
    MEM32(esi + 0x29C) = MEM32(esi + 0x29C) + ecx;
    ecx = MEM32(esi + 0x29C);
    eax = eax >> 0xA;
    MEM32(esi + 0x2A4) = eax;
    if (CMP_G(ecx, MEM32(esi + 0x2A0))) goto loc_00210C1A; /* jg: greater (signed >) */

loc_002108CA: ;
    ecx = ecx - MEM32(esp + 0x18);
    if (CMP_EQ(ecx, 0xFFFFFFFEu)) goto loc_00210C1A; /* je: equal / zero */

loc_002108D7: ;
    eax = MEM32(esp + 0x14);
    if (TEST_NZ(eax, eax)) goto loc_0021090A; /* jne: not equal / not zero */

loc_002108DF: ;
    if (CMP_BE(ecx, 1)) goto loc_0021090A; /* jbe: below or equal (unsigned <=) */

loc_002108E4: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ecx);
    PUSH32(esp, esi);
    _fs5 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(esi + 0x230); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002108EC: ;
    edx = MEM32(esp + 0x28);
    eax = 0x400;
    esp = esp + 8;
    MEM32(esi + 0x2AC) = eax;
    MEM32(esi + 0x2B4) = eax;
    MEM32(esi + 0x2B0) = eax;

loc_0021090A: ;
    if (TEST_NZ(MEM8(esi + 0x2A4), 0x20)) goto loc_00210988; /* jne: not equal / not zero */

loc_00210913: ;
    eax = ebx;
    eax = eax >> 0x1A;
    /* cmp ebp, 0x1A - flags set for next jcc */
    MEM32(esp + 0x10) = eax;
    if (CMP_LE(ebp, 0x1A)) goto loc_00210934; /* jle: less or equal (signed <=) */

loc_00210921: ;
    ecx = 0x3A;
    ecx = ecx - ebp;
    eax = edx;
    eax = eax >> LO8(ecx);
    ecx = eax;
    eax = MEM32(esp + 0x10);
    eax = eax | ecx;

loc_00210934: ;
    ecx = MEM32(0xC3FA00);
    eax = (uint32_t)(int32_t)SMEM16(ecx + eax * 2);
    ecx = eax;
    ecx = ecx >> 8;
    MEM32(esi + 0x2A4) = ecx;
    ecx = ZX8(LO8(eax));
    ebp = ebp + ecx;
    if (CMP_L(ebp, 0x20)) goto loc_00210986; /* jl: less (signed <) */

loc_00210953: ;
    eax = (uint32_t)(int32_t)SMEM8(edi);
    ebp = ebp - 0x20;
    ebx = edx;
    edx = ZX8(MEM8(edi + 1));
    ecx = ebp;
    ebx = ebx << LO8(ecx);
    edi++;
    ecx = ZX8(MEM8(edi + 1));
    eax = eax << 8;
    eax = eax | edx;
    edi++;
    edx = ZX8(MEM8(edi + 1));
    eax = eax << 8;
    eax = eax | ecx;
    edi++;
    eax = eax << 8;
    eax = eax | edx;
    MEM32(esp + 0x20) = eax;
    edi++;
    edx = eax;
    goto loc_00210988;

loc_00210986: ;
    ebx = ebx << LO8(ecx);

loc_00210988: ;
    if (TEST_Z(MEM8(esi + 0x2A4), 0x10)) goto loc_002109F2; /* je: equal / zero */

loc_00210991: ;
    if (CMP_L(ebp, 0x1B)) goto loc_002109E1; /* jl: less (signed <) */

loc_00210996: ;
    ebp = ebp - 0x1B;
    if ((ebp == 0)) goto loc_002109B1; /* je: equal / zero */

loc_0021099B: ;
    ecx = 5;
    ecx = ecx - ebp;
    eax = edx;
    eax = eax >> LO8(ecx);
    ecx = ebp;
    eax = eax | ebx;
    eax = eax >> 0x1B;
    edx = edx << LO8(ecx);
    goto loc_002109B6;

loc_002109B1: ;
    eax = ebx;
    eax = eax >> 0x1B;

loc_002109B6: ;
    ecx = (uint32_t)(int32_t)SMEM8(edi);
    edi++;
    ecx = ecx << 8;
    ebx = edx;
    edx = ZX8(MEM8(edi));
    ecx = ecx | edx;
    edx = ZX8(MEM8(edi + 1));
    edi++;
    ecx = ecx << 8;
    ecx = ecx | edx;
    edx = ZX8(MEM8(edi + 1));
    edi++;
    ecx = ecx << 8;
    ecx = ecx | edx;
    MEM32(esp + 0x20) = ecx;
    edi++;
    edx = ecx;
    goto loc_002109EC;

loc_002109E1: ;
    eax = ebx;
    ebp = ebp + 5;
    eax = eax >> 0x1B;
    ebx = ebx << 5;

loc_002109EC: ;
    MEM32(esi + 0x250) = eax;

loc_002109F2: ;
    if (TEST_Z(MEM8(esi + 0x2A4), 8)) goto loc_00210A5C; /* je: equal / zero */

loc_002109FB: ;
    eax = esi + 0x264;
    PUSH32(esp, eax);
    ecx = esi + 0x26C;
    MEM32(esi + 0xC) = edi;
    PUSH32(esp, ecx);
    edi = esi + 0x254;
    PUSH32(esp, edi);
    PUSH32(esp, esi);
    MEM32(esi) = ebx;
    MEM32(esi + 4) = edx;
    MEM32(esi + 8) = ebp;
    _fs6 = (uint32_t)(MEM8(esi + 0x2A4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002105E0(); /* call 0x002105E0 */

loc_00210A21: ;
    edx = esi + 0x268;
    PUSH32(esp, edx);
    MEM32(esp + 0x2C) = eax;
    eax = esi + 0x270;
    PUSH32(esp, eax);
    PUSH32(esp, edi);
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_002105E0(); /* call 0x002105E0 */

loc_00210A3A: ;
    ecx = MEM32(esi + 4);
    ebx = MEM32(esi);
    ebp = MEM32(esi + 8);
    edi = MEM32(esi + 0xC);
    MEM32(esp + 0x40) = ecx;
    ecx = MEM32(esp + 0x38);
    esp = esp + 0x20;
    eax = eax | ecx;
    if ((eax != 0)) goto loc_00210C1A; /* jne: not equal / not zero */

loc_00210A58: ;
    edx = MEM32(esp + 0x20);

loc_00210A5C: ;
    if (TEST_Z(MEM8(esi + 0x2A4), 4)) goto loc_00210AC6; /* je: equal / zero */

loc_00210A65: ;
    MEM32(esi + 4) = edx;
    edx = esi + 0x288;
    PUSH32(esp, edx);
    eax = esi + 0x290;
    MEM32(esi + 0xC) = edi;
    PUSH32(esp, eax);
    edi = esi + 0x278;
    PUSH32(esp, edi);
    PUSH32(esp, esi);
    MEM32(esi) = ebx;
    MEM32(esi + 8) = ebp;
    _fs7 = (uint32_t)(MEM8(esi + 0x2A4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002105E0(); /* call 0x002105E0 */

loc_00210A8B: ;
    ecx = esi + 0x28C;
    PUSH32(esp, ecx);
    edx = esi + 0x294;
    PUSH32(esp, edx);
    PUSH32(esp, edi);
    PUSH32(esp, esi);
    MEM32(esp + 0x38) = eax;
    PUSH32(esp, 0); sub_002105E0(); /* call 0x002105E0 */

loc_00210AA4: ;
    ecx = MEM32(esi + 4);
    ebx = MEM32(esi);
    ebp = MEM32(esi + 8);
    edi = MEM32(esi + 0xC);
    MEM32(esp + 0x40) = ecx;
    ecx = MEM32(esp + 0x38);
    esp = esp + 0x20;
    eax = eax | ecx;
    if ((eax != 0)) goto loc_00210C1A; /* jne: not equal / not zero */

loc_00210AC2: ;
    edx = MEM32(esp + 0x20);

loc_00210AC6: ;
    if (TEST_Z(MEM8(esi + 0x2A4), 2)) goto loc_00210B49; /* je: equal / zero */

loc_00210ACF: ;
    eax = ebx;
    eax = eax >> 0x17;
    /* cmp ebp, 0x17 - flags set for next jcc */
    MEM32(esp + 0x10) = eax;
    if (CMP_LE(ebp, 0x17)) goto loc_00210AF0; /* jle: less or equal (signed <=) */

loc_00210ADD: ;
    ecx = 0x37;
    ecx = ecx - ebp;
    eax = edx;
    eax = eax >> LO8(ecx);
    ecx = eax;
    eax = MEM32(esp + 0x10);
    eax = eax | ecx;

loc_00210AF0: ;
    ecx = MEM32(0xC3FA64);
    eax = (uint32_t)(int32_t)SMEM16(ecx + eax * 2);
    ecx = eax;
    ecx = ecx & 0xFFFFFFF0u;
    ecx = ecx << 0x10;
    MEM32(esi + 0x2A8) = ecx;
    ecx = ZX8(LO8(eax));
    ebp = ebp + ecx;
    if (CMP_L(ebp, 0x20)) goto loc_00210B45; /* jl: less (signed <) */

loc_00210B12: ;
    eax = (uint32_t)(int32_t)SMEM8(edi);
    ebp = ebp - 0x20;
    ebx = edx;
    edx = ZX8(MEM8(edi + 1));
    ecx = ebp;
    ebx = ebx << LO8(ecx);
    edi++;
    ecx = ZX8(MEM8(edi + 1));
    eax = eax << 8;
    eax = eax | edx;
    edi++;
    edx = ZX8(MEM8(edi + 1));
    eax = eax << 8;
    eax = eax | ecx;
    edi++;
    eax = eax << 8;
    eax = eax | edx;
    MEM32(esp + 0x20) = eax;
    edi++;
    edx = eax;
    goto loc_00210B53;

loc_00210B45: ;
    ebx = ebx << LO8(ecx);
    goto loc_00210B53;

loc_00210B49: ;
    MEM32(esi + 0x2A8) = 0;

loc_00210B53: ;
    /* test MEM8(esi + 0x2A4), 1 - flags set for next jcc */
    _fs8 = (uint32_t)(MEM8(esi + 0x2A4)); /* flag operand kept for a later jcc */
    MEM32(esi) = ebx;
    MEM32(esi + 4) = edx;
    MEM32(esi + 8) = ebp;
    MEM32(esi + 0xC) = edi;
    if (TEST_Z(LO8(_fs8), 1)) goto loc_00210BBC; /* je: equal / zero */

loc_00210B67: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(esi + 0x234); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00210B6E: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(esi + 0x23C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00210B75: ;
    esp = esp + 8;
    eax = 0; /* xor self */
    MEM32(esi + 0x264) = eax;
    MEM32(esi + 0x268) = eax;
    MEM32(esi + 0x26C) = eax;
    MEM32(esi + 0x270) = eax;
    MEM32(esi + 0x288) = eax;
    MEM32(esi + 0x28C) = eax;
    MEM32(esi + 0x290) = eax;
    MEM32(esi + 0x294) = eax;
    ecx = MEM32(esi + 4);
    MEM32(esp + 0x20) = ecx;
    MEM32(esp + 0x14) = eax;
    edx = ecx;
    goto loc_002107BA;

loc_00210BBC: ;
    eax = MEM32(esi + 0x2A8);
    if (TEST_Z(eax, eax)) goto loc_00210BD0; /* je: equal / zero */

loc_00210BC6: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    _fs9 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(esi + 0x238); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00210BCD: ;
    esp = esp + 4;

loc_00210BD0: ;
    eax = MEM32(esi + 0x2A4);
    eax = (uint32_t)((int32_t)eax >> 2);
    eax = eax & 3;
    eax = MEM32(esi + eax * 4 + 0x240);
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    MEM32(esi + 0x240) = eax;
    _fs10 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = eax; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00210BEC: ;
    ecx = MEM32(esi + 4);
    eax = 0x400;
    esp = esp + 4;
    MEM32(esi + 0x2AC) = eax;
    MEM32(esi + 0x2B4) = eax;
    MEM32(esi + 0x2B0) = eax;
    eax = 0; /* xor self */
    MEM32(esp + 0x20) = ecx;
    MEM32(esp + 0x14) = eax;
    edx = ecx;
    goto loc_002107BA;

loc_00210C1A: ;
    edx = MEM32(esp + 0x24);
    ebx = MEM32(edx);
    esi = MEM32(esp + 0x2C);
    ebp = ebp + 7;
    ebp = (uint32_t)((int32_t)ebp >> 3);
    ecx = edi + ebp + -8;
    edi = MEM32(esi);
    eax = ecx;
    eax = eax - ebx;
    edi = edi + eax;
    MEM32(esi) = edi;
    edi = MEM32(esp + 0x28);
    ebp = MEM32(edi);
    PUSH32(esp, esi);
    ebp = ebp - eax;
    PUSH32(esp, edi);
    MEM32(edi) = ebp;
    PUSH32(esp, edx);
    MEM32(edx) = ecx;
    _fs11 = (uint32_t)(ebp); /* flag operand kept for a later jcc */
    _fs12 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_001AAA10(); /* call 0x001AAA10 */

loc_00210C4C: ;
    esp = esp + 0xC;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    esp = esp + 0xC;
    esp += 4; return; /* ret */

}

/**
 * sub_00210C60
 * Original: 0x00210C60 - 0x00211090 (1072 bytes, 345 insns)
 * Category: game_vtable
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00210C60_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0, _fs10 = 0, _fs11 = 0, _fs12 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00210C60: ;
    esp = esp - 0xC;
    _fs0 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x20);
    edx = MEM32(edi + 4);
    MEM32(esp + 0x14) = 1;
    MEM32(esp + 0x20) = edx;

loc_00210C7A: ;
    ebx = MEM32(edi);
    ebp = MEM32(edi + 8);
    esi = MEM32(edi + 0xC);
    eax = ebx;
    eax = eax >> 9;
    /* cmp ebp, 9 - flags set for next jcc */
    MEM32(esp + 0x10) = eax;
    if (CMP_LE(ebp, 9)) goto loc_00210CA3; /* jle: less or equal (signed <=) */

loc_00210C90: ;
    ecx = 0x29;
    ecx = ecx - ebp;
    eax = edx;
    eax = eax >> LO8(ecx);
    ecx = eax;
    eax = MEM32(esp + 0x10);
    eax = eax | ecx;

loc_00210CA3: ;
    if (TEST_Z(eax, eax)) goto loc_00211051; /* je: equal / zero */

loc_00210CAB: ;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = MEM32(edi + 0x29C);
    MEM32(esp + 0x18) = eax;

loc_00210CB5: ;
    eax = ebx;
    eax = eax >> 0x15;
    if (CMP_LE(ebp, 0x15)) goto loc_00210CCE; /* jle: less or equal (signed <=) */

loc_00210CBF: ;
    ecx = 0x35;
    ecx = ecx - ebp;
    edx = edx >> LO8(ecx);
    eax = eax | edx;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    edx = MEM32(esp + 0x20);

loc_00210CCE: ;
    if (TEST_NZ(eax, 0xFFFFFF80u)) goto loc_00210CE5; /* jne: not equal / not zero */

loc_00210CD5: ;
    ecx = MEM32(0xC3F828);
    eax = (uint32_t)(int32_t)SMEM16(ecx + eax * 2);
    MEM32(esp + 0x10) = eax;
    goto loc_00210CF6;

loc_00210CE5: ;
    ecx = MEM32(0xC3F824);
    eax = eax >> 6;
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = (uint32_t)(int32_t)SMEM16(ecx + eax * 2);
    MEM32(esp + 0x10) = eax;

loc_00210CF6: ;
    ecx = eax;
    ecx = ecx & 0xF;
    ebp = ebp + ecx;
    if (CMP_L(ebp, 0x20)) goto loc_00210D39; /* jl: less (signed <) */

loc_00210D02: ;
    eax = (uint32_t)(int32_t)SMEM8(esi);
    ebp = ebp - 0x20;
    ebx = edx;
    ecx = ebp;
    ebx = ebx << LO8(ecx);
    ecx = ZX8(MEM8(esi + 1));
    eax = eax << 8;
    esi++;
    edx = ZX8(MEM8(esi + 1));
    eax = eax | ecx;
    esi++;
    ecx = ZX8(MEM8(esi + 1));
    eax = eax << 8;
    eax = eax | edx;
    esi++;
    eax = eax << 8;
    eax = eax | ecx;
    MEM32(esp + 0x20) = eax;
    edx = eax;
    eax = MEM32(esp + 0x10);
    esi++;
    goto loc_00210D3B;

loc_00210D39: ;
    ebx = ebx << LO8(ecx);

loc_00210D3B: ;
    ecx = eax;
    ecx = ecx >> 2;
    ecx = ZX8(LO8(ecx));
    ecx = ecx >> 2;
    if (CMP_EQ(ecx, 0x22)) goto loc_00210CB5; /* je: equal / zero */

loc_00210D4F: ;
    if (CMP_NE(ecx, 0x23)) goto loc_00210D60; /* jne: not equal / not zero */

loc_00210D54: ;
    MEM32(edi + 0x29C) = MEM32(edi + 0x29C) + 0x21;
    goto loc_00210CB5;

loc_00210D60: ;
    if (CMP_EQ(ecx, 0x24)) goto loc_00211051; /* je: equal / zero */

loc_00210D69: ;
    MEM32(edi + 0x29C) = MEM32(edi + 0x29C) + ecx;
    ecx = MEM32(edi + 0x29C);
    eax = eax >> 0xA;
    MEM32(edi + 0x2A4) = eax;
    if (CMP_G(ecx, MEM32(edi + 0x2A0))) goto loc_00211051; /* jg: greater (signed >) */

loc_00210D8A: ;
    ecx = ecx - MEM32(esp + 0x18);
    if (CMP_EQ(ecx, 0xFFFFFFFEu)) goto loc_00211051; /* je: equal / zero */

loc_00210D97: ;
    eax = MEM32(esp + 0x14);
    if (TEST_NZ(eax, eax)) goto loc_00210DE4; /* jne: not equal / not zero */

loc_00210D9F: ;
    if (CMP_BE(ecx, 1)) goto loc_00210DE4; /* jbe: below or equal (unsigned <=) */

loc_00210DA4: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ecx);
    PUSH32(esp, edi);
    _fs5 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(edi + 0x230); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00210DAC: ;
    edx = MEM32(esp + 0x28);
    esp = esp + 8;
    eax = 0; /* xor self */
    MEM32(edi + 0x264) = eax;
    MEM32(edi + 0x268) = eax;
    MEM32(edi + 0x26C) = eax;
    MEM32(edi + 0x270) = eax;
    _fs6 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = 0x400;
    MEM32(edi + 0x2AC) = eax;
    MEM32(edi + 0x2B4) = eax;
    MEM32(edi + 0x2B0) = eax;

loc_00210DE4: ;
    if (TEST_NZ(MEM8(edi + 0x2A4), 0x20)) goto loc_00210E62; /* jne: not equal / not zero */

loc_00210DED: ;
    eax = ebx;
    eax = eax >> 0x1B;
    /* cmp ebp, 0x1B - flags set for next jcc */
    MEM32(esp + 0x10) = eax;
    if (CMP_LE(ebp, 0x1B)) goto loc_00210E0E; /* jle: less or equal (signed <=) */

loc_00210DFB: ;
    ecx = 0x3B;
    ecx = ecx - ebp;
    eax = edx;
    eax = eax >> LO8(ecx);
    ecx = eax;
    eax = MEM32(esp + 0x10);
    eax = eax | ecx;

loc_00210E0E: ;
    ecx = MEM32(0xC3F440);
    eax = (uint32_t)(int32_t)SMEM16(ecx + eax * 2);
    ecx = eax;
    ecx = ecx >> 8;
    MEM32(edi + 0x2A4) = ecx;
    ecx = ZX8(LO8(eax));
    ebp = ebp + ecx;
    if (CMP_L(ebp, 0x20)) goto loc_00210E60; /* jl: less (signed <) */

loc_00210E2D: ;
    eax = (uint32_t)(int32_t)SMEM8(esi);
    ebp = ebp - 0x20;
    ebx = edx;
    edx = ZX8(MEM8(esi + 1));
    ecx = ebp;
    ebx = ebx << LO8(ecx);
    esi++;
    ecx = ZX8(MEM8(esi + 1));
    eax = eax << 8;
    eax = eax | edx;
    esi++;
    edx = ZX8(MEM8(esi + 1));
    eax = eax << 8;
    eax = eax | ecx;
    esi++;
    eax = eax << 8;
    eax = eax | edx;
    MEM32(esp + 0x20) = eax;
    esi++;
    edx = eax;
    goto loc_00210E62;

loc_00210E60: ;
    ebx = ebx << LO8(ecx);

loc_00210E62: ;
    if (TEST_Z(MEM8(edi + 0x2A4), 0x10)) goto loc_00210ECC; /* je: equal / zero */

loc_00210E6B: ;
    if (CMP_L(ebp, 0x1B)) goto loc_00210EBB; /* jl: less (signed <) */

loc_00210E70: ;
    ebp = ebp - 0x1B;
    if ((ebp == 0)) goto loc_00210E8B; /* je: equal / zero */

loc_00210E75: ;
    ecx = 5;
    ecx = ecx - ebp;
    eax = edx;
    eax = eax >> LO8(ecx);
    ecx = ebp;
    eax = eax | ebx;
    eax = eax >> 0x1B;
    edx = edx << LO8(ecx);
    goto loc_00210E90;

loc_00210E8B: ;
    eax = ebx;
    eax = eax >> 0x1B;

loc_00210E90: ;
    ecx = (uint32_t)(int32_t)SMEM8(esi);
    esi++;
    ecx = ecx << 8;
    ebx = edx;
    edx = ZX8(MEM8(esi));
    ecx = ecx | edx;
    edx = ZX8(MEM8(esi + 1));
    esi++;
    ecx = ecx << 8;
    ecx = ecx | edx;
    edx = ZX8(MEM8(esi + 1));
    esi++;
    ecx = ecx << 8;
    ecx = ecx | edx;
    MEM32(esp + 0x20) = ecx;
    esi++;
    edx = ecx;
    goto loc_00210EC6;

loc_00210EBB: ;
    eax = ebx;
    ebp = ebp + 5;
    eax = eax >> 0x1B;
    ebx = ebx << 5;

loc_00210EC6: ;
    MEM32(edi + 0x250) = eax;

loc_00210ECC: ;
    if (TEST_Z(MEM8(edi + 0x2A4), 8)) goto loc_00210F38; /* je: equal / zero */

loc_00210ED5: ;
    eax = edi + 0x264;
    PUSH32(esp, eax);
    ecx = edi + 0x26C;
    MEM32(edi + 0xC) = esi;
    PUSH32(esp, ecx);
    esi = edi + 0x254;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    MEM32(edi) = ebx;
    MEM32(edi + 4) = edx;
    MEM32(edi + 8) = ebp;
    _fs7 = (uint32_t)(MEM8(edi + 0x2A4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002105E0(); /* call 0x002105E0 */

loc_00210EFB: ;
    edx = edi + 0x268;
    PUSH32(esp, edx);
    MEM32(esp + 0x2C) = eax;
    eax = edi + 0x270;
    PUSH32(esp, eax);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    PUSH32(esp, 0); sub_002105E0(); /* call 0x002105E0 */

loc_00210F14: ;
    ecx = MEM32(edi + 4);
    ebx = MEM32(edi);
    ebp = MEM32(edi + 8);
    esi = MEM32(edi + 0xC);
    MEM32(esp + 0x40) = ecx;
    ecx = MEM32(esp + 0x38);
    esp = esp + 0x20;
    eax = eax | ecx;
    if ((eax != 0)) goto loc_00211051; /* jne: not equal / not zero */

loc_00210F32: ;
    edx = MEM32(esp + 0x20);
    goto loc_00210F52;

loc_00210F38: ;
    eax = 0; /* xor self */
    MEM32(edi + 0x264) = eax;
    MEM32(edi + 0x268) = eax;
    MEM32(edi + 0x26C) = eax;
    MEM32(edi + 0x270) = eax;

loc_00210F52: ;
    if (TEST_Z(MEM8(edi + 0x2A4), 2)) goto loc_00210FD5; /* je: equal / zero */

loc_00210F5B: ;
    eax = ebx;
    eax = eax >> 0x17;
    /* cmp ebp, 0x17 - flags set for next jcc */
    MEM32(esp + 0x10) = eax;
    if (CMP_LE(ebp, 0x17)) goto loc_00210F7C; /* jle: less or equal (signed <=) */

loc_00210F69: ;
    ecx = 0x37;
    ecx = ecx - ebp;
    eax = edx;
    eax = eax >> LO8(ecx);
    ecx = eax;
    eax = MEM32(esp + 0x10);
    eax = eax | ecx;

loc_00210F7C: ;
    ecx = MEM32(0xC3FA64);
    eax = (uint32_t)(int32_t)SMEM16(ecx + eax * 2);
    ecx = eax;
    ecx = ecx & 0xFFFFFFF0u;
    ecx = ecx << 0x10;
    MEM32(edi + 0x2A8) = ecx;
    ecx = ZX8(LO8(eax));
    ebp = ebp + ecx;
    if (CMP_L(ebp, 0x20)) goto loc_00210FD1; /* jl: less (signed <) */

loc_00210F9E: ;
    eax = (uint32_t)(int32_t)SMEM8(esi);
    ebp = ebp - 0x20;
    ebx = edx;
    edx = ZX8(MEM8(esi + 1));
    ecx = ebp;
    ebx = ebx << LO8(ecx);
    esi++;
    ecx = ZX8(MEM8(esi + 1));
    eax = eax << 8;
    eax = eax | edx;
    esi++;
    edx = ZX8(MEM8(esi + 1));
    eax = eax << 8;
    eax = eax | ecx;
    esi++;
    eax = eax << 8;
    eax = eax | edx;
    MEM32(esp + 0x20) = eax;
    esi++;
    edx = eax;
    goto loc_00210FDF;

loc_00210FD1: ;
    ebx = ebx << LO8(ecx);
    goto loc_00210FDF;

loc_00210FD5: ;
    MEM32(edi + 0x2A8) = 0;

loc_00210FDF: ;
    /* test MEM8(edi + 0x2A4), 1 - flags set for next jcc */
    _fs8 = (uint32_t)(MEM8(edi + 0x2A4)); /* flag operand kept for a later jcc */
    MEM32(edi) = ebx;
    MEM32(edi + 4) = edx;
    MEM32(edi + 8) = ebp;
    MEM32(edi + 0xC) = esi;
    if (TEST_Z(LO8(_fs8), 1)) goto loc_00211006; /* je: equal / zero */

loc_00210FF3: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    { uint32_t _icall_t = MEM32(edi + 0x234); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00210FFA: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    { uint32_t _icall_t = MEM32(edi + 0x23C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211001: ;
    esp = esp + 8;
    goto loc_0021103B;

loc_00211006: ;
    eax = MEM32(edi + 0x2A8);
    if (TEST_Z(eax, eax)) goto loc_0021101A; /* je: equal / zero */

loc_00211010: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    _fs9 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(edi + 0x238); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211017: ;
    esp = esp + 4;

loc_0021101A: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    _fs10 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(edi + 0x248); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211021: ;
    eax = 0x400;
    esp = esp + 4;
    MEM32(edi + 0x2AC) = eax;
    MEM32(edi + 0x2B4) = eax;
    MEM32(edi + 0x2B0) = eax;

loc_0021103B: ;
    eax = MEM32(edi + 4);
    MEM32(esp + 0x20) = eax;
    MEM32(esp + 0x14) = 0;
    edx = eax;
    goto loc_00210C7A;

loc_00211051: ;
    edx = MEM32(esp + 0x24);
    ebx = MEM32(edx);
    ebp = ebp + 7;
    ebp = (uint32_t)((int32_t)ebp >> 3);
    ecx = esi + ebp + -8;
    esi = MEM32(esp + 0x2C);
    edi = MEM32(esi);
    eax = ecx;
    eax = eax - ebx;
    edi = edi + eax;
    MEM32(esi) = edi;
    edi = MEM32(esp + 0x28);
    ebp = MEM32(edi);
    PUSH32(esp, esi);
    ebp = ebp - eax;
    PUSH32(esp, edi);
    MEM32(edi) = ebp;
    PUSH32(esp, edx);
    MEM32(edx) = ecx;
    _fs11 = (uint32_t)(ebp); /* flag operand kept for a later jcc */
    _fs12 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_001AAA10(); /* call 0x001AAA10 */

loc_00211083: ;
    esp = esp + 0xC;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    esp = esp + 0xC;
    esp += 4; return; /* ret */

}

/**
 * sub_0021126C
 * Original: 0x0021126C - 0x00211383 (279 bytes, 93 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021126C_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_0021126C: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x10;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    eax = 0; /* xor self */
    ecx = 0xC04;
    edi = 0x407B08;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    eax = 0x407B0C;
    PUSH32(esp, 0x60);
    MEM32(0x407B10) = eax;
    MEM32(0x407B0C) = eax;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218448); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211299: ;
    edi = eax;
    PUSH32(esp, 0x18);
    POP32(esp, ecx);
    eax = 0; /* xor self */
    MEM32(0x40AB14) = edi;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    ecx = MEM32(ebp + 8);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002115EA(); /* call 0x002115EA */

loc_002112B0: ;
    if (TEST_Z(eax, eax)) goto loc_002112BD; /* je: equal / zero */

loc_002112B4: ;
    MEM32(ebp + -8) = 8;
    goto loc_002112D7;

loc_002112BD: ;
    ecx = MEM32(ebp + 8);
    PUSH32(esp, 0x2110C0);
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002115B3(); /* call 0x002115B3 */

loc_002112CA: ;
    PUSH32(esp, 8);
    POP32(esp, ecx);
    /* cmp eax, ecx - flags set for next jcc */
    MEM32(ebp + -8) = eax;
    if (CMP_BE(eax, ecx)) goto loc_002112D7; /* jbe: below or equal (unsigned <=) */

loc_002112D4: ;
    MEM32(ebp + -8) = ecx;

loc_002112D7: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x21830C);
    eax = ebp + -16;
    PUSH32(esp, eax);
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218344); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002112E6: ;
    esi = 0; /* xor self */
    if (CMP_BE(MEM32(ebp + -8), esi)) goto loc_0021135D; /* jbe: below or equal (unsigned <=) */

loc_002112ED: ;
    /* cmp esi, 9 - flags set for next jcc */
    eax = esi + 0x41;
    if (CMP_A(esi, 9)) goto loc_002112F8; /* ja: above (unsigned >) */

loc_002112F5: ;
    eax = esi + 0x30;

loc_002112F8: ;
    ecx = MEM32(ebp + -12);
    MEM8(ecx + 0xB) = LO8(eax);
    eax = ebp + -4;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    PUSH32(esp, 0);
    PUSH32(esp, 0x3A);
    eax = ebp + -16;
    PUSH32(esp, eax);
    PUSH32(esp, 0x170);
    PUSH32(esp, 0x2110F8);
    { uint32_t _icall_t = MEM32(0x218444); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021131A: ;
    if (TEST_S(eax, eax)) goto loc_0021135D; /* jl: less (signed <) */

loc_0021131E: ;
    eax = MEM32(ebp + -4);
    edx = MEM32(eax + 0x18);
    eax = 0; /* xor self */
    PUSH32(esp, 0x5C);
    POP32(esp, ecx);
    edi = edx;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    eax = MEM32(ebp + -4);
    MEM32(edx) = eax;
    MEM32(edx + 4) = esi;
    MEM32(edx + 0xC) = 4;
    eax = MEM32(ebp + -4);
    MEM8(eax + 0x1E) = 1;
    eax = MEM32(ebp + -4);
    MEM32(eax + 0x14) = MEM32(eax + 0x14) | 4;
    eax = MEM32(ebp + -4);
    MEM32(eax + 0x14) = MEM32(eax + 0x14) & 0xFFFFFFEFu;
    PUSH32(esp, edx);
    _fs5 = (uint32_t)(MEM32(eax + 0x14)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00211F4C(); /* call 0x00211F4C */

loc_00211357: ;
    esi++;
    if (CMP_B(esi, MEM32(ebp + -8))) goto loc_002112ED; /* jb: below (unsigned <) */

loc_0021135D: ;
    eax = MEM32(ebp + -8);
    /* cmp eax, 1 - flags set for next jcc */
    POP32(esp, edi);
    MEM8(0x2110E9) = LO8(eax);
    POP32(esp, esi);
    if (CMP_BE(eax, 1)) goto loc_00211372; /* jbe: below or equal (unsigned <=) */

loc_0021136C: ;
    MEM8(0x2110EF) = MEM8(0x2110EF) << 1;

loc_00211372: ;
    ecx = MEM32(ebp + 8);
    PUSH32(esp, 0x2110E8);
    _fs6 = (uint32_t)(MEM8(0x2110EF)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002115F6(); /* call 0x002115F6 */

loc_0021137F: ;
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00211383
 * Original: 0x00211383 - 0x0021153A (439 bytes, 124 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211383(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0, _fs10 = 0, _fs11 = 0, _fs12 = 0, _fs13 = 0, _fs14 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00211383: ;
    if (CMP_NE(MEM32(0x2111AC), 0)) goto loc_002114A9; /* jne: not equal / not zero */

loc_00211390: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    ecx = esi;
    MEM32(0x2111AC) = 1;
    MEM16(0x40AB18) = 4;
    _fs0 = (uint32_t)(MEM32(0x2111AC)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002115EA(); /* call 0x002115EA */

loc_002113B0: ;
    if (TEST_NZ(eax, eax)) goto loc_002113F4; /* jne: not equal / not zero */

loc_002113B4: ;
    PUSH32(esp, 0x211140);
    ecx = esi;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002115B3(); /* call 0x002115B3 */

loc_002113C0: ;
    PUSH32(esp, 0x21114C);
    ecx = esi;
    MEM8(0x211208) = LO8(eax);
    ebx = ZX8(LO8(eax));
    PUSH32(esp, 0); sub_002115B3(); /* call 0x002115B3 */

loc_002113D4: ;
    MEM8(0x211220) = LO8(eax);
    eax = ZX8(LO8(eax));
    PUSH32(esp, 0x211158);
    ecx = esi;
    ebx = ebx + eax;
    _fs2 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002115B3(); /* call 0x002115B3 */

loc_002113EA: ;
    MEM8(0x211238) = LO8(eax);
    eax = ZX8(LO8(eax));
    goto loc_0021140B;

loc_002113F4: ;
    eax = ZX8(MEM8(0x211220));
    ebx = ZX8(MEM8(0x211238));
    ebx = ebx + eax;
    _fs4 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = ZX8(MEM8(0x211208));

loc_0021140B: ;
    ebx = ebx + eax;
    eax = ZX16(MEM16(0x40AB18));
    if (CMP_BE(ebx, eax)) goto loc_0021141A; /* jbe: below or equal (unsigned <=) */

loc_00211418: ;
    _fs6 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    _fs7 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    ebx = eax;

loc_0021141A: ;
    ecx = ebx;
    ecx = (uint32_t)((int32_t)ecx * (int32_t)0xA8);
    eax = eax + eax * 8;
    eax = ecx + eax * 2;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    { uint32_t _icall_t = MEM32(0x218448); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021142F: ;
    ecx = 0; /* xor self */
    /* test ebx, ebx - flags set for next jcc */
    MEM32(0x40AB20) = ecx;
    if (CMP_BE(ebx & ebx, 0)) goto loc_00211453; /* jbe: below or equal (unsigned <=) */

loc_0021143B: ;
    edx = ebx;

loc_0021143D: ;
    MEM32(eax + 0xA4) = ecx;
    ecx = eax;
    eax = eax + 0xA8;
    edx--;
    if ((edx != 0)) goto loc_0021143D; /* jne: not equal / not zero */

loc_0021144D: ;
    MEM32(0x40AB20) = ecx;

loc_00211453: ;
    MEM16(0x40AB1A) = MEM16(0x40AB1A) & 0;
    edx = 0; /* xor self */
    /* cmp MEM16(0x40AB18), LO16(edx) - flags set for next jcc */
    _fs8 = (uint32_t)(MEM16(0x40AB18)); /* flag operand kept for a later jcc */
    _fs9 = (uint32_t)(LO16(edx)); /* flag operand kept for a later jcc */
    MEM32(0x40AB1C) = eax;
    if (CMP_BE(LO16(_fs8), LO16(_fs9))) goto loc_00211488; /* jbe: below or equal (unsigned <=) */

loc_0021146B: ;
    ecx = 0; /* xor self */

loc_0021146D: ;
    eax = MEM32(0x40AB1C);
    eax = ecx + eax + 4;
    MEM8(eax) = MEM8(eax) & 0xFE;
    eax = ZX16(MEM16(0x40AB18));
    edx++;
    ecx = ecx + 0x12;
    if (CMP_B(edx, eax)) goto loc_0021146D; /* jb: below (unsigned <) */

loc_00211488: ;
    PUSH32(esp, 0x2111A0);
    ecx = esi;
    MEM8(0x2111A1) = LO8(ebx);
    _fs10 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs11 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002115F6(); /* call 0x002115F6 */

loc_0021149A: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    PUSH32(esp, 0x40AB70);
    { uint32_t _icall_t = MEM32(0x218454); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002114A7: ;
    POP32(esp, esi);
    POP32(esp, ebx);

loc_002114A9: ;
    esp += 8; return; /* ret 4 */

    if (TEST_Z(eax, eax)) goto loc_002114D1; /* je: equal / zero */

loc_002114BE: ;
    PUSH32(esp, MEM32(esp + 0x14));
    ecx = eax;
    PUSH32(esp, MEM32(esp + 0x14));
    _fs12 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021316B(); /* call 0x0021316B */

loc_002114CD: ;
    esi = eax;
    goto loc_002114D3;

loc_002114D1: ;
    esi = 0; /* xor self */

loc_002114D3: ;
    eax = 0x2110A4;
    edi = 0x2110B4;
    /* cmp eax, edi - flags set for next jcc */
    ebx = eax;
    if (CMP_AE(eax, edi)) goto loc_002114F4; /* jae: above or equal (unsigned >=) */

loc_002114E3: ;
    eax = MEM32(ebx);
    if (TEST_Z(eax, eax)) goto loc_002114ED; /* je: equal / zero */

loc_002114E9: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    _fs13 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(eax + 4); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002114ED: ;
    ebx = ebx + 4;
    if (CMP_B(ebx, edi)) goto loc_002114E3; /* jb: below (unsigned <) */

loc_002114F4: ;
    ecx = esi;
    PUSH32(esp, 0); sub_002117F8(); /* call 0x002117F8 */

loc_002114FB: ;
    eax = esi + 0xA4;
    PUSH32(esp, eax);
    PUSH32(esp, 0); sub_002119BA(); /* call 0x002119BA */

loc_00211507: ;
    eax = ZX8(MEM8(esi + 0xA1));
    PUSH32(esp, eax);
    eax = ZX8(MEM8(esi + 0xA0));
    PUSH32(esp, eax);
    ecx = 0x40ABC0;
    PUSH32(esp, 0); sub_0021191B(); /* call 0x0021191B */

loc_00211521: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(0x21847C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211528: ;
    MEM8(0x40ABBC) = MEM8(0x40ABBC) & 0;
    _fs14 = (uint32_t)(MEM8(0x40ABBC)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002119C6(); /* call 0x002119C6 */

loc_00211534: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002114AC
 * Original: 0x002114AC - 0x0021153A (142 bytes, 46 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002114AC(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002114AC: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    PUSH32(esp, 0xB4);
    { uint32_t _icall_t = MEM32(0x218448); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002114BA: ;
    if (TEST_Z(eax, eax)) goto loc_002114D1; /* je: equal / zero */

loc_002114BE: ;
    PUSH32(esp, MEM32(esp + 0x14));
    ecx = eax;
    PUSH32(esp, MEM32(esp + 0x14));
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021316B(); /* call 0x0021316B */

loc_002114CD: ;
    esi = eax;
    goto loc_002114D3;

loc_002114D1: ;
    esi = 0; /* xor self */

loc_002114D3: ;
    eax = 0x2110A4;
    edi = 0x2110B4;
    /* cmp eax, edi - flags set for next jcc */
    ebx = eax;
    if (CMP_AE(eax, edi)) goto loc_002114F4; /* jae: above or equal (unsigned >=) */

loc_002114E3: ;
    eax = MEM32(ebx);
    if (TEST_Z(eax, eax)) goto loc_002114ED; /* je: equal / zero */

loc_002114E9: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(eax + 4); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002114ED: ;
    ebx = ebx + 4;
    if (CMP_B(ebx, edi)) goto loc_002114E3; /* jb: below (unsigned <) */

loc_002114F4: ;
    ecx = esi;
    PUSH32(esp, 0); sub_002117F8(); /* call 0x002117F8 */

loc_002114FB: ;
    eax = esi + 0xA4;
    PUSH32(esp, eax);
    PUSH32(esp, 0); sub_002119BA(); /* call 0x002119BA */

loc_00211507: ;
    eax = ZX8(MEM8(esi + 0xA1));
    PUSH32(esp, eax);
    eax = ZX8(MEM8(esi + 0xA0));
    PUSH32(esp, eax);
    ecx = 0x40ABC0;
    PUSH32(esp, 0); sub_0021191B(); /* call 0x0021191B */

loc_00211521: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(0x21847C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211528: ;
    MEM8(0x40ABBC) = MEM8(0x40ABBC) & 0;
    _fs2 = (uint32_t)(MEM8(0x40ABBC)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002119C6(); /* call 0x002119C6 */

loc_00211534: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_0021153A
 * Original: 0x0021153A - 0x002115B3 (121 bytes, 44 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021153A_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021153A: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x10);
    edi = edi + 0x18;
    PUSH32(esp, edi);
    { uint32_t _icall_t = MEM32(0x218448); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021154A: ;
    esi = eax;
    if (TEST_Z(esi, esi)) goto loc_002115AE; /* je: equal / zero */

loc_00211550: ;
    ecx = edi;
    edx = ecx;
    ecx = ecx >> 2;
    eax = 0; /* xor self */
    edi = esi;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    ecx = edx;
    ecx = ecx & 3;
    memset((void*)XBOX_PTR(edi), (uint8_t)eax, ecx);
    edi += ecx; ecx = 0; /* rep stosb */
    MEM8(0x40ABBC) = MEM8(0x40ABBC) + 1;
    eax = ZX8(MEM8(0x40ABBC));
    ecx = 0x40ABC0;
    MEM32(esi) = eax;
    _fs0 = (uint32_t)(MEM8(0x40ABBC)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002131C5(); /* call 0x002131C5 */

loc_0021157D: ;
    PUSH32(esp, MEM32(esp + 0xC));
    ecx = esi + 4;
    MEM32(ecx) = eax;
    MEM8(eax) = MEM8(eax) & 0;
    eax = MEM32(ecx);
    MEM8(eax + 2) = 0x80;
    eax = MEM32(ecx);
    MEM8(eax + 1) = 0x80;
    eax = MEM32(ecx);
    MEM8(eax + 3) = 0x80;
    eax = MEM32(ecx);
    MEM32(eax + 0xC) = esi;
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(esi));
    esi = esi + 0x18;
    PUSH32(esp, eax);
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_00211A08(); /* call 0x00211A08 */

loc_002115AE: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002115B3
 * Original: 0x002115B3 - 0x002115EA (55 bytes, 23 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002115B3_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_002115B3: ;
    edx = MEM32(ecx + 0x9C);
    eax = 0; /* xor self */
    if (TEST_Z(edx, edx)) goto loc_002115E1; /* je: equal / zero */

loc_002115BF: ;
    ecx = MEM32(ecx + 0x98);
    /* test ecx, ecx - flags set for next jcc */
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    if (CMP_BE(ecx & ecx, 0)) goto loc_002115DD; /* jbe: below or equal (unsigned <=) */

loc_002115CB: ;
    esi = edx;

loc_002115CD: ;
    edi = MEM32(esi);
    if (CMP_EQ(edi, MEM32(esp + 0xC))) goto loc_002115E4; /* je: equal / zero */

loc_002115D5: ;
    eax++;
    esi = esi + 8;
    if (CMP_B(eax, ecx)) goto loc_002115CD; /* jb: below (unsigned <) */

loc_002115DD: ;
    eax = 0; /* xor self */

loc_002115DF: ;
    POP32(esp, edi);
    POP32(esp, esi);

loc_002115E1: ;
    esp += 8; return; /* ret 4 */

loc_002115E4: ;
    eax = MEM32(edx + eax * 8 + 4);
    goto loc_002115DF;

}

/**
 * sub_002115EA
 * Original: 0x002115EA - 0x002115F6 (12 bytes, 4 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002115EA_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_002115EA: ;
    eax = 0; /* xor self */
    /* cmp MEM32(ecx + 0x9C), eax - flags set for next jcc */
    SET_LO8(eax, (CMP_EQ(MEM32(ecx + 0x9C), eax)) ? 1 : 0); /* sete */
    esp += 4; return; /* ret */

}

/**
 * sub_002115F6
 * Original: 0x002115F6 - 0x002117F8 (514 bytes, 198 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002115F6_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0, _fs10 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002115F6: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0xC;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(ebp + 8);
    eax = ZX8(MEM8(esi + 1));
    MEM32(ebp + -8) = eax;
    eax = ZX8(MEM8(esi));
    eax = eax - 0;
    edx = ecx;
    PUSH32(esp, edi);
    MEM32(ebp + -12) = edx;
    if ((eax == 0)) goto loc_00211656; /* je: equal / zero */

loc_00211616: ;
    eax--;
    if ((eax == 0)) goto loc_00211651; /* je: equal / zero */

loc_00211619: ;
    eax--;
    if ((eax != 0)) goto loc_0021165A; /* jne: not equal / not zero */

loc_0021161C: ;
    SET_LO8(eax, MEM8(esi + 2));
    /* cmp LO8(eax), MEM8(edx + 0x34) - flags set for next jcc */
    ebx = edx + 0x64;
    if (CMP_BE(LO8(eax), MEM8(edx + 0x34))) goto loc_0021162A; /* jbe: below or equal (unsigned <=) */

loc_00211627: ;
    _fs0 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM8(edx + 0x34)); /* flag operand kept for a later jcc */
    MEM8(edx + 0x34) = LO8(eax);

loc_0021162A: ;
    SET_LO8(eax, MEM8(esi + 1));
    if (CMP_BE(LO8(eax), 4)) goto loc_0021165D; /* jbe: below or equal (unsigned <=) */

loc_00211631: ;
    SET_LO8(eax, LO8(eax) - 4);
    PUSH32(esp, esi);
    ecx = edx;
    MEM8(esi + 1) = LO8(eax);
    MEM8(esi) = 1;
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002115F6(); /* call 0x002115F6 */

loc_00211641: ;
    MEM8(esi + 1) = MEM8(esi + 1) + 4;
    MEM32(ebp + -8) = MEM32(ebp + -8) - 4;
    edx = MEM32(ebp + -12);
    MEM8(esi) = 2;
    goto loc_0021165D;

loc_00211651: ;
    ebx = edx + 0x32;
    goto loc_0021165D;

loc_00211656: ;
    ebx = edx;
    goto loc_0021165D;

loc_0021165A: ;
    ebx = MEM32(ebp + 8);

loc_0021165D: ;
    SET_LO8(eax, MEM8(esi + 2));
    if (CMP_BE(LO8(eax), MEM8(ebx + 2))) goto loc_00211668; /* jbe: below or equal (unsigned <=) */

loc_00211665: ;
    _fs3 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(MEM8(ebx + 2)); /* flag operand kept for a later jcc */
    MEM8(ebx + 2) = LO8(eax);

loc_00211668: ;
    eax = MEM32(ebp + -8);
    MEM32(ebp + 8) = MEM32(ebp + 8) & 0;
    /* test eax, eax - flags set for next jcc */
    MEM32(ebp + -4) = eax;
    if (TEST_Z(eax, eax)) goto loc_002116BF; /* je: equal / zero */

loc_00211676: ;
    edi = ebx + 3;

loc_00211679: ;
    if (CMP_AE(MEM32(ebp + 8), 4)) goto loc_002116BF; /* jae: above or equal (unsigned >=) */

loc_0021167F: ;
    SET_LO8(eax, MEM8(edi));
    if (CMP_BE(LO8(eax), MEM8(esi + 3))) goto loc_0021168E; /* jbe: below or equal (unsigned <=) */

loc_00211686: ;
    MEM32(ebp + 8) = MEM32(ebp + 8) + 1;
    edi = edi + 0xA;
    goto loc_002116B9;

loc_0021168E: ;
    if (CMP_AE(MEM32(ebp + 8), 4)) goto loc_002116AB; /* jae: above or equal (unsigned >=) */

loc_00211694: ;
    PUSH32(esp, 4);
    POP32(esp, eax);
    eax = eax - MEM32(ebp + 8);
    ecx = ebx + 0x2B;

loc_0021169D: ;
    SET_LO8(edx, MEM8(ecx + -10));
    MEM8(ecx) = LO8(edx);
    ecx = ecx - 0xA;
    eax--;
    if ((eax != 0)) goto loc_0021169D; /* jne: not equal / not zero */

loc_002116A8: ;
    edx = MEM32(ebp + -12);

loc_002116AB: ;
    SET_LO8(eax, MEM8(esi + 3));
    MEM32(ebp + 8) = MEM32(ebp + 8) + 1;
    MEM8(edi) = LO8(eax);
    edi = edi + 0xA;
    MEM32(ebp + -4) = MEM32(ebp + -4) - 1;

loc_002116B9: ;
    if (CMP_NE(MEM32(ebp + -4), 0)) goto loc_00211679; /* jne: not equal / not zero */

loc_002116BF: ;
    eax = MEM32(ebp + -8);
    MEM32(ebp + 8) = MEM32(ebp + 8) & 0;
    /* test eax, eax - flags set for next jcc */
    MEM32(ebp + -4) = eax;
    if (TEST_Z(eax, eax)) goto loc_00211716; /* je: equal / zero */

loc_002116CD: ;
    edi = ebx + 4;

loc_002116D0: ;
    if (CMP_AE(MEM32(ebp + 8), 4)) goto loc_00211716; /* jae: above or equal (unsigned >=) */

loc_002116D6: ;
    SET_LO8(eax, MEM8(edi));
    if (CMP_BE(LO8(eax), MEM8(esi + 4))) goto loc_002116E5; /* jbe: below or equal (unsigned <=) */

loc_002116DD: ;
    MEM32(ebp + 8) = MEM32(ebp + 8) + 1;
    edi = edi + 0xA;
    goto loc_00211710;

loc_002116E5: ;
    if (CMP_AE(MEM32(ebp + 8), 4)) goto loc_00211702; /* jae: above or equal (unsigned >=) */

loc_002116EB: ;
    PUSH32(esp, 4);
    POP32(esp, eax);
    eax = eax - MEM32(ebp + 8);
    ecx = ebx + 0x2C;

loc_002116F4: ;
    SET_LO8(edx, MEM8(ecx + -10));
    MEM8(ecx) = LO8(edx);
    ecx = ecx - 0xA;
    eax--;
    if ((eax != 0)) goto loc_002116F4; /* jne: not equal / not zero */

loc_002116FF: ;
    edx = MEM32(ebp + -12);

loc_00211702: ;
    SET_LO8(eax, MEM8(esi + 4));
    MEM32(ebp + 8) = MEM32(ebp + 8) + 1;
    MEM8(edi) = LO8(eax);
    edi = edi + 0xA;
    MEM32(ebp + -4) = MEM32(ebp + -4) - 1;

loc_00211710: ;
    if (CMP_NE(MEM32(ebp + -4), 0)) goto loc_002116D0; /* jne: not equal / not zero */

loc_00211716: ;
    eax = MEM32(ebp + -8);
    MEM32(ebp + 8) = MEM32(ebp + 8) & 0;
    /* test eax, eax - flags set for next jcc */
    MEM32(ebp + -4) = eax;
    if (TEST_Z(eax, eax)) goto loc_0021176D; /* je: equal / zero */

loc_00211724: ;
    edi = ebx + 5;

loc_00211727: ;
    if (CMP_AE(MEM32(ebp + 8), 4)) goto loc_0021176D; /* jae: above or equal (unsigned >=) */

loc_0021172D: ;
    SET_LO8(eax, MEM8(edi));
    if (CMP_BE(LO8(eax), MEM8(esi + 5))) goto loc_0021173C; /* jbe: below or equal (unsigned <=) */

loc_00211734: ;
    MEM32(ebp + 8) = MEM32(ebp + 8) + 1;
    edi = edi + 0xA;
    goto loc_00211767;

loc_0021173C: ;
    if (CMP_AE(MEM32(ebp + 8), 4)) goto loc_00211759; /* jae: above or equal (unsigned >=) */

loc_00211742: ;
    PUSH32(esp, 4);
    POP32(esp, eax);
    eax = eax - MEM32(ebp + 8);
    ecx = ebx + 0x2D;

loc_0021174B: ;
    SET_LO8(edx, MEM8(ecx + -10));
    MEM8(ecx) = LO8(edx);
    ecx = ecx - 0xA;
    eax--;
    if ((eax != 0)) goto loc_0021174B; /* jne: not equal / not zero */

loc_00211756: ;
    edx = MEM32(ebp + -12);

loc_00211759: ;
    SET_LO8(eax, MEM8(esi + 5));
    MEM32(ebp + 8) = MEM32(ebp + 8) + 1;
    MEM8(edi) = LO8(eax);
    edi = edi + 0xA;
    MEM32(ebp + -4) = MEM32(ebp + -4) - 1;

loc_00211767: ;
    if (CMP_NE(MEM32(ebp + -4), 0)) goto loc_00211727; /* jne: not equal / not zero */

loc_0021176D: ;
    eax = MEM32(ebp + -8);
    MEM32(ebp + 8) = MEM32(ebp + 8) & 0;
    /* test eax, eax - flags set for next jcc */
    MEM32(ebp + -4) = eax;
    if (TEST_Z(eax, eax)) goto loc_002117C4; /* je: equal / zero */

loc_0021177B: ;
    edi = ebx + 8;

loc_0021177E: ;
    if (CMP_AE(MEM32(ebp + 8), 4)) goto loc_002117C4; /* jae: above or equal (unsigned >=) */

loc_00211784: ;
    SET_LO8(eax, MEM8(edi));
    if (CMP_BE(LO8(eax), MEM8(esi + 8))) goto loc_00211793; /* jbe: below or equal (unsigned <=) */

loc_0021178B: ;
    MEM32(ebp + 8) = MEM32(ebp + 8) + 1;
    edi = edi + 0xA;
    goto loc_002117BE;

loc_00211793: ;
    if (CMP_AE(MEM32(ebp + 8), 4)) goto loc_002117B0; /* jae: above or equal (unsigned >=) */

loc_00211799: ;
    PUSH32(esp, 4);
    POP32(esp, eax);
    eax = eax - MEM32(ebp + 8);
    ecx = ebx + 0x30;

loc_002117A2: ;
    SET_LO8(edx, MEM8(ecx + -10));
    MEM8(ecx) = LO8(edx);
    ecx = ecx - 0xA;
    eax--;
    if ((eax != 0)) goto loc_002117A2; /* jne: not equal / not zero */

loc_002117AD: ;
    edx = MEM32(ebp + -12);

loc_002117B0: ;
    SET_LO8(eax, MEM8(esi + 8));
    MEM32(ebp + 8) = MEM32(ebp + 8) + 1;
    MEM8(edi) = LO8(eax);
    edi = edi + 0xA;
    MEM32(ebp + -4) = MEM32(ebp + -4) - 1;

loc_002117BE: ;
    if (CMP_NE(MEM32(ebp + -4), 0)) goto loc_0021177E; /* jne: not equal / not zero */

loc_002117C4: ;
    SET_LO8(eax, MEM8(esi + 3));
    ecx = edx + 0xB0;
    if (CMP_BE(LO8(eax), MEM8(ecx))) goto loc_002117D3; /* jbe: below or equal (unsigned <=) */

loc_002117D1: ;
    _fs5 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(MEM8(ecx)); /* flag operand kept for a later jcc */
    MEM8(ecx) = LO8(eax);

loc_002117D3: ;
    SET_LO8(eax, MEM8(esi + 7));
    ecx = edx + 0xB1;
    if (CMP_BE(LO8(eax), MEM8(ecx))) goto loc_002117E2; /* jbe: below or equal (unsigned <=) */

loc_002117E0: ;
    _fs7 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs8 = (uint32_t)(MEM8(ecx)); /* flag operand kept for a later jcc */
    MEM8(ecx) = LO8(eax);

loc_002117E2: ;
    SET_LO8(eax, MEM8(esi + 9));
    POP32(esp, edi);
    ecx = edx + 0xB2;
    /* cmp LO8(eax), MEM8(ecx) - flags set for next jcc */
    POP32(esp, esi);
    POP32(esp, ebx);
    if (CMP_BE(LO8(eax), MEM8(ecx))) goto loc_002117F4; /* jbe: below or equal (unsigned <=) */

loc_002117F2: ;
    _fs9 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs10 = (uint32_t)(MEM8(ecx)); /* flag operand kept for a later jcc */
    MEM8(ecx) = LO8(eax);

loc_002117F4: ;
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002117F8
 * Original: 0x002117F8 - 0x0021191B (291 bytes, 85 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002117F8_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002117F8: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0xC;
    SET_LO8(eax, MEM8(ecx + 2));
    SET_LO8(edx, MEM8(ecx + 0x34));
    SET_LO8(edx, LO8(edx) + LO8(eax));
    SET_LO8(edx, LO8(edx) + MEM8(ecx + 0x66));
    PUSH32(esp, ebx);
    SET_LO8(edx, LO8(edx) << 2);
    SET_LO8(edx, LO8(edx) + 0x13);
    PUSH32(esp, esi);
    esi = 0; /* xor self */
    MEM8(ecx + 0xA0) = LO8(edx);
    /* cmp LO8(eax), MEM8(ecx + 0xA1) - flags set for next jcc */
    _fs0 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM8(ecx + 0xA1)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);
    MEM32(ebp + -4) = esi;
    MEM32(ebp + -8) = esi;
    if (CMP_BE(LO8(_fs0), LO8(_fs1))) goto loc_0021182E; /* jbe: below or equal (unsigned <=) */

loc_00211828: ;
    MEM8(ecx + 0xA1) = LO8(eax);

loc_0021182E: ;
    SET_LO8(eax, MEM8(ecx + 0x66));
    if (CMP_BE(LO8(eax), MEM8(ecx + 0xA1))) goto loc_0021183F; /* jbe: below or equal (unsigned <=) */

loc_00211839: ;
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(MEM8(ecx + 0xA1)); /* flag operand kept for a later jcc */
    MEM8(ecx + 0xA1) = LO8(eax);

loc_0021183F: ;
    SET_LO8(eax, MEM8(ecx + 0x34));
    if (CMP_BE(LO8(eax), MEM8(ecx + 0xA1))) goto loc_00211850; /* jbe: below or equal (unsigned <=) */

loc_0021184A: ;
    _fs4 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(MEM8(ecx + 0xA1)); /* flag operand kept for a later jcc */
    MEM8(ecx + 0xA1) = LO8(eax);

loc_00211850: ;
    SET_LO8(eax, MEM8(ecx + 0xA1));
    MEM8(ecx + 0xA0) = MEM8(ecx + 0xA0) + LO8(eax);
    _fs6 = (uint32_t)(MEM8(ecx + 0xA0)); /* flag operand kept for a later jcc */
    _fs7 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    eax = ecx + 0x37;
    MEM32(ebp + -12) = 4;

loc_00211866: ;
    edi = ZX8(MEM8(eax + 0x32));
    edx = ZX8(MEM8(eax + -50));
    edx = edx + edi;
    edi = ZX8(MEM8(eax));
    edi = edi + esi;
    esi = edi + edx;
    edi = ZX8(MEM8(eax + 0x30));
    edx = ZX8(MEM8(eax + -52));
    edx = edx + edi;
    edi = ZX8(MEM8(eax + -2));
    edi = edi + MEM32(ebp + -4);
    eax = eax + 0xA;
    edi = edi + edx;
    edx = ZX8(MEM8(eax + -61));
    MEM32(ebp + -4) = edi;
    edi = ZX8(MEM8(eax + 0x27));
    edx = edx + edi;
    edi = ZX8(MEM8(eax + -11));
    edi = edi + MEM32(ebp + -8);
    edi = edi + edx;
    edx = ZX8(MEM8(eax + -57));
    MEM32(ecx + 0xA8) = MEM32(ecx + 0xA8) + edx;
    ebx = ZX8(MEM8(eax + 0x2B));
    edx = MEM32(ecx + 0xA8);
    edx = edx + ebx;
    MEM32(ecx + 0xA8) = edx;
    ebx = ZX8(MEM8(eax + -7));
    ebx = ebx + edx;
    MEM32(ebp + -12) = MEM32(ebp + -12) - 1;
    _fs8 = (uint32_t)(MEM32(ebp + -12)); /* flag operand kept for a later jcc */
    MEM32(ebp + -8) = edi;
    MEM32(ecx + 0xA8) = ebx;
    if ((_fs8 != 0)) goto loc_00211866; /* jne: not equal / not zero */

loc_002118D4: ;
    eax = MEM32(ebp + -4);
    esi = esi + 5;
    eax = eax + 6;
    if (CMP_AE(MEM8(ecx + 0xB0), 0xD)) goto loc_002118ED; /* jae: above or equal (unsigned >=) */

loc_002118E6: ;
    _fs9 = (uint32_t)(MEM8(ecx + 0xB0)); /* flag operand kept for a later jcc */
    MEM8(ecx + 0xB0) = 0xD;

loc_002118ED: ;
    edx = ZX8(MEM8(ecx + 0xB1));
    eax = eax + edi;
    edi = eax + esi * 2;
    ebx = esi;
    ebx = ebx + edi;
    edi = ZX8(MEM8(ecx + 0xB0));
    ebx = ebx + edx;
    edi = edi + ebx;
    MEM32(ecx + 0xAC) = edi;
    POP32(esp, edi);
    eax = eax + esi;
    POP32(esp, esi);
    MEM32(ecx + 0xA4) = eax;
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_0021191B
 * Original: 0x0021191B - 0x002119BA (159 bytes, 61 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021191B_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_0021191B: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    SET_LO8(eax, MEM8(ebp + 8));
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = ecx;
    PUSH32(esp, edi);
    edi = ZX8(LO8(eax));
    MEM8(esi + 0x7A) = LO8(eax);
    ebx = 0; /* xor self */
    eax = edi;
    eax = eax << 5;
    PUSH32(esp, eax);
    MEM8(esi) = LO8(ebx);
    MEM8(esi + 0x79) = LO8(ebx);
    MEM32(esi + 0x7C) = ebx;
    MEM32(esi + 0x80) = ebx;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218448); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211948: ;
    /* cmp eax, ebx - flags set for next jcc */
    MEM32(ebp + 8) = eax;
    if (CMP_EQ(eax, ebx)) goto loc_00211962; /* je: equal / zero */

loc_0021194F: ;
    PUSH32(esp, 0x213E35);
    PUSH32(esp, edi);
    PUSH32(esp, 0x20);
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_000204A0(); /* call 0x000204A0 */

loc_0021195D: ;
    eax = MEM32(ebp + 8);
    goto loc_00211964;

loc_00211962: ;
    eax = 0; /* xor self */

loc_00211964: ;
    ecx = ZX8(MEM8(esi + 0x7A));
    MEM32(esi + 0xE0) = eax;
    SET_LO8(eax, MEM8(ebp + 0xC));
    MEM8(esi + 0x7B) = LO8(eax);
    SET_LO8(eax, 0); /* xor self */
    ecx--;
    if (CMP_LE(ecx & ecx, 0)) goto loc_00211998; /* jle: less or equal (signed <=) */

loc_0021197B: ;
    ecx = 0; /* xor self */

loc_0021197D: ;
    edx = MEM32(esi + 0xE0);
    SET_LO8(eax, LO8(eax) + 1);
    ecx = ecx << 5;
    MEM8(ecx + edx + 1) = LO8(eax);
    edx = ZX8(MEM8(esi + 0x7A));
    ecx = SX8(LO8(eax));
    edx--;
    if (CMP_L(ecx, edx)) goto loc_0021197D; /* jl: less (signed <) */

loc_00211998: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, 0x214B42);
    eax = esi + 0x34;
    PUSH32(esp, eax);
    _fs3 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218458); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002119A8: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    esi = esi + 0x50;
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(0x218454); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002119B3: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002119BA
 * Original: 0x002119BA - 0x002119C6 (12 bytes, 3 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002119BA_gen(void)
{

loc_002119BA: ;
    ecx = MEM32(esp + 4);
    PUSH32(esp, 0); sub_00211C03(); /* call 0x00211C03 */

loc_002119C3: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002119C6
 * Original: 0x002119C6 - 0x00211A08 (66 bytes, 20 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002119C6_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002119C6: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x28;
    eax = MEM32(0x218498);
    if (CMP_EQ(MEM8(eax + 5), 0xA1)) goto loc_00211A06; /* je: equal / zero */

loc_002119D7: ;
    eax = ebp + -4;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    PUSH32(esp, 1);
    MEM8(ebp + -24) = 3;
    MEM32(ebp + -16) = 0x1000;
    MEM32(ebp + -20) = 0xFED00000u;
    _fs0 = (uint32_t)(MEM8(eax + 5)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x2184AC); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002119F5: ;
    MEM32(ebp + -12) = eax;
    PUSH32(esp, 0x4D0);
    eax = ebp + -40;
    PUSH32(esp, eax);
    PUSH32(esp, 0); sub_0021153A(); /* call 0x0021153A */

loc_00211A06: ;
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00211A08
 * Original: 0x00211A08 - 0x00211B32 (298 bytes, 88 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211A08_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;

loc_00211A08: ;
    PUSH32(esp, ebp);
    ebp = esp;
    MEM8(ebp + 0xC) = MEM8(ebp + 0xC) - 1;
    eax = MEM32(ebp + 0x10);
    PUSH32(esp, ebx);
    ebx = ZX8(MEM8(ebp + 0xC));
    PUSH32(esp, esi);
    esi = MEM32(ebp + 8);
    MEM32(esi + 0x45C) = ebx;
    ecx = MEM32(eax + 0x18);
    PUSH32(esp, edi);
    MEM32(esi + 4) = ecx;
    eax = MEM32(eax + 0x14);
    PUSH32(esp, esi);
    MEM32(esi) = eax;
    _fs0 = (uint32_t)(MEM8(ebp + 0xC)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00211E29(); /* call 0x00211E29 */

loc_00211A32: ;
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_00211E34(); /* call 0x00211E34 */

loc_00211A38: ;
    edi = MEM32(esi);
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    PUSH32(esp, 0x2175B8);
    eax = esi + 0x440;
    MEM32(edi + 0x48) = 0x1200;
    MEM32(edi + 0x4C) = 0;
    MEM32(edi + 0x50) = 0x80000000u;
    PUSH32(esp, eax);
    { uint32_t _icall_t = MEM32(0x218458); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211A62: ;
    eax = MEM32(ebx * 4 + 0xC26A04);
    MEM32(esi + 8) = eax;
    eax = MEM32(edi + 8);
    MEM32(ebp + 8) = eax;
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211A78: ;
    MEM8(ebp + 0xF) = LO8(eax);
    eax = MEM32(ebp + 8);
    eax = eax | 1;
    MEM32(edi + 8) = eax;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0xA);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x2184C0); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211A8C: ;
    ecx = esi;
    PUSH32(esp, 0); sub_00211DC8(); /* call 0x00211DC8 */

loc_00211A93: ;
    MEM32(edi + 4) = 0xBE;
    eax = MEM32(edi + 0x34);
    eax = eax & 0xA778EEDFu;
    eax = eax | 0x27782EDF;
    ecx = eax;
    ecx = ~ecx;
    ecx = ecx ^ eax;
    ecx = ecx & 0x7FFFFFFF;
    eax = ~eax;
    ecx = ecx ^ eax;
    MEM32(edi + 0x34) = ecx;
    SET_LO8(ecx, MEM8(ebp + 0xF));
    _fs2 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211AC3: ;
    ebx = (uint32_t)((int32_t)ebx * (int32_t)0x70);
    eax = MEM32(ebp + 0x10);
    ecx = 0; /* xor self */
    SET_LO8(ecx, MEM8(eax + 0x24));
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 1);
    PUSH32(esp, 0);
    ebx = ebx + 0xC26A40;
    PUSH32(esp, ecx);
    PUSH32(esp, MEM32(eax + 0x1C));
    PUSH32(esp, esi);
    PUSH32(esp, 0x216FF7);
    PUSH32(esp, ebx);
    _fs4 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x2184BC); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211AE9: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    { uint32_t _icall_t = MEM32(0x2184B8); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211AF0: ;
    edx = 0; /* xor self */
    edx++;
    ecx = esi + 0x4C0;
    eax = esi + 0x4C8;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edx);
    PUSH32(esp, ecx);
    MEM32(ecx) = 0x215B05;
    MEM32(esi + 0x4C4) = edx;
    MEM32(esi + 0x4CC) = eax;
    MEM32(eax) = eax;
    _fs5 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x2184B4); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211B1B: ;
    ecx = esi;
    MEM32(edi + 0x10) = 0x80000033u;
    PUSH32(esp, 0); sub_00211B53(); /* call 0x00211B53 */

loc_00211B29: ;
    eax = 0; /* xor self */
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 16; return; /* ret 12 */

}

/**
 * sub_00211B32
 * Original: 0x00211B32 - 0x00211B53 (33 bytes, 6 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211B32(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_00211B32: ;
    MEM16(0x40AD5A) = MEM16(0x40AD5A) & 0;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    PUSH32(esp, 0x40AD10);
    MEM16(0x40AD58) = 6;
    _fs0 = (uint32_t)(MEM16(0x40AD5A)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218454); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211B50: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00211B53
 * Original: 0x00211B53 - 0x00211C03 (176 bytes, 61 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211B53_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00211B53: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    esi = ecx;
    ebx = MEM32(esi);
    PUSH32(esp, 0);
    eax = esi + 0x478;
    PUSH32(esp, eax);
    { uint32_t _icall_t = MEM32(0x218454); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211B6E: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    PUSH32(esp, 0x216A81);
    eax = esi + 0x4A0;
    PUSH32(esp, eax);
    { uint32_t _icall_t = MEM32(0x218458); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211B81: ;
    MEM8(esi + 0x460) = 4;
    eax = MEM32(ebx + 0x50);
    MEM32(ebp + -8) = eax;
    MEM16(ebp + -8) = MEM16(ebp + -8) & 0;
    eax = MEM32(ebp + -8);
    ecx = 0; /* xor self */
    MEM32(ebx + 0x50) = eax;
    eax = 0; /* xor self */
    edx = 0; /* xor self */
    edi = ebp + -4;
    ecx++;
    /* cmp MEM8(esi + 0x460), LO8(edx) - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(esi + 0x460)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    MEM32(edi) = eax; edi += 4; /* stosd */
    if (CMP_BE(LO8(_fs0), LO8(_fs1))) goto loc_00211BDD; /* jbe: below or equal (unsigned <=) */

loc_00211BAC: ;
    eax = ebx + 0x54;

loc_00211BAF: ;
    edi = MEM32(eax);
    MEM32(ebp + -8) = edi;
    if (TEST_Z(MEM8(ebp + -8), 1)) goto loc_00211BC2; /* je: equal / zero */

loc_00211BBA: ;
    MEM16(ebp + -2) = MEM16(ebp + -2) | LO16(ecx);
    MEM16(ebp + -4) = MEM16(ebp + -4) | LO16(ecx);

loc_00211BC2: ;
    MEM16(ebp + -8) = MEM16(ebp + -8) & 0;
    edi = MEM32(ebp + -8);
    MEM32(eax) = edi;
    edi = ZX8(MEM8(esi + 0x460));
    edx++;
    eax = eax + 4;
    ecx = ecx << 1;
    if (CMP_B(edx, edi)) goto loc_00211BAF; /* jb: below (unsigned <) */

loc_00211BDD: ;
    MEM32(ebx + 0x10) = 0x40;
    _fs2 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(edi); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211BEA: ;
    edx = ebp + -4;
    ecx = esi;
    SET_LO8(ebx, LO8(eax));
    PUSH32(esp, 0); sub_00216988(); /* call 0x00216988 */

loc_00211BF6: ;
    SET_LO8(ecx, LO8(ebx));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211BFE: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00211C03
 * Original: 0x00211C03 - 0x00211DC8 (453 bytes, 142 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211C03_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00211C03: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0xC;
    PUSH32(esp, ebx);
    ebx = ecx;
    ecx = ZX8(MEM8(ebx + 0xE));
    eax = MEM32(ebx + 4);
    ecx = ecx << 6;
    ecx = ecx + 0x30;
    /* cmp MEM32(ebx), eax - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(ebx)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    MEM32(ebp + -8) = ecx;
    if (CMP_AE(_fs0, _fs1)) goto loc_00211C23; /* jae: above or equal (unsigned >=) */

loc_00211C21: ;
    MEM32(ebx) = eax;

loc_00211C23: ;
    eax = (uint32_t)((int32_t)eax * (int32_t)ecx);
    ecx = MEM32(ebx + 8);
    ecx = ecx + 8;
    ecx = ecx << 5;
    eax = eax + ecx;
    ecx = MEM32(ebx);
    ecx = ecx + ecx * 2;
    ecx = ecx << 4;
    eax = eax + ecx;
    ecx = eax;
    eax = ecx + 0xFFF;
    eax = eax >> 0xC;
    edx = eax;
    edx = edx << 4;
    edx = edx + ecx;
    ecx = eax;
    ecx = ecx << 0xC;
    if (CMP_AE(ecx, edx)) goto loc_00211C57; /* jae: above or equal (unsigned >=) */

loc_00211C56: ;
    eax++;

loc_00211C57: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    eax = eax << 0xC;
    edi = eax;
    PUSH32(esp, edi);
    MEM32(ebp + -4) = edi;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218388); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211C67: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    esi = eax;
    PUSH32(esp, edi);
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(0x2184C8); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211C73: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(0x2184C4); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211C7A: ;
    ecx = esi;
    ecx = ecx - eax;
    MEM32(0xC26A00) = ecx;
    ecx = edi;
    edx = ecx;
    ecx = ecx >> 2;
    eax = 0; /* xor self */
    edi = esi;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    ecx = edx;
    ecx = ecx & 3;
    memset((void*)XBOX_PTR(edi), (uint8_t)eax, ecx);
    edi += ecx; ecx = 0; /* rep stosb */
    eax = edx;
    edx = 0; /* xor self */
    MEM32(0xC26A04) = esi;
    MEM32(0xC26A08) = edx;
    edi = ZX8(MEM8(ebx + 0xE));
    ecx = esi + eax;
    esi = esi + 0x100;
    eax = 0; /* xor self */
    MEM32(0xC26A2C) = edi;
    MEM32(0xC26A28) = edx;
    /* cmp MEM32(ebx + 4), edx - flags set for next jcc */
    _fs3 = (uint32_t)(MEM32(ebx + 4)); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    MEM32(ebp + -12) = ecx;
    if (CMP_BE(_fs3, _fs4)) goto loc_00211D09; /* jbe: below or equal (unsigned <=) */

loc_00211CCB: ;
    edi = MEM32(0xC26A28);
    MEM32(esi) = edi;
    edi = MEM32(0xC26A08);
    MEM32(0xC26A28) = esi;
    esi = esi + MEM32(ebp + -8);
    MEM32(esi + 0x18) = edi;
    MEM32(0xC26A08) = esi;
    esi = esi + 0x30;
    eax++;
    if (CMP_B(eax, MEM32(ebx + 4))) goto loc_00211CCB; /* jb: below (unsigned <) */

loc_00211CF4: ;
    goto loc_00211D09;

loc_00211CF6: ;
    edi = MEM32(0xC26A08);
    MEM32(esi + 0x18) = edi;
    MEM32(0xC26A08) = esi;
    esi = esi + 0x30;
    eax++;

loc_00211D09: ;
    if (CMP_B(eax, MEM32(ebx))) goto loc_00211CF6; /* jb: below (unsigned <) */

loc_00211D0D: ;
    edi = esi + 0x20;
    /* cmp edi, ecx - flags set for next jcc */
    MEM32(ebp + -4) = edx;
    MEM32(0xC26A0C) = edx;
    MEM32(0xC26A10) = esi;
    if (CMP_A(edi, ecx)) goto loc_00211D47; /* ja: above (unsigned >) */

loc_00211D23: ;
    eax = esi;
    eax = eax - MEM32(0xC26A00);
    PUSH32(esp, esi);
    MEM32(ebp + -8) = esi;
    MEM32(edi + -16) = eax;
    _fs5 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(MEM32(0xC26A00)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216B6B(); /* call 0x00216B6B */

loc_00211D37: ;
    esi = esi + 0x20;
    edi = edi + 0x20;
    MEM32(ebp + -4) = MEM32(ebp + -4) + 1;
    if (CMP_BE(edi, MEM32(ebp + -12))) goto loc_00211D23; /* jbe: below or equal (unsigned <=) */

loc_00211D45: ;
    edx = 0; /* xor self */

loc_00211D47: ;
    eax = MEM32(ebp + -8);
    ecx = MEM32(ebp + -4);
    MEM32(0xC26A14) = eax;
    MEM32(0xC26A18) = edx;
    MEM32(0xC26A1C) = 0x3E8;
    SET_LO16(eax, ZX8(MEM8(ebx + 0xC)));
    MEM16(0xC26A20) = LO16(eax);
    SET_LO16(eax, ZX8(MEM8(ebx + 0xD)));
    MEM16(0xC26A24) = LO16(eax);
    /* cmp ecx, MEM32(ebx + 8) - flags set for next jcc */
    POP32(esp, edi);
    if (CMP_BE(ecx, MEM32(ebx + 8))) goto loc_00211DB0; /* jbe: below or equal (unsigned <=) */

loc_00211D7E: ;
    SET_LO8(ecx, LO8(ecx) - MEM8(ebx + 8));
    if (CMP_EQ(LO16(eax), LO16(edx))) goto loc_00211D99; /* je: equal / zero */

loc_00211D86: ;
    SET_LO8(edx, LO8(ecx));
    SET_LO8(edx, LO8(edx) >> 1);
    SET_LO16(esi, ZX8(LO8(edx)));
    SET_LO16(eax, LO16(eax) + LO16(esi));
    MEM16(0xC26A24) = LO16(eax);
    SET_LO8(ecx, LO8(ecx) - LO8(edx));

loc_00211D99: ;
    SET_LO16(eax, ZX8(LO8(ecx)));
    MEM16(0xC26A20) = MEM16(0xC26A20) + LO16(eax);
    _fs7 = (uint32_t)(MEM16(0xC26A20)); /* flag operand kept for a later jcc */
    _fs8 = (uint32_t)(LO16(eax)); /* flag operand kept for a later jcc */
    eax = MEM32(ebp + -4);
    MEM32(ebx + 8) = eax;
    SET_LO16(eax, MEM16(0xC26A24));

loc_00211DB0: ;
    SET_LO16(ecx, MEM16(0xC26A20));
    POP32(esp, esi);
    MEM16(0xC26A22) = LO16(ecx);
    MEM16(0xC26A26) = LO16(eax);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00211DC8
 * Original: 0x00211DC8 - 0x00211E29 (97 bytes, 32 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211DC8_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_00211DC8: ;
    PUSH32(esp, esi);
    esi = ecx;
    eax = MEM32(esi + 8);
    eax = eax - MEM32(0xC26A00);
    ecx = MEM32(esi);
    MEM32(ecx + 0x18) = eax;
    ecx = MEM32(esi);
    eax = 0; /* xor self */
    MEM32(ecx + 0x1C) = eax;
    ecx = MEM32(esi);
    MEM32(ecx + 0x20) = eax;
    ecx = MEM32(esi);
    MEM32(ecx + 0x24) = eax;
    ecx = MEM32(esi);
    MEM32(ecx + 0x28) = eax;
    ecx = MEM32(esi);
    MEM32(ecx + 0x2C) = eax;
    ecx = MEM32(esi);
    MEM32(ecx + 0x30) = eax;
    PUSH32(esp, 1);
    MEM16(esi + 0x416) = 0x2778;
    eax = MEM32(esi);
    PUSH32(esp, 3);
    MEM32(eax + 0x40) = 0x2A2F;
    PUSH32(esp, 8);
    MEM16(esi + 0x414) = 0x2374;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213229(); /* call 0x00213229 */

loc_00211E1F: ;
    ecx = MEM32(esi);
    eax = ZX16(LO16(eax));
    MEM32(ecx + 0x44) = eax;
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_00211E29
 * Original: 0x00211E29 - 0x00211E34 (11 bytes, 4 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211E29_gen(void)
{

loc_00211E29: ;
    eax = MEM32(esp + 4);
    eax = MEM32(eax);
    eax = MEM32(eax);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00211E34
 * Original: 0x00211E34 - 0x00211E96 (98 bytes, 37 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211E34_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00211E34: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ecx);
    edx = MEM32(ebp + 8);
    eax = MEM32(edx);
    ecx = MEM32(eax + 4);
    PUSH32(esp, esi);
    esi = 0x100;
    if (TEST_Z(esi, ecx)) goto loc_00211E5D; /* je: equal / zero */

loc_00211E4B: ;
    ecx = MEM32(eax + 8);
    ecx = ecx | 8;
    MEM32(eax + 8) = ecx;
    edx = MEM32(edx);

loc_00211E56: ;
    /* DOA3: hw busy-wait forced through (was: if (TEST_NZ(MEM32(edx + 4), esi)) goto loc_00211E56) */

loc_00211E5B: ;
    goto loc_00211E91;

loc_00211E5D: ;
    edx = ecx;
    edx = edx >> 6;
    edx = edx & 3;
    if ((edx == 0)) goto loc_00211E91; /* je: equal / zero */

loc_00211E67: ;
    if (CMP_EQ(edx, 2)) goto loc_00211E91; /* je: equal / zero */

loc_00211E6C: ;
    ecx = ecx & 0xFFFFFF7Fu;
    ecx = ecx | 0x40;
    MEM32(eax + 4) = ecx;
    MEM32(ebp + -4) = MEM32(ebp + -4) | 0xFFFFFFFFu;
    eax = ebp + -8;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    PUSH32(esp, 0);
    PUSH32(esp, 0);
    MEM32(ebp + -8) = 0xFFFCF2C0u;
    _fs0 = (uint32_t)(MEM32(ebp + -4)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218400); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211E91: ;
    POP32(esp, esi);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00211E96
 * Original: 0x00211E96 - 0x00211EB8 (34 bytes, 13 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211E96_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00211E96: ;
    ecx = MEM32(esp + 8);
    eax = 0; /* xor self */
    eax++;
    eax = eax << LO8(ecx);
    ecx = MEM32(esp + 4);
    MEM32(ecx + 4) = MEM32(ecx + 4) | eax;
    if (CMP_EQ(MEM8(esp + 0xC), 0)) goto loc_00211EB1; /* je: equal / zero */

loc_00211EAD: ;
    MEM32(ecx) = MEM32(ecx) | eax;
    goto loc_00211EB5;

loc_00211EB1: ;
    eax = ~eax;
    MEM32(ecx) = MEM32(ecx) & eax;

loc_00211EB5: ;
    esp += 16; return; /* ret 12 */

}

/**
 * sub_00211EB8
 * Original: 0x00211EB8 - 0x00211EBD (5 bytes, 1 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211EB8(void)
{
    uint32_t ebp = g_seh_ebp;
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00211EB8: ;
    g_seh_ebp = ebp; sub_002114AC(); return; /* tail jmp 0x002114AC */

}

/**
 * sub_00211EBD
 * Original: 0x00211EBD - 0x00211EDF (34 bytes, 11 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211EBD_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_00211EBD: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211EC4: ;
    edx = MEM32(esp + 8);
    esi = MEM32(edx);
    MEM32(edx + 4) = MEM32(edx + 4) & 0;
    SET_LO8(ecx, LO8(eax));
    MEM32(edx + 8) = esi;
    _fs0 = (uint32_t)(MEM32(edx + 4)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211ED9: ;
    eax = esi;
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00211EDF
 * Original: 0x00211EDF - 0x00211F4C (109 bytes, 47 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211EDF_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    int _cf = 0; /* carry flag */

loc_00211EDF: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, esi);
    esi = MEM32(ebp + 8);
    eax = 0; /* xor self */
    if (CMP_NE(MEM32(esi + 4), eax)) goto loc_00211EF9; /* jne: not equal / not zero */

loc_00211EED: ;
    ecx = MEM32(ebp + 0xC);
    MEM32(ecx) = eax;
    ecx = MEM32(ebp + 0x10);
    MEM32(ecx) = eax;
    goto loc_00211F47;

loc_00211EF9: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, edi);
    _fs0 = (uint32_t)(MEM32(esi + 4)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211F01: ;
    ecx = MEM32(esi + 8);
    ebx = MEM32(ebp + 0xC);
    ecx = ~ecx;
    ecx = ecx & MEM32(esi);
    MEM32(ebx) = ecx;
    edx = MEM32(esi);
    ecx = MEM32(ebp + 0x10);
    edx = ~edx;
    edx = edx & MEM32(esi + 8);
    MEM32(ecx) = edx;
    edi = MEM32(esi + 4);
    edi = edi & MEM32(esi + 8);
    edi = edi & MEM32(esi);
    edx = edx | edi;
    MEM32(ecx) = edx;
    MEM32(ebx) = MEM32(ebx) | edi;
    ecx = MEM32(esi);
    MEM32(esi + 4) = MEM32(esi + 4) & 0;
    MEM32(esi + 8) = ecx;
    SET_LO8(ecx, LO8(eax));
    _fs2 = (uint32_t)(MEM32(esi + 4)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00211F38: ;
    eax = MEM32(ebx);
    ecx = MEM32(ebp + 0x10);
    eax = eax | MEM32(ecx);
    POP32(esp, edi);
    eax = (uint32_t)(-(int32_t)eax);
    _cf = ((eax) != 0); /* CF from neg */
    eax = _cf ? 0xFFFFFFFF : 0; /* sbb self (CF extend) */
    eax = (uint32_t)(-(int32_t)eax);
    POP32(esp, ebx);

loc_00211F47: ;
    POP32(esp, esi);
    POP32(esp, ebp);
    esp += 16; return; /* ret 12 */

}

/**
 * sub_00211F4C
 * Original: 0x00211F4C - 0x00211F74 (40 bytes, 13 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00211F4C_gen(void)
{

loc_00211F4C: ;
    edx = MEM32(esp + 4);
    PUSH32(esp, edi);
    PUSH32(esp, 0x58);
    POP32(esp, ecx);
    eax = 0; /* xor self */
    edi = edx + 0x10;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    MEM32(edx + 0xC) = 4;
    eax = MEM32(0x407B08);
    MEM32(edx + 8) = eax;
    MEM32(0x407B08) = edx;
    POP32(esp, edi);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_0021200A
 * Original: 0x0021200A - 0x002120DC (210 bytes, 61 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021200A_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021200A: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    eax = MEM32(esi + 0xC);
    /* test eax, 0x40000 - flags set for next jcc */
    PUSH32(esp, edi);
    edi = MEM32(esi + 8);
    if (TEST_Z(eax, 0x40000)) goto loc_00212038; /* je: equal / zero */

loc_0021201D: ;
    edx = MEM32(esi + 0x24);
    MEM32(esi + 0x24) = MEM32(esi + 0x24) & 0;
    MEM8(esi + 0x111) = 0x43;
    MEM32(esi + 0x120) = edx;
    eax = eax & 0xFFFBFFFFu;
    goto loc_0021206D;

loc_00212038: ;
    if (TEST_Z(eax, 0x20000)) goto loc_0021205A; /* je: equal / zero */

loc_0021203F: ;
    edx = MEM32(esi + 0x20);
    MEM32(esi + 0x20) = MEM32(esi + 0x20) & 0;
    MEM8(esi + 0x111) = 0x43;
    MEM32(esi + 0x120) = edx;
    eax = eax & 0xFFFDFFFFu;
    goto loc_0021206D;

loc_0021205A: ;
    if (TEST_Z(eax, 0x10000)) goto loc_00212093; /* je: equal / zero */

loc_00212061: ;
    MEM8(esi + 0x111) = 0xC3;
    eax = eax & 0xFFFEFFFFu;

loc_0021206D: ;
    ecx = esi + 0x110;
    MEM8(ecx) = 0x1C;
    MEM32(esi + 0x118) = 0x21200A;
    MEM32(esi + 0x11C) = esi;
    MEM32(esi + 0xC) = eax;
    PUSH32(esp, ecx);
    ecx = MEM32(edi);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212091: ;
    goto loc_002120D7;

loc_00212093: ;
    eax = eax & 0xFFF7FFFFu;
    PUSH32(esp, ebx);
    ebx = 0; /* xor self */
    /* test LO8(eax), 1 - flags set for next jcc */
    MEM32(esi + 0xC) = eax;
    MEM32(esi + 8) = ebx;
    if (TEST_Z(LO8(eax), 1)) goto loc_002120BB; /* je: equal / zero */

loc_002120A5: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    eax = esi + 0x12C;
    PUSH32(esp, eax);
    MEM32(edi + 8) = ebx;
    _fs1 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21844C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002120B7: ;
    MEM32(esi + 0xC) = MEM32(esi + 0xC) & 0xFFFFFFFEu;

loc_002120BB: ;
    if (TEST_Z(MEM8(esi + 0xC), 2)) goto loc_002120D6; /* je: equal / zero */

loc_002120C1: ;
    ecx = MEM32(edi);
    _fs2 = (uint32_t)(MEM8(esi + 0xC)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214104(); /* call 0x00214104 */

loc_002120C8: ;
    MEM32(edi) = ebx;
    eax = MEM32(esi + 0xC);
    eax = eax & 0xFFFFFFFDu;
    eax = eax | 4;
    MEM32(esi + 0xC) = eax;

loc_002120D6: ;
    POP32(esp, ebx);

loc_002120D7: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002120DC
 * Original: 0x002120DC - 0x002120F6 (26 bytes, 10 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002120DC_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002120DC: ;
    eax = MEM32(ecx + 0xC);
    edx = 0x80000;
    if (TEST_NZ(edx, eax)) goto loc_002120F5; /* jne: not equal / not zero */

loc_002120E8: ;
    PUSH32(esp, ecx);
    eax = eax | edx;
    PUSH32(esp, 0);
    MEM32(ecx + 0xC) = eax;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021200A(); /* call 0x0021200A */

loc_002120F5: ;
    esp += 4; return; /* ret */

}

/**
 * sub_0021212B
 * Original: 0x0021212B - 0x00212163 (56 bytes, 12 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021212B(void)
{

loc_0021212B: ;
    eax = MEM32(0x21845C);
    MEM32(0x211104) = eax;
    MEM32(0x211108) = eax;
    MEM32(0x211114) = eax;
    MEM32(0x211118) = eax;
    MEM32(0x21111C) = eax;
    MEM32(0x211120) = eax;
    MEM32(0x211124) = eax;
    MEM32(0x211128) = eax;
    MEM32(0x211134) = eax;
    MEM32(0x211138) = eax;
    esp += 4; return; /* ret */

}

/**
 * sub_00212163
 * Original: 0x00212163 - 0x002121D8 (117 bytes, 40 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212163_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00212163: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    MEM32(ebp + -4) = MEM32(ebp + -4) & 0;
    if (CMP_NE(MEM32(ebp + 8), 0x211140)) goto loc_00212178; /* jne: not equal / not zero */

loc_00212174: ;
    SET_LO8(ecx, 0); /* xor self */
    goto loc_00212190;

loc_00212178: ;
    if (CMP_NE(MEM32(ebp + 8), 0x21114C)) goto loc_00212185; /* jne: not equal / not zero */

loc_00212181: ;
    SET_LO8(ecx, 1);
    goto loc_00212190;

loc_00212185: ;
    if (CMP_NE(MEM32(ebp + 8), 0x211158)) goto loc_002121CB; /* jne: not equal / not zero */

loc_0021218E: ;
    SET_LO8(ecx, 2);

loc_00212190: ;
    eax = MEM32(ebp + 0x14);
    if (TEST_NZ(eax, eax)) goto loc_002121A4; /* jne: not equal / not zero */

loc_00212197: ;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = ZX8(LO8(ecx));
    eax = eax + eax * 2;
    eax = MEM32(eax * 8 + 0x211214);

loc_002121A4: ;
    /* cmp MEM32(ebp + 0x10), 1 - flags set for next jcc */
    edx = MEM32(ebp + 0xC);
    if (CMP_NE(MEM32(ebp + 0x10), 1)) goto loc_002121B0; /* jne: not equal / not zero */

loc_002121AD: ;
    edx = edx + 0x10;

loc_002121B0: ;
    PUSH32(esp, eax);
    eax = ebp + -4;
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00212DC8(); /* call 0x00212DC8 */

loc_002121BA: ;
    if (CMP_NE(MEM32(ebp + -4), 0)) goto loc_002121C6; /* jne: not equal / not zero */

loc_002121C0: ;
    PUSH32(esp, eax);
    _fs2 = (uint32_t)(MEM32(ebp + -4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0018D3E0(); /* call 0x0018D3E0 */

loc_002121C6: ;
    eax = MEM32(ebp + -4);
    goto loc_002121D4;

loc_002121CB: ;
    PUSH32(esp, 0x57);
    PUSH32(esp, 0); sub_0018D3E0(); /* call 0x0018D3E0 */

loc_002121D2: ;
    eax = 0; /* xor self */

loc_002121D4: ;
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 20; return; /* ret 16 */

}

/**
 * sub_002121D8
 * Original: 0x002121D8 - 0x002121E4 (12 bytes, 3 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002121D8_gen(void)
{

loc_002121D8: ;
    ecx = MEM32(esp + 4);
    PUSH32(esp, 0); sub_00212A80(); /* call 0x00212A80 */

loc_002121E1: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002121E4
 * Original: 0x002121E4 - 0x002123D6 (498 bytes, 153 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002121E4_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002121E4: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x48;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    ebx = 0; /* xor self */
    PUSH32(esp, edi);
    MEM32(ebp + -8) = ebx;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002121F8: ;
    MEM8(ebp + -1) = LO8(eax);
    eax = MEM32(ebp + 8);
    esi = MEM32(eax);
    if (CMP_EQ(esi, ebx)) goto loc_002123B5; /* je: equal / zero */

loc_00212208: ;
    if (TEST_NZ(MEM8(esi + 4), 2)) goto loc_002123B5; /* jne: not equal / not zero */

loc_00212212: ;
    edx = MEM32(ebp + 0xC);
    eax = 0; /* xor self */
    PUSH32(esp, 6);
    POP32(esp, ecx);
    edi = edx;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    MEM8(edi) = LO8(eax); edi++; /* stosb */
    SET_LO8(eax, MEM8(esi + 0xB));
    MEM8(edx) = LO8(eax);
    eax = ZX8(MEM8(esi + 0xA));
    eax = eax + eax * 2;
    eax = eax << 3;
    if (TEST_Z(MEM8(eax + 0x21121C), 1)) goto loc_00212243; /* je: equal / zero */

loc_00212237: ;
    MEM32(ebp + -8) = 5;
    goto loc_002123BC;

loc_00212243: ;
    eax = MEM32(eax + 0x211210);
    eax = ZX8(MEM8(eax));
    ecx = ebp + -16;
    MEM32(ebp + -12) = ecx;
    ecx = ebp + -16;
    MEM32(ebp + -16) = ecx;
    ecx = ebp + -24;
    MEM32(ebp + -60) = ecx;
    ecx = eax + 2;
    edx = edx + 0x13;
    MEM8(ebp + -24) = LO8(ebx);
    MEM8(ebp + -22) = 4;
    MEM32(ebp + -20) = ebx;
    MEM8(ebp + -72) = 0x30;
    MEM8(ebp + -71) = 0x40;
    MEM32(ebp + -64) = 0x214B96;
    MEM32(ebp + -56) = ebx;
    MEM32(ebp + -48) = edx;
    MEM32(ebp + -52) = ecx;
    MEM8(ebp + -44) = 2;
    MEM8(ebp + -43) = 1;
    MEM8(ebp + -42) = LO8(ebx);
    MEM8(ebp + -32) = 0xC1;
    MEM8(ebp + -31) = 1;
    MEM16(ebp + -30) = 0x200;
    SET_LO16(ecx, ZX8(MEM8(esi + 5)));
    eax = eax + 2;
    MEM16(ebp + -26) = LO16(eax);
    eax = ebp + -72;
    MEM16(ebp + -28) = LO16(ecx);
    ecx = MEM32(esi);
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002122BA: ;
    SET_LO8(ecx, MEM8(ebp + -1));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002122C3: ;
    edi = MEM32(0x218450);
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    eax = ebp + -24;
    PUSH32(esp, eax);
    { uint32_t _icall_t = edi; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002122D3: ;
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002122D9: ;
    MEM8(ebp + -1) = LO8(eax);
    eax = MEM32(ebp + 8);
    if (CMP_EQ(MEM32(eax), ebx)) goto loc_002123B5; /* je: equal / zero */

loc_002122E7: ;
    if (TEST_NZ(MEM8(esi + 4), 2)) goto loc_002123B5; /* jne: not equal / not zero */

loc_002122F1: ;
    if (CMP_L(MEM32(ebp + -68), ebx)) goto loc_002123A8; /* jl: less (signed <) */

loc_002122FA: ;
    eax = ZX8(MEM8(esi + 0xA));
    eax = eax + eax * 2;
    eax = MEM32(eax * 8 + 0x21120C);
    eax = ZX8(MEM8(eax));
    ecx = ebp + -24;
    MEM32(ebp + -60) = ecx;
    ecx = MEM32(ebp + 0xC);
    ecx++;
    MEM32(ebp + -48) = ecx;
    ecx = eax + 2;
    eax = eax + 2;
    MEM8(ebp + -72) = 0x30;
    MEM8(ebp + -71) = 0x40;
    MEM32(ebp + -64) = 0x214B96;
    MEM32(ebp + -56) = ebx;
    MEM32(ebp + -52) = ecx;
    MEM8(ebp + -44) = 2;
    MEM8(ebp + -43) = 1;
    MEM8(ebp + -42) = LO8(ebx);
    MEM8(ebp + -32) = 0xC1;
    MEM8(ebp + -31) = 1;
    MEM16(ebp + -30) = 0x100;
    SET_LO16(ecx, ZX8(MEM8(esi + 5)));
    MEM16(ebp + -26) = LO16(eax);
    eax = ebp + -16;
    MEM32(ebp + -12) = eax;
    eax = ebp + -16;
    MEM32(ebp + -16) = eax;
    eax = ebp + -72;
    MEM16(ebp + -28) = LO16(ecx);
    MEM8(ebp + -24) = LO8(ebx);
    MEM8(ebp + -22) = 4;
    MEM32(ebp + -20) = ebx;
    ecx = MEM32(esi);
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_0021237A: ;
    SET_LO8(ecx, MEM8(ebp + -1));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212383: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    eax = ebp + -24;
    PUSH32(esp, eax);
    { uint32_t _icall_t = edi; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021238D: ;
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212393: ;
    MEM8(ebp + -1) = LO8(eax);
    eax = MEM32(ebp + 8);
    if (CMP_EQ(MEM32(eax), ebx)) goto loc_002123B5; /* je: equal / zero */

loc_0021239D: ;
    if (TEST_NZ(MEM8(esi + 4), 2)) goto loc_002123B5; /* jne: not equal / not zero */

loc_002123A3: ;
    if (CMP_GE(MEM32(ebp + -68), ebx)) goto loc_002123BC; /* jge: greater or equal (signed >=) */

loc_002123A8: ;
    PUSH32(esp, MEM32(ebp + -68));
    _fs2 = (uint32_t)(MEM32(ebp + -68)); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214BD9(); /* call 0x00214BD9 */

loc_002123B0: ;
    MEM32(ebp + -8) = eax;
    goto loc_002123BC;

loc_002123B5: ;
    MEM32(ebp + -8) = 0x48F;

loc_002123BC: ;
    eax = MEM32(ebp + 0xC);
    SET_LO8(ecx, MEM8(ebp + -1));
    MEM16(eax + 1) = LO16(ebx);
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002123CC: ;
    eax = MEM32(ebp + -8);
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002123D6
 * Original: 0x002123D6 - 0x00212447 (113 bytes, 40 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002123D6_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002123D6: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    ebx = 0; /* xor self */
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002123E0: ;
    edx = MEM32(esp + 0xC);
    if (CMP_NE(MEM8(edx + 0xA3), 1)) goto loc_002123F2; /* jne: not equal / not zero */

loc_002123ED: ;
    PUSH32(esp, 0x57);
    POP32(esp, esi);
    goto loc_00212438;

loc_002123F2: ;
    ecx = MEM32(edx);
    if (TEST_Z(ecx, ecx)) goto loc_002123FE; /* je: equal / zero */

loc_002123F8: ;
    if (TEST_Z(MEM8(ecx + 4), 2)) goto loc_00212403; /* je: equal / zero */

loc_002123FE: ;
    ebx = 0x48F;

loc_00212403: ;
    ecx = MEM32(edx + 8);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x14);
    MEM32(edi) = ecx;
    ecx = ZX8(MEM8(edx + 0xA3));
    ecx = ecx + ecx * 2;
    ecx = MEM32(ecx * 8 + 0x21120C);
    ecx = ZX8(MEM8(ecx));
    esi = edx + 0x14;
    edx = ecx;
    edi = edi + 4;
    ecx = ecx >> 2;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    ecx = edx;
    ecx = ecx & 3;
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx);
    esi += ecx; edi += ecx; ecx = 0; /* rep movsb */
    esi = ebx;
    POP32(esp, edi);

loc_00212438: ;
    SET_LO8(ecx, LO8(eax));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212440: ;
    eax = esi;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00212447
 * Original: 0x00212447 - 0x0021247F (56 bytes, 17 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212447_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00212447: ;
    ecx = MEM32(esp + 4);
    eax = ecx + 0xA3;
    if (CMP_NE(MEM8(eax), 1)) goto loc_0021245B; /* jne: not equal / not zero */

loc_00212456: ;
    PUSH32(esp, 0x57);
    POP32(esp, eax);
    goto loc_0021247C;

loc_0021245B: ;
    edx = MEM32(esp + 8);
    MEM8(edx + 0x40) = MEM8(edx + 0x40) & 0;
    eax = ZX8(MEM8(eax));
    eax = eax + eax * 2;
    eax = MEM32(eax * 8 + 0x211210);
    SET_LO8(eax, MEM8(eax));
    SET_LO8(eax, LO8(eax) + 2);
    MEM8(edx + 0x41) = LO8(eax);
    _fs0 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00212B25(); /* call 0x00212B25 */

loc_0021247C: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_0021247F
 * Original: 0x0021247F - 0x0021249A (27 bytes, 8 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021247F_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_0021247F: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40AB98);
    ecx = ecx | 0xFFFFFFFFu;
    PUSH32(esp, ecx);
    eax = 0xFD050F80u;
    PUSH32(esp, eax);
    PUSH32(esp, 0x40AB70);
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212499: ;
    esp += 4; return; /* ret */

}

/**
 * sub_0021249A
 * Original: 0x0021249A - 0x002124AB (17 bytes, 4 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021249A(void)
{

loc_0021249A: ;
    ecx = MEM32(esp + 8);
    PUSH32(esp, 0x40AB38);
    PUSH32(esp, 0); sub_00214BA7(); /* call 0x00214BA7 */

loc_002124A8: ;
    esp += 20; return; /* ret 16 */

}

/**
 * sub_002124AB
 * Original: 0x002124AB - 0x002124CE (35 bytes, 12 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002124AB_gen(void)
{

loc_002124AB: ;
    PUSH32(esp, esi);
    esi = ecx;
    ecx = MEM32(esi);
    PUSH32(esp, 0);
    PUSH32(esp, 0); sub_00214BBE(); /* call 0x00214BBE */

loc_002124B7: ;
    ecx = MEM32(esi);
    PUSH32(esp, 0); sub_00214104(); /* call 0x00214104 */

loc_002124BE: ;
    MEM32(esi) = MEM32(esi) & 0;
    MEM8(esi + 4) = MEM8(esi + 4) & 0xFE;
    MEM16(0x40AB1A) = MEM16(0x40AB1A) - 1;
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_002124CE
 * Original: 0x002124CE - 0x0021253C (110 bytes, 44 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002124CE_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_002124CE: ;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, edi);
    ebx = 0; /* xor self */
    edi = 0; /* xor self */
    /* cmp MEM16(0x40AB18), LO16(ebx) - flags set for next jcc */
    ebp = edx;
    _fs0 = (uint32_t)(MEM16(0x40AB18)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO16(ebx)); /* flag operand kept for a later jcc */
    MEM8(esp + 0xC) = LO8(ecx);
    if (CMP_BE(LO16(_fs0), LO16(_fs1))) goto loc_00212535; /* jbe: below or equal (unsigned <=) */

loc_002124E5: ;
    PUSH32(esp, esi);

loc_002124E6: ;
    eax = ZX8(LO8(ebx));
    esi = eax + eax * 8;
    eax = MEM32(0x40AB1C);
    esi = esi << 1;
    eax = eax + esi;
    if (TEST_Z(MEM8(eax + 4), 1)) goto loc_00212525; /* je: equal / zero */

loc_002124FB: ;
    ecx = MEM32(eax);
    _fs2 = (uint32_t)(MEM8(eax + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214D2F(); /* call 0x00214D2F */

loc_00212502: ;
    if (CMP_NE(eax, ebp)) goto loc_00212525; /* jne: not equal / not zero */

loc_00212506: ;
    eax = MEM32(0x40AB1C);
    SET_LO8(ecx, MEM8(esp + 0x10));
    eax = eax + esi;
    if (CMP_NE(MEM8(eax + 0xA), LO8(ecx))) goto loc_00212525; /* jne: not equal / not zero */

loc_00212516: ;
    SET_LO8(ecx, MEM8(eax + 4));
    if (TEST_Z(LO8(ecx), 8)) goto loc_00212525; /* je: equal / zero */

loc_0021251E: ;
    if (TEST_NZ(LO8(ecx), 2)) goto loc_00212525; /* jne: not equal / not zero */

loc_00212523: ;
    edi = eax;

loc_00212525: ;
    SET_LO8(ebx, LO8(ebx) + 1);
    SET_LO16(eax, ZX8(LO8(ebx)));
    if (CMP_B(LO16(eax), MEM16(0x40AB18))) goto loc_002124E6; /* jb: below (unsigned <) */

loc_00212534: ;
    POP32(esp, esi);

loc_00212535: ;
    eax = edi;
    POP32(esp, edi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    POP32(esp, ecx);
    esp += 4; return; /* ret */

}

/**
 * sub_0021253C
 * Original: 0x0021253C - 0x002125E7 (171 bytes, 62 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021253C_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_0021253C: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = ecx;
    MEM32(esi + 0x5A) = MEM32(esi + 0x5A) & 0;
    PUSH32(esp, edi);
    edi = MEM32(esi);
    ebx = esi + 0x52;
    MEM8(ebx) = 0x20;
    MEM8(esi + 0x53) = 0x82;
    ecx = MEM32(edi);
    PUSH32(esp, ebx);
    MEM32(ebp + -4) = edx;
    _fs0 = (uint32_t)(MEM32(esi + 0x5A)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212560: ;
    if (TEST_S(eax, eax)) goto loc_002125E2; /* jl: less (signed <) */

loc_00212564: ;
    MEM8(esi + 0xA2) = MEM8(esi + 0xA2) | 2;
    MEM32(esi + 0x5A) = MEM32(esi + 0x5A) & 0;
    MEM8(ebx) = 0x20;
    MEM8(esi + 0x53) = 2;
    SET_LO8(eax, MEM8(edi + 8));
    MEM8(esi + 0x67) = LO8(eax);
    eax = MEM32(ebp + -4);
    MEM8(esi + 0x68) = 3;
    SET_LO8(eax, MEM8(eax + 1));
    MEM8(esi + 0x69) = LO8(eax);
    MEM16(esi + 0x6E) = 0x20;
    ecx = MEM32(edi);
    PUSH32(esp, ebx);
    _fs1 = (uint32_t)(MEM32(esi + 0x5A)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212597: ;
    if (TEST_S(eax, eax)) goto loc_002125E2; /* jl: less (signed <) */

loc_0021259B: ;
    ecx = MEM32(esi + 0x62);
    MEM32(esi + 0xC) = ecx;
    ecx = MEM32(ebp + -4);
    if (TEST_Z(MEM8(ecx), 2)) goto loc_002125E2; /* je: equal / zero */

loc_002125A9: ;
    if (CMP_EQ(MEM8(edi + 9), 0)) goto loc_002125E2; /* je: equal / zero */

loc_002125AF: ;
    MEM32(esi + 0x5A) = MEM32(esi + 0x5A) & 0;
    MEM8(ebx) = 0x20;
    MEM8(esi + 0x53) = 2;
    SET_LO8(eax, MEM8(edi + 9));
    MEM8(esi + 0x67) = LO8(eax);
    MEM8(esi + 0x68) = 3;
    SET_LO8(eax, MEM8(ecx + 2));
    MEM8(esi + 0x69) = LO8(eax);
    MEM16(esi + 0x6E) = 0x20;
    ecx = MEM32(edi);
    PUSH32(esp, ebx);
    _fs2 = (uint32_t)(MEM32(esi + 0x5A)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002125D8: ;
    if (TEST_S(eax, eax)) goto loc_002125E2; /* jl: less (signed <) */

loc_002125DC: ;
    ecx = MEM32(esi + 0x62);
    MEM32(esi + 0x10) = ecx;

loc_002125E2: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_002125E7
 * Original: 0x002125E7 - 0x00212698 (177 bytes, 54 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002125E7_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002125E7: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    /* test MEM8(esi + 0xA2), 2 - flags set for next jcc */
    eax = MEM32(esi);
    ecx = MEM32(eax);
    _fs0 = (uint32_t)(MEM8(esi + 0xA2)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);
    if (TEST_Z(LO8(_fs0), 2)) goto loc_00212618; /* je: equal / zero */

loc_002125FA: ;
    eax = MEM32(esp + 0xC);
    MEM8(eax) = 0x1C;
    MEM8(eax + 1) = 0xC3;
    MEM32(eax + 8) = 0x2125E7;
    MEM32(eax + 0xC) = esi;
    MEM8(esi + 0xA2) = MEM8(esi + 0xA2) & 0xFD;
    goto loc_00212662;

loc_00212618: ;
    edi = 0; /* xor self */
    if (CMP_EQ(MEM32(esi + 0xC), edi)) goto loc_0021263F; /* je: equal / zero */

loc_0021261F: ;
    eax = MEM32(esp + 0xC);
    MEM8(eax) = 0x1C;
    MEM8(eax + 1) = 0x43;
    MEM32(eax + 8) = 0x2125E7;
    MEM32(eax + 0xC) = esi;
    edx = MEM32(esi + 0xC);
    MEM32(eax + 0x10) = edx;
    MEM32(esi + 0xC) = edi;
    goto loc_00212662;

loc_0021263F: ;
    if (CMP_EQ(MEM32(esi + 0x10), edi)) goto loc_0021266A; /* je: equal / zero */

loc_00212644: ;
    eax = MEM32(esp + 0xC);
    _fs1 = (uint32_t)(MEM32(esi + 0x10)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(edi); /* flag operand kept for a later jcc */
    MEM8(eax) = 0x1C;
    MEM8(eax + 1) = 0x43;
    MEM32(eax + 8) = 0x2125E7;
    MEM32(eax + 0xC) = esi;
    edx = MEM32(esi + 0x10);
    MEM32(eax + 0x10) = edx;
    MEM32(esi + 0x10) = edi;

loc_00212662: ;
    PUSH32(esp, eax);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212668: ;
    goto loc_00212693;

loc_0021266A: ;
    MEM32(eax + 0xE) = edi;
    MEM32(esi) = edi;
    if (TEST_Z(MEM8(eax + 4), 2)) goto loc_0021267C; /* je: equal / zero */

loc_00212675: ;
    ecx = eax;
    _fs3 = (uint32_t)(MEM8(eax + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002124AB(); /* call 0x002124AB */

loc_0021267C: ;
    if (TEST_Z(MEM8(esi + 0xA2), 1)) goto loc_00212693; /* je: equal / zero */

loc_00212685: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    PUSH32(esp, edi);
    PUSH32(esp, MEM32(esi + 0x9E));
    _fs4 = (uint32_t)(MEM8(esi + 0xA2)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21844C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212693: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00212698
 * Original: 0x00212698 - 0x00212735 (157 bytes, 47 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212698(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00212698: ;
    PUSH32(esp, ebx);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x10);
    /* test MEM8(edi + 0xA2), 1 - flags set for next jcc */
    ebx = MEM32(edi);
    if (TEST_NZ(MEM8(edi + 0xA2), 1)) goto loc_00212730; /* jne: not equal / not zero */

loc_002126AD: ;
    if (TEST_NZ(MEM8(ebx + 4), 2)) goto loc_00212730; /* jne: not equal / not zero */

loc_002126B3: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    eax = 0; /* xor self */
    if (CMP_L(MEM32(esi + 4), eax)) goto loc_002126E8; /* jl: less (signed <) */

loc_002126BF: ;
    eax = ZX8(MEM8(ebx + 0xA));
    eax = eax + eax * 2;
    ecx = edi;
    _fs0 = (uint32_t)(MEM32(esi + 4)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(eax * 8 + 0x211218); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002126CF: ;
    MEM32(edi + 8) = MEM32(edi + 8) + 1;
    MEM32(edi + 4) = MEM32(edi + 4) & 0;
    eax = ZX8(MEM8(ebx + 0xC));
    MEM32(esi + 0x14) = eax;
    if (TEST_Z(MEM8(edi + 0xA2), 8)) goto loc_0021272F; /* je: equal / zero */

loc_002126E6: ;
    goto loc_00212727;

loc_002126E8: ;
    MEM8(esi + 0x1C) = MEM8(esi + 0x1C) & 0;
    MEM8(esi + 0x1D) = MEM8(esi + 0x1D) & 0;
    MEM8(esi + 0x1E) = MEM8(esi + 0x1E) & 0;
    _fs2 = (uint32_t)(MEM8(esi + 0x1E)); /* flag operand kept for a later jcc */
    MEM8(esi) = 0x30;
    MEM8(esi + 1) = 0x40;
    MEM32(esi + 8) = 0x212735;
    MEM32(esi + 0xC) = edi;
    MEM32(esi + 0x10) = eax;
    MEM32(esi + 0x18) = eax;
    MEM32(esi + 0x14) = eax;
    MEM8(esi + 0x28) = 2;
    MEM8(esi + 0x29) = 1;
    MEM16(esi + 0x2A) = LO16(eax);
    SET_LO16(ecx, ZX8(MEM8(ebx + 8)));
    MEM16(esi + 0x2C) = LO16(ecx);
    MEM16(esi + 0x2E) = LO16(eax);

loc_00212727: ;
    ecx = MEM32(ebx);
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_0021272F: ;
    POP32(esp, esi);

loc_00212730: ;
    POP32(esp, edi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00212735
 * Original: 0x00212735 - 0x00212847 (274 bytes, 102 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212735(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00212735: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    ebx = MEM32(esi);
    if (TEST_NZ(MEM8(ebx + 4), 2)) goto loc_002127BA; /* jne: not equal / not zero */

loc_00212743: ;
    if (TEST_NZ(MEM8(esi + 0xA2), 1)) goto loc_002127BA; /* jne: not equal / not zero */

loc_0021274C: ;
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x10);
    if (CMP_L(MEM32(edi + 4), 0)) goto loc_002127B2; /* jl: less (signed <) */

loc_00212757: ;
    MEM32(edi + 8) = MEM32(edi + 8) & 0;
    MEM8(edi) = 0x18;
    MEM8(edi + 1) = 5;
    eax = MEM32(esi + 0xC);
    MEM32(edi + 0x10) = eax;
    MEM32(edi + 0x14) = 4;
    ecx = MEM32(ebx);
    PUSH32(esp, edi);
    _fs0 = (uint32_t)(MEM32(edi + 8)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212777: ;
    eax = MEM32(esi + 0xC);
    MEM32(esi + 0x62) = eax;
    eax = esi + 0x32;
    MEM8(esi + 0x52) = 0x28;
    MEM8(esi + 0x53) = 0x41;
    MEM32(esi + 0x5A) = 0x212698;
    MEM32(esi + 0x5E) = esi;
    MEM32(esi + 0x6A) = eax;
    eax = ZX8(MEM8(ebx + 0xC));
    MEM8(esi + 0x70) = MEM8(esi + 0x70) & 0;
    MEM32(esi + 0x66) = eax;
    MEM8(esi + 0x6E) = 2;
    MEM8(esi + 0x6F) = 1;
    ecx = MEM32(ebx);
    PUSH32(esp, edi);
    _fs1 = (uint32_t)(MEM8(esi + 0x70)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002127B0: ;
    goto loc_002127B9;

loc_002127B2: ;
    ecx = MEM32(ebx);
    PUSH32(esp, 0); sub_002142E4(); /* call 0x002142E4 */

loc_002127B9: ;
    POP32(esp, edi);

loc_002127BA: ;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

    ecx = ecx + 0xFFFFFFFEu;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    esi = eax + 0x34;
    eax = ecx;
    ecx = ecx >> 2;
    edi = edx;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    ecx = eax;
    ecx = ecx & 3;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx);
    esi += ecx; edi += ecx; ecx = 0; /* rep movsb */
    /* test MEM8(edx), 0x3F - flags set for next jcc */
    POP32(esp, edi);
    POP32(esp, esi);
    if (TEST_NZ(MEM8(edx), 0x3F)) goto loc_002127FB; /* jne: not equal / not zero */

loc_002127EB: ;
    eax = 0; /* xor self */

loc_002127ED: ;
    if (CMP_NE(MEM8(edx + eax + 2), 0)) goto loc_002127FB; /* jne: not equal / not zero */

loc_002127F4: ;
    eax++;
    if (CMP_LE(eax, 7)) goto loc_002127ED; /* jle: less or equal (signed <=) */

loc_002127FA: ;
    esp += 4; return; /* ret */

loc_002127FB: ;
    g_seh_ebp = ebp; sub_00190676(); return; /* tail jmp 0x00190676 */

    eax = ecx;
    ecx = MEM32(eax + 0x66);
    ecx--;
    PUSH32(esp, esi);
    ecx--;
    PUSH32(esp, edi);
    esi = eax + 0x34;
    edi = eax + 0x14;
    eax = ecx;
    ecx = ecx >> 2;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    ecx = eax;
    ecx = ecx & 3;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx);
    esi += ecx; edi += ecx; ecx = 0; /* rep movsb */
    POP32(esp, edi);
    POP32(esp, esi);
    g_seh_ebp = ebp; sub_00190676(); return; /* tail jmp 0x00190676 */

    edx = MEM32(ecx + 0x32);
    eax = ecx + 0x14;
    MEM32(eax) = edx;
    edx = MEM32(ecx + 0x36);
    MEM32(eax + 4) = edx;
    edx = MEM32(0x21113C);
    if (TEST_Z(edx, edx)) goto loc_00212846; /* je: equal / zero */

loc_0021283C: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    PUSH32(esp, ecx);
    _fs2 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(edx + 0xC); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212841: ;
    g_seh_ebp = ebp; sub_00190676(); return; /* tail jmp 0x00190676 */

loc_00212846: ;
    esp += 4; return; /* ret */

}

/**
 * sub_00212847
 * Original: 0x00212847 - 0x00212874 (45 bytes, 20 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212847_gen(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00212847: ;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    PUSH32(esp, MEM32(ecx + 4));
    esi = edx;
    edi = MEM32(esi + 0xC);
    PUSH32(esp, 0); sub_00214BD9(); /* call 0x00214BD9 */

loc_00212856: ;
    /* test edi, edi - flags set for next jcc */
    MEM32(esi) = eax;
    if (TEST_Z(edi, edi)) goto loc_00212871; /* je: equal / zero */

loc_0021285C: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    PUSH32(esp, 0);
    PUSH32(esp, edi);
    { uint32_t _icall_t = MEM32(0x21844C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212867: ;
    ecx = edi;
    POP32(esp, edi);
    POP32(esp, esi);
    g_seh_ebp = ebp; RECOMP_ITAIL(MEM32(0x21840C)); return; /* indirect tail jmp */

loc_00212871: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_00212874
 * Original: 0x00212874 - 0x002128DA (102 bytes, 31 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212874(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00212874: ;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x10);
    eax = MEM32(edi + 8);
    /* test MEM8(eax + 0xA2), 1 - flags set for next jcc */
    ecx = MEM32(eax);
    if (TEST_NZ(MEM8(eax + 0xA2), 1)) goto loc_002128C1; /* jne: not equal / not zero */

loc_00212888: ;
    if (TEST_NZ(MEM8(ecx + 4), 2)) goto loc_002128C1; /* jne: not equal / not zero */

loc_0021288E: ;
    esi = MEM32(esp + 0xC);
    if (CMP_L(MEM32(esi + 4), 0)) goto loc_002128B8; /* jl: less (signed <) */

loc_00212898: ;
    MEM32(esi + 8) = MEM32(esi + 8) & 0;
    MEM8(esi) = 0x18;
    MEM8(esi + 1) = 5;
    eax = MEM32(eax + 0x10);
    MEM32(esi + 0x10) = eax;
    MEM32(esi + 0x14) = 4;
    ecx = MEM32(ecx);
    PUSH32(esp, esi);
    _fs0 = (uint32_t)(MEM32(esi + 8)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002128B8: ;
    MEM32(esi + 4) = 0xC0000004u;
    goto loc_002128CC;

loc_002128C1: ;
    esi = MEM32(esp + 0xC);
    MEM32(esi + 4) = 0x80000700u;

loc_002128CC: ;
    edx = edi;
    ecx = esi;
    PUSH32(esp, 0); sub_00212847(); /* call 0x00212847 */

loc_002128D5: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002128DA
 * Original: 0x002128DA - 0x00212914 (58 bytes, 17 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002128DA(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_002128DA: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    PUSH32(esp, 0x40AB70);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002128E6: ;
    esi = MEM32(esp + 0xC);
    ecx = MEM32(esi);
    MEM8(esi + 0xB) = MEM8(esi + 0xB) & 0;
    PUSH32(esp, 1);
    MEM8(esi + 0xA) = 1;
    MEM8(esi + 0xC) = 8;
    MEM8(esi + 0xD) = 1;
    _fs0 = (uint32_t)(MEM8(esi + 0xB)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214BCF(); /* call 0x00214BCF */

loc_00212903: ;
    ecx = MEM32(esi);
    PUSH32(esp, 0);
    PUSH32(esp, 0); sub_002144C2(); /* call 0x002144C2 */

loc_0021290C: ;
    MEM8(esi + 4) = MEM8(esi + 4) | 8;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00212914
 * Original: 0x00212914 - 0x00212932 (30 bytes, 11 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212914_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00212914: ;
    edx = ecx + 0xA2;
    SET_LO8(eax, MEM8(edx));
    if (TEST_NZ(LO8(eax), 4)) goto loc_00212931; /* jne: not equal / not zero */

loc_00212920: ;
    PUSH32(esp, ecx);
    ecx = ecx + 0x82;
    SET_LO8(eax, LO8(eax) | 4);
    PUSH32(esp, ecx);
    MEM8(edx) = LO8(eax);
    _fs0 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002125E7(); /* call 0x002125E7 */

loc_00212931: ;
    esp += 4; return; /* ret */

}

/**
 * sub_00212932
 * Original: 0x00212932 - 0x002129B6 (132 bytes, 38 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212932(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00212932: ;
    edx = MEM32(esp + 8);
    ecx = MEM32(edx + 8);
    eax = MEM32(ecx);
    /* test MEM8(ecx + 0xA2), 1 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(ecx + 0xA2)); /* flag operand kept for a later jcc */
    ecx = MEM32(esp + 4);
    if (TEST_NZ(LO8(_fs0), 1)) goto loc_0021294E; /* jne: not equal / not zero */

loc_00212948: ;
    if (TEST_Z(MEM8(eax + 4), 2)) goto loc_00212955; /* je: equal / zero */

loc_0021294E: ;
    _fs1 = (uint32_t)(MEM8(eax + 4)); /* flag operand kept for a later jcc */
    MEM32(ecx + 4) = 0x80000700u;

loc_00212955: ;
    if (CMP_NE(MEM32(ecx + 4), 0xC0000004u)) goto loc_002129AE; /* jne: not equal / not zero */

loc_0021295E: ;
    if (CMP_NE(MEM8(ecx + 1), 0x41)) goto loc_002129AE; /* jne: not equal / not zero */

loc_00212964: ;
    MEM32(ecx + 0xC) = edx;
    edx = 0; /* xor self */
    PUSH32(esp, esi);
    MEM8(ecx) = 0x30;
    MEM8(ecx + 1) = 0x40;
    MEM32(ecx + 8) = 0x212874;
    MEM32(ecx + 0x10) = edx;
    MEM32(ecx + 0x18) = edx;
    MEM32(ecx + 0x14) = edx;
    MEM8(ecx + 0x1C) = LO8(edx);
    MEM8(ecx + 0x1D) = LO8(edx);
    MEM8(ecx + 0x1E) = LO8(edx);
    MEM8(ecx + 0x28) = 2;
    MEM8(ecx + 0x29) = 1;
    MEM16(ecx + 0x2A) = LO16(edx);
    SET_LO16(esi, ZX8(MEM8(eax + 9)));
    MEM16(ecx + 0x2C) = LO16(esi);
    MEM16(ecx + 0x2E) = LO16(edx);
    PUSH32(esp, ecx);
    ecx = MEM32(eax);
    _fs2 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002129AB: ;
    POP32(esp, esi);
    goto loc_002129B3;

loc_002129AE: ;
    PUSH32(esp, 0); sub_00212847(); /* call 0x00212847 */

loc_002129B3: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002129B6
 * Original: 0x002129B6 - 0x00212A80 (202 bytes, 49 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002129B6(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002129B6: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    PUSH32(esp, 0x40AB70);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002129C2: ;
    esi = MEM32(esp + 0xC);
    eax = 0; /* xor self */
    MEM8(0x40AB38) = 0x30;
    MEM8(0x40AB39) = 0x40;
    MEM32(0x40AB40) = 0x2128DA;
    MEM32(0x40AB44) = esi;
    MEM32(0x40AB48) = eax;
    MEM32(0x40AB50) = eax;
    MEM32(0x40AB4C) = eax;
    MEM8(0x40AB54) = LO8(eax);
    MEM8(0x40AB55) = 1;
    MEM8(0x40AB56) = LO8(eax);
    MEM8(0x40AB60) = 0x21;
    MEM8(0x40AB61) = 0xA;
    MEM16(0x40AB62) = LO16(eax);
    SET_LO16(ecx, ZX8(MEM8(esi + 5)));
    MEM16(0x40AB64) = LO16(ecx);
    MEM16(0x40AB66) = LO16(eax);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021247F(); /* call 0x0021247F */

loc_00212A31: ;
    ecx = MEM32(esi);
    PUSH32(esp, 0x40AB38);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212A3D: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

    esi = eax;
    ecx = MEM32(esi + 0xE);
    MEM8(esi + 4) = MEM8(esi + 4) | 2;
    if (TEST_Z(ecx, ecx)) goto loc_00212A75; /* je: equal / zero */

loc_00212A58: ;
    if (CMP_NE(MEM8(esi + 0xA), 1)) goto loc_00212A6B; /* jne: not equal / not zero */

loc_00212A5E: ;
    eax = MEM32(0x21113C);
    if (TEST_Z(eax, eax)) goto loc_00212A6B; /* je: equal / zero */

loc_00212A67: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ecx);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(eax + 8); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212A6B: ;
    ecx = MEM32(esi + 0xE);
    PUSH32(esp, 0); sub_00212914(); /* call 0x00212914 */

loc_00212A73: ;
    goto loc_00212A7C;

loc_00212A75: ;
    ecx = esi;
    PUSH32(esp, 0); sub_002124AB(); /* call 0x002124AB */

loc_00212A7C: ;
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00212A80
 * Original: 0x00212A80 - 0x00212B25 (165 bytes, 53 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212A80_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00212A80: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x14;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = ecx;
    _fs0 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212A90: ;
    ebx = 0; /* xor self */
    /* cmp MEM32(esi), ebx - flags set for next jcc */
    SET_LO8(ecx, LO8(eax));
    _fs1 = (uint32_t)(MEM32(esi)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    MEM8(ebp + -1) = LO8(ecx);
    if (CMP_EQ(_fs1, _fs2)) goto loc_00212AF7; /* je: equal / zero */

loc_00212A9B: ;
    if (CMP_NE(MEM8(esi + 0xA3), 1)) goto loc_00212AB1; /* jne: not equal / not zero */

loc_00212AA4: ;
    eax = MEM32(0x21113C);
    if (CMP_EQ(eax, ebx)) goto loc_00212AB1; /* je: equal / zero */

loc_00212AAD: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(eax + 4); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212AB1: ;
    MEM8(esi + 0xA2) = MEM8(esi + 0xA2) | 1;
    eax = ebp + -12;
    MEM32(ebp + -8) = eax;
    eax = ebp + -12;
    MEM32(ebp + -12) = eax;
    eax = ebp + -20;
    ecx = esi;
    MEM8(ebp + -20) = LO8(ebx);
    MEM8(ebp + -18) = 4;
    MEM32(ebp + -16) = ebx;
    MEM32(esi + 0x9E) = eax;
    _fs5 = (uint32_t)(MEM8(esi + 0xA2)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00212914(); /* call 0x00212914 */

loc_00212ADE: ;
    SET_LO8(ecx, MEM8(ebp + -1));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212AE7: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    eax = ebp + -20;
    PUSH32(esp, eax);
    { uint32_t _icall_t = MEM32(0x218450); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212AF5: ;
    goto loc_00212AFD;

loc_00212AF7: ;
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212AFD: ;
    eax = ZX8(MEM8(esi + 0xA3));
    eax = eax + eax * 2;
    eax = eax * 8 + 0x211208;
    MEM8(eax) = MEM8(eax) + 1;
    eax = MEM32(0x40AB20);
    MEM32(esi + 0xA4) = eax;
    MEM32(0x40AB20) = esi;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00212B25
 * Original: 0x00212B25 - 0x00212C51 (300 bytes, 93 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212B25_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00212B25: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    ebx = ecx;
    PUSH32(esp, edi);
    edi = MEM32(ebx);
    esi = edx;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212B38: ;
    /* test edi, edi - flags set for next jcc */
    MEM8(ebp + -1) = LO8(eax);
    if (TEST_Z(edi, edi)) goto loc_00212C3B; /* je: equal / zero */

loc_00212B43: ;
    if (TEST_NZ(MEM8(edi + 4), 2)) goto loc_00212C3B; /* jne: not equal / not zero */

loc_00212B4D: ;
    if (CMP_NE(MEM8(edi + 0xD), 0)) goto loc_00212B5E; /* jne: not equal / not zero */

loc_00212B53: ;
    MEM32(esi) = 0x32;
    goto loc_00212C41;

loc_00212B5E: ;
    eax = MEM32(esi + 4);
    if (TEST_Z(eax, eax)) goto loc_00212B7E; /* je: equal / zero */

loc_00212B65: ;
    ecx = esi + 0xC;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ecx);
    PUSH32(esp, MEM32(0x2183F4));
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218414); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212B76: ;
    if (CMP_GE(eax & eax, 0)) goto loc_00212B82; /* jge: greater or equal (signed >=) */

loc_00212B7A: ;
    MEM32(esi + 4) = MEM32(esi + 4) & 0;

loc_00212B7E: ;
    MEM32(esi + 0xC) = MEM32(esi + 0xC) & 0;

loc_00212B82: ;
    SET_LO8(eax, MEM8(edi + 0xD));
    if (CMP_AE(LO8(eax), MEM8(esi + 0x41))) goto loc_00212B8D; /* jae: above or equal (unsigned >=) */

loc_00212B8A: ;
    _fs1 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(MEM8(esi + 0x41)); /* flag operand kept for a later jcc */
    MEM8(esi + 0x41) = LO8(eax);

loc_00212B8D: ;
    eax = ZX8(MEM8(edi + 0xA));
    eax = eax + eax * 2;
    /* test MEM8(eax * 8 + 0x21121C), 2 - flags set for next jcc */
    ecx = esi + 0x42;
    if (TEST_NZ(MEM8(eax * 8 + 0x21121C), 2)) goto loc_00212BA4; /* jne: not equal / not zero */

loc_00212BA1: ;
    ecx = esi + 0x40;

loc_00212BA4: ;
    /* cmp MEM32(ebx + 0x10), 0 - flags set for next jcc */
    eax = esi + 0x10;
    _fs3 = (uint32_t)(MEM32(ebx + 0x10)); /* flag operand kept for a later jcc */
    MEM32(esi + 0x1C) = esi;
    MEM32(esi + 0x18) = 0x212932;
    if (CMP_EQ(_fs3, 0)) goto loc_00212BDC; /* je: equal / zero */

loc_00212BB7: ;
    MEM8(eax) = 0x28;
    MEM8(esi + 0x11) = 0x41;
    edx = MEM32(ebx + 0x10);
    MEM8(esi + 0x2D) = MEM8(esi + 0x2D) & 0;
    MEM8(esi + 0x2E) = MEM8(esi + 0x2E) & 0;
    MEM32(esi + 0x28) = ecx;
    ecx = ZX8(MEM8(esi + 0x41));
    MEM32(esi + 0x20) = edx;
    MEM32(esi + 0x24) = ecx;
    MEM8(esi + 0x2C) = 1;
    goto loc_00212C26;

loc_00212BDC: ;
    MEM32(esi + 0x20) = MEM32(esi + 0x20) & 0;
    MEM8(esi + 0x2D) = MEM8(esi + 0x2D) & 0;
    MEM8(esi + 0x2E) = MEM8(esi + 0x2E) & 0;
    MEM32(esi + 0x28) = ecx;
    SET_LO8(ecx, MEM8(esi + 0x41));
    edx = ZX8(LO8(ecx));
    MEM32(esi + 0x24) = edx;
    SET_LO16(edx, ZX8(MEM8(esi + 0x40)));
    SET_LO16(edx, LO16(edx) | 0x200);
    MEM8(eax) = 0x30;
    MEM8(esi + 0x11) = 0x40;
    MEM8(esi + 0x2C) = 1;
    MEM8(esi + 0x38) = 0x21;
    MEM8(esi + 0x39) = 9;
    MEM16(esi + 0x3A) = LO16(edx);
    _fs4 = (uint32_t)(LO16(edx)); /* flag operand kept for a later jcc */
    SET_LO16(edx, ZX8(MEM8(edi + 5)));
    SET_LO16(ecx, ZX8(LO8(ecx)));
    MEM16(esi + 0x3C) = LO16(edx);
    MEM16(esi + 0x3E) = LO16(ecx);

loc_00212C26: ;
    MEM32(esi + 8) = ebx;
    ecx = MEM32(edi);
    PUSH32(esp, eax);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212C31: ;
    PUSH32(esp, eax);
    PUSH32(esp, 0); sub_00214BD9(); /* call 0x00214BD9 */

loc_00212C37: ;
    MEM32(esi) = eax;
    goto loc_00212C41;

loc_00212C3B: ;
    MEM32(esi) = 0x48F;

loc_00212C41: ;
    SET_LO8(ecx, MEM8(ebp + -1));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212C4A: ;
    eax = MEM32(esi);
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00212C51
 * Original: 0x00212C51 - 0x00212D15 (196 bytes, 44 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212C51_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00212C51: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    ecx = MEM32(esi);
    PUSH32(esp, 0); sub_00214CB3(); /* call 0x00214CB3 */

loc_00212C5E: ;
    if (CMP_NE(MEM8(eax + 5), 3)) goto loc_00212CED; /* jne: not equal / not zero */

loc_00212C68: ;
    if (CMP_NE(MEM8(eax + 7), 1)) goto loc_00212CED; /* jne: not equal / not zero */

loc_00212C6E: ;
    ebx = 0; /* xor self */
    MEM8(0x40AB38) = 0x30;
    MEM8(0x40AB39) = 0x40;
    MEM32(0x40AB40) = 0x2129B6;
    MEM32(0x40AB44) = esi;
    MEM32(0x40AB48) = ebx;
    MEM32(0x40AB50) = ebx;
    MEM32(0x40AB4C) = ebx;
    MEM8(0x40AB54) = LO8(ebx);
    MEM8(0x40AB55) = 1;
    MEM8(0x40AB56) = LO8(ebx);
    MEM8(0x40AB60) = 0x21;
    MEM8(0x40AB61) = 0xB;
    MEM16(0x40AB62) = LO16(ebx);
    SET_LO16(eax, ZX8(MEM8(esi + 5)));
    MEM16(0x40AB64) = LO16(eax);
    MEM16(0x40AB66) = LO16(ebx);
    PUSH32(esp, 0); sub_0021247F(); /* call 0x0021247F */

loc_00212CDF: ;
    ecx = MEM32(esi);
    PUSH32(esp, 0x40AB38);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212CEB: ;
    goto loc_00212D10;

loc_00212CED: ;
    ecx = MEM32(esi);
    ebx = 0; /* xor self */
    PUSH32(esp, ebx);
    PUSH32(esp, 0); sub_00214BBE(); /* call 0x00214BBE */

loc_00212CF7: ;
    ecx = MEM32(esi);
    PUSH32(esp, 0x80000400u);
    PUSH32(esp, 0); sub_002144C2(); /* call 0x002144C2 */

loc_00212D03: ;
    MEM8(esi + 4) = MEM8(esi + 4) & 0xFE;
    MEM32(esi) = ebx;
    MEM16(0x40AB1A) = MEM16(0x40AB1A) - 1;

loc_00212D10: ;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00212D15
 * Original: 0x00212D15 - 0x00212DC8 (179 bytes, 58 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212D15(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00212D15: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, 0x40AB70);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212D21: ;
    eax = MEM32(esp + 8);
    ebx = 0; /* xor self */
    if (CMP_GE(MEM32(eax + 4), ebx)) goto loc_00212D3B; /* jge: greater or equal (signed >=) */

loc_00212D2C: ;
    PUSH32(esp, MEM32(esp + 0xC));
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(MEM32(eax + 4)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00212C51(); /* call 0x00212C51 */

loc_00212D36: ;
    goto loc_00212DC4;

loc_00212D3B: ;
    SET_LO8(eax, MEM8(0x40AB28));
    SET_LO8(eax, LO8(eax) - 1);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    MEM8(esi + 0xA) = LO8(eax);
    SET_LO8(eax, MEM8(0x40AB29));
    SET_LO8(ecx, MEM8(esi + 0xA));
    /* cmp LO8(ecx), 3 - flags set for next jcc */
    MEM8(esi + 0xB) = LO8(eax);
    SET_LO8(eax, MEM8(0x40AB2A));
    MEM8(esi + 0xC) = LO8(eax);
    SET_LO8(eax, MEM8(0x40AB2B));
    MEM8(esi + 0xD) = LO8(eax);
    if (CMP_AE(LO8(ecx), 3)) goto loc_00212DA2; /* jae: above or equal (unsigned >=) */

loc_00212D6A: ;
    SET_LO8(eax, MEM8(0x40AB2A));
    if (CMP_B(LO8(eax), 2)) goto loc_00212DA2; /* jb: below (unsigned <) */

loc_00212D73: ;
    if (CMP_A(LO8(eax), 0x20)) goto loc_00212DA2; /* ja: above (unsigned >) */

loc_00212D77: ;
    SET_LO8(eax, MEM8(esi + 0xC));
    if (CMP_A(LO8(eax), MEM8(esi + 6))) goto loc_00212DA2; /* ja: above (unsigned >) */

loc_00212D7F: ;
    if (CMP_EQ(MEM8(esi + 9), LO8(ebx))) goto loc_00212D8C; /* je: equal / zero */

loc_00212D84: ;
    SET_LO8(eax, MEM8(esi + 0xD));
    if (CMP_A(LO8(eax), MEM8(esi + 7))) goto loc_00212DA2; /* ja: above (unsigned >) */

loc_00212D8C: ;
    PUSH32(esp, ecx);
    ecx = MEM32(esi);
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(MEM8(esi + 7)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214BCF(); /* call 0x00214BCF */

loc_00212D94: ;
    ecx = MEM32(esi);
    PUSH32(esp, ebx);
    PUSH32(esp, 0); sub_002144C2(); /* call 0x002144C2 */

loc_00212D9C: ;
    MEM8(esi + 4) = MEM8(esi + 4) | 8;
    goto loc_00212DC3;

loc_00212DA2: ;
    ecx = MEM32(esi);
    PUSH32(esp, ebx);
    _fs4 = (uint32_t)(MEM8(esi + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214BBE(); /* call 0x00214BBE */

loc_00212DAA: ;
    ecx = MEM32(esi);
    PUSH32(esp, 0x80000400u);
    PUSH32(esp, 0); sub_002144C2(); /* call 0x002144C2 */

loc_00212DB6: ;
    MEM8(esi + 4) = MEM8(esi + 4) & 0xFE;
    MEM32(esi) = ebx;
    MEM16(0x40AB1A) = MEM16(0x40AB1A) - 1;

loc_00212DC3: ;
    POP32(esp, esi);

loc_00212DC4: ;
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00212DC8
 * Original: 0x00212DC8 - 0x00213016 (590 bytes, 180 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00212DC8_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00212DC8: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x28;
    eax = MEM32(ebp + 8);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = 0; /* xor self */
    esi = edx;
    MEM8(ebp + -4) = LO8(ecx);
    MEM32(ebp + -12) = edi;
    MEM32(ebp + -16) = edi;
    MEM32(eax) = edi;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212DE8: ;
    SET_LO8(ecx, MEM8(ebp + -4));
    edx = esi;
    MEM8(ebp + -5) = LO8(eax);
    PUSH32(esp, 0); sub_002124CE(); /* call 0x002124CE */

loc_00212DF5: ;
    esi = eax;
    /* cmp esi, edi - flags set for next jcc */
    MEM32(ebp + -20) = esi;
    if (CMP_NE(esi, edi)) goto loc_00212E0A; /* jne: not equal / not zero */

loc_00212DFE: ;
    MEM32(ebp + -12) = 0x48F;
    goto loc_00212FF6;

loc_00212E0A: ;
    if (CMP_EQ(MEM32(esi + 0xE), edi)) goto loc_00212E1B; /* je: equal / zero */

loc_00212E0F: ;
    MEM32(ebp + -12) = 0x20;
    goto loc_00212FF6;

loc_00212E1B: ;
    eax = ZX8(MEM8(ebp + -4));
    ecx = eax + eax * 2;
    ecx = ecx * 8 + 0x211208;
    SET_LO8(eax, MEM8(ecx));
    if (TEST_NZ(LO8(eax), LO8(eax))) goto loc_00212E3B; /* jne: not equal / not zero */

loc_00212E2F: ;
    MEM32(ebp + -12) = 0xE;
    goto loc_00212FF6;

loc_00212E3B: ;
    edx = MEM32(ebp + 0xC);
    SET_LO8(eax, LO8(eax) - 1);
    MEM8(ecx) = LO8(eax);
    PUSH32(esp, ebx);
    ebx = MEM32(0x40AB20);
    eax = MEM32(ebx + 0xA4);
    MEM32(0x40AB20) = eax;
    eax = 0; /* xor self */
    PUSH32(esp, 0x2A);
    POP32(esp, ecx);
    edi = ebx;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    SET_LO8(eax, MEM8(ebp + -4));
    MEM8(ebx + 0xA3) = LO8(eax);
    MEM32(ebx) = esi;
    SET_LO8(eax, MEM8(edx));
    SET_LO8(eax, LO8(eax) << 3);
    SET_LO8(eax, LO8(eax) ^ MEM8(ebx + 0xA2));
    ecx = ebx;
    SET_LO8(eax, LO8(eax) & 8);
    MEM8(ebx + 0xA2) = MEM8(ebx + 0xA2) ^ LO8(eax);
    MEM32(ebp + -24) = ebx;
    MEM32(esi + 0xE) = ebx;
    MEM32(ebp + -16) = 1;
    _fs0 = (uint32_t)(MEM8(ebx + 0xA2)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021253C(); /* call 0x0021253C */

loc_00212E8F: ;
    if (TEST_S(eax, eax)) goto loc_00212FEC; /* jl: less (signed <) */

loc_00212E97: ;
    eax = ZX8(MEM8(esi + 0xA));
    eax = eax + eax * 2;
    eax = MEM32(eax * 8 + 0x21120C);
    ecx = ZX8(MEM8(eax));
    esi = MEM32(eax + 1);
    eax = ecx;
    ecx = ecx >> 2;
    edx = ebx + 0x34;
    edi = edx;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    ecx = eax;
    ecx = ecx & 3;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx);
    esi += ecx; edi += ecx; ecx = 0; /* rep movsb */
    PUSH32(esp, 7);
    POP32(esp, ecx);
    MEM32(ebp + -36) = MEM32(ebp + -36) & 0;
    esi = edx;
    edi = ebx + 0x14;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    MEM16(edi) = MEM16(esi); esi += 2; edi += 2; /* movsw */
    esi = MEM32(ebp + -20);
    eax = ebp + -32;
    MEM32(ebp + -28) = eax;
    eax = ebp + -32;
    MEM32(ebp + -32) = eax;
    eax = ZX8(MEM8(esi + 0xC));
    MEM32(ebx + 0x62) = MEM32(ebx + 0x62) & 0;
    MEM8(ebx + 0x70) = MEM8(ebx + 0x70) & 0;
    ecx = ebp + -40;
    MEM32(ebx + 0x5E) = ecx;
    ecx = ebx + 0x32;
    edi = ebx + 0x52;
    MEM8(edi) = 0x30;
    MEM8(ebx + 0x53) = 0x40;
    MEM32(ebx + 0x5A) = 0x214B96;
    MEM32(ebx + 0x6A) = ecx;
    MEM32(ebx + 0x66) = eax;
    MEM8(ebx + 0x6E) = 2;
    MEM8(ebx + 0x6F) = 1;
    MEM8(ebx + 0x7A) = 0xA1;
    MEM8(ebx + 0x7B) = 1;
    MEM16(ebx + 0x7C) = 0x100;
    SET_LO16(ecx, ZX8(MEM8(esi + 5)));
    MEM16(ebx + 0x7E) = LO16(ecx);
    MEM16(ebx + 0x80) = LO16(eax);
    ecx = MEM32(esi);
    PUSH32(esp, edi);
    MEM8(ebp + -40) = 1;
    MEM8(ebp + -38) = 4;
    _fs2 = (uint32_t)(MEM8(ebx + 0x70)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212F3F: ;
    SET_LO8(ecx, MEM8(ebp + -5));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212F48: ;
    eax = 0; /* xor self */
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    PUSH32(esp, eax);
    PUSH32(esp, eax);
    PUSH32(esp, eax);
    eax = ebp + -40;
    PUSH32(esp, eax);
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218450); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212F58: ;
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212F5E: ;
    /* cmp MEM32(ebx), 0 - flags set for next jcc */
    _fs4 = (uint32_t)(MEM32(ebx)); /* flag operand kept for a later jcc */
    MEM8(ebp + -5) = LO8(eax);
    if (CMP_EQ(_fs4, 0)) goto loc_00212FE3; /* je: equal / zero */

loc_00212F66: ;
    if (TEST_NZ(MEM8(esi + 4), 2)) goto loc_00212FE3; /* jne: not equal / not zero */

loc_00212F6C: ;
    if (CMP_L(MEM32(ebx + 0x56), 0)) goto loc_00212F82; /* jl: less (signed <) */

loc_00212F72: ;
    eax = ZX8(MEM8(esi + 0xA));
    eax = eax + eax * 2;
    ecx = ebx;
    _fs5 = (uint32_t)(MEM32(ebx + 0x56)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(eax * 8 + 0x211218); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212F82: ;
    if (CMP_NE(MEM8(ebx + 0xA3), 1)) goto loc_00212F97; /* jne: not equal / not zero */

loc_00212F8B: ;
    eax = MEM32(0x21113C);
    if (TEST_Z(eax, eax)) goto loc_00212F97; /* je: equal / zero */

loc_00212F94: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    _fs6 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(eax); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212F97: ;
    eax = MEM32(ebx + 0xC);
    MEM32(ebx + 0x62) = eax;
    eax = ebx + 0x32;
    MEM8(edi) = 0x28;
    MEM8(ebx + 0x53) = 0x41;
    MEM32(ebx + 0x5A) = 0x212698;
    MEM32(ebx + 0x5E) = ebx;
    MEM32(ebx + 0x6A) = eax;
    eax = ZX8(MEM8(esi + 0xC));
    MEM8(ebx + 0x70) = MEM8(ebx + 0x70) & 0;
    /* test MEM8(ebx + 0xA2), 8 - flags set for next jcc */
    _fs7 = (uint32_t)(MEM8(ebx + 0xA2)); /* flag operand kept for a later jcc */
    MEM32(ebx + 0x66) = eax;
    MEM8(ebx + 0x6E) = 2;
    MEM8(ebx + 0x6F) = 1;
    if (TEST_Z(LO8(_fs7), 8)) goto loc_00212FD8; /* je: equal / zero */

loc_00212FD0: ;
    ecx = MEM32(esi);
    PUSH32(esp, edi);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00212FD8: ;
    eax = MEM32(ebp + 8);
    MEM32(ebp + -16) = MEM32(ebp + -16) & 0;
    MEM32(eax) = ebx;
    goto loc_00212FF5;

loc_00212FE3: ;
    MEM32(ebp + -12) = 0x48F;
    goto loc_00212FF5;

loc_00212FEC: ;
    PUSH32(esp, eax);
    _fs8 = (uint32_t)(MEM32(ebp + -16)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214BD9(); /* call 0x00214BD9 */

loc_00212FF2: ;
    MEM32(ebp + -12) = eax;

loc_00212FF5: ;
    POP32(esp, ebx);

loc_00212FF6: ;
    SET_LO8(ecx, MEM8(ebp + -5));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00212FFF: ;
    /* cmp MEM32(ebp + -16), 0 - flags set for next jcc */
    POP32(esp, edi);
    POP32(esp, esi);
    if (CMP_EQ(MEM32(ebp + -16), 0)) goto loc_0021300F; /* je: equal / zero */

loc_00213007: ;
    ecx = MEM32(ebp + -24);
    _fs9 = (uint32_t)(MEM32(ebp + -16)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00212A80(); /* call 0x00212A80 */

loc_0021300F: ;
    eax = MEM32(ebp + -12);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 12; return; /* ret 8 */

}

/**
 * sub_0021316B
 * Original: 0x0021316B - 0x002131C5 (90 bytes, 35 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021316B_gen(void)
{

loc_0021316B: ;
    eax = MEM32(esp + 4);
    PUSH32(esp, edi);
    edx = ecx;
    MEM8(edx + 0xA0) = MEM8(edx + 0xA0) & 0;
    MEM8(edx + 0xA1) = MEM8(edx + 0xA1) & 0;
    MEM32(edx + 0x98) = eax;
    eax = MEM32(esp + 0xC);
    MEM32(edx + 0x9C) = eax;
    eax = 0; /* xor self */
    PUSH32(esp, 0xC);
    POP32(esp, ecx);
    edi = edx;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    MEM16(edi) = LO16(eax); edi += 2; /* stosw */
    eax = 0; /* xor self */
    PUSH32(esp, 0xC);
    POP32(esp, ecx);
    edi = edx + 0x32;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    MEM16(edi) = LO16(eax); edi += 2; /* stosw */
    eax = 0; /* xor self */
    PUSH32(esp, 0xC);
    POP32(esp, ecx);
    edi = edx + 0x64;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    MEM16(edi) = LO16(eax); edi += 2; /* stosw */
    eax = 0; /* xor self */
    edi = edx + 0xA4;
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    eax = edx;
    POP32(esp, edi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002131C5
 * Original: 0x002131C5 - 0x00213215 (80 bytes, 20 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002131C5_gen(void)
{

loc_002131C5: ;
    edx = ZX8(MEM8(ecx + 0x79));
    eax = MEM32(ecx + 0xE0);
    edx = edx << 5;
    PUSH32(esp, esi);
    esi = eax + edx + 1;
    SET_LO8(eax, MEM8(esi));
    MEM8(ecx + 0x79) = LO8(eax);
    MEM8(esi) = 0x80;
    eax = MEM32(ecx + 0xE0);
    MEM8(eax + edx + 2) = 0x80;
    eax = MEM32(ecx + 0xE0);
    MEM8(eax + edx + 3) = 0x80;
    eax = MEM32(ecx + 0xE0);
    MEM32(eax + edx + 0x1C) = MEM32(eax + edx + 0x1C) & 0;
    eax = MEM32(ecx + 0xE0);
    MEM8(eax + edx + 7) = MEM8(eax + edx + 7) | 0xFF;
    eax = MEM32(ecx + 0xE0);
    eax = eax + edx;
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_00213215
 * Original: 0x00213215 - 0x00213229 (20 bytes, 8 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213215_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00213215: ;
    eax = MEM32(esp + 4);
    ecx = MEM32(eax + 8);
    if (TEST_Z(ecx, ecx)) goto loc_00213226; /* je: equal / zero */

loc_00213220: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(eax + 0xC));
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = ecx; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213226: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00213229
 * Original: 0x00213229 - 0x00213272 (73 bytes, 26 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213229_gen(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00213229: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x10;
    eax = ZX8(MEM8(ebp + 0xC));
    MEM32(ebp + -16) = MEM32(ebp + -16) & 0;
    MEM32(ebp + -8) = MEM32(ebp + -8) & 0;
    MEM32(ebp + -12) = 9;
    MEM32(ebp + -4) = 0xD;
    ecx = MEM32(ebp + eax * 4 + -16);
    eax = ZX16(MEM16(ebp + 8));
    eax = eax + ecx;
    eax = (uint32_t)((int32_t)eax * (int32_t)0x38);
    PUSH32(esp, esi);
    PUSH32(esp, 6);
    edx = 0; /* xor self */
    POP32(esp, esi);
    { uint64_t _dividend = ((uint64_t)edx << 32) | eax;
      eax = (uint32_t)(_dividend / (uint32_t)esi);
      edx = (uint32_t)(_dividend % (uint32_t)esi); }
    /* test ecx, ecx - flags set for next jcc */
    POP32(esp, esi);
    if (TEST_NZ(ecx, ecx)) goto loc_00213265; /* jne: not equal / not zero */

loc_00213263: ;
    eax = 0; /* xor self */

loc_00213265: ;
    if (CMP_EQ(MEM8(ebp + 0x10), 0)) goto loc_0021326E; /* je: equal / zero */

loc_0021326B: ;
    eax = eax << 3;

loc_0021326E: ;
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 16; return; /* ret 12 */

}

/**
 * sub_00213272
 * Original: 0x00213272 - 0x002132A7 (53 bytes, 22 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213272_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00213272: ;
    PUSH32(esp, esi);
    eax = 0x2110A4;
    esi = 0x2110B4;
    /* cmp eax, esi - flags set for next jcc */
    ecx = eax;
    if (CMP_AE(eax, esi)) goto loc_0021329D; /* jae: above or equal (unsigned >=) */

loc_00213283: ;
    edx = MEM32(esp + 8);

loc_00213287: ;
    eax = MEM32(ecx);
    if (TEST_Z(eax, eax)) goto loc_00213296; /* je: equal / zero */

loc_0021328D: ;
    if (CMP_NE(HI8(edx), MEM8(eax + 1))) goto loc_00213296; /* jne: not equal / not zero */

loc_00213292: ;
    if (CMP_EQ(LO8(edx), MEM8(eax))) goto loc_002132A3; /* je: equal / zero */

loc_00213296: ;
    ecx = ecx + 4;
    if (CMP_B(ecx, esi)) goto loc_00213287; /* jb: below (unsigned <) */

loc_0021329D: ;
    eax = 0; /* xor self */

loc_0021329F: ;
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

loc_002132A3: ;
    eax = MEM32(ecx);
    goto loc_0021329F;

}

/**
 * sub_002132A7
 * Original: 0x002132A7 - 0x002132C7 (32 bytes, 13 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002132A7_gen(void)
{
    uint32_t ebp = g_seh_ebp;

loc_002132A7: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    SET_LO8(eax, MEM8(ebp + 0xB));
    MEM8(ebp + -4) = LO8(eax);
    SET_LO8(eax, MEM8(ebp + 0xA));
    MEM8(ebp + -3) = LO8(eax);
    eax = MEM32(ebp + 8);
    MEM8(ebp + -2) = HI8(eax);
    MEM8(ebp + -1) = LO8(eax);
    eax = MEM32(ebp + -4);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002132C7
 * Original: 0x002132C7 - 0x00213321 (90 bytes, 33 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002132C7_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002132C7: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(ebp + 8);
    esi = MEM32(edi + 0x18);
    ebx = 0x103;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002132DE: ;
    /* test MEM8(esi + 0xC), 6 - flags set for next jcc */
    ecx = MEM32(ebp + 0xC);
    _fs0 = (uint32_t)(MEM8(esi + 0xC)); /* flag operand kept for a later jcc */
    MEM8(ebp + 0xB) = LO8(eax);
    if (TEST_Z(LO8(_fs0), 6)) goto loc_002132FE; /* je: equal / zero */

loc_002132EA: ;
    eax = 0xC000009Du;
    SET_LO8(edx, 0); /* xor self */
    ebx = eax;
    MEM32(ecx + 0x10) = eax;
    _fs1 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218484); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002132FC: ;
    goto loc_0021330F;

loc_002132FE: ;
    eax = MEM32(ecx + 0x5C);
    MEM8(eax + 3) = MEM8(eax + 3) | 1;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    PUSH32(esp, ecx);
    PUSH32(esp, edi);
    _fs2 = (uint32_t)(MEM8(eax + 3)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218480); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021330F: ;
    SET_LO8(ecx, MEM8(ebp + 0xB));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213318: ;
    POP32(esp, edi);
    POP32(esp, esi);
    eax = ebx;
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00213321
 * Original: 0x00213321 - 0x00213361 (64 bytes, 21 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213321_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00213321: ;
    eax = MEM32(esp + 8);
    PUSH32(esp, esi);
    esi = MEM32(esp + 8);
    ecx = MEM32(esi + 0x10);
    MEM32(ecx + 0x10) = eax;
    ecx = 0xC0000000u;
    eax = eax & ecx;
    /* cmp eax, ecx - flags set for next jcc */
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    eax = MEM32(esi + 0x10);
    if (CMP_NE(_fs0, _fs1)) goto loc_00213344; /* jne: not equal / not zero */

loc_0021333E: ;
    MEM32(eax + 0x14) = MEM32(eax + 0x14) & 0;
    goto loc_0021334A;

loc_00213344: ;
    ecx = MEM32(esi + 0x2C);
    _fs2 = (uint32_t)(MEM32(eax + 0x14)); /* flag operand kept for a later jcc */
    MEM32(eax + 0x14) = ecx;

loc_0021334A: ;
    ecx = MEM32(esi + 0x10);
    SET_LO8(edx, 0); /* xor self */
    _fs3 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218484); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213355: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(esi));
    { uint32_t _icall_t = MEM32(0x218488); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021335D: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00213361
 * Original: 0x00213361 - 0x0021337D (28 bytes, 10 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213361_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00213361: ;
    eax = MEM32(0x407B0C);
    if (CMP_EQ(eax, 0x407B0C)) goto loc_0021337C; /* je: equal / zero */

loc_0021336D: ;
    eax = MEM32(eax + 8);
    eax = MEM32(eax + 0x14);
    eax = MEM32(eax + 0x18);
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(eax + 0x30); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021337C: ;
    esp += 4; return; /* ret */

}

/**
 * sub_0021337D
 * Original: 0x0021337D - 0x002133A4 (39 bytes, 18 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021337D_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021337D: ;
    eax = ecx;
    edx = 0; /* xor self */
    if (CMP_BE(MEM32(eax + 4), edx)) goto loc_002133A3; /* jbe: below or equal (unsigned <=) */

loc_00213386: ;
    _fs0 = (uint32_t)(MEM32(eax + 4)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    PUSH32(esp, edi);

loc_00213388: ;
    edi = MEM32(eax);
    edi = edi + edx;
    PUSH32(esp, 8);
    POP32(esp, ecx);
    esi = 0x21831C;
    edx = edx + 0x1000;
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    if (CMP_B(edx, MEM32(eax + 4))) goto loc_00213388; /* jb: below (unsigned <) */

loc_002133A1: ;
    POP32(esp, edi);
    POP32(esp, esi);

loc_002133A3: ;
    esp += 4; return; /* ret */

}

/**
 * sub_002133A4
 * Original: 0x002133A4 - 0x002133BE (26 bytes, 11 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002133A4_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_002133A4: ;
    eax = MEM32(esp + 4);
    if (CMP_BE(eax, 1)) goto loc_002133B9; /* jbe: below or equal (unsigned <=) */

loc_002133AD: ;
    ecx = eax + -1;
    if (TEST_NZ(eax, ecx)) goto loc_002133B9; /* jne: not equal / not zero */

loc_002133B4: ;
    eax = 0; /* xor self */
    eax++;
    goto loc_002133BB;

loc_002133B9: ;
    eax = 0; /* xor self */

loc_002133BB: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002133BE
 * Original: 0x002133BE - 0x002133D4 (22 bytes, 10 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002133BE_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_002133BE: ;
    ecx = 0; /* xor self */
    SET_LO8(eax, 0); /* xor self */
    ecx++;

loc_002133C3: ;
    if (TEST_NZ(MEM32(esp + 4), ecx)) goto loc_002133D1; /* jne: not equal / not zero */

loc_002133C9: ;
    SET_LO8(eax, LO8(eax) + 1);
    ecx = ecx << 1;
    if (CMP_B(LO8(eax), 0x20)) goto loc_002133C3; /* jb: below (unsigned <) */

loc_002133D1: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002133D4
 * Original: 0x002133D4 - 0x002135BA (486 bytes, 139 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002133D4_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002133D4: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x14;
    edx = MEM32(ebp + 0xC);
    PUSH32(esp, ebx);
    ebx = MEM32(ebp + 8);
    ecx = MEM32(ebx + 0x10);
    eax = MEM32(ecx + 0x5C);
    PUSH32(esp, esi);
    MEM32(ebp + -12) = eax;
    eax = 0xC0000000u;
    esi = edx;
    PUSH32(esp, edi);
    edi = MEM32(ebx + 0x28);
    esi = esi & eax;
    /* cmp esi, eax - flags set for next jcc */
    MEM32(ebp + -8) = edi;
    MEM32(ebp + -4) = ecx;
    if (CMP_NE(esi, eax)) goto loc_00213411; /* jne: not equal / not zero */

loc_00213402: ;
    MEM32(ecx + 0x14) = MEM32(ecx + 0x14) & 0;
    eax = MEM32(ebx + 0x10);
    MEM32(eax + 0x10) = edx;
    goto loc_00213586;

loc_00213411: ;
    SET_LO16(eax, MEM16(edi + 6));
    PUSH32(esp, MEM32(edi));
    MEM8(ebp + 0xA) = HI8(eax);
    MEM8(ebp + 0xB) = LO8(eax);
    SET_LO16(eax, MEM16(edi + 4));
    ecx = ZX16(MEM16(ebp + 0xA));
    MEM8(ebp + 0xE) = HI8(eax);
    MEM8(ebp + 0xF) = LO8(eax);
    esi = ZX16(MEM16(ebp + 0xE));
    esi = (uint32_t)((int32_t)esi * (int32_t)ecx);
    PUSH32(esp, 0); sub_002132A7(); /* call 0x002132A7 */

loc_00213437: ;
    ecx = ZX16(MEM16(ebp + 0xA));
    eax++;
    MEM32(ebp + 0xC) = eax;
    { uint64_t _r = (uint64_t)eax * (uint64_t)ecx;
      eax = (uint32_t)_r; edx = (uint32_t)(_r >> 32); }
    /* test esi, esi - flags set for next jcc */
    MEM32(ebp + -20) = eax;
    MEM32(ebp + -16) = edx;
    if (TEST_NZ(esi, esi)) goto loc_00213450; /* jne: not equal / not zero */

loc_0021344B: ;
    _fs0 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    esi = 0x2000;

loc_00213450: ;
    PUSH32(esp, ecx);
    PUSH32(esp, 0); sub_002133A4(); /* call 0x002133A4 */

loc_00213456: ;
    if (TEST_Z(eax, eax)) goto loc_002135A7; /* je: equal / zero */

loc_0021345E: ;
    edx = ZX16(MEM16(ebp + 0xA));
    if (CMP_A(edx, 0x1000)) goto loc_002135A7; /* ja: above (unsigned >) */

loc_0021346E: ;
    if (CMP_A(esi, 0x4000)) goto loc_002135A7; /* ja: above (unsigned >) */

loc_0021347A: ;
    if (TEST_NZ(LO16(esi), 0xFFF)) goto loc_002135A7; /* jne: not equal / not zero */

loc_00213485: ;
    ecx = 0; /* xor self */
    if (CMP_EQ(MEM32(ebp + 0xC), ecx)) goto loc_002135A7; /* je: equal / zero */

loc_00213490: ;
    eax = MEM32(ebp + -16);
    if (CMP_B(eax, ecx)) goto loc_002135A7; /* jb: below (unsigned <) */

loc_0021349B: ;
    if (CMP_A(eax, ecx)) goto loc_002134A6; /* ja: above (unsigned >) */

loc_0021349D: ;
    if (CMP_B(MEM32(ebp + -20), esi)) goto loc_002135A7; /* jb: below (unsigned <) */

loc_002134A6: ;
    if (CMP_A(eax, 1)) goto loc_002135A7; /* ja: above (unsigned >) */

loc_002134AF: ;
    if (CMP_B(eax, 1)) goto loc_002134BB; /* jb: below (unsigned <) */

loc_002134B1: ;
    if (CMP_A(MEM32(ebp + -20), 0)) goto loc_002135A7; /* ja: above (unsigned >) */

loc_002134BB: ;
    ecx = MEM32(ebp + -20);
    PUSH32(esp, edx);
    MEM32(ebx + 0x160) = ecx;
    MEM32(ebx + 0x164) = eax;
    MEM32(ebx + 0x168) = esi;
    _fs1 = (uint32_t)(MEM32(ebp + -20)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002133BE(); /* call 0x002133BE */

loc_002134D6: ;
    eax = ZX8(LO8(eax));
    MEM32(ebx + 0x158) = eax;
    eax = 0; /* xor self */
    PUSH32(esp, eax);
    PUSH32(esp, esi);
    PUSH32(esp, MEM32(ebp + -16));
    MEM32(ebx + 0x148) = 0xC;
    PUSH32(esp, MEM32(ebp + -20));
    edi = ebx + 0x140;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_001B92B0(); /* call 0x001B92B0 */

loc_002134FE: ;
    MEM32(edi) = eax;
    eax = MEM32(ebp + -12);
    esi = esi >> 0xC;
    MEM32(edi + 4) = edx;
    MEM32(ebx + 0x14C) = 1;
    MEM32(ebx + 0x150) = esi;
    MEM32(ebx + 0x154) = 0x1000;
    eax = MEM32(eax + 0x10);
    if (CMP_EQ(eax, 0x70000)) goto loc_00213565; /* je: equal / zero */

loc_0021352D: ;
    if (CMP_NE(eax, 0x74004)) goto loc_00213583; /* jne: not equal / not zero */

loc_00213534: ;
    eax = MEM32(ebp + -4);
    edx = MEM32(eax + 0x30);
    eax = 0; /* xor self */
    PUSH32(esp, 8);
    POP32(esp, ecx);
    edi = edx;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    eax = MEM32(ebx + 0x160);
    MEM32(edx + 8) = eax;
    eax = MEM32(ebx + 0x164);
    MEM32(edx + 0xC) = eax;
    MEM8(edx + 0x1A) = 1;
    eax = MEM32(ebx + 0x10);
    MEM32(eax + 0x14) = 0x20;
    goto loc_0021357C;

loc_00213565: ;
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = MEM32(ebp + -4);
    PUSH32(esp, 6);
    esi = edi;
    edi = MEM32(eax + 0x30);
    POP32(esp, ecx);
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    eax = MEM32(ebx + 0x10);
    MEM32(eax + 0x14) = 0x18;

loc_0021357C: ;
    eax = MEM32(ebx + 0x10);
    MEM32(eax + 0x10) = MEM32(eax + 0x10) & 0;

loc_00213583: ;
    edi = MEM32(ebp + -8);

loc_00213586: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    _fs4 = (uint32_t)(MEM32(eax + 0x10)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21847C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021358D: ;
    ecx = MEM32(ebx + 0x10);
    SET_LO8(edx, 0); /* xor self */
    _fs5 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218484); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213598: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(ebx));
    { uint32_t _icall_t = MEM32(0x218488); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002135A0: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 12; return; /* ret 8 */

loc_002135A7: ;
    eax = MEM32(ebp + -4);
    MEM32(eax + 0x14) = MEM32(eax + 0x14) & 0;
    eax = MEM32(ebx + 0x10);
    MEM32(eax + 0x10) = 0xC000014Fu;
    goto loc_00213586;

}

/**
 * sub_002135BA
 * Original: 0x002135BA - 0x0021363B (129 bytes, 48 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002135BA_gen(void)
{
    uint32_t ebp = g_seh_ebp;

loc_002135BA: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    eax = MEM32(edx + 0x5C);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = ecx;
    PUSH32(esp, edi);
    edi = MEM32(eax + 8);
    MEM8(esi + 0x4F) = 0x2F;
    ecx = MEM32(esi + 0x158);
    eax = MEM32(edi);
    edx = MEM32(edi + 4);
    PUSH32(esp, 0); sub_001B9320(); /* call 0x001B9320 */

loc_002135DD: ;
    ecx = MEM32(esi + 0x158);
    ebx = MEM32(edi + 8);
    edx = eax;
    eax = 0; /* xor self */
    MEM32(esi + 0x28) = eax;
    MEM32(esi + 0x2C) = eax;
    MEM32(esi + 0x30) = 0x213321;
    ebx = ebx >> LO8(ecx);
    SET_LO16(ecx, MEM16(edi + 0xA));
    SET_LO16(ecx, (uint32_t)((int32_t)LO16(ecx) * (int32_t)0x64));
    MEM16(esi + 0x34) = LO16(ecx);
    ecx = esi + 0x4F;
    MEM8(esi + 0x37) = LO8(eax);
    MEM8(esi + 0x36) = 2;
    edi = ecx;
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    PUSH32(esp, edx);
    MEM8(ecx) = 0x2F;
    PUSH32(esp, 0); sub_002132A7(); /* call 0x002132A7 */

loc_0021361E: ;
    MEM32(esi + 0x51) = eax;
    MEM8(ebp + -4) = HI8(ebx);
    MEM8(ebp + -3) = LO8(ebx);
    SET_LO16(eax, MEM16(ebp + -4));
    ecx = esi;
    MEM16(esi + 0x56) = LO16(eax);
    PUSH32(esp, 0); sub_002157C2(); /* call 0x002157C2 */

loc_00213636: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_0021363B
 * Original: 0x0021363B - 0x00213709 (206 bytes, 72 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021363B_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_0021363B: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0xC;
    eax = MEM32(ebp + 8);
    ecx = MEM32(eax + 0x2C);
    PUSH32(esp, edi);
    edi = MEM32(eax + 0x28);
    ecx = ecx + edi;
    /* cmp edi, ecx - flags set for next jcc */
    MEM32(ebp + -8) = ecx;
    if (CMP_AE(edi, ecx)) goto loc_002136FB; /* jae: above or equal (unsigned >=) */

loc_00213658: ;
    edx = edi;
    edx = edx - 0x21831C;
    PUSH32(esp, ebx);
    MEM32(ebp + -12) = edx;
    PUSH32(esp, esi);

loc_00213665: ;
    eax = 0; /* xor self */
    if (CMP_NE(MEM32(edi), 0x46313539)) goto loc_002136DF; /* jne: not equal / not zero */

loc_0021366F: ;
    eax++;
    /* cmp eax, 8 - flags set for next jcc */
    MEM32(ebp + -4) = eax;
    if (CMP_EQ(eax, 8)) goto loc_0021368A; /* je: equal / zero */

loc_00213678: ;
    esi = MEM32(edx + eax * 4 + 0x21831C);
    if (CMP_EQ(esi, MEM32(eax * 4 + 0x21831C))) goto loc_0021366F; /* je: equal / zero */

loc_00213688: ;
    goto loc_002136DF;

loc_0021368A: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    _fs0 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM32(eax * 4 + 0x21831C)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x2183DC); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213691: ;
    esi = esi | 0xFFFFFFFFu;
    /* cmp MEM32(ebp + 0xC), 0 - flags set for next jcc */
    ebx = eax;
    if (CMP_L(MEM32(ebp + 0xC), 0)) goto loc_002136A3; /* jl: less (signed <) */

loc_0021369C: ;
    _fs2 = (uint32_t)(MEM32(ebp + 0xC)); /* flag operand kept for a later jcc */
    MEM32(ebp + 0xC) = 0xC000003Eu;

loc_002136A3: ;
    eax = ebx;
    eax = eax & 6;
    if (CMP_NE(LO8(eax), 2)) goto loc_002136BE; /* jne: not equal / not zero */

loc_002136AC: ;
    esi = ebx;
    esi = esi & 0xFFFFFFFDu;
    esi = esi | 4;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    PUSH32(esp, 0x20);
    PUSH32(esp, edi);
    { uint32_t _icall_t = MEM32(0x2183D8); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002136BE: ;
    MEM32(ebp + -4) = MEM32(ebp + -4) - 1;
    eax = MEM32(ebp + -4);
    _fs3 = (uint32_t)(MEM32(ebp + -4)); /* flag operand kept for a later jcc */
    MEM32(edi + eax * 4) = 0x4C494146;
    if ((_fs3 != 0)) goto loc_002136BE; /* jne: not equal / not zero */

loc_002136CD: ;
    if (CMP_EQ(esi, 0xFFFFFFFFu)) goto loc_002136DC; /* je: equal / zero */

loc_002136D2: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, 0x20);
    PUSH32(esp, edi);
    { uint32_t _icall_t = MEM32(0x2183D8); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002136DC: ;
    ecx = MEM32(ebp + -8);

loc_002136DF: ;
    edx = MEM32(ebp + -12);
    eax = 0x1000;
    edi = edi + eax;
    edx = edx + eax;
    /* cmp edi, ecx - flags set for next jcc */
    MEM32(ebp + -12) = edx;
    if (CMP_B(edi, ecx)) goto loc_00213665; /* jb: below (unsigned <) */

loc_002136F6: ;
    eax = MEM32(ebp + 8);
    POP32(esp, esi);
    POP32(esp, ebx);

loc_002136FB: ;
    PUSH32(esp, MEM32(ebp + 0xC));
    PUSH32(esp, eax);
    _fs4 = (uint32_t)(edi); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213321(); /* call 0x00213321 */

loc_00213704: ;
    POP32(esp, edi);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00213709
 * Original: 0x00213709 - 0x002138EF (486 bytes, 133 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213709_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00213709: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(ebp + 8);
    ebx = MEM32(esi + 0xC);
    ecx = MEM32(esi + 0x10);
    ebx = ebx & 0xF0000000u;
    /* cmp MEM32(ebp + 0xC), 0 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(ebp + 0xC)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);
    edi = MEM32(ecx + 0x5C);
    MEM32(ebp + 8) = ecx;
    if (CMP_L(_fs0, 0)) goto loc_002137DF; /* jl: less (signed <) */

loc_0021372E: ;
    ebx = ebx + 0x10000000;
    if (CMP_NE(ebx, 0x20000000)) goto loc_00213747; /* jne: not equal / not zero */

loc_0021373C: ;
    if (TEST_NZ(MEM8(esi + 0xF), 2)) goto loc_0021375A; /* jne: not equal / not zero */

loc_00213742: ;
    ebx = 0x40000000;

loc_00213747: ;
    if (CMP_NE(ebx, 0x40000000)) goto loc_0021375A; /* jne: not equal / not zero */

loc_0021374F: ;
    if (TEST_NZ(MEM8(esi + 0xF), 4)) goto loc_0021375A; /* jne: not equal / not zero */

loc_00213755: ;
    ebx = 0x60000000;

loc_0021375A: ;
    eax = MEM32(esi + 0xC);
    edx = 0xFFFFFFF;
    eax = eax & edx;
    eax = eax | ebx;
    /* cmp ebx, 0x20000000 - flags set for next jcc */
    MEM32(esi + 0xC) = eax;
    if (CMP_EQ(ebx, 0x20000000)) goto loc_00213898; /* je: equal / zero */

loc_00213775: ;
    if (CMP_EQ(ebx, 0x30000000)) goto loc_0021386C; /* je: equal / zero */

loc_00213781: ;
    if (CMP_EQ(ebx, 0x40000000)) goto loc_0021384C; /* je: equal / zero */

loc_0021378D: ;
    if (CMP_EQ(ebx, 0x50000000)) goto loc_0021381A; /* je: equal / zero */

loc_00213799: ;
    if (CMP_NE(ebx, 0x60000000)) goto loc_002138E8; /* jne: not equal / not zero */

loc_002137A5: ;
    eax = eax & edx;
    MEM32(esi + 0xC) = eax;
    eax = MEM32(0x407B0C);
    edx = MEM32(eax);
    eax = MEM32(eax + 4);
    MEM32(eax) = edx;
    MEM32(edx + 4) = eax;
    eax = MEM32(edi + 4);
    MEM32(ecx + 0x14) = eax;
    eax = MEM32(ebp + 0xC);
    SET_LO8(edx, 0); /* xor self */
    MEM32(ecx + 0x10) = eax;
    _fs1 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218484); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002137CD: ;
    PUSH32(esp, 0); sub_00213361(); /* call 0x00213361 */

loc_002137D2: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(esi));
    { uint32_t _icall_t = MEM32(0x218488); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002137DA: ;
    goto loc_002138E8;

loc_002137DF: ;
    if (CMP_EQ(ebx, 0x20000000)) goto loc_002137F3; /* je: equal / zero */

loc_002137E7: ;
    if (CMP_NE(ebx, 0x40000000)) goto loc_00213755; /* jne: not equal / not zero */

loc_002137F3: ;
    if (CMP_NE(MEM32(ebp + 0xC), 0xC000003Eu)) goto loc_00213755; /* jne: not equal / not zero */

loc_00213800: ;
    ecx = esi + 0x28;
    _fs2 = (uint32_t)(MEM32(ebp + 0xC)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021337D(); /* call 0x0021337D */

loc_00213808: ;
    MEM32(ebp + 0xC) = MEM32(ebp + 0xC) & 0;
    ecx = MEM32(ebp + 8);
    ebx = ebx + 0x10000000;
    goto loc_0021375A;

loc_0021381A: ;
    MEM32(esi + 0x38) = MEM32(esi + 0x38) & 0;
    MEM8(esi + 0x37) = 6;
    eax = MEM32(esi + 0x1C);
    MEM32(esi + 0x3C) = eax;
    MEM8(esi + 0x4F) = 0x2A;
    eax = MEM32(edi + 8);
    eax = eax - MEM32(esi + 0x1C);
    eax = eax + MEM32(edi + 4);
    MEM32(esi + 0x28) = eax;
    eax = MEM32(esi + 0x168);
    MEM32(esi + 0x2C) = eax;
    eax = MEM32(edi + 0xC);
    eax = eax - MEM32(esi + 0x1C);

loc_00213847: ;
    eax = eax + MEM32(edi + 4);
    goto loc_002138B9;

loc_0021384C: ;
    MEM32(esi + 0x28) = 0x407B14;
    eax = MEM32(esi + 0x168);
    eax = eax - MEM32(esi + 0x1C);
    MEM8(esi + 0x37) = 1;
    MEM32(esi + 0x2C) = eax;
    MEM8(esi + 0x4F) = 0x28;
    eax = MEM32(edi + 0xC);
    goto loc_00213847;

loc_0021386C: ;
    eax = MEM32(esi + 0x2C);
    MEM32(esi + 0x38) = eax;
    MEM8(esi + 0x37) = 6;
    eax = esi + 0x168;
    ecx = MEM32(eax);
    MEM32(esi + 0x3C) = ecx;
    ecx = MEM32(edi + 8);
    MEM32(esi + 0x28) = ecx;
    eax = MEM32(eax);
    MEM32(esi + 0x2C) = eax;
    MEM8(esi + 0x4F) = 0x2A;
    eax = MEM32(edi + 0xC);
    eax = eax - MEM32(esi + 0x38);
    goto loc_002138B9;

loc_00213898: ;
    MEM32(esi + 0x28) = 0x407B14;
    eax = MEM32(esi + 0x168);
    eax = eax - MEM32(esi + 0x18);
    MEM8(esi + 0x37) = 1;
    MEM32(esi + 0x2C) = eax;
    MEM8(esi + 0x4F) = 0x28;
    eax = MEM32(edi + 0xC);
    eax = eax - MEM32(esi + 0x2C);

loc_002138B9: ;
    edi = esi + 0x158;
    ecx = MEM32(edi);
    eax = eax >> LO8(ecx);
    PUSH32(esp, eax);
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002132A7(); /* call 0x002132A7 */

loc_002138C9: ;
    MEM32(esi + 0x51) = eax;
    ecx = MEM32(edi);
    eax = MEM32(esi + 0x2C);
    eax = eax >> LO8(ecx);
    ecx = esi;
    MEM8(ebp + 0xE) = HI8(eax);
    MEM8(ebp + 0xF) = LO8(eax);
    SET_LO16(eax, MEM16(ebp + 0xE));
    MEM16(esi + 0x56) = LO16(eax);
    _fs5 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002157C2(); /* call 0x002157C2 */

loc_002138E8: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002138EF
 * Original: 0x002138EF - 0x00213A6A (379 bytes, 110 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002138EF_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002138EF: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(ebp + 8);
    ebx = MEM32(esi + 0x10);
    edx = MEM32(ebx + 0x5C);
    PUSH32(esp, edi);
    edi = MEM32(esi + 0xC);
    edi = edi & 0xF0000000u;
    /* cmp MEM32(ebp + 0xC), 0 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(ebp + 0xC)); /* flag operand kept for a later jcc */
    MEM32(ebp + 8) = edx;
    if (CMP_L(_fs0, 0)) goto loc_00213918; /* jl: less (signed <) */

loc_00213910: ;
    edi = edi + 0x10000000;
    goto loc_0021394D;

loc_00213918: ;
    if (CMP_EQ(edi, 0x20000000)) goto loc_00213928; /* je: equal / zero */

loc_00213920: ;
    if (CMP_NE(edi, 0x30000000)) goto loc_00213948; /* jne: not equal / not zero */

loc_00213928: ;
    if (CMP_NE(MEM32(ebp + 0xC), 0xC000003Eu)) goto loc_00213948; /* jne: not equal / not zero */

loc_00213931: ;
    ecx = esi + 0x28;
    _fs1 = (uint32_t)(MEM32(ebp + 0xC)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021337D(); /* call 0x0021337D */

loc_00213939: ;
    MEM32(ebp + 0xC) = MEM32(ebp + 0xC) & 0;
    edx = MEM32(ebp + 8);
    edi = edi + 0x10000000;
    goto loc_0021394D;

loc_00213948: ;
    _fs2 = (uint32_t)(edi); /* flag operand kept for a later jcc */
    edi = 0x50000000;

loc_0021394D: ;
    eax = MEM32(esi + 0xC);
    ecx = 0xFFFFFFF;
    eax = eax & ecx;
    eax = eax | edi;
    /* cmp edi, 0x20000000 - flags set for next jcc */
    MEM32(esi + 0xC) = eax;
    if (CMP_EQ(edi, 0x20000000)) goto loc_00213A14; /* je: equal / zero */

loc_00213968: ;
    if (CMP_EQ(edi, 0x30000000)) goto loc_002139FB; /* je: equal / zero */

loc_00213974: ;
    if (CMP_EQ(edi, 0x40000000)) goto loc_002139C4; /* je: equal / zero */

loc_0021397C: ;
    if (CMP_NE(edi, 0x50000000)) goto loc_00213A63; /* jne: not equal / not zero */

loc_00213988: ;
    eax = eax & ecx;
    MEM32(esi + 0xC) = eax;
    eax = MEM32(0x407B0C);
    ecx = MEM32(eax);
    eax = MEM32(eax + 4);
    MEM32(eax) = ecx;
    MEM32(ecx + 4) = eax;
    eax = MEM32(edx + 4);
    MEM32(ebx + 0x14) = eax;
    eax = MEM32(ebp + 0xC);
    SET_LO8(edx, 0); /* xor self */
    ecx = ebx;
    MEM32(ebx + 0x10) = eax;
    _fs3 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218484); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002139B2: ;
    PUSH32(esp, 0); sub_00213361(); /* call 0x00213361 */

loc_002139B7: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(esi));
    { uint32_t _icall_t = MEM32(0x218488); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002139BF: ;
    goto loc_00213A63;

loc_002139C4: ;
    MEM8(esi + 0x4F) = 0x2A;
    MEM8(esi + 0x37) = 6;
    eax = MEM32(esi + 0x168);
    eax = eax - MEM32(esi + 0x18);
    MEM32(esi + 0x38) = eax;
    eax = MEM32(esi + 0x168);
    eax = eax - MEM32(esi + 0x1C);
    MEM32(esi + 0x3C) = eax;
    eax = MEM32(edx + 8);
    MEM32(esi + 0x28) = eax;
    eax = MEM32(esi + 0x168);
    MEM32(esi + 0x2C) = eax;
    eax = MEM32(edx + 0xC);
    eax = eax - MEM32(esi + 0x38);
    goto loc_00213A34;

loc_002139FB: ;
    eax = MEM32(esi + 0x2C);
    eax = eax + 0x407B14;
    MEM32(esi + 0x28) = eax;
    eax = MEM32(esi + 0x1C);
    MEM32(esi + 0x2C) = eax;
    eax = MEM32(edx + 0xC);
    eax = eax + MEM32(edx + 4);
    goto loc_00213A34;

loc_00213A14: ;
    MEM8(esi + 0x37) = 1;
    MEM8(esi + 0x4F) = 0x28;
    MEM32(esi + 0x28) = 0x407B14;
    ecx = MEM32(esi + 0x168);
    ecx = ecx - MEM32(esi + 0x18);
    MEM32(esi + 0x2C) = ecx;
    eax = MEM32(edx + 0xC);
    eax = eax - ecx;

loc_00213A34: ;
    edi = esi + 0x158;
    ecx = MEM32(edi);
    eax = eax >> LO8(ecx);
    PUSH32(esp, eax);
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002132A7(); /* call 0x002132A7 */

loc_00213A44: ;
    MEM32(esi + 0x51) = eax;
    ecx = MEM32(edi);
    eax = MEM32(esi + 0x2C);
    eax = eax >> LO8(ecx);
    ecx = esi;
    MEM8(ebp + 0xE) = HI8(eax);
    MEM8(ebp + 0xF) = LO8(eax);
    SET_LO16(eax, MEM16(ebp + 0xE));
    MEM16(esi + 0x56) = LO16(eax);
    _fs6 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs7 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002157C2(); /* call 0x002157C2 */

loc_00213A63: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00213A6A
 * Original: 0x00213A6A - 0x00213AC2 (88 bytes, 33 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213A6A_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00213A6A: ;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    PUSH32(esp, 8);
    POP32(esp, edi);
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    esi = ecx;
    { uint32_t _icall_t = MEM32(0x218448); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213A78: ;
    if (TEST_NZ(eax, eax)) goto loc_00213A8A; /* jne: not equal / not zero */

loc_00213A7C: ;
    eax = MEM32(esi + 0x10);
    MEM32(eax + 0x14) = MEM32(eax + 0x14) & 0;
    eax = 0xC000009Au;
    goto loc_00213ABF;

loc_00213A8A: ;
    MEM32(esi + 0x28) = eax;
    MEM32(esi + 0x2C) = edi;
    ecx = esi + 0x4F;
    MEM32(esi + 0x30) = 0x2133D4;
    MEM16(esi + 0x34) = 0xA;
    MEM8(esi + 0x36) = 2;
    MEM8(esi + 0x37) = 1;
    eax = 0; /* xor self */
    edi = ecx;
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM8(ecx) = 0x25;
    ecx = esi;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002157C2(); /* call 0x002157C2 */

loc_00213ABA: ;
    eax = 0x103;

loc_00213ABF: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_00213AC2
 * Original: 0x00213AC2 - 0x00213B64 (162 bytes, 53 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213AC2_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00213AC2: ;
    edx = MEM32(esp + 8);
    PUSH32(esp, esi);
    esi = MEM32(esp + 8);
    MEM8(esi + 0xF) = MEM8(esi + 0xF) & 0xF;
    ecx = MEM32(esi + 0x10);
    PUSH32(esp, edi);
    eax = 0xC0000000u;
    edi = edx;
    edi = edi & eax;
    if (CMP_NE(edi, eax)) goto loc_00213AF9; /* jne: not equal / not zero */

loc_00213AE0: ;
    MEM32(ecx + 0x14) = MEM32(ecx + 0x14) & 0;
    MEM32(ecx + 0x10) = edx;
    SET_LO8(edx, 0); /* xor self */
    _fs0 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218484); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213AEF: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(esi));
    { uint32_t _icall_t = MEM32(0x218488); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213AF7: ;
    goto loc_00213B5F;

loc_00213AF9: ;
    eax = 0; /* xor self */
    edi = esi + 0x4F;
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM16(esi + 0x34) = 8;
    MEM8(esi + 0x36) = 2;
    if (TEST_Z(MEM8(esi + 0xF), 8)) goto loc_00213B1B; /* je: equal / zero */

loc_00213B12: ;
    MEM32(esi + 0x30) = 0x2138EF;
    goto loc_00213B22;

loc_00213B1B: ;
    _fs1 = (uint32_t)(MEM8(esi + 0xF)); /* flag operand kept for a later jcc */
    MEM32(esi + 0x30) = 0x213709;

loc_00213B22: ;
    MEM8(esi + 0xF) = MEM8(esi + 0xF) | 0x10;
    edi = MEM32(0x407B0C);
    edx = 0x407B0C;
    /* cmp edi, edx - flags set for next jcc */
    eax = ecx + 0x54;
    if (CMP_NE(edi, edx)) goto loc_00213B4D; /* jne: not equal / not zero */

loc_00213B38: ;
    MEM32(eax) = edi;
    MEM32(ecx + 0x58) = edx;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    MEM32(edi + 4) = eax;
    PUSH32(esp, esi);
    MEM32(0x407B0C) = eax;
    _fs2 = (uint32_t)(edi); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(esi + 0x30); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213B4B: ;
    goto loc_00213B5F;

loc_00213B4D: ;
    esi = MEM32(0x407B10);
    MEM32(eax) = edx;
    MEM32(ecx + 0x58) = esi;
    MEM32(esi) = eax;
    MEM32(0x407B10) = eax;

loc_00213B5F: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00213B64
 * Original: 0x00213B64 - 0x00213C34 (208 bytes, 67 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213B64_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00213B64: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ebx);
    ebx = MEM32(ebp + 8);
    PUSH32(esp, esi);
    esi = MEM32(ebp + 0xC);
    eax = MEM32(esi + 0x5C);
    eax = MEM32(eax + 0x10);
    eax = eax - 0x70000;
    PUSH32(esp, edi);
    if ((eax == 0)) goto loc_00213BE7; /* je: equal / zero */

loc_00213B7D: ;
    eax = eax - 0x14;
    if ((eax == 0)) goto loc_00213BDB; /* je: equal / zero */

loc_00213B82: ;
    eax = eax - 0x3FF0;
    if ((eax == 0)) goto loc_00213B97; /* je: equal / zero */

loc_00213B89: ;
    MEM32(esi + 0x14) = MEM32(esi + 0x14) & 0;
    eax = 0xC0000010u;
    goto loc_00213C18;

loc_00213B97: ;
    edx = MEM32(esi + 0x30);
    PUSH32(esp, 8);
    eax = 0; /* xor self */
    POP32(esp, ecx);
    edi = edx;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    eax = MEM32(ebx + 0x160);
    eax = eax | MEM32(ebx + 0x164);
    if ((eax != 0)) goto loc_00213BBC; /* jne: not equal / not zero */

loc_00213BB1: ;
    edx = esi;
    ecx = ebx;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM32(ebx + 0x164)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213A6A(); /* call 0x00213A6A */

loc_00213BBA: ;
    goto loc_00213C11;

loc_00213BBC: ;
    eax = MEM32(ebx + 0x160);
    MEM32(edx + 8) = eax;
    eax = MEM32(ebx + 0x164);
    MEM32(edx + 0xC) = eax;
    MEM8(edx + 0x1A) = 1;
    MEM32(esi + 0x14) = 0x20;
    goto loc_00213C0F;

loc_00213BDB: ;
    ecx = MEM32(ebp + 8);
    edx = esi;
    PUSH32(esp, 0); sub_002135BA(); /* call 0x002135BA */

loc_00213BE5: ;
    goto loc_00213C2D;

loc_00213BE7: ;
    eax = MEM32(ebx + 0x160);
    eax = eax | MEM32(ebx + 0x164);
    edi = MEM32(esi + 0x30);
    if ((eax == 0)) goto loc_00213BB1; /* je: equal / zero */

loc_00213BF8: ;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(MEM32(ebx + 0x164)); /* flag operand kept for a later jcc */
    PUSH32(esp, 6);
    esi = ebx + 0x140;
    POP32(esp, ecx);
    memcpy((void*)XBOX_PTR(edi), (void*)XBOX_PTR(esi), ecx * 4);
    esi += ecx * 4; edi += ecx * 4; ecx = 0; /* rep movsd */
    ecx = MEM32(ebp + 0xC);
    MEM32(ecx + 0x14) = 0x18;
    esi = ecx;

loc_00213C0F: ;
    eax = 0; /* xor self */

loc_00213C11: ;
    if (CMP_EQ(eax, 0x103)) goto loc_00213C2D; /* je: equal / zero */

loc_00213C18: ;
    SET_LO8(edx, 0); /* xor self */
    ecx = esi;
    MEM32(esi + 0x10) = eax;
    _fs4 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218484); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213C25: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(ebx));
    { uint32_t _icall_t = MEM32(0x218488); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213C2D: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00213C34
 * Original: 0x00213C34 - 0x00213DC4 (400 bytes, 138 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213C34_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    int _cf = 0; /* carry flag */

loc_00213C34: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0xC;
    MEM32(ebp + -4) = MEM32(ebp + -4) & 0;
    PUSH32(esp, ebx);
    eax = edx;
    PUSH32(esp, esi);
    esi = ecx;
    ecx = MEM32(eax + 0x5C);
    edx = MEM32(ecx + 0xC);
    ebx = MEM32(ecx + 4);
    PUSH32(esp, edi);
    edi = 0xFFF;
    /* test edi, edx - flags set for next jcc */
    MEM32(ebp + -8) = eax;
    MEM32(ebp + -12) = edx;
    if (TEST_NZ(edi, edx)) goto loc_00213CB0; /* jne: not equal / not zero */

loc_00213C5D: ;
    if (TEST_NZ(edi, ebx)) goto loc_00213CB0; /* jne: not equal / not zero */

loc_00213C61: ;
    eax = 0; /* xor self */
    edi = ebx;
    edi = edi + edx;
    _cf = ((uint32_t)(edi) < (uint32_t)(edx)); /* CF from add */
    eax = eax + MEM32(ecx + 0x10) + _cf; /* adc */
    if (CMP_G(eax, MEM32(esi + 0x164))) goto loc_00213CAD; /* jg: greater (signed >) */

loc_00213C72: ;
    if (CMP_L(eax, MEM32(esi + 0x164))) goto loc_00213C7C; /* jl: less (signed <) */

loc_00213C74: ;
    if (CMP_A(edi, MEM32(esi + 0x160))) goto loc_00213CAD; /* ja: above (unsigned >) */

loc_00213C7C: ;
    if (TEST_NZ(ebx, ebx)) goto loc_00213C88; /* jne: not equal / not zero */

loc_00213C80: ;
    eax = MEM32(ebp + -8);
    MEM32(eax + 0x10) = MEM32(eax + 0x10) & ebx;
    goto loc_00213CBD;

loc_00213C88: ;
    if (TEST_Z(MEM8(ecx + 2), 0x80)) goto loc_00213C99; /* je: equal / zero */

loc_00213C8E: ;
    eax = MEM32(ecx + 8);
    MEM32(ebp + -4) = eax;
    eax = MEM32(ebp + -8);
    goto loc_00213CA5;

loc_00213C99: ;
    eax = MEM32(ebp + -8);
    edi = MEM32(eax + 0x30);
    edi = edi + MEM32(ecx + 8);
    _fs0 = (uint32_t)(edi); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM32(ecx + 8)); /* flag operand kept for a later jcc */
    MEM32(ebp + -4) = edi;

loc_00213CA5: ;
    edi = MEM32(ebp + -4);
    MEM32(ecx + 8) = edi;
    goto loc_00213CB7;

loc_00213CAD: ;
    eax = MEM32(ebp + -8);

loc_00213CB0: ;
    MEM32(eax + 0x10) = 0xC000000Du;

loc_00213CB7: ;
    if (CMP_NE(MEM32(ebp + -4), 0)) goto loc_00213CD8; /* jne: not equal / not zero */

loc_00213CBD: ;
    MEM32(eax + 0x14) = MEM32(eax + 0x14) & 0;
    SET_LO8(edx, 0); /* xor self */
    ecx = eax;
    _fs2 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218484); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213CCB: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(esi));
    { uint32_t _icall_t = MEM32(0x218488); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213CD3: ;
    goto loc_00213DBF;

loc_00213CD8: ;
    eax = 0; /* xor self */
    edi = esi + 0x4F;
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(edi) = eax; edi += 4; /* stosd */
    if (CMP_NE(MEM8(ecx), 3)) goto loc_00213D71; /* jne: not equal / not zero */

loc_00213CEA: ;
    edi = MEM32(esi + 0x168);
    eax = edx;
    edx = 0; /* xor self */
    { uint64_t _dividend = ((uint64_t)edx << 32) | eax;
      eax = (uint32_t)(_dividend / (uint32_t)edi);
      edx = (uint32_t)(_dividend % (uint32_t)edi); }
    MEM8(esi + 0xF) = MEM8(esi + 0xF) & 0xF1;
    ecx = MEM32(esi + 0xC);
    if (TEST_Z(edx, edx)) goto loc_00213D2D; /* je: equal / zero */

loc_00213D01: ;
    eax = edi;
    eax = eax - edx;
    /* cmp eax, ebx - flags set for next jcc */
    MEM32(esi + 0x18) = eax;
    if (CMP_BE(eax, ebx)) goto loc_00213D1C; /* jbe: below or equal (unsigned <=) */

loc_00213D0C: ;
    ecx = ecx | 0x8000000;
    eax = eax - ebx;
    MEM32(esi + 0xC) = ecx;
    MEM32(esi + 0x1C) = eax;
    goto loc_00213D44;

loc_00213D1C: ;
    MEM32(ebp + -12) = MEM32(ebp + -12) + eax;
    MEM32(ebp + -4) = MEM32(ebp + -4) + eax;
    ebx = ebx - eax;
    ecx = ecx | 0x2000000;
    MEM32(esi + 0xC) = ecx;

loc_00213D2D: ;
    edx = 0; /* xor self */
    eax = ebx;
    { uint64_t _dividend = ((uint64_t)edx << 32) | eax;
      eax = (uint32_t)(_dividend / (uint32_t)edi);
      edx = (uint32_t)(_dividend % (uint32_t)edi); }
    if (TEST_Z(edx, edx)) goto loc_00213D40; /* je: equal / zero */

loc_00213D37: ;
    ebx = ebx - edx;
    MEM8(esi + 0xF) = MEM8(esi + 0xF) | 4;
    _fs3 = (uint32_t)(MEM8(esi + 0xF)); /* flag operand kept for a later jcc */
    MEM32(esi + 0x1C) = edx;

loc_00213D40: ;
    if (TEST_NZ(ebx, ebx)) goto loc_00213D4E; /* jne: not equal / not zero */

loc_00213D44: ;
    PUSH32(esp, 0);
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_00213AC2(); /* call 0x00213AC2 */

loc_00213D4C: ;
    goto loc_00213DBF;

loc_00213D4E: ;
    if (TEST_Z(MEM8(esi + 0xF), 0xE)) goto loc_00213D5D; /* je: equal / zero */

loc_00213D54: ;
    MEM32(esi + 0x30) = 0x213AC2;
    goto loc_00213D64;

loc_00213D5D: ;
    _fs4 = (uint32_t)(MEM8(esi + 0xF)); /* flag operand kept for a later jcc */
    MEM32(esi + 0x30) = 0x213321;

loc_00213D64: ;
    edx = MEM32(ebp + -12);
    MEM8(esi + 0x37) = 2;
    MEM8(esi + 0x4F) = 0x2A;
    goto loc_00213D80;

loc_00213D71: ;
    MEM32(esi + 0x30) = 0x21363B;
    MEM8(esi + 0x37) = 1;
    MEM8(esi + 0x4F) = 0x28;

loc_00213D80: ;
    edi = MEM32(esi + 0x158);
    eax = MEM32(ebp + -4);
    ecx = edi;
    edx = edx >> LO8(ecx);
    MEM32(esi + 0x28) = eax;
    MEM32(esi + 0x2C) = ebx;
    MEM16(esi + 0x34) = 8;
    PUSH32(esp, edx);
    MEM8(esi + 0x36) = 2;
    _fs5 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002132A7(); /* call 0x002132A7 */

loc_00213DA3: ;
    ecx = edi;
    ebx = ebx >> LO8(ecx);
    MEM32(esi + 0x51) = eax;
    ecx = esi;
    MEM8(ebp + -2) = HI8(ebx);
    MEM8(ebp + -1) = LO8(ebx);
    SET_LO16(eax, MEM16(ebp + -2));
    MEM16(esi + 0x56) = LO16(eax);
    _fs7 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    _fs8 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002157C2(); /* call 0x002157C2 */

loc_00213DBF: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00213DC4
 * Original: 0x00213DC4 - 0x00213E35 (113 bytes, 45 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213DC4_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00213DC4: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ebx);
    ebx = MEM32(ebp + 8);
    eax = MEM32(ebx + 0x18);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(ebp + 0xC);
    esi = MEM32(edi + 0x5C);
    MEM32(ebp + 8) = eax;
    { uint32_t _icall_t = MEM32(0x218490); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213DDF: ;
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_00213DFD; /* je: equal / zero */

loc_00213DE3: ;
    SET_LO8(edx, 0); /* xor self */
    ecx = edi;
    MEM32(edi + 0x10) = 0xC0000240u;
    _fs0 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218484); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213DF4: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    { uint32_t _icall_t = MEM32(0x218488); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213DFB: ;
    goto loc_00213E2E;

loc_00213DFD: ;
    MEM32(esi + 0x14) = ebx;
    ebx = MEM32(ebp + 8);
    MEM32(ebx + 0x10) = edi;
    eax = ZX8(MEM8(esi));
    eax--;
    eax--;
    if ((eax == 0)) goto loc_00213E25; /* je: equal / zero */

loc_00213E0D: ;
    eax--;
    if ((eax == 0)) goto loc_00213E1E; /* je: equal / zero */

loc_00213E10: ;
    eax = eax - 7;
    if ((eax != 0)) goto loc_00213E2E; /* jne: not equal / not zero */

loc_00213E15: ;
    PUSH32(esp, edi);
    PUSH32(esp, ebx);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213B64(); /* call 0x00213B64 */

loc_00213E1C: ;
    goto loc_00213E2E;

loc_00213E1E: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edi);
    { uint32_t _icall_t = MEM32(0x21848C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213E25: ;
    edx = edi;
    ecx = ebx;
    PUSH32(esp, 0); sub_00213C34(); /* call 0x00213C34 */

loc_00213E2E: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00213E35
 * Original: 0x00213E35 - 0x00213E47 (18 bytes, 6 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213E35(void)
{

loc_00213E35: ;
    eax = ecx;
    MEM8(eax) = MEM8(eax) | 0xFF;
    MEM8(eax + 1) = 0x80;
    MEM8(eax + 2) = 0x80;
    MEM8(eax + 3) = 0x80;
    esp += 4; return; /* ret */

}

/**
 * sub_00213E47
 * Original: 0x00213E47 - 0x00213E79 (50 bytes, 17 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213E47_gen(void)
{

loc_00213E47: ;
    eax = MEM32(esp + 4);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = ecx;
    ecx = MEM32(esi + 0xE0);
    eax = eax - ecx;
    eax = (uint32_t)((int32_t)eax >> 5);
    edx = ZX8(LO8(eax));
    edx = edx << 5;
    MEM8(edx + ecx) = MEM8(edx + ecx) | 0xFF;
    SET_LO8(ebx, MEM8(esi + 0x79));
    ecx = MEM32(esi + 0xE0);
    MEM8(edx + ecx + 1) = LO8(ebx);
    MEM8(esi + 0x79) = LO8(eax);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00213E79
 * Original: 0x00213E79 - 0x00213E90 (23 bytes, 9 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213E79_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00213E79: ;
    SET_LO8(eax, MEM8(ecx + 1));
    if (CMP_EQ(LO8(eax), 0x80)) goto loc_00213E8D; /* je: equal / zero */

loc_00213E80: ;
    eax = ZX8(LO8(eax));
    eax = eax << 5;
    eax = eax + MEM32(0x40ACA0);
    esp += 4; return; /* ret */

loc_00213E8D: ;
    eax = 0; /* xor self */
    esp += 4; return; /* ret */

}

/**
 * sub_00213E90
 * Original: 0x00213E90 - 0x00213EA7 (23 bytes, 9 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213E90_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00213E90: ;
    SET_LO8(eax, MEM8(ecx + 2));
    if (CMP_EQ(LO8(eax), 0x80)) goto loc_00213EA4; /* je: equal / zero */

loc_00213E97: ;
    eax = ZX8(LO8(eax));
    eax = eax << 5;
    eax = eax + MEM32(0x40ACA0);
    esp += 4; return; /* ret */

loc_00213EA4: ;
    eax = 0; /* xor self */
    esp += 4; return; /* ret */

}

/**
 * sub_00213EA7
 * Original: 0x00213EA7 - 0x00213EBE (23 bytes, 9 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213EA7_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00213EA7: ;
    SET_LO8(eax, MEM8(ecx + 3));
    if (CMP_EQ(LO8(eax), 0x80)) goto loc_00213EBB; /* je: equal / zero */

loc_00213EAE: ;
    eax = ZX8(LO8(eax));
    eax = eax << 5;
    eax = eax + MEM32(0x40ACA0);
    esp += 4; return; /* ret */

loc_00213EBB: ;
    eax = 0; /* xor self */
    esp += 4; return; /* ret */

}

/**
 * sub_00213EBE
 * Original: 0x00213EBE - 0x00213F85 (199 bytes, 58 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213EBE_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */
    int _cf = 0; /* carry flag */

loc_00213EBE: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = ecx;
    ecx = 0x40ABC0;
    PUSH32(esp, 0); sub_002131C5(); /* call 0x002131C5 */

loc_00213ECD: ;
    esi = eax;
    ebx = 0; /* xor self */
    if (CMP_EQ(esi, ebx)) goto loc_00213F7F; /* je: equal / zero */

loc_00213ED9: ;
    SET_LO8(eax, MEM8(esp + 0x10));
    MEM8(esi) = 0xFE;
    MEM8(esi + 4) = LO8(eax);
    MEM32(esi + 0x10) = ebx;
    eax = MEM32(edi + 0xC);
    PUSH32(esp, esi);
    ecx = edi;
    MEM32(esi + 0xC) = eax;
    PUSH32(esp, 0); sub_00214E56(); /* call 0x00214E56 */

loc_00213EF4: ;
    /* cmp MEM8(0x40ABC0), LO8(ebx) - flags set for next jcc */
    SET_LO8(eax, MEM8(esp + 0x14));
    if (CMP_EQ(MEM8(0x40ABC0), LO8(ebx))) goto loc_00213F3A; /* je: equal / zero */

loc_00213F00: ;
    MEM8(esi + 5) = LO8(eax);
    _fs0 = (uint32_t)(MEM8(0x40ABC0)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218494); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213F09: ;
    MEM32(esi + 0x18) = eax;
    MEM32(esi + 0x18) = MEM32(esi + 0x18) + 0x186A0;
    _fs2 = (uint32_t)(MEM32(esi + 0x18)); /* flag operand kept for a later jcc */
    MEM32(esi + 0x1C) = edx;
    MEM32(esi + 0x10) = ebx;
    _cf = ((uint32_t)(_fs2) < (uint32_t)(0x186A0)); /* CF from add */
    MEM32(esi + 0x1C) = MEM32(esi + 0x1C) + ebx + _cf; /* adc */
    eax = MEM32(0x40AC3C);
    if (CMP_NE(eax, ebx)) goto loc_00213F30; /* jne: not equal / not zero */

loc_00213F25: ;
    MEM32(0x40AC3C) = esi;
    goto loc_00213F7F;

loc_00213F2D: ;
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    eax = MEM32(eax + 0x10);

loc_00213F30: ;
    if (CMP_NE(MEM32(eax + 0x10), ebx)) goto loc_00213F2D; /* jne: not equal / not zero */

loc_00213F35: ;
    MEM32(eax + 0x10) = esi;
    goto loc_00213F7F;

loc_00213F3A: ;
    MEM8(esi) = 0xFD;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40ABF4);
    MEM8(0x40ABC2) = LO8(eax);
    ecx = ecx | 0xFFFFFFFFu;
    PUSH32(esp, ecx);
    eax = 0xFFF0BDC0u;
    PUSH32(esp, eax);
    MEM8(0x40ABC0) = 1;
    MEM8(0x40ABC1) = LO8(ebx);
    MEM32(0x40AC40) = esi;
    MEM8(0x40ABC3) = 0x80;
    MEM8(esi + 5) = LO8(ebx);
    PUSH32(esp, 0x40AC10);
    MEM8(0x40AC38) = LO8(ebx);
    _fs5 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213F7F: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00213F85
 * Original: 0x00213F85 - 0x00213FA7 (34 bytes, 9 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213F85_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_00213F85: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40ABF4);
    ecx = ecx | 0xFFFFFFFFu;
    PUSH32(esp, ecx);
    eax = 0xFD050F80u;
    PUSH32(esp, eax);
    PUSH32(esp, 0x40AC10);
    MEM8(0x40AC38) = 1;
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213FA6: ;
    esp += 4; return; /* ret */

}

/**
 * sub_00213FA7
 * Original: 0x00213FA7 - 0x00213FF8 (81 bytes, 20 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213FA7(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00213FA7: ;
    /* cmp MEM32(esp + 4), 0 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(esp + 4)); /* flag operand kept for a later jcc */
    MEM8(0x40ABC3) = 0x81;
    if (CMP_GE(_fs0, 0)) goto loc_00213FC2; /* jge: greater or equal (signed >=) */

loc_00213FB5: ;
    PUSH32(esp, MEM32(esp + 8));
    PUSH32(esp, 0);
    PUSH32(esp, 0); sub_002143F0(); /* call 0x002143F0 */

loc_00213FC0: ;
    goto loc_00213FF5;

loc_00213FC2: ;
    if (CMP_NE(MEM32(esp + 4), 0x1000000)) goto loc_00213FD4; /* jne: not equal / not zero */

loc_00213FCC: ;
    eax = MEM32(esp + 8);
    MEM8(eax + 4) = MEM8(eax + 4) | 0x80;

loc_00213FD4: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40ABF4);
    ecx = ecx | 0xFFFFFFFFu;
    PUSH32(esp, ecx);
    eax = 0xFFFE7960u;
    PUSH32(esp, eax);
    PUSH32(esp, 0x40AC10);
    MEM8(0x40AC38) = 2;
    _fs1 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00213FF5: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00213FF8
 * Original: 0x00213FF8 - 0x00214023 (43 bytes, 10 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00213FF8(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_00213FF8: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40ABF4);
    ecx = ecx | 0xFFFFFFFFu;
    PUSH32(esp, ecx);
    eax = 0xFFFFB1E0u;
    PUSH32(esp, eax);
    PUSH32(esp, 0x40AC10);
    MEM8(0x40ABC3) = 0x84;
    MEM8(0x40AC38) = 3;
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00214020: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00214023
 * Original: 0x00214023 - 0x00214054 (49 bytes, 25 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214023_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00214023: ;
    PUSH32(esp, ebx);
    edx = 0; /* xor self */
    SET_LO8(ebx, 0); /* xor self */
    edx++;
    PUSH32(esp, esi);
    SET_LO8(eax, LO8(edx));

loc_0021402C: ;
    esi = ZX8(LO8(ebx));
    if (TEST_Z(MEM32(ecx + esi * 4 + 8), edx)) goto loc_00214046; /* je: equal / zero */

loc_00214035: ;
    edx = edx << 1;
    if ((edx != 0)) goto loc_0021403E; /* jne: not equal / not zero */

loc_00214039: ;
    edx = 0; /* xor self */
    SET_LO8(ebx, LO8(ebx) + 1);
    edx++;

loc_0021403E: ;
    SET_LO8(eax, LO8(eax) + 1);
    if (CMP_B(LO8(eax), 0x80)) goto loc_0021402C; /* jb: below (unsigned <) */

loc_00214044: ;
    goto loc_0021404F;

loc_00214046: ;
    esi = ZX8(LO8(ebx));
    ecx = ecx + esi * 4 + 8;
    MEM32(ecx) = MEM32(ecx) | edx;

loc_0021404F: ;
    POP32(esp, esi);
    SET_LO8(eax, LO8(eax) & 0x7F);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_00214054
 * Original: 0x00214054 - 0x00214088 (52 bytes, 26 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214054_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214054: ;
    PUSH32(esp, ebx);
    SET_LO8(ebx, 0); /* xor self */
    SET_LO8(edx, LO8(edx) - 1);
    /* cmp LO8(edx), 0x1F - flags set for next jcc */
    PUSH32(esp, esi);
    if (CMP_BE(LO8(edx), 0x1F)) goto loc_00214073; /* jbe: below or equal (unsigned <=) */

loc_0021405F: ;
    SET_LO8(eax, LO8(edx));
    SET_LO8(eax, LO8(eax) - 0x20);
    SET_LO8(eax, LO8(eax) >> 5);
    SET_LO8(eax, LO8(eax) + 1);
    _fs0 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    eax = ZX8(LO8(eax));
    SET_LO8(ebx, LO8(eax));

loc_0021406D: ;
    SET_LO8(edx, LO8(edx) + 0xE0);
    eax--;
    if ((eax != 0)) goto loc_0021406D; /* jne: not equal / not zero */

loc_00214073: ;
    eax = ZX8(LO8(ebx));
    esi = 0; /* xor self */
    eax = ecx + eax * 4 + 8;
    esi++;
    SET_LO8(ecx, LO8(edx));
    esi = esi << LO8(ecx);
    esi = ~esi;
    MEM32(eax) = MEM32(eax) & esi;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_00214088
 * Original: 0x00214088 - 0x0021409D (21 bytes, 6 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214088_gen(void)
{

loc_00214088: ;
    eax = MEM32(esp + 4);
    ecx = MEM32(eax + -20);
    PUSH32(esp, 5);
    PUSH32(esp, MEM32(esp + 0xC));
    PUSH32(esp, 0); sub_00213EBE(); /* call 0x00213EBE */

loc_0021409A: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_0021409D
 * Original: 0x0021409D - 0x002140FF (98 bytes, 39 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021409D_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021409D: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(0x40AC40);
    PUSH32(esp, edi);
    edi = MEM32(esi + 0xC);
    ebx = 0; /* xor self */
    edi = edi + 0x18;
    if (CMP_EQ(MEM8(0x40ABC1), LO8(ebx))) goto loc_002140BF; /* je: equal / zero */

loc_002140B6: ;
    PUSH32(esp, esi);
    PUSH32(esp, ebx);
    _fs0 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002143F0(); /* call 0x002143F0 */

loc_002140BD: ;
    goto loc_002140FB;

loc_002140BF: ;
    ecx = esi;
    MEM8(0x40ABC3) = LO8(ebx);
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_002140CC: ;
    if (CMP_NE(MEM8(eax), LO8(ebx))) goto loc_002140E7; /* jne: not equal / not zero */

loc_002140D0: ;
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(esi + 4));
    PUSH32(esp, esi);
    PUSH32(esp, 0x213FA7);
    eax = eax & 0x7F;
    PUSH32(esp, eax);
    PUSH32(esp, edi);
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216A17(); /* call 0x00216A17 */

loc_002140E5: ;
    goto loc_002140FB;

loc_002140E7: ;
    ecx = 0; /* xor self */
    SET_LO8(ecx, MEM8(esi + 4));
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    ecx = ecx & 0xFFFFFF7Fu;
    PUSH32(esp, ecx);
    PUSH32(esp, eax);
    _fs3 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002160A9(); /* call 0x002160A9 */

loc_002140FB: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_002140FF
 * Original: 0x002140FF - 0x00214104 (5 bytes, 1 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002140FF(void)
{
    uint32_t ebp = g_seh_ebp;
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_002140FF: ;
    g_seh_ebp = ebp; sub_00213FA7(); return; /* tail jmp 0x00213FA7 */

}

/**
 * sub_00214104
 * Original: 0x00214104 - 0x0021417A (118 bytes, 47 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214104_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214104: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = ecx;
    SET_LO8(eax, MEM8(esi + 7));
    /* cmp LO8(eax), 0xFF - flags set for next jcc */
    PUSH32(esp, edi);
    if (CMP_EQ(LO8(eax), 0xFF)) goto loc_0021412B; /* je: equal / zero */

loc_00214110: ;
    ecx = MEM32(esi + 0x10);
    ecx = MEM32(ecx + 0x14);
    eax = ZX8(LO8(eax));
    eax = MEM32(ecx + eax * 4);
    if (TEST_Z(eax, eax)) goto loc_0021412B; /* je: equal / zero */

loc_00214120: ;
    PUSH32(esp, 0);
    PUSH32(esp, MEM32(esi + 0x14));
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00211E96(); /* call 0x00211E96 */

loc_0021412B: ;
    /* cmp MEM8(esi), 5 - flags set for next jcc */
    ebx = 0x40ABC0;
    if (CMP_NE(MEM8(esi), 5)) goto loc_0021415F; /* jne: not equal / not zero */

loc_00214135: ;
    ecx = esi;
    _fs1 = (uint32_t)(MEM8(esi)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_0021413C: ;
    edi = eax;
    PUSH32(esp, esi);
    ecx = edi;
    PUSH32(esp, 0); sub_00214E9E(); /* call 0x00214E9E */

loc_00214146: ;
    if (TEST_NZ(LO8(eax), LO8(eax))) goto loc_0021416E; /* jne: not equal / not zero */

loc_0021414A: ;
    SET_LO8(edx, MEM8(edi + 5));
    ecx = MEM32(edi + 0xC);
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214054(); /* call 0x00214054 */

loc_00214155: ;
    PUSH32(esp, edi);
    ecx = ebx;
    PUSH32(esp, 0); sub_00213E47(); /* call 0x00213E47 */

loc_0021415D: ;
    goto loc_0021416E;

loc_0021415F: ;
    SET_LO8(edx, MEM8(esi + 5));
    if (TEST_Z(LO8(edx), LO8(edx))) goto loc_0021416E; /* je: equal / zero */

loc_00214166: ;
    ecx = MEM32(esi + 0xC);
    _fs3 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214054(); /* call 0x00214054 */

loc_0021416E: ;
    PUSH32(esp, esi);
    ecx = ebx;
    PUSH32(esp, 0); sub_00213E47(); /* call 0x00213E47 */

loc_00214176: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_0021417A
 * Original: 0x0021417A - 0x002141CC (82 bytes, 34 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021417A_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021417A: ;
    ecx = MEM32(esp + 4);
    /* cmp MEM8(ecx), 4 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    if (CMP_NE(LO8(_fs0), 4)) goto loc_002141B6; /* jne: not equal / not zero */

loc_00214184: ;
    PUSH32(esp, 0); sub_00213E90(); /* call 0x00213E90 */

loc_00214189: ;
    esi = eax;
    if (TEST_Z(esi, esi)) goto loc_002141C8; /* je: equal / zero */

loc_0021418F: ;
    PUSH32(esp, edi);

loc_00214190: ;
    ecx = esi;
    PUSH32(esp, 0); sub_00213EA7(); /* call 0x00213EA7 */

loc_00214197: ;
    edi = eax;
    eax = MEM32(esi + 0x10);
    if (TEST_Z(eax, eax)) goto loc_002141A6; /* je: equal / zero */

loc_002141A0: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(eax + 0xC); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002141A4: ;
    goto loc_002141AD;

loc_002141A6: ;
    ecx = esi;
    PUSH32(esp, 0); sub_00214104(); /* call 0x00214104 */

loc_002141AD: ;
    /* test edi, edi - flags set for next jcc */
    esi = edi;
    if (TEST_NZ(edi, edi)) goto loc_00214190; /* jne: not equal / not zero */

loc_002141B3: ;
    POP32(esp, edi);
    goto loc_002141C8;

loc_002141B6: ;
    eax = MEM32(ecx + 0x10);
    if (TEST_Z(eax, eax)) goto loc_002141C3; /* je: equal / zero */

loc_002141BD: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ecx);
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(eax + 0xC); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002141C1: ;
    goto loc_002141C8;

loc_002141C3: ;
    PUSH32(esp, 0); sub_00214104(); /* call 0x00214104 */

loc_002141C8: ;
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002141CC
 * Original: 0x002141CC - 0x0021426D (161 bytes, 41 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002141CC_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002141CC: ;
    PUSH32(esp, ebx);
    ebx = 0; /* xor self */
    if (CMP_EQ(MEM8(0x40ABC1), LO8(ebx))) goto loc_002141E0; /* je: equal / zero */

loc_002141D7: ;
    PUSH32(esp, MEM32(esp + 0xC));
    _fs0 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021417A(); /* call 0x0021417A */

loc_002141E0: ;
    eax = MEM32(0x40AC3C);
    /* cmp eax, ebx - flags set for next jcc */
    MEM8(0x40ABC1) = LO8(ebx);
    if (CMP_NE(eax, ebx)) goto loc_002141FD; /* jne: not equal / not zero */

loc_002141EF: ;
    MEM32(0x40AC40) = ebx;
    MEM8(0x40ABC0) = LO8(ebx);
    goto loc_00214269;

loc_002141FD: ;
    MEM32(0x40AC40) = eax;
    ecx = MEM32(eax + 0x10);
    MEM32(0x40AC3C) = ecx;
    SET_LO8(ecx, MEM8(eax + 5));
    MEM8(0x40ABC2) = LO8(ecx);
    MEM8(0x40ABC3) = 0x80;
    MEM8(eax) = 0xFD;
    eax = MEM32(0x40AC40);
    MEM32(eax + 0x10) = ebx;
    eax = MEM32(0x40AC40);
    MEM8(eax + 5) = LO8(ebx);
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218494); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00214234: ;
    ecx = MEM32(0x40AC40);
    if (CMP_L(edx, MEM32(ecx + 0x1C))) goto loc_0021424D; /* jl: less (signed <) */

loc_0021423F: ;
    if (CMP_G(edx, MEM32(ecx + 0x1C))) goto loc_00214246; /* jg: greater (signed >) */

loc_00214241: ;
    if (CMP_BE(eax, MEM32(ecx + 0x18))) goto loc_0021424D; /* jbe: below or equal (unsigned <=) */

loc_00214246: ;
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(MEM32(ecx + 0x18)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021409D(); /* call 0x0021409D */

loc_0021424B: ;
    goto loc_00214269;

loc_0021424D: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40ABF4);
    MEM8(0x40AC38) = LO8(ebx);
    PUSH32(esp, MEM32(ecx + 0x1C));
    PUSH32(esp, MEM32(ecx + 0x18));
    PUSH32(esp, 0x40AC10);
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00214269: ;
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_0021426D
 * Original: 0x0021426D - 0x002142E4 (119 bytes, 40 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021426D_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021426D: ;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    PUSH32(esp, MEM32(esp + 0xC));
    edi = ecx;
    PUSH32(esp, 0); sub_00214E25(); /* call 0x00214E25 */

loc_0021427A: ;
    esi = eax;
    if (TEST_Z(esi, esi)) goto loc_002142DF; /* je: equal / zero */

loc_00214280: ;
    PUSH32(esp, esi);
    ecx = edi;
    PUSH32(esp, 0); sub_00214E9E(); /* call 0x00214E9E */

loc_00214288: ;
    if (CMP_NE(MEM8(esi), 0xFE)) goto loc_002142BF; /* jne: not equal / not zero */

loc_0021428D: ;
    eax = MEM32(0x40AC3C);
    if (CMP_NE(eax, esi)) goto loc_002142A3; /* jne: not equal / not zero */

loc_00214296: ;
    eax = MEM32(esi + 0x10);
    MEM32(0x40AC3C) = eax;
    goto loc_002142AE;

loc_002142A0: ;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    eax = MEM32(eax + 0x10);

loc_002142A3: ;
    if (CMP_NE(esi, MEM32(eax + 0x10))) goto loc_002142A0; /* jne: not equal / not zero */

loc_002142A8: ;
    ecx = MEM32(esi + 0x10);
    _fs2 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(MEM32(eax + 0x10)); /* flag operand kept for a later jcc */
    MEM32(eax + 0x10) = ecx;

loc_002142AE: ;
    MEM32(esi + 0x10) = MEM32(esi + 0x10) & 0;
    PUSH32(esp, esi);
    ecx = 0x40ABC0;
    _fs4 = (uint32_t)(MEM32(esi + 0x10)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213E47(); /* call 0x00213E47 */

loc_002142BD: ;
    goto loc_002142DF;

loc_002142BF: ;
    if (CMP_EQ(MEM8(0x40ABC0), 0)) goto loc_002142D9; /* je: equal / zero */

loc_002142C8: ;
    if (CMP_NE(MEM32(0x40AC40), esi)) goto loc_002142D9; /* jne: not equal / not zero */

loc_002142D0: ;
    MEM8(0x40ABC1) = 1;
    goto loc_002142DF;

loc_002142D9: ;
    PUSH32(esp, esi);
    _fs5 = (uint32_t)(MEM32(0x40AC40)); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021417A(); /* call 0x0021417A */

loc_002142DF: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002142E4
 * Original: 0x002142E4 - 0x00214329 (69 bytes, 30 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002142E4_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002142E4: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    /* cmp MEM8(ecx), 5 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    if (CMP_NE(LO8(_fs0), 5)) goto loc_002142F8; /* jne: not equal / not zero */

loc_002142EF: ;
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_002142F4: ;
    esi = eax;
    goto loc_002142FA;

loc_002142F8: ;
    esi = ecx;

loc_002142FA: ;
    ecx = esi;
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_00214301: ;
    edi = eax;
    if (TEST_Z(edi, edi)) goto loc_00214325; /* je: equal / zero */

loc_00214307: ;
    SET_LO8(eax, MEM8(esi + 4));
    SET_LO8(eax, LO8(eax) & 0x7F);
    MEM8(ebp + -4) = LO8(eax);
    PUSH32(esp, MEM32(ebp + -4));
    ecx = edi;
    _fs1 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021426D(); /* call 0x0021426D */

loc_00214319: ;
    PUSH32(esp, 5);
    PUSH32(esp, MEM32(ebp + -4));
    ecx = edi;
    PUSH32(esp, 0); sub_00213EBE(); /* call 0x00213EBE */

loc_00214325: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00214329
 * Original: 0x00214329 - 0x002143AA (129 bytes, 49 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214329_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00214329: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    SET_LO8(ebx, 0); /* xor self */
    MEM8(ebp + -4) = MEM8(ebp + -4) & LO8(ebx);
    PUSH32(esp, edi);
    edi = 0; /* xor self */
    /* cmp MEM8(0x40ABC1), 0 - flags set for next jcc */
    esi = ecx;
    _fs0 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    MEM8(0x40ABC3) = 0xA;
    if (CMP_NE(LO8(_fs0), 0)) goto loc_0021436B; /* jne: not equal / not zero */

loc_00214349: ;
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_0021434E: ;
    edi = eax;
    PUSH32(esp, esi);
    ecx = edi;
    PUSH32(esp, 0); sub_00214E9E(); /* call 0x00214E9E */

loc_00214358: ;
    SET_LO8(eax, MEM8(0x40ABC2));
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_0021436B; /* je: equal / zero */

loc_00214361: ;
    SET_LO8(ebx, LO8(eax));
    SET_LO8(eax, MEM8(esi + 4));
    SET_LO8(eax, LO8(eax) & 0x7F);
    MEM8(ebp + -4) = LO8(eax);

loc_0021436B: ;
    SET_LO8(edx, MEM8(esi + 5));
    if (TEST_Z(LO8(edx), LO8(edx))) goto loc_0021437A; /* je: equal / zero */

loc_00214372: ;
    ecx = MEM32(esi + 0xC);
    _fs1 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214054(); /* call 0x00214054 */

loc_0021437A: ;
    PUSH32(esp, esi);
    ecx = 0x40ABC0;
    PUSH32(esp, 0); sub_00213E47(); /* call 0x00213E47 */

loc_00214385: ;
    if (TEST_Z(LO8(ebx), LO8(ebx))) goto loc_00214396; /* je: equal / zero */

loc_00214389: ;
    SET_LO8(ebx, LO8(ebx) - 1);
    ecx = edi;
    PUSH32(esp, ebx);
    PUSH32(esp, MEM32(ebp + -4));
    PUSH32(esp, 0); sub_00213EBE(); /* call 0x00213EBE */

loc_00214396: ;
    MEM8(0x40ABC1) = MEM8(0x40ABC1) & 0;
    PUSH32(esp, esi);
    PUSH32(esp, 0);
    _fs2 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002141CC(); /* call 0x002141CC */

loc_002143A5: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_002143AA
 * Original: 0x002143AA - 0x002143BD (19 bytes, 5 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002143AA_gen(void)
{

loc_002143AA: ;
    eax = MEM32(esp + 4);
    PUSH32(esp, MEM32(esp + 8));
    ecx = MEM32(eax + -20);
    PUSH32(esp, 0); sub_0021426D(); /* call 0x0021426D */

loc_002143BA: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002143BD
 * Original: 0x002143BD - 0x002143F0 (51 bytes, 13 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002143BD_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002143BD: ;
    ecx = MEM32(esp + 8);
    eax = 0; /* xor self */
    /* cmp MEM32(esp + 4), eax - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(esp + 4)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    MEM8(0x40ABC3) = 9;
    if (CMP_GE(_fs0, _fs1)) goto loc_002143DB; /* jge: greater or equal (signed >=) */

loc_002143D0: ;
    if (CMP_NE(MEM8(0x40ABC1), LO8(eax))) goto loc_002143E3; /* jne: not equal / not zero */

loc_002143D8: ;
    _fs2 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    MEM8(ecx + 5) = LO8(eax);

loc_002143DB: ;
    if (CMP_EQ(MEM8(0x40ABC1), LO8(eax))) goto loc_002143E8; /* je: equal / zero */

loc_002143E3: ;
    _fs4 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    MEM8(0x40ABC2) = LO8(eax);

loc_002143E8: ;
    PUSH32(esp, 0); sub_00214329(); /* call 0x00214329 */

loc_002143ED: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002143F0
 * Original: 0x002143F0 - 0x0021445D (109 bytes, 36 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002143F0_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002143F0: ;
    /* cmp MEM8(0x40ABC1), 0 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    MEM8(0x40ABC3) = 8;
    if (CMP_NE(LO8(_fs0), 0)) goto loc_00214449; /* jne: not equal / not zero */

loc_00214401: ;
    esi = MEM32(esp + 0xC);
    ecx = esi;
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_0021440C: ;
    if (CMP_NE(MEM8(eax), 0)) goto loc_00214432; /* jne: not equal / not zero */

loc_00214411: ;
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(esi + 4));
    eax = eax & 0x7F;
    PUSH32(esp, eax);
    eax = MEM32(esi + 0xC);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216A64(); /* call 0x00216A64 */

loc_00214426: ;
    PUSH32(esp, esi);
    PUSH32(esp, 0);
    ecx = esi;
    PUSH32(esp, 0); sub_002143BD(); /* call 0x002143BD */

loc_00214430: ;
    goto loc_00214459;

loc_00214432: ;
    ecx = 0; /* xor self */
    SET_LO8(ecx, MEM8(esi + 4));
    PUSH32(esp, 1);
    PUSH32(esp, esi);
    ecx = ecx & 0xFFFFFF7Fu;
    PUSH32(esp, ecx);
    PUSH32(esp, eax);
    _fs2 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002160A9(); /* call 0x002160A9 */

loc_00214447: ;
    goto loc_00214459;

loc_00214449: ;
    ecx = MEM32(esp + 0xC);
    MEM8(0x40ABC2) = MEM8(0x40ABC2) & 0;
    _fs3 = (uint32_t)(MEM8(0x40ABC2)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214329(); /* call 0x00214329 */

loc_00214459: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_0021445D
 * Original: 0x0021445D - 0x002144C2 (101 bytes, 22 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021445D_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021445D: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40AC10);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00214468: ;
    eax = MEM32(esp + 4);
    MEM8(0x40ABC3) = 3;
    if (CMP_L(MEM32(eax + 4), 0)) goto loc_0021448C; /* jl: less (signed <) */

loc_00214479: ;
    /* cmp MEM8(0x40ABC1), 0 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    MEM32(0x40ABCC) = 0x213FF8;
    if (CMP_EQ(LO8(_fs0), 0)) goto loc_00214496; /* je: equal / zero */

loc_0021448C: ;
    MEM32(0x40ABCC) = 0x2143F0;

loc_00214496: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    MEM8(0x40ABC4) = 0x1C;
    MEM8(0x40ABC5) = 0x43;
    eax = MEM32(esi + 0xC);
    PUSH32(esp, 0x40ABC4);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_002144BA: ;
    MEM32(esi + 8) = MEM32(esi + 8) & 0;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002144C2
 * Original: 0x002144C2 - 0x002145F5 (307 bytes, 97 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002144C2_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002144C2: ;
    PUSH32(esp, ebp);
    ebp = esp;
    /* cmp MEM32(ebp + 8), 0x80000400u - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(ebp + 8)); /* flag operand kept for a later jcc */
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    esi = ecx;
    MEM8(0x40ABC3) = 7;
    if (CMP_NE(_fs0, 0x80000400u)) goto loc_002144E0; /* jne: not equal / not zero */

loc_002144DA: ;
    MEM32(esi + 0x10) = MEM32(esi + 0x10) & 0;
    goto loc_00214502;

loc_002144E0: ;
    SET_LO8(eax, MEM8(esi + 7));
    if (CMP_EQ(LO8(eax), 0xFF)) goto loc_00214502; /* je: equal / zero */

loc_002144E7: ;
    ecx = MEM32(esi + 0x10);
    ecx = MEM32(ecx + 0x14);
    eax = ZX8(LO8(eax));
    eax = MEM32(ecx + eax * 4);
    if (TEST_Z(eax, eax)) goto loc_00214502; /* je: equal / zero */

loc_002144F7: ;
    PUSH32(esp, 1);
    PUSH32(esp, MEM32(esi + 0x14));
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00211E96(); /* call 0x00211E96 */

loc_00214502: ;
    SET_LO8(ecx, MEM8(esi));
    if (CMP_EQ(LO8(ecx), 2)) goto loc_002145CC; /* je: equal / zero */

loc_0021450D: ;
    if (CMP_EQ(LO8(ecx), 1)) goto loc_002145CC; /* je: equal / zero */

loc_00214516: ;
    edi = MEM32(esi + 8);
    MEM32(esi + 8) = MEM32(esi + 8) & 0;
    /* cmp LO8(ecx), 5 - flags set for next jcc */
    eax = esi;
    ebx = 0x2141CC;
    if (CMP_NE(LO8(ecx), 5)) goto loc_00214582; /* jne: not equal / not zero */

loc_00214529: ;
    ecx = esi;
    _fs2 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213EA7(); /* call 0x00213EA7 */

loc_00214530: ;
    if (TEST_Z(eax, eax)) goto loc_00214579; /* je: equal / zero */

loc_00214534: ;
    edx = MEM32(0x40AC9C);

loc_0021453A: ;
    ecx = ZX8(MEM8(edx));
    edx = edx + ecx;
    if (CMP_NE(MEM8(edx + 1), 4)) goto loc_0021453A; /* jne: not equal / not zero */

loc_00214545: ;
    MEM32(0x40AC9C) = edx;
    SET_LO8(ecx, MEM8(edx + 2));
    MEM8(eax + 2) = LO8(ecx);
    edx = MEM32(0x40AC9C);
    SET_LO8(ecx, MEM8(edx + 5));
    MEM8(ebp + 9) = LO8(ecx);
    SET_LO8(ecx, MEM8(edx + 6));
    MEM8(ebp + 0xA) = LO8(ecx);
    SET_LO8(ecx, MEM8(edx + 7));
    MEM8(ebp + 0xB) = LO8(ecx);
    MEM8(ebp + 8) = 0x82;
    PUSH32(esp, MEM32(ebp + 8));
    ecx = eax;
    _fs3 = (uint32_t)(MEM8(edx + 1)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002145F5(); /* call 0x002145F5 */

loc_00214577: ;
    goto loc_002145EE;

loc_00214579: ;
    ecx = esi;
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_00214580: ;
    goto loc_0021459A;

loc_00214582: ;
    if (CMP_GE(MEM32(ebp + 8), 0)) goto loc_0021459A; /* jge: greater or equal (signed >=) */

loc_00214588: ;
    if (CMP_NE(MEM32(esi + 0x10), 0)) goto loc_00214595; /* jne: not equal / not zero */

loc_0021458E: ;
    MEM8(0x40ABC2) = MEM8(0x40ABC2) & 0;

loc_00214595: ;
    ebx = 0x2143F0;

loc_0021459A: ;
    MEM32(0x40ABD0) = eax;
    MEM8(0x40ABC4) = 0x1C;
    MEM8(0x40ABC5) = 0x43;
    MEM32(0x40ABCC) = ebx;
    MEM32(0x40ABD4) = edi;
    eax = MEM32(eax + 0xC);
    PUSH32(esp, 0x40ABC4);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_002145CA: ;
    goto loc_002145EE;

loc_002145CC: ;
    eax = 0; /* xor self */
    if (CMP_GE(MEM32(ebp + 8), eax)) goto loc_002145E7; /* jge: greater or equal (signed >=) */

loc_002145D3: ;
    if (CMP_NE(MEM32(esi + 0x10), eax)) goto loc_002145DE; /* jne: not equal / not zero */

loc_002145D8: ;
    MEM8(0x40ABC2) = MEM8(0x40ABC2) & LO8(eax);

loc_002145DE: ;
    PUSH32(esp, esi);
    PUSH32(esp, eax);
    _fs5 = (uint32_t)(MEM8(0x40ABC2)); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002143F0(); /* call 0x002143F0 */

loc_002145E5: ;
    goto loc_002145EE;

loc_002145E7: ;
    PUSH32(esp, esi);
    PUSH32(esp, eax);
    PUSH32(esp, 0); sub_002141CC(); /* call 0x002141CC */

loc_002145EE: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002145F5
 * Original: 0x002145F5 - 0x00214629 (52 bytes, 18 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002145F5_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002145F5: ;
    PUSH32(esp, esi);
    esi = ecx;
    PUSH32(esp, 0); sub_00215090(); /* call 0x00215090 */

loc_002145FD: ;
    if (CMP_EQ(MEM32(esi + 0x14), 0x20)) goto loc_00214619; /* je: equal / zero */

loc_00214603: ;
    PUSH32(esp, MEM32(esp + 8));
    _fs0 = (uint32_t)(MEM32(esi + 0x14)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213272(); /* call 0x00213272 */

loc_0021460C: ;
    /* test eax, eax - flags set for next jcc */
    MEM32(esi + 0x10) = eax;
    if (TEST_Z(eax, eax)) goto loc_00214619; /* je: equal / zero */

loc_00214613: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(eax + 8); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00214617: ;
    goto loc_00214625;

loc_00214619: ;
    ecx = esi;
    PUSH32(esp, 0x80000400u);
    PUSH32(esp, 0); sub_002144C2(); /* call 0x002144C2 */

loc_00214625: ;
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00214629
 * Original: 0x00214629 - 0x00214704 (219 bytes, 51 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214629(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214629: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, 0x40AC10);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00214635: ;
    edx = MEM32(esp + 8);
    ebx = 0; /* xor self */
    MEM8(0x40ABC3) = 2;
    if (CMP_L(MEM32(edx + 4), ebx)) goto loc_002146F6; /* jl: less (signed <) */

loc_0021464B: ;
    if (CMP_NE(MEM8(0x40ABC1), LO8(ebx))) goto loc_002146F6; /* jne: not equal / not zero */

loc_00214657: ;
    if (CMP_B(MEM32(edx + 0x14), 8)) goto loc_002146EF; /* jb: below (unsigned <) */

loc_00214661: ;
    SET_LO8(eax, MEM8(0x40AC4B));
    if (CMP_A(LO8(eax), 0x40)) goto loc_002146EF; /* ja: above (unsigned >) */

loc_0021466E: ;
    if (CMP_NE(MEM8(0x40AC45), 1)) goto loc_002146EF; /* jne: not equal / not zero */

loc_00214677: ;
    SET_LO8(ecx, MEM8(0x40AC44));
    if (CMP_EQ(LO8(ecx), 8)) goto loc_00214687; /* je: equal / zero */

loc_00214682: ;
    if (CMP_NE(LO8(ecx), 0x12)) goto loc_002146EF; /* jne: not equal / not zero */

loc_00214687: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    ecx = MEM32(esi + 0xC);
    MEM8(esi + 6) = LO8(eax);
    _fs0 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214023(); /* call 0x00214023 */

loc_00214697: ;
    MEM8(esi + 5) = LO8(eax);
    MEM32(0x40ABCC) = 0x21445D;
    MEM32(0x40ABDC) = ebx;
    MEM32(0x40ABD8) = ebx;
    MEM8(0x40ABEC) = LO8(ebx);
    MEM8(0x40ABED) = 5;
    SET_LO16(eax, ZX8(MEM8(esi + 5)));
    MEM16(0x40ABEE) = LO16(eax);
    MEM16(0x40ABF0) = LO16(ebx);
    MEM16(0x40ABF2) = LO16(ebx);
    PUSH32(esp, 0); sub_00213F85(); /* call 0x00213F85 */

loc_002146DB: ;
    eax = MEM32(esi + 0xC);
    PUSH32(esp, 0x40ABC4);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_002146EC: ;
    POP32(esp, esi);
    goto loc_00214700;

loc_002146EF: ;
    MEM32(edx + 4) = 0x80000600u;

loc_002146F6: ;
    PUSH32(esp, MEM32(esp + 0xC));
    PUSH32(esp, edx);
    PUSH32(esp, 0); sub_0021445D(); /* call 0x0021445D */

loc_00214700: ;
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00214704
 * Original: 0x00214704 - 0x00214841 (317 bytes, 94 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214704_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00214704: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, 0x40AC10);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00214714: ;
    ecx = MEM32(ebp + 8);
    ebx = 0; /* xor self */
    MEM8(0x40ABC3) = 6;
    if (CMP_L(MEM32(ecx + 4), ebx)) goto loc_00214832; /* jl: less (signed <) */

loc_00214729: ;
    if (CMP_NE(MEM8(0x40ABC1), LO8(ebx))) goto loc_00214832; /* jne: not equal / not zero */

loc_00214735: ;
    esi = MEM32(ebp + 0xC);
    _fs0 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    MEM32(esi + 0x18) = ebx;
    eax = 0x40AC4C;

loc_00214740: ;
    edx = ZX8(MEM8(eax));
    eax = eax + edx;
    if (CMP_AE(eax, 0x40AC9C)) goto loc_00214821; /* jae: above or equal (unsigned >=) */

loc_00214750: ;
    if (CMP_EQ(MEM8(eax), 0)) goto loc_00214821; /* je: equal / zero */

loc_00214759: ;
    if (CMP_NE(MEM8(eax + 1), 4)) goto loc_00214740; /* jne: not equal / not zero */

loc_0021475F: ;
    /* cmp MEM8(0x40AC50), 1 - flags set for next jcc */
    _fs2 = (uint32_t)(MEM8(0x40AC50)); /* flag operand kept for a later jcc */
    MEM32(0x40AC9C) = eax;
    if (CMP_EQ(LO8(_fs2), 1)) goto loc_002147EC; /* je: equal / zero */

loc_0021476D: ;
    if (CMP_EQ(MEM8(0x40AC3B), 0)) goto loc_002147EC; /* je: equal / zero */

loc_00214776: ;
    MEM8(esi) = 4;
    MEM8(esi + 2) = 0x80;
    if (CMP_BE(MEM8(0x40AC50), 0)) goto loc_002147DD; /* jbe: below or equal (unsigned <=) */

loc_00214786: ;
    eax = ZX8(MEM8(0x40AC3B));
    if (CMP_BE(eax, ebx)) goto loc_002147DD; /* jbe: below or equal (unsigned <=) */

loc_00214791: ;
    ecx = 0x40ABC0;
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002131C5(); /* call 0x002131C5 */

loc_0021479B: ;
    if (TEST_Z(eax, eax)) goto loc_002147DD; /* je: equal / zero */

loc_0021479F: ;
    MEM8(eax) = 5;
    SET_LO8(ecx, MEM8(esi + 4));
    SET_LO8(ecx, LO8(ecx) & 0x80);
    SET_LO8(edx, LO8(ebx));
    SET_LO8(edx, LO8(edx) + 1);
    SET_LO8(ecx, LO8(ecx) | LO8(edx));
    MEM8(eax + 4) = LO8(ecx);
    SET_LO8(ecx, MEM8(esi + 5));
    MEM8(eax + 5) = LO8(ecx);
    ecx = MEM32(esi + 8);
    MEM32(eax + 8) = ecx;
    ecx = MEM32(esi + 0xC);
    MEM32(eax + 0xC) = ecx;
    SET_LO8(ecx, MEM8(esi + 6));
    MEM8(eax + 6) = LO8(ecx);
    PUSH32(esp, eax);
    ecx = esi;
    _fs5 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214E56(); /* call 0x00214E56 */

loc_002147D1: ;
    eax = ZX8(MEM8(0x40AC50));
    ebx++;
    if (CMP_B(ebx, eax)) goto loc_00214786; /* jb: below (unsigned <) */

loc_002147DD: ;
    MEM32(esi + 8) = MEM32(esi + 8) & 0;
    ecx = esi;
    _fs7 = (uint32_t)(MEM32(esi + 8)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213E90(); /* call 0x00213E90 */

loc_002147E8: ;
    esi = eax;
    goto loc_002147EF;

loc_002147EC: ;
    MEM8(esi) = 3;

loc_002147EF: ;
    eax = MEM32(0x40AC9C);
    SET_LO8(eax, MEM8(eax + 2));
    MEM8(esi + 2) = LO8(eax);
    eax = MEM32(0x40AC9C);
    SET_LO8(ecx, MEM8(eax + 5));
    MEM8(ebp + 0xD) = LO8(ecx);
    SET_LO8(ecx, MEM8(eax + 6));
    SET_LO8(eax, MEM8(eax + 7));
    MEM8(ebp + 0xE) = LO8(ecx);
    MEM8(ebp + 0xF) = LO8(eax);
    MEM8(ebp + 0xC) = 0x82;
    PUSH32(esp, MEM32(ebp + 0xC));
    ecx = esi;
    PUSH32(esp, 0); sub_002145F5(); /* call 0x002145F5 */

loc_0021481F: ;
    goto loc_0021483B;

loc_00214821: ;
    MEM8(0x40ABC2) = MEM8(0x40ABC2) & 0;
    MEM32(ecx + 4) = 0x80000400u;
    PUSH32(esp, esi);
    goto loc_00214835;

loc_00214832: ;
    _fs8 = (uint32_t)(MEM8(0x40ABC2)); /* flag operand kept for a later jcc */
    PUSH32(esp, MEM32(ebp + 0xC));

loc_00214835: ;
    PUSH32(esp, ecx);
    PUSH32(esp, 0); sub_0021445D(); /* call 0x0021445D */

loc_0021483B: ;
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00214841
 * Original: 0x00214841 - 0x0021493E (253 bytes, 59 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214841_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00214841: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    esi = ecx;
    edi = MEM32(esi + 0xC);
    ebx = 0; /* xor self */
    edi = edi + 0x18;
    /* cmp MEM8(0x40ABC1), LO8(ebx) - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    MEM8(0x40ABC3) = 1;
    if (CMP_EQ(LO8(_fs0), LO8(_fs1))) goto loc_00214869; /* je: equal / zero */

loc_0021485D: ;
    PUSH32(esp, esi);
    PUSH32(esp, ebx);
    PUSH32(esp, 0); sub_002143F0(); /* call 0x002143F0 */

loc_00214864: ;
    goto loc_0021493A;

loc_00214869: ;
    PUSH32(esp, ebp);
    MEM8(0x40ABC4) = 0x20;
    MEM8(0x40ABC5) = 2;
    MEM32(0x40ABCC) = ebx;
    MEM8(0x40ABD9) = LO8(ebx);
    MEM8(0x40ABDA) = LO8(ebx);
    MEM8(0x40ABDB) = LO8(ebx);
    MEM16(0x40ABE0) = 8;
    SET_LO8(eax, MEM8(esi + 4));
    ebp = 0x40ABC4;
    PUSH32(esp, ebp);
    SET_LO8(eax, LO8(eax) >> 7);
    PUSH32(esp, edi);
    MEM8(0x40ABE2) = LO8(eax);
    MEM8(0x40ABD8) = LO8(ebx);
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_002148B6: ;
    eax = MEM32(0x40ABD4);
    MEM32(esi + 8) = eax;
    MEM8(0x40ABC4) = 0x30;
    MEM8(0x40ABC5) = 0x40;
    MEM32(0x40ABCC) = 0x214629;
    MEM32(0x40ABD0) = esi;
    eax = MEM32(esi + 8);
    PUSH32(esp, 8);
    MEM32(0x40ABD4) = eax;
    POP32(esp, eax);
    MEM32(0x40ABDC) = 0x40AC44;
    MEM32(0x40ABD8) = eax;
    MEM8(0x40ABE0) = 2;
    MEM8(0x40ABE1) = LO8(ebx);
    MEM8(0x40ABE2) = LO8(ebx);
    MEM8(0x40ABEC) = 0x80;
    MEM8(0x40ABED) = 6;
    MEM16(0x40ABEE) = 0x100;
    MEM16(0x40ABF0) = LO16(ebx);
    MEM16(0x40ABF2) = LO16(eax);
    PUSH32(esp, 0); sub_00213F85(); /* call 0x00213F85 */

loc_00214932: ;
    PUSH32(esp, ebp);
    PUSH32(esp, edi);
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_00214939: ;
    POP32(esp, ebp);

loc_0021493A: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_0021493E
 * Original: 0x0021493E - 0x002149F7 (185 bytes, 43 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021493E_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_0021493E: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, 0x40AC10);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021494C: ;
    eax = MEM32(ebp + 8);
    edx = 0; /* xor self */
    MEM8(0x40ABC3) = 5;
    if (CMP_L(MEM32(eax + 4), edx)) goto loc_0021497F; /* jl: less (signed <) */

loc_0021495D: ;
    if (CMP_NE(MEM8(0x40ABC1), LO8(edx))) goto loc_0021497F; /* jne: not equal / not zero */

loc_00214965: ;
    SET_LO16(ecx, MEM16(0x40AC4E));
    if (CMP_BE(LO16(ecx), 0x50)) goto loc_0021498C; /* jbe: below or equal (unsigned <=) */

loc_00214972: ;
    MEM8(0x40ABC2) = LO8(edx);
    MEM32(eax + 4) = 0x80000400u;

loc_0021497F: ;
    PUSH32(esp, MEM32(ebp + 0xC));
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(LO16(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021445D(); /* call 0x0021445D */

loc_00214988: ;
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

loc_0021498C: ;
    ecx = ZX16(LO16(ecx));
    if (CMP_EQ(ecx, MEM32(eax + 0x14))) goto loc_0021499D; /* je: equal / zero */

loc_00214994: ;
    MEM32(eax + 4) = 0x80000000u;
    goto loc_0021497F;

loc_0021499D: ;
    SET_LO16(eax, ZX8(MEM8(0x40AC51)));
    MEM32(0x40ABCC) = 0x214704;
    MEM32(0x40ABDC) = edx;
    MEM32(0x40ABD8) = edx;
    MEM8(0x40ABEC) = LO8(edx);
    MEM8(0x40ABED) = 9;
    MEM16(0x40ABEE) = LO16(eax);
    MEM16(0x40ABF0) = LO16(edx);
    MEM16(0x40ABF2) = LO16(edx);
    _fs1 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(MEM32(eax + 0x14)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213F85(); /* call 0x00213F85 */

loc_002149E1: ;
    eax = MEM32(ebp + 0xC);
    eax = MEM32(eax + 0xC);
    PUSH32(esp, 0x40ABC4);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_002149F5: ;
    goto loc_00214988;

}

/**
 * sub_002149F7
 * Original: 0x002149F7 - 0x00214B42 (331 bytes, 83 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002149F7_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002149F7: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    ebx = 0; /* xor self */
    /* cmp MEM8(0x40ABC1), LO8(ebx) - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(0x40ABC1)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    esi = edx;
    MEM8(0x40ABC3) = 4;
    if (CMP_EQ(LO8(_fs0), LO8(_fs1))) goto loc_00214A1C; /* je: equal / zero */

loc_00214A10: ;
    PUSH32(esp, esi);
    PUSH32(esp, ebx);
    PUSH32(esp, 0); sub_002143F0(); /* call 0x002143F0 */

loc_00214A17: ;
    goto loc_00214B3E;

loc_00214A1C: ;
    SET_LO8(eax, MEM8(0x40AC48));
    if (CMP_EQ(LO8(eax), LO8(ebx))) goto loc_00214A59; /* je: equal / zero */

loc_00214A25: ;
    /* cmp LO8(eax), 9 - flags set for next jcc */
    SET_LO8(eax, (CMP_NE(LO8(eax), 9)) ? 1 : 0); /* setne */
    SET_LO8(eax, LO8(eax) + 1);
    MEM8(esi) = LO8(eax);
    SET_LO8(eax, MEM8(0x40AC48));
    MEM8(ebp + -3) = LO8(eax);
    SET_LO8(eax, MEM8(0x40AC49));
    MEM8(ebp + -2) = LO8(eax);
    SET_LO8(eax, MEM8(0x40AC4A));
    MEM8(ebp + -1) = LO8(eax);
    MEM8(ebp + -4) = 0x81;
    PUSH32(esp, MEM32(ebp + -4));
    ecx = esi;
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002145F5(); /* call 0x002145F5 */

loc_00214A54: ;
    goto loc_00214B3E;

loc_00214A59: ;
    SET_LO16(eax, ZX8(MEM8(0x40AC4B)));
    MEM16(0x40ABE0) = LO16(eax);
    MEM8(0x40ABC4) = 0x20;
    MEM8(0x40ABC5) = 2;
    MEM32(0x40ABCC) = ebx;
    MEM8(0x40ABD9) = LO8(ebx);
    MEM8(0x40ABDA) = LO8(ebx);
    MEM8(0x40ABDB) = LO8(ebx);
    SET_LO8(eax, MEM8(esi + 4));
    SET_LO8(eax, LO8(eax) >> 7);
    MEM8(0x40ABE2) = LO8(eax);
    SET_LO8(eax, MEM8(esi + 5));
    PUSH32(esp, edi);
    MEM8(0x40ABD8) = LO8(eax);
    eax = MEM32(esi + 0xC);
    edi = 0x40ABC4;
    PUSH32(esp, edi);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_00214AB3: ;
    eax = MEM32(0x40ABD4);
    MEM32(esi + 8) = eax;
    MEM8(0x40ABC4) = 0x30;
    MEM8(0x40ABC5) = 0x40;
    MEM32(0x40ABCC) = 0x21493E;
    MEM32(0x40ABD0) = esi;
    eax = MEM32(esi + 8);
    PUSH32(esp, 0x50);
    MEM32(0x40ABD4) = eax;
    POP32(esp, eax);
    MEM32(0x40ABDC) = 0x40AC4C;
    MEM32(0x40ABD8) = eax;
    MEM8(0x40ABE0) = 2;
    MEM8(0x40ABE1) = 1;
    MEM8(0x40ABE2) = LO8(ebx);
    MEM8(0x40ABEC) = 0x80;
    MEM8(0x40ABED) = 6;
    MEM16(0x40ABEE) = 0x200;
    MEM16(0x40ABF0) = LO16(ebx);
    MEM16(0x40ABF2) = LO16(eax);
    PUSH32(esp, 0); sub_00213F85(); /* call 0x00213F85 */

loc_00214B30: ;
    eax = MEM32(esi + 0xC);
    PUSH32(esp, edi);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_00214B3D: ;
    POP32(esp, edi);

loc_00214B3E: ;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00214B42
 * Original: 0x00214B42 - 0x00214B96 (84 bytes, 25 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214B42(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214B42: ;
    eax = ZX8(MEM8(0x40AC38));
    eax = eax - 0;
    if ((eax == 0)) goto loc_00214B8E; /* je: equal / zero */

loc_00214B4E: ;
    eax--;
    if ((eax == 0)) goto loc_00214B76; /* je: equal / zero */

loc_00214B51: ;
    eax--;
    if ((eax == 0)) goto loc_00214B69; /* je: equal / zero */

loc_00214B54: ;
    eax--;
    if ((eax != 0)) goto loc_00214B93; /* jne: not equal / not zero */

loc_00214B57: ;
    edx = MEM32(0x40AC40);
    ecx = 0x40ABC4;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002149F7(); /* call 0x002149F7 */

loc_00214B67: ;
    goto loc_00214B93;

loc_00214B69: ;
    ecx = MEM32(0x40AC40);
    PUSH32(esp, 0); sub_00214841(); /* call 0x00214841 */

loc_00214B74: ;
    goto loc_00214B93;

loc_00214B76: ;
    eax = MEM32(0x40AC40);
    eax = MEM32(eax + 0xC);
    PUSH32(esp, 0x40ABC4);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215B40(); /* call 0x00215B40 */

loc_00214B8C: ;
    goto loc_00214B93;

loc_00214B8E: ;
    PUSH32(esp, 0); sub_0021409D(); /* call 0x0021409D */

loc_00214B93: ;
    esp += 20; return; /* ret 16 */

}

/**
 * sub_00214B96
 * Original: 0x00214B96 - 0x00214BA7 (17 bytes, 5 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214B96(void)
{

loc_00214B96: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    PUSH32(esp, 0);
    PUSH32(esp, MEM32(esp + 0x10));
    { uint32_t _icall_t = MEM32(0x21844C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00214BA4: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00214BA7
 * Original: 0x00214BA7 - 0x00214BBA (19 bytes, 6 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214BA7_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_00214BA7: ;
    eax = MEM32(ecx + 0xC);
    PUSH32(esp, MEM32(esp + 4));
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215B40(); /* call 0x00215B40 */

loc_00214BB7: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00214BBA
 * Original: 0x00214BBA - 0x00214BBE (4 bytes, 2 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214BBA_gen(void)
{

loc_00214BBA: ;
    eax = MEM32(ecx + 0x1C);
    esp += 4; return; /* ret */

}

/**
 * sub_00214BBE
 * Original: 0x00214BBE - 0x00214BCB (13 bytes, 4 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214BBE_gen(void)
{

loc_00214BBE: ;
    edx = MEM32(esp + 4);
    eax = MEM32(ecx + 0x1C);
    MEM32(ecx + 0x1C) = edx;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00214BCB
 * Original: 0x00214BCB - 0x00214BCF (4 bytes, 2 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214BCB_gen(void)
{

loc_00214BCB: ;
    SET_LO8(eax, MEM8(ecx + 2));
    esp += 4; return; /* ret */

}

/**
 * sub_00214BCF
 * Original: 0x00214BCF - 0x00214BD9 (10 bytes, 3 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214BCF_gen(void)
{

loc_00214BCF: ;
    SET_LO8(eax, MEM8(esp + 4));
    MEM8(ecx + 7) = LO8(eax);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00214BD9
 * Original: 0x00214BD9 - 0x00214C47 (110 bytes, 36 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214BD9_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214BD9: ;
    eax = MEM32(esp + 4);
    ecx = 0xC000000Fu;
    if (CMP_G(eax, ecx)) goto loc_00214C26; /* jg: greater (signed >) */

loc_00214BE6: ;
    if (CMP_EQ(eax, ecx)) goto loc_00214C1F; /* je: equal / zero */

loc_00214BE8: ;
    if (CMP_EQ(eax, 0x80000000u)) goto loc_00214C0B; /* je: equal / zero */

loc_00214BEF: ;
    if (CMP_EQ(eax, 0x80000100u)) goto loc_00214C1A; /* je: equal / zero */

loc_00214BF6: ;
    if (CMP_EQ(eax, 0x80000800u)) goto loc_00214C13; /* je: equal / zero */

loc_00214BFD: ;
    if (CMP_LE(eax, 0xBFFFFFFFu)) goto loc_00214C38; /* jle: less or equal (signed <=) */

loc_00214C04: ;
    if (CMP_G(eax, 0xC000000Eu)) goto loc_00214C38; /* jg: greater (signed >) */

loc_00214C0B: ;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = 0x45D;

loc_00214C10: ;
    esp += 8; return; /* ret 4 */

loc_00214C13: ;
    eax = 0x5AA;
    goto loc_00214C10;

loc_00214C1A: ;
    PUSH32(esp, 0xE);

loc_00214C1C: ;
    POP32(esp, eax);
    goto loc_00214C10;

loc_00214C1F: ;
    eax = 0x4C7;
    goto loc_00214C10;

loc_00214C26: ;
    if (CMP_EQ(eax, 0xC0000010u)) goto loc_00214C0B; /* je: equal / zero */

loc_00214C2D: ;
    if (TEST_Z(eax, eax)) goto loc_00214C43; /* je: equal / zero */

loc_00214C31: ;
    if (CMP_EQ(eax, 0x40000000)) goto loc_00214C3C; /* je: equal / zero */

loc_00214C38: ;
    PUSH32(esp, 0x1F);
    goto loc_00214C1C;

loc_00214C3C: ;
    eax = 0x3E5;
    goto loc_00214C10;

loc_00214C43: ;
    eax = 0; /* xor self */
    goto loc_00214C10;

}

/**
 * sub_00214C47
 * Original: 0x00214C47 - 0x00214CB3 (108 bytes, 33 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214C47_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214C47: ;
    eax = MEM32(esp + 4);
    ecx = 0xC000000Fu;
    if (CMP_G(eax, ecx)) goto loc_00214C8F; /* jg: greater (signed >) */

loc_00214C54: ;
    if (CMP_EQ(eax, ecx)) goto loc_00214C88; /* je: equal / zero */

loc_00214C56: ;
    if (CMP_EQ(eax, 0x80000000u)) goto loc_00214C79; /* je: equal / zero */

loc_00214C5D: ;
    if (CMP_EQ(eax, 0x80000100u)) goto loc_00214C81; /* je: equal / zero */

loc_00214C64: ;
    if (CMP_EQ(eax, 0x80000800u)) goto loc_00214C81; /* je: equal / zero */

loc_00214C6B: ;
    if (CMP_LE(eax, 0xBFFFFFFFu)) goto loc_00214CA1; /* jle: less or equal (signed <=) */

loc_00214C72: ;
    if (CMP_G(eax, 0xC000000Eu)) goto loc_00214CA1; /* jg: greater (signed >) */

loc_00214C79: ;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = 0xC0000185u;

loc_00214C7E: ;
    esp += 8; return; /* ret 4 */

loc_00214C81: ;
    eax = 0xC000009Au;
    goto loc_00214C7E;

loc_00214C88: ;
    eax = 0xC0000120u;
    goto loc_00214C7E;

loc_00214C8F: ;
    if (CMP_EQ(eax, 0xC0000010u)) goto loc_00214C79; /* je: equal / zero */

loc_00214C96: ;
    if (TEST_Z(eax, eax)) goto loc_00214CAF; /* je: equal / zero */

loc_00214C9A: ;
    if (CMP_EQ(eax, 0x40000000)) goto loc_00214CA8; /* je: equal / zero */

loc_00214CA1: ;
    eax = 0xC0000001u;
    goto loc_00214C7E;

loc_00214CA8: ;
    eax = 0x103;
    goto loc_00214C7E;

loc_00214CAF: ;
    eax = 0; /* xor self */
    goto loc_00214C7E;

}

/**
 * sub_00214CB3
 * Original: 0x00214CB3 - 0x00214CB9 (6 bytes, 2 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214CB3_gen(void)
{

loc_00214CB3: ;
    eax = MEM32(0x40AC9C);
    esp += 4; return; /* ret */

}

/**
 * sub_00214CB9
 * Original: 0x00214CB9 - 0x00214D2F (118 bytes, 49 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214CB9_gen(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00214CB9: ;
    PUSH32(esp, ebp);
    ebp = esp;
    ecx = MEM32(0x40AC9C);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = ZX16(MEM16(0x40AC4E));
    PUSH32(esp, edi);
    esi = esi + 0x40AC4C;
    edi = 0; /* xor self */

loc_00214CD4: ;
    SET_LO8(edx, MEM8(ecx));
    if (TEST_Z(LO8(edx), LO8(edx))) goto loc_00214D26; /* je: equal / zero */

loc_00214CDA: ;
    eax = ZX8(LO8(edx));
    ecx = ecx + eax;
    if (CMP_AE(ecx, esi)) goto loc_00214D26; /* jae: above or equal (unsigned >=) */

loc_00214CE3: ;
    SET_LO8(eax, MEM8(ecx + 1));
    if (CMP_NE(LO8(eax), 5)) goto loc_00214D1E; /* jne: not equal / not zero */

loc_00214CEA: ;
    SET_LO8(edx, MEM8(ecx + 3));
    SET_LO8(edx, LO8(edx) & 3);
    if (CMP_NE(LO8(edx), MEM8(ebp + 8))) goto loc_00214D1E; /* jne: not equal / not zero */

loc_00214CF5: ;
    if (CMP_EQ(MEM8(ebp + 8), 0)) goto loc_00214D1E; /* je: equal / zero */

loc_00214CFB: ;
    edx = 0; /* xor self */
    SET_LO8(edx, MEM8(ecx + 2));
    ebx = 0; /* xor self */
    edx = edx >> 7;
    edx = ~edx;
    edx = edx & 1;
    /* cmp MEM8(ebp + 0xC), LO8(ebx) - flags set for next jcc */
    SET_LO8(ebx, (CMP_EQ(MEM8(ebp + 0xC), LO8(ebx))) ? 1 : 0); /* sete */
    if (CMP_NE(edx, ebx)) goto loc_00214D1E; /* jne: not equal / not zero */

loc_00214D14: ;
    SET_LO8(edx, MEM8(ebp + 0x10));
    MEM8(ebp + 0x10) = MEM8(ebp + 0x10) - 1;
    if (TEST_Z(LO8(edx), LO8(edx))) goto loc_00214D24; /* je: equal / zero */

loc_00214D1E: ;
    if (CMP_NE(LO8(eax), 4)) goto loc_00214CD4; /* jne: not equal / not zero */

loc_00214D22: ;
    goto loc_00214D26;

loc_00214D24: ;
    edi = ecx;

loc_00214D26: ;
    eax = edi;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 16; return; /* ret 12 */

}

/**
 * sub_00214D2F
 * Original: 0x00214D2F - 0x00214D33 (4 bytes, 2 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214D2F_gen(void)
{

loc_00214D2F: ;
    eax = MEM32(ecx + 0x14);
    esp += 4; return; /* ret */

}

/**
 * sub_00214D33
 * Original: 0x00214D33 - 0x00214DB9 (134 bytes, 49 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214D33_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214D33: ;
    PUSH32(esp, ebx);
    PUSH32(esp, edi);
    edi = ecx;
    ebx = 0; /* xor self */
    if (CMP_NE(MEM8(edi), 5)) goto loc_00214D61; /* jne: not equal / not zero */

loc_00214D3E: ;
    _fs0 = (uint32_t)(MEM8(edi)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_00214D43: ;
    ebx = eax;
    eax = MEM32(ebx + 8);
    if (TEST_Z(eax, eax)) goto loc_00214D61; /* je: equal / zero */

loc_00214D4C: ;
    MEM32(edi + 8) = eax;
    eax = MEM32(esp + 0xC);
    MEM32(eax + 4) = MEM32(eax + 4) & 0;
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(MEM32(eax + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00214D5D: ;
    eax = 0; /* xor self */
    goto loc_00214DB4;

loc_00214D61: ;
    SET_LO8(eax, MEM8(edi + 5));
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    MEM8(esi + 0x15) = MEM8(esi + 0x15) & 0;
    MEM8(esi + 0x16) = MEM8(esi + 0x16) & 0;
    MEM8(esi + 0x14) = LO8(eax);
    SET_LO16(eax, ZX8(MEM8(edi + 6)));
    MEM16(esi + 0x1C) = LO16(eax);
    SET_LO8(eax, MEM8(edi + 4));
    MEM32(esi + 0x18) = MEM32(esi + 0x18) & 0;
    SET_LO8(eax, LO8(eax) >> 7);
    MEM8(esi + 0x1E) = LO8(eax);
    MEM8(esi + 1) = 2;
    eax = MEM32(edi + 0xC);
    PUSH32(esp, esi);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_00214D9B: ;
    if (TEST_S(eax, eax)) goto loc_00214DAF; /* jl: less (signed <) */

loc_00214D9F: ;
    /* test ebx, ebx - flags set for next jcc */
    ecx = MEM32(esi + 0x10);
    MEM32(edi + 8) = ecx;
    if (TEST_Z(ebx, ebx)) goto loc_00214DAF; /* je: equal / zero */

loc_00214DA9: ;
    ecx = MEM32(esi + 0x10);
    MEM32(ebx + 8) = ecx;

loc_00214DAF: ;
    MEM32(esi + 0x10) = MEM32(esi + 0x10) & 0;
    _fs3 = (uint32_t)(MEM32(esi + 0x10)); /* flag operand kept for a later jcc */
    POP32(esp, esi);

loc_00214DB4: ;
    POP32(esp, edi);
    POP32(esp, ebx);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00214DB9
 * Original: 0x00214DB9 - 0x00214E25 (108 bytes, 38 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214DB9_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214DB9: ;
    PUSH32(esp, esi);
    esi = ecx;
    PUSH32(esp, edi);
    edi = MEM32(esi + 8);
    MEM32(esi + 8) = MEM32(esi + 8) & 0;
    if (CMP_NE(MEM8(esi), 5)) goto loc_00214DF2; /* jne: not equal / not zero */

loc_00214DC9: ;
    _fs0 = (uint32_t)(MEM8(esi)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_00214DCE: ;
    ecx = eax;
    PUSH32(esp, 0); sub_00213E90(); /* call 0x00213E90 */

loc_00214DD5: ;
    goto loc_00214DE3;

loc_00214DD7: ;
    if (CMP_EQ(MEM32(eax + 8), edi)) goto loc_00214E13; /* je: equal / zero */

loc_00214DDC: ;
    ecx = eax;
    _fs1 = (uint32_t)(MEM32(eax + 8)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(edi); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213EA7(); /* call 0x00213EA7 */

loc_00214DE3: ;
    if (TEST_NZ(eax, eax)) goto loc_00214DD7; /* jne: not equal / not zero */

loc_00214DE7: ;
    ecx = esi;
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_00214DEE: ;
    MEM32(eax + 8) = MEM32(eax + 8) & 0;

loc_00214DF2: ;
    eax = MEM32(esp + 0xC);
    MEM32(eax + 0x18) = MEM32(eax + 0x18) & 0;
    PUSH32(esp, eax);
    MEM8(eax + 1) = 0x43;
    MEM32(eax + 0x10) = edi;
    eax = MEM32(esi + 0xC);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_00214E0E: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

loc_00214E13: ;
    eax = MEM32(esp + 0xC);
    MEM32(eax + 4) = MEM32(eax + 4) & 0;
    PUSH32(esp, eax);
    _fs5 = (uint32_t)(MEM32(eax + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00214E21: ;
    eax = 0; /* xor self */
    goto loc_00214E0E;

}

/**
 * sub_00214E25
 * Original: 0x00214E25 - 0x00214E56 (49 bytes, 19 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214E25_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214E25: ;
    PUSH32(esp, 0); sub_00213E90(); /* call 0x00213E90 */

loc_00214E2A: ;
    if (TEST_Z(eax, eax)) goto loc_00214E53; /* je: equal / zero */

loc_00214E2E: ;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = ZX8(MEM8(esp + 0xC));
    esi = 0xFFFFFF7Fu;
    edi = edi & esi;

loc_00214E3C: ;
    ecx = ZX8(MEM8(eax + 4));
    ecx = ecx & esi;
    if (CMP_EQ(ecx, edi)) goto loc_00214E51; /* je: equal / zero */

loc_00214E46: ;
    ecx = eax;
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(edi); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213EA7(); /* call 0x00213EA7 */

loc_00214E4D: ;
    if (TEST_NZ(eax, eax)) goto loc_00214E3C; /* jne: not equal / not zero */

loc_00214E51: ;
    POP32(esp, edi);
    POP32(esp, esi);

loc_00214E53: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00214E56
 * Original: 0x00214E56 - 0x00214E9E (72 bytes, 25 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214E56_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00214E56: ;
    eax = MEM32(esp + 4);
    PUSH32(esp, ebx);
    ebx = eax;
    ebx = ebx - MEM32(0x40ACA0);
    PUSH32(esp, esi);
    esi = ecx;
    MEM8(eax + 3) = 0x80;
    ecx = ecx - MEM32(0x40ACA0);
    ebx = (uint32_t)((int32_t)ebx >> 5);
    ecx = (uint32_t)((int32_t)ecx >> 5);
    MEM8(eax + 1) = LO8(ecx);
    ecx = esi;
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213E90(); /* call 0x00213E90 */

loc_00214E80: ;
    if (TEST_NZ(eax, eax)) goto loc_00214E90; /* jne: not equal / not zero */

loc_00214E84: ;
    MEM8(esi + 2) = LO8(ebx);
    goto loc_00214E99;

loc_00214E89: ;
    ecx = eax;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213EA7(); /* call 0x00213EA7 */

loc_00214E90: ;
    if (CMP_NE(MEM8(eax + 3), 0x80)) goto loc_00214E89; /* jne: not equal / not zero */

loc_00214E96: ;
    _fs2 = (uint32_t)(MEM8(eax + 3)); /* flag operand kept for a later jcc */
    MEM8(eax + 3) = LO8(ebx);

loc_00214E99: ;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00214E9E
 * Original: 0x00214E9E - 0x00214EFA (92 bytes, 40 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214E9E_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00214E9E: ;
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    ebp = ecx;
    PUSH32(esp, 0); sub_00213E90(); /* call 0x00213E90 */

loc_00214EA9: ;
    esi = MEM32(esp + 0x14);
    edi = eax;
    /* cmp edi, esi - flags set for next jcc */
    SET_LO8(ebx, 1);
    if (CMP_NE(edi, esi)) goto loc_00214EC3; /* jne: not equal / not zero */

loc_00214EB5: ;
    SET_LO8(eax, MEM8(esi + 3));
    /* cmp LO8(eax), 0x80 - flags set for next jcc */
    MEM8(ebp + 2) = LO8(eax);
    if (CMP_NE(LO8(eax), 0x80)) goto loc_00214EE9; /* jne: not equal / not zero */

loc_00214EBF: ;
    SET_LO8(ebx, 0); /* xor self */
    goto loc_00214EE9;

loc_00214EC3: ;
    if (TEST_Z(edi, edi)) goto loc_00214EE9; /* je: equal / zero */

loc_00214EC7: ;
    ecx = edi;
    PUSH32(esp, 0); sub_00213EA7(); /* call 0x00213EA7 */

loc_00214ECE: ;
    if (CMP_EQ(eax, esi)) goto loc_00214EDF; /* je: equal / zero */

loc_00214ED2: ;
    ecx = edi;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213EA7(); /* call 0x00213EA7 */

loc_00214ED9: ;
    edi = eax;
    if (TEST_NZ(edi, edi)) goto loc_00214EC7; /* jne: not equal / not zero */

loc_00214EDF: ;
    if (TEST_Z(edi, edi)) goto loc_00214EE9; /* je: equal / zero */

loc_00214EE3: ;
    SET_LO8(eax, MEM8(esi + 3));
    MEM8(edi + 3) = LO8(eax);

loc_00214EE9: ;
    POP32(esp, edi);
    MEM8(esi + 3) = 0x80;
    MEM8(esi + 1) = 0x80;
    POP32(esp, esi);
    POP32(esp, ebp);
    SET_LO8(eax, LO8(ebx));
    POP32(esp, ebx);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00214EFA
 * Original: 0x00214EFA - 0x00214F61 (103 bytes, 37 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214EFA_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00214EFA: ;
    eax = MEM32(esp + 4);
    edx = MEM32(eax + 4);
    edx = ZX8(MEM8(edx + 4));
    edx = edx & 0x7F;
    edx--;
    /* cmp edx, 4 - flags set for next jcc */
    MEM32(ecx + 0x14) = edx;
    if (CMP_L(edx, 4)) goto loc_00214F1A; /* jl: less (signed <) */

loc_00214F11: ;
    MEM32(ecx + 0x14) = 0x20;
    goto loc_00214F5E;

loc_00214F1A: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    edx = edx ^ 2;
    MEM32(ecx + 0x14) = edx;
    PUSH32(esp, edi);
    edi = MEM32(eax + esi * 4);
    if (CMP_NE(MEM8(edi), 1)) goto loc_00214F3C; /* jne: not equal / not zero */

loc_00214F2E: ;
    if (CMP_EQ(esi, 1)) goto loc_00214F5C; /* je: equal / zero */

loc_00214F33: ;
    MEM32(ecx + 0x14) = 0x20;
    goto loc_00214F5C;

loc_00214F3C: ;
    if (CMP_BE(esi, 1)) goto loc_00214F5C; /* jbe: below or equal (unsigned <=) */

loc_00214F41: ;
    eax = MEM32(eax + 8);
    eax = ZX8(MEM8(eax + 4));
    eax = eax & 0x7F;
    eax--;
    if (CMP_A(eax, 3)) goto loc_00214F33; /* ja: above (unsigned >) */

loc_00214F51: ;
    if (CMP_NE(eax, 2)) goto loc_00214F5C; /* jne: not equal / not zero */

loc_00214F56: ;
    edx = edx + 0x10;
    MEM32(ecx + 0x14) = edx;

loc_00214F5C: ;
    POP32(esp, edi);
    POP32(esp, esi);

loc_00214F5E: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00214F61
 * Original: 0x00214F61 - 0x0021504E (237 bytes, 90 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00214F61_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00214F61: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x14;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(ebp + 8);
    SET_LO8(eax, MEM8(esi + 1));
    ebx = 0; /* xor self */
    /* test LO8(eax), 0x40 - flags set for next jcc */
    MEM8(ebp + -1) = LO8(ebx);
    if (TEST_Z(LO8(eax), 0x40)) goto loc_00214FA4; /* je: equal / zero */

loc_00214F78: ;
    if (CMP_NE(MEM32(esi + 8), ebx)) goto loc_00214FA4; /* jne: not equal / not zero */

loc_00214F7D: ;
    edx = ebp + -12;
    _fs0 = (uint32_t)(MEM32(esi + 8)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    MEM32(ebp + -8) = edx;
    edx = ebp + -12;
    MEM32(ebp + -12) = edx;
    edx = ebp + -20;
    MEM8(ebp + -1) = 1;
    MEM8(ebp + -20) = LO8(ebx);
    MEM8(ebp + -18) = 4;
    MEM32(ebp + -16) = ebx;
    MEM32(esi + 8) = 0x214B96;
    MEM32(esi + 0xC) = edx;

loc_00214FA4: ;
    eax = ZX8(LO8(eax));
    eax--;
    eax--;
    if ((eax == 0)) goto loc_00214FFA; /* je: equal / zero */

loc_00214FAB: ;
    eax = eax - 7;
    if ((eax == 0)) goto loc_00214FF2; /* je: equal / zero */

loc_00214FB0: ;
    eax = eax - 0x37;
    if ((eax == 0)) goto loc_00214FDC; /* je: equal / zero */

loc_00214FB5: ;
    eax = eax - 3;
    if ((eax == 0)) goto loc_00214FD4; /* je: equal / zero */

loc_00214FBA: ;
    eax = eax - 0x3F;
    if ((eax == 0)) goto loc_00214FCC; /* je: equal / zero */

loc_00214FBF: ;
    eax = eax - 0x41;
    if ((eax != 0)) goto loc_0021500F; /* jne: not equal / not zero */

loc_00214FC4: ;
    PUSH32(esp, esi);
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214DB9(); /* call 0x00214DB9 */

loc_00214FCA: ;
    goto loc_0021501C;

loc_00214FCC: ;
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_00214D33(); /* call 0x00214D33 */

loc_00214FD2: ;
    goto loc_0021501C;

loc_00214FD4: ;
    eax = ecx + 0x18;
    MEM32(esi + 0x18) = eax;
    goto loc_0021500F;

loc_00214FDC: ;
    if (CMP_NE(MEM32(esi + 0x10), ebx)) goto loc_00214FE7; /* jne: not equal / not zero */

loc_00214FE1: ;
    eax = MEM32(ecx + 8);
    _fs3 = (uint32_t)(MEM32(esi + 0x10)); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    MEM32(esi + 0x10) = eax;

loc_00214FE7: ;
    if (CMP_NE(MEM8(esi + 0x29), 9)) goto loc_0021500F; /* jne: not equal / not zero */

loc_00214FED: ;
    MEM32(ecx + 0x18) = ebx;
    goto loc_0021500F;

loc_00214FF2: ;
    SET_LO8(eax, MEM8(ecx + 5));
    MEM8(esi + 0x14) = LO8(eax);
    goto loc_0021500F;

loc_00214FFA: ;
    SET_LO8(eax, MEM8(ecx + 5));
    MEM8(esi + 0x14) = LO8(eax);
    eax = ecx + 0x18;
    MEM32(esi + 0x18) = eax;
    SET_LO8(eax, MEM8(ecx + 4));
    SET_LO8(eax, LO8(eax) >> 7);
    MEM8(esi + 0x1E) = LO8(eax);

loc_0021500F: ;
    eax = MEM32(ecx + 0xC);
    PUSH32(esp, esi);
    eax = eax + 0x18;
    PUSH32(esp, eax);
    _fs5 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215CB1(); /* call 0x00215CB1 */

loc_0021501C: ;
    if (CMP_EQ(MEM8(ebp + -1), LO8(ebx))) goto loc_00215048; /* je: equal / zero */

loc_00215021: ;
    ecx = eax;
    ecx = ecx & 0xC0000000u;
    if (CMP_NE(ecx, 0x40000000)) goto loc_00215042; /* jne: not equal / not zero */

loc_00215031: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebx);
    eax = ebp + -20;
    PUSH32(esp, eax);
    _fs6 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218450); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021503F: ;
    eax = MEM32(esi + 4);

loc_00215042: ;
    MEM32(esi + 8) = ebx;
    MEM32(esi + 0xC) = ebx;

loc_00215048: ;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 8; return; /* ret 4 */

}

/**
 * sub_0021504E
 * Original: 0x0021504E - 0x00215090 (66 bytes, 25 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021504E_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021504E: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 8);
    eax = esi + 4;
    edx = MEM32(eax);
    if (CMP_NE(MEM8(edx), 1)) goto loc_00215068; /* jne: not equal / not zero */

loc_0021505D: ;
    SET_LO8(edx, MEM8(edx + 4));
    SET_LO8(edx, LO8(edx) & 0x7F);
    if (CMP_EQ(LO8(edx), 1)) goto loc_00215071; /* je: equal / zero */

loc_00215068: ;
    MEM32(ecx + 0x14) = 0x20;
    goto loc_0021508C;

loc_00215071: ;
    edx = MEM32(esp + 0xC);
    if (CMP_NE(edx, 1)) goto loc_00215080; /* jne: not equal / not zero */

loc_0021507A: ;
    MEM32(ecx + 0x14) = MEM32(ecx + 0x14) & 0;
    goto loc_0021508C;

loc_00215080: ;
    esi = MEM32(esi);
    edx--;
    PUSH32(esp, edx);
    PUSH32(esp, eax);
    MEM32(eax) = esi;
    _fs0 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214EFA(); /* call 0x00214EFA */

loc_0021508C: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00215090
 * Original: 0x00215090 - 0x002150DB (75 bytes, 32 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215090_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00215090: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x18;
    _fs0 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = ecx;
    PUSH32(esp, 5);
    POP32(esp, esi);
    MEM32(ebp + -4) = edi;

loc_002150A0: ;
    ecx = MEM32(ebp + esi * 4 + -24);
    esi--;
    PUSH32(esp, 0); sub_00213E79(); /* call 0x00213E79 */

loc_002150AA: ;
    /* cmp MEM8(eax), 0 - flags set for next jcc */
    _fs1 = (uint32_t)(MEM8(eax)); /* flag operand kept for a later jcc */
    MEM32(ebp + esi * 4 + -24) = eax;
    if (CMP_NE(LO8(_fs1), 0)) goto loc_002150A0; /* jne: not equal / not zero */

loc_002150B3: ;
    edx = MEM32(0x218498);
    PUSH32(esp, 5);
    POP32(esp, eax);
    eax = eax - esi;
    /* test MEM8(edx), 1 - flags set for next jcc */
    ecx = ebp + esi * 4 + -24;
    _fs2 = (uint32_t)(MEM8(edx)); /* flag operand kept for a later jcc */
    PUSH32(esp, eax);
    PUSH32(esp, ecx);
    ecx = edi;
    if (TEST_Z(LO8(_fs2), 1)) goto loc_002150D2; /* je: equal / zero */

loc_002150CB: ;
    PUSH32(esp, 0); sub_0021504E(); /* call 0x0021504E */

loc_002150D0: ;
    goto loc_002150D7;

loc_002150D2: ;
    PUSH32(esp, 0); sub_00214EFA(); /* call 0x00214EFA */

loc_002150D7: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_002150DB
 * Original: 0x002150DB - 0x002151E1 (262 bytes, 68 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002150DB_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_002150DB: ;
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    esi = ecx;
    /* test MEM8(esi + 0xD), 1 - flags set for next jcc */
    ebp = MEM32(esi + 8);
    _fs0 = (uint32_t)(MEM8(esi + 0xD)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);
    edi = edx;
    if (TEST_Z(LO8(_fs0), 1)) goto loc_002150F9; /* je: equal / zero */

loc_002150EB: ;
    eax = esi + 0x70;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002150F5: ;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) & 0xFE;

loc_002150F9: ;
    eax = MEM32(esi + 0xC);
    if (TEST_Z(LO8(eax), 6)) goto loc_0021510E; /* je: equal / zero */

loc_00215100: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0xC000009Du);
    PUSH32(esp, esi);
    _fs1 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(esi + 0x30); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215109: ;
    goto loc_002151DD;

loc_0021510E: ;
    eax = eax | 0x1000;
    PUSH32(esp, ebx);
    MEM32(esi + 0xC) = eax;
    eax = MEM32(esi + 0x20);
    MEM32(esi + 0x6C) = edi;
    edi = esi + 0xB8;
    ebx = 0; /* xor self */
    MEM8(edi) = 0x18;
    MEM8(esi + 0xB9) = 5;
    MEM32(esi + 0xC0) = ebx;
    MEM32(esi + 0xC8) = eax;
    MEM32(esi + 0xCC) = 4;
    ecx = MEM32(ebp);
    PUSH32(esp, edi);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_0021514E: ;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) | 3;
    edx = esi + 0x98;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edx);
    ecx = ecx | 0xFFFFFFFFu;
    PUSH32(esp, ecx);
    eax = 0xFFF0BDC0u;
    PUSH32(esp, eax);
    eax = esi + 0x70;
    PUSH32(esp, eax);
    _fs2 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021516D: ;
    MEM8(edi) = 0x30;
    MEM8(esi + 0xB9) = 0x40;
    MEM32(esi + 0xC0) = 0x2155C2;
    MEM32(esi + 0xC4) = esi;
    MEM32(esi + 0xC8) = ebx;
    MEM32(esi + 0xD0) = ebx;
    MEM32(esi + 0xCC) = ebx;
    MEM8(esi + 0xD4) = LO8(ebx);
    MEM8(esi + 0xD5) = LO8(ebx);
    MEM8(esi + 0xD6) = LO8(ebx);
    MEM8(esi + 0xE0) = 2;
    MEM8(esi + 0xE1) = 1;
    MEM16(esi + 0xE2) = LO16(ebx);
    SET_LO16(eax, ZX8(MEM8(ebp + 5)));
    MEM16(esi + 0xE4) = LO16(eax);
    MEM16(esi + 0xE6) = LO16(ebx);
    ecx = MEM32(ebp);
    PUSH32(esp, edi);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002151DC: ;
    POP32(esp, ebx);

loc_002151DD: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    esp += 4; return; /* ret */

}

/**
 * sub_002151E1
 * Original: 0x002151E1 - 0x00215265 (132 bytes, 48 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002151E1(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002151E1: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    PUSH32(esp, edi);
    edi = 0; /* xor self */
    if (TEST_Z(MEM8(esi + 0xD), 1)) goto loc_002151FD; /* je: equal / zero */

loc_002151EF: ;
    eax = esi + 0x70;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(MEM8(esi + 0xD)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002151F9: ;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) & 0xFE;

loc_002151FD: ;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) & 0xFD;
    eax = MEM32(esp + 0xC);
    eax = MEM32(eax + 4);
    if (CMP_GE(eax & eax, 0)) goto loc_00215214; /* jge: greater or equal (signed >=) */

loc_0021520C: ;
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214C47(); /* call 0x00214C47 */

loc_00215212: ;
    edi = eax;

loc_00215214: ;
    /* cmp MEM32(esi + 0x5F), 0x53425355 - flags set for next jcc */
    eax = 0xC0000001u;
    if (CMP_EQ(MEM32(esi + 0x5F), 0x53425355)) goto loc_00215224; /* je: equal / zero */

loc_00215222: ;
    edi = eax;

loc_00215224: ;
    ecx = MEM32(esi + 0x63);
    if (CMP_EQ(ecx, MEM32(esi + 0x44))) goto loc_0021522E; /* je: equal / zero */

loc_0021522C: ;
    edi = eax;

loc_0021522E: ;
    SET_LO8(ecx, MEM8(esi + 0x6B));
    if (CMP_NE(LO8(ecx), 2)) goto loc_00215238; /* jne: not equal / not zero */

loc_00215236: ;
    edi = eax;

loc_00215238: ;
    if (CMP_NE(LO8(ecx), 1)) goto loc_00215242; /* jne: not equal / not zero */

loc_0021523D: ;
    edi = 0xC000003Eu;

loc_00215242: ;
    eax = 0xC0000000u;
    ecx = edi;
    ecx = ecx & eax;
    if (CMP_NE(ecx, eax)) goto loc_0021525A; /* jne: not equal / not zero */

loc_0021524F: ;
    edx = edi;
    ecx = esi;
    _fs2 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002150DB(); /* call 0x002150DB */

loc_00215258: ;
    goto loc_00215260;

loc_0021525A: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(esi + 0x30); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215260: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00215265
 * Original: 0x00215265 - 0x002152EE (137 bytes, 37 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215265_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_00215265: ;
    PUSH32(esp, esi);
    esi = ecx;
    eax = MEM32(esi + 0x20);
    MEM8(esi + 0xD5) = MEM8(esi + 0xD5) & 0;
    MEM8(esi + 0xD6) = MEM8(esi + 0xD6) & 0;
    MEM32(esi + 0xC8) = eax;
    PUSH32(esp, edi);
    eax = esi + 0x5F;
    MEM32(esi + 0xD0) = eax;
    eax = ZX16(MEM16(esi + 0x34));
    PUSH32(esp, 0xFFFFFFFFu);
    edx = ((int32_t)eax < 0) ? 0xFFFFFFFF : 0; /* cdq */
    PUSH32(esp, 0xFFFE7960u);
    PUSH32(esp, edx);
    edi = esi + 0xB8;
    PUSH32(esp, eax);
    MEM8(edi) = 0x28;
    MEM8(esi + 0xB9) = 0x41;
    MEM32(esi + 0xC0) = 0x2151E1;
    MEM32(esi + 0xC4) = esi;
    MEM32(esi + 0xCC) = 0xD;
    MEM8(esi + 0xD4) = 2;
    _fs0 = (uint32_t)(MEM8(esi + 0xD6)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_001B8DE0(); /* call 0x001B8DE0 */

loc_002152CD: ;
    ecx = esi + 0x98;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ecx);
    PUSH32(esp, edx);
    PUSH32(esp, eax);
    eax = esi + 0x70;
    PUSH32(esp, eax);
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002152E0: ;
    eax = MEM32(esi + 8);
    ecx = MEM32(eax);
    PUSH32(esp, edi);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002152EB: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_002152EE
 * Original: 0x002152EE - 0x002153EB (253 bytes, 80 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002152EE(void)
{
    uint32_t _fj0 = 0; /* flag operands joined from predecessors */
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0, _fs10 = 0, _fs11 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002152EE: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    eax = MEM32(esi + 0xC);
    edx = 0x800;
    if (TEST_Z(edx, eax)) goto loc_0021533D; /* je: equal / zero */

loc_002152FF: ;
    eax = eax & 0xFFFFF7FFu;
    ecx = esi + 0xB8;
    /* cmp MEM32(esp + 8), ecx - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(esp + 8)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    MEM32(esi + 0xC) = eax;
    if (CMP_NE(_fs0, _fs1)) goto loc_0021531B; /* jne: not equal / not zero */

loc_00215313: ;
    ecx = MEM32(esi + 0xEC);
    goto loc_00215321;

loc_0021531B: ;
    ecx = MEM32(esi + 0xBC);

loc_00215321: ;
    eax = eax & 0xFFFFF9FFu;
    PUSH32(esp, ecx);
    MEM32(esi + 0xC) = eax;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214C47(); /* call 0x00214C47 */

loc_0021532F: ;
    edx = eax;
    ecx = esi;
    PUSH32(esp, 0); sub_002150DB(); /* call 0x002150DB */

loc_00215338: ;
    goto loc_002153E7;

loc_0021533D: ;
    ecx = MEM32(esp + 8);
    /* cmp MEM32(ecx + 4), 0 - flags set for next jcc */
    _fs3 = (uint32_t)(MEM32(ecx + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);
    if (CMP_L(_fs3, 0)) goto loc_00215391; /* jl: less (signed <) */

loc_00215348: ;
    if (TEST_NZ(LO8(eax), 6)) goto loc_00215391; /* jne: not equal / not zero */

loc_0021534C: ;
    edx = MEM32(esi + 0x6C);
    if (CMP_AE(edx, MEM32(esi + 0x2C))) goto loc_00215360; /* jae: above or equal (unsigned >=) */

loc_00215354: ;
    edx = esi;
    _fs4 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(MEM32(esi + 0x2C)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002153EB(); /* call 0x002153EB */

loc_0021535B: ;
    goto loc_002153E6;

loc_00215360: ;
    edi = esi + 0xB8;
    /* cmp ecx, edi - flags set for next jcc */
    edx = 0x200;
    if (CMP_NE(ecx, edi)) goto loc_00215379; /* jne: not equal / not zero */

loc_0021536F: ;
    eax = eax & 0xFFFFFDFFu;
    /* test HI8(eax), 4 - flags set for next jcc */
    _fj0 = (TEST_NZ(HI8(eax), 4)) ? 1u : 0u; /* condition for 0x00215380 */
    goto loc_00215380;

loc_00215379: ;
    eax = eax & 0xFFFFFBFFu;
    /* test edx, eax - flags set for next jcc */
    _fj0 = (TEST_NZ(edx, eax)) ? 1u : 0u; /* condition for 0x00215380 */

loc_00215380: ;
    MEM32(esi + 0xC) = eax;
    if ((_fj0)) goto loc_002153E6; /* jne: joined condition */

loc_00215385: ;
    MEM32(esi + 0xC) = MEM32(esi + 0xC) | edx;
    ecx = esi;
    _fs6 = (uint32_t)(MEM32(esi + 0xC)); /* flag operand kept for a later jcc */
    _fs7 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215265(); /* call 0x00215265 */

loc_0021538F: ;
    goto loc_002153E6;

loc_00215391: ;
    edi = esi + 0xB8;
    if (CMP_NE(ecx, edi)) goto loc_002153C0; /* jne: not equal / not zero */

loc_0021539B: ;
    eax = eax & 0xFFFFFDFFu;
    /* test HI8(eax), 4 - flags set for next jcc */
    MEM32(esi + 0xC) = eax;
    if (TEST_Z(HI8(eax), 4)) goto loc_002153D5; /* je: equal / zero */

loc_002153A8: ;
    eax = eax | edx;
    MEM32(esi + 0xC) = eax;
    _fs8 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs9 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    eax = esi + 0xE8;
    PUSH32(esp, eax);

loc_002153B4: ;
    eax = MEM32(esi + 8);
    ecx = MEM32(eax);
    PUSH32(esp, 0); sub_00214BA7(); /* call 0x00214BA7 */

loc_002153BE: ;
    goto loc_002153E6;

loc_002153C0: ;
    eax = eax & 0xFFFFFBFFu;
    /* test HI8(eax), 2 - flags set for next jcc */
    MEM32(esi + 0xC) = eax;
    if (TEST_Z(HI8(eax), 2)) goto loc_002153D5; /* je: equal / zero */

loc_002153CD: ;
    eax = eax | edx;
    MEM32(esi + 0xC) = eax;
    PUSH32(esp, edi);
    goto loc_002153B4;

loc_002153D5: ;
    PUSH32(esp, MEM32(ecx + 4));
    _fs10 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs11 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214C47(); /* call 0x00214C47 */

loc_002153DD: ;
    edx = eax;
    ecx = esi;
    PUSH32(esp, 0); sub_002150DB(); /* call 0x002150DB */

loc_002153E6: ;
    POP32(esp, edi);

loc_002153E7: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002153EB
 * Original: 0x002153EB - 0x002154B1 (198 bytes, 73 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002153EB_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002153EB: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = edx;
    SET_LO8(eax, MEM8(edi + 0x37));
    esi = ecx;
    SET_LO8(ecx, LO8(eax));
    SET_LO8(ecx, LO8(ecx) & 3);
    if (CMP_NE(LO8(ecx), 1)) goto loc_0021540C; /* jne: not equal / not zero */

loc_00215403: ;
    ebx = MEM32(edi + 0x20);
    MEM8(ebp + -1) = 2;
    goto loc_00215413;

loc_0021540C: ;
    ebx = MEM32(edi + 0x24);
    MEM8(ebp + -1) = 1;

loc_00215413: ;
    /* test LO8(eax), 4 - flags set for next jcc */
    edx = MEM32(edi + 0x6C);
    if (TEST_Z(LO8(eax), 4)) goto loc_00215442; /* je: equal / zero */

loc_0021541A: ;
    ecx = MEM32(edi + 0x38);
    if (CMP_AE(edx, ecx)) goto loc_00215429; /* jae: above or equal (unsigned >=) */

loc_00215421: ;
    eax = edx + 0x407B14;
    goto loc_00215447;

loc_00215429: ;
    eax = MEM32(edi + 0x3C);
    if (CMP_AE(edx, eax)) goto loc_00215437; /* jae: above or equal (unsigned >=) */

loc_00215430: ;
    eax = MEM32(edi + 0x28);
    eax = eax - ecx;
    goto loc_00215445;

loc_00215437: ;
    ecx = ecx - eax;
    eax = ecx + edx + 0x407B14;
    goto loc_00215447;

loc_00215442: ;
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = MEM32(edi + 0x28);

loc_00215445: ;
    eax = eax + edx;

loc_00215447: ;
    ecx = MEM32(edi + 0x2C);
    ecx = ecx - edx;
    if (CMP_BE(ecx, 0x400)) goto loc_00215459; /* jbe: below or equal (unsigned <=) */

loc_00215454: ;
    _fs2 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    ecx = 0x400;

loc_00215459: ;
    edx = edx + ecx;
    MEM32(edi + 0x6C) = edx;
    MEM8(esi + 0x1D) = MEM8(esi + 0x1D) & 0;
    MEM8(esi + 0x1E) = MEM8(esi + 0x1E) & 0;
    MEM32(esi + 0x18) = eax;
    SET_LO8(eax, MEM8(ebp + -1));
    edx = edi + 0x98;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edx);
    MEM32(esi + 0x14) = ecx;
    MEM8(esi + 0x1C) = LO8(eax);
    ecx = ecx | 0xFFFFFFFFu;
    PUSH32(esp, ecx);
    eax = 0xFFE91CA0u;
    PUSH32(esp, eax);
    eax = edi + 0x70;
    PUSH32(esp, eax);
    MEM8(esi) = 0x28;
    MEM8(esi + 1) = 0x41;
    MEM32(esi + 8) = 0x2152EE;
    MEM32(esi + 0xC) = edi;
    MEM32(esi + 0x10) = ebx;
    _fs3 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002154A1: ;
    eax = MEM32(edi + 8);
    ecx = MEM32(eax);
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002154AC: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_002154B1
 * Original: 0x002154B1 - 0x00215519 (104 bytes, 33 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002154B1(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002154B1: ;
    eax = MEM32(esp + 4);
    ecx = 0; /* xor self */
    /* cmp MEM32(eax + 4), ecx - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(eax + 4)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    if (CMP_L(_fs0, _fs1)) goto loc_00215500; /* jl: less (signed <) */

loc_002154C1: ;
    if (TEST_NZ(MEM8(esi + 0xC), 6)) goto loc_00215500; /* jne: not equal / not zero */

loc_002154C7: ;
    if (CMP_EQ(MEM32(esi + 0x28), ecx)) goto loc_002154F7; /* je: equal / zero */

loc_002154CC: ;
    MEM32(esi + 0x6C) = ecx;
    ecx = esi + 0xB8;
    edx = esi;
    _fs2 = (uint32_t)(MEM32(esi + 0x28)); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002153EB(); /* call 0x002153EB */

loc_002154DC: ;
    eax = MEM32(esi + 0x6C);
    if (CMP_AE(eax, MEM32(esi + 0x2C))) goto loc_00215515; /* jae: above or equal (unsigned >=) */

loc_002154E4: ;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) | 4;
    ecx = esi + 0xE8;
    edx = esi;
    _fs4 = (uint32_t)(MEM8(esi + 0xD)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002153EB(); /* call 0x002153EB */

loc_002154F5: ;
    goto loc_00215515;

loc_002154F7: ;
    ecx = esi;
    PUSH32(esp, 0); sub_00215265(); /* call 0x00215265 */

loc_002154FE: ;
    goto loc_00215515;

loc_00215500: ;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) & 0xFD;
    PUSH32(esp, MEM32(eax + 4));
    _fs5 = (uint32_t)(MEM8(esi + 0xD)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214C47(); /* call 0x00214C47 */

loc_0021550C: ;
    edx = eax;
    ecx = esi;
    PUSH32(esp, 0); sub_002150DB(); /* call 0x002150DB */

loc_00215515: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00215519
 * Original: 0x00215519 - 0x002155C2 (169 bytes, 44 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215519_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */

loc_00215519: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    esi = ecx;
    PUSH32(esp, edi);
    edi = esi + 0x40;
    MEM32(edi) = 0x43425355;
    eax = MEM32(esi + 0x10);
    MEM32(edi + 4) = eax;
    eax = MEM32(esi + 0x2C);
    MEM32(edi + 8) = eax;
    SET_LO8(eax, MEM8(esi + 0x37));
    MEM8(edi + 0xD) = MEM8(edi + 0xD) & 0;
    SET_LO8(eax, LO8(eax) << 7);
    edx = esi + 0x98;
    PUSH32(esp, edx);
    MEM8(edi + 0xC) = LO8(eax);
    ecx = ecx | 0xFFFFFFFFu;
    PUSH32(esp, ecx);
    eax = 0xFFF3CB00u;
    PUSH32(esp, eax);
    eax = esi + 0x70;
    MEM8(edi + 0xE) = 0xA;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) | 1;
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(MEM8(esi + 0xD)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215562: ;
    ecx = MEM32(esi + 0x24);
    MEM8(esi + 0xD) = MEM8(esi + 0xD) | 2;
    MEM8(esi + 0xD5) = MEM8(esi + 0xD5) & 0;
    MEM8(esi + 0xD6) = MEM8(esi + 0xD6) & 0;
    eax = esi + 0xB8;
    MEM8(eax) = 0x28;
    PUSH32(esp, eax);
    eax = MEM32(esi + 8);
    MEM8(esi + 0xB9) = 0x41;
    MEM32(esi + 0xC0) = 0x2154B1;
    MEM32(esi + 0xC4) = esi;
    MEM32(esi + 0xC8) = ecx;
    MEM32(esi + 0xD0) = edi;
    MEM32(esi + 0xCC) = 0x1F;
    MEM8(esi + 0xD4) = 1;
    ecx = MEM32(eax);
    _fs1 = (uint32_t)(MEM8(esi + 0xD6)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002155BF: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_002155C2
 * Original: 0x002155C2 - 0x002157C2 (512 bytes, 120 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002155C2(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002155C2: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    eax = MEM32(esi + 0xC);
    ebx = MEM32(esi + 8);
    PUSH32(esp, edi);
    edi = eax;
    eax = eax & 0xFFFFFDFFu;
    edi = edi & 0x7000;
    /* test HI8(eax), 1 - flags set for next jcc */
    MEM32(esi + 0xC) = eax;
    if (TEST_Z(HI8(eax), 1)) goto loc_002155F2; /* je: equal / zero */

loc_002155E4: ;
    eax = esi + 0x70;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(HI8(eax)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002155EE: ;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) & 0xFE;

loc_002155F2: ;
    eax = MEM32(esi + 0xC);
    if (TEST_Z(LO8(eax), 6)) goto loc_00215600; /* je: equal / zero */

loc_002155F9: ;
    PUSH32(esp, 0xC000009Du);
    goto loc_00215661;

loc_00215600: ;
    edx = MEM32(esp + 0x10);
    ecx = 0; /* xor self */
    if (CMP_GE(MEM32(edx + 4), ecx)) goto loc_0021561C; /* jge: greater or equal (signed >=) */

loc_0021560B: ;
    eax = eax & 0xFFFF8FFFu;
    MEM32(esi + 0xC) = eax;
    ecx = MEM32(ebx);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002142E4(); /* call 0x002142E4 */

loc_0021561A: ;
    goto loc_002155F9;

loc_0021561C: ;
    if (CMP_EQ(edi, 0x1000)) goto loc_002156EB; /* je: equal / zero */

loc_00215628: ;
    if (CMP_EQ(edi, 0x2000)) goto loc_0021566A; /* je: equal / zero */

loc_00215630: ;
    if (CMP_NE(edi, 0x4000)) goto loc_002157BC; /* jne: not equal / not zero */

loc_0021563C: ;
    eax = eax & 0xFFFFBFFFu;
    MEM32(esi + 0xC) = eax;
    SET_LO8(eax, MEM8(esi + 0x36));
    SET_LO8(ecx, LO8(eax));
    SET_LO8(ecx, LO8(ecx) - 1);
    /* test LO8(eax), LO8(eax) - flags set for next jcc */
    MEM8(esi + 0x36) = LO8(ecx);
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_0021565E; /* je: equal / zero */

loc_00215652: ;
    ecx = esi;
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215519(); /* call 0x00215519 */

loc_00215659: ;
    goto loc_002157BC;

loc_0021565E: ;
    PUSH32(esp, MEM32(esi + 0x6C));

loc_00215661: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(esi + 0x30); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215665: ;
    goto loc_002157BC;

loc_0021566A: ;
    MEM8(esi + 0xD5) = MEM8(esi + 0xD5) & 0;
    MEM8(esi + 0xD6) = MEM8(esi + 0xD6) & 0;
    eax = eax & 0xFFFFDFFFu;
    eax = eax | 0x4000;
    MEM8(esi + 0xE1) = MEM8(esi + 0xE1) | 0xFF;
    edi = esi + 0xB8;
    MEM32(esi + 0xC) = eax;
    MEM8(edi) = 0x30;
    MEM8(esi + 0xB9) = 0x40;
    MEM32(esi + 0xC0) = 0x2155C2;
    MEM32(esi + 0xC4) = esi;
    MEM32(esi + 0xC8) = ecx;
    MEM32(esi + 0xD0) = ecx;
    MEM32(esi + 0xCC) = ecx;
    MEM8(esi + 0xD4) = 1;
    MEM8(esi + 0xE0) = 0x21;
    MEM16(esi + 0xE2) = LO16(ecx);
    SET_LO16(eax, ZX8(MEM8(ebx + 4)));
    MEM16(esi + 0xE4) = LO16(eax);
    MEM16(esi + 0xE6) = LO16(ecx);
    goto loc_00215791;

loc_002156EB: ;
    eax = eax & 0xFFFFEFFFu;
    eax = eax | 0x2000;
    MEM32(esi + 0xC) = eax;
    eax = MEM32(esi + 0x24);
    edi = esi + 0xB8;
    MEM8(edi) = 0x18;
    MEM8(esi + 0xB9) = 5;
    MEM32(esi + 0xC0) = ecx;
    MEM32(esi + 0xC8) = eax;
    MEM32(esi + 0xCC) = 4;
    ecx = MEM32(ebx);
    PUSH32(esp, edi);
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00215729: ;
    eax = 0; /* xor self */
    MEM8(esi + 0xD4) = MEM8(esi + 0xD4) & LO8(eax);
    MEM8(esi + 0xD5) = MEM8(esi + 0xD5) & LO8(eax);
    MEM8(esi + 0xD6) = MEM8(esi + 0xD6) & LO8(eax);
    _fs4 = (uint32_t)(MEM8(esi + 0xD6)); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    MEM8(edi) = 0x30;
    MEM8(esi + 0xB9) = 0x40;
    MEM32(esi + 0xC0) = 0x2155C2;
    MEM32(esi + 0xC4) = esi;
    MEM32(esi + 0xC8) = eax;
    MEM32(esi + 0xD0) = eax;
    MEM32(esi + 0xCC) = eax;
    MEM8(esi + 0xE0) = 2;
    MEM8(esi + 0xE1) = 1;
    MEM16(esi + 0xE2) = LO16(eax);
    SET_LO16(ecx, ZX8(MEM8(ebx + 6)));
    MEM16(esi + 0xE4) = LO16(ecx);
    MEM16(esi + 0xE6) = LO16(eax);

loc_00215791: ;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) | 3;
    edx = esi + 0x98;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, edx);
    ecx = ecx | 0xFFFFFFFFu;
    PUSH32(esp, ecx);
    eax = 0xFFF0BDC0u;
    PUSH32(esp, eax);
    eax = esi + 0x70;
    PUSH32(esp, eax);
    _fs6 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002157B0: ;
    MEM8(esi + 0xD) = MEM8(esi + 0xD) | 2;
    ecx = MEM32(ebx);
    PUSH32(esp, edi);
    _fs7 = (uint32_t)(MEM8(esi + 0xD)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002157BC: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002157C2
 * Original: 0x002157C2 - 0x002157F0 (46 bytes, 17 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002157C2(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_002157C2: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = ecx;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002157CC: ;
    /* test MEM8(esi + 0xC), 6 - flags set for next jcc */
    SET_LO8(ebx, LO8(eax));
    if (TEST_Z(MEM8(esi + 0xC), 6)) goto loc_002157DF; /* je: equal / zero */

loc_002157D4: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0xC000009Du);
    PUSH32(esp, esi);
    _fs0 = (uint32_t)(MEM8(esi + 0xC)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(esi + 0x30); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002157DD: ;
    goto loc_002157E6;

loc_002157DF: ;
    ecx = esi;
    PUSH32(esp, 0); sub_00215519(); /* call 0x00215519 */

loc_002157E6: ;
    POP32(esp, esi);
    SET_LO8(ecx, LO8(ebx));
    POP32(esp, ebx);
    g_seh_ebp = ebp; RECOMP_ITAIL(MEM32(0x21843C)); return; /* indirect tail jmp */

}

/**
 * sub_002157F0
 * Original: 0x002157F0 - 0x00215803 (19 bytes, 6 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002157F0_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_002157F0: ;
    eax = MEM32(0xC26A08);
    if (TEST_Z(eax, eax)) goto loc_00215802; /* je: equal / zero */

loc_002157F9: ;
    ecx = MEM32(eax + 0x18);
    MEM32(0xC26A08) = ecx;

loc_00215802: ;
    esp += 4; return; /* ret */

}

/**
 * sub_00215803
 * Original: 0x00215803 - 0x00215962 (351 bytes, 129 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215803_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00215803: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ecx);
    MEM32(ebp + -4) = MEM32(ebp + -4) & 0;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    ebx = edx;
    MEM32(ebp + -8) = ecx;
    _fs0 = (uint32_t)(MEM32(ebp + -4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002157F0(); /* call 0x002157F0 */

loc_00215818: ;
    esi = eax;
    if (TEST_NZ(esi, esi)) goto loc_0021582A; /* jne: not equal / not zero */

loc_0021581E: ;
    MEM32(ebp + -4) = 0x80000100u;
    goto loc_00215958;

loc_0021582A: ;
    PUSH32(esp, edi);
    eax = 0; /* xor self */
    PUSH32(esp, 0xC);
    POP32(esp, ecx);
    edi = esi;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    eax = esi;
    eax = eax - MEM32(0xC26A00);
    MEM32(esi + 0x14) = eax;
    SET_LO8(eax, MEM8(ebx + 0x16));
    MEM8(esi + 0x11) = LO8(eax);
    SET_LO8(eax, MEM8(ebx + 0x17));
    MEM8(esi + 0x13) = LO8(eax);
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(ebx + 0x1E));
    PUSH32(esp, eax);
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(esi + 0x11));
    PUSH32(esp, eax);
    eax = 0; /* xor self */
    SET_LO16(eax, MEM16(ebx + 0x1C));
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213229(); /* call 0x00213229 */

loc_00215863: ;
    MEM16(esi + 0x22) = LO16(eax);
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(ebx + 0x14));
    eax = eax ^ MEM32(esi);
    eax = eax & 0x7F;
    MEM32(esi) = MEM32(esi) ^ eax;
    eax = ZX8(MEM8(ebx + 0x15));
    ecx = MEM32(esi);
    eax = eax << 7;
    eax = eax ^ ecx;
    eax = eax & 0x780;
    eax = eax ^ ecx;
    /* cmp MEM8(esi + 0x11), 0 - flags set for next jcc */
    _fs2 = (uint32_t)(MEM8(esi + 0x11)); /* flag operand kept for a later jcc */
    MEM32(esi) = eax;
    if (CMP_NE(LO8(_fs2), 0)) goto loc_00215896; /* jne: not equal / not zero */

loc_0021588D: ;
    eax = eax & 0xFFFFE7FFu;
    MEM32(esi) = eax;
    goto loc_002158B0;

loc_00215896: ;
    /* test MEM8(ebx + 0x15), 0x80 - flags set for next jcc */
    _fs3 = (uint32_t)(MEM8(ebx + 0x15)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0);
    POP32(esp, ecx);
    SET_LO8(ecx, (TEST_NZ(LO8(_fs3), 0x80)) ? 1 : 0); /* setne */
    ecx++;
    ecx = ecx << 0xB;
    ecx = ecx ^ eax;
    ecx = ecx & 0x1800;
    ecx = ecx ^ eax;
    MEM32(esi) = ecx;

loc_002158B0: ;
    ecx = MEM32(esi);
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(ebx + 0x1E));
    ecx = ecx & 0xFFFF5FFFu;
    eax = eax & 1;
    eax = eax | 2;
    eax = eax << 0xD;
    eax = eax | ecx;
    MEM32(esi) = eax;
    ecx = ZX16(MEM16(ebx + 0x1C));
    ecx = ecx << 0x10;
    ecx = ecx ^ eax;
    ecx = ecx & 0x7FF0000;
    ecx = ecx ^ eax;
    eax = 0; /* xor self */
    MEM32(esi) = ecx;
    MEM32(esi + 0xC) = eax;
    MEM32(esi + 8) = eax;
    MEM32(esi + 4) = eax;
    edx = MEM32(ebx + 0x18);
    if (CMP_EQ(edx, eax)) goto loc_00215916; /* je: equal / zero */

loc_002158EF: ;
    eax = ecx;
    edi = 0; /* xor self */
    ecx = ecx >> 7;
    ecx = ecx & 0xF;
    edi++;
    eax = eax & 0x1800;
    edi = edi << LO8(ecx);
    if (CMP_NE(eax, 0x1000)) goto loc_0021590B; /* jne: not equal / not zero */

loc_00215908: ;
    edi = edi << 0x10;

loc_0021590B: ;
    if (TEST_Z(MEM32(edx), edi)) goto loc_00215916; /* je: equal / zero */

loc_0021590F: ;
    _fs4 = (uint32_t)(MEM32(edx)); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(edi); /* flag operand kept for a later jcc */
    MEM32(esi + 8) = 2;

loc_00215916: ;
    SET_LO8(eax, MEM8(esi + 0x11));
    /* test LO8(eax), LO8(eax) - flags set for next jcc */
    POP32(esp, edi);
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_00215931; /* je: equal / zero */

loc_0021591E: ;
    if (CMP_EQ(LO8(eax), 2)) goto loc_00215931; /* je: equal / zero */

loc_00215922: ;
    ecx = MEM32(ebp + -8);
    edx = esi;
    _fs6 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216CA2(); /* call 0x00216CA2 */

loc_0021592C: ;
    MEM32(ebp + -4) = eax;
    goto loc_0021593B;

loc_00215931: ;
    ecx = MEM32(ebp + -8);
    edx = esi;
    PUSH32(esp, 0); sub_00216B88(); /* call 0x00216B88 */

loc_0021593B: ;
    if (CMP_L(MEM32(ebp + -4), 0)) goto loc_00215946; /* jl: less (signed <) */

loc_00215941: ;
    MEM32(ebx + 0x10) = esi;
    goto loc_00215958;

loc_00215946: ;
    MEM32(ebx + 0x10) = MEM32(ebx + 0x10) & 0;
    eax = MEM32(0xC26A08);
    _fs7 = (uint32_t)(MEM32(ebx + 0x10)); /* flag operand kept for a later jcc */
    MEM32(esi + 0x18) = eax;
    MEM32(0xC26A08) = esi;

loc_00215958: ;
    eax = MEM32(ebp + -4);
    POP32(esp, esi);
    MEM32(ebx + 4) = eax;
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00215962
 * Original: 0x00215962 - 0x00215983 (33 bytes, 12 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215962_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00215962: ;
    ecx = MEM32(edx + 0x10);
    eax = MEM32(ecx + 8);
    eax = eax & 1;
    MEM32(edx + 0x14) = eax;
    if (CMP_NE(MEM8(ecx + 0x26), 0)) goto loc_0021597A; /* jne: not equal / not zero */

loc_00215974: ;
    if (CMP_EQ(MEM8(ecx + 0x27), 0)) goto loc_00215980; /* je: equal / zero */

loc_0021597A: ;
    eax = eax | 2;
    MEM32(edx + 0x14) = eax;

loc_00215980: ;
    eax = 0; /* xor self */
    esp += 4; return; /* ret */

}

/**
 * sub_00215983
 * Original: 0x00215983 - 0x002159B1 (46 bytes, 17 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215983_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00215983: ;
    eax = MEM32(edx + 0x10);
    edx = MEM32(edx + 0x14);
    if (TEST_Z(LO8(edx), 4)) goto loc_00215992; /* je: equal / zero */

loc_0021598E: ;
    MEM32(eax + 8) = MEM32(eax + 8) & 0xFFFFFFFDu;

loc_00215992: ;
    if (TEST_Z(LO8(edx), 8)) goto loc_0021599B; /* je: equal / zero */

loc_00215997: ;
    MEM32(eax + 8) = MEM32(eax + 8) | 2;

loc_0021599B: ;
    if (TEST_NZ(LO8(edx), 1)) goto loc_002159AE; /* jne: not equal / not zero */

loc_002159A0: ;
    ecx = MEM32(eax + 8);
    if (TEST_Z(LO8(ecx), 1)) goto loc_002159AE; /* je: equal / zero */

loc_002159A8: ;
    ecx = ecx & 0xFFFFFFFEu;
    MEM32(eax + 8) = ecx;

loc_002159AE: ;
    eax = 0; /* xor self */
    esp += 4; return; /* ret */

}

/**
 * sub_002159B1
 * Original: 0x002159B1 - 0x002159EA (57 bytes, 22 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002159B1_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002159B1: ;
    eax = MEM32(ecx + 0x41C);
    PUSH32(esp, esi);
    esi = 0; /* xor self */
    if (CMP_EQ(eax, edx)) goto loc_002159CB; /* je: equal / zero */

loc_002159BE: ;
    esi = eax;
    eax = MEM32(eax + 0x24);
    if (CMP_NE(eax, edx)) goto loc_002159BE; /* jne: not equal / not zero */

loc_002159C7: ;
    if (TEST_NZ(esi, esi)) goto loc_002159D6; /* jne: not equal / not zero */

loc_002159CB: ;
    eax = MEM32(eax + 0x24);
    MEM32(ecx + 0x41C) = eax;
    goto loc_002159DC;

loc_002159D6: ;
    eax = MEM32(eax + 0x24);
    MEM32(esi + 0x24) = eax;

loc_002159DC: ;
    eax = ecx + 0x420;
    if (CMP_NE(edx, MEM32(eax))) goto loc_002159E8; /* jne: not equal / not zero */

loc_002159E6: ;
    _fs0 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM32(eax)); /* flag operand kept for a later jcc */
    MEM32(eax) = esi;

loc_002159E8: ;
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_002159EA
 * Original: 0x002159EA - 0x00215A23 (57 bytes, 22 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002159EA_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002159EA: ;
    eax = MEM32(ecx + 0x424);
    PUSH32(esp, esi);
    esi = 0; /* xor self */
    if (CMP_EQ(eax, edx)) goto loc_00215A04; /* je: equal / zero */

loc_002159F7: ;
    esi = eax;
    eax = MEM32(eax + 0x24);
    if (CMP_NE(eax, edx)) goto loc_002159F7; /* jne: not equal / not zero */

loc_00215A00: ;
    if (TEST_NZ(esi, esi)) goto loc_00215A0F; /* jne: not equal / not zero */

loc_00215A04: ;
    eax = MEM32(eax + 0x24);
    MEM32(ecx + 0x424) = eax;
    goto loc_00215A15;

loc_00215A0F: ;
    eax = MEM32(eax + 0x24);
    MEM32(esi + 0x24) = eax;

loc_00215A15: ;
    eax = ecx + 0x428;
    if (CMP_NE(edx, MEM32(eax))) goto loc_00215A21; /* jne: not equal / not zero */

loc_00215A1F: ;
    _fs0 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM32(eax)); /* flag operand kept for a later jcc */
    MEM32(eax) = esi;

loc_00215A21: ;
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_00215A23
 * Original: 0x00215A23 - 0x00215A52 (47 bytes, 21 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215A23_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00215A23: ;
    eax = MEM32(ecx + 0x28);
    PUSH32(esp, esi);
    esi = 0; /* xor self */
    if (CMP_EQ(eax, edx)) goto loc_00215A3A; /* je: equal / zero */

loc_00215A2D: ;
    esi = eax;
    eax = MEM32(eax + 0x24);
    if (CMP_NE(eax, edx)) goto loc_00215A2D; /* jne: not equal / not zero */

loc_00215A36: ;
    if (TEST_NZ(esi, esi)) goto loc_00215A42; /* jne: not equal / not zero */

loc_00215A3A: ;
    eax = MEM32(eax + 0x24);
    MEM32(ecx + 0x28) = eax;
    goto loc_00215A48;

loc_00215A42: ;
    eax = MEM32(eax + 0x24);
    MEM32(esi + 0x24) = eax;

loc_00215A48: ;
    if (CMP_NE(edx, MEM32(ecx + 0x2C))) goto loc_00215A50; /* jne: not equal / not zero */

loc_00215A4D: ;
    _fs0 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM32(ecx + 0x2C)); /* flag operand kept for a later jcc */
    MEM32(ecx + 0x2C) = esi;

loc_00215A50: ;
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_00215A52
 * Original: 0x00215A52 - 0x00215AC8 (118 bytes, 46 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215A52_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00215A52: ;
    PUSH32(esp, ecx);
    PUSH32(esp, edi);
    edi = edx;
    if (CMP_EQ(MEM8(edi + 0x26), 0)) goto loc_00215AC5; /* je: equal / zero */

loc_00215A5C: ;
    eax = ZX8(MEM8(edi + 0x11));
    eax = eax - 0;
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    if ((eax == 0)) goto loc_00215A84; /* je: equal / zero */

loc_00215A67: ;
    eax--;
    eax--;
    if ((eax == 0)) goto loc_00215A76; /* je: equal / zero */

loc_00215A6B: ;
    eax--;
    if ((eax != 0)) goto loc_00215AC3; /* jne: not equal / not zero */

loc_00215A6E: ;
    ebx = edi + 0x28;
    ebp = edi + 0x2C;
    goto loc_00215A90;

loc_00215A76: ;
    ebx = ecx + 0x424;
    ebp = ecx + 0x428;
    goto loc_00215A90;

loc_00215A84: ;
    ebx = ecx + 0x41C;
    ebp = ecx + 0x420;

loc_00215A90: ;
    PUSH32(esp, esi);

loc_00215A91: ;
    esi = MEM32(ebx);
    if (CMP_NE(MEM32(esi + 0x10), edi)) goto loc_00215AAF; /* jne: not equal / not zero */

loc_00215A98: ;
    eax = MEM32(esi + 0x24);
    MEM32(ebx) = eax;
    MEM32(esi + 4) = 0xC000000Fu;
    MEM8(edi + 0x26) = MEM8(edi + 0x26) - 1;
    PUSH32(esp, esi);
    _fs0 = (uint32_t)(MEM8(edi + 0x26)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00215AAD: ;
    goto loc_00215AB6;

loc_00215AAF: ;
    MEM32(esp + 0x10) = esi;
    ebx = esi + 0x24;

loc_00215AB6: ;
    if (CMP_NE(MEM32(ebp), esi)) goto loc_00215A91; /* jne: not equal / not zero */

loc_00215ABB: ;
    eax = MEM32(esp + 0x10);
    _fs1 = (uint32_t)(MEM32(ebp)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    MEM32(ebp) = eax;
    POP32(esp, esi);

loc_00215AC3: ;
    POP32(esp, ebp);
    POP32(esp, ebx);

loc_00215AC5: ;
    POP32(esp, edi);
    POP32(esp, ecx);
    esp += 4; return; /* ret */

}

/**
 * sub_00215AC8
 * Original: 0x00215AC8 - 0x00215B05 (61 bytes, 24 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215AC8_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00215AC8: ;
    PUSH32(esp, esi);
    esi = edx;
    MEM8(esi + 0x20) = MEM8(esi + 0x20) + 1;
    /* test MEM8(esi + 0x10), 0x20 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(esi + 0x10)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);
    edi = ecx;
    if (TEST_NZ(LO8(_fs0), 0x20)) goto loc_00215B02; /* jne: not equal / not zero */

loc_00215AD7: ;
    MEM8(esi + 1) = MEM8(esi + 1) | 0x40;
    _fs1 = (uint32_t)(MEM8(esi + 1)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021708D(); /* call 0x0021708D */

loc_00215AE0: ;
    eax++;
    MEM32(esi + 0x1C) = eax;
    if (CMP_EQ(MEM32(edi + 0x438), 0)) goto loc_00215AF1; /* je: equal / zero */

loc_00215AED: ;
    MEM8(esi + 0x10) = MEM8(esi + 0x10) | 0x40;

loc_00215AF1: ;
    ecx = MEM32(edi);
    PUSH32(esp, 4);
    POP32(esp, eax);
    MEM32(ecx + 0xC) = eax;
    ecx = MEM32(edi);
    MEM32(ecx + 0x10) = eax;
    MEM8(esi + 0x10) = MEM8(esi + 0x10) | 0x20;

loc_00215B02: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_00215B05
 * Original: 0x00215B05 - 0x00215B40 (59 bytes, 15 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215B05(void)
{

loc_00215B05: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    esi = MEM32(esp + 8);
    eax = MEM32(esi + -100);
    esi = esi + 0xFFFFFB40u;
    eax = (uint32_t)((int32_t)eax * (int32_t)0x70);
    SET_LO8(ecx, MEM8(eax + 0xC26A4C));
    { uint32_t _icall_t = MEM32(0x2184B0); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215B22: ;
    ecx = MEM32(esi);
    MEM32(ecx + 0x14) = 0x80000033u;
    ecx = MEM32(esi);
    MEM32(ecx + 4) = 2;
    SET_LO8(ecx, LO8(eax));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215B3C: ;
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00215B40
 * Original: 0x00215B40 - 0x00215BF7 (183 bytes, 61 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215B40_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00215B40: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    if (TEST_Z(MEM8(esi + 0x22), 1)) goto loc_00215B55; /* je: equal / zero */

loc_00215B4B: ;
    eax = 0x40020000;
    goto loc_00215BF3;

loc_00215B55: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, edi);
    _fs0 = (uint32_t)(MEM8(esi + 0x22)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215B5D: ;
    edi = MEM32(esi + 0x10);
    /* test MEM8(edi + 0x10), 0x10 - flags set for next jcc */
    SET_LO8(ebx, LO8(eax));
    if (TEST_NZ(MEM8(edi + 0x10), 0x10)) goto loc_00215BE2; /* jne: not equal / not zero */

loc_00215B68: ;
    SET_LO16(eax, MEM16(esi + 0x22));
    if (TEST_Z(LO8(eax), 2)) goto loc_00215BC2; /* je: equal / zero */

loc_00215B70: ;
    eax = ZX8(MEM8(edi + 0x11));
    eax = eax - 0;
    if ((eax == 0)) goto loc_00215B9F; /* je: equal / zero */

loc_00215B79: ;
    eax--;
    eax--;
    if ((eax == 0)) goto loc_00215B92; /* je: equal / zero */

loc_00215B7D: ;
    eax--;
    if ((eax == 0)) goto loc_00215B87; /* je: equal / zero */

loc_00215B80: ;
    esi = 0x80000600u;
    goto loc_00215BE7;

loc_00215B87: ;
    edx = esi;
    ecx = edi;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215A23(); /* call 0x00215A23 */

loc_00215B90: ;
    goto loc_00215BAA;

loc_00215B92: ;
    ecx = MEM32(esp + 0x10);
    edx = esi;
    PUSH32(esp, 0); sub_002159EA(); /* call 0x002159EA */

loc_00215B9D: ;
    goto loc_00215BAA;

loc_00215B9F: ;
    ecx = MEM32(esp + 0x10);
    edx = esi;
    PUSH32(esp, 0); sub_002159B1(); /* call 0x002159B1 */

loc_00215BAA: ;
    MEM8(edi + 0x26) = MEM8(edi + 0x26) - 1;
    MEM8(esi + 0x22) = MEM8(esi + 0x22) | 1;
    PUSH32(esp, esi);
    MEM32(esi + 4) = 0xC000000Fu;
    _fs2 = (uint32_t)(MEM8(esi + 0x22)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00215BBE: ;
    esi = 0; /* xor self */
    goto loc_00215BE7;

loc_00215BC2: ;
    ecx = MEM32(esp + 0x10);
    SET_LO16(eax, LO16(eax) | 1);
    MEM16(esi + 0x22) = LO16(eax);
    eax = ecx + 0x42C;
    edx = MEM32(eax);
    MEM32(esi + 0x24) = edx;
    edx = edi;
    MEM32(eax) = esi;
    _fs3 = (uint32_t)(LO16(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215AC8(); /* call 0x00215AC8 */

loc_00215BE2: ;
    esi = 0x40020000;

loc_00215BE7: ;
    SET_LO8(ecx, LO8(ebx));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215BEF: ;
    POP32(esp, edi);
    eax = esi;
    POP32(esp, ebx);

loc_00215BF3: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00215BF7
 * Original: 0x00215BF7 - 0x00215C5E (103 bytes, 40 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215BF7_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00215BF7: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = edx;
    esi = MEM32(edi + 0x10);
    ebp = ecx;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215C08: ;
    MEM8(esi + 0x10) = MEM8(esi + 0x10) | 0x10;
    edx = esi;
    ecx = ebp;
    SET_LO8(ebx, LO8(eax));
    _fs0 = (uint32_t)(MEM8(esi + 0x10)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215A52(); /* call 0x00215A52 */

loc_00215C17: ;
    SET_LO8(eax, MEM8(esi + 0x11));
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_00215C2D; /* je: equal / zero */

loc_00215C1E: ;
    if (CMP_EQ(LO8(eax), 2)) goto loc_00215C2D; /* je: equal / zero */

loc_00215C22: ;
    edx = esi;
    ecx = ebp;
    _fs1 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216E7E(); /* call 0x00216E7E */

loc_00215C2B: ;
    goto loc_00215C36;

loc_00215C2D: ;
    edx = esi;
    ecx = ebp;
    PUSH32(esp, 0); sub_00216BC5(); /* call 0x00216BC5 */

loc_00215C36: ;
    edx = esi;
    ecx = ebp;
    PUSH32(esp, 0); sub_00215AC8(); /* call 0x00215AC8 */

loc_00215C3F: ;
    eax = ebp + 0x434;
    ecx = MEM32(eax);
    MEM32(edi + 0x14) = ecx;
    SET_LO8(ecx, LO8(ebx));
    MEM32(eax) = edi;
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215C54: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    eax = 0x40000000;
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_00215C5E
 * Original: 0x00215C5E - 0x00215CB1 (83 bytes, 33 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215C5E_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00215C5E: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    esi = edx;
    PUSH32(esp, edi);
    edi = MEM32(esi + 0x10);
    ebp = ecx;
    ebx = 0; /* xor self */
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215C72: ;
    edx = edi;
    ecx = ebp;
    MEM8(esp + 0x13) = LO8(eax);
    PUSH32(esp, 0); sub_00215A52(); /* call 0x00215A52 */

loc_00215C7F: ;
    if (CMP_EQ(MEM8(edi + 0x27), LO8(ebx))) goto loc_00215C9F; /* je: equal / zero */

loc_00215C84: ;
    eax = ebp + 0x430;
    ecx = MEM32(eax);
    MEM32(esi + 0x14) = ecx;
    edx = edi;
    ecx = ebp;
    MEM32(eax) = esi;
    _fs0 = (uint32_t)(MEM8(edi + 0x27)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215AC8(); /* call 0x00215AC8 */

loc_00215C9A: ;
    ebx = 0x40000000;

loc_00215C9F: ;
    SET_LO8(ecx, MEM8(esp + 0x13));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215CA9: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    eax = ebx;
    POP32(esp, ebx);
    POP32(esp, ecx);
    esp += 4; return; /* ret */

}

/**
 * sub_00215CB1
 * Original: 0x00215CB1 - 0x00215DC9 (280 bytes, 98 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215CB1_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00215CB1: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(ebp + 0xC);
    eax = ZX8(MEM8(edi + 1));
    if (CMP_G(eax, 0xC)) goto loc_00215D49; /* jg: greater (signed >) */

loc_00215CC6: ;
    if (CMP_EQ(eax, 0xC)) goto loc_00215D3D; /* je: equal / zero */

loc_00215CC8: ;
    PUSH32(esp, 2);
    POP32(esp, ecx);
    eax = eax - ecx;
    if ((eax == 0)) goto loc_00215D31; /* je: equal / zero */

loc_00215CCF: ;
    eax = eax - ecx;
    if ((eax == 0)) goto loc_00215D25; /* je: equal / zero */

loc_00215CD3: ;
    eax--;
    if ((eax == 0)) goto loc_00215D16; /* je: equal / zero */

loc_00215CD6: ;
    eax = eax - ecx;
    if ((eax == 0)) goto loc_00215D04; /* je: equal / zero */

loc_00215CDA: ;
    eax = eax - ecx;
    if ((eax == 0)) goto loc_00215CF5; /* je: equal / zero */

loc_00215CDE: ;
    eax = eax - ecx;
    if ((eax != 0)) goto loc_00215D97; /* jne: not equal / not zero */

loc_00215CE6: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217952(); /* call 0x00217952 */

loc_00215CF0: ;
    goto loc_00215DA8;

loc_00215CF5: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    PUSH32(esp, 0); sub_002176D8(); /* call 0x002176D8 */

loc_00215CFF: ;
    goto loc_00215DA8;

loc_00215D04: ;
    ecx = MEM32(ebp + 8);
    PUSH32(esp, 0); sub_0021708D(); /* call 0x0021708D */

loc_00215D0C: ;
    MEM32(edi + 0x14) = eax;
    esi = 0; /* xor self */
    goto loc_00215DAA;

loc_00215D16: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    PUSH32(esp, 0); sub_00215983(); /* call 0x00215983 */

loc_00215D20: ;
    goto loc_00215DA8;

loc_00215D25: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    PUSH32(esp, 0); sub_00215962(); /* call 0x00215962 */

loc_00215D2F: ;
    goto loc_00215DA8;

loc_00215D31: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    PUSH32(esp, 0); sub_00215803(); /* call 0x00215803 */

loc_00215D3B: ;
    goto loc_00215DA8;

loc_00215D3D: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    PUSH32(esp, 0); sub_00217AB9(); /* call 0x00217AB9 */

loc_00215D47: ;
    goto loc_00215DA8;

loc_00215D49: ;
    if (CMP_EQ(eax, 0xD)) goto loc_00215D9E; /* je: equal / zero */

loc_00215D4E: ;
    if (CMP_LE(eax, 0x3F)) goto loc_00215D97; /* jle: less or equal (signed <=) */

loc_00215D53: ;
    if (CMP_LE(eax, 0x41)) goto loc_00215D8B; /* jle: less or equal (signed <=) */

loc_00215D58: ;
    if (CMP_EQ(eax, 0x43)) goto loc_00215D7F; /* je: equal / zero */

loc_00215D5D: ;
    if (CMP_EQ(eax, 0x46)) goto loc_00215D73; /* je: equal / zero */

loc_00215D62: ;
    if (CMP_NE(eax, 0x4A)) goto loc_00215D97; /* jne: not equal / not zero */

loc_00215D67: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217885(); /* call 0x00217885 */

loc_00215D71: ;
    goto loc_00215DA8;

loc_00215D73: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    PUSH32(esp, 0); sub_00215C5E(); /* call 0x00215C5E */

loc_00215D7D: ;
    goto loc_00215DA8;

loc_00215D7F: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    PUSH32(esp, 0); sub_00215BF7(); /* call 0x00215BF7 */

loc_00215D89: ;
    goto loc_00215DA8;

loc_00215D8B: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    PUSH32(esp, 0); sub_00218283(); /* call 0x00218283 */

loc_00215D95: ;
    goto loc_00215DA8;

loc_00215D97: ;
    esi = 0x80000200u;
    goto loc_00215DAA;

loc_00215D9E: ;
    ecx = MEM32(ebp + 8);
    edx = edi;
    PUSH32(esp, 0); sub_00217BD8(); /* call 0x00217BD8 */

loc_00215DA8: ;
    esi = eax;

loc_00215DAA: ;
    eax = esi;
    eax = eax & 0xC0000000u;
    if (CMP_EQ(eax, 0x40000000)) goto loc_00215DC1; /* je: equal / zero */

loc_00215DB8: ;
    PUSH32(esp, edi);
    MEM32(edi + 4) = esi;
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00215DC1: ;
    POP32(esp, edi);
    eax = esi;
    POP32(esp, esi);
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00215DC9
 * Original: 0x00215DC9 - 0x00215E1D (84 bytes, 27 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215DC9(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00215DC9: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    ecx = esi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_00215DD5: ;
    ecx = MEM32(0x40AD54);
    ecx = ecx - 0;
    if ((ecx == 0)) goto loc_00215E0E; /* je: equal / zero */

loc_00215DE0: ;
    ecx--;
    if ((ecx == 0)) goto loc_00215DFA; /* je: equal / zero */

loc_00215DE3: ;
    ecx--;
    if ((ecx != 0)) goto loc_00215E19; /* jne: not equal / not zero */

loc_00215DE6: ;
    PUSH32(esp, MEM32(0x40AD08));
    ecx = esi;
    PUSH32(esp, 0x80000600u);
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002143BD(); /* call 0x002143BD */

loc_00215DF8: ;
    goto loc_00215E19;

loc_00215DFA: ;
    PUSH32(esp, MEM32(0x40AD08));
    ecx = esi;
    PUSH32(esp, 0x80000600u);
    PUSH32(esp, 0); sub_002140FF(); /* call 0x002140FF */

loc_00215E0C: ;
    goto loc_00215E19;

loc_00215E0E: ;
    eax = eax + 8;
    PUSH32(esp, eax);
    ecx = esi;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214BA7(); /* call 0x00214BA7 */

loc_00215E19: ;
    POP32(esp, esi);
    esp += 20; return; /* ret 16 */

}

/**
 * sub_00215E1D
 * Original: 0x00215E1D - 0x00215E4D (48 bytes, 13 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215E1D_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00215E1D: ;
    edx = MEM32(esp + 4);
    ecx = ecx | 0xFFFFFFFFu;
    /* test edx, edx - flags set for next jcc */
    eax = 0xFD050F80u;
    if (TEST_Z(edx, edx)) goto loc_00215E32; /* je: equal / zero */

loc_00215E2D: ;
    eax = 0xFFB3B4C0u;

loc_00215E32: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40AD38);
    PUSH32(esp, ecx);
    PUSH32(esp, eax);
    PUSH32(esp, 0x40AD10);
    MEM32(0x40AD54) = edx;
    _fs0 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215E4A: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00215E4D
 * Original: 0x00215E4D - 0x00215E8C (63 bytes, 21 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215E4D(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00215E4D: ;
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x10);
    ecx = edi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_00215E5A: ;
    PUSH32(esp, 0);
    ecx = edi;
    esi = eax;
    PUSH32(esp, 0); sub_00214BBE(); /* call 0x00214BBE */

loc_00215E65: ;
    MEM8(esi) = MEM8(esi) & 0xFE;
    MEM16(0x40AD5A) = MEM16(0x40AD5A) - 1;
    /* test MEM8(esi), 2 - flags set for next jcc */
    ecx = edi;
    if (TEST_Z(MEM8(esi), 2)) goto loc_00215E7D; /* je: equal / zero */

loc_00215E76: ;
    _fs0 = (uint32_t)(MEM8(esi)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214104(); /* call 0x00214104 */

loc_00215E7B: ;
    goto loc_00215E87;

loc_00215E7D: ;
    PUSH32(esp, 0x80000100u);
    PUSH32(esp, 0); sub_002144C2(); /* call 0x002144C2 */

loc_00215E87: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00215E8C
 * Original: 0x00215E8C - 0x00215EB8 (44 bytes, 12 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215E8C(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00215E8C: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 8);
    if (CMP_GE(MEM32(esi + 4), 0)) goto loc_00215EB4; /* jge: greater or equal (signed >=) */

loc_00215E97: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40AD10);
    _fs0 = (uint32_t)(MEM32(esi + 4)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215EA2: ;
    PUSH32(esp, MEM32(0x40AD08));
    ecx = MEM32(esp + 0x10);
    PUSH32(esp, MEM32(esi + 4));
    PUSH32(esp, 0); sub_002140FF(); /* call 0x002140FF */

loc_00215EB4: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00215EB8
 * Original: 0x00215EB8 - 0x00215EDC (36 bytes, 8 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215EB8(void)
{

loc_00215EB8: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40AD10);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215EC3: ;
    PUSH32(esp, MEM32(0x40AD08));
    eax = MEM32(esp + 8);
    PUSH32(esp, MEM32(eax + 4));
    ecx = MEM32(esp + 0x10);
    PUSH32(esp, 0); sub_002143BD(); /* call 0x002143BD */

loc_00215ED9: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00215EDC
 * Original: 0x00215EDC - 0x00215F39 (93 bytes, 29 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215EDC_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */

loc_00215EDC: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 8);
    PUSH32(esp, edi);
    ecx = esi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_00215EE9: ;
    SET_LO16(edi, ZX8(MEM8(eax + 3)));
    edx = 0; /* xor self */
    ecx = eax + 8;
    MEM8(ecx) = 0x30;
    PUSH32(esp, ecx);
    ecx = esi;
    MEM8(eax + 9) = 0x40;
    MEM32(eax + 0x10) = 0x216624;
    MEM32(eax + 0x14) = esi;
    MEM32(eax + 0x18) = edx;
    MEM32(eax + 0x20) = edx;
    MEM32(eax + 0x1C) = edx;
    MEM8(eax + 0x24) = LO8(edx);
    MEM8(eax + 0x25) = LO8(edx);
    MEM8(eax + 0x26) = LO8(edx);
    MEM8(eax + 0x30) = 0x23;
    MEM8(eax + 0x31) = 1;
    MEM16(eax + 0x32) = 1;
    MEM16(eax + 0x34) = LO16(edi);
    MEM16(eax + 0x36) = LO16(edx);
    _fs0 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00215F34: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00215F39
 * Original: 0x00215F39 - 0x00216087 (334 bytes, 117 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00215F39_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00215F39: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(ebp + 8);
    ecx = edi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_00215F49: ;
    esi = eax;
    SET_LO16(eax, MEM16(esi + 0x3A));
    ebx = 0; /* xor self */
    if (TEST_Z(LO8(eax), 0x10)) goto loc_00215FB0; /* je: equal / zero */

loc_00215F55: ;
    if (CMP_NE(MEM32(0x40AD54), 1)) goto loc_00215FA8; /* jne: not equal / not zero */

loc_00215F5E: ;
    if (CMP_EQ(MEM32(0x40AD08), ebx)) goto loc_00215FA8; /* je: equal / zero */

loc_00215F66: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40AD10);
    edi = 0; /* xor self */
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00215F73: ;
    SET_LO16(eax, MEM16(esi + 0x38));
    if (TEST_Z(LO8(eax), 2)) goto loc_00215F8B; /* je: equal / zero */

loc_00215F7B: ;
    if (TEST_NZ(LO8(eax), 0x10)) goto loc_00215F8B; /* jne: not equal / not zero */

loc_00215F7F: ;
    if (TEST_Z(HI8(eax), 2)) goto loc_00215F90; /* je: equal / zero */

loc_00215F84: ;
    edi = 0x1000000;
    goto loc_00215F90;

loc_00215F8B: ;
    edi = 0x80000600u;

loc_00215F90: ;
    eax = MEM32(0x40AD08);
    ecx = MEM32(ebp + 8);
    PUSH32(esp, eax);
    PUSH32(esp, edi);
    MEM32(0x40AD08) = ebx;
    _fs0 = (uint32_t)(HI8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002140FF(); /* call 0x002140FF */

loc_00215FA5: ;
    edi = MEM32(ebp + 8);

loc_00215FA8: ;
    MEM8(esi + 0x3A) = MEM8(esi + 0x3A) & 0xEF;
    PUSH32(esp, 0x14);
    goto loc_00216027;

loc_00215FB0: ;
    if (TEST_Z(LO8(eax), 1)) goto loc_00216001; /* je: equal / zero */

loc_00215FB4: ;
    ecx = 0; /* xor self */
    SET_LO8(ecx, MEM8(esi + 3));
    MEM8(ebp + 8) = LO8(ecx);
    SET_LO8(eax, 1);
    ecx--;
    SET_LO8(eax, LO8(eax) << LO8(ecx));
    if (TEST_Z(MEM8(esi + 0x38), 1)) goto loc_00215FE1; /* je: equal / zero */

loc_00215FC7: ;
    if (TEST_Z(MEM8(esi + 5), LO8(eax))) goto loc_00215FD6; /* je: equal / zero */

loc_00215FCC: ;
    PUSH32(esp, MEM32(ebp + 8));
    ecx = edi;
    _fs1 = (uint32_t)(MEM8(esi + 5)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021426D(); /* call 0x0021426D */

loc_00215FD6: ;
    PUSH32(esp, edi);
    PUSH32(esp, 0); sub_00215EDC(); /* call 0x00215EDC */

loc_00215FDC: ;
    goto loc_00216080;

loc_00215FE1: ;
    SET_LO8(ecx, MEM8(esi + 5));
    if (TEST_Z(LO8(eax), LO8(ecx))) goto loc_00215FF9; /* je: equal / zero */

loc_00215FE8: ;
    PUSH32(esp, MEM32(ebp + 8));
    SET_LO8(eax, ~LO8(eax));
    SET_LO8(eax, LO8(eax) & LO8(ecx));
    ecx = edi;
    MEM8(esi + 5) = LO8(eax);
    _fs3 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021426D(); /* call 0x0021426D */

loc_00215FF9: ;
    MEM8(esi + 0x3A) = MEM8(esi + 0x3A) & 0xFE;
    PUSH32(esp, 0x10);
    goto loc_00216027;

loc_00216001: ;
    if (TEST_Z(LO8(eax), 2)) goto loc_0021600D; /* je: equal / zero */

loc_00216005: ;
    SET_LO16(eax, LO16(eax) & 0xFFFD);
    PUSH32(esp, 0x11);
    goto loc_00216023;

loc_0021600D: ;
    if (TEST_Z(LO8(eax), 4)) goto loc_00216019; /* je: equal / zero */

loc_00216011: ;
    SET_LO16(eax, LO16(eax) & 0xFFFB);
    PUSH32(esp, 0x12);
    goto loc_00216023;

loc_00216019: ;
    if (TEST_Z(LO8(eax), 8)) goto loc_00216071; /* je: equal / zero */

loc_0021601D: ;
    SET_LO16(eax, LO16(eax) & 0xFFF7);
    PUSH32(esp, 0x13);

loc_00216023: ;
    MEM16(esi + 0x3A) = LO16(eax);

loc_00216027: ;
    POP32(esp, ecx);
    MEM16(esi + 0x32) = LO16(ecx);
    SET_LO16(ecx, ZX8(MEM8(esi + 3)));
    eax = esi + 8;
    MEM16(esi + 0x34) = LO16(ecx);
    PUSH32(esp, eax);
    ecx = edi;
    MEM8(eax) = 0x30;
    MEM8(esi + 9) = 0x40;
    MEM32(esi + 0x10) = 0x2165F4;
    MEM32(esi + 0x14) = edi;
    MEM32(esi + 0x18) = ebx;
    MEM32(esi + 0x20) = ebx;
    MEM32(esi + 0x1C) = ebx;
    MEM8(esi + 0x24) = LO8(ebx);
    MEM8(esi + 0x25) = LO8(ebx);
    MEM8(esi + 0x26) = LO8(ebx);
    MEM8(esi + 0x30) = 0x23;
    MEM8(esi + 0x31) = 1;
    MEM16(esi + 0x36) = LO16(ebx);
    _fs5 = (uint32_t)(LO16(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_0021606F: ;
    goto loc_00216080;

loc_00216071: ;
    MEM16(esi + 0x3A) = MEM16(esi + 0x3A) & 0;
    PUSH32(esp, edi);
    esi = esi + 8;
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_002165F4(); /* call 0x002165F4 */

loc_00216080: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00216087
 * Original: 0x00216087 - 0x002160A9 (34 bytes, 9 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216087_gen(void)
{

loc_00216087: ;
    eax = MEM32(esp + 4);
    ecx = MEM32(esp + 8);
    PUSH32(esp, eax);
    MEM8(eax) = 0x1C;
    MEM8(eax + 1) = 0xC3;
    MEM32(eax + 8) = 0x215E4D;
    MEM32(eax + 0xC) = ecx;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002160A6: ;
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002160A9
 * Original: 0x002160A9 - 0x00216190 (231 bytes, 60 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002160A9_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002160A9: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    ecx = MEM32(ebp + 8);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_002160B8: ;
    ecx = 0; /* xor self */
    /* cmp eax, ecx - flags set for next jcc */
    PUSH32(esp, 4);
    SET_LO8(edx, 3);
    POP32(esp, esi);
    MEM32(ebp + -4) = 1;
    edi = 0x215E8C;
    if (CMP_EQ(eax, ecx)) goto loc_00216179; /* je: equal / zero */

loc_002160D3: ;
    SET_LO8(ebx, MEM8(ebp + 0xC));
    if (CMP_B(MEM8(eax + 2), LO8(ebx))) goto loc_00216179; /* jb: below (unsigned <) */

loc_002160DF: ;
    /* cmp MEM8(ebp + 0x14), LO8(ecx) - flags set for next jcc */
    eax = MEM32(ebp + 0x10);
    _fs0 = (uint32_t)(MEM8(ebp + 0x14)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    MEM32(0x40AD08) = eax;
    if (CMP_EQ(LO8(_fs0), LO8(_fs1))) goto loc_002160FD; /* je: equal / zero */

loc_002160EC: ;
    edx = 0; /* xor self */
    edx++;
    esi = edx;
    edi = 0x215EB8;
    MEM32(ebp + -4) = 2;

loc_002160FD: ;
    PUSH32(esp, MEM32(ebp + -4));
    SET_LO16(eax, ZX8(LO8(ebx)));
    MEM32(0x40ACE0) = edi;
    edi = MEM32(ebp + 8);
    MEM8(0x40ACD8) = 0x30;
    MEM8(0x40ACD9) = 0x40;
    MEM32(0x40ACE4) = edi;
    MEM32(0x40ACE8) = ecx;
    MEM32(0x40ACF0) = ecx;
    MEM32(0x40ACEC) = ecx;
    MEM8(0x40ACF4) = LO8(ecx);
    MEM8(0x40ACF5) = LO8(ecx);
    MEM8(0x40ACF6) = LO8(ecx);
    MEM8(0x40AD00) = 0x23;
    MEM8(0x40AD01) = LO8(edx);
    MEM16(0x40AD02) = LO16(esi);
    MEM16(0x40AD04) = LO16(eax);
    MEM16(0x40AD06) = LO16(ecx);
    _fs2 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215E1D(); /* call 0x00215E1D */

loc_0021616B: ;
    PUSH32(esp, 0x40ACD8);
    ecx = edi;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00216177: ;
    goto loc_00216189;

loc_00216179: ;
    PUSH32(esp, MEM32(ebp + 0x10));
    ecx = MEM32(ebp + 8);
    PUSH32(esp, 0x80000300u);
    PUSH32(esp, 0); sub_002140FF(); /* call 0x002140FF */

loc_00216189: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 20; return; /* ret 16 */

}

/**
 * sub_00216190
 * Original: 0x00216190 - 0x002161C2 (50 bytes, 16 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216190_gen(void)
{

loc_00216190: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 8);
    ecx = esi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_0021619C: ;
    edx = MEM32(eax + 0x3C);
    ecx = eax + 8;
    MEM8(ecx) = 0x1C;
    PUSH32(esp, ecx);
    ecx = esi;
    MEM8(eax + 9) = 0x43;
    MEM32(eax + 0x10) = 0x216087;
    MEM32(eax + 0x14) = esi;
    MEM32(eax + 0x18) = edx;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002161BE: ;
    POP32(esp, esi);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002161C2
 * Original: 0x002161C2 - 0x00216253 (145 bytes, 49 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002161C2(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002161C2: ;
    PUSH32(esp, ebx);
    ebx = MEM32(esp + 0xC);
    PUSH32(esp, edi);
    ecx = ebx;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_002161CF: ;
    edi = eax;
    SET_LO8(eax, MEM8(edi));
    if (TEST_Z(LO8(eax), 2)) goto loc_002161DF; /* je: equal / zero */

loc_002161D7: ;
    PUSH32(esp, ebx);
    _fs0 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216190(); /* call 0x00216190 */

loc_002161DD: ;
    goto loc_0021624E;

loc_002161DF: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    /* cmp MEM32(esi + 4), 0 - flags set for next jcc */
    ecx = ebx;
    if (CMP_GE(MEM32(esi + 4), 0)) goto loc_002161F7; /* jge: greater or equal (signed >=) */

loc_002161EC: ;
    SET_LO8(eax, LO8(eax) | 8);
    MEM8(edi) = LO8(eax);
    _fs1 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002142E4(); /* call 0x002142E4 */

loc_002161F5: ;
    goto loc_0021624D;

loc_002161F7: ;
    MEM32(esi + 8) = MEM32(esi + 8) & 0;
    MEM8(esi) = 0x18;
    MEM8(esi + 1) = 5;
    eax = MEM32(edi + 0x3C);
    PUSH32(esp, esi);
    MEM32(esi + 0x10) = eax;
    MEM32(esi + 0x14) = 4;
    _fs2 = (uint32_t)(MEM32(esi + 8)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00216215: ;
    MEM8(esi) = 0x28;
    MEM8(esi + 1) = 0x41;
    MEM32(esi + 8) = 0x216359;
    MEM32(esi + 0xC) = ebx;
    eax = MEM32(edi + 0x3C);
    MEM32(esi + 0x10) = eax;
    eax = edi + 0x38;
    MEM32(esi + 0x18) = eax;
    eax = ZX8(MEM8(edi + 7));
    MEM8(esi + 0x1E) = MEM8(esi + 0x1E) & 0;
    PUSH32(esp, esi);
    ecx = ebx;
    MEM32(esi + 0x14) = eax;
    MEM8(esi + 0x1C) = 2;
    MEM8(esi + 0x1D) = 1;
    _fs3 = (uint32_t)(MEM8(esi + 0x1E)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_0021624D: ;
    POP32(esp, esi);

loc_0021624E: ;
    POP32(esp, edi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00216253
 * Original: 0x00216253 - 0x002162AE (91 bytes, 31 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216253(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00216253: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    ecx = esi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_0021625F: ;
    SET_LO8(ecx, MEM8(eax));
    if (TEST_Z(LO8(ecx), 2)) goto loc_0021626E; /* je: equal / zero */

loc_00216266: ;
    PUSH32(esp, esi);
    _fs0 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216190(); /* call 0x00216190 */

loc_0021626C: ;
    goto loc_002162AA;

loc_0021626E: ;
    edx = MEM32(esp + 8);
    if (CMP_L(MEM32(edx + 4), 0)) goto loc_00216284; /* jl: less (signed <) */

loc_00216278: ;
    MEM8(eax + 6) = MEM8(eax + 6) & 0;
    PUSH32(esp, esi);
    _fs1 = (uint32_t)(MEM8(eax + 6)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215F39(); /* call 0x00215F39 */

loc_00216282: ;
    goto loc_002162AA;

loc_00216284: ;
    MEM8(eax + 6) = MEM8(eax + 6) + 1;
    if (CMP_BE(MEM8(eax + 6), 3)) goto loc_0021629B; /* jbe: below or equal (unsigned <=) */

loc_0021628D: ;
    SET_LO8(ecx, LO8(ecx) | 8);
    MEM8(eax) = LO8(ecx);
    ecx = esi;
    _fs2 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002142E4(); /* call 0x002142E4 */

loc_00216299: ;
    goto loc_002162AA;

loc_0021629B: ;
    PUSH32(esp, edx);
    ecx = esi;
    MEM32(edx + 0x14) = 4;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002162AA: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002162AE
 * Original: 0x002162AE - 0x00216309 (91 bytes, 31 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002162AE(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002162AE: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    ecx = esi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_002162BA: ;
    SET_LO8(ecx, MEM8(eax));
    if (TEST_Z(LO8(ecx), 2)) goto loc_002162C9; /* je: equal / zero */

loc_002162C1: ;
    PUSH32(esp, esi);
    _fs0 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216190(); /* call 0x00216190 */

loc_002162C7: ;
    goto loc_00216305;

loc_002162C9: ;
    edx = MEM32(esp + 8);
    if (CMP_GE(MEM32(edx + 4), 0)) goto loc_002162FB; /* jge: greater or equal (signed >=) */

loc_002162D3: ;
    MEM8(eax + 6) = MEM8(eax + 6) + 1;
    if (CMP_BE(MEM8(eax + 6), 3)) goto loc_002162EA; /* jbe: below or equal (unsigned <=) */

loc_002162DC: ;
    SET_LO8(ecx, LO8(ecx) | 8);
    MEM8(eax) = LO8(ecx);
    ecx = esi;
    _fs1 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002142E4(); /* call 0x002142E4 */

loc_002162E8: ;
    goto loc_00216305;

loc_002162EA: ;
    PUSH32(esp, edx);
    ecx = esi;
    MEM32(edx + 0x14) = 4;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002162F9: ;
    goto loc_00216305;

loc_002162FB: ;
    MEM8(eax + 6) = MEM8(eax + 6) & 0;
    PUSH32(esp, esi);
    _fs2 = (uint32_t)(MEM8(eax + 6)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021652B(); /* call 0x0021652B */

loc_00216305: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00216309
 * Original: 0x00216309 - 0x00216359 (80 bytes, 33 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216309_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00216309: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    ecx = MEM32(ebp + 8);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_00216317: ;
    esi = eax;
    MEM8(esi) = MEM8(esi) | 2;
    ebx = 0; /* xor self */
    ebx++;
    MEM8(ebp + -4) = LO8(ebx);

loc_00216322: ;
    if (TEST_Z(MEM8(esi + 5), LO8(ebx))) goto loc_00216339; /* je: equal / zero */

loc_00216327: ;
    PUSH32(esp, MEM32(ebp + -4));
    ecx = MEM32(ebp + 8);
    _fs0 = (uint32_t)(MEM8(esi + 5)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021426D(); /* call 0x0021426D */

loc_00216332: ;
    SET_LO8(eax, LO8(ebx));
    SET_LO8(eax, ~LO8(eax));
    MEM8(esi + 5) = MEM8(esi + 5) & LO8(eax);

loc_00216339: ;
    ebx = ebx << 1;
    MEM8(ebp + -4) = MEM8(ebp + -4) + 1;
    SET_LO8(eax, MEM8(ebp + -4));
    if (CMP_BE(LO8(eax), MEM8(esi + 2))) goto loc_00216322; /* jbe: below or equal (unsigned <=) */

loc_00216346: ;
    /* test MEM8(esi), 8 - flags set for next jcc */
    _fs2 = (uint32_t)(MEM8(esi)); /* flag operand kept for a later jcc */
    POP32(esp, esi);
    POP32(esp, ebx);
    if (TEST_Z(LO8(_fs2), 8)) goto loc_00216355; /* je: equal / zero */

loc_0021634D: ;
    PUSH32(esp, MEM32(ebp + 8));
    PUSH32(esp, 0); sub_00216190(); /* call 0x00216190 */

loc_00216355: ;
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00216359
 * Original: 0x00216359 - 0x00216400 (167 bytes, 57 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216359(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00216359: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(esp + 0x10);
    ecx = esi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_00216366: ;
    SET_LO8(ebx, MEM8(eax));
    if (TEST_Z(LO8(ebx), 2)) goto loc_00216378; /* je: equal / zero */

loc_0021636D: ;
    PUSH32(esp, esi);
    PUSH32(esp, 0); sub_00216190(); /* call 0x00216190 */

loc_00216373: ;
    goto loc_002163FB;

loc_00216378: ;
    ecx = MEM32(esp + 0xC);
    edx = 0; /* xor self */
    if (CMP_L(MEM32(ecx + 4), edx)) goto loc_002163A0; /* jl: less (signed <) */

loc_00216383: ;
    ecx = 0; /* xor self */
    SET_LO8(ecx, MEM8(eax + 2));
    MEM8(eax + 6) = LO8(edx);
    SET_LO8(edx, 1);
    PUSH32(esp, esi);
    ecx++;
    SET_LO8(edx, LO8(edx) << LO8(ecx));
    SET_LO8(edx, LO8(edx) - 1);
    SET_LO8(edx, LO8(edx) & MEM8(eax + 0x38));
    MEM8(eax + 4) = LO8(edx);
    _fs0 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM8(eax + 0x38)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021652B(); /* call 0x0021652B */

loc_0021639E: ;
    goto loc_002163FB;

loc_002163A0: ;
    MEM8(eax + 6) = MEM8(eax + 6) + 1;
    if (CMP_BE(MEM8(eax + 6), 3)) goto loc_002163B7; /* jbe: below or equal (unsigned <=) */

loc_002163A9: ;
    SET_LO8(ebx, LO8(ebx) | 8);
    ecx = esi;
    MEM8(eax) = LO8(ebx);
    PUSH32(esp, 0); sub_002142E4(); /* call 0x002142E4 */

loc_002163B5: ;
    goto loc_002163FB;

loc_002163B7: ;
    MEM8(ecx) = 0x30;
    MEM8(ecx + 1) = 0x40;
    MEM32(ecx + 8) = 0x2161C2;
    MEM32(ecx + 0xC) = esi;
    MEM32(ecx + 0x10) = edx;
    MEM32(ecx + 0x18) = edx;
    MEM32(ecx + 0x14) = edx;
    MEM8(ecx + 0x1C) = LO8(edx);
    MEM8(ecx + 0x1D) = LO8(edx);
    MEM8(ecx + 0x1E) = LO8(edx);
    MEM8(ecx + 0x28) = 2;
    MEM8(ecx + 0x29) = 1;
    MEM16(ecx + 0x2A) = LO16(edx);
    SET_LO16(eax, ZX8(MEM8(eax + 1)));
    MEM16(ecx + 0x2C) = LO16(eax);
    MEM16(ecx + 0x2E) = LO16(edx);
    PUSH32(esp, ecx);
    ecx = esi;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002163FB: ;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00216400
 * Original: 0x00216400 - 0x002164C0 (192 bytes, 64 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216400(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00216400: ;
    PUSH32(esp, edi);
    edi = MEM32(esp + 0xC);
    ecx = edi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_0021640C: ;
    SET_LO8(ecx, MEM8(eax));
    if (TEST_Z(LO8(ecx), 2)) goto loc_0021641E; /* je: equal / zero */

loc_00216413: ;
    PUSH32(esp, edi);
    _fs0 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216190(); /* call 0x00216190 */

loc_00216419: ;
    goto loc_002164BC;

loc_0021641E: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    edx = 0; /* xor self */
    if (CMP_GE(MEM32(esi + 4), edx)) goto loc_00216452; /* jge: greater or equal (signed >=) */

loc_0021642A: ;
    MEM8(eax + 6) = MEM8(eax + 6) + 1;
    if (CMP_BE(MEM8(eax + 6), 3)) goto loc_00216441; /* jbe: below or equal (unsigned <=) */

loc_00216433: ;
    SET_LO8(ecx, LO8(ecx) | 8);
    MEM8(eax) = LO8(ecx);
    ecx = edi;
    _fs1 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002142E4(); /* call 0x002142E4 */

loc_0021643F: ;
    goto loc_002164BB;

loc_00216441: ;
    MEM32(esi + 0x14) = 4;
    PUSH32(esp, esi);

loc_00216449: ;
    ecx = edi;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00216450: ;
    goto loc_002164BB;

loc_00216452: ;
    SET_LO16(ecx, MEM16(eax + 0x3A));
    /* test LO8(ecx), 1 - flags set for next jcc */
    MEM8(eax + 6) = LO8(edx);
    if (TEST_Z(LO8(ecx), 1)) goto loc_00216467; /* je: equal / zero */

loc_0021645E: ;
    esi = 0; /* xor self */
    SET_LO16(ecx, LO16(ecx) & 0xFFFE);
    goto loc_00216474;

loc_00216467: ;
    if (TEST_Z(LO8(ecx), 2)) goto loc_002164B5; /* je: equal / zero */

loc_0021646C: ;
    esi = 0; /* xor self */
    esi++;
    SET_LO16(ecx, LO16(ecx) & 0xFFFD);

loc_00216474: ;
    MEM16(eax + 0x3A) = LO16(ecx);
    ecx = eax + 8;
    MEM8(ecx) = 0x30;
    MEM8(eax + 9) = 0x40;
    MEM32(eax + 0x10) = 0x2162AE;
    MEM32(eax + 0x14) = edi;
    MEM32(eax + 0x18) = edx;
    MEM32(eax + 0x20) = edx;
    MEM32(eax + 0x1C) = edx;
    MEM8(eax + 0x24) = LO8(edx);
    MEM8(eax + 0x25) = LO8(edx);
    MEM8(eax + 0x26) = LO8(edx);
    MEM8(eax + 0x30) = 0x20;
    MEM8(eax + 0x31) = 1;
    MEM16(eax + 0x32) = LO16(esi);
    MEM16(eax + 0x34) = LO16(edx);
    MEM16(eax + 0x36) = LO16(edx);
    PUSH32(esp, ecx);
    goto loc_00216449;

loc_002164B5: ;
    PUSH32(esp, edi);
    _fs2 = (uint32_t)(LO16(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021652B(); /* call 0x0021652B */

loc_002164BB: ;
    POP32(esp, esi);

loc_002164BC: ;
    POP32(esp, edi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002164C0
 * Original: 0x002164C0 - 0x0021652B (107 bytes, 33 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002164C0(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002164C0: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    ecx = esi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_002164CC: ;
    SET_LO8(ecx, MEM8(eax + 3));
    if (CMP_NE(LO8(ecx), MEM8(eax + 2))) goto loc_0021650B; /* jne: not equal / not zero */

loc_002164D4: ;
    ecx = MEM32(eax + 0x3C);
    MEM8(eax + 3) = MEM8(eax + 3) & 0;
    MEM8(eax + 0x26) = MEM8(eax + 0x26) & 0;
    MEM32(eax + 0x18) = ecx;
    ecx = eax + 0x38;
    MEM32(eax + 0x20) = ecx;
    ecx = ZX8(MEM8(eax + 7));
    MEM8(eax + 8) = 0x28;
    MEM8(eax + 9) = 0x41;
    MEM32(eax + 0x10) = 0x216359;
    MEM32(eax + 0x14) = esi;
    MEM32(eax + 0x1C) = ecx;
    MEM8(eax + 0x24) = 2;
    MEM8(eax + 0x25) = 1;
    goto loc_0021651C;

loc_0021650B: ;
    edx = MEM32(esp + 8);
    SET_LO8(ecx, LO8(ecx) + 1);
    MEM8(eax + 3) = LO8(ecx);
    _fs0 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    SET_LO16(ecx, ZX8(LO8(ecx)));
    MEM16(edx + 0x2C) = LO16(ecx);

loc_0021651C: ;
    eax = eax + 8;
    PUSH32(esp, eax);
    ecx = esi;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00216527: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_0021652B
 * Original: 0x0021652B - 0x002165F4 (201 bytes, 70 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021652B_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_0021652B: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(ebp + 8);
    PUSH32(esp, edi);
    ecx = esi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_0021653B: ;
    SET_LO8(ebx, MEM8(eax + 4));
    edx = 0; /* xor self */
    SET_LO8(ecx, 1);
    MEM8(eax + 3) = LO8(edx);
    MEM8(ebp + 0xB) = LO8(ebx);

loc_00216548: ;
    if (TEST_NZ(MEM8(ebp + 0xB), LO8(ecx))) goto loc_0021655C; /* jne: not equal / not zero */

loc_0021654D: ;
    MEM8(eax + 3) = MEM8(eax + 3) + 1;
    SET_LO8(ebx, MEM8(eax + 3));
    SET_LO8(ecx, LO8(ecx) << 1);
    if (CMP_BE(LO8(ebx), MEM8(eax + 2))) goto loc_00216548; /* jbe: below or equal (unsigned <=) */

loc_0021655A: ;
    goto loc_00216564;

loc_0021655C: ;
    SET_LO8(ecx, ~LO8(ecx));
    SET_LO8(ecx, LO8(ecx) & MEM8(eax + 4));
    _fs0 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM8(eax + 4)); /* flag operand kept for a later jcc */
    MEM8(eax + 4) = LO8(ecx);

loc_00216564: ;
    SET_LO8(ebx, MEM8(eax + 3));
    /* cmp LO8(ebx), MEM8(eax + 2) - flags set for next jcc */
    _fs2 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(MEM8(eax + 2)); /* flag operand kept for a later jcc */
    MEM8(eax + 0x26) = LO8(edx);
    ecx = eax + 8;
    if (CMP_BE(LO8(_fs2), LO8(_fs3))) goto loc_00216596; /* jbe: below or equal (unsigned <=) */

loc_00216572: ;
    edi = MEM32(eax + 0x3C);
    MEM32(eax + 0x18) = edi;
    edi = eax + 0x38;
    MEM32(eax + 0x20) = edi;
    edi = ZX8(MEM8(eax + 7));
    MEM8(ecx) = 0x28;
    MEM8(eax + 9) = 0x41;
    MEM32(eax + 0x10) = 0x216359;
    MEM8(eax + 0x25) = 1;
    goto loc_002165DB;

loc_00216596: ;
    /* cmp LO8(ebx), LO8(edx) - flags set for next jcc */
    edi = eax + 0x38;
    PUSH32(esp, 4);
    MEM32(eax + 0x20) = edi;
    POP32(esp, edi);
    MEM16(eax + 0x32) = LO16(edx);
    MEM8(eax + 0x31) = LO8(edx);
    MEM8(eax + 0x25) = LO8(edx);
    MEM32(eax + 0x18) = edx;
    MEM8(eax + 9) = 0x40;
    MEM8(ecx) = 0x30;
    MEM16(eax + 0x36) = LO16(edi);
    if (CMP_NE(LO8(ebx), LO8(edx))) goto loc_002165C8; /* jne: not equal / not zero */

loc_002165BB: ;
    MEM32(eax + 0x10) = 0x216400;
    MEM8(eax + 0x30) = 0xA0;
    goto loc_002165D7;

loc_002165C8: ;
    MEM32(eax + 0x10) = 0x216253;
    MEM8(eax + 0x30) = 0xA3;
    _fs4 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    SET_LO16(edx, ZX8(LO8(ebx)));

loc_002165D7: ;
    MEM16(eax + 0x34) = LO16(edx);

loc_002165DB: ;
    PUSH32(esp, ecx);
    ecx = esi;
    MEM32(eax + 0x14) = esi;
    MEM32(eax + 0x1C) = edi;
    MEM8(eax + 0x24) = 2;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002165ED: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002165F4
 * Original: 0x002165F4 - 0x00216624 (48 bytes, 16 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002165F4_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002165F4: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    ecx = esi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_00216600: ;
    /* test MEM8(eax), 2 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    if (TEST_Z(LO8(_fs0), 2)) goto loc_0021660D; /* je: equal / zero */

loc_00216606: ;
    PUSH32(esp, 0); sub_00216190(); /* call 0x00216190 */

loc_0021660B: ;
    goto loc_00216620;

loc_0021660D: ;
    if (CMP_EQ(MEM16(eax + 0x3A), 0)) goto loc_0021661B; /* je: equal / zero */

loc_00216614: ;
    _fs1 = (uint32_t)(MEM16(eax + 0x3A)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215F39(); /* call 0x00215F39 */

loc_00216619: ;
    goto loc_00216620;

loc_0021661B: ;
    PUSH32(esp, 0); sub_0021652B(); /* call 0x0021652B */

loc_00216620: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00216624
 * Original: 0x00216624 - 0x002166A4 (128 bytes, 45 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216624(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */

loc_00216624: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x14);
    ecx = edi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_00216632: ;
    esi = eax;
    MEM8(esi + 0x3A) = MEM8(esi + 0x3A) & 0xFE;
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(esi + 3));
    ecx = 0; /* xor self */
    SET_LO8(ecx, LO8(eax));
    SET_LO8(ebx, 1);
    PUSH32(esp, 5);
    PUSH32(esp, eax);
    ecx--;
    SET_LO8(ebx, LO8(ebx) << LO8(ecx));
    ecx = edi;
    _fs0 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213EBE(); /* call 0x00213EBE */

loc_00216650: ;
    SET_LO16(edx, ZX8(MEM8(esi + 3)));
    MEM8(esi + 5) = MEM8(esi + 5) | LO8(ebx);
    ecx = 0; /* xor self */
    eax = esi + 8;
    MEM32(esi + 0x18) = ecx;
    MEM32(esi + 0x20) = ecx;
    MEM32(esi + 0x1C) = ecx;
    MEM8(esi + 0x24) = LO8(ecx);
    MEM8(esi + 0x25) = LO8(ecx);
    MEM8(esi + 0x26) = LO8(ecx);
    MEM16(esi + 0x36) = LO16(ecx);
    PUSH32(esp, eax);
    ecx = edi;
    MEM8(eax) = 0x30;
    MEM8(esi + 9) = 0x40;
    MEM32(esi + 0x10) = 0x2165F4;
    MEM32(esi + 0x14) = edi;
    MEM8(esi + 0x30) = 0x23;
    MEM8(esi + 0x31) = 1;
    MEM16(esi + 0x32) = 0x10;
    MEM16(esi + 0x34) = LO16(edx);
    _fs2 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_0021669E: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002166A4
 * Original: 0x002166A4 - 0x0021673A (150 bytes, 48 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002166A4(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002166A4: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x14);
    ecx = edi;
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_002166B2: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40AD10);
    esi = eax;
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002166BF: ;
    eax = MEM32(esp + 0x10);
    ebx = 0; /* xor self */
    if (CMP_GE(MEM32(eax + 4), ebx)) goto loc_002166D2; /* jge: greater or equal (signed >=) */

loc_002166CA: ;
    PUSH32(esp, edi);
    _fs0 = (uint32_t)(MEM32(eax + 4)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216190(); /* call 0x00216190 */

loc_002166D0: ;
    goto loc_00216734;

loc_002166D2: ;
    SET_LO8(eax, MEM8(0x40ACAA));
    /* cmp LO8(eax), 7 - flags set for next jcc */
    MEM8(esi + 2) = LO8(eax);
    if (CMP_BE(LO8(eax), 7)) goto loc_002166E2; /* jbe: below or equal (unsigned <=) */

loc_002166DE: ;
    MEM8(esi + 2) = 7;

loc_002166E2: ;
    PUSH32(esp, ebx);
    ecx = edi;
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002144C2(); /* call 0x002144C2 */

loc_002166EA: ;
    eax = esi + 8;
    PUSH32(esp, eax);
    ecx = edi;
    MEM8(esi + 3) = 1;
    MEM8(eax) = 0x30;
    MEM8(esi + 9) = 0x40;
    MEM32(esi + 0x10) = 0x2164C0;
    MEM32(esi + 0x14) = edi;
    MEM32(esi + 0x18) = ebx;
    MEM32(esi + 0x20) = ebx;
    MEM32(esi + 0x1C) = ebx;
    MEM8(esi + 0x24) = LO8(ebx);
    MEM8(esi + 0x25) = LO8(ebx);
    MEM8(esi + 0x26) = LO8(ebx);
    MEM8(esi + 0x30) = 0x23;
    MEM8(esi + 0x31) = 3;
    MEM16(esi + 0x32) = 8;
    MEM16(esi + 0x34) = 1;
    MEM16(esi + 0x36) = LO16(ebx);
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00216734: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_0021673A
 * Original: 0x0021673A - 0x002167B6 (124 bytes, 37 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021673A(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021673A: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    PUSH32(esp, 0x40AD10);
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00216746: ;
    esi = MEM32(esp + 8);
    eax = 0; /* xor self */
    if (CMP_GE(MEM32(esi + 4), eax)) goto loc_0021675C; /* jge: greater or equal (signed >=) */

loc_00216751: ;
    PUSH32(esp, MEM32(esp + 0xC));
    _fs0 = (uint32_t)(MEM32(esi + 4)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216190(); /* call 0x00216190 */

loc_0021675A: ;
    goto loc_002167B2;

loc_0021675C: ;
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x10);
    PUSH32(esp, 8);
    POP32(esp, ecx);
    PUSH32(esp, eax);
    MEM8(esi) = 0x30;
    MEM8(esi + 1) = 0x40;
    MEM32(esi + 8) = 0x2166A4;
    MEM32(esi + 0xC) = edi;
    MEM32(esi + 0x10) = eax;
    MEM32(esi + 0x18) = 0x40ACA8;
    MEM32(esi + 0x14) = ecx;
    MEM8(esi + 0x1C) = 2;
    MEM8(esi + 0x1D) = 1;
    MEM8(esi + 0x1E) = LO8(eax);
    MEM8(esi + 0x28) = 0xA0;
    MEM8(esi + 0x29) = 6;
    MEM16(esi + 0x2A) = 0x2900;
    MEM16(esi + 0x2C) = LO16(eax);
    MEM16(esi + 0x2E) = LO16(ecx);
    PUSH32(esp, 0); sub_00215E1D(); /* call 0x00215E1D */

loc_002167A9: ;
    PUSH32(esp, esi);
    ecx = edi;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_002167B1: ;
    POP32(esp, edi);

loc_002167B2: ;
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_002167B6
 * Original: 0x002167B6 - 0x002168A2 (236 bytes, 77 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002167B6_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002167B6: ;
    PUSH32(esp, ebp);
    ebp = esp;
    ecx = MEM32(ebp + 0xC);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    PUSH32(esp, 0); sub_00214BBA(); /* call 0x00214BBA */

loc_002167C4: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0x40AD10);
    edi = eax;
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002167D1: ;
    esi = MEM32(ebp + 8);
    ebx = 0; /* xor self */
    if (CMP_GE(MEM32(esi + 4), ebx)) goto loc_002167E9; /* jge: greater or equal (signed >=) */

loc_002167DB: ;
    PUSH32(esp, MEM32(ebp + 0xC));
    PUSH32(esp, esi);
    _fs0 = (uint32_t)(MEM32(esi + 4)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216087(); /* call 0x00216087 */

loc_002167E4: ;
    goto loc_0021689B;

loc_002167E9: ;
    eax = 0x40ACA8;
    ecx = 0; /* xor self */

loc_002167F0: ;
    eax = ZX8(MEM8(eax));
    ecx = ecx + eax;
    eax = ecx + 0x40ACA8;
    if (CMP_NE(MEM8(eax + 1), 5)) goto loc_002167F0; /* jne: not equal / not zero */

loc_00216801: ;
    if (CMP_A(MEM16(eax + 4), 4)) goto loc_00216810; /* ja: above (unsigned >) */

loc_00216808: ;
    SET_LO8(ecx, MEM8(eax + 4));
    MEM8(edi + 7) = LO8(ecx);
    goto loc_00216814;

loc_00216810: ;
    _fs2 = (uint32_t)(MEM16(eax + 4)); /* flag operand kept for a later jcc */
    MEM8(edi + 7) = 4;

loc_00216814: ;
    SET_LO8(ecx, MEM8(eax + 2));
    MEM8(edi + 1) = LO8(ecx);
    MEM8(esi) = 0x20;
    MEM8(esi + 1) = 2;
    MEM32(esi + 8) = ebx;
    SET_LO8(ecx, MEM8(eax + 2));
    MEM8(esi + 0x15) = LO8(ecx);
    SET_LO8(eax, MEM8(eax + 3));
    ecx = MEM32(ebp + 0xC);
    SET_LO8(eax, LO8(eax) & 3);
    MEM8(esi + 0x16) = LO8(eax);
    MEM8(esi + 0x17) = 0x10;
    SET_LO16(eax, ZX8(MEM8(edi + 7)));
    PUSH32(esp, esi);
    MEM16(esi + 0x1C) = LO16(eax);
    _fs3 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_00216848: ;
    if (TEST_S(eax, eax)) goto loc_002167DB; /* jl: less (signed <) */

loc_0021684C: ;
    eax = MEM32(esi + 0x10);
    MEM32(edi + 0x3C) = eax;
    edi = MEM32(ebp + 0xC);
    PUSH32(esp, ebx);
    MEM8(esi) = 0x30;
    MEM8(esi + 1) = 0x40;
    MEM32(esi + 8) = 0x21673A;
    MEM32(esi + 0xC) = edi;
    MEM32(esi + 0x10) = ebx;
    MEM32(esi + 0x18) = ebx;
    MEM32(esi + 0x14) = ebx;
    MEM8(esi + 0x1C) = LO8(ebx);
    MEM8(esi + 0x1D) = LO8(ebx);
    MEM8(esi + 0x1E) = LO8(ebx);
    MEM8(esi + 0x28) = LO8(ebx);
    MEM8(esi + 0x29) = 9;
    MEM16(esi + 0x2A) = 1;
    MEM16(esi + 0x2C) = LO16(ebx);
    MEM16(esi + 0x2E) = LO16(ebx);
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00215E1D(); /* call 0x00215E1D */

loc_00216893: ;
    PUSH32(esp, esi);
    ecx = edi;
    PUSH32(esp, 0); sub_00214F61(); /* call 0x00214F61 */

loc_0021689B: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    POP32(esp, ebp);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00216988
 * Original: 0x00216988 - 0x00216A17 (143 bytes, 56 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216988_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00216988: ;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    esi = ecx;
    /* cmp MEM8(esi + 0x460), 0 - flags set for next jcc */
    ebp = edx;
    SET_LO8(ebx, 1);
    if (CMP_BE(MEM8(esi + 0x460), 0)) goto loc_00216A12; /* jbe: below or equal (unsigned <=) */

loc_0021699B: ;
    _fs0 = (uint32_t)(MEM8(esi + 0x460)); /* flag operand kept for a later jcc */
    MEM8(esp + 0xC) = LO8(ebx);
    PUSH32(esp, edi);

loc_002169A0: ;
    SET_LO16(eax, ZX8(LO8(ebx)));
    if (TEST_Z(MEM16(ebp), LO16(eax))) goto loc_002169FD; /* je: equal / zero */

loc_002169AA: ;
    ecx = 0; /* xor self */
    SET_LO16(ecx, MEM16(ebp + 2));
    ecx = ecx & eax;
    if (TEST_Z(LO16(ecx), LO16(ecx))) goto loc_002169DF; /* je: equal / zero */

loc_002169B7: ;
    ecx = esi + 0x461;
    SET_LO8(eax, MEM8(ecx));
    if (TEST_Z(LO8(ebx), LO8(eax))) goto loc_002169CF; /* je: equal / zero */

loc_002169C3: ;
    PUSH32(esp, MEM32(esp + 0x10));
    PUSH32(esp, esi);
    _fs1 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002143AA(); /* call 0x002143AA */

loc_002169CD: ;
    goto loc_002169D3;

loc_002169CF: ;
    SET_LO8(eax, LO8(eax) | LO8(ebx));
    MEM8(ecx) = LO8(eax);

loc_002169D3: ;
    PUSH32(esp, MEM32(esp + 0x10));
    PUSH32(esp, esi);
    _fs3 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00214088(); /* call 0x00214088 */

loc_002169DD: ;
    goto loc_002169FD;

loc_002169DF: ;
    edi = esi + 0x461;
    SET_LO8(eax, MEM8(edi));
    if (TEST_Z(LO8(ebx), LO8(eax))) goto loc_002169FD; /* je: equal / zero */

loc_002169EB: ;
    PUSH32(esp, MEM32(esp + 0x10));
    SET_LO8(ecx, LO8(ebx));
    SET_LO8(ecx, ~LO8(ecx));
    SET_LO8(ecx, LO8(ecx) & LO8(eax));
    PUSH32(esp, esi);
    MEM8(edi) = LO8(ecx);
    _fs5 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002143AA(); /* call 0x002143AA */

loc_002169FD: ;
    MEM8(esp + 0x10) = MEM8(esp + 0x10) + 1;
    SET_LO8(eax, MEM8(esp + 0x10));
    SET_LO8(ebx, LO8(ebx) << 1);
    SET_LO8(eax, LO8(eax) - 1);
    if (CMP_B(LO8(eax), MEM8(esi + 0x460))) goto loc_002169A0; /* jb: below (unsigned <) */

loc_00216A11: ;
    POP32(esp, edi);

loc_00216A12: ;
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    POP32(esp, ecx);
    esp += 4; return; /* ret */

}

/**
 * sub_00216A17
 * Original: 0x00216A17 - 0x00216A64 (77 bytes, 25 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216A17_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;

loc_00216A17: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    eax = MEM32(ebp + 8);
    ecx = MEM32(ebp + 0x10);
    edx = MEM32(ebp + 0xC);
    MEM32(eax + 0x470) = ecx;
    ecx = MEM32(ebp + 0x14);
    PUSH32(esp, esi);
    MEM32(eax + 0x474) = ecx;
    ecx = MEM32(eax);
    MEM16(ebp + 8) = 0x10;
    esi = MEM32(ebp + 8);
    MEM32(ecx + edx * 4 + 0x50) = esi;
    esi = eax + 0x4A0;
    PUSH32(esp, esi);
    edx = edx | 0xFFFFFFFFu;
    PUSH32(esp, edx);
    ecx = 0xFFF0BDC0u;
    PUSH32(esp, ecx);
    eax = eax + 0x478;
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x21846C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00216A5F: ;
    POP32(esp, esi);
    POP32(esp, ebp);
    esp += 20; return; /* ret 16 */

}

/**
 * sub_00216A64
 * Original: 0x00216A64 - 0x00216A81 (29 bytes, 11 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216A64_gen(void)
{
    uint32_t ebp = g_seh_ebp;

loc_00216A64: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    eax = MEM32(ebp + 8);
    eax = MEM32(eax);
    ecx = MEM32(ebp + 0xC);
    MEM16(ebp + -4) = 1;
    edx = MEM32(ebp + -4);
    MEM32(eax + ecx * 4 + 0x50) = edx;
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 12; return; /* ret 8 */

}

/**
 * sub_00216A81
 * Original: 0x00216A81 - 0x00216AAC (43 bytes, 15 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216A81(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00216A81: ;
    ecx = MEM32(esp + 8);
    eax = ecx + 0x470;
    edx = MEM32(eax);
    ecx = ecx + 0x474;
    /* test edx, edx - flags set for next jcc */
    PUSH32(esp, esi);
    esi = MEM32(ecx);
    if (TEST_Z(edx, edx)) goto loc_00216AA8; /* je: equal / zero */

loc_00216A9A: ;
    MEM32(eax) = MEM32(eax) & 0;
    MEM32(ecx) = MEM32(ecx) & 0;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, esi);
    PUSH32(esp, 0x80000600u);
    _fs0 = (uint32_t)(MEM32(ecx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = edx; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00216AA8: ;
    POP32(esp, esi);
    esp += 20; return; /* ret 16 */

}

/**
 * sub_00216AAC
 * Original: 0x00216AAC - 0x00216B6B (191 bytes, 64 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216AAC_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00216AAC: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x1C;
    PUSH32(esp, esi);
    esi = ecx;
    eax = MEM32(esi);
    edx = ZX8(MEM8(esi + 0x460));
    ecx = eax + 0x54;
    eax = MEM32(ecx);
    PUSH32(esp, edi);
    eax = 0; /* xor self */
    /* test edx, edx - flags set for next jcc */
    edi = ebp + -8;
    MEM32(edi) = eax; edi += 4; /* stosd */
    MEM32(ebp + -12) = 1;
    if (CMP_BE(edx & edx, 0)) goto loc_00216B5D; /* jbe: below or equal (unsigned <=) */

loc_00216AD9: ;
    MEM32(ebp + -16) = ecx;
    MEM32(ebp + -20) = edx;
    PUSH32(esp, ebx);

loc_00216AE0: ;
    edi = MEM32(ecx);
    MEM32(ebp + -4) = edi;
    if (TEST_Z(MEM8(ebp + -2), 0x10)) goto loc_00216B2A; /* je: equal / zero */

loc_00216AEB: ;
    ecx = MEM32(esi + 0x474);
    ebx = esi + 0x470;
    eax = MEM32(ebx);
    /* test eax, eax - flags set for next jcc */
    MEM32(ebp + -28) = eax;
    MEM32(ebp + -24) = ecx;
    if (TEST_Z(eax, eax)) goto loc_00216B2A; /* je: equal / zero */

loc_00216B03: ;
    eax = esi + 0x478;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218470); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00216B10: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(ebp + -24));
    MEM32(ebx) = MEM32(ebx) & 0;
    MEM32(esi + 0x474) = MEM32(esi + 0x474) & 0;
    edi = edi & 0x200;
    edi = edi << 0xF;
    PUSH32(esp, edi);
    { uint32_t _icall_t = MEM32(ebp + -28); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00216B2A: ;
    if (TEST_Z(MEM8(ebp + -2), 1)) goto loc_00216B41; /* je: equal / zero */

loc_00216B30: ;
    eax = MEM32(ebp + -12);
    MEM16(ebp + -8) = MEM16(ebp + -8) | LO16(eax);
    if (TEST_Z(MEM8(ebp + -4), 1)) goto loc_00216B41; /* je: equal / zero */

loc_00216B3D: ;
    MEM16(ebp + -6) = MEM16(ebp + -6) | LO16(eax);

loc_00216B41: ;
    MEM16(ebp + -4) = MEM16(ebp + -4) & 0;
    ecx = MEM32(ebp + -16);
    eax = MEM32(ebp + -4);
    MEM32(ebp + -12) = MEM32(ebp + -12) << 1;
    MEM32(ecx) = eax;
    ecx = ecx + 4;
    MEM32(ebp + -20) = MEM32(ebp + -20) - 1;
    _fs1 = (uint32_t)(MEM32(ebp + -20)); /* flag operand kept for a later jcc */
    MEM32(ebp + -16) = ecx;
    if ((_fs1 != 0)) goto loc_00216AE0; /* jne: not equal / not zero */

loc_00216B5C: ;
    POP32(esp, ebx);

loc_00216B5D: ;
    edx = ebp + -8;
    ecx = esi;
    PUSH32(esp, 0); sub_00216988(); /* call 0x00216988 */

loc_00216B67: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00216B6B
 * Original: 0x00216B6B - 0x00216B88 (29 bytes, 7 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216B6B_gen(void)
{

loc_00216B6B: ;
    eax = MEM32(esp + 4);
    MEM32(eax + 8) = MEM32(eax + 8) | 0xFFFFFFFFu;
    MEM8(eax + 0x1F) = MEM8(eax + 0x1F) | 0xFF;
    ecx = MEM32(0xC26A0C);
    MEM32(eax + 0x14) = ecx;
    MEM32(0xC26A0C) = eax;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00216B88
 * Original: 0x00216B88 - 0x00216BC5 (61 bytes, 23 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216B88_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00216B88: ;
    /* cmp MEM8(edx + 0x11), 0 - flags set for next jcc */
    eax = MEM32(ecx);
    _fs0 = (uint32_t)(MEM8(edx + 0x11)); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    if (CMP_NE(LO8(_fs0), 0)) goto loc_00216B9C; /* jne: not equal / not zero */

loc_00216B91: ;
    esi = ecx + 0x40C;
    eax = eax + 0x20;
    goto loc_00216BA5;

loc_00216B9C: ;
    esi = ecx + 0x410;
    eax = eax + 0x28;

loc_00216BA5: ;
    ecx = MEM32(esi);
    MEM32(edx + 0x18) = ecx;
    MEM32(esi) = edx;
    ecx = MEM32(edx + 0x18);
    /* test ecx, ecx - flags set for next jcc */
    POP32(esp, esi);
    if (TEST_NZ(ecx, ecx)) goto loc_00216BB9; /* jne: not equal / not zero */

loc_00216BB4: ;
    MEM32(edx + 0xC) = MEM32(edx + 0xC) & ecx;
    goto loc_00216BBF;

loc_00216BB9: ;
    _fs1 = (uint32_t)(MEM32(edx + 0xC)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    ecx = MEM32(ecx + 0x14);
    MEM32(edx + 0xC) = ecx;

loc_00216BBF: ;
    ecx = MEM32(edx + 0x14);
    MEM32(eax) = ecx;
    esp += 4; return; /* ret */

}

/**
 * sub_00216BC5
 * Original: 0x00216BC5 - 0x00216C15 (80 bytes, 33 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216BC5_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00216BC5: ;
    /* cmp MEM8(edx + 0x11), 0 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(edx + 0x11)); /* flag operand kept for a later jcc */
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    if (CMP_NE(LO8(_fs0), 0)) goto loc_00216BDA; /* jne: not equal / not zero */

loc_00216BCD: ;
    esi = ecx + 0x40C;
    ecx = MEM32(ecx);
    ecx = ecx + 0x20;
    goto loc_00216BE5;

loc_00216BDA: ;
    esi = ecx + 0x410;
    ecx = MEM32(ecx);
    ecx = ecx + 0x28;

loc_00216BE5: ;
    eax = MEM32(esi);
    edi = 0; /* xor self */

loc_00216BE9: ;
    if (CMP_EQ(edx, eax)) goto loc_00216BF6; /* je: equal / zero */

loc_00216BED: ;
    edi = eax;
    eax = MEM32(eax + 0x18);
    if (TEST_NZ(eax, eax)) goto loc_00216BE9; /* jne: not equal / not zero */

loc_00216BF6: ;
    if (TEST_Z(edi, edi)) goto loc_00216C08; /* je: equal / zero */

loc_00216BFA: ;
    ecx = MEM32(eax + 0x18);
    MEM32(edi + 0x18) = ecx;
    eax = MEM32(eax + 0xC);
    MEM32(edi + 0xC) = eax;
    goto loc_00216C12;

loc_00216C08: ;
    edx = MEM32(eax + 0x18);
    MEM32(esi) = edx;
    eax = MEM32(eax + 0xC);
    MEM32(ecx) = eax;

loc_00216C12: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_00216C15
 * Original: 0x00216C15 - 0x00216C2B (22 bytes, 12 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216C15_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00216C15: ;
    eax = 0; /* xor self */
    if (CMP_BE(ecx & ecx, 0)) goto loc_00216C2A; /* jbe: below or equal (unsigned <=) */

loc_00216C1B: ;
    PUSH32(esp, esi);

loc_00216C1C: ;
    esi = edx;
    esi = esi & 1;
    edx = edx >> 1;
    ecx--;
    eax = esi + eax * 2;
    if ((ecx != 0)) goto loc_00216C1C; /* jne: not equal / not zero */

loc_00216C29: ;
    POP32(esp, esi);

loc_00216C2A: ;
    esp += 4; return; /* ret */

}

/**
 * sub_00216C2B
 * Original: 0x00216C2B - 0x00216CA2 (119 bytes, 50 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216C2B_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00216C2B: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, esi);
    esi = ecx;
    SET_LO8(ecx, MEM8(ebp + 8));
    /* cmp LO8(ecx), 0x20 - flags set for next jcc */
    PUSH32(esp, edi);
    edi = edx;
    if (CMP_B(LO8(ecx), 0x20)) goto loc_00216C53; /* jb: below (unsigned <) */

loc_00216C3D: ;
    edx = ZX8(LO8(ecx));
    PUSH32(esp, 5);
    edx = edx - 0x20;
    POP32(esp, ecx);
    _fs0 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216C15(); /* call 0x00216C15 */

loc_00216C4B: ;
    ecx = MEM32(esi + 8);
    MEM32(ecx + eax * 4) = edi;
    goto loc_00216C9C;

loc_00216C53: ;
    MEM8(ebp + 0xB) = MEM8(ebp + 0xB) & 0;
    SET_LO8(eax, LO8(ecx));
    SET_LO8(eax, LO8(eax) << 1);
    PUSH32(esp, ebx);
    SET_LO8(eax, LO8(eax) + 1);
    SET_LO8(ebx, LO8(ecx));
    MEM8(ebp + -4) = LO8(eax);
    SET_LO8(ebx, LO8(ebx) << 1);

loc_00216C65: ;
    eax = ZX8(LO8(eax));
    eax = eax << 4;
    eax = eax + esi + 0xC;
    if (CMP_NE(MEM32(eax + 8), 0)) goto loc_00216C83; /* jne: not equal / not zero */

loc_00216C75: ;
    PUSH32(esp, MEM32(ebp + -4));
    edx = edi;
    ecx = esi;
    _fs1 = (uint32_t)(MEM32(eax + 8)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216C2B(); /* call 0x00216C2B */

loc_00216C81: ;
    goto loc_00216C89;

loc_00216C83: ;
    eax = MEM32(eax + 0xC);
    MEM32(eax + 0xC) = edi;

loc_00216C89: ;
    SET_LO8(eax, LO8(ebx));
    /* test LO8(eax), LO8(eax) - flags set for next jcc */
    MEM8(ebp + -4) = LO8(eax);
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_00216C9B; /* je: equal / zero */

loc_00216C92: ;
    MEM8(ebp + 0xB) = MEM8(ebp + 0xB) + 1;
    if (CMP_B(MEM8(ebp + 0xB), 2)) goto loc_00216C65; /* jb: below (unsigned <) */

loc_00216C9B: ;
    POP32(esp, ebx);

loc_00216C9C: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00216CA2
 * Original: 0x00216CA2 - 0x00216E7E (476 bytes, 172 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216CA2_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00216CA2: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x10;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = edx;
    /* cmp MEM8(esi + 0x11), 3 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(esi + 0x11)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);
    if (CMP_NE(LO8(_fs0), 3)) goto loc_00216D06; /* jne: not equal / not zero */

loc_00216CB3: ;
    SET_LO8(eax, 0x20);
    if (CMP_AE(MEM8(esi + 0x13), LO8(eax))) goto loc_00216CC3; /* jae: above or equal (unsigned >=) */

loc_00216CBA: ;
    SET_LO8(edx, MEM8(esi + 0x13));

loc_00216CBD: ;
    SET_LO8(eax, LO8(eax) >> 1);
    if (CMP_A(LO8(eax), LO8(edx))) goto loc_00216CBD; /* ja: above (unsigned >) */

loc_00216CC3: ;
    SET_LO8(ebx, LO8(eax));
    SET_LO8(ebx, LO8(ebx) << 1);
    SET_LO8(ebx, LO8(ebx) - 1);
    /* cmp LO8(eax), LO8(ebx) - flags set for next jcc */
    edi = 0x2EE0;
    MEM8(ebp + -1) = LO8(eax);
    if (CMP_A(LO8(eax), LO8(ebx))) goto loc_00216D12; /* ja: above (unsigned >) */

loc_00216CD5: ;
    eax = ZX8(LO8(eax));
    eax = eax << 4;
    edx = eax + ecx + 0x10;

loc_00216CDF: ;
    eax = 0; /* xor self */
    SET_LO16(eax, MEM16(edx + -2));
    SET_LO16(eax, LO16(eax) + MEM16(edx + 2));
    SET_LO16(eax, LO16(eax) + MEM16(edx));
    if (CMP_AE(LO16(eax), LO16(edi))) goto loc_00216CF9; /* jae: above or equal (unsigned >=) */

loc_00216CF1: ;
    _fs1 = (uint32_t)(LO16(eax)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(LO16(edi)); /* flag operand kept for a later jcc */
    edi = eax;
    SET_LO8(eax, MEM8(ebp + -1));
    MEM8(ebp + -5) = LO8(eax);

loc_00216CF9: ;
    MEM8(ebp + -1) = MEM8(ebp + -1) + 1;
    edx = edx + 0x10;
    if (CMP_BE(MEM8(ebp + -1), LO8(ebx))) goto loc_00216CDF; /* jbe: below or equal (unsigned <=) */

loc_00216D04: ;
    goto loc_00216D12;

loc_00216D06: ;
    SET_LO16(edi, MEM16(ecx + 0x10));
    SET_LO16(edi, LO16(edi) + MEM16(ecx + 0xE));
    MEM8(ebp + -5) = MEM8(ebp + -5) & 0;

loc_00216D12: ;
    SET_LO16(eax, MEM16(esi + 0x22));
    edi = ZX16(LO16(edi));
    edx = ZX16(LO16(eax));
    edx = edx + edi;
    edi = ZX16(MEM16(ecx + 0x414));
    if (CMP_LE(edx, edi)) goto loc_00216D33; /* jle: less or equal (signed <=) */

loc_00216D29: ;
    eax = 0x80000800u;
    goto loc_00216E79;

loc_00216D33: ;
    SET_LO8(edx, MEM8(ebp + -5));
    edi = ZX8(LO8(edx));
    edi = edi << 4;
    edi = edi + ecx + 0xC;
    MEM8(esi + 0x12) = LO8(edx);
    MEM16(edi + 2) = MEM16(edi + 2) + LO16(eax);
    if (TEST_NZ(LO8(edx), LO8(edx))) goto loc_00216D52; /* jne: not equal / not zero */

loc_00216D4B: ;
    SET_LO8(eax, 1);
    MEM8(ebp + -1) = LO8(eax);
    goto loc_00216D63;

loc_00216D52: ;
    SET_LO8(eax, LO8(edx));
    SET_LO8(eax, LO8(eax) << 1);
    MEM8(ebp + -1) = LO8(eax);
    SET_LO8(eax, LO8(edx));
    SET_LO8(eax, LO8(eax) << 1);
    SET_LO8(eax, LO8(eax) + 1);
    if (CMP_A(LO8(eax), 0x40)) goto loc_00216DA3; /* ja: above (unsigned >) */

loc_00216D63: ;
    if (CMP_A(MEM8(ebp + -1), LO8(eax))) goto loc_00216D95; /* ja: above (unsigned >) */

loc_00216D68: ;
    edx = ZX8(MEM8(ebp + -1));
    edx = edx << 4;
    edx = edx + ecx + 0x12;
    MEM32(ebp + -16) = edx;
    SET_LO8(edx, LO8(eax));
    SET_LO8(edx, LO8(edx) - MEM8(ebp + -1));
    SET_LO8(edx, LO8(edx) + 1);
    _fs3 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    edx = ZX8(LO8(edx));
    MEM32(ebp + -12) = edx;
    edx = MEM32(ebp + -16);

loc_00216D86: ;
    SET_LO16(ebx, MEM16(esi + 0x22));
    MEM16(edx) = MEM16(edx) + LO16(ebx);
    edx = edx + 0x10;
    MEM32(ebp + -12) = MEM32(ebp + -12) - 1;
    if ((MEM32(ebp + -12) != 0)) goto loc_00216D86; /* jne: not equal / not zero */

loc_00216D95: ;
    MEM8(ebp + -1) = MEM8(ebp + -1) << 1;
    SET_LO8(eax, LO8(eax) << 1);
    SET_LO8(eax, LO8(eax) + 1);
    if (CMP_BE(LO8(eax), 0x40)) goto loc_00216D63; /* jbe: below or equal (unsigned <=) */

loc_00216DA0: ;
    SET_LO8(edx, MEM8(ebp + -5));

loc_00216DA3: ;
    /* cmp LO8(edx), 1 - flags set for next jcc */
    MEM8(ebp + -1) = LO8(edx);
    if (CMP_BE(LO8(edx), 1)) goto loc_00216E0C; /* jbe: below or equal (unsigned <=) */

loc_00216DAB: ;
    SET_LO8(eax, MEM8(ebp + -1));
    edx = ZX8(MEM8(ebp + -1));
    SET_LO8(eax, LO8(eax) ^ 1);
    eax = ZX8(LO8(eax));
    edx = edx << 4;
    edx = edx + ecx + 0xC;
    eax = eax << 4;
    ebx = 0; /* xor self */
    SET_LO16(ebx, MEM16(edx + 4));
    SET_LO16(edx, MEM16(edx + 2));
    eax = eax + ecx + 0xC;
    MEM16(ebp + -12) = LO16(edx);
    edx = ZX16(MEM16(eax + 4));
    eax = ZX16(MEM16(eax + 2));
    edx = edx + eax;
    eax = ZX16(MEM16(ebp + -12));
    MEM32(ebp + -16) = ebx;
    ebx = ZX16(LO16(ebx));
    eax = eax + ebx;
    if (CMP_LE(eax, edx)) goto loc_00216E0C; /* jle: less or equal (signed <=) */

loc_00216DED: ;
    SET_LO8(eax, MEM8(ebp + -1));
    ebx = MEM32(ebp + -16);
    edx = MEM32(ebp + -12);
    SET_LO8(eax, LO8(eax) >> 1);
    edx = edx + ebx;
    ebx = ZX8(LO8(eax));
    ebx = ebx << 4;
    /* cmp LO8(eax), 1 - flags set for next jcc */
    MEM16(ebx + ecx + 0x10) = LO16(edx);
    MEM8(ebp + -1) = LO8(eax);
    if (CMP_A(LO8(eax), 1)) goto loc_00216DAB; /* ja: above (unsigned >) */

loc_00216E0C: ;
    if (CMP_NE(MEM8(ebp + -1), 1)) goto loc_00216E1E; /* jne: not equal / not zero */

loc_00216E12: ;
    SET_LO16(eax, MEM16(ecx + 0x20));
    SET_LO16(eax, LO16(eax) + MEM16(ecx + 0x1E));
    _fs4 = (uint32_t)(LO16(eax)); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(MEM16(ecx + 0x1E)); /* flag operand kept for a later jcc */
    MEM16(ecx + 0x10) = LO16(eax);

loc_00216E1E: ;
    eax = MEM32(edi + 8);
    edx = 0; /* xor self */
    if (CMP_NE(eax, edx)) goto loc_00216E5D; /* jne: not equal / not zero */

loc_00216E27: ;
    SET_LO8(eax, MEM8(ebp + -5));
    goto loc_00216E30;

loc_00216E2C: ;
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_00216E3E; /* je: equal / zero */

loc_00216E30: ;
    SET_LO8(eax, LO8(eax) >> 1);
    ebx = ZX8(LO8(eax));
    ebx = ebx << 4;
    if (CMP_EQ(MEM32(ebx + ecx + 0x14), edx)) goto loc_00216E2C; /* je: equal / zero */

loc_00216E3E: ;
    eax = ZX8(LO8(eax));
    eax = eax << 4;
    eax = MEM32(eax + ecx + 0x14);
    if (CMP_EQ(eax, edx)) goto loc_00216E52; /* je: equal / zero */

loc_00216E4C: ;
    _fs6 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs7 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    eax = MEM32(eax + 0x14);
    MEM32(esi + 0xC) = eax;

loc_00216E52: ;
    MEM32(edi + 8) = esi;
    MEM32(edi + 0xC) = esi;
    MEM32(esi + 0x18) = edx;
    goto loc_00216E6C;

loc_00216E5D: ;
    MEM32(esi + 0x18) = eax;
    MEM32(edi + 8) = esi;
    eax = MEM32(esi + 0x18);
    eax = MEM32(eax + 0x14);
    MEM32(esi + 0xC) = eax;

loc_00216E6C: ;
    PUSH32(esp, MEM32(ebp + -5));
    edx = MEM32(esi + 0x14);
    PUSH32(esp, 0); sub_00216C2B(); /* call 0x00216C2B */

loc_00216E77: ;
    eax = 0; /* xor self */

loc_00216E79: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00216E7E
 * Original: 0x00216E7E - 0x00216FF7 (377 bytes, 138 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216E7E_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00216E7E: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x14;
    SET_LO16(eax, MEM16(edx + 0x22));
    MEM32(ebp + -4) = MEM32(ebp + -4) & 0;
    PUSH32(esp, ebx);
    SET_LO8(ebx, MEM8(edx + 0x12));
    MEM16(ebp + -16) = LO16(eax);
    eax = ZX8(LO8(ebx));
    PUSH32(esp, esi);
    eax = eax << 4;
    esi = ecx;
    PUSH32(esp, edi);
    edi = eax + esi + 0xC;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = MEM32(edi + 8);
    MEM32(ebp + -20) = edx;
    MEM8(ebp + -12) = LO8(ebx);

loc_00216EAB: ;
    if (CMP_EQ(eax, edx)) goto loc_00216EB9; /* je: equal / zero */

loc_00216EAF: ;
    MEM32(ebp + -4) = eax;
    eax = MEM32(eax + 0x18);
    if (TEST_NZ(eax, eax)) goto loc_00216EAB; /* jne: not equal / not zero */

loc_00216EB9: ;
    ecx = MEM32(eax + 0x18);
    if (TEST_NZ(ecx, ecx)) goto loc_00216EF4; /* jne: not equal / not zero */

loc_00216EC0: ;
    ecx = MEM32(ebp + -4);
    edx = 0; /* xor self */
    /* test LO8(ebx), LO8(ebx) - flags set for next jcc */
    MEM32(edi + 0xC) = ecx;
    MEM32(ebp + -8) = edx;
    if (TEST_Z(LO8(ebx), LO8(ebx))) goto loc_00216EFC; /* je: equal / zero */

loc_00216ECF: ;
    SET_LO8(edx, LO8(ebx));
    goto loc_00216ED7;

loc_00216ED3: ;
    if (TEST_Z(LO8(edx), LO8(edx))) goto loc_00216EE6; /* je: equal / zero */

loc_00216ED7: ;
    SET_LO8(edx, LO8(edx) >> 1);
    ecx = ZX8(LO8(edx));
    ecx = ecx << 4;
    if (CMP_EQ(MEM32(ecx + esi + 0x14), 0)) goto loc_00216ED3; /* je: equal / zero */

loc_00216EE6: ;
    ecx = ZX8(LO8(edx));
    ecx = ecx << 4;
    ecx = MEM32(ecx + esi + 0x14);
    if (TEST_Z(ecx, ecx)) goto loc_00216EF9; /* je: equal / zero */

loc_00216EF4: ;
    edx = MEM32(ecx + 0x14);
    goto loc_00216EFC;

loc_00216EF9: ;
    edx = MEM32(ebp + -8);

loc_00216EFC: ;
    ecx = MEM32(ebp + -4);
    /* test ecx, ecx - flags set for next jcc */
    eax = MEM32(eax + 0x18);
    if (TEST_NZ(ecx, ecx)) goto loc_00216F15; /* jne: not equal / not zero */

loc_00216F06: ;
    PUSH32(esp, MEM32(ebp + -12));
    ecx = esi;
    MEM32(edi + 8) = eax;
    _fs1 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216C2B(); /* call 0x00216C2B */

loc_00216F13: ;
    goto loc_00216F1B;

loc_00216F15: ;
    MEM32(ecx + 0x18) = eax;
    MEM32(ecx + 0xC) = edx;

loc_00216F1B: ;
    SET_LO16(eax, MEM16(ebp + -16));
    MEM16(edi + 2) = MEM16(edi + 2) - LO16(eax);
    if (TEST_NZ(LO8(ebx), LO8(ebx))) goto loc_00216FEE; /* jne: not equal / not zero */

loc_00216F2B: ;
    SET_LO8(eax, 1);
    SET_LO8(ecx, LO8(eax));

loc_00216F2F: ;
    if (CMP_A(LO8(ecx), LO8(eax))) goto loc_00216F5B; /* ja: above (unsigned >) */

loc_00216F33: ;
    edx = ZX8(LO8(ecx));
    edx = edx << 4;
    edi = edx + esi + 0x12;
    SET_LO8(edx, LO8(eax));
    SET_LO8(edx, LO8(edx) - LO8(ecx));
    SET_LO8(edx, LO8(edx) + 1);
    _fs2 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    edx = ZX8(LO8(edx));
    MEM32(ebp + -4) = edx;

loc_00216F49: ;
    edx = MEM32(ebp + -20);
    SET_LO16(edx, MEM16(edx + 0x22));
    MEM16(edi) = MEM16(edi) - LO16(edx);
    edi = edi + 0x10;
    MEM32(ebp + -4) = MEM32(ebp + -4) - 1;
    if ((MEM32(ebp + -4) != 0)) goto loc_00216F49; /* jne: not equal / not zero */

loc_00216F5B: ;
    SET_LO8(eax, LO8(eax) << 1);
    SET_LO8(ecx, LO8(ecx) << 1);
    SET_LO8(eax, LO8(eax) + 1);
    if (CMP_BE(LO8(eax), 0x40)) goto loc_00216F2F; /* jbe: below or equal (unsigned <=) */

loc_00216F65: ;
    if (CMP_BE(LO8(ebx), 1)) goto loc_00216FDB; /* jbe: below or equal (unsigned <=) */

loc_00216F6A: ;
    SET_LO8(edx, LO8(ebx));
    SET_LO8(edx, LO8(edx) ^ 1);
    ecx = ZX8(LO8(edx));
    ecx = ecx << 4;
    ecx = ecx + esi + 0xC;
    edi = ZX16(MEM16(ecx + 4));
    ecx = ZX16(MEM16(ecx + 2));
    edi = edi + ecx;
    ecx = ZX8(LO8(ebx));
    ecx = ecx << 4;
    MEM32(ebp + -4) = edi;
    ecx = ecx + esi + 0xC;
    edi = ZX16(MEM16(ecx + 4));
    ecx = ZX16(MEM16(ecx + 2));
    SET_LO8(eax, LO8(ebx));
    edi = edi + ecx;
    SET_LO8(eax, LO8(eax) >> 1);
    if (CMP_G(edi, MEM32(ebp + -4))) goto loc_00216FB5; /* jg: greater (signed >) */

loc_00216FA3: ;
    ecx = ZX8(LO8(eax));
    ecx = ecx << 4;
    ecx = ZX16(MEM16(ecx + esi + 0x10));
    if (CMP_EQ(MEM32(ebp + -4), ecx)) goto loc_00216FD8; /* je: equal / zero */

loc_00216FB3: ;
    SET_LO8(ebx, LO8(edx));

loc_00216FB5: ;
    ecx = ZX8(LO8(ebx));
    ecx = ecx << 4;
    ecx = ecx + esi + 0xC;
    SET_LO16(edx, MEM16(ecx + 4));
    SET_LO16(edx, LO16(edx) + MEM16(ecx + 2));
    ecx = ZX8(LO8(eax));
    ecx = ecx << 4;
    /* cmp LO8(eax), 1 - flags set for next jcc */
    MEM16(ecx + esi + 0x10) = LO16(edx);
    SET_LO8(ebx, LO8(eax));
    if (CMP_A(LO8(eax), 1)) goto loc_00216F6A; /* ja: above (unsigned >) */

loc_00216FD8: ;
    /* cmp LO8(ebx), 1 - flags set for next jcc */

loc_00216FDB: ;
    if (CMP_NE(LO8(ebx), 1)) goto loc_00216FE9; /* jne: not equal / not zero */

loc_00216FDD: ;
    SET_LO16(eax, MEM16(esi + 0x20));
    SET_LO16(eax, LO16(eax) + MEM16(esi + 0x1E));
    _fs3 = (uint32_t)(LO16(eax)); /* flag operand kept for a later jcc */
    _fs4 = (uint32_t)(MEM16(esi + 0x1E)); /* flag operand kept for a later jcc */
    MEM16(esi + 0x10) = LO16(eax);

loc_00216FE9: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

loc_00216FEE: ;
    SET_LO8(ecx, LO8(ebx));
    SET_LO8(eax, LO8(ebx));
    goto loc_00216F5B;

}

/**
 * sub_00216FF7
 * Original: 0x00216FF7 - 0x0021708D (150 bytes, 51 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00216FF7(void)
{
    int _flags = 0; /* fallback flag var */

loc_00216FF7: ;
    PUSH32(esp, esi);
    esi = MEM32(esp + 0xC);
    ecx = MEM32(esi);
    MEM32(0x40AEE0) = MEM32(0x40AEE0) + 1;
    eax = MEM32(ecx + 0x10);
    edx = MEM32(ecx + 0xC);
    edx = edx & eax;
    PUSH32(esp, edi);
    if ((edx == 0)) goto loc_00217086; /* je: equal / zero */

loc_0021700F: ;
    edi = 0x80000000u;
    if (TEST_Z(edi, eax)) goto loc_00217086; /* je: equal / zero */

loc_00217018: ;
    eax = 0; /* xor self */
    eax++;
    /* test LO8(eax), LO8(edx) - flags set for next jcc */
    MEM32(ecx + 0x14) = edi;
    if (TEST_Z(LO8(eax), LO8(edx))) goto loc_00217028; /* je: equal / zero */

loc_00217022: ;
    MEM32(ecx + 0xC) = eax;
    edx = edx & 0xFFFFFFFEu;

loc_00217028: ;
    if (TEST_Z(LO8(edx), 0x20)) goto loc_0021705C; /* je: equal / zero */

loc_0021702D: ;
    PUSH32(esp, ebx);
    ebx = MEM32(esi + 8);
    ebx = ZX16(MEM16(ebx + 0x80));
    edi = esi + 0x418;
    eax = MEM32(edi);
    ebx = ebx ^ eax;
    ebx = ebx & 0x8000;
    eax = eax - ebx;
    eax = eax + 0x10000;
    MEM32(edi) = eax;
    MEM32(ecx + 0xC) = 0x20;
    edx = edx & 0xFFFFFFDFu;
    POP32(esp, ebx);

loc_0021705C: ;
    if (TEST_Z(edx, edx)) goto loc_00217079; /* je: equal / zero */

loc_00217060: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    MEM32(esi + 0x438) = edx;
    PUSH32(esp, 0);
    esi = esi + 0x440;
    PUSH32(esp, esi);
    { uint32_t _icall_t = MEM32(0x2184CC); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217077: ;
    goto loc_00217082;

loc_00217079: ;
    eax = MEM32(esi);
    MEM32(eax + 0x10) = 0x80000000u;

loc_00217082: ;
    SET_LO8(eax, 1);
    goto loc_00217088;

loc_00217086: ;
    SET_LO8(eax, 0); /* xor self */

loc_00217088: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp += 12; return; /* ret 8 */

}

/**
 * sub_0021708D
 * Original: 0x0021708D - 0x002170B1 (36 bytes, 10 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021708D_gen(void)
{

loc_0021708D: ;
    eax = MEM32(ecx + 8);
    edx = MEM32(ecx + 0x418);
    ecx = ZX16(MEM16(eax + 0x80));
    eax = ecx;
    eax = eax ^ edx;
    ecx = ecx & 0x7FFF;
    eax = eax & 0x8000;
    ecx = ecx | edx;
    eax = eax + ecx;
    esp += 4; return; /* ret */

}

/**
 * sub_002170B1
 * Original: 0x002170B1 - 0x0021712D (124 bytes, 48 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002170B1_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002170B1: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(esp + 0x10);
    esi = edx;
    MEM8(esi + 0x27) = MEM8(esi + 0x27) - 1;
    eax = MEM32(edi + 0x18);
    /* test eax, eax - flags set for next jcc */
    ebx = ecx;
    if (TEST_Z(eax, eax)) goto loc_002170D4; /* je: equal / zero */

loc_002170C6: ;
    ecx = ZX16(MEM16(edi + 0x20));
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 1);
    PUSH32(esp, ecx);
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x2184C8); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002170D4: ;
    if (TEST_Z(MEM8(edi + 0x22), 1)) goto loc_0021711D; /* je: equal / zero */

loc_002170DA: ;
    eax = MEM32(ebx + 0x42C);
    ecx = 0; /* xor self */
    if (TEST_Z(eax, eax)) goto loc_0021711D; /* je: equal / zero */

loc_002170E6: ;
    if (CMP_EQ(edi, eax)) goto loc_002170F3; /* je: equal / zero */

loc_002170EA: ;
    ecx = eax;
    eax = MEM32(eax + 0x24);
    if (TEST_NZ(eax, eax)) goto loc_002170E6; /* jne: not equal / not zero */

loc_002170F3: ;
    if (TEST_Z(eax, eax)) goto loc_0021711D; /* je: equal / zero */

loc_002170F7: ;
    if (TEST_NZ(ecx, ecx)) goto loc_00217106; /* jne: not equal / not zero */

loc_002170FB: ;
    ecx = MEM32(eax + 0x24);
    MEM32(ebx + 0x42C) = ecx;
    goto loc_0021710C;

loc_00217106: ;
    edx = MEM32(eax + 0x24);
    MEM32(ecx + 0x24) = edx;

loc_0021710C: ;
    MEM32(eax + 0x24) = MEM32(eax + 0x24) & 0;
    MEM8(esi + 0x20) = MEM8(esi + 0x20) - 1;
    if ((MEM8(esi + 0x20) != 0)) goto loc_0021711D; /* jne: not equal / not zero */

loc_00217115: ;
    MEM8(esi + 0x10) = MEM8(esi + 0x10) & 0xDF;
    MEM8(esi + 1) = MEM8(esi + 1) & 0xBF;

loc_0021711D: ;
    MEM8(edi + 0x22) = MEM8(edi + 0x22) | 8;
    PUSH32(esp, edi);
    _fs1 = (uint32_t)(MEM8(edi + 0x22)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00217127: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_0021712D
 * Original: 0x0021712D - 0x0021715F (50 bytes, 15 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021712D_gen(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0021712D: ;
    eax = ZX8(MEM8(edx + 0x11));
    eax = eax - 0;
    if ((eax == 0)) goto loc_00217152; /* je: equal / zero */

loc_00217136: ;
    eax--;
    eax--;
    if ((eax == 0)) goto loc_00217146; /* je: equal / zero */

loc_0021713A: ;
    eax--;
    if ((eax != 0)) goto loc_0021715E; /* jne: not equal / not zero */

loc_0021713D: ;
    MEM16(edx + 0x24) = MEM16(edx + 0x24) - 1;
    g_seh_ebp = ebp; sub_002180EB(); return; /* tail jmp 0x002180EB */

loc_00217146: ;
    MEM16(0xC26A26) = MEM16(0xC26A26) + 1;
    g_seh_ebp = ebp; sub_0021813E(); return; /* tail jmp 0x0021813E */

loc_00217152: ;
    MEM16(0xC26A22) = MEM16(0xC26A22) + 1;
    g_seh_ebp = ebp; sub_0021818B(); return; /* tail jmp 0x0021818B */

loc_0021715E: ;
    esp += 4; return; /* ret */

}

/**
 * sub_0021715F
 * Original: 0x0021715F - 0x00217253 (244 bytes, 87 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021715F_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_0021715F: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x10;
    eax = MEM32(edx);
    PUSH32(esp, ebx);
    ebx = MEM32(edx + 0x18);
    PUSH32(esp, esi);
    eax = eax >> 0x1C;
    /* cmp eax, 9 - flags set for next jcc */
    PUSH32(esp, edi);
    edi = MEM32(edx + 0x14);
    MEM32(ebp + -8) = ecx;
    MEM32(ebp + -16) = ebx;
    MEM8(ebp + -1) = 1;
    if (CMP_NE(eax, 9)) goto loc_002171CE; /* jne: not equal / not zero */

loc_00217182: ;
    if (CMP_EQ(MEM8(ebx + 0x1D), 0)) goto loc_002171CE; /* je: equal / zero */

loc_00217188: ;
    eax = MEM32(edx + 4);
    if (TEST_Z(eax, eax)) goto loc_002171BD; /* je: equal / zero */

loc_0021718F: ;
    ecx = MEM32(edx + 0xC);
    esi = 0xFFF;
    eax = eax & esi;
    ecx = ecx & esi;
    /* cmp ecx, eax - flags set for next jcc */
    MEM32(ebp + -12) = eax;
    if (CMP_L(ecx, eax)) goto loc_002171AD; /* jl: less (signed <) */

loc_002171A2: ;
    eax = ZX8(MEM8(edx + 0x1D));
    eax = eax - ecx;
    eax = eax + MEM32(ebp + -12);
    goto loc_002171BA;

loc_002171AD: ;
    esi = ZX8(MEM8(edx + 0x1D));
    esi = esi - ecx;
    eax = esi + eax + -4096;

loc_002171BA: ;
    eax--;
    goto loc_002171C1;

loc_002171BD: ;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = ZX8(MEM8(edx + 0x1D));

loc_002171C1: ;
    MEM32(ebx + 0x14) = MEM32(ebx + 0x14) + eax;
    MEM32(ebx + 4) = MEM32(ebx + 4) & 0;
    MEM8(ebp + -1) = MEM8(ebp + -1) & 0;
    goto loc_002171E7;

loc_002171CE: ;
    if (CMP_NE(eax, 0xF)) goto loc_002171DA; /* jne: not equal / not zero */

loc_002171D3: ;
    MEM32(ebx + 4) = 0xC000000Fu;

loc_002171DA: ;
    eax = MEM32(edx);
    eax = eax >> 0x1C;
    eax = eax | 0xC0000000u;
    MEM32(ebx + 4) = eax;

loc_002171E7: ;
    esi = MEM32(edi + 8);
    esi = esi & 0xFFFFFFF0u;

loc_002171ED: ;
    SET_LO8(ebx, MEM8(edx + 0x1C));
    PUSH32(esp, edx);
    SET_LO8(ebx, LO8(ebx) & 2);
    PUSH32(esp, 0); sub_00216B6B(); /* call 0x00216B6B */

loc_002171F9: ;
    ecx = MEM32(ebp + -8);
    edx = edi;
    PUSH32(esp, 0); sub_0021712D(); /* call 0x0021712D */

loc_00217203: ;
    eax = MEM32(0xC26A00);
    edx = eax + esi;
    /* cmp MEM8(edx + 0x1E), 2 - flags set for next jcc */
    esi = MEM32(edx + 8);
    if (CMP_NE(MEM8(edx + 0x1E), 2)) goto loc_0021721A; /* jne: not equal / not zero */

loc_00217214: ;
    if (CMP_EQ(MEM8(ebp + -1), 0)) goto loc_0021721E; /* je: equal / zero */

loc_0021721A: ;
    if (TEST_Z(LO8(ebx), LO8(ebx))) goto loc_002171ED; /* je: equal / zero */

loc_0021721E: ;
    eax = MEM32(edx + 0x10);
    eax = eax ^ MEM32(edi + 8);
    eax = eax & 0xF;
    eax = eax ^ MEM32(edx + 0x10);
    /* test LO8(ebx), LO8(ebx) - flags set for next jcc */
    MEM32(edi + 8) = eax;
    if (TEST_Z(LO8(ebx), LO8(ebx))) goto loc_0021723E; /* je: equal / zero */

loc_00217231: ;
    PUSH32(esp, MEM32(ebp + -16));
    ecx = MEM32(ebp + -8);
    edx = edi;
    PUSH32(esp, 0); sub_002170B1(); /* call 0x002170B1 */

loc_0021723E: ;
    if (CMP_EQ(MEM8(edi + 0x11), 0)) goto loc_0021724A; /* je: equal / zero */

loc_00217244: ;
    if (CMP_NE(MEM8(ebp + -1), 0)) goto loc_0021724E; /* jne: not equal / not zero */

loc_0021724A: ;
    MEM32(edi + 8) = MEM32(edi + 8) & 0xFFFFFFFEu;

loc_0021724E: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00217253
 * Original: 0x00217253 - 0x002172FF (172 bytes, 64 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217253_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00217253: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ecx);
    PUSH32(esp, esi);
    esi = edx;
    /* cmp MEM8(esi + 0x1E), 1 - flags set for next jcc */
    eax = MEM32(esi + 0x14);
    _fs0 = (uint32_t)(MEM8(esi + 0x1E)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);
    edi = MEM32(esi + 0x18);
    MEM32(ebp + -4) = ecx;
    MEM32(ebp + -8) = eax;
    if (CMP_NE(LO8(_fs0), 1)) goto loc_00217288; /* jne: not equal / not zero */

loc_0021726E: ;
    eax = MEM32(esi + 0xC);
    ecx = MEM32(0xC26A00);
    eax = eax + ecx + -7;
    PUSH32(esp, eax);
    PUSH32(esp, 0); sub_00216B6B(); /* call 0x00216B6B */

loc_00217281: ;
    MEM16(0xC26A22) = MEM16(0xC26A22) + 1;

loc_00217288: ;
    if (TEST_Z(MEM8(esi + 3), 0xF0)) goto loc_0021729A; /* je: equal / zero */

loc_0021728E: ;
    ecx = MEM32(ebp + -4);
    edx = esi;
    _fs1 = (uint32_t)(MEM8(esi + 3)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021715F(); /* call 0x0021715F */

loc_00217298: ;
    goto loc_002172FB;

loc_0021729A: ;
    eax = MEM32(esi + 4);
    /* test eax, eax - flags set for next jcc */
    PUSH32(esp, ebx);
    if (TEST_Z(eax, eax)) goto loc_002172C8; /* je: equal / zero */

loc_002172A2: ;
    ecx = MEM32(esi + 0xC);
    edx = 0xFFF;
    eax = eax & edx;
    ebx = eax;
    eax = ZX8(MEM8(esi + 0x1D));
    ecx = ecx & edx;
    eax = eax - ecx;
    if (CMP_L(ecx, ebx)) goto loc_002172BE; /* jl: less (signed <) */

loc_002172BA: ;
    eax = eax + ebx;
    goto loc_002172C5;

loc_002172BE: ;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(ebx); /* flag operand kept for a later jcc */
    eax = eax + ebx + -4096;

loc_002172C5: ;
    eax--;
    goto loc_002172CC;

loc_002172C8: ;
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    eax = ZX8(MEM8(esi + 0x1D));

loc_002172CC: ;
    MEM32(edi + 0x14) = MEM32(edi + 0x14) + eax;
    SET_LO8(ebx, MEM8(esi + 0x1C));
    PUSH32(esp, esi);
    SET_LO8(ebx, LO8(ebx) & 2);
    PUSH32(esp, 0); sub_00216B6B(); /* call 0x00216B6B */

loc_002172DB: ;
    edx = MEM32(ebp + -8);
    ecx = MEM32(ebp + -4);
    PUSH32(esp, 0); sub_0021712D(); /* call 0x0021712D */

loc_002172E6: ;
    /* test LO8(ebx), LO8(ebx) - flags set for next jcc */
    _fs5 = (uint32_t)(LO8(ebx)); /* flag operand kept for a later jcc */
    POP32(esp, ebx);
    if (TEST_Z(LO8(_fs5), LO8(_fs5))) goto loc_002172FB; /* je: equal / zero */

loc_002172EB: ;
    edx = MEM32(ebp + -8);
    ecx = MEM32(ebp + -4);
    MEM32(edi + 4) = MEM32(edi + 4) & 0;
    PUSH32(esp, edi);
    _fs6 = (uint32_t)(MEM32(edi + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002170B1(); /* call 0x002170B1 */

loc_002172FB: ;
    POP32(esp, edi);
    POP32(esp, esi);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_002172FF
 * Original: 0x002172FF - 0x00217401 (258 bytes, 87 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002172FF_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002172FF: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x18;
    PUSH32(esp, ebx);
    PUSH32(esp, edi);
    edi = edx;
    ebx = ecx;
    edx = 0; /* xor self */
    /* cmp MEM32(ebx + 0x42C), edx - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(ebx + 0x42C)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    MEM32(ebp + -20) = edi;
    MEM32(ebp + -8) = ebx;
    MEM32(ebp + -4) = edx;
    if (CMP_EQ(_fs0, _fs1)) goto loc_002173F0; /* je: equal / zero */

loc_00217322: ;
    PUSH32(esp, esi);
    goto loc_00217328;

loc_00217325: ;
    edi = MEM32(ebp + -20);

loc_00217328: ;
    ecx = MEM32(ebx + 0x42C);
    eax = MEM32(ecx + 0x24);
    MEM32(ebx + 0x42C) = eax;
    esi = MEM32(ecx + 0x10);
    if (CMP_AE(edi, MEM32(esi + 0x1C))) goto loc_0021734A; /* jae: above or equal (unsigned >=) */

loc_0021733F: ;
    MEM32(ecx + 0x24) = edx;
    MEM32(ebp + -4) = ecx;
    goto loc_002173DF;

loc_0021734A: ;
    SET_LO8(eax, MEM8(esi + 0x10));
    if (TEST_Z(LO8(eax), 0x40)) goto loc_0021735C; /* je: equal / zero */

loc_00217351: ;
    edi++;
    SET_LO8(eax, LO8(eax) & 0xBF);
    MEM32(esi + 0x1C) = edi;
    MEM8(esi + 0x10) = LO8(eax);
    goto loc_0021733F;

loc_0021735C: ;
    eax = MEM32(esi + 8);
    edi = MEM32(0xC26A00);
    MEM32(ebp + -12) = MEM32(ebp + -12) & 0;
    MEM32(ebp + -24) = eax;
    eax = eax & 0xFFFFFFF0u;
    edx = edi + eax;
    /* cmp ecx, MEM32(edx + 0x18) - flags set for next jcc */
    _fs2 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(MEM32(edx + 0x18)); /* flag operand kept for a later jcc */
    MEM32(ebp + -16) = eax;
    if (CMP_EQ(_fs2, _fs3)) goto loc_00217392; /* je: equal / zero */

loc_0021737A: ;
    ebx = MEM32(esi + 4);

loc_0021737D: ;
    if (CMP_EQ(eax, ebx)) goto loc_0021738F; /* je: equal / zero */

loc_00217381: ;
    MEM32(ebp + -12) = eax;
    eax = MEM32(edx + 8);
    edx = edi + eax;
    if (CMP_NE(ecx, MEM32(edx + 0x18))) goto loc_0021737D; /* jne: not equal / not zero */

loc_0021738F: ;
    ebx = MEM32(ebp + -8);

loc_00217392: ;
    eax = MEM32(edx + 8);
    eax = eax ^ MEM32(ebp + -24);
    ecx = ebx;
    eax = eax & 0xF;
    eax = eax ^ MEM32(edx + 8);
    MEM32(esi + 8) = eax;
    MEM8(edx + 3) = MEM8(edx + 3) | 0xF0;
    _fs4 = (uint32_t)(MEM8(edx + 3)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217253(); /* call 0x00217253 */

loc_002173AC: ;
    eax = MEM32(ebp + -12);
    if (TEST_Z(eax, eax)) goto loc_002173D2; /* je: equal / zero */

loc_002173B3: ;
    ecx = MEM32(esi + 8);
    edx = MEM32(0xC26A00);
    ecx = ecx & 0xFFFFFFF0u;
    MEM32(edx + eax + 8) = ecx;
    eax = MEM32(esi + 8);
    eax = eax ^ MEM32(ebp + -16);
    eax = eax & 0xF;
    eax = eax ^ MEM32(ebp + -16);
    _fs5 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(MEM32(ebp + -16)); /* flag operand kept for a later jcc */
    MEM32(esi + 8) = eax;

loc_002173D2: ;
    MEM8(esi + 0x20) = MEM8(esi + 0x20) - 1;
    if ((MEM8(esi + 0x20) != 0)) goto loc_002173DF; /* jne: not equal / not zero */

loc_002173D7: ;
    MEM8(esi + 0x10) = MEM8(esi + 0x10) & 0xDF;
    MEM8(esi + 1) = MEM8(esi + 1) & 0xBF;

loc_002173DF: ;
    /* cmp MEM32(ebx + 0x42C), 0 - flags set for next jcc */
    edx = MEM32(ebp + -4);
    if (CMP_NE(MEM32(ebx + 0x42C), 0)) goto loc_00217325; /* jne: not equal / not zero */

loc_002173EF: ;
    POP32(esp, esi);

loc_002173F0: ;
    eax = 0; /* xor self */
    /* test edx, edx - flags set for next jcc */
    POP32(esp, edi);
    MEM32(ebx + 0x42C) = edx;
    SET_LO8(eax, (TEST_NZ(edx, edx)) ? 1 : 0); /* setne */
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00217401
 * Original: 0x00217401 - 0x00217457 (86 bytes, 35 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217401_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00217401: ;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    esi = edx;
    edi = ecx;
    SET_LO8(ebx, 0); /* xor self */

loc_0021740A: ;
    eax = MEM32(esi + 8);
    ecx = eax;
    ecx = ecx & 0xFFFFFFF0u;
    if ((ecx == 0)) goto loc_00217453; /* je: equal / zero */

loc_00217414: ;
    edx = MEM32(0xC26A00);
    edx = edx + ecx;
    if (CMP_EQ(ecx, MEM32(esi + 4))) goto loc_0021743D; /* je: equal / zero */

loc_00217421: ;
    eax = MEM32(edx + 8);
    MEM8(edx + 3) = MEM8(edx + 3) | 0xF0;
    eax = eax ^ MEM32(esi + 8);
    ecx = edi;
    eax = eax & 0xF;
    eax = eax ^ MEM32(edx + 8);
    MEM32(esi + 8) = eax;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(MEM32(edx + 8)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217253(); /* call 0x00217253 */

loc_0021743B: ;
    goto loc_0021744F;

loc_0021743D: ;
    MEM32(esi + 4) = MEM32(esi + 4) & 0;
    eax = eax & 0xF;
    PUSH32(esp, edx);
    MEM32(esi + 8) = eax;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216B6B(); /* call 0x00216B6B */

loc_0021744D: ;
    SET_LO8(ebx, 1);

loc_0021744F: ;
    if (TEST_Z(LO8(ebx), LO8(ebx))) goto loc_0021740A; /* je: equal / zero */

loc_00217453: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_00217457
 * Original: 0x00217457 - 0x002174DE (135 bytes, 50 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217457_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00217457: ;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    ebx = ecx;
    ebp = 0; /* xor self */
    /* cmp MEM32(ebx + 0x430), ebp - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(ebx + 0x430)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ebp); /* flag operand kept for a later jcc */
    MEM32(esp + 8) = edx;
    if (CMP_EQ(_fs0, _fs1)) goto loc_002174CD; /* je: equal / zero */

loc_0021746A: ;
    PUSH32(esp, esi);
    PUSH32(esp, edi);

loc_0021746C: ;
    edi = MEM32(ebx + 0x430);
    eax = MEM32(edi + 0x24);
    MEM32(ebx + 0x430) = eax;
    esi = MEM32(edi + 0x10);
    if (CMP_AE(edx, MEM32(esi + 0x1C))) goto loc_0021748A; /* jae: above or equal (unsigned >=) */

loc_00217483: ;
    MEM32(edi + 0x14) = ebp;
    ebp = edi;
    goto loc_002174C2;

loc_0021748A: ;
    SET_LO8(eax, MEM8(esi + 0x10));
    if (TEST_Z(LO8(eax), 0x40)) goto loc_0021749E; /* je: equal / zero */

loc_00217491: ;
    ecx = edx + 1;
    SET_LO8(eax, LO8(eax) & 0xBF);
    MEM32(esi + 0x1C) = ecx;
    MEM8(esi + 0x10) = LO8(eax);
    goto loc_00217483;

loc_0021749E: ;
    edx = esi;
    ecx = ebx;
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217401(); /* call 0x00217401 */

loc_002174A7: ;
    MEM8(esi + 0x20) = MEM8(esi + 0x20) - 1;
    if ((MEM8(esi + 0x20) != 0)) goto loc_002174B4; /* jne: not equal / not zero */

loc_002174AC: ;
    MEM8(esi + 0x10) = MEM8(esi + 0x10) & 0xDF;
    MEM8(esi + 1) = MEM8(esi + 1) & 0xBF;

loc_002174B4: ;
    MEM32(edi + 4) = MEM32(edi + 4) & 0;
    PUSH32(esp, edi);
    _fs3 = (uint32_t)(MEM32(edi + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_002174BE: ;
    edx = MEM32(esp + 0x10);

loc_002174C2: ;
    if (CMP_NE(MEM32(ebx + 0x430), 0)) goto loc_0021746C; /* jne: not equal / not zero */

loc_002174CB: ;
    POP32(esp, edi);
    POP32(esp, esi);

loc_002174CD: ;
    eax = 0; /* xor self */
    MEM32(ebx + 0x430) = ebp;
    /* test ebp, ebp - flags set for next jcc */
    _fs4 = (uint32_t)(ebp); /* flag operand kept for a later jcc */
    POP32(esp, ebp);
    SET_LO8(eax, (TEST_NZ(_fs4, _fs4)) ? 1 : 0); /* setne */
    POP32(esp, ebx);
    POP32(esp, ecx);
    esp += 4; return; /* ret */

}

/**
 * sub_002174DE
 * Original: 0x002174DE - 0x002175B8 (218 bytes, 75 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002174DE_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002174DE: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0xC;
    PUSH32(esp, ebx);
    ebx = ecx;
    ecx = 0; /* xor self */
    /* cmp MEM32(ebx + 0x434), ecx - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(ebx + 0x434)); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    MEM32(ebp + -8) = edx;
    MEM32(ebp + -4) = ecx;
    if (CMP_EQ(_fs0, _fs1)) goto loc_002175A8; /* je: equal / zero */

loc_002174FB: ;
    PUSH32(esp, esi);
    PUSH32(esp, edi);

loc_002174FD: ;
    esi = MEM32(ebx + 0x434);
    eax = MEM32(esi + 0x14);
    MEM32(ebx + 0x434) = eax;
    edi = MEM32(esi + 0x10);
    eax = MEM32(ebp + -8);
    if (CMP_AE(eax, MEM32(edi + 0x1C))) goto loc_0021751F; /* jae: above or equal (unsigned >=) */

loc_00217517: ;
    MEM32(esi + 0x14) = ecx;
    MEM32(ebp + -4) = esi;
    goto loc_00217596;

loc_0021751F: ;
    SET_LO8(eax, MEM8(edi + 0x10));
    if (TEST_Z(LO8(eax), 0x40)) goto loc_0021752D; /* je: equal / zero */

loc_00217526: ;
    SET_LO8(eax, LO8(eax) & 0xBF);
    MEM8(edi + 0x10) = LO8(eax);
    goto loc_00217517;

loc_0021752D: ;
    /* cmp MEM8(esi + 1), 0x4A - flags set for next jcc */
    ecx = ebx;
    if (CMP_NE(MEM8(esi + 1), 0x4A)) goto loc_0021753E; /* jne: not equal / not zero */

loc_00217535: ;
    edx = esi;
    _fs2 = (uint32_t)(MEM8(esi + 1)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002178C9(); /* call 0x002178C9 */

loc_0021753C: ;
    goto loc_00217596;

loc_0021753E: ;
    edx = edi;
    PUSH32(esp, 0); sub_00217401(); /* call 0x00217401 */

loc_00217545: ;
    edx = MEM32(esi + 0x18);
    if (TEST_Z(edx, edx)) goto loc_0021757E; /* je: equal / zero */

loc_0021754C: ;
    ecx = MEM32(edi);
    MEM32(ebp + -12) = ecx;
    ecx = ecx >> 7;
    eax = 0; /* xor self */
    ecx = ecx & 0xF;
    eax++;
    eax = eax << LO8(ecx);
    ecx = MEM32(ebp + -12);
    ecx = ecx & 0x1800;
    if (CMP_NE(ecx, 0x1000)) goto loc_00217570; /* jne: not equal / not zero */

loc_0021756D: ;
    eax = eax << 0x10;

loc_00217570: ;
    if (TEST_Z(MEM8(edi + 8), 2)) goto loc_0021757A; /* je: equal / zero */

loc_00217576: ;
    MEM32(edx) = MEM32(edx) | eax;
    goto loc_0021757E;

loc_0021757A: ;
    eax = ~eax;
    MEM32(edx) = MEM32(edx) & eax;

loc_0021757E: ;
    eax = MEM32(0xC26A08);
    MEM32(edi + 0x18) = eax;
    MEM32(0xC26A08) = edi;
    MEM32(esi + 4) = MEM32(esi + 4) & 0;
    PUSH32(esp, esi);
    _fs3 = (uint32_t)(MEM32(esi + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00217596: ;
    /* cmp MEM32(ebx + 0x434), 0 - flags set for next jcc */
    ecx = MEM32(ebp + -4);
    if (CMP_NE(MEM32(ebx + 0x434), 0)) goto loc_002174FD; /* jne: not equal / not zero */

loc_002175A6: ;
    POP32(esp, edi);
    POP32(esp, esi);

loc_002175A8: ;
    eax = 0; /* xor self */
    /* test ecx, ecx - flags set for next jcc */
    MEM32(ebx + 0x434) = ecx;
    SET_LO8(eax, (TEST_NZ(ecx, ecx)) ? 1 : 0); /* setne */
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_002175B8
 * Original: 0x002175B8 - 0x002176C6 (270 bytes, 94 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002175B8_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002175B8: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = MEM32(ebp + 0xC);
    MEM8(ebp + 0xF) = MEM8(ebp + 0xF) & 0;
    ebx = MEM32(esi);
    eax = esi + 0x438;
    ecx = MEM32(eax);
    PUSH32(esp, edi);
    edi = 0; /* xor self */
    MEM32(eax) = MEM32(eax) & edi;
    /* test LO8(ecx), 2 - flags set for next jcc */
    MEM32(ebp + -4) = ecx;
    if (TEST_Z(LO8(ecx), 2)) goto loc_00217634; /* je: equal / zero */

loc_002175DD: ;
    ecx = MEM32(esi + 8);
    ecx = ecx + 0x84;
    eax = MEM32(ecx);
    eax = eax & 0xFFFFFFF0u;
    MEM32(ecx) = edi;
    if ((eax == 0)) goto loc_00217620; /* je: equal / zero */

loc_002175EF: ;
    ecx = MEM32(0xC26A00);
    ecx = ecx + eax;
    eax = MEM32(ecx + 8);
    /* test eax, eax - flags set for next jcc */
    MEM32(ecx + 8) = edi;
    edi = ecx;
    if (TEST_NZ(eax, eax)) goto loc_002175EF; /* jne: not equal / not zero */

loc_00217603: ;
    edx = edi;
    /* test MEM8(edx + 2), 1 - flags set for next jcc */
    edi = MEM32(edi + 8);
    ecx = esi;
    if (TEST_Z(MEM8(edx + 2), 1)) goto loc_00217617; /* je: equal / zero */

loc_00217610: ;
    _fs0 = (uint32_t)(MEM8(edx + 2)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217C32(); /* call 0x00217C32 */

loc_00217615: ;
    goto loc_0021761C;

loc_00217617: ;
    PUSH32(esp, 0); sub_00217253(); /* call 0x00217253 */

loc_0021761C: ;
    if (TEST_NZ(edi, edi)) goto loc_00217603; /* jne: not equal / not zero */

loc_00217620: ;
    MEM32(ebp + -4) = MEM32(ebp + -4) & 0xFFFFFFFDu;
    _fs1 = (uint32_t)(MEM32(ebp + -4)); /* flag operand kept for a later jcc */
    MEM32(ebx + 0xC) = 2;
    eax = MEM32(esi);
    MEM32(eax + 8) = 6;

loc_00217634: ;
    /* test MEM8(ebp + -4), 4 - flags set for next jcc */
    _fs2 = (uint32_t)(MEM8(ebp + -4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 4);
    POP32(esp, edi);
    if (TEST_Z(LO8(_fs2), 4)) goto loc_00217647; /* je: equal / zero */

loc_0021763D: ;
    MEM32(ebp + -4) = MEM32(ebp + -4) & 0xFFFFFFFBu;
    _fs3 = (uint32_t)(MEM32(ebp + -4)); /* flag operand kept for a later jcc */
    MEM32(ebx + 0xC) = edi;
    MEM32(ebx + 0x14) = edi;

loc_00217647: ;
    ecx = esi;
    PUSH32(esp, 0); sub_0021708D(); /* call 0x0021708D */

loc_0021764E: ;
    edx = eax;
    ecx = esi;
    MEM32(ebp + -8) = edx;
    PUSH32(esp, 0); sub_002172FF(); /* call 0x002172FF */

loc_0021765A: ;
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_00217662; /* je: equal / zero */

loc_0021765E: ;
    MEM8(ebp + 0xF) = 1;

loc_00217662: ;
    edx = MEM32(ebp + -8);
    ecx = esi;
    _fs4 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217457(); /* call 0x00217457 */

loc_0021766C: ;
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_00217674; /* je: equal / zero */

loc_00217670: ;
    MEM8(ebp + 0xF) = 1;

loc_00217674: ;
    edx = MEM32(ebp + -8);
    ecx = esi;
    _fs5 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002174DE(); /* call 0x002174DE */

loc_0021767E: ;
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_00217686; /* je: equal / zero */

loc_00217682: ;
    MEM8(ebp + 0xF) = 1;

loc_00217686: ;
    if (CMP_EQ(MEM8(ebp + 0xF), 0)) goto loc_00217696; /* je: equal / zero */

loc_0021768C: ;
    eax = MEM32(esi);
    _fs6 = (uint32_t)(MEM8(ebp + 0xF)); /* flag operand kept for a later jcc */
    MEM32(eax + 0xC) = edi;
    eax = MEM32(esi);
    MEM32(eax + 0x10) = edi;

loc_00217696: ;
    if (TEST_Z(MEM8(ebp + -4), 0x40)) goto loc_002176AE; /* je: equal / zero */

loc_0021769C: ;
    ecx = esi;
    _fs7 = (uint32_t)(MEM8(ebp + -4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00216AAC(); /* call 0x00216AAC */

loc_002176A3: ;
    MEM32(ebp + -4) = MEM32(ebp + -4) & 0xFFFFFFBFu;
    _fs8 = (uint32_t)(MEM32(ebp + -4)); /* flag operand kept for a later jcc */
    MEM32(ebx + 0xC) = 0x40;

loc_002176AE: ;
    eax = MEM32(ebp + -4);
    if (TEST_Z(eax, eax)) goto loc_002176B8; /* je: equal / zero */

loc_002176B5: ;
    MEM32(ebx + 0xC) = eax;

loc_002176B8: ;
    POP32(esp, edi);
    POP32(esp, esi);
    MEM32(ebx + 0x10) = 0x80000000u;
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 20; return; /* ret 16 */

}

/**
 * sub_002176C6
 * Original: 0x002176C6 - 0x002176D8 (18 bytes, 6 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002176C6_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_002176C6: ;
    eax = MEM32(0xC26A28);
    if (TEST_Z(eax, eax)) goto loc_002176D7; /* je: equal / zero */

loc_002176CF: ;
    ecx = MEM32(eax);
    MEM32(0xC26A28) = ecx;

loc_002176D7: ;
    esp += 4; return; /* ret */

}

/**
 * sub_002176D8
 * Original: 0x002176D8 - 0x00217885 (429 bytes, 148 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002176D8_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002176D8: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x14;
    eax = MEM32(0xC26A2C);
    PUSH32(esp, ebx);
    PUSH32(esp, edi);
    ebx = edx;
    MEM32(ebp + -20) = ecx;
    MEM32(ebp + -8) = eax;
    _fs0 = (uint32_t)(esp); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002176C6(); /* call 0x002176C6 */

loc_002176F2: ;
    edi = eax;
    /* test edi, edi - flags set for next jcc */
    MEM32(ebp + -12) = edi;
    if (TEST_NZ(edi, edi)) goto loc_00217705; /* jne: not equal / not zero */

loc_002176FB: ;
    edi = 0x80000100u;
    goto loc_0021787C;

loc_00217705: ;
    PUSH32(esp, esi);
    esi = MEM32(ebp + -8);
    esi = esi << 6;
    eax = 0; /* xor self */
    ecx = esi + 0x30;
    edx = ecx;
    ecx = ecx >> 2;
    { uint32_t _i; for (_i = 0; _i < ecx; _i++) MEM32(edi + _i*4) = eax; }
    edi += ecx * 4; ecx = 0; /* rep stosd */
    ecx = edx;
    ecx = ecx & 3;
    memset((void*)XBOX_PTR(edi), (uint8_t)eax, ecx);
    edi += ecx; ecx = 0; /* rep stosb */
    eax = MEM32(ebp + -12);
    esi = esi + eax;
    MEM32(esi + 0x2C) = eax;
    eax = esi;
    eax = eax - MEM32(0xC26A00);
    MEM8(esi + 0x11) = 1;
    MEM32(esi + 0x14) = eax;
    eax = 0; /* xor self */
    MEM8(esi + 0x13) = 1;
    SET_LO16(eax, MEM16(ebx + 0x16));
    PUSH32(esp, 0);
    PUSH32(esp, 1);
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213229(); /* call 0x00213229 */

loc_0021774A: ;
    edx = MEM32(ebp + -8);
    MEM16(esi + 0x22) = LO16(eax);
    MEM8(esi + 0x24) = LO8(edx);
    SET_LO8(eax, MEM8(ebx + 0x18));
    SET_LO8(eax, LO8(eax) & 1);
    MEM8(esi + 0x10) = LO8(eax);
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(ebx + 0x14));
    PUSH32(esp, 0);
    eax = eax ^ MEM32(esi);
    eax = eax & 0x7F;
    MEM32(esi) = MEM32(esi) ^ eax;
    eax = ZX8(MEM8(ebx + 0x15));
    ecx = MEM32(esi);
    eax = eax << 7;
    eax = eax ^ ecx;
    eax = eax & 0x780;
    eax = eax ^ ecx;
    MEM32(esi) = eax;
    /* test MEM8(ebx + 0x15), 0x80 - flags set for next jcc */
    POP32(esp, ecx);
    SET_LO8(ecx, (TEST_NZ(MEM8(ebx + 0x15), 0x80)) ? 1 : 0); /* setne */
    eax = eax & 0xFFFFC7FFu;
    ecx++;
    ecx = ecx & 3;
    ecx = ecx | 0x18;
    ecx = ecx << 0xB;
    ecx = ecx | eax;
    MEM32(esi) = ecx;
    eax = ZX16(MEM16(ebx + 0x16));
    eax = eax << 0x10;
    eax = eax ^ ecx;
    eax = eax & 0x7FF0000;
    eax = eax ^ ecx;
    ecx = MEM32(esi + 8);
    MEM32(esi) = eax;
    eax = MEM32(esi + 0x2C);
    eax = eax - MEM32(0xC26A00);
    ecx = ecx ^ eax;
    ecx = ecx & 0xF;
    ecx = ecx ^ eax;
    MEM32(esi + 8) = ecx;
    SET_LO8(ecx, 0); /* xor self */
    /* test edx, edx - flags set for next jcc */
    MEM32(esi + 4) = eax;
    MEM8(ebp + -1) = LO8(ecx);
    if (CMP_BE(edx & edx, 0)) goto loc_0021782A; /* jbe: below or equal (unsigned <=) */

loc_002177CD: ;
    eax = 0; /* xor self */

loc_002177CF: ;
    edx = MEM32(esi + 0x2C);
    eax = eax << 6;
    edi = eax + edx;
    MEM32(ebp + -16) = edi;
    edi = edi - MEM32(0xC26A00);
    edx = MEM32(ebp + -16);
    edi = edi + 0x40;
    SET_LO8(ecx, LO8(ecx) - 1);
    MEM8(edx + 0x2D) = LO8(ecx);
    edx = MEM32(esi + 0x2C);
    SET_LO8(ecx, MEM8(ebp + -1));
    MEM8(eax + edx + 0x2C) = LO8(ecx);
    edx = MEM32(esi + 0x2C);
    MEM32(eax + edx + 0x20) = esi;
    edx = MEM32(esi + 0x2C);
    MEM32(eax + edx + 0x28) = MEM32(eax + edx + 0x28) & 0;
    edx = MEM32(esi + 0x2C);
    MEM32(eax + edx + 0x24) = MEM32(eax + edx + 0x24) & 0;
    edx = MEM32(esi + 0x2C);
    edx = edx + eax;
    MEM8(edx + 2) = MEM8(edx + 2) | 1;
    edx = MEM32(esi + 0x2C);
    SET_LO8(ecx, LO8(ecx) + 1);
    MEM32(eax + edx + 8) = edi;
    eax = ZX8(LO8(ecx));
    /* cmp eax, MEM32(ebp + -8) - flags set for next jcc */
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(MEM32(ebp + -8)); /* flag operand kept for a later jcc */
    MEM8(ebp + -1) = LO8(ecx);
    if (CMP_B(_fs2, _fs3)) goto loc_002177CF; /* jb: below (unsigned <) */

loc_0021782A: ;
    edx = MEM32(esi + 0x2C);
    eax = ZX8(LO8(ecx));
    eax = eax << 6;
    MEM32(eax + edx + -56) = MEM32(eax + edx + -56) & 0;
    eax = MEM32(esi + 0x2C);
    SET_LO8(ecx, LO8(ecx) - 1);
    MEM8(eax + 0x2D) = LO8(ecx);
    _fs4 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217846: ;
    ecx = MEM32(ebp + -20);
    edx = esi;
    MEM8(ebp + -1) = LO8(eax);
    PUSH32(esp, 0); sub_00216CA2(); /* call 0x00216CA2 */

loc_00217853: ;
    SET_LO8(ecx, MEM8(ebp + -1));
    edi = eax;
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021785E: ;
    if (TEST_S(edi, edi)) goto loc_00217867; /* jl: less (signed <) */

loc_00217862: ;
    MEM32(ebx + 0x10) = esi;
    goto loc_0021787B;

loc_00217867: ;
    MEM32(ebx + 0x10) = MEM32(ebx + 0x10) & 0;
    ecx = MEM32(0xC26A28);
    eax = MEM32(ebp + -12);
    _fs5 = (uint32_t)(MEM32(ebx + 0x10)); /* flag operand kept for a later jcc */
    MEM32(eax) = ecx;
    MEM32(0xC26A28) = eax;

loc_0021787B: ;
    POP32(esp, esi);

loc_0021787C: ;
    MEM32(ebx + 4) = edi;
    eax = edi;
    POP32(esp, edi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00217885
 * Original: 0x00217885 - 0x002178C9 (68 bytes, 27 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217885_gen(void)
{
    uint32_t ebp = g_seh_ebp;
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00217885: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    esi = edx;
    ebp = MEM32(esi + 0x10);
    PUSH32(esp, edi);
    edi = ecx;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217896: ;
    edx = ebp;
    ecx = edi;
    SET_LO8(ebx, LO8(eax));
    PUSH32(esp, 0); sub_00216E7E(); /* call 0x00216E7E */

loc_002178A1: ;
    edx = ebp;
    ecx = edi;
    PUSH32(esp, 0); sub_00215AC8(); /* call 0x00215AC8 */

loc_002178AA: ;
    eax = edi + 0x434;
    ecx = MEM32(eax);
    MEM32(esi + 0x14) = ecx;
    SET_LO8(ecx, LO8(ebx));
    MEM32(eax) = esi;
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002178BF: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebp);
    eax = 0x40000000;
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_002178C9
 * Original: 0x002178C9 - 0x00217952 (137 bytes, 52 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002178C9_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_002178C9: ;
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    ebp = edx;
    PUSH32(esp, esi);
    esi = MEM32(ebp + 0x10);
    SET_LO8(eax, MEM8(esi + 0x25));
    ebx = ZX8(MEM8(esi + 0x26));
    ecx = ZX8(LO8(eax));
    ebx = ebx - ecx;
    ecx = ZX8(MEM8(esi + 0x24));
    ebx = ebx + ecx;
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_0021792B; /* je: equal / zero */

loc_002178E7: ;
    PUSH32(esp, edi);

loc_002178E8: ;
    ecx = ZX8(MEM8(esi + 0x24));
    eax = ebx;
    edx = 0; /* xor self */
    { uint64_t _dividend = ((uint64_t)edx << 32) | eax;
      eax = (uint32_t)(_dividend / (uint32_t)ecx);
      edx = (uint32_t)(_dividend % (uint32_t)ecx); }
    MEM8(esi + 0x25) = MEM8(esi + 0x25) - 1;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 1);
    ebx = edx;
    edi = ebx;
    edi = edi << 6;
    edi = edi + MEM32(esi + 0x2C);
    ebx++;
    PUSH32(esp, MEM32(edi + 4));
    { uint32_t _icall_t = MEM32(0x2184D0); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_0021790B: ;
    eax = MEM32(edi + 0xC);
    ecx = MEM32(edi + 4);
    ecx = ecx ^ eax;
    if (TEST_Z(ecx, 0xFFFFF000u)) goto loc_00217924; /* je: equal / zero */

loc_0021791B: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 1);
    PUSH32(esp, eax);
    _fs0 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x2184D0); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217924: ;
    if (CMP_NE(MEM8(esi + 0x25), 0)) goto loc_002178E8; /* jne: not equal / not zero */

loc_0021792A: ;
    POP32(esp, edi);

loc_0021792B: ;
    eax = ZX8(MEM8(esi + 0x24));
    MEM8(esi + 0x25) = MEM8(esi + 0x25) - 1;
    eax = eax << 6;
    esi = esi - eax;
    eax = MEM32(0xC26A28);
    MEM32(esi) = eax;
    MEM32(0xC26A28) = esi;
    MEM32(ebp + 4) = MEM32(ebp + 4) & 0;
    PUSH32(esp, ebp);
    _fs1 = (uint32_t)(MEM32(ebp + 4)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_0021794E: ;
    POP32(esp, esi);
    POP32(esp, ebp);
    POP32(esp, ebx);
    esp += 4; return; /* ret */

}

/**
 * sub_00217952
 * Original: 0x00217952 - 0x00217AB9 (359 bytes, 130 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217952_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00217952: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x24;
    MEM32(ebp + -20) = MEM32(ebp + -20) & 0;
    PUSH32(esp, esi);
    esi = edx;
    PUSH32(esp, edi);
    edi = MEM32(esi + 0x10);
    MEM32(ebp + -16) = esi;
    MEM32(ebp + -36) = ecx;
    MEM32(ebp + -32) = edi;
    _fs0 = (uint32_t)(MEM32(ebp + -20)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217972: ;
    SET_LO8(ecx, MEM8(edi + 0x24));
    /* cmp LO8(ecx), MEM8(edi + 0x25) - flags set for next jcc */
    _fs1 = (uint32_t)(LO8(ecx)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(MEM8(edi + 0x25)); /* flag operand kept for a later jcc */
    MEM8(ebp + -1) = LO8(eax);
    if (CMP_NE(LO8(_fs1), LO8(_fs2))) goto loc_00217989; /* jne: not equal / not zero */

loc_0021797D: ;
    MEM32(ebp + -20) = 0xC0000D00u;
    goto loc_00217A9E;

loc_00217989: ;
    eax = ZX8(MEM8(edi + 0x26));
    PUSH32(esp, ebx);
    ebx = eax;
    ebx = ebx << 6;
    ebx = ebx + MEM32(edi + 0x2C);
    eax++;
    edx = ((int32_t)eax < 0) ? 0xFFFFFFFF : 0; /* cdq */
    ecx = ZX8(LO8(ecx));
    { int64_t _dividend = ((int64_t)(int32_t)edx << 32) | eax;
      eax = (uint32_t)((int32_t)(_dividend / (int32_t)ecx));
      edx = (uint32_t)((int32_t)(_dividend % (int32_t)ecx)); }
    esi = MEM32(esi + 0x18);
    MEM32(ebp + -12) = MEM32(ebp + -12) & 0;
    MEM32(ebp + -28) = esi;
    MEM8(edi + 0x26) = LO8(edx);
    eax = MEM32(esi + 0x18);
    MEM32(ebx + 0x24) = eax;
    eax = MEM32(esi + 0x1C);
    MEM32(ebx + 0x28) = eax;
    eax = MEM32(ebp + -16);
    MEM32(ebx + 0x20) = edi;
    eax = ZX8(MEM8(eax + 0x14));
    eax = eax << 0x15;
    eax = eax ^ MEM32(ebx);
    eax = eax & 0xE00000;
    MEM32(ebx) = MEM32(ebx) ^ eax;
    ecx = MEM32(esi);
    eax = MEM32(ebx);
    ecx--;
    ecx = ecx << 0x18;
    ecx = ecx ^ eax;
    ecx = ecx & 0x7000000;
    ecx = ecx ^ eax;
    MEM32(ebx) = ecx;
    eax = MEM32(esi + 4);
    eax = eax & 0xFFF;
    /* cmp MEM32(esi), 0 - flags set for next jcc */
    _fs3 = (uint32_t)(MEM32(esi)); /* flag operand kept for a later jcc */
    MEM32(ebp + -24) = eax;
    if (CMP_BE(_fs3, 0)) goto loc_00217A1B; /* jbe: below or equal (unsigned <=) */

loc_002179F0: ;
    ecx = esi + 8;
    MEM32(ebp + -8) = ecx;
    ecx = ebx + 0x10;

loc_002179F9: ;
    edx = eax;
    SET_LO16(edx, LO16(edx) | 0xE000);
    MEM16(ecx) = LO16(edx);
    edx = MEM32(ebp + -8);
    edx = ZX16(MEM16(edx));
    MEM32(ebp + -8) = MEM32(ebp + -8) + 2;
    eax = eax + edx;
    MEM32(ebp + -12) = MEM32(ebp + -12) + 1;
    edx = MEM32(ebp + -12);
    ecx++;
    ecx++;
    if (CMP_B(edx, MEM32(esi))) goto loc_002179F9; /* jb: below (unsigned <) */

loc_00217A1B: ;
    eax = eax - MEM32(ebp + -24);
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    PUSH32(esp, eax);
    PUSH32(esp, MEM32(esi + 4));
    MEM32(ebp + -24) = eax;
    _fs4 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs5 = (uint32_t)(MEM32(ebp + -24)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x2184C8); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217A2D: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(esi + 4));
    { uint32_t _icall_t = MEM32(0x2184C4); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217A36: ;
    ecx = MEM32(ebp + -24);
    MEM32(ebx + 4) = eax;
    eax = MEM32(esi + 4);
    eax = eax + ecx + -1;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    { uint32_t _icall_t = MEM32(0x2184C4); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217A4A: ;
    MEM32(ebx + 0xC) = eax;
    if (TEST_Z(MEM8(edi + 0x10), 1)) goto loc_00217A63; /* je: equal / zero */

loc_00217A53: ;
    esi = ebx + 0x10;
    _fs6 = (uint32_t)(MEM8(edi + 0x10)); /* flag operand kept for a later jcc */
    edi = ebx + 0x30;
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    esi = MEM32(ebp + -28);
    edi = MEM32(ebp + -32);

loc_00217A63: ;
    if (TEST_Z(MEM8(edi + 0x10), 2)) goto loc_00217A89; /* je: equal / zero */

loc_00217A69: ;
    ecx = MEM32(ebp + -36);
    _fs7 = (uint32_t)(MEM8(edi + 0x10)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021708D(); /* call 0x0021708D */

loc_00217A71: ;
    ecx = MEM32(edi + 0x28);
    eax++;
    edx = ecx;
    edx = edx - eax;
    if (CMP_LE(edx & edx, 0)) goto loc_00217A7F; /* jle: less or equal (signed <=) */

loc_00217A7D: ;
    eax = ecx;

loc_00217A7F: ;
    MEM16(ebx) = LO16(eax);
    ecx = MEM32(esi);
    ecx = ecx + eax;
    MEM32(edi + 0x28) = ecx;

loc_00217A89: ;
    MEM8(edi + 0x25) = MEM8(edi + 0x25) + 1;
    SET_LO8(eax, MEM8(edi + 0x25));
    /* cmp LO8(eax), MEM8(edi + 0x24) - flags set for next jcc */
    esi = MEM32(ebp + -16);
    if (CMP_EQ(LO8(eax), MEM8(edi + 0x24))) goto loc_00217A9D; /* je: equal / zero */

loc_00217A97: ;
    _fs8 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs9 = (uint32_t)(MEM8(edi + 0x24)); /* flag operand kept for a later jcc */
    eax = MEM32(ebx + 8);
    MEM32(edi + 4) = eax;

loc_00217A9D: ;
    POP32(esp, ebx);

loc_00217A9E: ;
    SET_LO8(ecx, MEM8(ebp + -1));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217AA7: ;
    edi = MEM32(ebp + -20);
    PUSH32(esp, esi);
    MEM32(esi + 4) = edi;
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00217AB3: ;
    eax = edi;
    POP32(esp, edi);
    POP32(esp, esi);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00217AB9
 * Original: 0x00217AB9 - 0x00217BD8 (287 bytes, 98 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217AB9_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00217AB9: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x18;
    MEM32(ebp + -16) = MEM32(ebp + -16) & 0;
    PUSH32(esp, ebx);
    ebx = MEM32(0x218440);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = edx;
    esi = MEM32(edi + 0x10);
    MEM32(ebp + -12) = edi;
    MEM32(ebp + -8) = ecx;
    _fs0 = (uint32_t)(MEM32(ebp + -16)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = ebx; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217AD9: ;
    /* test MEM8(esi + 0x10), 2 - flags set for next jcc */
    _fs1 = (uint32_t)(MEM8(esi + 0x10)); /* flag operand kept for a later jcc */
    MEM8(ebp + -1) = LO8(eax);
    if (TEST_Z(LO8(_fs1), 2)) goto loc_00217AEC; /* je: equal / zero */

loc_00217AE2: ;
    esi = 0xC0000E00u;
    goto loc_00217BB8;

loc_00217AEC: ;
    ecx = MEM32(ebp + -8);
    PUSH32(esp, 0); sub_0021708D(); /* call 0x0021708D */

loc_00217AF4: ;
    SET_LO8(edx, MEM8(esi + 0x10));
    if (TEST_Z(LO8(edx), 4)) goto loc_00217B36; /* je: equal / zero */

loc_00217AFC: ;
    SET_LO8(edx, LO8(edx) & 0xFB);
    /* cmp MEM32(esi + 0x1C), eax - flags set for next jcc */
    _fs2 = (uint32_t)(MEM32(esi + 0x1C)); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    MEM8(esi + 0x10) = LO8(edx);
    if (CMP_NE(_fs2, _fs3)) goto loc_00217B2E; /* jne: not equal / not zero */

loc_00217B07: ;
    SET_LO8(ecx, MEM8(ebp + -1));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217B10: ;
    MEM32(ebp + -20) = MEM32(ebp + -20) | 0xFFFFFFFFu;
    eax = ebp + -24;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, eax);
    PUSH32(esp, 0);
    PUSH32(esp, 0);
    MEM32(ebp + -24) = 0xFFFFD8F0u;
    _fs4 = (uint32_t)(MEM32(ebp + -20)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x218400); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217B29: ;
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = ebx; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217B2B: ;
    MEM8(ebp + -1) = LO8(eax);

loc_00217B2E: ;
    ecx = MEM32(ebp + -8);
    PUSH32(esp, 0); sub_0021708D(); /* call 0x0021708D */

loc_00217B36: ;
    if (TEST_Z(MEM8(esi + 0x10), 1)) goto loc_00217B4B; /* je: equal / zero */

loc_00217B3C: ;
    SET_LO8(ecx, MEM8(esi + 0x24));
    if (CMP_EQ(LO8(ecx), MEM8(esi + 0x25))) goto loc_00217B4B; /* je: equal / zero */

loc_00217B44: ;
    esi = 0xC0001000u;
    goto loc_00217BB8;

loc_00217B4B: ;
    /* test MEM8(edi + 0x18), 1 - flags set for next jcc */
    ecx = eax + 1;
    if (TEST_NZ(MEM8(edi + 0x18), 1)) goto loc_00217B66; /* jne: not equal / not zero */

loc_00217B54: ;
    edx = MEM32(edi + 0x14);
    eax = edx;
    eax = eax - ecx;
    if (((int32_t)eax < 0)) goto loc_00217BD1; /* js: sign (negative) */

loc_00217B5D: ;
    if (CMP_G(eax, 0x400)) goto loc_00217BD1; /* jg: greater (signed >) */

loc_00217B64: ;
    ecx = edx;

loc_00217B66: ;
    SET_LO8(edx, MEM8(esi + 0x24));
    SET_LO8(eax, LO8(edx));
    SET_LO8(eax, LO8(eax) - MEM8(esi + 0x25));
    edi = ZX8(LO8(edx));
    SET_LO8(eax, LO8(eax) + MEM8(esi + 0x26));
    eax = ZX8(LO8(eax));
    edx = ((int32_t)eax < 0) ? 0xFFFFFFFF : 0; /* cdq */
    _fs5 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(MEM8(esi + 0x26)); /* flag operand kept for a later jcc */
    { int64_t _dividend = ((int64_t)(int32_t)edx << 32) | eax;
      eax = (uint32_t)((int32_t)(_dividend / (int32_t)edi));
      edx = (uint32_t)((int32_t)(_dividend % (int32_t)edi)); }
    edi = MEM32(esi + 0x2C);

loc_00217B7D: ;
    edx = ZX8(LO8(edx));
    eax = edx;
    eax = eax << 6;
    MEM16(edi + eax) = LO16(ecx);
    edi = MEM32(esi + 0x2C);
    eax = ZX8(MEM8(edi + eax + 3));
    ebx = ZX8(MEM8(esi + 0x24));
    eax = eax & 7;
    ecx = ecx + eax + 1;
    eax = edx + 1;
    edx = ((int32_t)eax < 0) ? 0xFFFFFFFF : 0; /* cdq */
    { int64_t _dividend = ((int64_t)(int32_t)edx << 32) | eax;
      eax = (uint32_t)((int32_t)(_dividend / (int32_t)ebx));
      edx = (uint32_t)((int32_t)(_dividend % (int32_t)ebx)); }
    if (CMP_NE(LO8(edx), MEM8(esi + 0x26))) goto loc_00217B7D; /* jne: not equal / not zero */

loc_00217BA7: ;
    MEM8(esi + 1) = MEM8(esi + 1) & 0xBF;
    MEM8(esi + 0x10) = MEM8(esi + 0x10) | 2;
    edi = MEM32(ebp + -12);
    _fs7 = (uint32_t)(MEM8(esi + 0x10)); /* flag operand kept for a later jcc */
    MEM32(esi + 0x28) = ecx;
    esi = MEM32(ebp + -16);

loc_00217BB8: ;
    SET_LO8(ecx, MEM8(ebp + -1));
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217BC1: ;
    PUSH32(esp, edi);
    MEM32(edi + 4) = esi;
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00217BCA: ;
    POP32(esp, edi);
    eax = esi;
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

loc_00217BD1: ;
    esi = 0xC0000B00u;
    goto loc_00217BB8;

}

/**
 * sub_00217BD8
 * Original: 0x00217BD8 - 0x00217C32 (90 bytes, 37 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217BD8_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_00217BD8: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, ebp);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = edx;
    esi = MEM32(edi + 0x10);
    ebx = ecx;
    ebp = 0; /* xor self */
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217BEC: ;
    /* test MEM8(esi + 0x10), 2 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(esi + 0x10)); /* flag operand kept for a later jcc */
    MEM8(esp + 0x13) = LO8(eax);
    if (TEST_Z(LO8(_fs0), 2)) goto loc_00217C12; /* je: equal / zero */

loc_00217BF6: ;
    MEM8(esi + 1) = MEM8(esi + 1) | 0x40;
    ecx = ebx;
    _fs1 = (uint32_t)(MEM8(esi + 1)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_0021708D(); /* call 0x0021708D */

loc_00217C01: ;
    eax++;
    eax++;
    MEM32(esi + 0x1C) = eax;
    SET_LO8(eax, MEM8(esi + 0x10));
    SET_LO8(eax, LO8(eax) & 0xFD);
    SET_LO8(eax, LO8(eax) | 4);
    MEM8(esi + 0x10) = LO8(eax);
    goto loc_00217C17;

loc_00217C12: ;
    ebp = 0xC0000F00u;

loc_00217C17: ;
    SET_LO8(ecx, MEM8(esp + 0x13));
    _fs2 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217C21: ;
    PUSH32(esp, edi);
    MEM32(edi + 4) = ebp;
    PUSH32(esp, 0); sub_00213215(); /* call 0x00213215 */

loc_00217C2A: ;
    POP32(esp, edi);
    POP32(esp, esi);
    eax = ebp;
    POP32(esp, ebp);
    POP32(esp, ebx);
    POP32(esp, ecx);
    esp += 4; return; /* ret */

}

/**
 * sub_00217C32
 * Original: 0x00217C32 - 0x00217D22 (240 bytes, 97 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217C32_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00217C32: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x2C;
    PUSH32(esp, ebx);
    ebx = edx;
    eax = MEM32(ebx);
    PUSH32(esp, esi);
    edx = MEM32(ebx + 0x20);
    MEM32(ebx + 8) = MEM32(ebx + 8) & 0;
    esi = eax;
    esi = esi >> 0x1C;
    MEM32(ebp + -44) = esi;
    eax = eax >> 0x18;
    eax = eax & 7;
    PUSH32(esp, edi);
    eax++;
    MEM32(ebp + -40) = eax;
    eax = MEM32(ebx + 0x28);
    esi = ebx + 0x10;
    MEM32(ebp + -8) = esi;
    edi = ebp + -36;
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM32(ebp + -16) = eax;
    eax = MEM32(ebx + 0x24);
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    edi = MEM32(edx + 0x2C);
    MEM32(ebp + -20) = eax;
    eax = ZX8(MEM8(ebx + 0x2D));
    esi = ebx;
    esi = esi - MEM32(0xC26A00);
    eax = eax << 6;
    MEM32(eax + edi + 8) = esi;
    /* test MEM8(edx + 0x10), 1 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(edx + 0x10)); /* flag operand kept for a later jcc */
    MEM32(ebp + -4) = edx;
    MEM32(ebp + -12) = esi;
    if (TEST_Z(LO8(_fs0), 1)) goto loc_00217CD9; /* je: equal / zero */

loc_00217C93: ;
    PUSH32(esp, 0); sub_0021708D(); /* call 0x0021708D */

loc_00217C98: ;
    ecx = MEM32(ebp + -4);
    esi = eax;
    eax = MEM32(ecx + 0x28);
    esi++;
    edx = eax;
    edx = edx - esi;
    if (((int32_t)edx < 0)) goto loc_00217CA9; /* js: sign (negative) */

loc_00217CA7: ;
    _fs1 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    esi = eax;

loc_00217CA9: ;
    edi = MEM32(ebp + -8);
    MEM16(ebx) = LO16(esi);
    eax = 0; /* xor self */
    SET_LO8(eax, MEM8(ebx + 3));
    eax = eax & 7;
    eax = eax + esi + 1;
    MEM32(ecx + 0x28) = eax;
    esi = ebx + 0x30;
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    eax = ZX8(MEM8(ecx + 0x26));
    esi = ZX8(MEM8(ecx + 0x24));
    eax++;
    edx = ((int32_t)eax < 0) ? 0xFFFFFFFF : 0; /* cdq */
    { int64_t _dividend = ((int64_t)(int32_t)edx << 32) | eax;
      eax = (uint32_t)((int32_t)(_dividend / (int32_t)esi));
      edx = (uint32_t)((int32_t)(_dividend % (int32_t)esi)); }
    esi = MEM32(ebp + -12);
    MEM8(ecx + 0x26) = LO8(edx);
    goto loc_00217D10;

loc_00217CD9: ;
    edi = MEM32(0x2184D0);
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 1);
    PUSH32(esp, MEM32(ebx + 4));
    { uint32_t _icall_t = edi; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217CE6: ;
    eax = MEM32(ebx + 0xC);
    ecx = MEM32(ebx + 4);
    ecx = ecx ^ eax;
    if (TEST_Z(ecx, 0xFFFFF000u)) goto loc_00217CFB; /* je: equal / zero */

loc_00217CF6: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 1);
    PUSH32(esp, eax);
    _fs3 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = edi; PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217CFB: ;
    ecx = MEM32(ebp + -4);
    SET_LO8(eax, MEM8(ecx + 0x25));
    /* cmp LO8(eax), MEM8(ecx + 0x24) - flags set for next jcc */
    SET_LO8(edx, (CMP_EQ(LO8(eax), MEM8(ecx + 0x24))) ? 1 : 0); /* sete */
    SET_LO8(eax, LO8(eax) - 1);
    /* test LO8(edx), LO8(edx) - flags set for next jcc */
    MEM8(ecx + 0x25) = LO8(eax);
    if (TEST_Z(LO8(edx), LO8(edx))) goto loc_00217D13; /* je: equal / zero */

loc_00217D10: ;
    MEM32(ecx + 4) = esi;

loc_00217D13: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, MEM32(ebp + -16));
    eax = ebp + -44;
    PUSH32(esp, eax);
    _fs4 = (uint32_t)(LO8(edx)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(ebp + -20); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217D1D: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_00217D22
 * Original: 0x00217D22 - 0x00217D42 (32 bytes, 9 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217D22_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00217D22: ;
    eax = MEM32(0xC26A0C);
    if (TEST_Z(eax, eax)) goto loc_00217D34; /* je: equal / zero */

loc_00217D2B: ;
    ecx = MEM32(eax + 0x14);
    MEM32(0xC26A0C) = ecx;

loc_00217D34: ;
    SET_LO8(ecx, MEM8(esp + 4));
    MEM8(eax + 2) = MEM8(eax + 2) & 0xFE;
    MEM8(eax + 0x1F) = LO8(ecx);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00217D42
 * Original: 0x00217D42 - 0x00217D61 (31 bytes, 9 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217D42_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00217D42: ;
    SET_LO16(eax, MEM16(esp + 4));
    if (CMP_AE(MEM16(0xC26A22), LO16(eax))) goto loc_00217D54; /* jae: above or equal (unsigned >=) */

loc_00217D50: ;
    eax = 0; /* xor self */
    goto loc_00217D5E;

loc_00217D54: ;
    MEM16(0xC26A22) = MEM16(0xC26A22) - LO16(eax);
    eax = 0; /* xor self */
    eax++;

loc_00217D5E: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00217D61
 * Original: 0x00217D61 - 0x00217D80 (31 bytes, 9 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217D61_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00217D61: ;
    SET_LO16(eax, MEM16(esp + 4));
    if (CMP_AE(MEM16(0xC26A26), LO16(eax))) goto loc_00217D73; /* jae: above or equal (unsigned >=) */

loc_00217D6F: ;
    eax = 0; /* xor self */
    goto loc_00217D7D;

loc_00217D73: ;
    MEM16(0xC26A26) = MEM16(0xC26A26) - LO16(eax);
    eax = 0; /* xor self */
    eax++;

loc_00217D7D: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00217D80
 * Original: 0x00217D80 - 0x00217DB3 (51 bytes, 23 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217D80_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00217D80: ;
    ecx = MEM32(ecx + 0x14);
    PUSH32(esp, esi);
    esi = edx;
    edx = 0; /* xor self */
    SET_LO16(edx, MEM16(esi + 2));
    eax = 0; /* xor self */
    edx = edx & 0x7FF;
    if (TEST_Z(ecx, ecx)) goto loc_00217DA8; /* je: equal / zero */

loc_00217D98: ;
    PUSH32(esp, edi);
    edi = ZX16(LO16(edx));
    edx = 0; /* xor self */
    eax = ecx;
    { uint64_t _dividend = ((uint64_t)edx << 32) | eax;
      eax = (uint32_t)(_dividend / (uint32_t)edi);
      edx = (uint32_t)(_dividend % (uint32_t)edi); }
    POP32(esp, edi);
    if (TEST_Z(edx, edx)) goto loc_00217DA8; /* je: equal / zero */

loc_00217DA7: ;
    eax++;

loc_00217DA8: ;
    /* cmp MEM8(esi + 0x11), 0 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM8(esi + 0x11)); /* flag operand kept for a later jcc */
    POP32(esp, esi);
    if (CMP_NE(LO8(_fs0), 0)) goto loc_00217DB2; /* jne: not equal / not zero */

loc_00217DAF: ;
    eax = eax + 3;

loc_00217DB2: ;
    esp += 4; return; /* ret */

}

/**
 * sub_00217DB3
 * Original: 0x00217DB3 - 0x00217DED (58 bytes, 25 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217DB3_gen(void)
{
    int _flags = 0; /* fallback flag var */

loc_00217DB3: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    esi = ecx;
    PUSH32(esp, MEM32(esi));
    edi = edx;
    { uint32_t _icall_t = MEM32(0x2184C4); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217DC2: ;
    ecx = MEM32(esi);
    ecx = ecx & 0xFFF;
    edx = 0x1000;
    edx = edx - ecx;
    ecx = MEM32(esp + 0x10);
    MEM32(ecx) = edx;
    ebx = MEM32(edi);
    if (CMP_BE(edx, ebx)) goto loc_00217DDF; /* jbe: below or equal (unsigned <=) */

loc_00217DDD: ;
    MEM32(ecx) = ebx;

loc_00217DDF: ;
    edx = MEM32(ecx);
    MEM32(edi) = MEM32(edi) - edx;
    ecx = MEM32(ecx);
    MEM32(esi) = MEM32(esi) + ecx;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp += 8; return; /* ret 4 */

}

/**
 * sub_00217DED
 * Original: 0x00217DED - 0x002180EB (766 bytes, 247 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00217DED_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0, _fs4 = 0, _fs5 = 0, _fs6 = 0, _fs7 = 0, _fs8 = 0, _fs9 = 0, _fs10 = 0, _fs11 = 0, _fs12 = 0, _fs13 = 0, _fs14 = 0, _fs15 = 0, _fs16 = 0, _fs17 = 0, _fs18 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00217DED: ;
    PUSH32(esp, ebp);
    ebp = esp;
    esp = esp - 0x28;
    eax = 0; /* xor self */
    PUSH32(esp, ebx);
    ebx = edx;
    SET_LO16(eax, MEM16(ebx + 2));
    PUSH32(esp, esi);
    PUSH32(esp, edi);
    edi = MEM32(ebp + 8);
    MEM32(ebp + -32) = ecx;
    SET_LO8(ecx, MEM8(ecx + 0x45C));
    MEM8(ebp + -24) = LO8(ecx);
    eax = eax & 0x7FF;
    MEM32(ebp + -40) = eax;
    eax = MEM32(edi + 0x14);
    MEM32(ebp + -16) = eax;
    eax = 0; /* xor self */
    MEM8(ebp + 0xB) = MEM8(ebp + 0xB) & LO8(eax);
    MEM8(ebx + 0x26) = MEM8(ebx + 0x26) - 1;
    MEM8(ebx + 0x27) = MEM8(ebx + 0x27) + 1;
    SET_LO16(ecx, MEM16(edi + 0x22));
    SET_LO16(ecx, LO16(ecx) & 0xFFFD);
    SET_LO16(ecx, LO16(ecx) | 4);
    MEM16(edi + 0x22) = LO16(ecx);
    esi = MEM32(ebx + 4);
    /* cmp esi, eax - flags set for next jcc */
    MEM32(ebp + -20) = eax;
    MEM32(ebp + -28) = eax;
    MEM32(ebp + -12) = eax;
    MEM32(ebp + -8) = eax;
    if (CMP_EQ(esi, eax)) goto loc_00217E53; /* je: equal / zero */

loc_00217E4A: ;
    eax = MEM32(0xC26A00);
    esi = esi + eax;
    goto loc_00217E6C;

loc_00217E53: ;
    PUSH32(esp, MEM32(ebp + -24));
    _fs0 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217D22(); /* call 0x00217D22 */

loc_00217E5B: ;
    esi = eax;
    eax = MEM32(esi + 0x10);
    eax = eax ^ MEM32(ebx + 8);
    eax = eax & 0xF;
    eax = eax ^ MEM32(esi + 0x10);
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(MEM32(esi + 0x10)); /* flag operand kept for a later jcc */
    MEM32(ebx + 8) = eax;

loc_00217E6C: ;
    /* cmp MEM8(ebx + 0x11), 0 - flags set for next jcc */
    _fs4 = (uint32_t)(MEM8(ebx + 0x11)); /* flag operand kept for a later jcc */
    MEM32(ebp + -4) = esi;
    if (CMP_NE(LO8(_fs4), 0)) goto loc_00217EDB; /* jne: not equal / not zero */

loc_00217E75: ;
    eax = 0; /* xor self */
    SET_LO8(eax, 0xFE);
    SET_LO8(eax, LO8(eax) - MEM8(ebp + -24));
    PUSH32(esp, eax);
    _fs5 = (uint32_t)(LO8(eax)); /* flag operand kept for a later jcc */
    _fs6 = (uint32_t)(MEM8(ebp + -24)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217D22(); /* call 0x00217D22 */

loc_00217E82: ;
    ecx = MEM32(edi + 0x28);
    PUSH32(esp, MEM32(ebp + -24));
    MEM32(eax) = ecx;
    ecx = MEM32(edi + 0x2C);
    MEM32(ebp + -36) = eax;
    MEM32(eax + 4) = ecx;
    PUSH32(esp, 0); sub_00217D22(); /* call 0x00217D22 */

loc_00217E98: ;
    esi = eax;
    eax = MEM32(ebp + -4);
    ecx = MEM32(eax);
    ecx = ecx & 0x3FFFF;
    ecx = ecx | 0xE2E00000u;
    MEM32(eax) = ecx;
    ecx = MEM32(ebp + -36);
    edx = MEM32(ecx + 0x10);
    MEM32(eax + 4) = edx;
    edx = MEM32(esi + 0x10);
    MEM32(eax + 8) = edx;
    ecx = MEM32(ecx + 0x10);
    MEM8(eax + 0x1C) = MEM8(eax + 0x1C) & 0;
    ecx = ecx + 7;
    MEM8(eax + 0x1D) = MEM8(eax + 0x1D) & 0;
    _fs7 = (uint32_t)(MEM8(eax + 0x1D)); /* flag operand kept for a later jcc */
    MEM8(ebp + 0xB) = 2;
    MEM32(eax + 0xC) = ecx;
    MEM32(eax + 0x14) = ebx;
    MEM8(eax + 0x1E) = 1;
    MEM32(eax + 0x18) = edi;

loc_00217EDB: ;
    if (CMP_EQ(MEM32(ebp + -16), 0)) goto loc_00217EF7; /* je: equal / zero */

loc_00217EE1: ;
    { uint32_t _icall_esp = g_esp;
    PUSH32(esp, 0);
    PUSH32(esp, MEM32(ebp + -16));
    PUSH32(esp, MEM32(edi + 0x18));
    _fs8 = (uint32_t)(MEM32(ebp + -16)); /* flag operand kept for a later jcc */
    { uint32_t _icall_t = MEM32(0x2184C8); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00217EEF: ;
    eax = MEM32(edi + 0x18);
    MEM32(ebp + -36) = eax;
    goto loc_00217EFB;

loc_00217EF7: ;
    MEM8(edi + 0x1C) = 1;

loc_00217EFB: ;
    if (CMP_EQ(MEM32(ebp + -16), 0)) goto loc_00218016; /* je: equal / zero */

loc_00217F05: ;
    eax = ebp + -20;
    PUSH32(esp, eax);
    edx = ebp + -16;
    ecx = ebp + -36;
    _fs9 = (uint32_t)(MEM32(ebp + -16)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217DB3(); /* call 0x00217DB3 */

loc_00217F14: ;
    MEM32(ebp + -4) = eax;

loc_00217F17: ;
    edx = MEM32(ebp + -20);
    eax = MEM32(ebp + -12);
    ecx = MEM32(ebp + -40);
    eax = eax + edx;
    if (CMP_AE(eax, ecx)) goto loc_00217F38; /* jae: above or equal (unsigned >=) */

loc_00217F26: ;
    if (TEST_Z(edx, edx)) goto loc_00217FF0; /* je: equal / zero */

loc_00217F2E: ;
    if (CMP_NE(MEM32(ebp + -16), 0)) goto loc_00217FF0; /* jne: not equal / not zero */

loc_00217F38: ;
    if (CMP_EQ(MEM32(ebp + -12), 0)) goto loc_00217F60; /* je: equal / zero */

loc_00217F3E: ;
    ecx = ecx - MEM32(ebp + -12);
    eax = MEM32(ebp + -28);
    /* cmp edx, ecx - flags set for next jcc */
    MEM32(esi + 4) = eax;
    if (CMP_AE(edx, ecx)) goto loc_00217F4D; /* jae: above or equal (unsigned >=) */

loc_00217F4B: ;
    _fs10 = (uint32_t)(edx); /* flag operand kept for a later jcc */
    _fs11 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    ecx = edx;

loc_00217F4D: ;
    SET_LO8(eax, MEM8(ebp + -12));
    MEM32(ebp + -4) = MEM32(ebp + -4) + ecx;
    SET_LO8(eax, LO8(eax) + LO8(ecx));
    edx = edx - ecx;
    MEM32(ebp + -12) = MEM32(ebp + -12) & 0;
    MEM8(esi + 0x1D) = LO8(eax);
    goto loc_00217F7E;

loc_00217F60: ;
    /* cmp edx, ecx - flags set for next jcc */
    eax = MEM32(ebp + -4);
    MEM32(esi + 4) = eax;
    if (CMP_AE(edx, ecx)) goto loc_00217F76; /* jae: above or equal (unsigned >=) */

loc_00217F6A: ;
    MEM32(ebp + -4) = MEM32(ebp + -4) + edx;
    MEM32(ebp + -20) = MEM32(ebp + -20) & 0;
    MEM8(esi + 0x1D) = LO8(edx);
    goto loc_00217F81;

loc_00217F76: ;
    MEM32(ebp + -4) = MEM32(ebp + -4) + ecx;
    MEM8(esi + 0x1D) = LO8(ecx);
    edx = edx - ecx;

loc_00217F7E: ;
    MEM32(ebp + -20) = edx;

loc_00217F81: ;
    eax = MEM32(ebp + -4);
    ecx = MEM32(esi);
    MEM8(ebp + 0xB) = MEM8(ebp + 0xB) ^ 1;
    MEM8(esi + 0x1C) = MEM8(esi + 0x1C) & 0;
    MEM8(esi + 0x1E) = MEM8(esi + 0x1E) & 0;
    eax--;
    MEM32(esi + 0xC) = eax;
    eax = ZX8(MEM8(ebp + 0xB));
    PUSH32(esp, MEM32(ebp + -24));
    ecx = ecx & 0xFFBFFFF;
    ecx = ecx | 0xE0000000u;
    eax = eax << 0x18;
    eax = eax ^ ecx;
    eax = eax & 0x3000000;
    eax = eax ^ ecx;
    MEM32(esi) = ecx;
    eax = eax | 0xE00000;
    ecx = 0; /* xor self */
    MEM32(esi) = eax;
    MEM32(esi + 0x14) = ebx;
    SET_LO8(ecx, MEM8(edi + 0x1C));
    eax = eax & 0xF3E7FFFFu;
    MEM32(esi + 0x18) = edi;
    MEM32(ebp + -8) = esi;
    ecx = ecx & 3;
    ecx = ecx << 0x13;
    ecx = ecx | eax;
    MEM32(esi) = ecx;
    _fs12 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs13 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217D22(); /* call 0x00217D22 */

loc_00217FE0: ;
    ecx = MEM32(ebp + -8);
    esi = eax;
    eax = MEM32(esi + 0x10);
    MEM32(ecx + 8) = eax;
    goto loc_00217F17;

loc_00217FF0: ;
    /* cmp MEM32(ebp + -16), 0 - flags set for next jcc */
    eax = MEM32(ebp + -4);
    _fs14 = (uint32_t)(MEM32(ebp + -16)); /* flag operand kept for a later jcc */
    MEM32(ebp + -28) = eax;
    MEM32(ebp + -12) = edx;
    if (CMP_NE(_fs14, 0)) goto loc_00217F05; /* jne: not equal / not zero */

loc_00218003: ;
    if (CMP_EQ(MEM32(ebp + -8), 0)) goto loc_00218016; /* je: equal / zero */

loc_00218009: ;
    if (CMP_EQ(MEM8(edi + 0x1D), 0)) goto loc_00218016; /* je: equal / zero */

loc_0021800F: ;
    eax = MEM32(ebp + -8);
    MEM8(eax + 2) = MEM8(eax + 2) | 4;

loc_00218016: ;
    if (CMP_NE(MEM8(ebx + 0x11), 0)) goto loc_00218086; /* jne: not equal / not zero */

loc_0021801C: ;
    MEM8(esi + 2) = MEM8(esi + 2) & 0xFB;
    ecx = MEM32(esi);
    eax = 0; /* xor self */
    /* cmp MEM8(edi + 0x1C), 2 - flags set for next jcc */
    _fs15 = (uint32_t)(MEM8(edi + 0x1C)); /* flag operand kept for a later jcc */
    PUSH32(esp, MEM32(ebp + -24));
    SET_LO8(eax, (CMP_NE(LO8(_fs15), 2)) ? 1 : 0); /* setne */
    MEM32(ebp + -8) = esi;
    eax++;
    eax = eax << 0x13;
    eax = eax ^ ecx;
    eax = eax & 0x180000;
    eax = eax ^ ecx;
    ecx = 0; /* xor self */
    MEM32(esi) = eax;
    SET_LO8(ecx, MEM8(edi + 0x1E));
    MEM32(esi + 4) = MEM32(esi + 4) & 0;
    MEM32(esi + 0xC) = MEM32(esi + 0xC) & 0;
    MEM8(esi + 0x1D) = MEM8(esi + 0x1D) & 0;
    eax = eax & 0x1FFFFF;
    MEM32(esi + 0x14) = ebx;
    MEM8(esi + 0x1C) = 2;
    ecx = ecx & 7;
    ecx = ecx | 0xFFFFFF18u;
    ecx = ecx << 0x15;
    ecx = ecx | eax;
    MEM32(esi) = ecx;
    MEM8(esi + 0x1E) = 2;
    MEM32(esi + 0x18) = edi;
    _fs16 = (uint32_t)(ecx); /* flag operand kept for a later jcc */
    _fs17 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217D22(); /* call 0x00217D22 */

loc_00218079: ;
    ecx = MEM32(ebp + -8);
    esi = eax;
    eax = MEM32(esi + 0x10);
    MEM32(ecx + 8) = eax;
    goto loc_0021809E;

loc_00218086: ;
    ecx = ZX8(MEM8(edi + 0x1E));
    eax = MEM32(ebp + -8);
    ecx = ecx << 0x15;
    ecx = ecx ^ MEM32(eax);
    MEM8(eax + 0x1C) = 2;
    ecx = ecx & 0xE00000;
    MEM32(eax) = MEM32(eax) ^ ecx;

loc_0021809E: ;
    MEM8(esi + 0x1E) = 3;
    SET_LO16(eax, MEM16(edi + 0x14));
    MEM32(edi + 0x14) = MEM32(edi + 0x14) & 0;
    MEM16(edi + 0x20) = LO16(eax);
    /* cmp MEM8(ebx + 0x20), 0 - flags set for next jcc */
    eax = MEM32(esi + 0x10);
    _fs18 = (uint32_t)(MEM8(ebx + 0x20)); /* flag operand kept for a later jcc */
    MEM32(ebx + 4) = eax;
    if (CMP_NE(LO8(_fs18), 0)) goto loc_002180BE; /* jne: not equal / not zero */

loc_002180BA: ;
    MEM8(ebx + 1) = MEM8(ebx + 1) & 0xBF;

loc_002180BE: ;
    SET_LO8(ebx, MEM8(ebx + 0x11));
    if (TEST_NZ(LO8(ebx), LO8(ebx))) goto loc_002180D3; /* jne: not equal / not zero */

loc_002180C5: ;
    eax = MEM32(ebp + -32);
    eax = MEM32(eax);
    MEM32(eax + 8) = 2;
    goto loc_002180E4;

loc_002180D3: ;
    if (CMP_NE(LO8(ebx), 2)) goto loc_002180E4; /* jne: not equal / not zero */

loc_002180D8: ;
    eax = MEM32(ebp + -32);
    eax = MEM32(eax);
    MEM32(eax + 8) = 4;

loc_002180E4: ;
    POP32(esp, edi);
    POP32(esp, esi);
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 8; return; /* ret 4 */

}

/**
 * sub_002180EB
 * Original: 0x002180EB - 0x0021813E (83 bytes, 34 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002180EB_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_002180EB: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, esi);
    esi = edx;
    /* cmp MEM32(esi + 0x28), 0 - flags set for next jcc */
    _fs0 = (uint32_t)(MEM32(esi + 0x28)); /* flag operand kept for a later jcc */
    MEM32(ebp + -4) = ecx;
    if (CMP_EQ(_fs0, 0)) goto loc_0021813B; /* je: equal / zero */

loc_002180FB: ;
    PUSH32(esp, ebx);

loc_002180FC: ;
    eax = MEM32(esi + 0x28);
    SET_LO16(edx, MEM16(esi + 0x24));
    ebx = ZX16(MEM16(eax + 0x20));
    ecx = ZX16(LO16(edx));
    ecx = ecx + ebx;
    if (CMP_G(ecx, 3)) goto loc_0021813A; /* jg: greater (signed >) */

loc_00218111: ;
    ecx = MEM32(eax + 0x24);
    /* test ecx, ecx - flags set for next jcc */
    MEM32(esi + 0x28) = ecx;
    if (TEST_NZ(ecx, ecx)) goto loc_0021811E; /* jne: not equal / not zero */

loc_0021811B: ;
    MEM32(esi + 0x2C) = MEM32(esi + 0x2C) & ecx;

loc_0021811E: ;
    SET_LO16(ecx, MEM16(eax + 0x20));
    SET_LO16(ecx, LO16(ecx) + LO16(edx));
    MEM16(esi + 0x24) = LO16(ecx);
    ecx = MEM32(ebp + -4);
    PUSH32(esp, eax);
    edx = esi;
    _fs1 = (uint32_t)(LO16(ecx)); /* flag operand kept for a later jcc */
    _fs2 = (uint32_t)(LO16(edx)); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217DED(); /* call 0x00217DED */

loc_00218134: ;
    if (CMP_NE(MEM32(esi + 0x28), 0)) goto loc_002180FC; /* jne: not equal / not zero */

loc_0021813A: ;
    POP32(esp, ebx);

loc_0021813B: ;
    POP32(esp, esi);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_0021813E
 * Original: 0x0021813E - 0x0021818B (77 bytes, 26 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021813E_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021813E: ;
    PUSH32(esp, esi);
    esi = ecx;
    if (CMP_EQ(MEM32(esi + 0x424), 0)) goto loc_00218189; /* je: equal / zero */

loc_0021814A: ;
    _fs0 = (uint32_t)(MEM32(esi + 0x424)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);

loc_0021814B: ;
    edi = MEM32(esi + 0x424);
    eax = 0; /* xor self */
    SET_LO16(eax, MEM16(edi + 0x20));
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217D61(); /* call 0x00217D61 */

loc_0021815D: ;
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_00218188; /* je: equal / zero */

loc_00218161: ;
    eax = MEM32(edi + 0x24);
    /* test eax, eax - flags set for next jcc */
    MEM32(esi + 0x424) = eax;
    if (TEST_NZ(eax, eax)) goto loc_00218174; /* jne: not equal / not zero */

loc_0021816E: ;
    MEM32(esi + 0x428) = MEM32(esi + 0x428) & eax;

loc_00218174: ;
    edx = MEM32(edi + 0x10);
    PUSH32(esp, edi);
    ecx = esi;
    _fs2 = (uint32_t)(MEM32(esi + 0x428)); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217DED(); /* call 0x00217DED */

loc_0021817F: ;
    if (CMP_NE(MEM32(esi + 0x424), 0)) goto loc_0021814B; /* jne: not equal / not zero */

loc_00218188: ;
    POP32(esp, edi);

loc_00218189: ;
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_0021818B
 * Original: 0x0021818B - 0x002181D8 (77 bytes, 26 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021818B_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0, _fs3 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021818B: ;
    PUSH32(esp, esi);
    esi = ecx;
    if (CMP_EQ(MEM32(esi + 0x41C), 0)) goto loc_002181D6; /* je: equal / zero */

loc_00218197: ;
    _fs0 = (uint32_t)(MEM32(esi + 0x41C)); /* flag operand kept for a later jcc */
    PUSH32(esp, edi);

loc_00218198: ;
    edi = MEM32(esi + 0x41C);
    eax = 0; /* xor self */
    SET_LO16(eax, MEM16(edi + 0x20));
    PUSH32(esp, eax);
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217D42(); /* call 0x00217D42 */

loc_002181AA: ;
    if (TEST_Z(LO8(eax), LO8(eax))) goto loc_002181D5; /* je: equal / zero */

loc_002181AE: ;
    eax = MEM32(edi + 0x24);
    /* test eax, eax - flags set for next jcc */
    MEM32(esi + 0x41C) = eax;
    if (TEST_NZ(eax, eax)) goto loc_002181C1; /* jne: not equal / not zero */

loc_002181BB: ;
    MEM32(esi + 0x420) = MEM32(esi + 0x420) & eax;

loc_002181C1: ;
    edx = MEM32(edi + 0x10);
    PUSH32(esp, edi);
    ecx = esi;
    _fs2 = (uint32_t)(MEM32(esi + 0x420)); /* flag operand kept for a later jcc */
    _fs3 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_00217DED(); /* call 0x00217DED */

loc_002181CC: ;
    if (CMP_NE(MEM32(esi + 0x41C), 0)) goto loc_00218198; /* jne: not equal / not zero */

loc_002181D5: ;
    POP32(esp, edi);

loc_002181D6: ;
    POP32(esp, esi);
    esp += 4; return; /* ret */

}

/**
 * sub_002181D8
 * Original: 0x002181D8 - 0x0021820B (51 bytes, 17 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_002181D8_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_002181D8: ;
    eax = MEM32(esp + 4);
    if (CMP_BE(MEM16(eax + 0x20), 3)) goto loc_002181EA; /* jbe: below or equal (unsigned <=) */

loc_002181E3: ;
    eax = 0x80000500u;
    goto loc_00218208;

loc_002181EA: ;
    PUSH32(esp, esi);
    esi = MEM32(edx + 0x2C);
    if (TEST_Z(esi, esi)) goto loc_002181F7; /* je: equal / zero */

loc_002181F2: ;
    MEM32(esi + 0x24) = eax;
    goto loc_002181FA;

loc_002181F7: ;
    MEM32(edx + 0x28) = eax;

loc_002181FA: ;
    MEM32(edx + 0x2C) = eax;
    PUSH32(esp, 0); sub_002180EB(); /* call 0x002180EB */

loc_00218202: ;
    eax = 0x40000000;
    _fs0 = (uint32_t)(esi); /* flag operand kept for a later jcc */
    POP32(esp, esi);

loc_00218208: ;
    esp += 8; return; /* ret 4 */

}

/**
 * sub_0021820B
 * Original: 0x0021820B - 0x00218247 (60 bytes, 16 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021820B_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_0021820B: ;
    SET_LO16(eax, MEM16(edx + 0x20));
    if (CMP_BE(LO16(eax), MEM16(0xC26A24))) goto loc_0021821E; /* jbe: below or equal (unsigned <=) */

loc_00218218: ;
    eax = 0x80000500u;
    esp += 4; return; /* ret */

loc_0021821E: ;
    eax = ecx + 0x424;
    if (CMP_EQ(MEM32(eax), 0)) goto loc_00218234; /* je: equal / zero */

loc_00218229: ;
    eax = MEM32(ecx + 0x428);
    MEM32(eax + 0x24) = edx;
    goto loc_00218236;

loc_00218234: ;
    _fs0 = (uint32_t)(MEM32(eax)); /* flag operand kept for a later jcc */
    MEM32(eax) = edx;

loc_00218236: ;
    MEM32(ecx + 0x428) = edx;
    PUSH32(esp, 0); sub_0021813E(); /* call 0x0021813E */

loc_00218241: ;
    eax = 0x40000000;
    esp += 4; return; /* ret */

}

/**
 * sub_00218247
 * Original: 0x00218247 - 0x00218283 (60 bytes, 16 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00218247_gen(void)
{
    uint32_t _fs0 = 0; /* flag operands kept for a later jcc */
    int _flags = 0; /* fallback flag var */

loc_00218247: ;
    SET_LO16(eax, MEM16(edx + 0x20));
    if (CMP_BE(LO16(eax), MEM16(0xC26A20))) goto loc_0021825A; /* jbe: below or equal (unsigned <=) */

loc_00218254: ;
    eax = 0x80000500u;
    esp += 4; return; /* ret */

loc_0021825A: ;
    eax = ecx + 0x41C;
    if (CMP_EQ(MEM32(eax), 0)) goto loc_00218270; /* je: equal / zero */

loc_00218265: ;
    eax = MEM32(ecx + 0x420);
    MEM32(eax + 0x24) = edx;
    goto loc_00218272;

loc_00218270: ;
    _fs0 = (uint32_t)(MEM32(eax)); /* flag operand kept for a later jcc */
    MEM32(eax) = edx;

loc_00218272: ;
    MEM32(ecx + 0x420) = edx;
    PUSH32(esp, 0); sub_0021818B(); /* call 0x0021818B */

loc_0021827D: ;
    eax = 0x40000000;
    esp += 4; return; /* ret */

}

/**
 * sub_00218283
 * Original: 0x00218283 - 0x00218309 (134 bytes, 53 insns)
 * Category: game_input
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_00218283_gen(void)
{
    uint32_t _fs0 = 0, _fs1 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */

loc_00218283: ;
    PUSH32(esp, ebp);
    ebp = esp;
    PUSH32(esp, ecx);
    PUSH32(esp, ebx);
    PUSH32(esp, esi);
    esi = edx;
    PUSH32(esp, edi);
    edi = MEM32(esi + 0x10);
    ebx = ecx;
    edx = edi;
    ecx = esi;
    PUSH32(esp, 0); sub_00217D80(); /* call 0x00217D80 */

loc_0021829A: ;
    MEM16(esi + 0x20) = LO16(eax);
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x218440); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_002182A4: ;
    MEM8(edi + 0x26) = MEM8(edi + 0x26) + 1;
    MEM32(esi + 0x24) = MEM32(esi + 0x24) & 0;
    MEM8(ebp + -1) = LO8(eax);
    MEM16(esi + 0x22) = 2;
    eax = ZX8(MEM8(edi + 0x11));
    eax = eax - 0;
    if ((eax == 0)) goto loc_002182E2; /* je: equal / zero */

loc_002182BD: ;
    eax--;
    eax--;
    if ((eax == 0)) goto loc_002182D7; /* je: equal / zero */

loc_002182C1: ;
    eax--;
    if ((eax == 0)) goto loc_002182CB; /* je: equal / zero */

loc_002182C4: ;
    ebx = 0x80000600u;
    goto loc_002182F1;

loc_002182CB: ;
    PUSH32(esp, esi);
    edx = edi;
    ecx = ebx;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    PUSH32(esp, 0); sub_002181D8(); /* call 0x002181D8 */

loc_002182D5: ;
    goto loc_002182EB;

loc_002182D7: ;
    edx = esi;
    ecx = ebx;
    PUSH32(esp, 0); sub_0021820B(); /* call 0x0021820B */

loc_002182E0: ;
    goto loc_002182EB;

loc_002182E2: ;
    edx = esi;
    ecx = ebx;
    PUSH32(esp, 0); sub_00218247(); /* call 0x00218247 */

loc_002182EB: ;
    ebx = eax;
    if (CMP_GE(ebx & ebx, 0)) goto loc_002182F9; /* jge: greater or equal (signed >=) */

loc_002182F1: ;
    MEM16(esi + 0x22) = MEM16(esi + 0x22) & 0;
    MEM8(edi + 0x26) = MEM8(edi + 0x26) - 1;

loc_002182F9: ;
    SET_LO8(ecx, MEM8(ebp + -1));
    _fs1 = (uint32_t)(MEM8(edi + 0x26)); /* flag operand kept for a later jcc */
    { uint32_t _icall_esp = g_esp;
    { uint32_t _icall_t = MEM32(0x21843C); PUSH32(esp, 0); RECOMP_ICALL_SAFE(_icall_t, _icall_esp); } /* indirect call */
    }

loc_00218302: ;
    POP32(esp, edi);
    POP32(esp, esi);
    eax = ebx;
    POP32(esp, ebx);
    esp = ebp;
    POP32(esp, ebp); /* leave */
    esp += 4; return; /* ret */

}

/**
 * sub_0021830C
 * Original: 0x0021830C - 0x0021833D (49 bytes, 31 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021830C(void)
{
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0021830C: ;
    POP32(esp, esp);
    esp++;
    if ((esp == 0) /* CF taken as 0 */) { g_seh_ebp = ebp; sub_0021837A(); return; } /* jbe: below or equal (unsigned <=) */

loc_00218311: ;
    /* TODO: arpl word ptr [ebp + 0x5c], sp */
    ebp--;
    PUSH32(esp, ebp);
    POP32(esp, edi);
    MEM8(eax) = MEM8(eax) ^ LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(ecx) = MEM8(ecx) + HI8(ebx);
    eax = eax ^ 0x45304631;
    esi++;
    esi = esi ^ MEM32(eax);
    esp++;
    ebx++;
    SET_LO8(eax, LO8(eax) ^ 0x36);
    /* cmp MEM32(edi + 0x43), ebx - flags set for next jcc */
    edi--;
    PUSH32(esp, edx);
    PUSH32(esp, edx);
    PUSH32(esp, ebp);
    PUSH32(esp, eax);
    PUSH32(esp, esp);
    POP32(esp, edi);
    PUSH32(esp, ebx);
    ebp++;
    ebx++;
    PUSH32(esp, esp);
    edi--;
    PUSH32(esp, edx);
    MEM8(eax) = MEM8(eax) + LO8(eax);

}

/**
 * sub_0021837A
 * Original: 0x0021837A - 0x00252A40 (239302 bytes, 324 insns)
 * CC: cdecl, 0 params, returns int_or_void
 * Frame: fpo_leaf
 */
void sub_0021837A(void)
{
    uint32_t _fj0 = 0; /* flag operands joined from predecessors */
    uint32_t _fs0 = 0, _fs1 = 0, _fs2 = 0; /* flag operands kept for a later jcc */
    uint32_t ebp = g_seh_ebp;
    int _flags = 0; /* fallback flag var */
    int _cf = 0; /* carry flag */
    ebp = g_seh_ebp; /* fpo_leaf: inherit caller's frame */

loc_0021837A: ;
    MEM8(eax + -2147483448) = MEM8(eax + -2147483448) + LO8(eax);
    /* TODO: les eax, ptr [eax] */
    MEM8(eax + -2147483470) = MEM8(eax + -2147483470) + LO8(eax);
    MEM32(edi) = MEM32(esi); esi += 4; edi += 4; /* movsd */
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax + eax + 0xAB8000) = MEM8(eax + eax + 0xAB8000) & 0;
    MEM8(0x31800001) = MEM8(0x31800001) - 0;
    MEM8(eax + -2147483433) = MEM8(eax + -2147483433) + LO8(eax);
    esp += 4; return; /* ret */

loc_002183FA: ;
    MEM8(eax + -2147483414) = MEM8(eax + -2147483414) + LO8(eax);
    /* TODO: arpl word ptr [eax], ax */
    MEM8(eax + -2147483354) = MEM8(eax + -2147483354) + LO8(eax);
    _cf = ((uint32_t)(MEM8(eax + -2147483354)) < (uint32_t)(LO8(eax))); /* CF from add */
    eax = eax + 0xFA800001u + _cf; /* adc */
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(edi + -159383552) = MEM8(edi + -159383552) | 0;
    MEM8(eax + -2147483389) = MEM8(eax + -2147483389) + LO8(eax);
    if (((int8_t)MEM8(eax + -2147483389) < 0)) goto loc_0021841E; /* jl: less (signed <) */

loc_0021841E: ;
    MEM8(eax + -2147483504) = MEM8(eax + -2147483504) + LO8(eax);
    /* TODO: out 0, eax */
    MEM8(eax + -2147483424) = MEM8(eax + -2147483424) + LO8(eax);
    MEM32(eax) = MEM32(eax) + eax;
    SET_HI8(edx, HI8(edx) - 0);
    MEM8(eax + -2147483390) = MEM8(eax + -2147483390) + LO8(eax);
    MEM32(eax) = MEM32(eax) + 1;
    MEM8(eax + -2147483487) = MEM8(eax + -2147483487) + LO8(eax);
    MEM32(eax) = MEM32(eax) + 0x418000;
    MEM8(eax + -2147483634) = MEM8(eax + -2147483634) + LO8(eax);
    { uint32_t _tmp = ecx;
    ecx = eax;
    eax = _tmp; }
    MEM8(eax) = MEM8(eax) + LO8(eax);
    _cf = ((uint32_t)(MEM8(eax)) < (uint32_t)(LO8(eax))); /* CF from add */
    MEM8(edi + 0x71800000) = MEM8(edi + 0x71800000) - 0 - _cf; /* sbb */
    MEM8(eax + -2147483541) = MEM8(eax + -2147483541) + LO8(eax);
    edx--;
    MEM8(eax) = MEM8(eax) + LO8(eax);
    _cf = ((uint32_t)(MEM8(eax)) < (uint32_t)(LO8(eax))); /* CF from add */
    MEM8(edi) = MEM8(edi) - 0 - _cf; /* sbb */
    MEM8(ecx + -1434451968) = MEM8(ecx + -1434451968) - 0;
    MEM8(eax + -2147483499) = MEM8(eax + -2147483499) + LO8(eax);
    /* TODO: popal  */
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(0x23800001) = MEM8(0x23800001) | 1;
    MEM8(eax + -2147483631) = MEM8(eax + -2147483631) + LO8(eax);
    PUSH32(esp, ebx);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    _cf = ((uint32_t)(MEM8(eax)) < (uint32_t)(LO8(eax))); /* CF from add */
    MEM8(edi) = MEM8(edi) + 0 + _cf; /* adc */
    MEM8(ecx) = MEM8(ecx) + 0 + _cf; /* adc */
    MEM8(edi + 1) = MEM8(edi + 1) & 0;
    MEM8(esi + 1) = MEM8(esi + 1) & 0;
    /* cmp MEM8(ebp), 0 - flags set for next jcc */
    MEM8(edx + 1) = MEM8(edx + 1) + 0;
    MEM8(eax + 1) = MEM8(eax + 1) - 0;
    _cf = ((uint32_t)((MEM8(eax + 1)) + (0)) < (uint32_t)(0)); /* CF from sub */
    MEM8(edi) = MEM8(edi) + 1 + _cf; /* adc */
    MEM8(eax + -2147483321) = MEM8(eax + -2147483321) + LO8(eax);
    eax--;
    MEM32(eax) = MEM32(eax) + eax;
    MEM8(eax + eax) = MEM8(eax + eax) - 0;
    MEM8(eax + 0x2F800000) = MEM8(eax + 0x2F800000) & 0;
    MEM8(eax + -2147483550) = MEM8(eax + -2147483550) + LO8(eax);
    /* TODO: insd dword ptr es:[edi], dx */
    MEM8(eax) = MEM8(eax) + LO8(eax);
    _cf = ((uint32_t)(MEM8(eax)) < (uint32_t)(LO8(eax))); /* CF from add */
    MEM8(edi + -1384120320) = MEM8(edi + -1384120320) + 0 + _cf; /* adc */
    MEM8(eax + -2147483473) = MEM8(eax + -2147483473) + LO8(eax);
    if (((uint32_t)(MEM8(eax + -2147483473)) >= (uint32_t)(LO8(eax)) && (MEM8(eax + -2147483473)) != 0)) goto loc_002184CE; /* ja: above (unsigned >) */

loc_002184CE: ;
    MEM8(eax + -2147483472) = MEM8(eax + -2147483472) + LO8(eax);
    MEM32(eax) = MEM32(eax) + eax;
    MEM8(eax + -2147483646) = MEM8(eax + -2147483646) + LO8(eax);
    eax = eax + MEM32(eax);
    MEM8(eax + -2147483644) = MEM8(eax + -2147483644) + LO8(eax);
    MEM8(eax) = MEM8(eax) | LO8(eax);
    MEM8(eax + -2147483602) = MEM8(eax + -2147483602) + LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax + -1904214016) = MEM8(eax + -1904214016) - 0;
    MEM8(eax + -2147483509) = MEM8(eax + -2147483509) + LO8(eax);
    { uint32_t _tmp; POP32(esp, _tmp); } /* pop ss - segment register */
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(edi) = MEM8(edi) | 0;
    MEM8(eax + -2147483511) = MEM8(eax + -2147483511) + LO8(eax);
    edx = ((int32_t)eax < 0) ? 0xFFFFFFFF : 0; /* cdq */
    MEM8(eax) = MEM8(eax) + LO8(eax);
    /* cmp MEM8(eax), 1 - flags set for next jcc */
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    PUSH32(esp, 0 /* seg:es */);
    MEM8(edi) = MEM8(edi) + LO8(eax);
    MEM8(eax * 4 + 0x445C0021) = MEM8(eax * 4 + 0x445C0021) + HI8(edx);
    if (((uint32_t)(MEM8(eax * 4 + 0x445C0021)) < (uint32_t)(HI8(edx)) || (MEM8(eax * 4 + 0x445C0021)) == 0)) (void)0; /* goto loc_0021858E - dead code, label not in function */ /* jbe: below or equal (unsigned <=) */

loc_00218525: ;
    /* TODO: arpl word ptr [ebp + 0x5c], sp */
    ebx++;
    /* unhandled flags: inc -> jb */
    if (_flags /* jb: below (unsigned <) */) goto loc_0021859B;

loc_0021852C: ;
    /* TODO: insd dword ptr es:[edi], dx */
    MEM8(eax) = MEM8(eax) ^ LO8(eax);
    MEM8(esi) = MEM8(esi) + LO8(ecx);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(edi + edi + 0x3F) = MEM8(edi + edi + 0x3F) + LO8(ebx);
    POP32(esp, esp);
    esp++;
    /* cmp LO8(eax), MEM8(eax) - flags set for next jcc */
    MEM8(eax + eax) = MEM8(eax + eax) + LO8(ebx);
    _cf = ((uint32_t)(MEM8(eax + eax)) < (uint32_t)(LO8(ebx))); /* CF from add */
    eax = eax - 0x21854400 - _cf; /* sbb */
    MEM8(esp + eax * 2 + 0x65) = MEM8(esp + eax * 2 + 0x65) + LO8(ebx);
    if (((uint32_t)(MEM8(esp + eax * 2 + 0x65)) < (uint32_t)(LO8(ebx)) || (MEM8(esp + eax * 2 + 0x65)) == 0)) (void)0; /* goto loc_002185B2 - dead code, label not in function */ /* jbe: below or equal (unsigned <=) */

loc_00218549: ;
    /* TODO: arpl word ptr [ebp + 0x5c], sp */
    eax--;
    _fs0 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    /* TODO: popal  */
    if (_flags /* jb: below (unsigned <) */) (void)0; /* goto loc_002185B4 - dead code, label not in function */

loc_00218550: ;
    esi = (uint32_t)((int32_t)MEM32(ebx + 0x6B) * (int32_t)0x61705C30);
    /* unhandled flags: imul -> jb */
    if (_flags /* jb: below (unsigned <) */) (void)0; /* goto loc_002185CE - dead code, label not in function */

loc_0021855A: ;
    esi = (uint32_t)((int32_t)MEM32(ecx + ebp * 2 + 0x6F) * (int32_t)0x306E);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    POP32(esp, esp);
    /* TODO: aas  */
    /* TODO: aas  */
    POP32(esp, esp);
    POP32(esp, eax);
    /* cmp LO8(eax), MEM8(eax) - flags set for next jcc */
    MEM8(edi + edi + 0x3F) = MEM8(edi + edi + 0x3F) + LO8(ebx);
    POP32(esp, esp);
    PUSH32(esp, edi);
    /* cmp LO8(eax), MEM8(eax) - flags set for next jcc */
    MEM8(ebx + edx * 2 + 0x61) = MEM8(ebx + edx * 2 + 0x61) + LO8(ebx);
    if (((uint32_t)(MEM8(ebx + edx * 2 + 0x61)) < (uint32_t)(LO8(ebx)) || (MEM8(ebx + edx * 2 + 0x61)) == 0)) goto loc_002185DE; /* jbe: below or equal (unsigned <=) */

loc_00218579: ;
    ebp--;
    if ((ebp == 0)) goto loc_002185DE; /* je: equal / zero */

loc_0021857D: ;
    if (((int32_t)ebp < 0)) goto loc_002185E2; /* js: sign (negative) */

loc_00218580: ;
    if (((int32_t)ebp < 0)) goto loc_00218582; /* js: sign (negative) */

loc_00218582: ;
    MEM8(eax) = MEM8(eax) + LO8(eax);
    eax = eax | 0x5C000000;
    PUSH32(esp, esp);
    esi = (uint32_t)((int32_t)MEM32(esp + ebp * 2 + 0x65) * (int32_t)0x6174654D);
    /* unhandled flags: imul -> js */
    if (_flags /* js: sign (negative) */) goto loc_002185F7;

loc_00218595: ;
    /* unhandled flags: imul -> js */
    if (_flags /* js: sign (negative) */) goto loc_00218597;

loc_00218597: ;
    MEM8(esi) = MEM8(esi) + LO8(ecx);
    MEM8(eax) = MEM8(eax) + LO8(eax);

loc_0021859B: ;
    MEM8(esp + edx * 2 + 0x69) = MEM8(esp + edx * 2 + 0x69) + LO8(ebx);
    if ((MEM8(esp + edx * 2 + 0x69) == 0)) (void)0; /* goto loc_0021860D - dead code, label not in function */ /* je: equal / zero */

loc_002185A1: ;
    ecx--;
    /* TODO: insd dword ptr es:[edi], dx */
    /* TODO: popal  */
    if (_flags /* js: sign (negative) */) (void)0; /* goto loc_0021860C - dead code, label not in function */

loc_002185AA: ;
    if (_flags /* js: sign (negative) */) goto loc_002185AC;

loc_002185AC: ;
    /* TODO: sldt word ptr [eax] */
    MEM8(ebx + edx * 2 + 0x61) = MEM8(ebx + edx * 2 + 0x61) + LO8(ebx);
    if (((uint32_t)(MEM8(ebx + edx * 2 + 0x61)) < (uint32_t)(LO8(ebx)) || (MEM8(ebx + edx * 2 + 0x61)) == 0)) goto loc_0021861A; /* jbe: below or equal (unsigned <=) */

loc_002185B5: ;
    ecx--;
    /* TODO: insd dword ptr es:[edi], dx */
    /* TODO: popal  */
    if (_flags /* js: sign (negative) */) (void)0; /* goto loc_0021861F - dead code, label not in function */

loc_002185BD: ;
    if (_flags /* js: sign (negative) */) goto loc_002185BF;

loc_002185BF: ;
    MEM8(esi) = MEM8(esi) + LO8(ecx);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(esi) = MEM8(esi) + LO8(ecx);
    /* TODO: popal  */
    MEM8(ebp) = MEM8(ebp) + HI8(ecx);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax + eax + 0x69) = MEM8(eax + eax + 0x69) + LO8(edx);
    MEM8(eax + eax + 0x6C) = MEM8(eax + eax + 0x6C) + HI8(edx);
    MEM8(ebp) = MEM8(ebp) + HI8(eax);
    esi--;
    MEM8(ecx) = MEM8(ecx) + HI8(eax);

loc_002185DE: ;
    /* TODO: insd dword ptr es:[edi], dx */
    MEM8(ebp) = MEM8(ebp) + HI8(eax);

loc_002185E2: ;
    MEM8(eax) = MEM8(eax) + LO8(eax);
    SET_LO8(eax, LO8(eax) - MEM8(eax));
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM32(eax) = MEM32(eax) + eax;
    MEM8(eax) = MEM8(eax) + LO8(eax);
    eax = eax | 0xA00;
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(esi) = MEM8(esi) + LO8(ecx);
    /* TODO: outsd dx, dword ptr [esi] */

loc_002185F7: ;
    MEM8(ebx) = MEM8(ebx) + LO8(eax);
    /* TODO: outsd dx, dword ptr [esi] */
    MEM8(eax) = MEM8(eax) + HI8(edx);
    if (((int8_t)MEM8(eax) >= 0)) goto loc_00218600; /* jns: not sign (positive) */

loc_00218600: ;
    /* cmp eax, 0xD003100 - flags set for next jcc */
    MEM8(edx) = MEM8(edx) + LO8(ecx);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(-16777216) = MEM8(-16777216) + HI8(ebx);
    MEM8(eax) = MEM8(eax) + 1;
    MEM8(esi) = MEM8(esi) + LO8(eax);
    MEM8(edi) = MEM8(edi) + LO8(eax);
    MEM8(esi + eax * 4) = MEM8(esi + eax * 4) + HI8(ebx);

loc_0021861A: ;
    MEM32(eax) = MEM32(eax) & eax;
    POP32(esp, esp);
    esp++;
    _fj0 = ((esp == 0)) ? 1u : 0u; /* condition for 0x0021868A */
    if ((esp == 0) /* CF taken as 0 */) goto loc_0021868A; /* jbe: below or equal (unsigned <=) */

loc_00218621: ;
    /* TODO: arpl word ptr [ebp + 0x5c], sp */
    eax--;
    _fs1 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    /* TODO: popal  */
    if (_flags /* jb: below (unsigned <) */) (void)0; /* goto loc_0021868C - dead code, label not in function */

loc_00218628: ;
    esi = (uint32_t)((int32_t)MEM32(ebx + 0x6B) * (int32_t)0x61505C30);
    /* unhandled flags: imul -> jb */
    if (_flags /* jb: below (unsigned <) */) (void)0; /* goto loc_002186A6 - dead code, label not in function */

loc_00218632: ;
    esi = (uint32_t)((int32_t)MEM32(ecx + ebp * 2 + 0x6F) * (int32_t)0x5C64256E);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    POP32(esp, esp);
    /* TODO: aas  */
    /* TODO: aas  */
    POP32(esp, esp);
    POP32(esp, edx);
    /* cmp LO8(eax), MEM8(eax) - flags set for next jcc */
    MEM8(0x786C3830) = MEM8(0x786C3830) + HI8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(edi) = MEM8(edi) + HI8(ecx);
    MEM8(eax) = MEM8(eax) + HI8(edx);
    MEM8(esi + eax * 4 + 0x21) = MEM8(esi + eax * 4 + 0x21) + LO8(edx);
    MEM8(esp + eax * 2 + 0x65) = MEM8(esp + eax * 2 + 0x65) + LO8(ebx);
    if (((uint32_t)(MEM8(esp + eax * 2 + 0x65)) < (uint32_t)(LO8(ebx)) || (MEM8(esp + eax * 2 + 0x65)) == 0)) (void)0; /* goto loc_002186C2 - dead code, label not in function */ /* jbe: below or equal (unsigned <=) */

loc_00218659: ;
    /* TODO: arpl word ptr [ebp + 0x5c], sp */
    eax--;
    _fs2 = (uint32_t)(eax); /* flag operand kept for a later jcc */
    /* TODO: popal  */
    if (_flags /* jb: below (unsigned <) */) (void)0; /* goto loc_002186C4 - dead code, label not in function */

loc_00218660: ;
    esi = (uint32_t)((int32_t)MEM32(ebx + 0x6B) * (int32_t)0x61705C30);
    /* unhandled flags: imul -> jb */
    if (_flags /* jb: below (unsigned <) */) (void)0; /* goto loc_002186DE - dead code, label not in function */

loc_0021866A: ;
    esi = (uint32_t)((int32_t)MEM32(ecx + ebp * 2 + 0x6F) * (int32_t)0x555C316E);
    esp++;
    ecx++;
    PUSH32(esp, esp);
    ecx++;
    POP32(esp, esp);
    esi--;
    ecx--;
    ebx++;
    ebx--;
    esi--;
    ecx++;
    ebp--;
    ebp++;
    POP32(esp, eax);
    edx++;
    esi--;
    MEM8(ebx + edx * 2 + 0x61) = MEM8(ebx + edx * 2 + 0x61) + LO8(ebx);
    if (((uint32_t)(MEM8(ebx + edx * 2 + 0x61)) < (uint32_t)(LO8(ebx)) || (MEM8(ebx + edx * 2 + 0x61)) == 0)) goto loc_002186EE; /* jbe: below or equal (unsigned <=) */

loc_00218689: ;
    ebp--;
    _fj0 = ((ebp == 0)) ? 1u : 0u; /* condition for 0x0021868A */

loc_0021868A: ;
    if ((_fj0)) goto loc_002186EE; /* je: joined condition */

loc_0021868D: ;
    /* unhandled flags: joinbool -> js */
    if (_flags /* js: sign (negative) */) goto loc_002186F2;

loc_00218690: ;
    /* unhandled flags: joinbool -> js */
    if (_flags /* js: sign (negative) */) goto loc_00218692;

loc_00218692: ;
    MEM8(eax) = MEM8(eax) + LO8(eax);
    eax = eax | 0x5C000000;
    PUSH32(esp, esp);
    esi = (uint32_t)((int32_t)MEM32(esp + ebp * 2 + 0x65) * (int32_t)0x6174654D);
    /* unhandled flags: imul -> js */
    if (_flags /* js: sign (negative) */) goto loc_00218707;

loc_002186A5: ;
    /* unhandled flags: imul -> js */
    if (_flags /* js: sign (negative) */) goto loc_002186A7;

loc_002186A7: ;
    MEM8(esi) = MEM8(esi) + LO8(ecx);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(esp + edx * 2 + 0x69) = MEM8(esp + edx * 2 + 0x69) + LO8(ebx);
    if ((MEM8(esp + edx * 2 + 0x69) == 0)) (void)0; /* goto loc_0021871D - dead code, label not in function */ /* je: equal / zero */

loc_002186B1: ;
    ecx--;
    /* TODO: insd dword ptr es:[edi], dx */
    /* TODO: popal  */
    if (_flags /* js: sign (negative) */) (void)0; /* goto loc_0021871C - dead code, label not in function */

loc_002186BA: ;
    if (_flags /* js: sign (negative) */) goto loc_002186BC;

loc_002186BC: ;
    /* TODO: sldt word ptr [eax] */
    MEM8(ebx + edx * 2 + 0x61) = MEM8(ebx + edx * 2 + 0x61) + LO8(ebx);
    if (((uint32_t)(MEM8(ebx + edx * 2 + 0x61)) < (uint32_t)(LO8(ebx)) || (MEM8(ebx + edx * 2 + 0x61)) == 0)) (void)0; /* goto loc_0021872A - dead code, label not in function */ /* jbe: below or equal (unsigned <=) */

loc_002186C5: ;
    ecx--;
    /* TODO: insd dword ptr es:[edi], dx */
    /* TODO: popal  */
    if (_flags /* js: sign (negative) */) goto loc_0021872F;

loc_002186CD: ;
    if (_flags /* js: sign (negative) */) goto loc_002186CF;

loc_002186CF: ;
    MEM8(esi) = MEM8(esi) + LO8(ecx);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(esi) = MEM8(esi) + LO8(ecx);
    /* TODO: popal  */
    MEM8(ebp) = MEM8(ebp) + HI8(ecx);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax + eax + 0x69) = MEM8(eax + eax + 0x69) + LO8(edx);
    MEM8(eax + eax + 0x6C) = MEM8(eax + eax + 0x6C) + HI8(edx);
    MEM8(ebp) = MEM8(ebp) + HI8(eax);
    esi--;
    MEM8(ecx) = MEM8(ecx) + HI8(eax);

loc_002186EE: ;
    /* TODO: insd dword ptr es:[edi], dx */
    MEM8(ebp) = MEM8(ebp) + HI8(eax);

loc_002186F2: ;
    MEM8(eax) = MEM8(eax) + LO8(eax);
    SET_LO8(eax, LO8(eax) - MEM8(eax));
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM32(eax) = MEM32(eax) + eax;
    MEM8(eax) = MEM8(eax) + LO8(eax);
    eax = eax | 0xA00;
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(esi) = MEM8(esi) + LO8(ecx);
    /* TODO: outsd dx, dword ptr [esi] */

loc_00218707: ;
    MEM8(ebx) = MEM8(ebx) + LO8(eax);
    /* TODO: outsd dx, dword ptr [esi] */
    MEM8(eax) = MEM8(eax) + HI8(edx);
    if (((int8_t)MEM8(eax) >= 0)) goto loc_00218710; /* jns: not sign (positive) */

loc_00218710: ;
    /* cmp eax, 0xD003100 - flags set for next jcc */
    MEM8(edx) = MEM8(edx) + LO8(ecx);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(-16777216) = MEM8(-16777216) + HI8(ebx);
    MEM8(eax) = MEM8(eax) + 1;
    MEM8(0x63006C00) = MEM8(0x63006C00) + HI8(eax);
    MEM8(0x73006C00) = MEM8(0x73006C00) + HI8(eax);

loc_0021872F: ;
    MEM8(0x63006C00) = MEM8(0x63006C00) + HI8(eax);
    MEM8(0x73006C00) = MEM8(0x73006C00) + HI8(eax);
    MEM8(0x73006C00) = MEM8(0x73006C00) + HI8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    MEM8(eax) = MEM8(eax) + LO8(eax);
    SET_HI8(ebx, HI8(ebx) + HI8(ebx));

}

/* FAILED: sub_026305C7 at 0x026305C7 */
void sub_026305C7(void) { /* translation failed */ }

/* FAILED: sub_BE016729 at 0xBE016729 */
void sub_BE016729(void) { /* translation failed */ }

/* FAILED: sub_DB087FBB at 0xDB087FBB */
void sub_DB087FBB(void) { /* translation failed */ }
