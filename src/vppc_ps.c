/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_ps.h"

vppc_ps_t vppc_psq_load_slow(const void *be_ptr, uint32_t gqr, int w) {
    uint32_t ld_type = (gqr >> 16) & 7u;
    int32_t ld_scale = (int32_t)((gqr >> 24) & 0x3Fu);
    if (ld_scale >= 32) ld_scale -= 64;
    float inv_scale = vppc_gqr_pow2(-ld_scale);
    const uint8_t *p = (const uint8_t *)be_ptr;
    size_t step = vppc_gqr_elem_size(ld_type);
    float e0 = vppc_gqr_dequant_elem(p, ld_type, inv_scale);
    float e1 = w ? 1.0f : vppc_gqr_dequant_elem(p + step, ld_type, inv_scale);
    return vppc_ps_make(e0, e1);
}

void vppc_psq_store_slow(void *be_ptr, vppc_ps_t v, uint32_t gqr, int w) {
    uint32_t st_type = gqr & 7u;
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
