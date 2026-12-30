/* Lookup tables, derived from Axoloti firmware axoloti_math.c (GPLv3) */
#include "axoloti_math.h"
int32_t sine2t[4097]; int16_t windowt[1025]; uint32_t pitcht[257]; uint16_t expt[256]; uint16_t logt[256];
#define PI 3.14159265358979f
void axoloti_math_init(void){
  int i;
  for(i=0;i<4097;i++){ double v=(double)INT32_MAX*sinf(i*2*PI/4096.0f); sine2t[i]=v>=2147483647.0?INT32_MAX:v<=-2147483648.0?INT32_MIN:(int32_t)v; }
  for(i=0;i<1025;i++) windowt[i]=(int16_t)(32767.0f*(0.5f-0.5f*cosf(i*2*PI/1024.0f)));
  for(i=0;i<257;i++){ double f=440.0*powf(2.0f,(float)((i-69.0-64.0)/12.0)); double phi=4.0*(double)(1<<30)*f/48000.0;
    if(phi>2147483648.0) phi=0x7FFFFFFF; pitcht[i]=(uint32_t)phi; }
  for(i=0;i<256;i++) expt[i]=(uint16_t)(pow(2.0,i/256.0)*32768.0);
  for(i=0;i<256;i++) logt[i]=(uint16_t)(0.5*log(1.0+i/256.0)/log(2.0)*32768.0);
}
/* CMSIS semantics: phase 0..0x7fffffff covers a full turn */
int32_t arm_sin_q31(int32_t x){ return sin_q31((int32_t)((uint32_t)x<<1)); }
int32_t arm_cos_q31(int32_t x){ return sin_q31((int32_t)(((uint32_t)x<<1)+0x40000000u)); }
