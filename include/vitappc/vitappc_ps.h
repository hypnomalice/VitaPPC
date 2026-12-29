/* SPDX-License-Identifier: MIT */
#ifndef VITAPPC_PS_H
#define VITAPPC_PS_H

/* PowerPC Gekko / Broadway Paired Singles (2x FP32 SIMD) -> ARMv7 NEON (float32x2_t).
 * Also supports quantized loads/stores (psq_l / psq_st) with full GQR0..7 decode/encode. */

#include "vitappc_types.h"
#include "vitappc_mem.h"
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#if VPPC_ARM_NEON
typedef float32x2_t vppc_ps_t;
#else
typedef struct vppc_ps_t {
    float ps0;
    float ps1;
} vppc_ps_t;
#endif

/* GQR quantized data types (PowerPC 750CL / Gekko). */
typedef enum VppcGqrType {
    VPPC_GQR_F32 = 0,
    VPPC_GQR_U8  = 4,
    VPPC_GQR_U16 = 5,
    VPPC_GQR_S8  = 6,
    VPPC_GQR_S16 = 7
} VppcGqrType;

VPPC_INLINE vppc_ps_t vppc_ps_make(float ps0, float ps1) {
#if VPPC_ARM_NEON
    float tmp[2] = { ps0, ps1 };
    return vld1_f32(tmp);
#else
    vppc_ps_t r = { ps0, ps1 };
    return r;
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_splat(float s) {
#if VPPC_ARM_NEON
    return vdup_n_f32(s);
#else
    vppc_ps_t r = { s, s };
    return r;
#endif
}

VPPC_INLINE float vppc_ps_lo(vppc_ps_t v) {
#if VPPC_ARM_NEON
    return vget_lane_f32(v, 0);
#else
    return v.ps0;
#endif
}

VPPC_INLINE float vppc_ps_hi(vppc_ps_t v) {
#if VPPC_ARM_NEON
    return vget_lane_f32(v, 1);
#else
    return v.ps1;
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_add(vppc_ps_t a, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vadd_f32(a, b);
#else
    return vppc_ps_make(a.ps0 + b.ps0, a.ps1 + b.ps1);
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_sub(vppc_ps_t a, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vsub_f32(a, b);
#else
    return vppc_ps_make(a.ps0 - b.ps0, a.ps1 - b.ps1);
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_mul(vppc_ps_t a, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vmul_f32(a, b);
#else
    return vppc_ps_make(a.ps0 * b.ps0, a.ps1 * b.ps1);
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_div(vppc_ps_t a, vppc_ps_t b) {
    /* ARMv7 NEON has no vdiv_f32; exact VFP scalar divide per lane preserves IEEE accuracy. */
    return vppc_ps_make(vppc_ps_lo(a) / vppc_ps_lo(b), vppc_ps_hi(a) / vppc_ps_hi(b));
}

/* ps_madd: a * c + b */
VPPC_INLINE vppc_ps_t vppc_ps_madd(vppc_ps_t a, vppc_ps_t c, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vmla_f32(b, a, c);
#else
    return vppc_ps_make(a.ps0 * c.ps0 + b.ps0, a.ps1 * c.ps1 + b.ps1);
#endif
}

/* ps_msub: a * c - b */
VPPC_INLINE vppc_ps_t vppc_ps_msub(vppc_ps_t a, vppc_ps_t c, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vsub_f32(vmul_f32(a, c), b);
#else
    return vppc_ps_make(a.ps0 * c.ps0 - b.ps0, a.ps1 * c.ps1 - b.ps1);
#endif
}

/* ps_nmadd: -(a * c + b) */
VPPC_INLINE vppc_ps_t vppc_ps_nmadd(vppc_ps_t a, vppc_ps_t c, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vneg_f32(vmla_f32(b, a, c));
#else
    return vppc_ps_make(-(a.ps0 * c.ps0 + b.ps0), -(a.ps1 * c.ps1 + b.ps1));
#endif
}

/* ps_nmsub: -(a * c - b) = b - a * c */
VPPC_INLINE vppc_ps_t vppc_ps_nmsub(vppc_ps_t a, vppc_ps_t c, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vmls_f32(b, a, c);
#else
    return vppc_ps_make(-(a.ps0 * c.ps0 - b.ps0), -(a.ps1 * c.ps1 - b.ps1));
#endif
}

/* ps_muls0: a * splat(c.ps0) */
VPPC_INLINE vppc_ps_t vppc_ps_muls0(vppc_ps_t a, vppc_ps_t c) {
#if VPPC_ARM_NEON
    return vmul_lane_f32(a, c, 0);
#else
    return vppc_ps_make(a.ps0 * c.ps0, a.ps1 * c.ps0);
#endif
}

/* ps_muls1: a * splat(c.ps1) */
VPPC_INLINE vppc_ps_t vppc_ps_muls1(vppc_ps_t a, vppc_ps_t c) {
#if VPPC_ARM_NEON
    return vmul_lane_f32(a, c, 1);
#else
    return vppc_ps_make(a.ps0 * c.ps1, a.ps1 * c.ps1);
#endif
}

/* ps_madds0: a * splat(c.ps0) + b */
VPPC_INLINE vppc_ps_t vppc_ps_madds0(vppc_ps_t a, vppc_ps_t c, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vmla_lane_f32(b, a, c, 0);
#else
    return vppc_ps_make(a.ps0 * c.ps0 + b.ps0, a.ps1 * c.ps0 + b.ps1);
#endif
}

/* ps_madds1: a * splat(c.ps1) + b */
VPPC_INLINE vppc_ps_t vppc_ps_madds1(vppc_ps_t a, vppc_ps_t c, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vmla_lane_f32(b, a, c, 1);
#else
    return vppc_ps_make(a.ps0 * c.ps1 + b.ps0, a.ps1 * c.ps1 + b.ps1);
#endif
}

/* ps_sum0: { a.ps0 + b.ps1, c.ps1 } */
VPPC_INLINE vppc_ps_t vppc_ps_sum0(vppc_ps_t a, vppc_ps_t c, vppc_ps_t b) {
    return vppc_ps_make(vppc_ps_lo(a) + vppc_ps_hi(b), vppc_ps_hi(c));
}

/* ps_sum1: { c.ps0, a.ps0 + b.ps1 } */
VPPC_INLINE vppc_ps_t vppc_ps_sum1(vppc_ps_t a, vppc_ps_t c, vppc_ps_t b) {
    return vppc_ps_make(vppc_ps_lo(c), vppc_ps_lo(a) + vppc_ps_hi(b));
}

/* Merge ops: { a.psX, b.psY } */
VPPC_INLINE vppc_ps_t vppc_ps_merge00(vppc_ps_t a, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vtrn_f32(a, b).val[0];
#else
    return vppc_ps_make(a.ps0, b.ps0);
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_merge01(vppc_ps_t a, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vset_lane_f32(vget_lane_f32(b, 1), a, 1);
#else
    return vppc_ps_make(a.ps0, b.ps1);
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_merge10(vppc_ps_t a, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vext_f32(a, b, 1);
#else
    return vppc_ps_make(a.ps1, b.ps0);
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_merge11(vppc_ps_t a, vppc_ps_t b) {
#if VPPC_ARM_NEON
    return vtrn_f32(a, b).val[1];
#else
    return vppc_ps_make(a.ps1, b.ps1);
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_neg(vppc_ps_t a) {
#if VPPC_ARM_NEON
    return vneg_f32(a);
#else
    return vppc_ps_make(-a.ps0, -a.ps1);
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_abs(vppc_ps_t a) {
#if VPPC_ARM_NEON
    return vabs_f32(a);
#else
    return vppc_ps_make(fabsf(a.ps0), fabsf(a.ps1));
#endif
}

VPPC_INLINE vppc_ps_t vppc_ps_nabs(vppc_ps_t a) {
#if VPPC_ARM_NEON
    return vneg_f32(vabs_f32(a));
#else
    return vppc_ps_make(-fabsf(a.ps0), -fabsf(a.ps1));
#endif
}

/* ps_sel: lane >= 0.0f ? c : b (PowerPC fsel/ps_sel semantics: NaN selects b). */
VPPC_INLINE vppc_ps_t vppc_ps_sel(vppc_ps_t a, vppc_ps_t c, vppc_ps_t b) {
#if VPPC_ARM_NEON
    uint32x2_t ge0 = vcge_f32(a, vdup_n_f32(0.0f));
    return vbsl_f32(ge0, c, b);
#else
    return vppc_ps_make((a.ps0 >= 0.0f) ? c.ps0 : b.ps0,
                        (a.ps1 >= 0.0f) ? c.ps1 : b.ps1);
#endif
}

/* ps_res: fast reciprocal estimate (1 NEON Newton-Raphson step gives ~15+ bits). */
VPPC_INLINE vppc_ps_t vppc_ps_res(vppc_ps_t a) {
#if VPPC_ARM_NEON
    float32x2_t e = vrecpe_f32(a);
    e = vmul_f32(vrecps_f32(a, e), e);
    return e;
#else
    return vppc_ps_make(1.0f / a.ps0, 1.0f / a.ps1);
#endif
}

/* ps_rsqrte: fast reciprocal sqrt estimate (1 NEON NR step).
 * Uses vrsqrts(a, e * e) instead of vrsqrts(a * e, e) so 0.0f -> +Inf and +Inf -> +0.0f. */
VPPC_INLINE vppc_ps_t vppc_ps_rsqrte(vppc_ps_t a) {
#if VPPC_ARM_NEON
    float32x2_t e = vrsqrte_f32(a);
    e = vmul_f32(vrsqrts_f32(a, vmul_f32(e, e)), e);
    return e;
#else
    return vppc_ps_make(1.0f / sqrtf(a.ps0), 1.0f / sqrtf(a.ps1));
#endif
}

/* ---- Big-endian F32 & GQR quantized paired-singles load / store ---- */

VPPC_INLINE vppc_ps_t vppc_ps_load_be_f32(const void *be_ptr) {
#if VPPC_ARM_NEON
    uint8x8_t raw = vld1_u8((const uint8_t *)be_ptr);
    return vreinterpret_f32_u8(vrev32_u8(raw));
#else
    const uint8_t *b = (const uint8_t *)be_ptr;
    return vppc_ps_make(vppc_bef32_load(b), vppc_bef32_load(b + 4));
#endif
}

VPPC_INLINE void vppc_ps_store_be_f32(void *be_ptr, vppc_ps_t v) {
#if VPPC_ARM_NEON
    uint8x8_t sw = vrev32_u8(vreinterpret_u8_f32(v));
    vst1_u8((uint8_t *)be_ptr, sw);
#else
    uint8_t *b = (uint8_t *)be_ptr;
    vppc_bef32_store(b, v.ps0);
    vppc_bef32_store(b + 4, v.ps1);
#endif
}

/* Helper: 2^(signed 6-bit exponent) for GQR dequantization/quantization. */
VPPC_INLINE float vppc_gqr_pow2(int32_t exp6) {
    /* exp6 is in [-32, 31]; ldexpf(1.0f, exp6) = IEEE float exponent bits directly. */
    uint32_t bits = (uint32_t)(127 + exp6) << 23;
    float f;
    memcpy(&f, &bits, sizeof(f));
    return f;
}

VPPC_INLINE float vppc_gqr_dequant_elem(const uint8_t *p, uint32_t gqr_type, float inv_scale) {
    switch (gqr_type) {
    case VPPC_GQR_U8:  return (float)(*p) * inv_scale;
    case VPPC_GQR_U16: return (float)vppc_be16_load(p) * inv_scale;
    case VPPC_GQR_S8:  return (float)(int8_t)(*p) * inv_scale;
    case VPPC_GQR_S16: return (float)(int16_t)vppc_be16_load(p) * inv_scale;
    default:           return vppc_bef32_load(p);
    }
}

VPPC_INLINE size_t vppc_gqr_elem_size(uint32_t gqr_type) {
    switch (gqr_type) {
    case VPPC_GQR_U8:
    case VPPC_GQR_S8:  return 1u;
    case VPPC_GQR_U16:
    case VPPC_GQR_S16: return 2u;
    default:           return 4u;
    }
}

VPPC_INLINE void vppc_gqr_quant_elem(uint8_t *p, float v, uint32_t gqr_type, float scale) {
    float s = v * scale;
    if (isnan(s)) {
        s = 0.0f;
    }
    switch (gqr_type) {
    case VPPC_GQR_U8: {
        if (s <= 0.0f) s = 0.0f; else if (s >= 255.0f) s = 255.0f;
        *p = (uint8_t)(int32_t)s;
        break;
    }
    case VPPC_GQR_U16: {
        if (s <= 0.0f) s = 0.0f; else if (s >= 65535.0f) s = 65535.0f;
        vppc_be16_store(p, (uint16_t)(int32_t)s);
        break;
    }
    case VPPC_GQR_S8: {
        if (s <= -128.0f) s = -128.0f; else if (s >= 127.0f) s = 127.0f;
        *p = (uint8_t)(int8_t)(int32_t)s;
        break;
    }
    case VPPC_GQR_S16: {
        if (s <= -32768.0f) s = -32768.0f; else if (s >= 32767.0f) s = 32767.0f;
        vppc_be16_store(p, (uint16_t)(int16_t)(int32_t)s);
        break;
    }
    default:
        vppc_bef32_store(p, v);
        break;
    }
}

/* psq_l: W=1 loads single {elem0, 1.0f}; W=0 loads pair {elem0, elem1}. */
VPPC_INLINE vppc_ps_t vppc_psq_load(const void *be_ptr, uint32_t gqr, int w) {
    uint32_t ld_type = (gqr >> 16) & 7u;
    if (VPPC_LIKELY(ld_type == VPPC_GQR_F32)) {
        if (w) return vppc_ps_make(vppc_bef32_load(be_ptr), 1.0f);
        return vppc_ps_load_be_f32(be_ptr);
    }
    int32_t ld_scale = (int32_t)((gqr >> 24) & 0x3Fu);
    if (ld_scale >= 32) ld_scale -= 64;
    float inv_scale = vppc_gqr_pow2(-ld_scale);
    const uint8_t *p = (const uint8_t *)be_ptr;
    size_t step = vppc_gqr_elem_size(ld_type);
    float e0 = vppc_gqr_dequant_elem(p, ld_type, inv_scale);
    float e1 = w ? 1.0f : vppc_gqr_dequant_elem(p + step, ld_type, inv_scale);
    return vppc_ps_make(e0, e1);
}

/* psq_st: W=1 stores ps0 only; W=0 stores both ps0 and ps1. */
VPPC_INLINE void vppc_psq_store(void *be_ptr, vppc_ps_t v, uint32_t gqr, int w) {
    uint32_t st_type = gqr & 7u;
    if (VPPC_LIKELY(st_type == VPPC_GQR_F32)) {
        if (w) vppc_bef32_store(be_ptr, vppc_ps_lo(v));
        else   vppc_ps_store_be_f32(be_ptr, v);
        return;
    }
    int32_t st_scale = (int32_t)((gqr >> 8) & 0x3Fu);
    if (st_scale >= 32) st_scale -= 64;
    float scale = vppc_gqr_pow2(st_scale);
    uint8_t *p = (uint8_t *)be_ptr;
    size_t step = vppc_gqr_elem_size(st_type);
    vppc_gqr_quant_elem(p, vppc_ps_lo(v), st_type, scale);
    if (!w) {
        vppc_gqr_quant_elem(p + step, vppc_ps_hi(v), st_type, scale);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* VITAPPC_PS_H */
