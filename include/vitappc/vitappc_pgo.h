/* SPDX-License-Identifier: MIT */
#ifndef VITAPPC_PGO_H
#define VITAPPC_PGO_H

/* Turnkey dual-stage GCC Profile-Guided Optimization (PGO) exporter for PS Vita.
 * When built with VITAPPC_PGO=GENERATE (via cmake/VitaPPC_PGO.cmake), calling
 * vppc_pgo_checkpoint() atomically dumps all __gcov_info training counters to
 * `<out_dir>/<stage>.gcov`, which tools/vppc_merge_pgo.py converts into host .gcda files. */

#include "vitappc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VppcPgoStats {
    uint32_t stage;
    uint32_t object_count;
    uint32_t bytes_written;
    int      ok;
} VppcPgoStats;

/* Returns 1 if compiled with VITAPPC_PGO_GENERATE=1, else 0. */
int vppc_pgo_is_generate_build(void);

/* Atomically write GCC profile stream to `<out_dir>/<stage_03u>.gcov`.
 * No-op returning VPPC_OK when not compiled in GENERATE mode. */
VppcResult vppc_pgo_checkpoint(const char *out_dir, uint32_t stage, VppcPgoStats *out_stats);

#ifdef __cplusplus
}
#endif

#endif /* VITAPPC_PGO_H */
