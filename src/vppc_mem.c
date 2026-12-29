/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_mem.h"
#include <stdlib.h>
#include <string.h>

#if VPPC_VITA
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/dmac.h>
#endif

static uint32_t next_pow2_mask(uint32_t sz) {
    if (sz <= 1u) return 0u;
    uint32_t v = sz - 1u;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    return v;
}

static uint32_t align_up_4k(uint32_t sz) {
    return (sz + 0xFFFu) & ~0xFFFu;
}

static void *alloc_region(const char *name, uint32_t size, int32_t *out_uid) {
    *out_uid = -1;
    if (size == 0u) return NULL;
#if VPPC_VITA
    uint32_t aligned = align_up_4k(size);
    SceUID uid = sceKernelAllocMemBlock(name, SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, aligned, NULL);
    if (uid < 0) return NULL;
    void *base = NULL;
    if (sceKernelGetMemBlockBase(uid, &base) < 0 || !base) {
        sceKernelFreeMemBlock(uid);
        return NULL;
    }
    memset(base, 0, aligned);
    *out_uid = (int32_t)uid;
    return base;
#else
    (void)name;
    return calloc(1u, align_up_4k(size));
#endif
}

static void free_region(void *ptr, int32_t uid) {
#if VPPC_VITA
    (void)ptr;
    if (uid >= 0) {
        sceKernelFreeMemBlock((SceUID)uid);
    }
#else
    (void)uid;
    free(ptr);
#endif
}

VppcResult vppc_mem_init(VppcMemMap *map, const VppcMemConfig *cfg) {
    if (!map || !cfg || cfg->mem1_size == 0u) {
        return VPPC_ERR_INVALID_ARG;
    }
    memset(map, 0, sizeof(*map));
    map->vita_mem1_uid = -1;
    map->vita_mem2_uid = -1;
    map->vita_lc_uid = -1;

    uint32_t m1_mask = cfg->mem1_mask ? cfg->mem1_mask : next_pow2_mask(cfg->mem1_size);
    /* Avoid wasting 8 MiB on 24 MiB GC/Wii MEM1 when mem1_mask == 0; allocate mem1_size + 8B
     * guard slack (rounded up to 4 KiB). When caller provides an explicit mirror mask (other
     * than 0xFFFFFFFF), expand to mask+1 safely without 32-bit wrap. */
    uint32_t alloc_m1 = cfg->mem1_size;
    if (cfg->mem1_mask != 0u && cfg->mem1_mask != 0xFFFFFFFFu) {
        uint64_t mask_span = (uint64_t)cfg->mem1_mask + 1ull;
        if (mask_span > (uint64_t)alloc_m1) {
            if (mask_span > (uint64_t)(UINT32_MAX - 0x1008u)) {
                return VPPC_ERR_INVALID_ARG;
            }
            alloc_m1 = (uint32_t)mask_span;
        }
    }
    if (alloc_m1 > UINT32_MAX - 0x1008u) {
        return VPPC_ERR_INVALID_ARG;
    }
    alloc_m1 = align_up_4k(alloc_m1 + 8u);

    map->mem1 = (uint8_t *)alloc_region("VitaPPC_MEM1", alloc_m1, &map->vita_mem1_uid);
    if (!map->mem1) {
        return VPPC_ERR_NO_MEM;
    }
    map->mem1_size = cfg->mem1_size;
    map->mem1_mask = m1_mask;

    if (cfg->mem2_size > 0u) {
        if (cfg->mem2_size > UINT32_MAX - 0x1008u) {
            vppc_mem_shutdown(map);
            return VPPC_ERR_INVALID_ARG;
        }
        uint32_t alloc_m2 = align_up_4k(cfg->mem2_size + 8u);
        map->mem2 = (uint8_t *)alloc_region("VitaPPC_MEM2", alloc_m2, &map->vita_mem2_uid);
        if (!map->mem2) {
            vppc_mem_shutdown(map);
            return VPPC_ERR_NO_MEM;
        }
        map->mem2_size = cfg->mem2_size;
    }

    if (cfg->lc_size > 0u) {
        uint32_t lc_mask = next_pow2_mask(cfg->lc_size);
        if (lc_mask == 0xFFFFFFFFu || lc_mask > UINT32_MAX - 0x1008u) {
            vppc_mem_shutdown(map);
            return VPPC_ERR_INVALID_ARG;
        }
        uint32_t alloc_lc = align_up_4k((lc_mask + 1u) + 8u);
        map->lc = (uint8_t *)alloc_region("VitaPPC_LC", alloc_lc, &map->vita_lc_uid);
        if (!map->lc) {
            vppc_mem_shutdown(map);
            return VPPC_ERR_NO_MEM;
        }
        map->lc_size = cfg->lc_size;
        map->lc_mask = lc_mask;
    }

    if (cfg->vm_fn != NULL && cfg->vm_hi > cfg->vm_lo) {
        map->vm_lo = cfg->vm_lo;
        map->vm_hi = cfg->vm_hi;
        map->vm_fn = cfg->vm_fn;
        map->vm_user = cfg->vm_user;
    }
    return VPPC_OK;
}

uint8_t *vppc_mem_ptr_slow(const VppcMemMap *VPPC_RESTRICT m, uint32_t ea, int is_write) {
    if (m->vm_fn != NULL && ea >= m->vm_lo && ea < m->vm_hi) {
        uint32_t pa = m->vm_fn(ea, is_write, m->vm_user);
        uint32_t off_vm = pa & m->mem1_mask;
        return (off_vm < m->mem1_size) ? (m->mem1 + off_vm) : NULL;
    }
    if (m->lc != NULL && (ea & 0xFFFC0000u) == 0xE0000000u) {
        return m->lc + (ea & m->lc_mask);
    }
    if (m->mem2 != NULL && ((ea & 0x3FFFFFFFu) >= 0x10000000u)) {
        uint32_t off2 = (ea & 0x3FFFFFFFu) - 0x10000000u;
        return (off2 < m->mem2_size) ? (m->mem2 + off2) : NULL;
    }
    uint32_t off1 = ea & m->mem1_mask;
    return (off1 < m->mem1_size) ? (m->mem1 + off1) : NULL;
}

void vppc_mem_shutdown(VppcMemMap *map) {
    if (!map) return;
    free_region(map->lc, map->vita_lc_uid);
    free_region(map->mem2, map->vita_mem2_uid);
    free_region(map->mem1, map->vita_mem1_uid);
    memset(map, 0, sizeof(*map));
    map->vita_mem1_uid = -1;
    map->vita_mem2_uid = -1;
    map->vita_lc_uid = -1;
}

void vppc_bswap16_buf(uint16_t *dst, const uint16_t *src, size_t count) {
    size_t i = 0;
#if VPPC_ARM_NEON
    const uint8_t *s8 = (const uint8_t *)src;
    uint8_t *d8 = (uint8_t *)dst;
    for (; i + 32u <= count; i += 32u) {
        const uint8_t *sp = s8 + i * 2u;
        uint8_t *dp = d8 + i * 2u;
        __builtin_prefetch(sp + 128u, 0, 0);
        uint8x16_t v0 = vld1q_u8(sp + 0u);
        uint8x16_t v1 = vld1q_u8(sp + 16u);
        uint8x16_t v2 = vld1q_u8(sp + 32u);
        uint8x16_t v3 = vld1q_u8(sp + 48u);
        v0 = vrev16q_u8(v0);
        v1 = vrev16q_u8(v1);
        v2 = vrev16q_u8(v2);
        v3 = vrev16q_u8(v3);
        vst1q_u8(dp + 0u,  v0);
        vst1q_u8(dp + 16u, v1);
        vst1q_u8(dp + 32u, v2);
        vst1q_u8(dp + 48u, v3);
    }
    for (; i + 8u <= count; i += 8u) {
        uint8x16_t v = vld1q_u8(s8 + i * 2u);
        vst1q_u8(d8 + i * 2u, vrev16q_u8(v));
    }
#endif
    for (; i < count; ++i) {
        dst[i] = vppc_bswap16(src[i]);
    }
}

void vppc_bswap32_buf(uint32_t *dst, const uint32_t *src, size_t count) {
    size_t i = 0;
#if VPPC_ARM_NEON
    const uint8_t *s8 = (const uint8_t *)src;
    uint8_t *d8 = (uint8_t *)dst;
    for (; i + 16u <= count; i += 16u) {
        const uint8_t *sp = s8 + i * 4u;
        uint8_t *dp = d8 + i * 4u;
        __builtin_prefetch(sp + 128u, 0, 0);
        uint8x16_t v0 = vld1q_u8(sp + 0u);
        uint8x16_t v1 = vld1q_u8(sp + 16u);
        uint8x16_t v2 = vld1q_u8(sp + 32u);
        uint8x16_t v3 = vld1q_u8(sp + 48u);
        v0 = vrev32q_u8(v0);
        v1 = vrev32q_u8(v1);
        v2 = vrev32q_u8(v2);
        v3 = vrev32q_u8(v3);
        vst1q_u8(dp + 0u,  v0);
        vst1q_u8(dp + 16u, v1);
        vst1q_u8(dp + 32u, v2);
        vst1q_u8(dp + 48u, v3);
    }
    for (; i + 4u <= count; i += 4u) {
        uint8x16_t v = vld1q_u8(s8 + i * 4u);
        vst1q_u8(d8 + i * 4u, vrev32q_u8(v));
    }
#endif
    for (; i < count; ++i) {
        dst[i] = vppc_bswap32(src[i]);
    }
}

void vppc_bswap64_buf(uint64_t *dst, const uint64_t *src, size_t count) {
    size_t i = 0;
#if VPPC_ARM_NEON
    const uint8_t *s8 = (const uint8_t *)src;
    uint8_t *d8 = (uint8_t *)dst;
    for (; i + 8u <= count; i += 8u) {
        const uint8_t *sp = s8 + i * 8u;
        uint8_t *dp = d8 + i * 8u;
        __builtin_prefetch(sp + 128u, 0, 0);
        uint8x16_t v0 = vld1q_u8(sp + 0u);
        uint8x16_t v1 = vld1q_u8(sp + 16u);
        uint8x16_t v2 = vld1q_u8(sp + 32u);
        uint8x16_t v3 = vld1q_u8(sp + 48u);
        v0 = vrev64q_u8(v0);
        v1 = vrev64q_u8(v1);
        v2 = vrev64q_u8(v2);
        v3 = vrev64q_u8(v3);
        vst1q_u8(dp + 0u,  v0);
        vst1q_u8(dp + 16u, v1);
        vst1q_u8(dp + 32u, v2);
        vst1q_u8(dp + 48u, v3);
    }
    for (; i + 2u <= count; i += 2u) {
        uint8x16_t v = vld1q_u8(s8 + i * 8u);
        vst1q_u8(d8 + i * 8u, vrev64q_u8(v));
    }
#endif
    for (; i < count; ++i) {
        dst[i] = vppc_bswap64(src[i]);
    }
}

void *vppc_memcpy_fast(void *dst, const void *src, size_t bytes) {
#if VPPC_VITA
    uintptr_t d = (uintptr_t)dst;
    uintptr_t s = (uintptr_t)src;
    uintptr_t diff = (d > s) ? (d - s) : (s - d);
    if (bytes >= 16384u && diff >= bytes && ((d | s) & 3u) == 0u) {
        if (sceDmacMemcpy(dst, src, bytes) == 0) {
            return dst;
        }
    }
#endif
    return memcpy(dst, src, bytes);
}
