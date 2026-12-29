/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc.h"
#include <stdio.h>

#if VPPC_VITA
#include <psp2/kernel/processmgr.h>
#endif

static void demo_guest_fn(void *ctx) {
    uint32_t *counter = (uint32_t *)ctx;
    (*counter) += 7u;
}

int main(void) {
    vppc_power_boost_clocks();
    vppc_thread_pin_current(VPPC_CORE_CPU);

    VppcMemConfig mcfg = {0};
    mcfg.mem1_size = 24u * 1024u * 1024u;
    mcfg.lc_size   = 16u * 1024u;
    VppcMemMap mem;
    if (vppc_mem_init(&mem, &mcfg) != VPPC_OK) {
        return 1;
    }

    VppcDispatchTable disp;
    VppcCallCache icache;
    vppc_dispatch_init(&disp, 0x80000000u, 4u * 1024u * 1024u);
    vppc_icache_reset(&icache);
    vppc_dispatch_set(&disp, 0x80003100u, demo_guest_fn);

    uint32_t counter = 0u;
    VppcGuestFn fn = vppc_dispatch_lookup_cached(&disp, &icache, 0x80003100u);
    if (fn) fn(&counter);

    vppc_ps_t a = vppc_ps_make(2.0f, 3.0f);
    vppc_ps_t b = vppc_ps_make(4.0f, 5.0f);
    vppc_ps_t c = vppc_ps_madd(a, b, vppc_ps_splat(1.0f));

    printf("VitaPPC quickstart: counter=%u ps=(%.1f, %.1f) tb=%llu\n",
           counter, vppc_ps_lo(c), vppc_ps_hi(c),
           (unsigned long long)vppc_timebase_ticks(VPPC_TB_FREQ_GC));

    vppc_dispatch_shutdown(&disp);
    vppc_mem_shutdown(&mem);
#if VPPC_VITA
    sceKernelExitProcess(0);
#endif
    return 0;
}
