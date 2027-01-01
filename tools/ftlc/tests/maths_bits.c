// SPDX-License-Identifier: AGPL-3.0-only
// Prints hashes of the results of the maths library on the same arguments. FTLC's program for WebAssembly must print what its
// program for a processor with a fused multiply-add prints. maths.c compares the code; this compares what the compiler made of it.
//     a.out [arguments of each kind]
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned long long u64;
static u64 state;
static u64 rnd(void) { u64 z = (state += 0x9e3779b97f4a7c15ULL); z = (z ^ z >> 30) * 0xbf58476d1ce4e5b9ULL; z = (z ^ z >> 27) * 0x94d049bb133111ebULL; return z ^ z >> 31; }
static double from(u64 b) { double d; memcpy(&d, &b, 8); return d; }
static u64 bits(double d) { u64 b; if (d != d) return 0x7ff8000000000000ULL; memcpy(&b, &d, 8); return b; }
static double uniform(void) { return (double)(rnd() >> 11) * 0x1p-53; }
enum { KINDS = 6, PARTS = 8 };
static const char* const kind_name[KINDS] = {"any-bits", "uniform-7", "exponents", "near-k-pi/128", "uniform-1", "decimal"};
static double argument(int k) {
  static const double tens[8] = {1, 10, 100, 1000, 1e4, 1e5, 1e6, 1e7};
  u64 r = rnd(); double s = r & 1 ? -1 : 1;
  switch (k) {
    case 0: return from(rnd());
    case 1: return s * 7 * uniform();
    case 2: return s * (1 + uniform()) * from((u64)((int)(r >> 8 & 63) - 40 + 1023) << 52);
    case 3: return s * from(bits((double)((r >> 8) % 600000) * (0x1.921fb54442d18p+1 / 128)) + rnd() % 2001 - 1000);
    case 4: return s * uniform();
    default: return s * (double)((r >> 8) % 100000) / tens[r >> 61];
  }
}
#define ONE(f) static double do_##f(double x, double y) { (void)y; return f(x); }
#define TWO(f) static double do_##f(double x, double y) { return f(x, y); }
ONE(sin) ONE(cos) ONE(tan) ONE(atan) ONE(asin) ONE(acos) ONE(log) ONE(exp) ONE(sqrt) ONE(cbrt) ONE(sinh) ONE(tanh) TWO(atan2) TWO(pow) TWO(hypot) TWO(fmod)
static double do_sincos(double x, double y) { (void)y; return sin(x) * 3 + cos(x); }
static double do_fma(double x, double y) { return fma(x, y, x * 0.3 - y); }
static const struct { const char* name; double (*f)(double, double); } list[] = {
#define F(f) {#f, do_##f}
  F(sin), F(cos), F(sincos), F(tan), F(atan), F(asin), F(acos), F(atan2), F(log), F(exp), F(pow), F(sqrt), F(cbrt), F(hypot), F(sinh), F(tanh), F(fmod), F(fma)};
int main(int argc, char** argv) {
  long n = argc > 1 ? atol(argv[1]) : 200000;
  for (unsigned i = 0; i < sizeof list / sizeof *list; i++)
    for (int k = 0; k < KINDS; k++) {
      printf("%s %s", list[i].name, kind_name[k]);
      for (int p = 0; p < PARTS; p++) {
        u64 h = 0; state = (u64)(k * 100 + p) * 0x123456789ULL;
        for (long j = 0; j < n / PARTS; j++) { double x = argument(k), y = argument(k); h = (h ^ bits(list[i].f(x, y))) * 0x100000001b3ULL; h ^= h >> 29; }
        printf(" %08x", (unsigned)(h >> 16));
      }
      puts("");
    }
  return 0;
}
