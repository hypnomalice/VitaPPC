/* SPDX-License-Identifier: MIT */
#if !defined(__vita__) && !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include "vitappc/vitappc_sched.h"
#include <string.h>

#if VPPC_VITA
#include <psp2/power.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

void vppc_power_boost_clocks(void) {
#if VPPC_VITA
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
#endif
}

uint32_t vppc_core_affinity_mask(VppcCoreRole core) {
    switch (core) {
    case VPPC_CORE_RENDER: return 0x10000u; /* CPU 0 */
    case VPPC_CORE_CPU:    return 0x20000u; /* CPU 1 */
    case VPPC_CORE_ASYNC:  return 0x40000u; /* CPU 2 */
    default:               return 0x70000u; /* Any user core */
    }
}

VppcResult vppc_thread_pin_current(VppcCoreRole core) {
#if VPPC_VITA
    int rc = sceKernelChangeThreadCpuAffinityMask(SCE_KERNEL_THREAD_ID_SELF,
                                                  (int)vppc_core_affinity_mask(core));
    return (rc >= 0) ? VPPC_OK : VPPC_ERR_UNSUPPORTED;
#else
    (void)core;
    return VPPC_OK;
#endif
}

uint64_t vppc_time_us(void) {
#if VPPC_VITA
    return (uint64_t)sceKernelGetProcessTimeWide();
#elif defined(_WIN32)
    static LARGE_INTEGER freq = {0};
    LARGE_INTEGER now;
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    uint64_t q = (uint64_t)now.QuadPart;
    uint64_t f = (uint64_t)freq.QuadPart;
    return (f != 0ull) ? ((q / f) * 1000000ull + ((q % f) * 1000000ull) / f) : 0ull;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ull + (uint64_t)(ts.tv_nsec / 1000l);
#endif
}

uint64_t vppc_timebase_ticks(uint64_t tb_freq_hz) {
    uint64_t us = vppc_time_us();
    uint64_t sec = us / 1000000ull;
    uint64_t rem = us % 1000000ull;
    return sec * tb_freq_hz + (rem * tb_freq_hz) / 1000000ull;
}

void vppc_prof_init(VppcFrameProf *p) {
    if (!p) return;
    memset(p, 0, sizeof(*p));
    p->last_report_us = vppc_time_us();
}

void vppc_prof_record(VppcFrameProf *p, uint64_t cpu_us, uint64_t gpu_us, uint64_t swap_us) {
    if (!p) return;
    uint64_t tot = cpu_us + gpu_us + swap_us;
    p->frames++;
    p->acc_cpu_us += cpu_us;
    p->acc_gpu_us += gpu_us;
    p->acc_swap_us += swap_us;
    if (tot > p->max_frame_us) p->max_frame_us = tot;
}

int vppc_prof_tick(VppcFrameProf *p, uint32_t window_frames) {
    if (!p || window_frames == 0u || p->frames < window_frames) return 0;
    uint64_t now = vppc_time_us();
    uint64_t elapsed = (now > p->last_report_us) ? (now - p->last_report_us) : 1ull;
    float inv = 1.0f / (float)p->frames;
    p->avg_cpu_ms  = ((float)p->acc_cpu_us * inv) * 0.001f;
    p->avg_gpu_ms  = ((float)p->acc_gpu_us * inv) * 0.001f;
    p->avg_swap_ms = ((float)p->acc_swap_us * inv) * 0.001f;
    p->avg_fps     = ((float)p->frames * 1000000.0f) / (float)elapsed;
    p->frames = 0;
    p->acc_cpu_us = 0;
    p->acc_gpu_us = 0;
    p->acc_swap_us = 0;
    p->max_frame_us = 0;
    p->last_report_us = now;
    return 1;
}
