// SPDX-License-Identifier: AGPL-3.0-only
// Patch 0004: are the bits of the quick sin, cos, atan, atan2, asin, acos those of FTLC's versions with the instruction?
//     maths_cut.py <math_trig2.c> > cut.h; cc -O2 -mfma -ffp-contract=off -DSEED=1 -w maths.c -lm -lpthread; a.out <arguments> <threads>
// Needs a processor with a fused multiply-add (-mfma is for x86-64). The table: share of slow calls (different results).
#define _GNU_SOURCE
#include <math.h>
#include <fenv.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
static _Thread_local long slow_calls;
#define __builtin_ftl_fma __builtin_fma
#define __FTL_SW_FMA __builtin_fma
#define __builtin_ftl_isa() 512
#define __FTL_IF_FMA(a,b) a
#define __FTL_FMA_DISPATCH(R,name,P,A,hw,sw) static R hw_##name P { return hw; } static R q_##name P { return sw; }
#define __FTL_FE_UNDERFLOW FE_UNDERFLOW
#define __ftl_fma_hw 2
#define __ftl_fma_check() 2
#define sincos sincos_rt
static double __ftl_tiny(double x){return x;} static int __ftl_directed(void){return 0;}
static int __ftl_nearest_begin(void){return 0;} static void __ftl_nearest_end(int m){(void)m;}
static double __ftl_qnan_invalid(void){return NAN;}
#include "cut.h"
__FTL_FMA_DISPATCH(double, asin, (double x), (x), __ftl_asin_x(x, 1), __FTL_ASIN_OTHER(x, 0))
__FTL_FMA_DISPATCH(double, acos, (double x), (x), __ftl_acos_x(x, 1), __FTL_ASIN_OTHER(x, 1))
static double hs(double x){double c;return __ftl_sincos_hw(x,2,&c);} static double qs(double x){double c;return __ftl_sincos_quick(x,2,&c);}
static double hc(double x){double c;__ftl_sincos_hw(x,2,&c);return c;} static double qc(double x){double c;__ftl_sincos_quick(x,2,&c);return c;}
typedef double (*F)(double);
static const struct {const char*n;F h,q;} T[]={{"sin",hw_sin,q_sin},{"cos",hw_cos,q_cos},{"sincos.s",hs,qs},{"sincos.c",hc,qc},{"atan",hw_atan,q_atan},{"asin",hw_asin,q_asin},{"acos",hw_acos,q_acos}};
enum {NF=7};
static unsigned long rnd(unsigned long*s){unsigned long z=(*s+=0x9e3779b97f4a7c15UL);z=(z^z>>30)*0xbf58476d1ce4e5b9UL;z=(z^z>>27)*0x94d049bb133111ebUL;return z^z>>31;}
static double D(unsigned long b){double d;memcpy(&d,&b,8);return d;} static unsigned long U(double d){unsigned long b;memcpy(&b,&d,8);return b;}
static int same(double a,double b){return U(a)==U(b)||(a!=a&&b!=b);}
static double uni(unsigned long*s){return (rnd(s)>>11)*0x1p-53;}
enum {KINDS=7}; static const char*KN[]={"any bits","uniform +-7","log 2^-30..2^20","near k pi/128","exact k pi/n","uniform +-1","decimal"};
static double arg(int k,unsigned long*s){ unsigned long r=rnd(s); double sg=r&1?-1:1; switch(k){
 case 0:return D(rnd(s)); case 1:return sg*7*uni(s); case 2:return sg*ldexp(1+uni(s),(int)(r>>8)%50-30);
 case 3:{double b=(double)((long)((r>>8)%600000))*(M_PI/128);return sg*D(U(b)+(long)(rnd(s)%2001)-1000);}
 case 4:{int n=(int)((r>>40)%360)+1;return sg*(double)((r>>8)%2000)*M_PI/n;}
 case 5:return sg*uni(s); default:return sg*(double)((r>>8)%100000)/(double[]){1,10,100,1000,10000,1e5,1e6,1e7}[(r>>60)&7];}}
static long N; static long bad[NF+1][KINDS],slow[NF+1][KINDS],tot; static pthread_mutex_t mu=PTHREAD_MUTEX_INITIALIZER;
static void fail(const char*n,int k,double x,double y,double h,double q){static int c;if(c++<20)printf("BAD %s [%s] %a %a: %a %a\n",n,KN[k],x,y,h,q);}
static void*run(void*p){unsigned long s=(unsigned long)p*0x1234567891UL+SEED;
 for(int k=0;k<KINDS;k++)for(int f=0;f<=NF;f++){long b=0;slow_calls=0;for(long i=0;i<N;i++){double x=arg(k,&s),h,q,y=0;
  if(f<NF){h=T[f].h(x);q=T[f].q(x);}else{y=arg(k,&s);if(!(i&7))y=x*(1+(double)(rnd(&s)%9-4)*0x1p-52);if((i&7)==1)y=x*((rnd(&s)%130)/64.0);h=hw_atan2(x,y);q=q_atan2(x,y);}
  if(!same(h,q)){b++;pthread_mutex_lock(&mu);fail(f<NF?T[f].n:"atan2",k,x,y,h,q);pthread_mutex_unlock(&mu);}}
  pthread_mutex_lock(&mu);bad[f][k]+=b;slow[f][k]+=slow_calls;pthread_mutex_unlock(&mu);}
 return 0;}
int main(int c,char**v){N=atol(v[1]);int nt=atoi(v[2]);pthread_t t[64];for(long i=0;i<nt;i++)pthread_create(t+i,0,run,(void*)(i+1));for(int i=0;i<nt;i++)pthread_join(t[i],0);
 static const double E[]={0,-0.0,1,-1,0.5,2,3,0x1p-1074,0x1p-1022,-0x1p-1022,0x1p-27,0x1p-26,0x1p-4,0x1p14,0x1p16,0x1.fffffffffffffp1023,INFINITY,-INFINITY,NAN,M_PI,M_PI_2,M_PI_4,0x1.fffffffffffffp-1,0x1p53,0x1p54,0x1p-54,0x1p-900,0x1p900};
 int ne=sizeof E/sizeof*E,be=0;for(int i=0;i<ne;i++){for(int f=0;f<NF;f++)if(!same(T[f].h(E[i]),T[f].q(E[i])))be++,fail(T[f].n,0,E[i],0,T[f].h(E[i]),T[f].q(E[i]));for(int j=0;j<ne;j++)if(!same(hw_atan2(E[i],E[j]),q_atan2(E[i],E[j])))be++,fail("atan2",0,E[i],E[j],hw_atan2(E[i],E[j]),q_atan2(E[i],E[j]));}
 printf("%ld arguments of each kind; special values: %d differ\n%-10s",N*nt,be,"slow, %");for(int k=0;k<KINDS;k++)printf("%18s",KN[k]);puts("");int all=be;
 for(int f=0;f<=NF;f++){printf("%-10s",f<NF?T[f].n:"atan2");for(int k=0;k<KINDS;k++){printf("%11.3f (%ld)",100.0*slow[f][k]/(N*nt),bad[f][k]);all+=bad[f][k]!=0;}puts("");}
 puts(all?"DIFFERENT":"all bits are the same");return all!=0;}
