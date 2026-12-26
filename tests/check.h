/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>

inline int failures = 0;
inline int checks   = 0;

#define CHECK(condition)                                                \
    do {                                                                \
        ++checks;                                                       \
        if (!(condition) && ++failures <= 20) {                         \
            std::printf("%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        }                                                               \
    } while (false)

#define CHECK_NEAR(value, expected, tolerance)                                                              \
    do {                                                                                                    \
        ++checks;                                                                                           \
        const double found_ = (value);                                                                      \
        if (!(std::abs(found_ - (expected)) <= (tolerance)) && ++failures <= 20) {                          \
            std::printf("%s:%d: %s is %g, not %g\n", __FILE__, __LINE__, #value, found_, double(expected)); \
        }                                                                                                   \
    } while (false)

inline int finish()
{
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
