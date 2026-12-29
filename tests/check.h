// The smallest thing that a test needs, so that no library has to be added.
#pragma once

#include <cstdio>
#include <cstdlib>

// Unlike assert, it also checks in a release build.
#define CHECK(condition)                                                   \
  do {                                                                     \
    if (!(condition)) {                                                    \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
      std::exit(EXIT_FAILURE);                                             \
    }                                                                      \
  } while (false)
