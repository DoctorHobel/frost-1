/* SPDX-License-Identifier: MPL-2.0
 * Aus ZENITH-1 übernommen: libc-Teile für den Browser-Emulator (clang wasm32, ohne Emscripten). */
#pragma once
typedef long time_t;
struct timespec { long tv_sec; long tv_nsec; };
#define CLOCK_MONOTONIC 1
int clock_gettime(int c, struct timespec *t);
