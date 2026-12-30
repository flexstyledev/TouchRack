#pragma once

#include <cstdlib>
#include <iostream>

// Deliberately independent of NDEBUG, so Release test builds evaluate
// every check, including checks with side effects and checks in callbacks.
// A failure reports its location and expression and returns a nonzero
// process exit code to CTest.
#define TR_TEST_CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << ':' << __LINE__ \
                  << ": check failed: " << #condition << '\n'; \
        std::exit(EXIT_FAILURE); \
    } \
} while (false)
