#pragma once

#include <cstdio>
#include <cstdlib>

#define HONGGUO_TEST_ASSERT(cond)                                                                  \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::fprintf(stderr, "HONGGUO_TEST_ASSERT failed: %s:%d %s\n", __FILE__, __LINE__, #cond); \
            std::abort();                                                                          \
        }                                                                                          \
    } while (0)
