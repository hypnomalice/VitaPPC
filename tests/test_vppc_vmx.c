/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_vmx.h"
#include "vppc_test.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static void extract_f4(vppc_vf32_t v, float out[4]) {
    uint8_t be[16];
    vppc_vmx_store_be_f32(be, v);
    for (int i = 0; i < 4; ++i) out[i] = vppc_bef32_load(be + i * 4);
}

int main(void) {
    /* 1. Big-endian vector load/store + vmaddfp + vnmsubfp */
    uint8_t raw_a[16], raw_b[16], raw_c[16];
    float fa[4] = { 1.0f, 2.0f, 3.0f, 4.0f };
    float fb[4] = { 2.0f, 3.0f, 4.0f, 5.0f };
    float fc[4] = { 10.0f, 20.0f, 30.0f, 40.0f };
    for (int i = 0; i < 4; ++i) {
        vppc_bef32_store(raw_a + i * 4, fa[i]);
        vppc_bef32_store(raw_b + i * 4, fb[i]);
        vppc_bef32_store(raw_c + i * 4, fc[i]);
    }

    vppc_vf32_t va = vppc_vmx_load_be_f32(raw_a);
    vppc_vf32_t vb = vppc_vmx_load_be_f32(raw_b);
    vppc_vf32_t vc = vppc_vmx_load_be_f32(raw_c);

    float out[4];
    extract_f4(vppc_vmx_maddfp(va, vb, vc), out);
    VPPC_CHECK(out[0] == 12.0f && out[1] == 26.0f && out[2] == 42.0f && out[3] == 60.0f);

    extract_f4(vppc_vmx_nmsubfp(va, vb, vc), out);
    VPPC_CHECK(out[0] == 8.0f && out[1] == 14.0f && out[2] == 18.0f && out[3] == 20.0f);

    /* 2. dot3fp and dot4fp (including NaN in lane 3 ignored by dot3fp) */
    extract_f4(vppc_vmx_dot3fp(va, vb), out);
    /* 1*2 + 2*3 + 3*4 = 20 */
    for (int i = 0; i < 4; ++i) VPPC_CHECK(fabsf(out[i] - 20.0f) < 1e-5f);

    vppc_vf32_t va_nan3 = vppc_vmx_make_f32(1.0f, 2.0f, 3.0f, NAN);
    vppc_vf32_t vb_inf3 = vppc_vmx_make_f32(2.0f, 3.0f, 4.0f, INFINITY);
    extract_f4(vppc_vmx_dot3fp(va_nan3, vb_inf3), out);
    for (int i = 0; i < 4; ++i) VPPC_CHECK(fabsf(out[i] - 20.0f) < 1e-5f);

    extract_f4(vppc_vmx_dot4fp(va, vb), out);
    /* 20 + 4*5 = 40 */
    for (int i = 0; i < 4; ++i) VPPC_CHECK(fabsf(out[i] - 40.0f) < 1e-5f);

    /* 2b. maxfp / minfp NaN propagation matches NEON/AltiVec */
    vppc_vf32_t vm_a = vppc_vmx_make_f32(NAN, 5.0f, -1.0f, 2.0f);
    vppc_vf32_t vm_b = vppc_vmx_make_f32(3.0f, NAN, 4.0f, -2.0f);
    extract_f4(vppc_vmx_maxfp(vm_a, vm_b), out);
    VPPC_CHECK(isnan(out[0]) && isnan(out[1]) && out[2] == 4.0f && out[3] == 2.0f);
    extract_f4(vppc_vmx_minfp(vm_a, vm_b), out);
    VPPC_CHECK(isnan(out[0]) && isnan(out[1]) && out[2] == -1.0f && out[3] == -2.0f);

    /* 3. vcmpgtfp + vsel */
    vppc_vu32_t gt = vppc_vmx_cmpgtfp(vb, vppc_vmx_splat_f32(3.5f)); /* {0, 0, ~0, ~0} */
    extract_f4(vppc_vmx_sel_f32(va, vc, gt), out);
    VPPC_CHECK(out[0] == 1.0f && out[1] == 2.0f && out[2] == 30.0f && out[3] == 40.0f);

    /* 4. vmrghw / vmrglw */
    extract_f4(vppc_vmx_mrghw(va, vb), out);
    VPPC_CHECK(out[0] == 1.0f && out[1] == 2.0f && out[2] == 2.0f && out[3] == 3.0f);
    extract_f4(vppc_vmx_mrglw(va, vb), out);
    VPPC_CHECK(out[0] == 3.0f && out[1] == 4.0f && out[2] == 4.0f && out[3] == 5.0f);

    /* 5. AltiVec vperm (32-byte lookup, top 3 bits ignored) */
    uint8_t ba[16], bb[16], idx[16], res[16];
    for (int i = 0; i < 16; ++i) {
        ba[i] = (uint8_t)(0xA0u + i);
        bb[i] = (uint8_t)(0xB0u + i);
        idx[i] = (uint8_t)((31 - i) | 0xE0u); /* reverse across b..a with upper junk bits */
    }
    vppc_vu8_t pr = vppc_vmx_perm_bytes(vppc_vmx_load_bytes(ba),
                                        vppc_vmx_load_bytes(bb),
                                        vppc_vmx_load_bytes(idx));
    vppc_vmx_store_bytes(res, pr);
    for (int i = 0; i < 16; ++i) {
        VPPC_CHECK(res[i] == (uint8_t)(0xBFu - i));
    }

    printf("[PASS] test_vppc_vmx\n");
    return 0;
}
