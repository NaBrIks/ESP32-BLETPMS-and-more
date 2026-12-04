// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
struct timeval { int64_t tv_sec{}, tv_usec{}; };
int gettimeofday(timeval *, void *);
