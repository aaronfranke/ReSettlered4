/* MMX instructions as functions on 64-bit values, little-endian lanes.
 *
 * The MMX registers are cpu.mm[0..7], separate from the x87 stack: real
 * hardware aliases them with st0-st7, which only matters to code that
 * mixes both without emms. The game asks for MMX at start
 * (docs/game-notes.md), and Bink, Miles and GfxEngine use it. */
#ifndef S4R_MMX_H
#define S4R_MMX_H

#include <stdint.h>

typedef union {
    uint64_t q;
    uint32_t d[2];
    int32_t sd[2];
    uint16_t w[4];
    int16_t sw[4];
    uint8_t b[8];
    int8_t sb[8];
} MmxV;

static inline int16_t mmx_sat16(int32_t v) { return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
static inline int8_t mmx_sat8(int32_t v) { return (int8_t)(v > 127 ? 127 : v < -128 ? -128 : v); }
static inline uint16_t mmx_usat16(int32_t v) { return (uint16_t)(v > 65535 ? 65535 : v < 0 ? 0 : v); }
static inline uint8_t mmx_usat8(int32_t v) { return (uint8_t)(v > 255 ? 255 : v < 0 ? 0 : v); }

/* one function per instruction: dst = op(dst, src) */
#define MMX_LANES(name, field, n, expr)                         \
    static inline uint64_t name(uint64_t x, uint64_t y) {       \
        MmxV a = {.q = x}, b = {.q = y}, r;                     \
        for (int i = 0; i < n; i++)                             \
            r.field[i] = (expr);                                \
        return r.q;                                             \
    }

MMX_LANES(mmx_paddb, b, 8, (uint8_t)(a.b[i] + b.b[i]))
MMX_LANES(mmx_paddw, w, 4, (uint16_t)(a.w[i] + b.w[i]))
MMX_LANES(mmx_paddd, d, 2, a.d[i] + b.d[i])
MMX_LANES(mmx_paddsb, sb, 8, mmx_sat8(a.sb[i] + b.sb[i]))
MMX_LANES(mmx_paddsw, sw, 4, mmx_sat16(a.sw[i] + b.sw[i]))
MMX_LANES(mmx_paddusb, b, 8, mmx_usat8(a.b[i] + b.b[i]))
MMX_LANES(mmx_paddusw, w, 4, mmx_usat16(a.w[i] + b.w[i]))
MMX_LANES(mmx_psubb, b, 8, (uint8_t)(a.b[i] - b.b[i]))
MMX_LANES(mmx_psubw, w, 4, (uint16_t)(a.w[i] - b.w[i]))
MMX_LANES(mmx_psubd, d, 2, a.d[i] - b.d[i])
MMX_LANES(mmx_psubsb, sb, 8, mmx_sat8(a.sb[i] - b.sb[i]))
MMX_LANES(mmx_psubsw, sw, 4, mmx_sat16(a.sw[i] - b.sw[i]))
MMX_LANES(mmx_psubusb, b, 8, mmx_usat8(a.b[i] - b.b[i]))
MMX_LANES(mmx_psubusw, w, 4, mmx_usat16(a.w[i] - b.w[i]))
MMX_LANES(mmx_pmullw, w, 4, (uint16_t)((int32_t)a.sw[i] * b.sw[i]))
MMX_LANES(mmx_pmulhw, w, 4, (uint16_t)(((int32_t)a.sw[i] * b.sw[i]) >> 16))
MMX_LANES(mmx_pcmpeqb, b, 8, a.b[i] == b.b[i] ? 0xff : 0)
MMX_LANES(mmx_pcmpeqw, w, 4, a.w[i] == b.w[i] ? 0xffff : 0)
MMX_LANES(mmx_pcmpeqd, d, 2, a.d[i] == b.d[i] ? 0xffffffffu : 0)
MMX_LANES(mmx_pcmpgtb, b, 8, a.sb[i] > b.sb[i] ? 0xff : 0)
MMX_LANES(mmx_pcmpgtw, w, 4, a.sw[i] > b.sw[i] ? 0xffff : 0)
MMX_LANES(mmx_pcmpgtd, d, 2, a.sd[i] > b.sd[i] ? 0xffffffffu : 0)

static inline uint64_t mmx_pand(uint64_t a, uint64_t b) { return a & b; }
static inline uint64_t mmx_pandn(uint64_t a, uint64_t b) { return ~a & b; }
static inline uint64_t mmx_por(uint64_t a, uint64_t b) { return a | b; }
static inline uint64_t mmx_pxor(uint64_t a, uint64_t b) { return a ^ b; }

static inline uint64_t mmx_pmaddwd(uint64_t x, uint64_t y)
{
    MmxV a = {.q = x}, b = {.q = y}, r;
    for (int i = 0; i < 2; i++)
        r.d[i] = (uint32_t)((int32_t)a.sw[2 * i] * b.sw[2 * i] + (int32_t)a.sw[2 * i + 1] * b.sw[2 * i + 1]);
    return r.q;
}

static inline uint64_t mmx_packsswb(uint64_t x, uint64_t y)
{
    MmxV a = {.q = x}, b = {.q = y}, r;
    for (int i = 0; i < 4; i++) {
        r.sb[i] = mmx_sat8(a.sw[i]);
        r.sb[i + 4] = mmx_sat8(b.sw[i]);
    }
    return r.q;
}

static inline uint64_t mmx_packuswb(uint64_t x, uint64_t y)
{
    MmxV a = {.q = x}, b = {.q = y}, r;
    for (int i = 0; i < 4; i++) {
        r.b[i] = mmx_usat8(a.sw[i]);
        r.b[i + 4] = mmx_usat8(b.sw[i]);
    }
    return r.q;
}

static inline uint64_t mmx_packssdw(uint64_t x, uint64_t y)
{
    MmxV a = {.q = x}, b = {.q = y}, r;
    for (int i = 0; i < 2; i++) {
        r.sw[i] = mmx_sat16(a.sd[i]);
        r.sw[i + 2] = mmx_sat16(b.sd[i]);
    }
    return r.q;
}

/* unpack: interleave the low (or high) halves, dst lanes first */
#define MMX_UNPACK(name, field, n, base)                        \
    static inline uint64_t name(uint64_t x, uint64_t y) {       \
        MmxV a = {.q = x}, b = {.q = y}, r;                     \
        for (int i = 0; i < n / 2; i++) {                       \
            r.field[2 * i] = a.field[base + i];                 \
            r.field[2 * i + 1] = b.field[base + i];             \
        }                                                       \
        return r.q;                                             \
    }

MMX_UNPACK(mmx_punpcklbw, b, 8, 0)
MMX_UNPACK(mmx_punpcklwd, w, 4, 0)
MMX_UNPACK(mmx_punpckldq, d, 2, 0)
MMX_UNPACK(mmx_punpckhbw, b, 8, 4)
MMX_UNPACK(mmx_punpckhwd, w, 4, 2)
MMX_UNPACK(mmx_punpckhdq, d, 2, 1)

/* shifts by the count in the second operand (an immediate or a register
 * or memory quadword); counts past the lane width clear the lane, or fill
 * it with the sign for arithmetic shifts */
#define MMX_SHIFT(name, field, n, bits, expr, over)             \
    static inline uint64_t name(uint64_t x, uint64_t c) {       \
        MmxV a = {.q = x}, r;                                   \
        for (int i = 0; i < n; i++)                             \
            r.field[i] = c >= bits ? (over) : (expr);           \
        return r.q;                                             \
    }

MMX_SHIFT(mmx_psllw, w, 4, 16, (uint16_t)(a.w[i] << c), 0)
MMX_SHIFT(mmx_pslld, d, 2, 32, a.d[i] << c, 0)
MMX_SHIFT(mmx_psrlw, w, 4, 16, (uint16_t)(a.w[i] >> c), 0)
MMX_SHIFT(mmx_psrld, d, 2, 32, a.d[i] >> c, 0)
MMX_SHIFT(mmx_psraw, sw, 4, 16, (int16_t)(a.sw[i] >> c), (int16_t)(a.sw[i] >> 15))
MMX_SHIFT(mmx_psrad, sd, 2, 32, a.sd[i] >> c, a.sd[i] >> 31)

static inline uint64_t mmx_psllq(uint64_t a, uint64_t c) { return c >= 64 ? 0 : a << c; }
static inline uint64_t mmx_psrlq(uint64_t a, uint64_t c) { return c >= 64 ? 0 : a >> c; }

#endif
