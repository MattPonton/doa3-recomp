#ifndef DOA3_RECOMP_MATH_H
#define DOA3_RECOMP_MATH_H

#ifdef __cplusplus
extern "C" {
#endif

/* Deterministic double-precision math for x87 transcendental emulation.
 * Results depend only on IEEE-754 double arithmetic, not on host libm/CRT,
 * so Windows and Linux/Steam Deck builds compute identical bits in netplay.
 * Ported from musl v1.2.5 (MIT); see recomp_math.c. */
double recomp_sin(double x);
double recomp_cos(double x);
double recomp_tan(double x);
double recomp_atan2(double y, double x);
double recomp_log(double x);
double recomp_log2(double x);
double recomp_log1p(double x);
double recomp_expm1(double x);
double recomp_pow(double x, double y);

#ifdef __cplusplus
}
#endif

#endif /* DOA3_RECOMP_MATH_H */
