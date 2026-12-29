/* SPDX-License-Identifier: MIT */
#ifndef VITAPPC_DISPATCH_H
#define VITAPPC_DISPATCH_H

/* Strict O(1) Two-Level Radix Indirect-Call Dispatcher for PowerPC Static Recompilations.
 *
 * Replaces O(log N) std::lower_bound binary searches on bctrl / bctr / blrl virtual calls.
 * - PowerPC instructions are 4-byte aligned -> bits [31:2] are the instruction index.
 * - L1 directory indexes 4 KiB guest pages (1024 instructions/page).
 * - L2 page tables are allocated lazily ONLY for guest pages with registered functions.
 * - Supports static DOL/ELF registration, dynamic REL/PRX mount/unmount, and O(1) HLE overrides.
 * - Optional tiny direct-mapped inline cache (VppcCallCache) for monomorphic/bimorphic sites.
 */

#include "vitappc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*VppcGuestFn)(void *cpu_ctx);

#define VPPC_DISPATCH_PAGE_SHIFT 12u                        /* 4 KiB guest code page    */
#define VPPC_DISPATCH_PAGE_SLOTS (1u << (VPPC_DISPATCH_PAGE_SHIFT - 2u)) /* 1024 slots */
#define VPPC_DISPATCH_PAGE_MASK  (VPPC_DISPATCH_PAGE_SLOTS - 1u)

typedef struct VppcDispatchTable {
    uint32_t base_addr;       /* Guest code window base (e.g. 0x80000000u or 0x00010000u) */
    uint32_t size_bytes;      /* Covered guest code window size (rounded up to 4 KiB)     */
    uint32_t l1_pages;        /* Number of 4 KiB L1 directory entries                     */
    VppcGuestFn **l1;         /* L1 directory: l1[page] -> VppcGuestFn[1024] or NULL      */
    uint32_t active_pages;    /* Count of lazily allocated L2 pages                       */
    uint32_t registered_fns;  /* Total registered function entry points                   */
} VppcDispatchTable;

typedef struct VppcDispatchEntry {
    uint32_t guest_addr;
    VppcGuestFn fn;
} VppcDispatchEntry;

/* Optional tiny direct-mapped inline cache (power-of-two entries, e.g. 256). */
#define VPPC_ICACHE_SIZE 256u
#define VPPC_ICACHE_MASK (VPPC_ICACHE_SIZE - 1u)

typedef struct VppcCallCacheSlot {
    uint32_t guest_addr;
    VppcGuestFn fn;
} VppcCallCacheSlot;

typedef struct VppcCallCache {
    VppcCallCacheSlot slots[VPPC_ICACHE_SIZE];
} VppcCallCache;

VppcResult vppc_dispatch_init(VppcDispatchTable *tbl, uint32_t base_addr, uint32_t size_bytes);
void vppc_dispatch_shutdown(VppcDispatchTable *tbl);

/* Register or override a single guest function at O(1). */
VppcResult vppc_dispatch_set(VppcDispatchTable *tbl, uint32_t guest_addr, VppcGuestFn fn);

/* Bulk register an array of (guest_addr, fn) entries. */
VppcResult vppc_dispatch_register_batch(VppcDispatchTable *tbl, const VppcDispatchEntry *entries, size_t count);

/* Unregister a guest address range (e.g. when unloading a GC/Wii REL or PS3 PRX overlay). */
void vppc_dispatch_clear_range(VppcDispatchTable *tbl, uint32_t start_addr, uint32_t size_bytes);

/* Strict O(1) lookup: 2 memory loads, zero loops, zero l2==NULL branch (empty pages point to shared zero L2). */
VPPC_INLINE VppcGuestFn vppc_dispatch_lookup(const VppcDispatchTable *VPPC_RESTRICT tbl, uint32_t guest_addr) {
    uint32_t rel = guest_addr - tbl->base_addr;
    if (VPPC_UNLIKELY(rel >= tbl->size_bytes || (rel & 3u) != 0u)) {
        return NULL;
    }
    uint32_t page = rel >> VPPC_DISPATCH_PAGE_SHIFT;
    return tbl->l1[page][(rel >> 2) & VPPC_DISPATCH_PAGE_MASK];
}

void vppc_icache_reset(VppcCallCache *cache);

/* Out-of-line cold miss handler for vppc_dispatch_lookup_cached. */
VppcGuestFn vppc_dispatch_lookup_cached_miss(
    const VppcDispatchTable *VPPC_RESTRICT tbl,
    VppcCallCache *VPPC_RESTRICT cache,
    uint32_t guest_addr
) VPPC_NOINLINE VPPC_COLD;

/* Direct-mapped L1 hot cache backed by O(1) radix table. */
VPPC_INLINE VppcGuestFn vppc_dispatch_lookup_cached(
    const VppcDispatchTable *VPPC_RESTRICT tbl,
    VppcCallCache *VPPC_RESTRICT cache,
    uint32_t guest_addr
) {
    uint32_t idx = ((guest_addr >> 2) ^ (guest_addr >> 10)) & VPPC_ICACHE_MASK;
    VppcCallCacheSlot *s = &cache->slots[idx];
    if (VPPC_LIKELY(s->guest_addr == guest_addr && s->fn != NULL)) {
        return s->fn;
    }
    return vppc_dispatch_lookup_cached_miss(tbl, cache, guest_addr);
}

#ifdef __cplusplus
}
#endif

#endif /* VITAPPC_DISPATCH_H */
