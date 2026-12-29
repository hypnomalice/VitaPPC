/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_ps.h"
#include "vppc_test.h"
#include <math.h>
#include <stdio.h>

static int nearf(float a, float b, float eps) {
    return fabsf(a - b) <= eps;
}

int main(void) {
    vppc_ps_t a = vppc_ps_make(2.0f, -3.0f);
    vppc_ps_t b = vppc_ps_make(4.0f,  5.0f);
    vppc_ps_t c = vppc_ps_make(1.5f,  2.5f);

    vppc_ps_t r = vppc_ps_add(a, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 6.0f, 1e-6f) && nearf(vppc_ps_hi(r), 2.0f, 1e-6f));

    r = vppc_ps_sub(a, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), -2.0f, 1e-6f) && nearf(vppc_ps_hi(r), -8.0f, 1e-6f));

    r = vppc_ps_mul(a, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 8.0f, 1e-6f) && nearf(vppc_ps_hi(r), -15.0f, 1e-6f));

    r = vppc_ps_div(b, a);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 2.0f, 1e-6f) && nearf(vppc_ps_hi(r), -5.0f / 3.0f, 1e-5f));

    /* madd: a * c + b = (3+4, -7.5+5) = (7, -2.5) */
    r = vppc_ps_madd(a, c, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 7.0f, 1e-6f) && nearf(vppc_ps_hi(r), -2.5f, 1e-6f));

    /* msub: a * c - b = (3-4, -7.5-5) = (-1, -12.5) */
    r = vppc_ps_msub(a, c, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), -1.0f, 1e-6f) && nearf(vppc_ps_hi(r), -12.5f, 1e-6f));

    /* nmadd: -(a*c + b) = (-7, 2.5) */
    r = vppc_ps_nmadd(a, c, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), -7.0f, 1e-6f) && nearf(vppc_ps_hi(r), 2.5f, 1e-6f));

    /* nmsub: -(a*c - b) = (1, 12.5) */
    r = vppc_ps_nmsub(a, c, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 1.0f, 1e-6f) && nearf(vppc_ps_hi(r), 12.5f, 1e-6f));

    /* muls0 / muls1 / madds0 / madds1 */
    r = vppc_ps_muls0(a, c);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 3.0f, 1e-6f) && nearf(vppc_ps_hi(r), -4.5f, 1e-6f));
    r = vppc_ps_muls1(a, c);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 5.0f, 1e-6f) && nearf(vppc_ps_hi(r), -7.5f, 1e-6f));
    r = vppc_ps_madds0(a, c, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 7.0f, 1e-6f) && nearf(vppc_ps_hi(r), 0.5f, 1e-6f));
    r = vppc_ps_madds1(a, c, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 9.0f, 1e-6f) && nearf(vppc_ps_hi(r), -2.5f, 1e-6f));

    /* sum0 / sum1 */
    r = vppc_ps_sum0(a, c, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 7.0f, 1e-6f) && nearf(vppc_ps_hi(r), 2.5f, 1e-6f));
    r = vppc_ps_sum1(a, c, b);
    VPPC_CHECK(nearf(vppc_ps_lo(r), 1.5f, 1e-6f) && nearf(vppc_ps_hi(r), 7.0f, 1e-6f));

    /* merges */
    r = vppc_ps_merge00(a, b);
    VPPC_CHECK(vppc_ps_lo(r) == 2.0f && vppc_ps_hi(r) == 4.0f);
    r = vppc_ps_merge01(a, b);
    VPPC_CHECK(vppc_ps_lo(r) == 2.0f && vppc_ps_hi(r) == 5.0f);
    r = vppc_ps_merge10(a, b);
    VPPC_CHECK(vppc_ps_lo(r) == -3.0f && vppc_ps_hi(r) == 4.0f);
    r = vppc_ps_merge11(a, b);
    VPPC_CHECK(vppc_ps_lo(r) == -3.0f && vppc_ps_hi(r) == 5.0f);

    /* ps_sel including NaN semantics (NaN selects b!) */
    vppc_ps_t cond = vppc_ps_make(0.0f, NAN);
    r = vppc_ps_sel(cond, vppc_ps_make(10.0f, 20.0f), vppc_ps_make(-10.0f, -20.0f));
    VPPC_CHECK(vppc_ps_lo(r) == 10.0f && vppc_ps_hi(r) == -20.0f);

    /* res / rsqrte estimates */
    r = vppc_ps_res(vppc_ps_make(4.0f, 8.0f));
    VPPC_CHECK(nearf(vppc_ps_lo(r), 0.25f, 1e-3f) && nearf(vppc_ps_hi(r), 0.125f, 1e-3f));
    r = vppc_ps_rsqrte(vppc_ps_make(4.0f, 16.0f));
    VPPC_CHECK(nearf(vppc_ps_lo(r), 0.5f, 1e-3f) && nearf(vppc_ps_hi(r), 0.25f, 1e-3f));

    /* rsqrte edge cases: 0.0f -> +Inf, +Inf -> +0.0f (must never produce NaN) */
    r = vppc_ps_rsqrte(vppc_ps_make(0.0f, INFINITY));
    VPPC_CHECK(isinf(vppc_ps_lo(r)) && vppc_ps_lo(r) > 0.0f);
    VPPC_CHECK(vppc_ps_hi(r) == 0.0f && !signbit(vppc_ps_hi(r)));

    /* GQR quantized store/load: S16 with scale exponent +8 (divide by 256 on load, mul by 256 on store) */
    uint8_t qbuf[8] = {0};
    uint32_t gqr_s16_s8 = (8u << 24) | (VPPC_GQR_S16 << 16) | (8u << 8) | VPPC_GQR_S16;
    vppc_psq_store(qbuf, vppc_ps_make(1.5f, -2.25f), gqr_s16_s8, 0);
    vppc_ps_t loaded = vppc_psq_load(qbuf, gqr_s16_s8, 0);
    VPPC_CHECK(nearf(vppc_ps_lo(loaded), 1.5f, 1e-4f) && nearf(vppc_ps_hi(loaded), -2.25f, 1e-4f));

    /* GQR clamping / saturation for out-of-range floats, Inf, and NaN (no UB) */
    uint32_t gqr_u8  = (VPPC_GQR_U8  << 16) | VPPC_GQR_U8;
    uint32_t gqr_u16 = (VPPC_GQR_U16 << 16) | VPPC_GQR_U16;
    uint32_t gqr_s8  = (VPPC_GQR_S8  << 16) | VPPC_GQR_S8;
    uint32_t gqr_s16 = (VPPC_GQR_S16 << 16) | VPPC_GQR_S16;

    vppc_psq_store(qbuf, vppc_ps_make(1e20f, -1e20f), gqr_u8, 0);
    VPPC_CHECK(qbuf[0] == 255u && qbuf[1] == 0u);
    vppc_psq_store(qbuf, vppc_ps_make(NAN, INFINITY), gqr_u8, 0);
    VPPC_CHECK(qbuf[0] == 0u && qbuf[1] == 255u);

    vppc_psq_store(qbuf, vppc_ps_make(INFINITY, -INFINITY), gqr_u16, 0);
    VPPC_CHECK(vppc_be16_load(qbuf) == 65535u && vppc_be16_load(qbuf + 2) == 0u);
    vppc_psq_store(qbuf, vppc_ps_make(NAN, 1e30f), gqr_s8, 0);
    VPPC_CHECK((int8_t)qbuf[0] == 0 && (int8_t)qbuf[1] == 127);
    vppc_psq_store(qbuf, vppc_ps_make(-1e30f, INFINITY), gqr_s16, 0);
    VPPC_CHECK((int16_t)vppc_be16_load(qbuf) == -32768 && (int16_t)vppc_be16_load(qbuf + 2) == 32767);

    /* Reserved GQR type 1..3 falls through to F32 with 4-byte element step */
    uint32_t gqr_res2 = (2u << 16) | 2u;
    vppc_psq_store(qbuf, vppc_ps_make(3.5f, -7.25f), gqr_res2, 0);
    loaded = vppc_psq_load(qbuf, gqr_res2, 0);
    VPPC_CHECK(vppc_ps_lo(loaded) == 3.5f && vppc_ps_hi(loaded) == -7.25f);

    /* W=1 single quantized load sets ps1 = 1.0f */
    vppc_psq_store(qbuf, vppc_ps_make(1.5f, -2.25f), gqr_s16_s8, 0);
    vppc_ps_t single = vppc_psq_load(qbuf, gqr_s16_s8, 1);
    VPPC_CHECK(nearf(vppc_ps_lo(single), 1.5f, 1e-4f) && vppc_ps_hi(single) == 1.0f);

    /* F32 big-endian round-trip */
    vppc_psq_store(qbuf, vppc_ps_make(123.5f, -45.25f), 0u, 0);
    loaded = vppc_psq_load(qbuf, 0u, 0);
    VPPC_CHECK(vppc_ps_lo(loaded) == 123.5f && vppc_ps_hi(loaded) == -45.25f);

    printf("[PASS] test_vppc_ps\n");
    return 0;
}
