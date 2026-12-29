/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_mtx.h"
#include "vitappc/vitappc_mem.h"
#include <string.h>

void vppc_mtx34_load_be(VppcMtx34 *dst, const void *be_src) {
    const uint8_t *s = (const uint8_t *)be_src;
#if VPPC_ARM_NEON
    for (int r = 0; r < 3; ++r) {
        float32x4_t row = vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(s + r * 16)));
        vst1q_f32(dst->m[r], row);
    }
#else
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 4; ++c) {
            dst->m[r][c] = vppc_bef32_load(s + (r * 4 + c) * 4);
        }
    }
#endif
}

void vppc_mtx34_store_be(void *be_dst, const VppcMtx34 *src) {
    uint8_t *d = (uint8_t *)be_dst;
#if VPPC_ARM_NEON
    for (int r = 0; r < 3; ++r) {
        uint8x16_t sw = vrev32q_u8(vreinterpretq_u8_f32(vld1q_f32(src->m[r])));
        vst1q_u8(d + r * 16, sw);
    }
#else
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 4; ++c) {
            vppc_bef32_store(d + (r * 4 + c) * 4, src->m[r][c]);
        }
    }
#endif
}

void vppc_mtx44_load_be(VppcMtx44 *dst, const void *be_src) {
    const uint8_t *s = (const uint8_t *)be_src;
#if VPPC_ARM_NEON
    for (int r = 0; r < 4; ++r) {
        float32x4_t row = vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(s + r * 16)));
        vst1q_f32(dst->m[r], row);
    }
#else
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            dst->m[r][c] = vppc_bef32_load(s + (r * 4 + c) * 4);
        }
    }
#endif
}

void vppc_mtx44_store_be(void *be_dst, const VppcMtx44 *src) {
    uint8_t *d = (uint8_t *)be_dst;
#if VPPC_ARM_NEON
    for (int r = 0; r < 4; ++r) {
        uint8x16_t sw = vrev32q_u8(vreinterpretq_u8_f32(vld1q_f32(src->m[r])));
        vst1q_u8(d + r * 16, sw);
    }
#else
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            vppc_bef32_store(d + (r * 4 + c) * 4, src->m[r][c]);
        }
    }
#endif
}

void vppc_mtx34_mul(VppcMtx34 *out, const VppcMtx34 *a, const VppcMtx34 *b) {
#if VPPC_ARM_NEON
    /* Keep all rows in NEON registers (no stack tmp copy, aliasing-safe, no {0,0,0,1} row load). */
    float32x4_t b0 = vld1q_f32(b->m[0]);
    float32x4_t b1 = vld1q_f32(b->m[1]);
    float32x4_t b2 = vld1q_f32(b->m[2]);

    float32x4_t a0 = vld1q_f32(a->m[0]);
    float32x4_t a1 = vld1q_f32(a->m[1]);
    float32x4_t a2 = vld1q_f32(a->m[2]);

    float32x4_t c0 = vmlaq_lane_f32(
        vmlaq_lane_f32(vmulq_lane_f32(b0, vget_low_f32(a0), 0), b1, vget_low_f32(a0), 1),
        b2, vget_high_f32(a0), 0);
    c0 = vsetq_lane_f32(vgetq_lane_f32(c0, 3) + vgetq_lane_f32(a0, 3), c0, 3);

    float32x4_t c1 = vmlaq_lane_f32(
        vmlaq_lane_f32(vmulq_lane_f32(b0, vget_low_f32(a1), 0), b1, vget_low_f32(a1), 1),
        b2, vget_high_f32(a1), 0);
    c1 = vsetq_lane_f32(vgetq_lane_f32(c1, 3) + vgetq_lane_f32(a1, 3), c1, 3);

    float32x4_t c2 = vmlaq_lane_f32(
        vmlaq_lane_f32(vmulq_lane_f32(b0, vget_low_f32(a2), 0), b1, vget_low_f32(a2), 1),
        b2, vget_high_f32(a2), 0);
    c2 = vsetq_lane_f32(vgetq_lane_f32(c2, 3) + vgetq_lane_f32(a2, 3), c2, 3);

    vst1q_f32(out->m[0], c0);
    vst1q_f32(out->m[1], c1);
    vst1q_f32(out->m[2], c2);
#else
    VppcMtx34 tmp;
    for (int r = 0; r < 3; ++r) {
        float a0 = a->m[r][0], a1 = a->m[r][1], a2 = a->m[r][2], a3 = a->m[r][3];
        tmp.m[r][0] = a0 * b->m[0][0] + a1 * b->m[1][0] + a2 * b->m[2][0];
        tmp.m[r][1] = a0 * b->m[0][1] + a1 * b->m[1][1] + a2 * b->m[2][1];
        tmp.m[r][2] = a0 * b->m[0][2] + a1 * b->m[1][2] + a2 * b->m[2][2];
        tmp.m[r][3] = a0 * b->m[0][3] + a1 * b->m[1][3] + a2 * b->m[2][3] + a3;
    }
    *out = tmp;
#endif
}

void vppc_mtx44_mul(VppcMtx44 *out, const VppcMtx44 *a, const VppcMtx44 *b) {
    VppcMtx44 tmp;
#if VPPC_ARM_NEON
    float32x4_t b0 = vld1q_f32(b->m[0]);
    float32x4_t b1 = vld1q_f32(b->m[1]);
    float32x4_t b2 = vld1q_f32(b->m[2]);
    float32x4_t b3 = vld1q_f32(b->m[3]);
    for (int r = 0; r < 4; ++r) {
        float32x4_t ar = vld1q_f32(a->m[r]);
        float32x2_t ar_lo = vget_low_f32(ar);
        float32x2_t ar_hi = vget_high_f32(ar);
        float32x4_t acc = vmulq_lane_f32(b0, ar_lo, 0);
        acc = vmlaq_lane_f32(acc, b1, ar_lo, 1);
        acc = vmlaq_lane_f32(acc, b2, ar_hi, 0);
        acc = vmlaq_lane_f32(acc, b3, ar_hi, 1);
        vst1q_f32(tmp.m[r], acc);
    }
#else
    for (int r = 0; r < 4; ++r) {
        float a0 = a->m[r][0], a1 = a->m[r][1], a2 = a->m[r][2], a3 = a->m[r][3];
        for (int c = 0; c < 4; ++c) {
            tmp.m[r][c] = a0 * b->m[0][c] + a1 * b->m[1][c] + a2 * b->m[2][c] + a3 * b->m[3][c];
        }
    }
#endif
    *out = tmp;
}

void vppc_mtx34_concat_be(void *be_out, const void *be_a, const void *be_b) {
#if VPPC_ARM_NEON
    static const float k_row3[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    const uint8_t *sa = (const uint8_t *)be_a;
    const uint8_t *sb = (const uint8_t *)be_b;
    uint8_t *dst = (uint8_t *)be_out;

    /* Load all rows into NEON registers first so be_out aliasing be_a/be_b is safe. */
    float32x4_t b0 = vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(sb + 0)));
    float32x4_t b1 = vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(sb + 16)));
    float32x4_t b2 = vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(sb + 32)));
    float32x4_t b3 = vld1q_f32(k_row3);

    float32x4_t a0 = vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(sa + 0)));
    float32x4_t a1 = vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(sa + 16)));
    float32x4_t a2 = vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(sa + 32)));

    float32x4_t c0 = vmlaq_lane_f32(
        vmlaq_lane_f32(
            vmlaq_lane_f32(vmulq_lane_f32(b0, vget_low_f32(a0), 0), b1, vget_low_f32(a0), 1),
            b2, vget_high_f32(a0), 0),
        b3, vget_high_f32(a0), 1);
    float32x4_t c1 = vmlaq_lane_f32(
        vmlaq_lane_f32(
            vmlaq_lane_f32(vmulq_lane_f32(b0, vget_low_f32(a1), 0), b1, vget_low_f32(a1), 1),
            b2, vget_high_f32(a1), 0),
        b3, vget_high_f32(a1), 1);
    float32x4_t c2 = vmlaq_lane_f32(
        vmlaq_lane_f32(
            vmlaq_lane_f32(vmulq_lane_f32(b0, vget_low_f32(a2), 0), b1, vget_low_f32(a2), 1),
            b2, vget_high_f32(a2), 0),
        b3, vget_high_f32(a2), 1);

    vst1q_u8(dst + 0,  vrev32q_u8(vreinterpretq_u8_f32(c0)));
    vst1q_u8(dst + 16, vrev32q_u8(vreinterpretq_u8_f32(c1)));
    vst1q_u8(dst + 32, vrev32q_u8(vreinterpretq_u8_f32(c2)));
#else
    VppcMtx34 a, b, c;
    vppc_mtx34_load_be(&a, be_a);
    vppc_mtx34_load_be(&b, be_b);
    vppc_mtx34_mul(&c, &a, &b);
    vppc_mtx34_store_be(be_out, &c);
#endif
}

void vppc_mtx34_transform_pos_batch(
    const VppcMtx34 *mtx,
    const void *src_pos, size_t src_stride,
    void *dst_pos, size_t dst_stride,
    size_t count
) {
    const uint8_t *sp = (const uint8_t *)src_pos;
    uint8_t *dp = (uint8_t *)dst_pos;
    size_t i = 0;

#if VPPC_ARM_NEON
    /* Contiguous float3 fast path: process 4 vertices in parallel via vld3q / vst3q! */
    if (src_stride == 12u && dst_stride == 12u) {
        float32x4_t m00 = vdupq_n_f32(mtx->m[0][0]), m01 = vdupq_n_f32(mtx->m[0][1]);
        float32x4_t m02 = vdupq_n_f32(mtx->m[0][2]), m03 = vdupq_n_f32(mtx->m[0][3]);
        float32x4_t m10 = vdupq_n_f32(mtx->m[1][0]), m11 = vdupq_n_f32(mtx->m[1][1]);
        float32x4_t m12 = vdupq_n_f32(mtx->m[1][2]), m13 = vdupq_n_f32(mtx->m[1][3]);
        float32x4_t m20 = vdupq_n_f32(mtx->m[2][0]), m21 = vdupq_n_f32(mtx->m[2][1]);
        float32x4_t m22 = vdupq_n_f32(mtx->m[2][2]), m23 = vdupq_n_f32(mtx->m[2][3]);

        if ((((uintptr_t)sp | (uintptr_t)dp) & 3u) == 0u) {
            for (; i + 4u <= count; i += 4u) {
                float32x4x3_t v = vld3q_f32((const float *)(const void *)(sp + i * 12u));
                float32x4x3_t o;
                o.val[0] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m03, m00, v.val[0]), m01, v.val[1]), m02, v.val[2]);
                o.val[1] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m13, m10, v.val[0]), m11, v.val[1]), m12, v.val[2]);
                o.val[2] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m23, m20, v.val[0]), m21, v.val[1]), m22, v.val[2]);
                vst3q_f32((float *)(void *)(dp + i * 12u), o);
            }
        } else {
            for (; i + 4u <= count; i += 4u) {
                float tmp_in[12], tmp_out[12];
                memcpy(tmp_in, sp + i * 12u, sizeof(tmp_in));
                float32x4x3_t v = vld3q_f32(tmp_in);
                float32x4x3_t o;
                o.val[0] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m03, m00, v.val[0]), m01, v.val[1]), m02, v.val[2]);
                o.val[1] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m13, m10, v.val[0]), m11, v.val[1]), m12, v.val[2]);
                o.val[2] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m23, m20, v.val[0]), m21, v.val[1]), m22, v.val[2]);
                vst3q_f32(tmp_out, o);
                memcpy(dp + i * 12u, tmp_out, sizeof(tmp_out));
            }
        }
    }

    float col0_a[4] = { mtx->m[0][0], mtx->m[1][0], mtx->m[2][0], 0.0f };
    float col1_a[4] = { mtx->m[0][1], mtx->m[1][1], mtx->m[2][1], 0.0f };
    float col2_a[4] = { mtx->m[0][2], mtx->m[1][2], mtx->m[2][2], 0.0f };
    float col3_a[4] = { mtx->m[0][3], mtx->m[1][3], mtx->m[2][3], 0.0f };
    float32x4_t col0 = vld1q_f32(col0_a);
    float32x4_t col1 = vld1q_f32(col1_a);
    float32x4_t col2 = vld1q_f32(col2_a);
    float32x4_t col3 = vld1q_f32(col3_a);

    for (; i < count; ++i) {
        float xyz[3];
        memcpy(xyz, sp + i * src_stride, sizeof(xyz));
        float32x4_t r = vmlaq_n_f32(col3, col0, xyz[0]);
        r = vmlaq_n_f32(r, col1, xyz[1]);
        r = vmlaq_n_f32(r, col2, xyz[2]);
        uint8_t *dst = dp + i * dst_stride;
        if (VPPC_LIKELY(((uintptr_t)dst & 3u) == 0u)) {
            float *df = (float *)(void *)dst;
            vst1_f32(df, vget_low_f32(r));
            vst1q_lane_f32(df + 2u, r, 2);
        } else {
            float out3[4];
            vst1q_f32(out3, r);
            memcpy(dst, out3, 12u);
        }
    }
#else
    for (; i < count; ++i) {
        float xyz[3];
        memcpy(xyz, sp + i * src_stride, sizeof(xyz));
        float out3[3];
        out3[0] = mtx->m[0][0] * xyz[0] + mtx->m[0][1] * xyz[1] + mtx->m[0][2] * xyz[2] + mtx->m[0][3];
        out3[1] = mtx->m[1][0] * xyz[0] + mtx->m[1][1] * xyz[1] + mtx->m[1][2] * xyz[2] + mtx->m[1][3];
        out3[2] = mtx->m[2][0] * xyz[0] + mtx->m[2][1] * xyz[1] + mtx->m[2][2] * xyz[2] + mtx->m[2][3];
        memcpy(dp + i * dst_stride, out3, sizeof(out3));
    }
#endif
}

void vppc_mtx34_transform_pos_be_batch(
    const VppcMtx34 *mtx,
    const void *be_src_pos, size_t src_stride,
    void *dst_pos, size_t dst_stride,
    size_t count
) {
    const uint8_t *sp = (const uint8_t *)be_src_pos;
    uint8_t *dp = (uint8_t *)dst_pos;
    size_t i = 0;
#if VPPC_ARM_NEON
    /* Contiguous BE float3 fast path: 4-wide vld3q_u32 + vrev32q_u8 + vmlaq_f32 + vst3q_f32. */
    if (src_stride == 12u && dst_stride == 12u) {
        float32x4_t m00 = vdupq_n_f32(mtx->m[0][0]), m01 = vdupq_n_f32(mtx->m[0][1]);
        float32x4_t m02 = vdupq_n_f32(mtx->m[0][2]), m03 = vdupq_n_f32(mtx->m[0][3]);
        float32x4_t m10 = vdupq_n_f32(mtx->m[1][0]), m11 = vdupq_n_f32(mtx->m[1][1]);
        float32x4_t m12 = vdupq_n_f32(mtx->m[1][2]), m13 = vdupq_n_f32(mtx->m[1][3]);
        float32x4_t m20 = vdupq_n_f32(mtx->m[2][0]), m21 = vdupq_n_f32(mtx->m[2][1]);
        float32x4_t m22 = vdupq_n_f32(mtx->m[2][2]), m23 = vdupq_n_f32(mtx->m[2][3]);

        if ((((uintptr_t)sp | (uintptr_t)dp) & 3u) == 0u) {
            for (; i + 4u <= count; i += 4u) {
                uint32x4x3_t raw = vld3q_u32((const uint32_t *)(const void *)(sp + i * 12u));
                float32x4_t vx = vreinterpretq_f32_u8(vrev32q_u8(vreinterpretq_u8_u32(raw.val[0])));
                float32x4_t vy = vreinterpretq_f32_u8(vrev32q_u8(vreinterpretq_u8_u32(raw.val[1])));
                float32x4_t vz = vreinterpretq_f32_u8(vrev32q_u8(vreinterpretq_u8_u32(raw.val[2])));
                float32x4x3_t o;
                o.val[0] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m03, m00, vx), m01, vy), m02, vz);
                o.val[1] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m13, m10, vx), m11, vy), m12, vz);
                o.val[2] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m23, m20, vx), m21, vy), m22, vz);
                vst3q_f32((float *)(void *)(dp + i * 12u), o);
            }
        } else {
            for (; i + 4u <= count; i += 4u) {
                uint32_t tmp_in[12];
                float tmp_out[12];
                memcpy(tmp_in, sp + i * 12u, sizeof(tmp_in));
                uint32x4x3_t raw = vld3q_u32(tmp_in);
                float32x4_t vx = vreinterpretq_f32_u8(vrev32q_u8(vreinterpretq_u8_u32(raw.val[0])));
                float32x4_t vy = vreinterpretq_f32_u8(vrev32q_u8(vreinterpretq_u8_u32(raw.val[1])));
                float32x4_t vz = vreinterpretq_f32_u8(vrev32q_u8(vreinterpretq_u8_u32(raw.val[2])));
                float32x4x3_t o;
                o.val[0] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m03, m00, vx), m01, vy), m02, vz);
                o.val[1] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m13, m10, vx), m11, vy), m12, vz);
                o.val[2] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m23, m20, vx), m21, vy), m22, vz);
                vst3q_f32(tmp_out, o);
                memcpy(dp + i * 12u, tmp_out, sizeof(tmp_out));
            }
        }
    }

    float col0_a[4] = { mtx->m[0][0], mtx->m[1][0], mtx->m[2][0], 0.0f };
    float col1_a[4] = { mtx->m[0][1], mtx->m[1][1], mtx->m[2][1], 0.0f };
    float col2_a[4] = { mtx->m[0][2], mtx->m[1][2], mtx->m[2][2], 0.0f };
    float col3_a[4] = { mtx->m[0][3], mtx->m[1][3], mtx->m[2][3], 0.0f };
    float32x4_t col0 = vld1q_f32(col0_a);
    float32x4_t col1 = vld1q_f32(col1_a);
    float32x4_t col2 = vld1q_f32(col2_a);
    float32x4_t col3 = vld1q_f32(col3_a);

    for (; i < count; ++i) {
        const uint8_t *p = sp + i * src_stride;
        float x = vppc_bef32_load(p);
        float y = vppc_bef32_load(p + 4);
        float z = vppc_bef32_load(p + 8);
        float32x4_t r = vmlaq_n_f32(col3, col0, x);
        r = vmlaq_n_f32(r, col1, y);
        r = vmlaq_n_f32(r, col2, z);
        uint8_t *dst = dp + i * dst_stride;
        if (VPPC_LIKELY(((uintptr_t)dst & 3u) == 0u)) {
            float *df = (float *)(void *)dst;
            vst1_f32(df, vget_low_f32(r));
            vst1q_lane_f32(df + 2u, r, 2);
        } else {
            float out4[4];
            vst1q_f32(out4, r);
            memcpy(dst, out4, 12u);
        }
    }
#else
    for (; i < count; ++i) {
        const uint8_t *p = sp + i * src_stride;
        float x = vppc_bef32_load(p);
        float y = vppc_bef32_load(p + 4);
        float z = vppc_bef32_load(p + 8);
        float out3[3];
        out3[0] = mtx->m[0][0] * x + mtx->m[0][1] * y + mtx->m[0][2] * z + mtx->m[0][3];
        out3[1] = mtx->m[1][0] * x + mtx->m[1][1] * y + mtx->m[1][2] * z + mtx->m[1][3];
        out3[2] = mtx->m[2][0] * x + mtx->m[2][1] * y + mtx->m[2][2] * z + mtx->m[2][3];
        memcpy(dp + i * dst_stride, out3, sizeof(out3));
    }
#endif
}

void vppc_mtx34_skin_indexed_batch(
    const VppcMtx34 *palette, uint32_t palette_count,
    const uint8_t *mtx_indices,
    const float *src_pos3, const float *src_nrm3,
    float *dst_pos3, float *dst_nrm3,
    size_t count
) {
    if (!palette || palette_count == 0u || !mtx_indices || !src_pos3 || !dst_pos3) return;
    int do_nrm = (src_nrm3 != NULL && dst_nrm3 != NULL);

#if VPPC_ARM_NEON
    uint32_t cached_idx = UINT32_MAX;
    float32x4_t r0 = vdupq_n_f32(0.0f), r1 = r0, r2 = r0;
    float32x4_t col0 = r0, col1 = r0, col2 = r0, col3 = r0;
    const float32x4_t zero = vdupq_n_f32(0.0f);

    size_t i = 0;
    while (i < count) {
        uint32_t idx = mtx_indices[i];
        if (VPPC_UNLIKELY(idx >= palette_count)) idx = 0u;

        if (idx != cached_idx) {
            cached_idx = idx;
            const VppcMtx34 *m = &palette[idx];
            r0 = vld1q_f32(m->m[0]);
            r1 = vld1q_f32(m->m[1]);
            r2 = vld1q_f32(m->m[2]);
            float32x4x2_t t01 = vtrnq_f32(r0, r1);
            float32x4x2_t t23 = vtrnq_f32(r2, zero);
            col0 = vcombine_f32(vget_low_f32(t01.val[0]), vget_low_f32(t23.val[0]));
            col1 = vcombine_f32(vget_low_f32(t01.val[1]), vget_low_f32(t23.val[1]));
            col2 = vcombine_f32(vget_high_f32(t01.val[0]), vget_high_f32(t23.val[0]));
            col3 = vcombine_f32(vget_high_f32(t01.val[1]), vget_high_f32(t23.val[1]));
        }

        /* 4-wide NEON fast path whenever 4 consecutive vertices share the same bone matrix
         * (single 32-bit word compare replaces 3 byte loads + 3 clamps + 3 branches). */
        if (i + 4u <= count) {
            uint32_t w4;
            memcpy(&w4, mtx_indices + i, sizeof(w4));
            if (w4 == (uint32_t)mtx_indices[i] * 0x01010101u) {
                float32x2_t r0_lo = vget_low_f32(r0), r0_hi = vget_high_f32(r0);
                float32x2_t r1_lo = vget_low_f32(r1), r1_hi = vget_high_f32(r1);
                float32x2_t r2_lo = vget_low_f32(r2), r2_hi = vget_high_f32(r2);

                float32x4x3_t vp = vld3q_f32(src_pos3 + i * 3u);
                float32x4x3_t op;
                op.val[0] = vmlaq_lane_f32(vmlaq_lane_f32(vmlaq_lane_f32(vdupq_lane_f32(r0_hi, 1), vp.val[0], r0_lo, 0), vp.val[1], r0_lo, 1), vp.val[2], r0_hi, 0);
                op.val[1] = vmlaq_lane_f32(vmlaq_lane_f32(vmlaq_lane_f32(vdupq_lane_f32(r1_hi, 1), vp.val[0], r1_lo, 0), vp.val[1], r1_lo, 1), vp.val[2], r1_hi, 0);
                op.val[2] = vmlaq_lane_f32(vmlaq_lane_f32(vmlaq_lane_f32(vdupq_lane_f32(r2_hi, 1), vp.val[0], r2_lo, 0), vp.val[1], r2_lo, 1), vp.val[2], r2_hi, 0);
                vst3q_f32(dst_pos3 + i * 3u, op);

                if (do_nrm) {
                    float32x4x3_t vn = vld3q_f32(src_nrm3 + i * 3u);
                    float32x4x3_t on;
                    on.val[0] = vmlaq_lane_f32(vmlaq_lane_f32(vmulq_lane_f32(vn.val[0], r0_lo, 0), vn.val[1], r0_lo, 1), vn.val[2], r0_hi, 0);
                    on.val[1] = vmlaq_lane_f32(vmlaq_lane_f32(vmulq_lane_f32(vn.val[0], r1_lo, 0), vn.val[1], r1_lo, 1), vn.val[2], r1_hi, 0);
                    on.val[2] = vmlaq_lane_f32(vmlaq_lane_f32(vmulq_lane_f32(vn.val[0], r2_lo, 0), vn.val[1], r2_lo, 1), vn.val[2], r2_hi, 0);
                    vst3q_f32(dst_nrm3 + i * 3u, on);
                }
                i += 4u;
                continue;
            }
        }

        const float *p = src_pos3 + i * 3u;
        float32x4_t rp = vmlaq_n_f32(col3, col0, p[0]);
        rp = vmlaq_n_f32(rp, col1, p[1]);
        rp = vmlaq_n_f32(rp, col2, p[2]);
        float *dp_i = dst_pos3 + i * 3u;
        vst1_f32(dp_i, vget_low_f32(rp));
        vst1q_lane_f32(dp_i + 2u, rp, 2);

        if (do_nrm) {
            const float *n = src_nrm3 + i * 3u;
            float32x4_t rn = vmulq_n_f32(col0, n[0]);
            rn = vmlaq_n_f32(rn, col1, n[1]);
            rn = vmlaq_n_f32(rn, col2, n[2]);
            float *dn_i = dst_nrm3 + i * 3u;
            vst1_f32(dn_i, vget_low_f32(rn));
            vst1q_lane_f32(dn_i + 2u, rn, 2);
        }
        ++i;
    }
#else
    for (size_t i = 0; i < count; ++i) {
        uint32_t idx = mtx_indices[i];
        if (VPPC_UNLIKELY(idx >= palette_count)) idx = 0u;
        const VppcMtx34 *m = &palette[idx];
        const float *p = src_pos3 + i * 3u;
        float *op = dst_pos3 + i * 3u;

        float px = p[0], py = p[1], pz = p[2];
        op[0] = m->m[0][0] * px + m->m[0][1] * py + m->m[0][2] * pz + m->m[0][3];
        op[1] = m->m[1][0] * px + m->m[1][1] * py + m->m[1][2] * pz + m->m[1][3];
        op[2] = m->m[2][0] * px + m->m[2][1] * py + m->m[2][2] * pz + m->m[2][3];

        if (do_nrm) {
            const float *n = src_nrm3 + i * 3u;
            float *on = dst_nrm3 + i * 3u;
            float nx = n[0], ny = n[1], nz = n[2];
            on[0] = m->m[0][0] * nx + m->m[0][1] * ny + m->m[0][2] * nz;
            on[1] = m->m[1][0] * nx + m->m[1][1] * ny + m->m[1][2] * nz;
            on[2] = m->m[2][0] * nx + m->m[2][1] * ny + m->m[2][2] * nz;
        }
    }
#endif
}
