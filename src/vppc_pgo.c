/* SPDX-License-Identifier: MIT */
#include "vitappc/vitappc_pgo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if VPPC_VITA
#include <psp2/io/stat.h>
#endif

#if defined(__GNUC__) || defined(__clang__)
#define VPPC_WEAK __attribute__((weak))
#else
#define VPPC_WEAK
#endif

#if defined(__GNUC__) || defined(__clang__)
struct gcov_info;
extern VPPC_WEAK void __gcov_info_to_gcda(const struct gcov_info *,
                                          void (*)(const char *, void *),
                                          void (*)(const void *, unsigned, void *),
                                          void *(*)(unsigned, void *),
                                          void *);
extern VPPC_WEAK void __gcov_filename_to_gcfn(const char *,
                                              void (*)(const void *, unsigned, void *),
                                              void *);

extern VPPC_WEAK const struct gcov_info *const __gcov_info_start[];
extern VPPC_WEAK const struct gcov_info *const __gcov_info_end[];

typedef struct VppcPgoStream {
    FILE    *file;
    uint32_t bytes;
    int      failed;
} VppcPgoStream;

static void pgo_write_cb(const void *data, unsigned bytes, void *ctx) {
    VppcPgoStream *s = (VppcPgoStream *)ctx;
    if (s->failed) return;
    if (fwrite(data, 1u, bytes, s->file) != bytes) {
        s->failed = 1;
    } else {
        s->bytes += (uint32_t)bytes;
    }
}

static void pgo_filename_cb(const char *name, void *ctx) {
    __gcov_filename_to_gcfn(name, pgo_write_cb, ctx);
}

static void *pgo_alloc_cb(unsigned bytes, void *ctx) {
    (void)ctx;
    return malloc(bytes);
}

static int pgo_runtime_available(void) {
    void (*volatile to_gcda)(const struct gcov_info *,
                             void (*)(const char *, void *),
                             void (*)(const void *, unsigned, void *),
                             void *(*)(unsigned, void *),
                             void *) = __gcov_info_to_gcda;
    void (*volatile to_gcfn)(const char *,
                             void (*)(const void *, unsigned, void *),
                             void *) = __gcov_filename_to_gcfn;
    const struct gcov_info *const *volatile start_p = __gcov_info_start;
    const struct gcov_info *const *volatile end_p = __gcov_info_end;
    return (to_gcda != NULL && to_gcfn != NULL &&
            start_p != NULL && end_p != NULL &&
            start_p != end_p) ? 1 : 0;
}
#endif

int vppc_pgo_is_generate_build(void) {
#if defined(__GNUC__) || defined(__clang__)
    return pgo_runtime_available();
#else
    return 0;
#endif
}

VppcResult vppc_pgo_checkpoint(const char *out_dir, uint32_t stage, VppcPgoStats *out_stats) {
    if (out_stats) {
        memset(out_stats, 0, sizeof(*out_stats));
        out_stats->stage = stage;
    }
#if defined(__GNUC__) || defined(__clang__)
    if (!pgo_runtime_available()) {
        (void)out_dir;
        if (out_stats) out_stats->ok = 1;
        return VPPC_OK;
    }
    if (!out_dir || !out_dir[0]) return VPPC_ERR_INVALID_ARG;
#if VPPC_VITA
    sceIoMkdir(out_dir, 0777);
#endif
    char final_path[256];
    char part_path[256];
    snprintf(final_path, sizeof(final_path), "%s/%03u.gcov", out_dir, stage);
    snprintf(part_path, sizeof(part_path), "%s/%03u.partial", out_dir, stage);

    VppcPgoStream st = { fopen(part_path, "wb"), 0u, 0 };
    uint32_t objects = 0u;
    if (!st.file) return VPPC_ERR_IO;

    static char io_buf[32 * 1024];
    setvbuf(st.file, io_buf, _IOFBF, sizeof(io_buf));

    for (const struct gcov_info *const *it = __gcov_info_start;
         it != __gcov_info_end && !st.failed; ++it) {
        __gcov_info_to_gcda(*it, pgo_filename_cb, pgo_write_cb, pgo_alloc_cb, &st);
        objects++;
    }

    if (fclose(st.file) != 0 || st.bytes == 0u) st.failed = 1;
    if (!st.failed && rename(part_path, final_path) != 0) st.failed = 1;
    if (st.failed) remove(part_path);

    if (out_stats) {
        out_stats->object_count = objects;
        out_stats->bytes_written = st.bytes;
        out_stats->ok = !st.failed;
    }
    return st.failed ? VPPC_ERR_IO : VPPC_OK;
#else
    (void)out_dir;
    if (out_stats) out_stats->ok = 1;
    return VPPC_OK;
#endif
}
