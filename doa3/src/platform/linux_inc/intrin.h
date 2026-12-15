#ifndef DOA3_LINUX_INTRIN_H
#define DOA3_LINUX_INTRIN_H

#include <stdint.h>
#include <x86intrin.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline unsigned char _BitScanForward(unsigned long *index, unsigned long mask) {
    if (!mask) return 0;
    *index = (unsigned long)__builtin_ctzl(mask);
    return 1;
}
static inline unsigned char _BitScanReverse(unsigned long *index, unsigned long mask) {
    if (!mask) return 0;
    *index = (unsigned long)(sizeof(unsigned long) * 8 - 1 - __builtin_clzl(mask));
    return 1;
}
static inline unsigned char _BitScanForward64(unsigned long *index, unsigned long long mask) {
    if (!mask) return 0;
    *index = (unsigned long)__builtin_ctzll(mask);
    return 1;
}
static inline unsigned char _BitScanReverse64(unsigned long *index, unsigned long long mask) {
    if (!mask) return 0;
    *index = (unsigned long)(63 - __builtin_clzll(mask));
    return 1;
}

#if !defined(__GNUC__) && !defined(__clang__)
static inline uint32_t _rotl(uint32_t value, int shift) {
    unsigned int s = (unsigned int)shift & 31u;
    return s ? ((value << s) | (value >> (32u - s))) : value;
}
static inline uint32_t _rotr(uint32_t value, int shift) {
    unsigned int s = (unsigned int)shift & 31u;
    return s ? ((value >> s) | (value << (32u - s))) : value;
}
#endif
#ifndef _rotl8
static inline uint8_t _rotl8(uint8_t value, unsigned char shift) {
    unsigned int s = shift & 7u;
    return s ? (uint8_t)((value << s) | (value >> (8u - s))) : value;
}
#endif
#ifndef _rotr8
static inline uint8_t _rotr8(uint8_t value, unsigned char shift) {
    unsigned int s = shift & 7u;
    return s ? (uint8_t)((value >> s) | (value << (8u - s))) : value;
}
#endif
#ifndef _rotl16
static inline uint16_t _rotl16(uint16_t value, unsigned char shift) {
    unsigned int s = shift & 15u;
    return s ? (uint16_t)((value << s) | (value >> (16u - s))) : value;
}
#endif
#ifndef _rotr16
static inline uint16_t _rotr16(uint16_t value, unsigned char shift) {
    unsigned int s = shift & 15u;
    return s ? (uint16_t)((value >> s) | (value << (16u - s))) : value;
}
#endif
static inline uint16_t _byteswap_ushort(uint16_t v) { return __builtin_bswap16(v); }
static inline uint32_t _byteswap_ulong(uint32_t v)  { return __builtin_bswap32(v); }
static inline uint64_t _byteswap_uint64(uint64_t v) { return __builtin_bswap64(v); }
static inline void _ReadWriteBarrier(void) { __asm__ __volatile__("" ::: "memory"); }

#ifdef __cplusplus
}
#endif

#endif /* DOA3_LINUX_INTRIN_H */
