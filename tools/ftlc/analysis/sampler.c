// SPDX-License-Identifier: AGPL-3.0-only
// A profile without perf: link this file into the program. SAMPLES=<file> gets one program counter per millisecond of processor time.
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <ucontext.h>
static unsigned long pcs[1 << 20];
static int count;
static void tick(int s, siginfo_t* i, void* c) {
  (void)s; (void)i;
  int k = __atomic_fetch_add(&count, 1, __ATOMIC_RELAXED);
  if (k < 1 << 20) pcs[k] = ((ucontext_t*)c)->uc_mcontext.gregs[REG_RIP];
}
static void dump(void) {
  struct itimerval off = {{0, 0}, {0, 0}};
  setitimer(ITIMER_PROF, &off, 0);
  FILE* f = fopen(getenv("SAMPLES"), "w");
  for (int k = 0; f && k < count && k < 1 << 20; k++) fprintf(f, "%lx\n", pcs[k]);
  if (f) fclose(f);
  char name[4096], line[4096];
  snprintf(name, sizeof name, "%s.maps", getenv("SAMPLES"));
  FILE *in = fopen("/proc/self/maps", "r"), *out = fopen(name, "w");
  while (in && out && fgets(line, sizeof line, in)) fputs(line, out);
  if (out) fclose(out);
}
__attribute__((constructor)) static void start(void) {
  if (!getenv("SAMPLES")) return;
  struct sigaction a = {0};
  a.sa_sigaction = tick; a.sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK;
  sigaction(SIGPROF, &a, 0);
  atexit(dump);
  struct itimerval t = {{0, 1000}, {0, 1000}};
  setitimer(ITIMER_PROF, &t, 0);
}
