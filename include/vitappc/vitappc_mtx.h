/* SPDX-License-Identifier: MIT */
#ifndef VITAPPC_MTX_H
#define VITAPPC_MTX_H

/* NEON-accelerated 3x4 / 4x4 matrix & batched vertex transform/skinning kernels
 * for PowerPC GameCube/Wii/PS3 static recompilations (row-major 3x4 & 4x4). */

#include "vitappc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Row-major 3x4 affine matrix (matches Dolphin/Revolution Mtx[3][4]). */
typedef struct VppcMtx34 {
    float m[3][4];
} VppcMtx34;

/* Row-major 4x4 matrix (matches Dolphin Mtx44[4][4]). */
typedef struct VppcMtx44 {
    float m[4][4];
} VppcMtx44;

/* Load/store big-endian guest 3x4 and 4x4 matrices directly via NEON vrev32. */
void vppc_mtx34_load_be(VppcMtx34 *dst, const void *be_src);
void vppc_mtx34_store_be(void *be_dst, const VppcMtx34 *src);
void vppc_mtx44_load_be(VppcMtx44 *dst, const void *be_src);
void vppc_mtx44_store_be(void *be_dst, const VppcMtx44 *src);

/* C = A * B (safe when out aliases a or b). */
void vppc_mtx34_mul(VppcMtx34 *out, const VppcMtx34 *a, const VppcMtx34 *b);
void vppc_mtx44_mul(VppcMtx44 *out, const VppcMtx44 *a, const VppcMtx44 *b);

/* Direct guest big-endian PSMTXConcat replacement: *be_out = *be_a * *be_b. */
void vppc_mtx34_concat_be(void *be_out, const void *be_a, const void *be_b);

/* Transform N float3 positions by a 3x4 matrix (supports arbitrary byte strides). */
void vppc_mtx34_transform_pos_batch(
    const VppcMtx34 *mtx,
    const void *src_pos, size_t src_stride,
    void *dst_pos, size_t dst_stride,
    size_t count
);

/* Transform N big-endian float3 positions straight from guest RAM to host little-endian float3. */
void vppc_mtx34_transform_pos_be_batch(
    const VppcMtx34 *mtx,
    const void *be_src_pos, size_t src_stride,
    void *dst_pos, size_t dst_stride,
    size_t count
);

/* Indexed matrix-palette skinning for dynamic/skinned models (1 matrix index per vertex).
 * Directly accelerates GX multi-matrix dynamic geometry fallbacks on Cortex-A9. */
void vppc_mtx34_skin_indexed_batch(
    const VppcMtx34 *palette, uint32_t palette_count,
    const uint8_t *mtx_indices,
    const float *src_pos3, const float *src_nrm3,
    float *dst_pos3, float *dst_nrm3,
    size_t count
);

#ifdef __cplusplus
}
#endif

#endif /* VITAPPC_MTX_H */
