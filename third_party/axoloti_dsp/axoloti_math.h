/* Portable replacement for the Axoloti firmware header (derived from GPLv3 axoloti_math.h). */
#pragma once
#include <stdint.h>
#include <math.h>
#include "axoloti_defines.h"
#ifdef _MSC_VER
#define __attribute__(x)
#endif
#ifdef __cplusplus
extern "C" {
#endif
extern int32_t sine2t[4097]; extern int16_t windowt[1025]; extern uint32_t pitcht[257];
extern uint16_t expt[256]; extern uint16_t logt[256];
void axoloti_math_init(void);
int32_t arm_sin_q31(int32_t x); int32_t arm_cos_q31(int32_t x);
#ifdef __cplusplus
}
#endif
static __inline int32_t ___SMMUL(int32_t a,int32_t b){return (int32_t)(((int64_t)a*b)>>32);}
static __inline int32_t ___SMMLA(int32_t a,int32_t b,int32_t c){return (int32_t)((uint32_t)c+(uint32_t)___SMMUL(a,b));}
/* SMMLS subtracts the full 64-bit product before truncating */
static __inline int32_t ___SMMLS(int32_t a,int32_t b,int32_t c){return (int32_t)((((uint64_t)(uint32_t)c<<32)-(uint64_t)((int64_t)a*b))>>32);}
static __inline int32_t __SSAT(int32_t x,int n){int32_t m=(int32_t)((1u<<(n-1))-1);return x>m?m:x<-m-1?-m-1:x;}
static __inline int32_t __USAT(int32_t x,int n){int32_t m=(int32_t)((1u<<n)-1);return x<0?0:x>m?m:x;}
static __inline uint32_t mtof48k_ext_q31(int32_t pitch){int32_t p=__SSAT(pitch,29);int32_t i=p>>21;int32_t f=(p&0x1FFFFF)<<10;
 int64_t dummy=0;(void)dummy;{int32_t r=___SMMUL((int32_t)pitcht[128+i],INT32_MAX-f);r=___SMMLA((int32_t)pitcht[129+i],f,r);return (uint32_t)r<<1;}}
static __inline uint32_t mtof48k_q31(int32_t pitch){return mtof48k_ext_q31(__SSAT(pitch,28));}
static __inline int32_t sin_q31(int32_t ph){uint32_t p=(uint32_t)ph;uint32_t i=p>>20;int32_t f=(p&0xfffff)<<11;
 int32_t r=___SMMUL(sine2t[i],INT32_MAX-f);r=___SMMLA(sine2t[i+1],f,r);return (int32_t)((uint32_t)r<<1);}
#define SINE2TINTERP(phase,output) output=sin_q31(phase);
#define MTOF(p,f) f=mtof48k_q31(p);
