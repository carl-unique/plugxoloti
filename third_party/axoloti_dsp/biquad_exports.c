/* The firmware defines these as static functions in a header; export them for JIT modules. */
#include "axoloti_filters.h"
void plx_biquad_clearstate(biquad_state*s){biquad_clearstate(s);}
void plx_biquad_dsp(biquad_state*s,biquad_coefficients*c,const int32_t*i,int32_t*o){biquad_dsp(s,c,i,o);}
void plx_biquad_lp_coefs(biquad_coefficients*c,uint32_t w,uint32_t q){biquad_lp_coefs(c,w,q);}
void plx_biquad_bp_coefs(biquad_coefficients*c,uint32_t w,uint32_t q){biquad_bp_coefs(c,w,q);}
void plx_biquad_hp_coefs(biquad_coefficients*c,uint32_t w,uint32_t q){biquad_hp_coefs(c,w,q);}
