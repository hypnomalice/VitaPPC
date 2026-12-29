/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_dispatch.h"
#include <stdlib.h>
#include <string.h>

/* Shared read-only zeroed 4 KiB L2 page pointed to by all empty L1 slots,
 * eliminating the `l2 == NULL` branch from the inline vppc_dispatch_lookup hot path. */
static VppcGuestFn s_empty_l2[VPPC_DISPATCH_PAGE_SLOTS];

VppcResult vppc_dispatch_init(VppcDispatchTable *tbl, uint32_t base_addr, uint32_t size_bytes) {
    if (!tbl || size_bytes == 0u || (base_addr & 3u) != 0u) {
        return VPPC_ERR_INVALID_ARG;
    }
    memset(tbl, 0, sizeof(*tbl));
    uint32_t page_bytes = 1u << VPPC_DISPATCH_PAGE_SHIFT;
    if (size_bytes > UINT32_MAX - (page_bytes - 1u)) {
        return VPPC_ERR_RANGE;
    }
    uint32_t aligned_size = (size_bytes + (page_bytes - 1u)) & ~(page_bytes - 1u);
    if ((uint64_t)base_addr + (uint64_t)aligned_size > 0x100000000ULL) {
        return VPPC_ERR_RANGE;
    }
    uint32_t l1_pages = aligned_size >> VPPC_DISPATCH_PAGE_SHIFT;

    tbl->l1 = (VppcGuestFn **)malloc((size_t)l1_pages * sizeof(VppcGuestFn *));
    if (!tbl->l1) {
        return VPPC_ERR_NO_MEM;
    }
    for (uint32_t i = 0; i < l1_pages; ++i) {
        tbl->l1[i] = s_empty_l2;
    }
    tbl->base_addr = base_addr;
    tbl->size_bytes = aligned_size;
    tbl->l1_pages = l1_pages;
    return VPPC_OK;
}

void vppc_dispatch_shutdown(VppcDispatchTable *tbl) {
    if (!tbl) return;
    if (tbl->l1) {
        for (uint32_t i = 0; i < tbl->l1_pages; ++i) {
            if (tbl->l1[i] != NULL && tbl->l1[i] != s_empty_l2) {
                free(tbl->l1[i]);
            }
        }
        free(tbl->l1);
    }
    memset(tbl, 0, sizeof(*tbl));
}

VppcResult vppc_dispatch_set(VppcDispatchTable *tbl, uint32_t guest_addr, VppcGuestFn fn) {
    if (!tbl || !tbl->l1) return VPPC_ERR_INVALID_ARG;
    uint32_t rel = guest_addr - tbl->base_addr;
    if (rel >= tbl->size_bytes || (rel & 3u) != 0u) {
        return VPPC_ERR_RANGE;
    }
    uint32_t page = rel >> VPPC_DISPATCH_PAGE_SHIFT;
    uint32_t slot = (rel >> 2) & VPPC_DISPATCH_PAGE_MASK;
    VppcGuestFn *l2 = tbl->l1[page];
    if (!l2 || l2 == s_empty_l2) {
        if (!fn) return VPPC_OK;
        l2 = (VppcGuestFn *)calloc(VPPC_DISPATCH_PAGE_SLOTS, sizeof(VppcGuestFn));
        if (!l2) return VPPC_ERR_NO_MEM;
        tbl->l1[page] = l2;
        tbl->active_pages++;
    }
    VppcGuestFn prev = l2[slot];
    l2[slot] = fn;
    if (!prev && fn) tbl->registered_fns++;
    else if (prev && !fn && tbl->registered_fns > 0u) tbl->registered_fns--;
    return VPPC_OK;
}

VppcResult vppc_dispatch_register_batch(VppcDispatchTable *tbl, const VppcDispatchEntry *entries, size_t count) {
    if (!tbl || (!entries && count > 0u)) return VPPC_ERR_INVALID_ARG;
    for (size_t i = 0; i < count; ++i) {
        VppcResult rc = vppc_dispatch_set(tbl, entries[i].guest_addr, entries[i].fn);
        if (rc != VPPC_OK) return rc;
    }
    return VPPC_OK;
}

void vppc_dispatch_clear_range(VppcDispatchTable *tbl, uint32_t start_addr, uint32_t size_bytes) {
    if (!tbl || !tbl->l1 || size_bytes == 0u) return;
    uint64_t s_addr = (uint64_t)start_addr;
    uint64_t e_addr = s_addr + (uint64_t)size_bytes;
    uint64_t win_start = (uint64_t)tbl->base_addr;
    uint64_t win_end = win_start + (uint64_t)tbl->size_bytes;

    if (e_addr <= win_start || s_addr >= win_end) return;
    if (s_addr < win_start) s_addr = win_start;
    if (e_addr > win_end) e_addr = win_end;

    /* Round unaligned start_addr up to the next 4-byte slot so we never clobber a preceding slot. */
    uint64_t cur = ((s_addr - win_start) + 3ull) & ~3ull;
    uint64_t end = e_addr - win_start;
    if (cur >= end) return;

    while (cur < end) {
        uint32_t page = (uint32_t)(cur >> VPPC_DISPATCH_PAGE_SHIFT);
        uint64_t page_end = ((uint64_t)page + 1ull) << VPPC_DISPATCH_PAGE_SHIFT;
        uint64_t seg_end = (end < page_end) ? end : page_end;
        VppcGuestFn *l2 = tbl->l1[page];
        if (l2 && l2 != s_empty_l2) {
            uint32_t s0 = (uint32_t)((cur >> 2) & VPPC_DISPATCH_PAGE_MASK);
            uint32_t s1 = (uint32_t)(((seg_end - 1ull) >> 2) & VPPC_DISPATCH_PAGE_MASK);
            for (uint32_t s = s0; s <= s1; ++s) {
                if (l2[s]) {
                    l2[s] = NULL;
                    if (tbl->registered_fns > 0u) tbl->registered_fns--;
                }
            }
            /* Reclaim L2 page if completely empty (keeps REL/PRX unload zero-leak). */
            int any = 0;
            for (uint32_t s = 0; s < VPPC_DISPATCH_PAGE_SLOTS; ++s) {
                if (l2[s]) { any = 1; break; }
            }
            if (!any) {
                free(l2);
                tbl->l1[page] = s_empty_l2;
                if (tbl->active_pages > 0u) tbl->active_pages--;
            }
        }
        cur = seg_end;
    }
}

void vppc_icache_reset(VppcCallCache *cache) {
    if (!cache) return;
    memset(cache, 0, sizeof(*cache));
}

VppcGuestFn vppc_dispatch_lookup_cached_miss(
    const VppcDispatchTable *VPPC_RESTRICT tbl,
    VppcCallCache *VPPC_RESTRICT cache,
    uint32_t guest_addr
) {
    VppcGuestFn fn = vppc_dispatch_lookup(tbl, guest_addr);
    if (VPPC_LIKELY(fn != NULL)) {
        uint32_t idx = ((guest_addr >> 2) ^ (guest_addr >> 10)) & VPPC_ICACHE_MASK;
        cache->slots[idx].guest_addr = guest_addr;
        cache->slots[idx].fn = fn;
    }
    return fn;
}
