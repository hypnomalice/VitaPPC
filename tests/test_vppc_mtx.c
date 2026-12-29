/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_mtx.h"
#include "vitappc/vitappc_mem.h"
#include "vppc_test.h"
#include <math.h>
#include <stdio.h>

static int nearf(float a, float b) {
    return fabsf(a - b) < 1e-4f;
}

int main(void) {
    /* 1. 3x4 affine matrix multiply & aliasing safety */
    VppcMtx34 t = {{
        { 1.0f, 0.0f, 0.0f, 10.0f },
        { 0.0f, 1.0f, 0.0f, 20.0f },
        { 0.0f, 0.0f, 1.0f, 30.0f }
    }};
    VppcMtx34 s = {{
        { 2.0f, 0.0f, 0.0f, 1.0f },
        { 0.0f, 3.0f, 0.0f, 2.0f },
        { 0.0f, 0.0f, 4.0f, 3.0f }
    }};
    VppcMtx34 c;
    vppc_mtx34_mul(&c, &t, &s);
    VPPC_CHECK(nearf(c.m[0][0], 2.0f) && nearf(c.m[0][3], 11.0f));
    VPPC_CHECK(nearf(c.m[1][1], 3.0f) && nearf(c.m[1][3], 22.0f));
    VPPC_CHECK(nearf(c.m[2][2], 4.0f) && nearf(c.m[2][3], 33.0f));

    /* In-place aliasing: t = t * s */
    VppcMtx34 t_alias = t;
    vppc_mtx34_mul(&t_alias, &t_alias, &s);
    for (int r = 0; r < 3; ++r)
        for (int k = 0; k < 4; ++k)
            VPPC_CHECK(nearf(t_alias.m[r][k], c.m[r][k]));

    /* 2. Direct big-endian PSMTXConcat */
    uint8_t be_a[48], be_b[48], be_out[48];
    vppc_mtx34_store_be(be_a, &t);
    vppc_mtx34_store_be(be_b, &s);
    vppc_mtx34_concat_be(be_out, be_a, be_b);
    VppcMtx34 c_from_be;
    vppc_mtx34_load_be(&c_from_be, be_out);
    for (int r = 0; r < 3; ++r)
        for (int k = 0; k < 4; ++k)
            VPPC_CHECK(nearf(c_from_be.m[r][k], c.m[r][k]));

    /* 3. 4x4 matrix multiply */
    VppcMtx44 m4a = {{
        { 1, 2, 0, 1 },
        { 0, 1, 1, 2 },
        { 2, 0, 1, 3 },
        { 0, 0, 0, 1 }
    }};
    VppcMtx44 m4b = {{
        { 2, 0, 1, 0 },
        { 1, 3, 0, 1 },
        { 0, 1, 2, 2 },
        { 1, 0, 0, 1 }
    }};
    VppcMtx44 m4c;
    vppc_mtx44_mul(&m4c, &m4a, &m4b);
    VPPC_CHECK(nearf(m4c.m[0][0], 5.0f) && nearf(m4c.m[0][1], 6.0f) && nearf(m4c.m[0][2], 1.0f) && nearf(m4c.m[0][3], 3.0f));
    VPPC_CHECK(nearf(m4c.m[1][0], 3.0f) && nearf(m4c.m[1][1], 4.0f) && nearf(m4c.m[1][2], 2.0f) && nearf(m4c.m[1][3], 5.0f));

    /* 4. Contiguous float3 batch transform (tests 4-wide NEON + tail = 7 verts) */
    float in_v[7][3], out_v[7][3];
    for (int i = 0; i < 7; ++i) {
        in_v[i][0] = (float)(i + 1);
        in_v[i][1] = (float)(i * 2);
        in_v[i][2] = (float)(-i);
    }
    vppc_mtx34_transform_pos_batch(&c, in_v, 12u, out_v, 12u, 7u);
    for (int i = 0; i < 7; ++i) {
        VPPC_CHECK(nearf(out_v[i][0], 2.0f * in_v[i][0] + 11.0f));
        VPPC_CHECK(nearf(out_v[i][1], 3.0f * in_v[i][1] + 22.0f));
        VPPC_CHECK(nearf(out_v[i][2], 4.0f * in_v[i][2] + 33.0f));
    }

    /* 5. Big-endian vertex batch transform */
    uint8_t be_verts[3][12];
    for (int i = 0; i < 3; ++i) {
        vppc_bef32_store(be_verts[i] + 0, in_v[i][0]);
        vppc_bef32_store(be_verts[i] + 4, in_v[i][1]);
        vppc_bef32_store(be_verts[i] + 8, in_v[i][2]);
    }
    float out_be[3][3];
    vppc_mtx34_transform_pos_be_batch(&c, be_verts, 12u, out_be, 12u, 3u);
    for (int i = 0; i < 3; ++i) {
        VPPC_CHECK(nearf(out_be[i][0], out_v[i][0]));
        VPPC_CHECK(nearf(out_be[i][1], out_v[i][1]));
        VPPC_CHECK(nearf(out_be[i][2], out_v[i][2]));
    }

    /* 6. Indexed matrix-palette skinning */
    VppcMtx34 pal[2] = { t, s };
    uint8_t idx[2] = { 0, 1 };
    float sp[6] = { 1, 2, 3,  1, 2, 3 };
    float sn[6] = { 1, 0, 0,  0, 1, 0 };
    float dp[6], dn[6];
    vppc_mtx34_skin_indexed_batch(pal, 2, idx, sp, sn, dp, dn, 2);
    VPPC_CHECK(nearf(dp[0], 11.0f) && nearf(dp[1], 22.0f) && nearf(dp[2], 33.0f));
    VPPC_CHECK(nearf(dp[3], 3.0f)  && nearf(dp[4], 8.0f)  && nearf(dp[5], 15.0f));
    VPPC_CHECK(nearf(dn[0], 1.0f)  && nearf(dn[4], 3.0f));

    printf("[PASS] test_vppc_mtx\n");
    return 0;
}
