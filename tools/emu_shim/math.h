/* SPDX-License-Identifier: MPL-2.0
 * Aus ZENITH-1 übernommen: libc-Teile für den Browser-Emulator (clang wasm32, ohne Emscripten). */
#pragma once
static inline float fabsf(float x) { return __builtin_fabsf(x); }
static inline double fabs(double x) { return __builtin_fabs(x); }
double log10(double x);
