/* SPDX-License-Identifier: MIT */
#ifndef VITAPPC_VMX_H
#define VITAPPC_VMX_H

/* PowerPC AltiVec / VMX128 (PS3 Cell PPU & Xbox 360 Xenon) -> ARMv7 NEON.
 *
 * Lane convention:
 * - Float/word vectors (`vppc_vf32_t`, `vppc_vu32_t`): lane 0 == PowerPC element 0
 *   (lowest memory address in big-endian guest RAM). `vppc_vmx_load_be_f32`
 *   byte-swaps each 32-bit word via NEON `vrev32q_u8`.
 * - Raw byte vectors (`vppc_vu8_t`): byte 0 == PowerPC byte 0 (lowest guest address),
 *   so `vppc_vmx_perm_bytes` maps AltiVec `vperm` directly to 2x ARMv7 `vtbl4_u8`.
 */

#include "vitappc_types.h"
#include "vitappc_mem.h"
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#if VPPC_ARM_NEON
typedef float32x4_t vppc_vf32_t;
typedef uint32x4_t  vppc_vu32_t;
typedef uint8x16_t  vppc_vu8_t;
#else
typedef struct vppc_vf32_t { float    v[4];  } vppc_vf32_t;
typedef struct vppc_vu32_t { uint32_t v[4];  } vppc_vu32_t;
typedef struct vppc_vu8_t  { uint8_t  v[16]; } vppc_vu8_t;
#endif

VPPC_INLINE vppc_vf32_t vppc_vmx_make_f32(float x, float y, float z, float w) {
#if VPPC_ARM_NEON
    float tmp[4] = { x, y, z, w };
    return vld1q_f32(tmp);
#else
    vppc_vf32_t r = {{ x, y, z, w }};
    return r;
#endif
}

VPPC_INLINE vppc_vf32_t vppc_vmx_splat_f32(float s) {
#if VPPC_ARM_NEON
    return vdupq_n_f32(s);
#else
    vppc_vf32_t r = {{ s, s, s, s }};
    return r;
#endif
}

VPPC_INLINE vppc_vf32_t vppc_vmx_load_be_f32(const void *be_ptr) {
#if VPPC_ARM_NEON
    return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8((const uint8_t *)be_ptr)));
#else
    const uint8_t *b = (const uint8_t *)be_ptr;
    return vppc_vmx_make_f32(vppc_bef32_load(b), vppc_bef32_load(b + 4),
                             vppc_bef32_load(b + 8), vppc_bef32_load(b + 12));
#endif
}

VPPC_INLINE void vppc_vmx_store_be_f32(void *be_ptr, vppc_vf32_t v) {
#if VPPC_ARM_NEON
    vst1q_u8((uint8_t *)be_ptr, vrev32q_u8(vreinterpretq_u8_f32(v)));
#else
    uint8_t *b = (uint8_t *)be_ptr;
    vppc_bef32_store(b,      v.v[0]);
    vppc_bef32_store(b + 4,  v.v[1]);
    vppc_bef32_store(b + 8,  v.v[2]);
    vppc_bef32_store(b + 12, v.v[3]);
#endif
}

VPPC_INLINE vppc_vu8_t vppc_vmx_load_bytes(const void *ptr) {
#if VPPC_ARM_NEON
    return vld1q_u8((const uint8_t *)ptr);
#else
    vppc_vu8_t r;
    memcpy(r.v, ptr, 16);
    return r;
#endif
}

VPPC_INLINE void vppc_vmx_store_bytes(void *ptr, vppc_vu8_t v) {
#if VPPC_ARM_NEON
    vst1q_u8((uint8_t *)ptr, v);
#else
    memcpy(ptr, v.v, 16);
#endif
}

/* AltiVec vaddfp / vsubfp / vmaddfp (a*b + c) / vnmsubfp (-(a*b - c) = c - a*b) */
VPPC_INLINE vppc_vf32_t vppc_vmx_addfp(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    return vaddq_f32(a, b);
#else
    return vppc_vmx_make_f32(a.v[0]+b.v[0], a.v[1]+b.v[1], a.v[2]+b.v[2], a.v[3]+b.v[3]);
#endif
}

VPPC_INLINE vppc_vf32_t vppc_vmx_subfp(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    return vsubq_f32(a, b);
#else
    return vppc_vmx_make_f32(a.v[0]-b.v[0], a.v[1]-b.v[1], a.v[2]-b.v[2], a.v[3]-b.v[3]);
#endif
}

VPPC_INLINE vppc_vf32_t vppc_vmx_maddfp(vppc_vf32_t a, vppc_vf32_t b, vppc_vf32_t c) {
#if VPPC_ARM_NEON
    return vmlaq_f32(c, a, b);
#else
    return vppc_vmx_make_f32(a.v[0]*b.v[0]+c.v[0], a.v[1]*b.v[1]+c.v[1],
                             a.v[2]*b.v[2]+c.v[2], a.v[3]*b.v[3]+c.v[3]);
#endif
}

VPPC_INLINE vppc_vf32_t vppc_vmx_nmsubfp(vppc_vf32_t a, vppc_vf32_t b, vppc_vf32_t c) {
#if VPPC_ARM_NEON
    return vmlsq_f32(c, a, b);
#else
    return vppc_vmx_make_f32(c.v[0]-a.v[0]*b.v[0], c.v[1]-a.v[1]*b.v[1],
                             c.v[2]-a.v[2]*b.v[2], c.v[3]-a.v[3]*b.v[3]);
#endif
}

#if !VPPC_ARM_NEON
VPPC_INLINE float vppc_vmx_scalar_maxf(float a, float b) {
    if (isnan(a) || isnan(b)) return a + b;
    if (a == b) return signbit(a) ? b : a;
    return (a > b) ? a : b;
}

VPPC_INLINE float vppc_vmx_scalar_minf(float a, float b) {
    if (isnan(a) || isnan(b)) return a + b;
    if (a == b) return signbit(a) ? a : b;
    return (a < b) ? a : b;
}
#endif

VPPC_INLINE vppc_vf32_t vppc_vmx_maxfp(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    return vmaxq_f32(a, b);
#else
    return vppc_vmx_make_f32(vppc_vmx_scalar_maxf(a.v[0], b.v[0]),
                             vppc_vmx_scalar_maxf(a.v[1], b.v[1]),
                             vppc_vmx_scalar_maxf(a.v[2], b.v[2]),
                             vppc_vmx_scalar_maxf(a.v[3], b.v[3]));
#endif
}

VPPC_INLINE vppc_vf32_t vppc_vmx_minfp(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    return vminq_f32(a, b);
#else
    return vppc_vmx_make_f32(vppc_vmx_scalar_minf(a.v[0], b.v[0]),
                             vppc_vmx_scalar_minf(a.v[1], b.v[1]),
                             vppc_vmx_scalar_minf(a.v[2], b.v[2]),
                             vppc_vmx_scalar_minf(a.v[3], b.v[3]));
#endif
}

/* VMX128 dot3fp / dot4fp (splatted across all 4 lanes). */
VPPC_INLINE vppc_vf32_t vppc_vmx_dot4fp(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    float32x4_t p = vmulq_f32(a, b);
    float32x2_t sum = vadd_f32(vget_low_f32(p), vget_high_f32(p));
    sum = vpadd_f32(sum, sum);
    return vcombine_f32(sum, sum);
#else
    float d = a.v[0]*b.v[0] + a.v[1]*b.v[1] + a.v[2]*b.v[2] + a.v[3]*b.v[3];
    return vppc_vmx_splat_f32(d);
#endif
}

VPPC_INLINE vppc_vf32_t vppc_vmx_dot3fp(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    static const uint32_t k_mask3[4] = { ~0u, ~0u, ~0u, 0u };
    float32x4_t p = vmulq_f32(a, b);
    p = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(p), vld1q_u32(k_mask3)));
    float32x2_t sum = vadd_f32(vget_low_f32(p), vget_high_f32(p));
    sum = vpadd_f32(sum, sum);
    return vcombine_f32(sum, sum);
#else
    float d = a.v[0]*b.v[0] + a.v[1]*b.v[1] + a.v[2]*b.v[2];
    return vppc_vmx_splat_f32(d);
#endif
}

/* AltiVec vsel: bit-wise select (mask bit 0 -> a, bit 1 -> b). */
VPPC_INLINE vppc_vf32_t vppc_vmx_sel_f32(vppc_vf32_t a, vppc_vf32_t b, vppc_vu32_t mask) {
#if VPPC_ARM_NEON
    /* NEON vbslq selects first arg where mask==1, second where mask==0. */
    return vbslq_f32(mask, b, a);
#else
    vppc_vf32_t r;
    for (int i = 0; i < 4; ++i) {
        uint32_t ua, ub, ur;
        memcpy(&ua, &a.v[i], 4);
        memcpy(&ub, &b.v[i], 4);
        ur = (ua & ~mask.v[i]) | (ub & mask.v[i]);
        memcpy(&r.v[i], &ur, 4);
    }
    return r;
#endif
}

/* AltiVec vcmpeqfp / vcmpgtfp / vcmpgefp */
VPPC_INLINE vppc_vu32_t vppc_vmx_cmpeqfp(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    return vceqq_f32(a, b);
#else
    vppc_vu32_t r = {{ a.v[0]==b.v[0]?~0u:0u, a.v[1]==b.v[1]?~0u:0u,
                       a.v[2]==b.v[2]?~0u:0u, a.v[3]==b.v[3]?~0u:0u }};
    return r;
#endif
}

VPPC_INLINE vppc_vu32_t vppc_vmx_cmpgtfp(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    return vcgtq_f32(a, b);
#else
    vppc_vu32_t r = {{ a.v[0]>b.v[0]?~0u:0u, a.v[1]>b.v[1]?~0u:0u,
                       a.v[2]>b.v[2]?~0u:0u, a.v[3]>b.v[3]?~0u:0u }};
    return r;
#endif
}

VPPC_INLINE vppc_vu32_t vppc_vmx_cmpgefp(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    return vcgeq_f32(a, b);
#else
    vppc_vu32_t r = {{ a.v[0]>=b.v[0]?~0u:0u, a.v[1]>=b.v[1]?~0u:0u,
                       a.v[2]>=b.v[2]?~0u:0u, a.v[3]>=b.v[3]?~0u:0u }};
    return r;
#endif
}

/* AltiVec vmrghw / vmrglw (merge high/low words: {a0, b0, a1, b1} / {a2, b2, a3, b3}). */
VPPC_INLINE vppc_vf32_t vppc_vmx_mrghw(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    float32x2x2_t z = vzip_f32(vget_low_f32(a), vget_low_f32(b));
    return vcombine_f32(z.val[0], z.val[1]);
#else
    return vppc_vmx_make_f32(a.v[0], b.v[0], a.v[1], b.v[1]);
#endif
}

VPPC_INLINE vppc_vf32_t vppc_vmx_mrglw(vppc_vf32_t a, vppc_vf32_t b) {
#if VPPC_ARM_NEON
    float32x2x2_t z = vzip_f32(vget_high_f32(a), vget_high_f32(b));
    return vcombine_f32(z.val[0], z.val[1]);
#else
    return vppc_vmx_make_f32(a.v[2], b.v[2], a.v[3], b.v[3]);
#endif
}

/* AltiVec vperm: 32-byte table lookup using low 5 bits of each index byte.
 * Maps to 2x hardware ARMv7 `vtbl.8` instructions! */
VPPC_INLINE vppc_vu8_t vppc_vmx_perm_bytes(vppc_vu8_t a, vppc_vu8_t b, vppc_vu8_t idx) {
#if VPPC_ARM_NEON
    uint8x8x4_t tbl;
    tbl.val[0] = vget_low_u8(a);
    tbl.val[1] = vget_high_u8(a);
    tbl.val[2] = vget_low_u8(b);
    tbl.val[3] = vget_high_u8(b);
    uint8x16_t masked = vandq_u8(idx, vdupq_n_u8(0x1Fu));
    uint8x8_t lo = vtbl4_u8(tbl, vget_low_u8(masked));
    uint8x8_t hi = vtbl4_u8(tbl, vget_high_u8(masked));
    return vcombine_u8(lo, hi);
#else
    vppc_vu8_t r;
    for (int i = 0; i < 16; ++i) {
        uint8_t k = idx.v[i] & 0x1Fu;
        r.v[i] = (k < 16u) ? a.v[k] : b.v[k - 16u];
    }
    return r;
#endif
}

#ifdef __cplusplus
}
#endif

#endif /* VITAPPC_VMX_H */
