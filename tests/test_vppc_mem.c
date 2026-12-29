/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_mem.h"
#include "vitappc/vitappc_sched.h"
#include "vppc_test.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint32_t dummy_vm_translate(uint32_t ea, int is_write, void *user) {
    int *hits = (int *)user;
    (*hits)++;
    (void)is_write;
    /* Map 0x7000xxxx -> physical 0x0010xxxx inside MEM1 */
    return 0x00100000u | (ea & 0xFFFFu);
}

int main(void) {
    /* 1. Scalar big-endian round-trips */
    uint8_t buf[16] = {0};
    vppc_be16_store(buf, 0x1234u);
    VPPC_CHECK(buf[0] == 0x12u && buf[1] == 0x34u);
    VPPC_CHECK(vppc_be16_load(buf) == 0x1234u);

    vppc_be32_store(buf, 0xDEADBEEFu);
    VPPC_CHECK(buf[0] == 0xDEu && buf[1] == 0xADu && buf[2] == 0xBEu && buf[3] == 0xEFu);
    VPPC_CHECK(vppc_be32_load(buf) == 0xDEADBEEFu);

    vppc_be64_store(buf, 0x0123456789ABCDEFULL);
    VPPC_CHECK(buf[0] == 0x01u && buf[7] == 0xEFu);
    VPPC_CHECK(vppc_be64_load(buf) == 0x0123456789ABCDEFULL);

    vppc_bef32_store(buf, -12.5f);
    VPPC_CHECK(vppc_bef32_load(buf) == -12.5f);
    vppc_bef64_store(buf, 3.141592653589793);
    VPPC_CHECK(fabs(vppc_bef64_load(buf) - 3.141592653589793) < 1e-15);

    /* 2. Bulk byte-swap with non-multiple-of-SIMD tail lengths */
    uint16_t s16[19], d16[19];
    for (int i = 0; i < 19; ++i) s16[i] = (uint16_t)(0x1000u + i * 0x0103u);
    vppc_bswap16_buf(d16, s16, 19);
    for (int i = 0; i < 19; ++i) VPPC_CHECK(d16[i] == vppc_bswap16(s16[i]));

    uint32_t s32[11], d32[11];
    for (int i = 0; i < 11; ++i) s32[i] = 0x11223344u + (uint32_t)i * 0x01020304u;
    vppc_bswap32_buf(d32, s32, 11);
    for (int i = 0; i < 11; ++i) VPPC_CHECK(d32[i] == vppc_bswap32(s32[i]));

    uint64_t s64[5], d64[5];
    for (int i = 0; i < 5; ++i) s64[i] = 0x0102030405060708ULL ^ ((uint64_t)i << 40);
    vppc_bswap64_buf(d64, s64, 5);
    for (int i = 0; i < 5; ++i) VPPC_CHECK(d64[i] == vppc_bswap64(s64[i]));

    /* Large buffers (>64B cache line) exercising 4x-unrolled NEON loop + in-place bswap */
    uint16_t big16[75], out16[75];
    for (int i = 0; i < 75; ++i) big16[i] = (uint16_t)(0x1200u + i * 7u);
    vppc_bswap16_buf(out16, big16, 75);
    for (int i = 0; i < 75; ++i) VPPC_CHECK(out16[i] == vppc_bswap16(big16[i]));
    vppc_bswap16_buf(out16, out16, 75);
    for (int i = 0; i < 75; ++i) VPPC_CHECK(out16[i] == big16[i]);

    uint32_t big32[37], out32[37];
    for (int i = 0; i < 37; ++i) big32[i] = 0xA0B0C0D0u + (uint32_t)i * 0x01020305u;
    vppc_bswap32_buf(out32, big32, 37);
    for (int i = 0; i < 37; ++i) VPPC_CHECK(out32[i] == vppc_bswap32(big32[i]));
    vppc_bswap32_buf(out32, out32, 37);
    for (int i = 0; i < 37; ++i) VPPC_CHECK(out32[i] == big32[i]);

    uint64_t big64[19], out64[19];
    for (int i = 0; i < 19; ++i) big64[i] = 0x0102030405060708ULL + (uint64_t)i * 0x102030405ULL;
    vppc_bswap64_buf(out64, big64, 19);
    for (int i = 0; i < 19; ++i) VPPC_CHECK(out64[i] == vppc_bswap64(big64[i]));
    vppc_bswap64_buf(out64, out64, 19);
    for (int i = 0; i < 19; ++i) VPPC_CHECK(out64[i] == big64[i]);

    /* 3. Compact 32-bit MEM1 + MEM2 + LC + SW-TLB mapping */
    int vm_hits = 0;
    VppcMemConfig cfg = {0};
    cfg.mem1_size = 2u * 1024u * 1024u; /* 2 MiB for quick test */
    cfg.mem2_size = 1u * 1024u * 1024u;
    cfg.lc_size   = 16u * 1024u;
    cfg.vm_lo     = 0x70000000u;
    cfg.vm_hi     = 0x70010000u;
    cfg.vm_fn     = dummy_vm_translate;
    cfg.vm_user   = &vm_hits;

    VppcMemMap map;
    VPPC_CHECK(vppc_mem_init(&map, &cfg) == VPPC_OK);

    /* Cached 0x80001234 and uncached 0xC0001234 alias the same MEM1 byte */
    uint8_t *p_cached   = vppc_mem_ptr(&map, 0x80001234u, 1);
    uint8_t *p_uncached = vppc_mem_ptr(&map, 0xC0001234u, 0);
    VPPC_CHECK(p_cached == p_uncached);
    VPPC_CHECK(p_cached == vppc_mem_fast_ptr(&map, 0x80001234u));
    vppc_be32_store(p_cached, 0xCAFEBABEu);
    VPPC_CHECK(vppc_be32_load(p_uncached) == 0xCAFEBABEu);

    /* Locked cache 0xE0000000 */
    uint8_t *p_lc = vppc_mem_ptr(&map, 0xE0000100u, 1);
    VPPC_CHECK(p_lc == map.lc + 0x100u);

    /* MEM2 0x90000000 in-range & out-of-range (must return NULL, never corrupt MEM1) */
    uint8_t *p_m2 = vppc_mem_ptr(&map, 0x90000200u, 1);
    VPPC_CHECK(p_m2 == map.mem2 + 0x200u);
    VPPC_CHECK(vppc_mem_ptr(&map, 0x90200000u, 1) == NULL);

    /* Non-power-of-two 3 MiB MEM1 (mirrors 24 MiB GC layout without wasting 1 MiB) */
    VppcMemConfig np2_cfg = {0};
    np2_cfg.mem1_size = 3u * 1024u * 1024u;
    VppcMemMap np2_map;
    VPPC_CHECK(vppc_mem_init(&np2_map, &np2_cfg) == VPPC_OK);
    VPPC_CHECK(vppc_mem_ptr(&np2_map, 0x80001234u, 0) == vppc_mem_ptr(&np2_map, 0xC0001234u, 0));
    VPPC_CHECK(vppc_mem_ptr(&np2_map, 0x80300000u, 0) == NULL);
    vppc_mem_shutdown(&np2_map);

    /* Explicit 0xFFFFFFFF mask must not wrap 32-bit allocation size */
    VppcMemConfig flat_cfg = {0};
    flat_cfg.mem1_size = 64u * 1024u;
    flat_cfg.mem1_mask = 0xFFFFFFFFu;
    VppcMemMap flat_map;
    VPPC_CHECK(vppc_mem_init(&flat_map, &flat_cfg) == VPPC_OK);
    VPPC_CHECK(vppc_mem_ptr(&flat_map, 0x100u, 0) == flat_map.mem1 + 0x100u);
    VPPC_CHECK(vppc_mem_ptr(&flat_map, 0x20000u, 0) == NULL);
    vppc_mem_shutdown(&flat_map);

    /* SW-TLB window */
    uint8_t *p_vm = vppc_mem_ptr(&map, 0x70000040u, 1);
    VPPC_CHECK(vm_hits == 1);
    VPPC_CHECK(p_vm == map.mem1 + 0x00100040u);

    /* Fast memcpy check */
    uint8_t src_blk[64], dst_blk[64];
    for (int i = 0; i < 64; ++i) src_blk[i] = (uint8_t)(i * 3 + 1);
    vppc_memcpy_fast(dst_blk, src_blk, sizeof(src_blk));
    VPPC_CHECK(memcmp(src_blk, dst_blk, sizeof(src_blk)) == 0);

    /* Timebase & scheduler sanity */
    VPPC_CHECK(vppc_core_affinity_mask(VPPC_CORE_RENDER) == 0x10000u);
    VPPC_CHECK(vppc_core_affinity_mask(VPPC_CORE_CPU)    == 0x20000u);
    VPPC_CHECK(vppc_core_affinity_mask(VPPC_CORE_ASYNC)  == 0x40000u);
    VPPC_CHECK(vppc_timebase_ticks(VPPC_TB_FREQ_GC) > 0ull);

    vppc_mem_shutdown(&map);
    printf("[PASS] test_vppc_mem\n");
    return 0;
}
