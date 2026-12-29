/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_dispatch.h"
#include "vppc_test.h"
#include <stdio.h>

static void fn_a(void *ctx) { (*(int *)ctx) += 10; }
static void fn_b(void *ctx) { (*(int *)ctx) += 20; }
static void fn_hle(void *ctx) { (*(int *)ctx) += 100; }

int main(void) {
    VppcDispatchTable tbl;
    VppcCallCache cache;
    VPPC_CHECK(vppc_dispatch_init(&tbl, 0x80000000u, 8u * 1024u * 1024u) == VPPC_OK);
    vppc_icache_reset(&cache);

    VPPC_CHECK(tbl.active_pages == 0u);
    VPPC_CHECK(vppc_dispatch_lookup(&tbl, 0x80003100u) == NULL);

    /* Reject unaligned & out-of-range */
    VPPC_CHECK(vppc_dispatch_set(&tbl, 0x80003102u, fn_a) == VPPC_ERR_RANGE);
    VPPC_CHECK(vppc_dispatch_set(&tbl, 0x81000000u, fn_a) == VPPC_ERR_RANGE);
    VPPC_CHECK(vppc_dispatch_lookup(&tbl, 0x80003102u) == NULL);
    VPPC_CHECK(vppc_dispatch_lookup(&tbl, 0x70000000u) == NULL);

    /* Batch register across two distinct 4 KiB pages */
    VppcDispatchEntry batch[2] = {
        { 0x80003100u, fn_a },
        { 0x80100004u, fn_b }
    };
    VPPC_CHECK(vppc_dispatch_register_batch(&tbl, batch, 2u) == VPPC_OK);
    VPPC_CHECK(tbl.active_pages == 2u);
    VPPC_CHECK(tbl.registered_fns == 2u);

    int acc = 0;
    VppcGuestFn f1 = vppc_dispatch_lookup_cached(&tbl, &cache, 0x80003100u);
    VppcGuestFn f2 = vppc_dispatch_lookup_cached(&tbl, &cache, 0x80100004u);
    VPPC_CHECK(f1 == fn_a && f2 == fn_b);
    /* Second lookup hits direct-mapped IC (XOR-hashed index) */
    VPPC_CHECK(vppc_dispatch_lookup_cached(&tbl, &cache, 0x80003100u) == fn_a);
    VPPC_CHECK(vppc_dispatch_lookup_cached(&tbl, &cache, 0x80100004u) == fn_b);
    /* Two addresses differing by 0x400 (same low bits, different page bits) don't collide under XOR hash */
    VPPC_CHECK(vppc_dispatch_set(&tbl, 0x80003500u, fn_b) == VPPC_OK);
    VPPC_CHECK(vppc_dispatch_lookup_cached(&tbl, &cache, 0x80003500u) == fn_b);
    VPPC_CHECK(vppc_dispatch_lookup_cached(&tbl, &cache, 0x80003100u) == fn_a);
    VPPC_CHECK(vppc_dispatch_set(&tbl, 0x80003500u, NULL) == VPPC_OK);
    f1(&acc);
    f2(&acc);
    VPPC_CHECK(acc == 30);

    /* HLE override in O(1) */
    VPPC_CHECK(vppc_dispatch_set(&tbl, 0x80003100u, fn_hle) == VPPC_OK);
    VPPC_CHECK(tbl.registered_fns == 2u);
    vppc_icache_reset(&cache);
    vppc_dispatch_lookup_cached(&tbl, &cache, 0x80003100u)(&acc);
    VPPC_CHECK(acc == 130);

    /* Unload dynamic REL/PRX range at 0x80100000..0x80102000 -> L2 page reclaimed! */
    vppc_dispatch_clear_range(&tbl, 0x80100000u, 0x2000u);
    VPPC_CHECK(vppc_dispatch_lookup(&tbl, 0x80100004u) == NULL);
    VPPC_CHECK(tbl.registered_fns == 1u);
    VPPC_CHECK(tbl.active_pages == 1u);

    /* Unaligned start_addr inside an instruction slot must not clobber that preceding slot */
    vppc_dispatch_clear_range(&tbl, 0x80003101u, 3u);
    VPPC_CHECK(vppc_dispatch_lookup(&tbl, 0x80003100u) == fn_hle);

    /* 32-bit wrap in clear_range must not break range clipping */
    vppc_dispatch_clear_range(&tbl, 0x80003104u, 0xFFFFFF00u);
    VPPC_CHECK(vppc_dispatch_lookup(&tbl, 0x80003100u) == fn_hle);

    /* Overflow guard in vppc_dispatch_init */
    VppcDispatchTable bad_tbl;
    VPPC_CHECK(vppc_dispatch_init(&bad_tbl, 0x80000000u, 0xFFFFF800u) == VPPC_ERR_RANGE);

    vppc_dispatch_shutdown(&tbl);
    printf("[PASS] test_vppc_dispatch\n");
    return 0;
}
