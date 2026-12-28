// SPDX-License-Identifier: AGPL-3.0-only
// The program of FTLC issue 543 with more functions. native: cc -DNATIVE; wasm: exports bench_*(calls, seed).
#include <math.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define EXPORT(n) EMSCRIPTEN_KEEPALIVE
#elif defined(__wasm__)
#define EXPORT(n) __attribute__((export_name(#n)))
#else
#define EXPORT(n) __attribute__((noinline))
#endif
#define B(F, e) EXPORT(bench_##F) double bench_##F(int n, double seed) { double s = 0.0; \
  for (int i = 1; i <= n; i++) { double x = seed + (double)i * 0.01, y = seed + (double)(i & 1023) * 0.001; (void)x; (void)y; s += e; } return s; }
B(log, log(x)) B(exp, exp(y)) B(sin, sin(x)) B(cos, cos(x)) B(tan, tan(x)) B(atan2, atan2(x, y + 1.0)) B(pow, pow(x, y))
B(sqrt, sqrt(x)) B(acos, acos(y * 0.5)) B(hypot, hypot(x, y)) B(nothing, x * y)
#if !defined(__wasm__)
#include <stdio.h>
#include <time.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; }
#define R(n) { double b = 1e9, v = 0; for (int k = 0; k < 7; k++) { double t = now(); v = bench_##n(1000000, S); t = now() - t; if (t < b) b = t; } printf("%-8s %8.2f ms  %.17g\n", #n, b, v); }
static volatile double S = 0.5;
int main(void) { R(log) R(exp) R(sin) R(cos) R(tan) R(atan2) R(pow) R(sqrt) R(acos) R(hypot) R(nothing) return 0; }
#endif
