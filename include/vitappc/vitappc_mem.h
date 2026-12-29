/* SPDX-License-Identifier: MIT */
#ifndef VITAPPC_MEM_H
#define VITAPPC_MEM_H

#include "vitappc_types.h"
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Single-instruction ARMv7 REV / REV16 big-endian scalar helpers ---- */

VPPC_INLINE uint16_t vppc_bswap16(uint16_t v) {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap16(v);
#else
    return (uint16_t)((v >> 8) | (v << 8));
#endif
}

VPPC_INLINE uint32_t vppc_bswap32(uint32_t v) {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap32(v);
#else
    return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
           ((v & 0x00FF0000u) >> 8)  | ((v & 0xFF000000u) >> 24);
#endif
}

VPPC_INLINE uint64_t vppc_bswap64(uint64_t v) {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap64(v);
#else
    return ((uint64_t)vppc_bswap32((uint32_t)(v & 0xFFFFFFFFu)) << 32) |
           (uint64_t)vppc_bswap32((uint32_t)(v >> 32));
#endif
}

VPPC_INLINE uint16_t vppc_be16_load(const void *p) {
    uint16_t v;
    memcpy(&v, p, sizeof(v));
    return vppc_bswap16(v);
}

VPPC_INLINE uint32_t vppc_be32_load(const void *p) {
    uint32_t v;
    memcpy(&v, p, sizeof(v));
    return vppc_bswap32(v);
}

VPPC_INLINE uint64_t vppc_be64_load(const void *p) {
    uint64_t v;
    memcpy(&v, p, sizeof(v));
    return vppc_bswap64(v);
}

VPPC_INLINE float vppc_bef32_load(const void *p) {
    uint32_t u = vppc_be32_load(p);
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

VPPC_INLINE double vppc_bef64_load(const void *p) {
    uint64_t u = vppc_be64_load(p);
    double d;
    memcpy(&d, &u, sizeof(d));
    return d;
}

VPPC_INLINE void vppc_be16_store(void *p, uint16_t v) {
    uint16_t s = vppc_bswap16(v);
    memcpy(p, &s, sizeof(s));
}

VPPC_INLINE void vppc_be32_store(void *p, uint32_t v) {
    uint32_t s = vppc_bswap32(v);
    memcpy(p, &s, sizeof(s));
}

VPPC_INLINE void vppc_be64_store(void *p, uint64_t v) {
    uint64_t s = vppc_bswap64(v);
    memcpy(p, &s, sizeof(s));
}

VPPC_INLINE void vppc_bef32_store(void *p, float f) {
    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    vppc_be32_store(p, u);
}

VPPC_INLINE void vppc_bef64_store(void *p, double d) {
    uint64_t u;
    memcpy(&u, &d, sizeof(u));
    vppc_be64_store(p, u);
}

/* ---- Compact 32-bit PowerPC Guest Memory Map (GC / Wii / PS3-32) ---- */

typedef uint32_t (*VppcVmTranslateFn)(uint32_t guest_ea, int is_write, void *user_data);

typedef struct VppcMemConfig {
    uint32_t mem1_size;        /* e.g. 24 MiB (GC/Wii) or custom flat arena size */
    uint32_t mem2_size;        /* e.g. 64 MiB (Wii) or 0 (GC / flat)             */
    uint32_t lc_size;          /* Locked cache e.g. 16 KiB..256 KiB, or 0        */
    uint32_t mem1_mask;        /* Power-of-two mask (0 -> auto from mem1_size)   */
    uint32_t vm_lo;            /* Optional SW-TLB range start (0 -> disabled)    */
    uint32_t vm_hi;            /* Optional SW-TLB range end (exclusive)          */
    VppcVmTranslateFn vm_fn;   /* Optional SW-TLB callback                       */
    void *vm_user;
} VppcMemConfig;

typedef struct VppcMemMap {
    uint8_t *mem1;             /* Aligned backing buffer for MEM1 / primary RAM  */
    uint8_t *mem2;             /* Optional MEM2 backing buffer                   */
    uint8_t *lc;               /* Optional Locked Cache (0xE0000000) backing     */
    uint32_t mem1_size;
    uint32_t mem2_size;
    uint32_t lc_size;
    uint32_t mem1_mask;
    uint32_t lc_mask;
    uint32_t vm_lo;
    uint32_t vm_hi;
    VppcVmTranslateFn vm_fn;
    void *vm_user;
    int32_t vita_mem1_uid;     /* SceUID memblock on Vita, or -1                 */
    int32_t vita_mem2_uid;
    int32_t vita_lc_uid;
} VppcMemMap;

VppcResult vppc_mem_init(VppcMemMap *map, const VppcMemConfig *cfg);
void vppc_mem_shutdown(VppcMemMap *map);

/* Fast-path guest EA -> host pointer for GC/Wii 0x80000000/0xC0000000 + optional LC/VM. */
VPPC_INLINE uint8_t *vppc_mem_ptr(const VppcMemMap *VPPC_RESTRICT m, uint32_t ea, int is_write) {
    if (VPPC_UNLIKELY(m->vm_fn != NULL && ea >= m->vm_lo && ea < m->vm_hi)) {
        uint32_t pa = m->vm_fn(ea, is_write, m->vm_user);
        uint32_t off_vm = pa & m->mem1_mask;
        return VPPC_LIKELY(off_vm < m->mem1_size) ? (m->mem1 + off_vm) : NULL;
    }
    if (VPPC_UNLIKELY(m->lc != NULL && (ea & 0xFFFC0000u) == 0xE0000000u)) {
        return m->lc + (ea & m->lc_mask);
    }
    if (VPPC_UNLIKELY(m->mem2 != NULL && ((ea & 0x3FFFFFFFu) >= 0x10000000u))) {
        uint32_t off2 = (ea & 0x3FFFFFFFu) - 0x10000000u;
        if (VPPC_LIKELY(off2 < m->mem2_size)) {
            return m->mem2 + off2;
        }
        return NULL;
    }
    uint32_t off1 = ea & m->mem1_mask;
    if (VPPC_UNLIKELY(off1 >= m->mem1_size)) {
        return NULL;
    }
    return m->mem1 + off1;
}

/* Zero-branch fast path for guaranteed MEM1 / stack accesses (0x80000000..0x817FFFFF). */
VPPC_INLINE uint8_t *vppc_mem_fast_ptr(const VppcMemMap *VPPC_RESTRICT m, uint32_t ea) {
    return m->mem1 + (ea & m->mem1_mask);
}

/* ---- NEON-accelerated bulk big-endian & DMA memory utilities ---- */

void vppc_bswap16_buf(uint16_t *dst, const uint16_t *src, size_t count);
void vppc_bswap32_buf(uint32_t *dst, const uint32_t *src, size_t count);
void vppc_bswap64_buf(uint64_t *dst, const uint64_t *src, size_t count);

/* Uses sceDmacMemcpy on Vita for >=16 KiB aligned copies, else standard memcpy. */
void *vppc_memcpy_fast(void *dst, const void *src, size_t bytes);

#ifdef __cplusplus
}
#endif

#endif /* VITAPPC_MEM_H */
