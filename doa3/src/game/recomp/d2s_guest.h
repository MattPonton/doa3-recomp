/* DOA2U stages & shared guest helpers: JAPAN / EUROPE runtime dispatch.
 *
 * Included automatically from d2s.h so all d2s*.c and stage .c files stay a
 * single shared copy across JAPAN and EUROPE.
 *
 * - D2S_VA(jp_va): translates static DOA3 JAPAN RAM/data VAs to EUROPE VAs
 *   when DOA3_IS_PAL() is active (zero overhead on JAPAN).
 * - sub_XXXXXXXX() macros (active outside recomp_manual.c): dispatch guest
 *   calls made by d2s*.c and stage .c files to eu_sub_YYYYYYYY() on EUROPE.
 */
#ifndef DOA3_D2S_GUEST_H
#define DOA3_D2S_GUEST_H

#include "xbe_layout.h"

#define D2S_VA(jp_va) DOA3_VA(jp_va)

#if defined(RECOMP_GENERATED_CODE) && !defined(DOA3_RECOMP_MANUAL) && !defined(D2S_NO_SUB_DISPATCH)

extern void eu_sub_00023280(void);
extern void eu_sub_00029540(void);
extern void eu_sub_0004AD40(void);
extern void eu_sub_0009AFD0(void);
extern void eu_sub_000A2A10(void);
extern void eu_sub_000A3270(void);
extern void eu_sub_000A5830(void);
extern void eu_sub_000A59E0(void);
extern void eu_sub_000A5EE0(void);
extern void eu_sub_000A63E0(void);
extern void eu_sub_000A64E0(void);
extern void eu_sub_000A85A0(void);
extern void eu_sub_000A9400(void);
extern void eu_sub_000A97E0(void);
extern void eu_sub_000AB380(void);
extern void eu_sub_000AB420(void);
extern void eu_sub_000AB4C0(void);
extern void eu_sub_000AB8B0(void);
extern void eu_sub_000AE220(void);
extern void eu_sub_000AE350(void);
extern void eu_sub_000B1460(void);
extern void eu_sub_000B9C80(void);
extern void eu_sub_000BB680(void);
extern void eu_sub_000BC160(void);
extern void eu_sub_000BD7F0(void);
extern void eu_sub_000BD910(void);
extern void eu_sub_000D8120(void);
extern void eu_sub_000DBAD0(void);
extern void eu_sub_000DBEB0(void);
extern void eu_sub_000DD580(void);
extern void eu_sub_000E4B40(void);
extern void eu_sub_000E4DD0(void);
extern void eu_sub_000E4E60(void);
extern void eu_sub_000E5150(void);
extern void eu_sub_000E5310(void);
extern void eu_sub_000E5640(void);
extern void eu_sub_000E56D0(void);
extern void eu_sub_000E6170(void);
extern void eu_sub_000E6280(void);
extern void eu_sub_000E64A0(void);
extern void eu_sub_000E6660(void);
extern void eu_sub_000E6B80(void);
extern void eu_sub_000E6FB0(void);
extern void eu_sub_000E7220(void);
extern void eu_sub_000E7910(void);
extern void eu_sub_000E8490(void);
extern void eu_sub_0017B990(void);
extern void eu_sub_0017CB20(void);
extern void eu_sub_0017CB70(void);
extern void eu_sub_0017DE10(void);
extern void eu_sub_0017E1E0(void);
extern void eu_sub_0017E600(void);
extern void eu_sub_0017E7E0(void);
extern void eu_sub_0017F9A0(void);
extern void eu_sub_00180940(void);
extern void eu_sub_00180BE0(void);
extern void sub_00180730_gen(void);
extern void eu_sub_00181010_gen(void);
extern void eu_sub_00181460(void);
extern void eu_sub_00181CE0(void);
extern void eu_sub_00191470(void);
extern void eu_sub_00191860(void);
extern void eu_sub_001B85B8(void);
extern void eu_sub_001DCD30(void);
extern void eu_sub_001DCE70(void);
extern void eu_sub_001DD220(void);
extern void eu_sub_001DDB30(void);
extern void eu_sub_001DDB50(void);
extern void eu_sub_001DDEC0(void);
extern void eu_sub_001DDFB0(void);
extern void eu_sub_001DE1C0(void);
extern void eu_sub_001DE7F0(void);
extern void eu_sub_001DE9C0(void);
extern void eu_sub_001DEA90(void);
extern void eu_sub_001DEB80(void);
extern void eu_sub_001DEBE0(void);
extern void eu_sub_001DECD0(void);
extern void eu_sub_001DEF20(void);
extern void eu_sub_001DF040(void);
extern void eu_sub_001DF0B0(void);
extern void eu_sub_001DF580(void);
extern void eu_sub_001DF620(void);
extern void eu_sub_001DF6B0(void);
extern void eu_sub_001DF950(void);
extern void eu_sub_001DFDD0(void);
extern void eu_sub_001E0730(void);
extern void eu_sub_001E0890(void);
extern void eu_sub_001E0C50(void);
extern void eu_sub_001E0DB0(void);
extern void eu_sub_001E0E60(void);
extern void eu_sub_001E11F0(void);
extern void eu_sub_001E1240(void);
extern void eu_sub_001E1FC0(void);
extern void eu_sub_001F1AD3(void);
extern void eu_sub_001F1B40(void);
extern void eu_sub_001F26C9(void);
extern void eu_sub_001F275D(void);

/* Special calling-convention adapter: JP sub_000A63C0 takes voice id in EDI,
 * whereas EU sub_000A64E0 takes it as a cdecl stack argument. */
static __inline void d2s_call_000A63C0(void)
{
    if (DOA3_IS_PAL()) {
        uint32_t ret_addr = MEM32(esp);
        esp += 4;
        PUSH32(esp, edi);
        PUSH32(esp, ret_addr);
        eu_sub_000A64E0();
        esp += 4;
    } else {
        sub_000A63C0();
    }
}

#define sub_000232F0() do { if (DOA3_IS_PAL()) eu_sub_00023280(); else (sub_000232F0)(); } while (0)
#define sub_00029570() do { if (DOA3_IS_PAL()) eu_sub_00029540(); else (sub_00029570)(); } while (0)
#define sub_0004AD60() do { if (DOA3_IS_PAL()) eu_sub_0004AD40(); else (sub_0004AD60)(); } while (0)
#define sub_0009AE80() do { if (DOA3_IS_PAL()) eu_sub_0009AFD0(); else (sub_0009AE80)(); } while (0)
#define sub_000A28C0() do { if (DOA3_IS_PAL()) eu_sub_000A2A10(); else (sub_000A28C0)(); } while (0)
#define sub_000A3120() do { if (DOA3_IS_PAL()) eu_sub_000A3270(); else (sub_000A3120)(); } while (0)
#define sub_000A56E0() do { if (DOA3_IS_PAL()) eu_sub_000A5830(); else (sub_000A56E0)(); } while (0)
#define sub_000A5890() do { if (DOA3_IS_PAL()) eu_sub_000A59E0(); else (sub_000A5890)(); } while (0)
#define sub_000A5D90() do { if (DOA3_IS_PAL()) eu_sub_000A5EE0(); else (sub_000A5D90)(); } while (0)
#define sub_000A62C0() do { if (DOA3_IS_PAL()) eu_sub_000A63E0(); else (sub_000A62C0)(); } while (0)
#define sub_000A63C0() d2s_call_000A63C0()
#define sub_000A8460() do { if (DOA3_IS_PAL()) eu_sub_000A85A0(); else (sub_000A8460)(); } while (0)
#define sub_000A92C0() do { if (DOA3_IS_PAL()) eu_sub_000A9400(); else (sub_000A92C0)(); } while (0)
#define sub_000A96A0() do { if (DOA3_IS_PAL()) eu_sub_000A97E0(); else (sub_000A96A0)(); } while (0)
#define sub_000AB240() do { if (DOA3_IS_PAL()) eu_sub_000AB380(); else (sub_000AB240)(); } while (0)
#define sub_000AB2E0() do { if (DOA3_IS_PAL()) eu_sub_000AB420(); else (sub_000AB2E0)(); } while (0)
#define sub_000AB380() do { if (DOA3_IS_PAL()) eu_sub_000AB4C0(); else (sub_000AB380)(); } while (0)
#define sub_000AB770() do { if (DOA3_IS_PAL()) eu_sub_000AB8B0(); else (sub_000AB770)(); } while (0)
#define sub_000ADFE0() do { if (DOA3_IS_PAL()) eu_sub_000AE220(); else (sub_000ADFE0)(); } while (0)
#define sub_000AE110() do { if (DOA3_IS_PAL()) eu_sub_000AE350(); else (sub_000AE110)(); } while (0)
#define sub_000B1220() do { if (DOA3_IS_PAL()) eu_sub_000B1460(); else (sub_000B1220)(); } while (0)
#define sub_000B9A40() do { if (DOA3_IS_PAL()) eu_sub_000B9C80(); else (sub_000B9A40)(); } while (0)
#define sub_000BB440() do { if (DOA3_IS_PAL()) eu_sub_000BB680(); else (sub_000BB440)(); } while (0)
#define sub_000BBF20() do { if (DOA3_IS_PAL()) eu_sub_000BC160(); else (sub_000BBF20)(); } while (0)
#define sub_000BD5B0() do { if (DOA3_IS_PAL()) eu_sub_000BD7F0(); else (sub_000BD5B0)(); } while (0)
#define sub_000BD6D0() do { if (DOA3_IS_PAL()) eu_sub_000BD910(); else (sub_000BD6D0)(); } while (0)
#define sub_000D8060() do { if (DOA3_IS_PAL()) eu_sub_000D8120(); else (sub_000D8060)(); } while (0)
#define sub_000DBA40() do { if (DOA3_IS_PAL()) eu_sub_000DBAD0(); else (sub_000DBA40)(); } while (0)
#define sub_000DBE20() do { if (DOA3_IS_PAL()) eu_sub_000DBEB0(); else (sub_000DBE20)(); } while (0)
#define sub_000DD4F0() do { if (DOA3_IS_PAL()) eu_sub_000DD580(); else (sub_000DD4F0)(); } while (0)
#define sub_000E4BB0() do { if (DOA3_IS_PAL()) eu_sub_000E4B40(); else (sub_000E4BB0)(); } while (0)
#define sub_000E4E40() do { if (DOA3_IS_PAL()) eu_sub_000E4DD0(); else (sub_000E4E40)(); } while (0)
#define sub_000E4ED0() do { if (DOA3_IS_PAL()) eu_sub_000E4E60(); else (sub_000E4ED0)(); } while (0)
#define sub_000E51C0() do { if (DOA3_IS_PAL()) eu_sub_000E5150(); else (sub_000E51C0)(); } while (0)
#define sub_000E5380() do { if (DOA3_IS_PAL()) eu_sub_000E5310(); else (sub_000E5380)(); } while (0)
#define sub_000E56B0() do { if (DOA3_IS_PAL()) eu_sub_000E5640(); else (sub_000E56B0)(); } while (0)
#define sub_000E5740() do { if (DOA3_IS_PAL()) eu_sub_000E56D0(); else (sub_000E5740)(); } while (0)
#define sub_000E61E0() do { if (DOA3_IS_PAL()) eu_sub_000E6170(); else (sub_000E61E0)(); } while (0)
#define sub_000E62F0() do { if (DOA3_IS_PAL()) eu_sub_000E6280(); else (sub_000E62F0)(); } while (0)
#define sub_000E6510() do { if (DOA3_IS_PAL()) eu_sub_000E64A0(); else (sub_000E6510)(); } while (0)
#define sub_000E66D0() do { if (DOA3_IS_PAL()) eu_sub_000E6660(); else (sub_000E66D0)(); } while (0)
#define sub_000E6BF0() do { if (DOA3_IS_PAL()) eu_sub_000E6B80(); else (sub_000E6BF0)(); } while (0)
#define sub_000E7020() do { if (DOA3_IS_PAL()) eu_sub_000E6FB0(); else (sub_000E7020)(); } while (0)
#define sub_000E7290() do { if (DOA3_IS_PAL()) eu_sub_000E7220(); else (sub_000E7290)(); } while (0)
#define sub_000E7980() do { if (DOA3_IS_PAL()) eu_sub_000E7910(); else (sub_000E7980)(); } while (0)
#define sub_000E8500() do { if (DOA3_IS_PAL()) eu_sub_000E8490(); else (sub_000E8500)(); } while (0)
#define sub_0017B0B0() do { if (DOA3_IS_PAL()) eu_sub_0017B990(); else (sub_0017B0B0)(); } while (0)
#define sub_0017C240() do { if (DOA3_IS_PAL()) eu_sub_0017CB20(); else (sub_0017C240)(); } while (0)
#define sub_0017C290() do { if (DOA3_IS_PAL()) eu_sub_0017CB70(); else (sub_0017C290)(); } while (0)
#define sub_0017D530() do { if (DOA3_IS_PAL()) eu_sub_0017DE10(); else (sub_0017D530)(); } while (0)
#define sub_0017D900() do { if (DOA3_IS_PAL()) eu_sub_0017E1E0(); else (sub_0017D900)(); } while (0)
#define sub_0017DD20() do { if (DOA3_IS_PAL()) eu_sub_0017E600(); else (sub_0017DD20)(); } while (0)
#define sub_0017DF00() do { if (DOA3_IS_PAL()) eu_sub_0017E7E0(); else (sub_0017DF00)(); } while (0)
#define sub_0017F0C0() do { if (DOA3_IS_PAL()) eu_sub_0017F9A0(); else (sub_0017F0C0)(); } while (0)
#define sub_00180060() do { if (DOA3_IS_PAL()) eu_sub_00180940(); else (sub_00180060)(); } while (0)
#define sub_00180300() do { if (DOA3_IS_PAL()) eu_sub_00180BE0(); else (sub_00180300)(); } while (0)
#define sub_00180730_gen() do { if (DOA3_IS_PAL()) eu_sub_00181010_gen(); else (sub_00180730_gen)(); } while (0)
#define sub_00180B80() do { if (DOA3_IS_PAL()) eu_sub_00181460(); else (sub_00180B80)(); } while (0)
#define sub_00181400() do { if (DOA3_IS_PAL()) eu_sub_00181CE0(); else (sub_00181400)(); } while (0)
#define sub_00190B00() do { if (DOA3_IS_PAL()) eu_sub_00191470(); else (sub_00190B00)(); } while (0)
#define sub_00190EF0() do { if (DOA3_IS_PAL()) eu_sub_00191860(); else (sub_00190EF0)(); } while (0)
#define sub_001B7C48() do { if (DOA3_IS_PAL()) eu_sub_001B85B8(); else (sub_001B7C48)(); } while (0)
#define sub_001DC3F0() do { if (DOA3_IS_PAL()) eu_sub_001DCD30(); else (sub_001DC3F0)(); } while (0)
#define sub_001DC530() do { if (DOA3_IS_PAL()) eu_sub_001DCE70(); else (sub_001DC530)(); } while (0)
#define sub_001DC8E0() do { if (DOA3_IS_PAL()) eu_sub_001DD220(); else (sub_001DC8E0)(); } while (0)
#define sub_001DD1F0() do { if (DOA3_IS_PAL()) eu_sub_001DDB30(); else (sub_001DD1F0)(); } while (0)
#define sub_001DD210() do { if (DOA3_IS_PAL()) eu_sub_001DDB50(); else (sub_001DD210)(); } while (0)
#define sub_001DD580() do { if (DOA3_IS_PAL()) eu_sub_001DDEC0(); else (sub_001DD580)(); } while (0)
#define sub_001DD670() do { if (DOA3_IS_PAL()) eu_sub_001DDFB0(); else (sub_001DD670)(); } while (0)
#define sub_001DD880() do { if (DOA3_IS_PAL()) eu_sub_001DE1C0(); else (sub_001DD880)(); } while (0)
#define sub_001DDEB0() do { if (DOA3_IS_PAL()) eu_sub_001DE7F0(); else (sub_001DDEB0)(); } while (0)
#define sub_001DE080() do { if (DOA3_IS_PAL()) eu_sub_001DE9C0(); else (sub_001DE080)(); } while (0)
#define sub_001DE150() do { if (DOA3_IS_PAL()) eu_sub_001DEA90(); else (sub_001DE150)(); } while (0)
#define sub_001DE240() do { if (DOA3_IS_PAL()) eu_sub_001DEB80(); else (sub_001DE240)(); } while (0)
#define sub_001DE2A0() do { if (DOA3_IS_PAL()) eu_sub_001DEBE0(); else (sub_001DE2A0)(); } while (0)
#define sub_001DE390() do { if (DOA3_IS_PAL()) eu_sub_001DECD0(); else (sub_001DE390)(); } while (0)
#define sub_001DE5E0() do { if (DOA3_IS_PAL()) eu_sub_001DEF20(); else (sub_001DE5E0)(); } while (0)
#define sub_001DE700() do { if (DOA3_IS_PAL()) eu_sub_001DF040(); else (sub_001DE700)(); } while (0)
#define sub_001DE770() do { if (DOA3_IS_PAL()) eu_sub_001DF0B0(); else (sub_001DE770)(); } while (0)
#define sub_001DEC40() do { if (DOA3_IS_PAL()) eu_sub_001DF580(); else (sub_001DEC40)(); } while (0)
#define sub_001DECE0() do { if (DOA3_IS_PAL()) eu_sub_001DF620(); else (sub_001DECE0)(); } while (0)
#define sub_001DED70() do { if (DOA3_IS_PAL()) eu_sub_001DF6B0(); else (sub_001DED70)(); } while (0)
#define sub_001DF010() do { if (DOA3_IS_PAL()) eu_sub_001DF950(); else (sub_001DF010)(); } while (0)
#define sub_001DF490() do { if (DOA3_IS_PAL()) eu_sub_001DFDD0(); else (sub_001DF490)(); } while (0)
#define sub_001DFDF0() do { if (DOA3_IS_PAL()) eu_sub_001E0730(); else (sub_001DFDF0)(); } while (0)
#define sub_001DFF50() do { if (DOA3_IS_PAL()) eu_sub_001E0890(); else (sub_001DFF50)(); } while (0)
#define sub_001E0310() do { if (DOA3_IS_PAL()) eu_sub_001E0C50(); else (sub_001E0310)(); } while (0)
#define sub_001E0470() do { if (DOA3_IS_PAL()) eu_sub_001E0DB0(); else (sub_001E0470)(); } while (0)
#define sub_001E0520() do { if (DOA3_IS_PAL()) eu_sub_001E0E60(); else (sub_001E0520)(); } while (0)
#define sub_001E08B0() do { if (DOA3_IS_PAL()) eu_sub_001E11F0(); else (sub_001E08B0)(); } while (0)
#define sub_001E0900() do { if (DOA3_IS_PAL()) eu_sub_001E1240(); else (sub_001E0900)(); } while (0)
#define sub_001E1680() do { if (DOA3_IS_PAL()) eu_sub_001E1FC0(); else (sub_001E1680)(); } while (0)
#define sub_001F1193() do { if (DOA3_IS_PAL()) eu_sub_001F1AD3(); else (sub_001F1193)(); } while (0)
#define sub_001F1200() do { if (DOA3_IS_PAL()) eu_sub_001F1B40(); else (sub_001F1200)(); } while (0)
#define sub_001F1D89() do { if (DOA3_IS_PAL()) eu_sub_001F26C9(); else (sub_001F1D89)(); } while (0)
#define sub_001F1E1D() do { if (DOA3_IS_PAL()) eu_sub_001F275D(); else (sub_001F1E1D)(); } while (0)

#endif /* !DOA3_RECOMP_MANUAL && !D2S_NO_SUB_DISPATCH */
#endif /* DOA3_D2S_GUEST_H */
