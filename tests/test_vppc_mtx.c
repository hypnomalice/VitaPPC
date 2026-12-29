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

    /* 5. Big-endian vertex batch transform (7 verts -> tests 4-wide NEON + tail) */
    uint8_t be_verts[7][12];
    for (int i = 0; i < 7; ++i) {
        vppc_bef32_store(be_verts[i] + 0, in_v[i][0]);
        vppc_bef32_store(be_verts[i] + 4, in_v[i][1]);
        vppc_bef32_store(be_verts[i] + 8, in_v[i][2]);
    }
    float out_be[7][3];
    vppc_mtx34_transform_pos_be_batch(&c, be_verts, 12u, out_be, 12u, 7u);
    for (int i = 0; i < 7; ++i) {
        VPPC_CHECK(nearf(out_be[i][0], out_v[i][0]));
        VPPC_CHECK(nearf(out_be[i][1], out_v[i][1]));
        VPPC_CHECK(nearf(out_be[i][2], out_v[i][2]));
    }

    /* 6. Indexed matrix-palette skinning (mixed singletons + 4-wide same-bone runs + out-of-range idx) */
    VppcMtx34 pal[3] = { t, s, c };
    uint8_t idx[11] = { 0, 1, 2, 2, 2, 2, 1, 1, 1, 1, 99 /* clamps to 0 */ };
    float sp[33], sn[33], dp[33], dn[33];
    for (int i = 0; i < 11; ++i) {
        sp[i * 3 + 0] = (float)(i + 1);
        sp[i * 3 + 1] = (float)(i * 2 - 3);
        sp[i * 3 + 2] = (float)(-i + 0.5f);
        sn[i * 3 + 0] = (i % 3 == 0) ? 1.0f : 0.25f;
        sn[i * 3 + 1] = (i % 3 == 1) ? 1.0f : -0.5f;
        sn[i * 3 + 2] = (i % 3 == 2) ? 1.0f : 0.75f;
    }
    vppc_mtx34_skin_indexed_batch(pal, 3u, idx, sp, sn, dp, dn, 11u);
    for (int i = 0; i < 11; ++i) {
        uint32_t m_idx = (idx[i] < 3u) ? idx[i] : 0u;
        const VppcMtx34 *m = &pal[m_idx];
        float px = sp[i * 3 + 0], py = sp[i * 3 + 1], pz = sp[i * 3 + 2];
        float nx = sn[i * 3 + 0], ny = sn[i * 3 + 1], nz = sn[i * 3 + 2];
        VPPC_CHECK(nearf(dp[i * 3 + 0], m->m[0][0] * px + m->m[0][1] * py + m->m[0][2] * pz + m->m[0][3]));
        VPPC_CHECK(nearf(dp[i * 3 + 1], m->m[1][0] * px + m->m[1][1] * py + m->m[1][2] * pz + m->m[1][3]));
        VPPC_CHECK(nearf(dp[i * 3 + 2], m->m[2][0] * px + m->m[2][1] * py + m->m[2][2] * pz + m->m[2][3]));
        VPPC_CHECK(nearf(dn[i * 3 + 0], m->m[0][0] * nx + m->m[0][1] * ny + m->m[0][2] * nz));
        VPPC_CHECK(nearf(dn[i * 3 + 1], m->m[1][0] * nx + m->m[1][1] * ny + m->m[1][2] * nz));
        VPPC_CHECK(nearf(dn[i * 3 + 2], m->m[2][0] * nx + m->m[2][1] * ny + m->m[2][2] * nz));
    }

    printf("[PASS] test_vppc_mtx\n");
    return 0;
}
