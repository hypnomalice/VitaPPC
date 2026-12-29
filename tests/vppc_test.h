/* SPDX-License-Identifier: MIT */
#ifndef VPPC_TEST_H
#define VPPC_TEST_H

#include <stdio.h>
#include <stdlib.h>

#define VPPC_CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        exit(1); \
    } \
} while (0)

#endif
