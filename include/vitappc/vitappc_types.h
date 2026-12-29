/* SPDX-License-Identifier: MIT */
#ifndef VITAPPC_TYPES_H
#define VITAPPC_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VITAPPC_VERSION_MAJOR 1
#define VITAPPC_VERSION_MINOR 0
#define VITAPPC_VERSION_PATCH 0

#if defined(__vita__) || defined(VITA)
#define VPPC_VITA 1
#else
#define VPPC_VITA 0
#endif

#if (defined(__ARM_NEON) || defined(__ARM_NEON__)) && !defined(VITAPPC_FORCE_SCALAR)
#define VPPC_ARM_NEON 1
#include <arm_neon.h>
#else
#define VPPC_ARM_NEON 0
#endif

#if defined(_MSC_VER) && !defined(__clang__)
#define VPPC_INLINE static __forceinline
#define VPPC_NOINLINE __declspec(noinline)
#define VPPC_COLD
#define VPPC_HOT
#define VPPC_LIKELY(x) (x)
#define VPPC_UNLIKELY(x) (x)
#define VPPC_RESTRICT __restrict
#else
#define VPPC_INLINE static inline __attribute__((always_inline))
#define VPPC_NOINLINE __attribute__((noinline))
#define VPPC_COLD __attribute__((cold))
#define VPPC_HOT __attribute__((hot))
#define VPPC_LIKELY(x) __builtin_expect(!!(x), 1)
#define VPPC_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define VPPC_RESTRICT __restrict__
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum VppcResult {
    VPPC_OK = 0,
    VPPC_ERR_INVALID_ARG = -1,
    VPPC_ERR_NO_MEM = -2,
    VPPC_ERR_RANGE = -3,
    VPPC_ERR_IO = -4,
    VPPC_ERR_UNSUPPORTED = -5
} VppcResult;

/* Standard Vita Cortex-A9 user core roles (cores 0..2; core 3 is OS-shared). */
typedef enum VppcCoreRole {
    VPPC_CORE_RENDER = 0,  /* Core 0: Display / SceGxm submit & main render */
    VPPC_CORE_CPU    = 1,  /* Core 1: Recompiled PowerPC guest CPU thread   */
    VPPC_CORE_ASYNC  = 2   /* Core 2: GPU command recorder / Audio / I/O    */
} VppcCoreRole;

#ifdef __cplusplus
}
#endif

#endif /* VITAPPC_TYPES_H */
