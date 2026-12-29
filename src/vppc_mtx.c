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
    VppcMtx34 tmp;
#if VPPC_ARM_NEON
    float32x4_t b0 = vld1q_f32(b->m[0]);
    float32x4_t b1 = vld1q_f32(b->m[1]);
    float32x4_t b2 = vld1q_f32(b->m[2]);
    for (int r = 0; r < 3; ++r) {
        float32x4_t acc = vmulq_n_f32(b0, a->m[r][0]);
        acc = vmlaq_n_f32(acc, b1, a->m[r][1]);
        acc = vmlaq_n_f32(acc, b2, a->m[r][2]);
        acc = vsetq_lane_f32(vgetq_lane_f32(acc, 3) + a->m[r][3], acc, 3);
        vst1q_f32(tmp.m[r], acc);
    }
#else
    for (int r = 0; r < 3; ++r) {
        float a0 = a->m[r][0], a1 = a->m[r][1], a2 = a->m[r][2], a3 = a->m[r][3];
        tmp.m[r][0] = a0 * b->m[0][0] + a1 * b->m[1][0] + a2 * b->m[2][0];
        tmp.m[r][1] = a0 * b->m[0][1] + a1 * b->m[1][1] + a2 * b->m[2][1];
        tmp.m[r][2] = a0 * b->m[0][2] + a1 * b->m[1][2] + a2 * b->m[2][2];
        tmp.m[r][3] = a0 * b->m[0][3] + a1 * b->m[1][3] + a2 * b->m[2][3] + a3;
    }
#endif
    *out = tmp;
}

void vppc_mtx44_mul(VppcMtx44 *out, const VppcMtx44 *a, const VppcMtx44 *b) {
    VppcMtx44 tmp;
#if VPPC_ARM_NEON
    float32x4_t b0 = vld1q_f32(b->m[0]);
    float32x4_t b1 = vld1q_f32(b->m[1]);
    float32x4_t b2 = vld1q_f32(b->m[2]);
    float32x4_t b3 = vld1q_f32(b->m[3]);
    for (int r = 0; r < 4; ++r) {
        float32x4_t acc = vmulq_n_f32(b0, a->m[r][0]);
        acc = vmlaq_n_f32(acc, b1, a->m[r][1]);
        acc = vmlaq_n_f32(acc, b2, a->m[r][2]);
        acc = vmlaq_n_f32(acc, b3, a->m[r][3]);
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
    VppcMtx34 a, b, c;
    vppc_mtx34_load_be(&a, be_a);
    vppc_mtx34_load_be(&b, be_b);
    vppc_mtx34_mul(&c, &a, &b);
    vppc_mtx34_store_be(be_out, &c);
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

        for (; i + 4u <= count; i += 4u) {
            float32x4x3_t v = vld3q_f32((const float *)(sp + i * 12u));
            float32x4x3_t o;
            o.val[0] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m03, m00, v.val[0]), m01, v.val[1]), m02, v.val[2]);
            o.val[1] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m13, m10, v.val[0]), m11, v.val[1]), m12, v.val[2]);
            o.val[2] = vmlaq_f32(vmlaq_f32(vmlaq_f32(m23, m20, v.val[0]), m21, v.val[1]), m22, v.val[2]);
            vst3q_f32((float *)(dp + i * 12u), o);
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
        float out3[4];
        vst1q_f32(out3, r);
        memcpy(dp + i * dst_stride, out3, 12u);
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
#if VPPC_ARM_NEON
    float col0_a[4] = { mtx->m[0][0], mtx->m[1][0], mtx->m[2][0], 0.0f };
    float col1_a[4] = { mtx->m[0][1], mtx->m[1][1], mtx->m[2][1], 0.0f };
    float col2_a[4] = { mtx->m[0][2], mtx->m[1][2], mtx->m[2][2], 0.0f };
    float col3_a[4] = { mtx->m[0][3], mtx->m[1][3], mtx->m[2][3], 0.0f };
    float32x4_t col0 = vld1q_f32(col0_a);
    float32x4_t col1 = vld1q_f32(col1_a);
    float32x4_t col2 = vld1q_f32(col2_a);
    float32x4_t col3 = vld1q_f32(col3_a);

    for (size_t i = 0; i < count; ++i) {
        const uint8_t *p = sp + i * src_stride;
        float x = vppc_bef32_load(p);
        float y = vppc_bef32_load(p + 4);
        float z = vppc_bef32_load(p + 8);
        float32x4_t r = vmlaq_n_f32(col3, col0, x);
        r = vmlaq_n_f32(r, col1, y);
        r = vmlaq_n_f32(r, col2, z);
        float out4[4];
        vst1q_f32(out4, r);
        memcpy(dp + i * dst_stride, out4, 12u);
    }
#else
    for (size_t i = 0; i < count; ++i) {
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

    for (size_t i = 0; i < count; ++i) {
        uint32_t idx = mtx_indices[i];
        if (VPPC_UNLIKELY(idx >= palette_count)) idx = 0u;
        const VppcMtx34 *m = &palette[idx];
        const float *p = src_pos3 + i * 3u;
        float *op = dst_pos3 + i * 3u;

        op[0] = m->m[0][0] * p[0] + m->m[0][1] * p[1] + m->m[0][2] * p[2] + m->m[0][3];
        op[1] = m->m[1][0] * p[0] + m->m[1][1] * p[1] + m->m[1][2] * p[2] + m->m[1][3];
        op[2] = m->m[2][0] * p[0] + m->m[2][1] * p[1] + m->m[2][2] * p[2] + m->m[2][3];

        if (do_nrm) {
            const float *n = src_nrm3 + i * 3u;
            float *on = dst_nrm3 + i * 3u;
            on[0] = m->m[0][0] * n[0] + m->m[0][1] * n[1] + m->m[0][2] * n[2];
            on[1] = m->m[1][0] * n[0] + m->m[1][1] * n[1] + m->m[1][2] * n[2];
            on[2] = m->m[2][0] * n[0] + m->m[2][1] * n[1] + m->m[2][2] * n[2];
        }
    }
}
