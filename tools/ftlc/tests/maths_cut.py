#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""maths_cut.py <math_trig2.c of FTLC with patch 0004>: the functions maths.c compares, with a count of calls of the slow versions."""
import re
import sys
s=open(sys.argv[1]).read()
a=s.index('struct __ftl_d2 { double lo, hi; };'); b=s.index('__FTL_FMA_DISPATCH(double, asin,')
t=s[a:b].replace('#if defined(__wasm__)','#if 1')
i=t.index('__attribute__((always_inline)) static const double* __ftl_cbrtf_coeffs'); j=t.index('static struct __ftl_d2 __ftl_asin_root')
t=t[:i]+t[j:]
t=re.sub(r'(static double __ftl_(?:sincos|atan2|asin)_slow\([^)]*\) \{)',r'\1 slow_calls++;',t)
print(t)
