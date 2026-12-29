/* SPDX-License-Identifier: MIT */
#ifndef VITAPPC_SCHED_H
#define VITAPPC_SCHED_H

/* PS Vita 3-core affinity helpers, ScePower clock setup, PowerPC timebase conversion,
 * and lightweight microsecond cycle-budget profiling for static recompilations. */

#include "vitappc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VPPC_TB_FREQ_GC   40500000ull   /* GameCube Gekko timebase (40.5 MHz)  */
#define VPPC_TB_FREQ_WII  60750000ull   /* Wii Broadway timebase (60.75 MHz)   */
#define VPPC_TB_FREQ_PS3  79800000ull   /* PS3 Cell PPU timebase (79.8 MHz)    */

/* Request maximum stock Vita clocks (444 MHz CPU / 222 MHz BUS / 222 MHz GPU / 166 MHz XBAR). */
void vppc_power_boost_clocks(void);

/* Convert VppcCoreRole (0..2) to Vita SceKernelThread cpuAffinityMask (0x10000 << core). */
uint32_t vppc_core_affinity_mask(VppcCoreRole core);

/* Pin the calling thread to a specific Vita user core (no-op on non-Vita hosts). */
VppcResult vppc_thread_pin_current(VppcCoreRole core);

/* Monotonic microsecond clock (sceKernelGetProcessTimeWide on Vita, CLOCK_MONOTONIC on host). */
uint64_t vppc_time_us(void);

/* Convert monotonic time to PowerPC timebase ticks for GC / Wii / PS3 guest code. */
uint64_t vppc_timebase_ticks(uint64_t tb_freq_hz);

/* Lightweight rolling frame-phase profiler (zero heap allocation). */
typedef struct VppcFrameProf {
    uint64_t frames;
    uint64_t acc_cpu_us;
    uint64_t acc_gpu_us;
    uint64_t acc_swap_us;
    uint64_t max_frame_us;
    uint64_t last_report_us;
    float    avg_cpu_ms;
    float    avg_gpu_ms;
    float    avg_swap_ms;
    float    avg_fps;
} VppcFrameProf;

void vppc_prof_init(VppcFrameProf *p);
void vppc_prof_record(VppcFrameProf *p, uint64_t cpu_us, uint64_t gpu_us, uint64_t swap_us);
/* Updates rolling averages every `window_frames` frames and returns 1 when refreshed. */
int  vppc_prof_tick(VppcFrameProf *p, uint32_t window_frames);

#ifdef __cplusplus
}
#endif

#endif /* VITAPPC_SCHED_H */
