// C environment every module is compiled against: the Axoloti patch API, expressed portably.
#pragma once
inline const char* const kPrelude = R"PRE(
typedef signed char int8_t; typedef unsigned char uint8_t; typedef short int16_t; typedef unsigned short uint16_t;
typedef int int32_t; typedef unsigned int uint32_t; typedef long long int64_t; typedef unsigned long long uint64_t;
typedef unsigned long long size_t; typedef long long intptr_t; typedef unsigned long long uintptr_t;
typedef int32_t q31_t; typedef int16_t q15_t; typedef int8_t q7_t; typedef int64_t q63_t; typedef float float32_t;
typedef unsigned int uint; typedef uint8_t midi_device_t;
#define bool _Bool
#define true 1
#define false 0
#define NULL ((void*)0)
#define __attribute__(x)
#define __STATIC_INLINE static inline
#define __INLINE inline
#define BUFSIZE 16
#define BUFSIZE_POW 4
#define SAMPLERATE 48000
#define INT32_MAX 2147483647
#define INT32_MIN (-2147483647-1)
#define INT16_MAX 32767
#define INT16_MIN (-32768)
#define UINT32_MAX 4294967295u
#define INT_MAX INT32_MAX
#define PI 3.14159265358979f
#define PI_F 3.14159265359f
#define M_PI 3.14159265358979323846
#define HALFQ31 (1<<30)
#define BLEPSIZE 2048
#define SINE2TSIZE 4096
#define WINDOWSIZE 1024
#define PITCHTSIZE 257
#define EXPTSIZE 256
#define LOGTSIZE 256
#define LOGTSIZEN 8
typedef int32_t int32buffer[BUFSIZE];
typedef union { int32_t i; float f; struct { uint32_t mantissa:23; uint32_t exponent:8; uint32_t sign:1; } parts; } Float_t;
extern int32_t sine2t[]; extern int16_t sinet[]; extern int16_t windowt[]; extern uint32_t pitcht[]; extern uint16_t expt[]; extern uint16_t logt[]; extern int16_t blept[];
extern int32_t AudioInputLeft[]; extern int32_t AudioInputRight[]; extern int32_t AudioOutputLeft[]; extern int32_t AudioOutputRight[];
float sinf(float); float cosf(float); float tanf(float); float tanhf(float); float expf(float); float exp2f(float); float logf(float); float log2f(float); float log10f(float);
float powf(float,float); float sqrtf(float); float fabsf(float); float floorf(float); float ceilf(float); float roundf(float); float fmodf(float,float);
float atanf(float); float atan2f(float,float); float asinf(float); float acosf(float); float fminf(float,float); float fmaxf(float,float);
double sin(double); double cos(double); double tan(double); double tanh(double); double exp(double); double log(double); double log2(double); double pow(double,double);
double sqrt(double); double fabs(double); double floor(double); double ceil(double); double round(double); double fmod(double,double); double atan(double);
void* memset(void*,int,size_t); void* memcpy(void*,const void*,size_t); void* memmove(void*,const void*,size_t); int memcmp(const void*,const void*,size_t);
size_t strlen(const char*); char* strncpy(char*,const char*,size_t); int strncmp(const char*,const char*,size_t); char* strncat(char*,const char*,size_t); char* strchr(const char*,int); char* strrchr(const char*,int); char* strstr(const char*,const char*); int atoi(const char*); int strcmp(const char*,const char*); char* strcpy(char*,const char*); char* strcat(char*,const char*); char* plx_strcpy(size_t,char*,const char*); char* plx_strcat(size_t,char*,const char*);
#define ax_malloc sdram_malloc
#define ax_free sdram_free
void* sdram_malloc(size_t); void sdram_free(void*); int32_t sdram_get_free(void);
extern int32_t PlxMacro[]; extern int32_t CvInput[]; extern int32_t CvOutput[]; void plx_cv_send(int,const int32_t*); void plx_cv_receive(int64_t*,int,int32_t*);
extern int32_t PlxBurst; typedef struct PlxLink PlxLink; PlxLink* plx_link_send_open(int); PlxLink* plx_link_receive_open(int,int); PlxLink* plx_net_send_open(const char*,int); PlxLink* plx_net_receive_open(int,int); void plx_link_send(PlxLink*,const int32_t*,const int32_t*,int); void plx_link_receive(PlxLink*,int32_t*,int32_t*,int); int plx_link_state(PlxLink*); int plx_link_dropouts(PlxLink*); int plx_link_reserve(PlxLink*);
extern uint16_t adcvalues[]; enum { A_STEREO, A_MONO, A_BALANCED }; static int32_t AudioInputMode, AudioOutputMode;
static inline void ADAU1961_WriteRegister(int a,int v){}
extern int32_t plx_polyIndex; void PatchMidiInHandler(int,int,int,int,int);
#define MidiInMsgHandler PatchMidiInHandler
static inline int GetIndexOfCurrentPatch(void){return 0;} static uint32_t plx_register; uint32_t plx_cycles(void); uint32_t CalcCRC32(const uint8_t*,uint32_t);
#define hal_lld_get_counter_value plx_cycles
#define __builtin_bswap16(x) ((uint16_t)((((uint16_t)(x))>>8)|(((uint16_t)(x))<<8)))
#define __builtin_bswap32(x) ((((uint32_t)(x))>>24)|((((uint32_t)(x))>>8)&0xff00u)|((((uint32_t)(x))<<8)&0xff0000u)|(((uint32_t)(x))<<24))
static inline uint32_t __SADD8(uint32_t a,uint32_t b){uint32_t r=0;int i;for(i=0;i<32;i+=8)r|=(uint32_t)(uint8_t)((a>>i)+(b>>i))<<i;return r;}
static inline uint32_t __SHADD8(uint32_t a,uint32_t b){uint32_t r=0;int i;for(i=0;i<32;i+=8)r|=(uint32_t)(uint8_t)(((int8_t)(a>>i)+(int8_t)(b>>i))>>1)<<i;return r;}
#define halGetCounterValue plx_cycles
#define RTT2US(t) ((t)/168)
#define RTT2MS(t) ((t)/168000)
#define US2RTT(t) ((t)*168)
#define plx_min(a,b) ((a)<(b)?(a):(b))
#define plx_max(a,b) ((a)>(b)?(a):(b))
#define plx_abs(x) ((x)<0?-(x):(x))
#define plx_fill(a,b,v) {long long plx_k,plx_n=(b)-(a);for(plx_k=0;plx_k<plx_n;++plx_k)(a)[plx_k]=(v);}
#define plx_copy(a,b,d) {long long plx_k,plx_n=(b)-(a);for(plx_k=0;plx_k<plx_n;++plx_k)(d)[plx_k]=(a)[plx_k];}
void LogTextMessage(const char*,...); int chsnprintf(char*,size_t,const char*,...); static inline int __builtin_ctz(unsigned x){int n=0; if(!x) return 32; while(!(x&1u)){x>>=1;++n;} return n;} static inline int __builtin_clz(unsigned x){int n=0; if(!x) return 32; while(!(x&0x80000000u)){x<<=1;++n;} return n;} static inline int __builtin_popcount(unsigned x){int n=0; while(x){x&=x-1;++n;} return n;} int LoadPatch(const char*); int LoadPatchIndexed(uint32_t); int LoadPatchStartSD(void); void codec_clearbuffer(void); void MidiSendSysEx(int,int,const uint8_t*,uint8_t);
void MidiSend1(int,int,int); void MidiSend2(int,int,int,int); void MidiSend3(int,int,int,int,int);
int32_t arm_sin_q31(int32_t); int32_t arm_cos_q31(int32_t);
#define abs(x) ((x)<0?-(x):(x))
static inline int32_t ___SMMUL(int32_t a,int32_t b){return (int32_t)(((int64_t)a*b)>>32);}
static inline int32_t ___SMMLA(int32_t a,int32_t b,int32_t c){return c+(int32_t)(((int64_t)a*b)>>32);}
static inline int32_t ___SMMLS(int32_t a,int32_t b,int32_t c){return (int32_t)((((uint64_t)(uint32_t)c<<32)-(uint64_t)((int64_t)a*b))>>32);}
#define __SMMUL ___SMMUL
#define __SMMLA ___SMMLA
#define __SMMLS ___SMMLS
static inline int32_t __ssat(int32_t x,int32_t m){return x>m?m:x<-m-1?-m-1:x;}
static inline int32_t __usat(int32_t x,int32_t m){return x<0?0:x>m?m:x;}
#define __SSAT(x,n) __ssat((x),(int32_t)((1u<<((n)-1))-1))
#define __USAT(x,n) __usat((x),(int32_t)((1u<<(n))-1))
#define ___SSAT __SSAT
#define ___USAT __USAT
static inline int32_t ___ABS(int32_t a){return a<0?-a:a;}
static inline int32_t ___ROR(int32_t a,int32_t b){b&=31;return b?(int32_t)(((uint32_t)a>>b)|((uint32_t)a<<(32-b))):a;}
static inline int32_t ___SDIV(int32_t a,int32_t b){return a/b;}
static inline uint32_t ___UDIV(uint32_t a,uint32_t b){return a/b;}
static inline int32_t __QADD(int32_t a,int32_t b){int64_t r=(int64_t)a+b;return r>INT32_MAX?INT32_MAX:r<-2147483648LL?INT32_MIN:(int32_t)r;}
static inline int32_t __QSUB(int32_t a,int32_t b){int64_t r=(int64_t)a-b;return r>INT32_MAX?INT32_MAX:r<-2147483648LL?INT32_MIN:(int32_t)r;}
static inline uint32_t __CLZ(uint32_t v){uint32_t n=0;if(!v)return 32;while(!(v&0x80000000u)){v<<=1;n++;}return n;}
static inline uint64_t __SMLALD(uint32_t a,uint32_t b,uint64_t c){return c+(int64_t)((int32_t)(int16_t)a*(int16_t)b)+(int64_t)((int32_t)(a>>16<<16)>>16)*(int16_t)(b>>16);}
static inline float ___VMULF(float a,float b){return a*b;}
static inline float ___VDIVF(float a,float b){return a/b;}
static inline float ___VMLAF(float a,float b,float c){return c+a*b;}
static inline float ___VMLSF(float a,float b,float c){return c-a*b;}
#define ___VSQRTF sqrtf
#define _VSQRTF sqrtf
#define __VSQRTF sqrtf
static inline float q27_to_float(int32_t a){return a*(1.0f/134217728.0f);}
static inline int32_t float_to_q27(float f){double d=(double)f*134217728.0;return d>=2147483647.0?INT32_MAX:d<=-2147483648.0?INT32_MIN:(int32_t)d;}
static inline int32_t plx_arm_float_to_q(float f,int q){double d=(double)f*(double)(1ll<<q);return d!=d?0:d>=2147483647.0?INT32_MAX:d<=-2147483648.0?INT32_MIN:(int32_t)d;}
static inline float plx_arm_q_to_float(int32_t a,int q){return (float)a/(float)(1ll<<q);}
#define plx_arm_vsqrtf sqrtf
static inline uint32_t mtof48k_ext_q31(int32_t pitch){int32_t p=__SSAT(pitch,29);int32_t i=p>>21;int32_t f=(p&0x1FFFFF)<<10;
 int32_t r=___SMMUL((int32_t)pitcht[128+i],INT32_MAX-f);r=___SMMLA((int32_t)pitcht[129+i],f,r);return (uint32_t)r<<1;}
static inline uint32_t mtof48k_q31(int32_t pitch){return mtof48k_ext_q31(__SSAT(pitch,28));}
static inline int32_t sin_q31(int32_t ph){uint32_t p=(uint32_t)ph;uint32_t i=p>>20;int32_t f=(p&0xfffff)<<11;
 int32_t r=___SMMUL(sine2t[i],INT32_MAX-f);r=___SMMLA(sine2t[i+1],f,r);return r<<1;}
static inline int32_t hann_q31(int32_t ph){uint32_t p=(uint32_t)ph;uint32_t i=p>>22;int32_t f=(p&0x3fffff)<<9;
 int32_t r=___SMMUL(windowt[i]<<16,INT32_MAX-f);r=___SMMLA(windowt[i+1]<<16,f,r);return r<<1;}
#define MTOF(p,o) o=mtof48k_q31(p);
#define MTOFEXTENDED(p,o) o=mtof48k_ext_q31(p);
#define MTOF_EXTENDED MTOFEXTENDED
#define SINE2TINTERP(p,o) o=sin_q31(p);
#define SINE2T_INTERP SINE2TINTERP
#define HANNING2TINTERP(p,o) o=hann_q31(p);
#define HANNING2T_INTERP HANNING2TINTERP
#define ConvertIntToFrac(i) ((i)<<21)
#define ConvertFracToInt(i) ((i)>>21)
#define ConvertFloatToFrac(f) ((int32_t)((f)*(1<<21)))
#define int_to_frac ConvertIntToFrac
#define frac_to_int ConvertFracToInt
#define float_to_frac ConvertFloatToFrac
static inline uint32_t FastLog(uint32_t i){Float_t f;f.f=i;return ((uint32_t)f.parts.exponent<<23)+(f.parts.mantissa>>10);}
static uint32_t plx_rng_a=22229,plx_rng_b=PLX_SEED;
static inline int32_t rand_s32(void){plx_rng_b^=plx_rng_b<<13;plx_rng_b^=plx_rng_b>>17;plx_rng_b^=plx_rng_b<<5;plx_rng_a=plx_rng_a*196314163u+plx_rng_b;return (int32_t)plx_rng_a;}
static inline int32_t rand_u32(void){return (int32_t)((uint32_t)rand_s32()>>1);}
static inline uint32_t GenerateRandomNumber(void){return (uint32_t)rand_s32();}
#define volatile
#define MIDI_C_NONRPN_LSB 0x62
#define MIDI_C_NONRPN_MSB 0x63
#define MIDI_C_MAIN_VOLUME 7
#define MIDI_C_DATA_INC 0x60
#define MIDI_C_DATA_DEC 0x61
#define MIDI_C_PAN 10
#define MIDI_C_EXPRESSION 11
#define MIDI_C_PORTA_TIME 5
#define MIDI_C_PORTA 0x41
static inline int MidiGetOutputBufferPending(int d){return 0;}
static inline int MidiGetOutputBufferAvailable(int d){return 64;}
#define rand rand_u32
#define RAND_MAX INT32_MAX
typedef struct { int32_t filter_x_n1,filter_x_n2,filter_y_n1,filter_y_n2; } data_filter_biquad_A;
typedef data_filter_biquad_A biquad_state;
typedef struct { int32_t cyn_1,cyn_2,cxn_0,cxn_1,cxn_2; } biquad_coefficients;
void init_filter_biquad_A(data_filter_biquad_A*); void f_filter_biquad_A(data_filter_biquad_A*,const int32_t*,int32_t*,uint32_t,uint32_t);
void biquad_clearstate(biquad_state*); void biquad_dsp(biquad_state*,biquad_coefficients*,const int32_t*,int32_t*);
void biquad_lp_coefs(biquad_coefficients*,uint32_t,uint32_t); void biquad_bp_coefs(biquad_coefficients*,uint32_t,uint32_t); void biquad_hp_coefs(biquad_coefficients*,uint32_t,uint32_t);
#define process_filter_biquad_A(n,s,d,w,q) f_filter_biquad_A(n,s,d,w,q);
#define MIDI_NOTE_OFF 0x80
#define MIDI_NOTE_ON 0x90
#define MIDI_POLY_PRESSURE 0xa0
#define MIDI_CONTROL_CHANGE 0xb0
#define MIDI_PROGRAM_CHANGE 0xc0
#define MIDI_CHANNEL_PRESSURE 0xd0
#define MIDI_PITCH_BEND 0xe0
#define MIDI_SYSEX_START 0xf0
#define MIDI_SONG_POSITION 0xf2
#define MIDI_SONG_SELECT 0xf3
#define MIDI_SYSEX_END 0xf7
#define MIDI_RESET 0xff
#define MIDI_C_DATA_ENTRY_LSB 0x26
#define MIDI_DEVICE_DIGITAL_X1 4
#define MIDI_DEVICE_DIGITAL_X2 5
#define MIDI_TIMING_CLOCK 0xf8
#define MIDI_START 0xfa
#define MIDI_CONTINUE 0xfb
#define MIDI_STOP 0xfc
#define MIDI_C_MODULATION 1
#define MIDI_C_DAMPER 0x40
#define MIDI_C_TIMBRE 0x4a
#define MIDI_C_RESET 0x79
#define MIDI_C_ALL_NOTES_OFF 0x7b
#define MIDI_C_MONO 0x7e
#define MIDI_C_POLY 0x7f
#define MIDI_C_RPN_LSB 0x64
#define MIDI_C_RPN_MSB 0x65
#define MIDI_C_DATA_ENTRY 6
#define MIDI_DEVICE_OMNI 0
#define MIDI_DEVICE_DIN 1
#define MIDI_DEVICE_USB_DEVICE 2
#define MIDI_DEVICE_USB_HOST 3
#define MIDI_DEVICE_INTERNAL 15
#define MIDI_PORT_OMNI 0
)PRE";

// Added only to modules that use SD-card files or worker threads (see HostOS.cpp).
static const char* const kPreludeOS = R"PRE(
typedef uint32_t DWORD; typedef uint16_t WORD; typedef uint8_t BYTE; typedef unsigned int UINT; typedef int32_t LONG; typedef char TCHAR; typedef uint32_t FSIZE_t;
typedef int FRESULT; enum { FR_OK, FR_DISK_ERR, FR_INT_ERR, FR_NOT_READY, FR_NO_FILE, FR_NO_PATH, FR_INVALID_NAME, FR_DENIED, FR_EXIST, FR_INVALID_OBJECT };
enum { FA_OPEN_EXISTING = 0, FA_READ = 1, FA_WRITE = 2, FA_CREATE_NEW = 4, FA_CREATE_ALWAYS = 8, FA_OPEN_ALWAYS = 16 }; enum { AM_RDO = 1, AM_HID = 2, AM_SYS = 4, AM_DIR = 16, AM_ARC = 32 };
typedef struct { uint32_t slot, gen, fsize, fptr, flag; } FIL; typedef struct { uint32_t slot, gen; } DIR;
typedef struct { uint32_t fsize; uint16_t fdate, ftime; uint8_t fattrib; char fname[256]; char* lfname; uint32_t lfsize; } FILINFO;
FRESULT f_open(FIL*,const char*,int); FRESULT f_close(FIL*); FRESULT f_read(FIL*,void*,UINT,UINT*); FRESULT f_write(FIL*,const void*,UINT,UINT*); FRESULT f_lseek(FIL*,uint32_t); FRESULT f_truncate(FIL*); FRESULT f_sync(FIL*);
FRESULT f_stat(const char*,FILINFO*); FRESULT f_opendir(DIR*,const char*); FRESULT f_readdir(DIR*,FILINFO*); FRESULT f_closedir(DIR*); FRESULT f_mkdir(const char*); FRESULT f_unlink(const char*); FRESULT f_rename(const char*,const char*); FRESULT f_getcwd(char*,UINT);
#define f_size(p) ((p)->fsize)
#define f_tell(p) ((p)->fptr)
#define f_eof(p) ((p)->fptr>=(p)->fsize)
void report_fatfs_error(int,const char*);
typedef struct Thread Thread; typedef Thread thread_t; typedef int32_t msg_t; typedef uint32_t eventmask_t; typedef uint32_t systime_t; typedef uint8_t stkalign_t;
enum { LOWPRIO = 2, NORMALPRIO = 64, HIGHPRIO = 127 };
Thread* chThdCreateStatic(void*,size_t,int,msg_t(*)(void*),void*); void chThdTerminate(Thread*); int chThdWait(Thread*); int chThdShouldTerminate(void); void chThdSleepMilliseconds(uint32_t);
void chEvtSignal(Thread*,eventmask_t); eventmask_t chEvtWaitAnyTimeout(eventmask_t,uint32_t); systime_t chTimeNow(void);
#define chThdShouldTerminateX chThdShouldTerminate
#define chThdSleep(t) chThdSleepMilliseconds(t)
#define chThdSleepMicroseconds(t) chThdSleepMilliseconds(((t)+999)/1000)
#define chThdSleepSeconds(t) chThdSleepMilliseconds((t)*1000)
#define chThdYield() chThdSleepMilliseconds(1)
#define chEvtWaitAny(m) chEvtWaitAnyTimeout(m,1000)
#define chEvtWaitOneTimeout chEvtWaitAnyTimeout
#define chVTGetSystemTime chTimeNow
#define chVTGetSystemTimeX chTimeNow
#define chVTTimeElapsedSinceX(t) (chTimeNow()-(t))
#define CH_CFG_ST_FREQUENCY 1000
#define CH_FREQUENCY 1000
#define TIME_MS2I(x) (x)
#define TIME_S2I(x) ((x)*1000)
typedef msg_t (*tfunc_t)(void*); typedef struct { uint8_t fs_type; uint16_t csize; uint32_t free_clust; } FATFS; enum { FS_FAT12 = 1, FS_FAT16, FS_FAT32, FS_EXFAT };
FRESULT f_getfree(const char*,DWORD*,FATFS**); FRESULT f_mkfs(const char*,int,UINT); int plx_card_ready(void);
#define fs_ready (plx_card_ready())
#define sdcard_attemptMountIfUnmounted() ((void)0)
#define sdcard_unmount() ((void)0)
#define MS2ST(x) (x)
#define S2ST(x) ((x)*1000)
#define TIME_INFINITE 0xffffffffu
#define WORKING_AREA(n,s) char n[8]
#define THD_WORKING_AREA(n,s) char n[8]
#define THD_WORKING_AREA_SIZE(n) 8
#define THD_FUNCTION(n,a) msg_t n(void* a)
#define chRegSetThreadName(n) ((void)0)
void plx_sys_lock(void); void plx_sys_unlock(void);
#define chSysLock() plx_sys_lock()
#define chSysUnlock() plx_sys_unlock()
#define chSysDisable() ((void)0)
#define chSysEnable() ((void)0)
)PRE";

// The processor's instructions for pairs of 16-bit numbers and the like, by their names in C (CMSIS).
static const char* const kPreludeSimd = R"PRE(
#define plx_lo(a) ((int32_t)(int16_t)(a))
#define plx_hi(a) ((int32_t)(int16_t)((uint32_t)(a)>>16))
#define plx_pair(h,l) (((uint32_t)(h)<<16)|((uint32_t)(l)&0xffffu))
static inline int32_t plx_sat(int32_t x,int bits){int32_t m=(1<<(bits-1))-1;return x>m?m:x<-m-1?-m-1:x;}
static inline uint32_t __SMUAD(uint32_t a,uint32_t b){return (uint32_t)(plx_lo(a)*plx_lo(b))+(uint32_t)(plx_hi(a)*plx_hi(b));}
static inline uint32_t __SMUADX(uint32_t a,uint32_t b){return (uint32_t)(plx_lo(a)*plx_hi(b))+(uint32_t)(plx_hi(a)*plx_lo(b));}
static inline uint32_t __SMUSD(uint32_t a,uint32_t b){return (uint32_t)(plx_lo(a)*plx_lo(b))-(uint32_t)(plx_hi(a)*plx_hi(b));}
static inline uint32_t __SMUSDX(uint32_t a,uint32_t b){return (uint32_t)(plx_lo(a)*plx_hi(b))-(uint32_t)(plx_hi(a)*plx_lo(b));}
static inline uint32_t __SMLAD(uint32_t a,uint32_t b,uint32_t c){return c+__SMUAD(a,b);}
static inline uint32_t __SMLADX(uint32_t a,uint32_t b,uint32_t c){return c+__SMUADX(a,b);}
static inline uint32_t __SMLSD(uint32_t a,uint32_t b,uint32_t c){return c+__SMUSD(a,b);}
static inline uint32_t __SMLSDX(uint32_t a,uint32_t b,uint32_t c){return c+__SMUSDX(a,b);}
static inline uint64_t __SMLALDX(uint32_t a,uint32_t b,uint64_t c){return c+(int64_t)(plx_lo(a)*plx_hi(b))+(int64_t)(plx_hi(a)*plx_lo(b));}
static inline uint64_t __SMLSLD(uint32_t a,uint32_t b,uint64_t c){return c+(int64_t)(plx_lo(a)*plx_lo(b))-(int64_t)(plx_hi(a)*plx_hi(b));}
static inline uint64_t __SMLSLDX(uint32_t a,uint32_t b,uint64_t c){return c+(int64_t)(plx_lo(a)*plx_hi(b))-(int64_t)(plx_hi(a)*plx_lo(b));}
static inline uint32_t __PKHBT(uint32_t a,uint32_t b,int n){return (a&0xffffu)|((b<<n)&0xffff0000u);}
static inline uint32_t __PKHTB(uint32_t a,uint32_t b,int n){return (a&0xffff0000u)|((uint32_t)((int32_t)b>>n)&0xffffu);}
static inline uint32_t __SADD16(uint32_t a,uint32_t b){return plx_pair(plx_hi(a)+plx_hi(b),plx_lo(a)+plx_lo(b));}
static inline uint32_t __UADD16(uint32_t a,uint32_t b){return __SADD16(a,b);}
static inline uint32_t __SSUB16(uint32_t a,uint32_t b){return plx_pair(plx_hi(a)-plx_hi(b),plx_lo(a)-plx_lo(b));}
static inline uint32_t __QADD16(uint32_t a,uint32_t b){return plx_pair(plx_sat(plx_hi(a)+plx_hi(b),16),plx_sat(plx_lo(a)+plx_lo(b),16));}
static inline uint32_t __QSUB16(uint32_t a,uint32_t b){return plx_pair(plx_sat(plx_hi(a)-plx_hi(b),16),plx_sat(plx_lo(a)-plx_lo(b),16));}
static inline uint32_t __SHADD16(uint32_t a,uint32_t b){return plx_pair((plx_hi(a)+plx_hi(b))>>1,(plx_lo(a)+plx_lo(b))>>1);}
static inline uint32_t __SHSUB16(uint32_t a,uint32_t b){return plx_pair((plx_hi(a)-plx_hi(b))>>1,(plx_lo(a)-plx_lo(b))>>1);}
static inline uint32_t __SHASX(uint32_t a,uint32_t b){return plx_pair((plx_hi(a)+plx_lo(b))>>1,(plx_lo(a)-plx_hi(b))>>1);}
static inline uint32_t __SHSAX(uint32_t a,uint32_t b){return plx_pair((plx_hi(a)-plx_lo(b))>>1,(plx_lo(a)+plx_hi(b))>>1);}
static inline uint32_t __QADD8(uint32_t a,uint32_t b){uint32_t r=0;int i;for(i=0;i<32;i+=8)r|=(uint32_t)(uint8_t)plx_sat((int8_t)(a>>i)+(int8_t)(b>>i),8)<<i;return r;}
static inline uint32_t __QSUB8(uint32_t a,uint32_t b){uint32_t r=0;int i;for(i=0;i<32;i+=8)r|=(uint32_t)(uint8_t)plx_sat((int8_t)(a>>i)-(int8_t)(b>>i),8)<<i;return r;}
static inline uint32_t __SXTB16(uint32_t a){return plx_pair((int32_t)(int8_t)(a>>16),(int32_t)(int8_t)a);}
static inline int32_t __SMULBB(int32_t a,int32_t b){return plx_lo(a)*plx_lo(b);}
static inline int32_t __SMULBT(int32_t a,int32_t b){return plx_lo(a)*plx_hi(b);}
static inline int32_t __SMULTB(int32_t a,int32_t b){return plx_hi(a)*plx_lo(b);}
static inline int32_t __SMULTT(int32_t a,int32_t b){return plx_hi(a)*plx_hi(b);}
static inline int32_t __SMULWB(int32_t a,int32_t b){return (int32_t)(((int64_t)a*plx_lo(b))>>16);}
static inline int32_t __SMULWT(int32_t a,int32_t b){return (int32_t)(((int64_t)a*plx_hi(b))>>16);}
static inline int32_t __SMLAWB(int32_t a,int32_t b,int32_t c){return (int32_t)((uint32_t)c+(uint32_t)__SMULWB(a,b));}
static inline int32_t __SMLAWT(int32_t a,int32_t b,int32_t c){return (int32_t)((uint32_t)c+(uint32_t)__SMULWT(a,b));}
static inline int32_t __SMMULR(int32_t a,int32_t b){return (int32_t)((uint64_t)((int64_t)a*b+0x80000000ll)>>32);}
static inline uint32_t __REV(uint32_t a){return (a>>24)|((a>>8)&0xff00u)|((a<<8)&0xff0000u)|(a<<24);}
static inline uint32_t __REV16(uint32_t a){return ((a>>8)&0xff00ffu)|((a<<8)&0xff00ff00u);}
static inline uint32_t __ROR(uint32_t a,uint32_t n){n&=31;return n?(a>>n)|(a<<(32-n)):a;}
static inline uint32_t __RBIT(uint32_t a){uint32_t r=0;int i;for(i=0;i<32;++i){r=(r<<1)|(a&1);a>>=1;}return r;}
#define __SIMD32(p) (*(int32_t**)&(p))
)PRE";

// Added only to modules with inline assembler (see withoutAssembler).
static const char* const kPreludeArm = R"PRE(
static inline int32_t plx_a_sat(int64_t v,int n){int64_t m=(1ll<<(n-1))-1;return (int32_t)(v>m?m:v<-m-1?-m-1:v);}
static inline int32_t plx_a_two(int32_t hi,int32_t lo){return (int32_t)(((uint32_t)hi<<16)|((uint32_t)lo&0xffffu));}
#define PLX_LO(a) ((int32_t)(int16_t)(a))
#define PLX_HI(a) ((int32_t)(int16_t)((uint32_t)(a)>>16))
#define PLX_WRAP(a) ((int32_t)(uint32_t)(uint64_t)(a))
#define plx_arm_op_mov(a) (a)
#define plx_arm_op_movs(a) (a)
#define plx_arm_op_smulbb(a,b) (PLX_LO(a)*PLX_LO(b))
#define plx_arm_op_smulbt(a,b) (PLX_LO(a)*PLX_HI(b))
#define plx_arm_op_smultb(a,b) (PLX_HI(a)*PLX_LO(b))
#define plx_arm_op_smultt(a,b) (PLX_HI(a)*PLX_HI(b))
#define plx_arm_op_smulwb(a,b) ((int32_t)(((int64_t)(int32_t)(a)*PLX_LO(b))>>16))
#define plx_arm_op_smulwt(a,b) ((int32_t)(((int64_t)(int32_t)(a)*PLX_HI(b))>>16))
#define plx_arm_op_smlabb(a,b,c) PLX_WRAP((int64_t)plx_arm_op_smulbb(a,b)+(int32_t)(c))
#define plx_arm_op_smlabt(a,b,c) PLX_WRAP((int64_t)plx_arm_op_smulbt(a,b)+(int32_t)(c))
#define plx_arm_op_smlatb(a,b,c) PLX_WRAP((int64_t)plx_arm_op_smultb(a,b)+(int32_t)(c))
#define plx_arm_op_smlatt(a,b,c) PLX_WRAP((int64_t)plx_arm_op_smultt(a,b)+(int32_t)(c))
#define plx_arm_op_smlawb(a,b,c) PLX_WRAP((int64_t)plx_arm_op_smulwb(a,b)+(int32_t)(c))
#define plx_arm_op_smlawt(a,b,c) PLX_WRAP((int64_t)plx_arm_op_smulwt(a,b)+(int32_t)(c))
#define plx_arm_op_smmul(a,b) ___SMMUL(a,b)
#define plx_arm_op_smmulr(a,b) ((int32_t)(((int64_t)(int32_t)(a)*(int32_t)(b)+0x80000000ll)>>32))
#define plx_arm_op_smmla(a,b,c) ___SMMLA(a,b,c)
#define plx_arm_op_smmlar(a,b,c) PLX_WRAP(((((uint64_t)(uint32_t)(c))<<32)+(uint64_t)((int64_t)(int32_t)(a)*(int32_t)(b))+0x80000000ull)>>32)
#define plx_arm_op_smmls(a,b,c) ___SMMLS(a,b,c)
#define plx_arm_op_smmlsr(a,b,c) PLX_WRAP(((((uint64_t)(uint32_t)(c))<<32)-(uint64_t)((int64_t)(int32_t)(a)*(int32_t)(b))+0x80000000ull)>>32)
#define plx_arm_op_smuad(a,b) PLX_WRAP((int64_t)plx_arm_op_smulbb(a,b)+plx_arm_op_smultt(a,b))
#define plx_arm_op_smuadx(a,b) PLX_WRAP((int64_t)plx_arm_op_smulbt(a,b)+plx_arm_op_smultb(a,b))
#define plx_arm_op_smusd(a,b) PLX_WRAP((int64_t)plx_arm_op_smulbb(a,b)-plx_arm_op_smultt(a,b))
#define plx_arm_op_smlad(a,b,c) PLX_WRAP((int64_t)plx_arm_op_smuad(a,b)+(int32_t)(c))
#define plx_arm_op_smladx(a,b,c) PLX_WRAP((int64_t)plx_arm_op_smuadx(a,b)+(int32_t)(c))
#define plx_arm_op_smlsd(a,b,c) PLX_WRAP((int64_t)plx_arm_op_smusd(a,b)+(int32_t)(c))
#define plx_arm_op_mul(a,b) ((int32_t)((uint32_t)(a)*(uint32_t)(b)))
#define plx_arm_op_mla(a,b,c) ((int32_t)((uint32_t)(a)*(uint32_t)(b)+(uint32_t)(c)))
#define plx_arm_op_mls(a,b,c) ((int32_t)((uint32_t)(c)-(uint32_t)(a)*(uint32_t)(b)))
#define plx_arm_op_add(a,b) ((int32_t)((uint32_t)(a)+(uint32_t)(b)))
#define plx_arm_op_adds plx_arm_op_add
#define plx_arm_op_sub(a,b) ((int32_t)((uint32_t)(a)-(uint32_t)(b)))
#define plx_arm_op_subs plx_arm_op_sub
#define plx_arm_op_sdiv(a,b) ((int32_t)(a)/(int32_t)(b))
#define plx_arm_op_udiv(a,b) ((uint32_t)(a)/(uint32_t)(b))
#define plx_arm_op_ssat(n,a) plx_a_sat((int32_t)(a),(n))
static inline uint32_t plx_arm_op_usat(int n,int32_t a){int64_t m=(1ll<<n)-1;return a<0?0u:a>m?(uint32_t)m:(uint32_t)a;}
#define plx_arm_op_qadd(a,b) __QADD(a,b)
#define plx_arm_op_qsub(a,b) __QSUB(a,b)
#define plx_arm_op_qadd16(a,b) plx_a_two(plx_a_sat(PLX_HI(a)+PLX_HI(b),16),plx_a_sat(PLX_LO(a)+PLX_LO(b),16))
#define plx_arm_op_qsub16(a,b) plx_a_two(plx_a_sat(PLX_HI(a)-PLX_HI(b),16),plx_a_sat(PLX_LO(a)-PLX_LO(b),16))
#define plx_arm_op_sadd16(a,b) plx_a_two(PLX_HI(a)+PLX_HI(b),PLX_LO(a)+PLX_LO(b))
#define plx_arm_op_ssub16(a,b) plx_a_two(PLX_HI(a)-PLX_HI(b),PLX_LO(a)-PLX_LO(b))
static inline uint32_t plx_arm_op_rbit(uint32_t v){uint32_t r=0;int i;for(i=0;i<32;i++){r=(r<<1)|(v&1u);v>>=1;}return r;}
#define plx_arm_op_clz(a) __CLZ(a)
static inline uint32_t plx_arm_op_rev(uint32_t v){return (v>>24)|((v>>8)&0xff00u)|((v<<8)&0xff0000u)|(v<<24);}
static inline uint32_t plx_arm_op_rev16(uint32_t v){return ((v>>8)&0xff00ffu)|((v<<8)&0xff00ff00u);}
#define plx_arm_op_ror(a,b) ___ROR(a,b)
#define plx_arm_op_sxth(a) PLX_LO(a)
#define plx_arm_op_sxtb(a) ((int32_t)(int8_t)(a))
#define plx_arm_op_uxth(a) ((uint32_t)(uint16_t)(a))
#define plx_arm_op_uxtb(a) ((uint32_t)(uint8_t)(a))
#define plx_arm_op_vsqrt_f32(a) sqrtf(a)
static inline float plx_a_fix2f(float bits,int n){int32_t i=*(int32_t*)&bits;return (float)((double)i/(double)(1ull<<n));}
static inline float plx_a_f2fix(float v,int n){double d=(double)v*(double)(1ull<<n);int32_t i=d>=2147483647.0?INT32_MAX:d<=-2147483648.0?INT32_MIN:(int32_t)d;return *(float*)&i;}
#define plx_arm_op_vcvt_f32_s32(a,n) plx_a_fix2f(a,n)
#define plx_arm_op_vcvt_s32_f32(a,n) plx_a_f2fix(a,n)
#define plx_arm_op_vabs_f32(a) fabsf(a)
#define plx_arm_op_vmul_f32(a,b) ((a)*(b))
#define plx_arm_op_vadd_f32(a,b) ((a)+(b))
#define plx_arm_op_vsub_f32(a,b) ((a)-(b))
#define plx_arm_op_vdiv_f32(a,b) ((a)/(b))
)PRE";

// The few functions of ARM's CMSIS-DSP library that modules use: same data layout, results and scaling, written from its documentation.
static const char* const kPreludeDsp = R"PRE(
typedef int arm_status;
typedef struct { uint16_t numTaps; q31_t* pState; q31_t* pCoeffs; } arm_fir_instance_q31;
typedef struct { uint32_t numStages; q31_t* pState; q31_t* pCoeffs; uint8_t postShift; } arm_biquad_casd_df1_inst_q31;
typedef struct { uint32_t fftLenReal; uint8_t ifftFlagR, bitReverseFlagR; } arm_rfft_instance_q31; typedef struct { uint32_t fftLen; } arm_cfft_radix4_instance_q31;
static void arm_fir_init_q31(arm_fir_instance_q31* S,uint16_t taps,q31_t* c,q31_t* st,uint32_t block){S->numTaps=taps;S->pCoeffs=c;S->pState=st;memset(st,0,(taps+block-1)*sizeof(q31_t));}
static void arm_fir_fast_q31(const arm_fir_instance_q31* S,q31_t* in,q31_t* out,uint32_t block)
{ uint32_t n,k,t=S->numTaps; q31_t* st=S->pState; const q31_t* c=S->pCoeffs; if(!c||!in)return; memcpy(st+t-1,in,block*sizeof(q31_t));
  for(n=0;n<block;n++){int32_t acc=0; for(k=0;k<t;k++)acc=___SMMLA(st[n+k],c[k],acc); out[n]=(q31_t)((uint32_t)acc<<1);} memmove(st,st+block,(t-1)*sizeof(q31_t)); }
#define arm_fir_q31 arm_fir_fast_q31
static void arm_biquad_cascade_df1_init_q31(arm_biquad_casd_df1_inst_q31* S,uint8_t stages,q31_t* c,q31_t* st,int8_t shift){S->numStages=stages;S->pCoeffs=c;S->pState=st;S->postShift=(uint8_t)shift;memset(st,0,4u*stages*sizeof(q31_t));}
static void arm_biquad_cascade_df1_q31(const arm_biquad_casd_df1_inst_q31* S,q31_t* in,q31_t* out,uint32_t block)
{ uint32_t s,n; const q31_t* c=S->pCoeffs; q31_t* st=S->pState; for(s=0;s<S->numStages;s++,c+=5,st+=4,in=out) for(n=0;n<block;n++)
  { q31_t x=in[n]; int64_t a=(int64_t)c[0]*x+(int64_t)c[1]*st[0]+(int64_t)c[2]*st[1]+(int64_t)c[3]*st[2]+(int64_t)c[4]*st[3]; q31_t y=(q31_t)(a>>(31-S->postShift)); st[1]=st[0];st[0]=x;st[3]=st[2];st[2]=y; out[n]=y; } }
#define arm_biquad_cascade_df1_fast_q31 arm_biquad_cascade_df1_q31
typedef struct { uint8_t numStages; int64_t* pState; q31_t* pCoeffs; uint8_t postShift; } arm_biquad_cas_df1_32x64_ins_q31;
static inline void arm_biquad_cas_df1_32x64_init_q31(arm_biquad_cas_df1_32x64_ins_q31* S,uint8_t stages,q31_t* c,int64_t* st,uint8_t shift){S->numStages=stages;S->pCoeffs=c;S->pState=st;S->postShift=shift;memset(st,0,4u*stages*sizeof(int64_t));}
static inline int64_t plx_mul64x32(int64_t a,q31_t b){return (((int64_t)(uint32_t)a*b)>>32)+(a>>32)*b;}
static inline void arm_biquad_cas_df1_32x64_q31(const arm_biquad_cas_df1_32x64_ins_q31* S,q31_t* in,q31_t* out,uint32_t block)
{ uint32_t s,n,sh=S->postShift+1u; const q31_t* c=S->pCoeffs; int64_t* st=S->pState; for(s=0;s<S->numStages;s++,c+=5,st+=4,in=out) for(n=0;n<block;n++)
  { q31_t x=in[n]; int64_t a=(int64_t)c[0]*x+(int64_t)c[1]*st[0]+(int64_t)c[2]*st[1]+plx_mul64x32(st[2],c[3])+plx_mul64x32(st[3],c[4]); st[1]=st[0];st[0]=x;st[3]=st[2];st[2]=(int64_t)((uint64_t)a<<sh); out[n]=(q31_t)(a>>(32-sh)); } }
static inline void arm_mult_q31(const q31_t* a,const q31_t* b,q31_t* d,uint32_t n){uint32_t i;for(i=0;i<n;i++){int64_t v=((int64_t)a[i]*b[i])>>31;d[i]=v>INT32_MAX?INT32_MAX:(q31_t)v;}}
static inline void arm_cmplx_mag_q31(const q31_t* a,q31_t* d,uint32_t n){uint32_t i;for(i=0;i<n;i++){double r=a[2*i],m=a[2*i+1];d[i]=(q31_t)(sqrt(r*r+m*m)*0.5);}}
static inline arm_status arm_rfft_init_q31(arm_rfft_instance_q31* S,uint32_t n,uint32_t inverse,uint32_t order){S->fftLenReal=n;S->ifftFlagR=(uint8_t)inverse;S->bitReverseFlagR=(uint8_t)order;return n>=32&&n<=2048&&(n&(n-1))==0&&!inverse?0:-1;}
static inline void arm_rfft_q31(const arm_rfft_instance_q31* S,q31_t* in,q31_t* out)
{ static double re[2048],im[2048]; uint32_t n=S->fftLenReal,i,j,len; if(n<32||n>2048||(n&(n-1)))return;
  for(i=0,j=0;i<n;i++){uint32_t bit=n>>1; re[j]=in[i];im[j]=0; for(;j&bit;bit>>=1)j^=bit; j^=bit;}
  for(len=2;len<=n;len<<=1){double w=-6.283185307179586/len; for(i=0;i<n;i+=len)for(j=0;j<len/2;j++){double c=cos(w*j),s=sin(w*j),r=re[i+j+len/2]*c-im[i+j+len/2]*s,m=re[i+j+len/2]*s+im[i+j+len/2]*c; re[i+j+len/2]=re[i+j]-r;im[i+j+len/2]=im[i+j]-m;re[i+j]+=r;im[i+j]+=m;}}
  for(i=0;i<n;i++){out[2*i]=(q31_t)(re[i]/(2.0*n));out[2*i+1]=(q31_t)(im[i]/(2.0*n));} }
)PRE";

// Added only to modules that touch pins or on-board peripherals. Pins become knobs, buttons and lamps in the Controls panel.
// On the I2C bus there are only OLED displays (see Oled.h). SPI, PWM, DAC and serial have nothing to talk to in software: the calls exist so old patches load, and do nothing.
static const char* const kPreludeBoard = R"PRE(
typedef struct { uint32_t MODER, OTYPER, OSPEEDR, PUPDR, IDR, ODR, BSRR, LCKR, AFRL, AFRH; } GPIO_TypeDef; typedef GPIO_TypeDef stm32_gpio_t; typedef GPIO_TypeDef* ioportid_t; static GPIO_TypeDef PlxPorts[9];
#define GPIOA (&PlxPorts[0])
#define GPIOB (&PlxPorts[1])
#define GPIOC (&PlxPorts[2])
#define GPIOD (&PlxPorts[3])
#define GPIOE (&PlxPorts[4])
#define GPIOF (&PlxPorts[5])
#define GPIOG (&PlxPorts[6])
#define GPIOH (&PlxPorts[7])
#define GPIOI (&PlxPorts[8])
extern float PlxPinIn[]; extern uint8_t PlxPinOut[]; extern uint8_t PlxPinMode[]; void plx_pin_mode(int pin,int mode);
static inline int PlxPin(GPIO_TypeDef* p,int n){int i=(int)(p-PlxPorts); return i<0||i>8?143:i*16+(n&15);}
enum { PAL_MODE_INPUT=0, PAL_MODE_RESET=0, PAL_MODE_OUTPUT_PUSHPULL=1, PAL_STM32_MODE_ALTERNATE=2, PAL_MODE_INPUT_ANALOG=3, PAL_STM32_OTYPE_OPENDRAIN=4, PAL_MODE_OUTPUT_OPENDRAIN=5, PAL_STM32_OTYPE_PUSHPULL=0, PAL_MODE_INPUT_PULLUP=0x20, PAL_STM32_PUDR_PULLUP=0x20, PAL_MODE_UNCONNECTED=0x42, PAL_MODE_INPUT_PULLDOWN=0x40, PAL_STM32_PUDR_PULLDOWN=0x40, PAL_STM32_PUDR_FLOATING=0, PAL_STM32_MODE_INPUT=0, PAL_STM32_MODE_OUTPUT=1, PAL_STM32_MODE_ANALOG=3, PAL_STM32_OSPEED_LOWEST=0, PAL_STM32_OSPEED_MID1=0, PAL_STM32_OSPEED_MID2=0, PAL_STM32_OSPEED_HIGHEST=0, PAL_HIGH=1, PAL_LOW=0 };
#define PAL_MODE_ALTERNATE(n) (2|((n)<<7))
#define PAL_STM32_ALTERNATE(n) ((n)<<7)
static inline void palSetPadMode(GPIO_TypeDef* p,int n,int m){plx_pin_mode(PlxPin(p,n),m);}
static inline int palReadPad(GPIO_TypeDef* p,int n){int k=PlxPin(p,n),on=PlxPinIn[k]>0.5f; return (PlxPinMode[k]&0x20)?!on:on;}
static inline void palWritePad(GPIO_TypeDef* p,int n,int v){PlxPinOut[PlxPin(p,n)]=v?1:0;}
#define palSetPad(p,n) palWritePad(p,n,1)
#define palClearPad(p,n) palWritePad(p,n,0)
#define palTogglePad(p,n) (PlxPinOut[PlxPin(p,n)]^=1)
#define palSetLine(l) ((void)0)
#define palClearLine(l) ((void)0)
#define LED1_PORT GPIOG
#define LED1_PIN 6
#define LED2_PORT GPIOC
#define LED2_PIN 6
#define SW1_PORT GPIOB
#define SW1_PIN 5
#define SW2_PORT GPIOA
#define SW2_PIN 10
typedef struct PWMDriver { int x; } PWMDriver; typedef void (*pwmcallback_t)(PWMDriver*); typedef struct { uint32_t mode; pwmcallback_t callback; } PWMChannelConfig; typedef uint32_t pwmcnt_t;
typedef struct { uint32_t frequency, period; pwmcallback_t callback; PWMChannelConfig channels[4]; uint32_t cr2, bdtr, dier; } PWMConfig; static PWMDriver PWMD1, PWMD2, PWMD3, PWMD4, PWMD5, PWMD8, PWMD9, PWMD12; enum { PWM_OUTPUT_DISABLED, PWM_OUTPUT_ACTIVE_HIGH, PWM_OUTPUT_ACTIVE_LOW };
#define pwmStart(d,c) ((void)0)
#define pwmStop(d) ((void)0)
#define pwmEnableChannel(d,c,w) ((void)(w))
#define pwmDisableChannel(d,c) ((void)0)
#define pwmChangePeriod(d,p) ((void)0)
#define PWM_FRACTION_TO_WIDTH(d,n,f) (f)
#define PWM_PERCENTAGE_TO_WIDTH(d,p) (p)
typedef struct { int x; } I2CDriver; typedef struct { int op_mode; uint32_t clock_speed; int duty_cycle; } I2CConfig; typedef uint16_t i2caddr_t; typedef uint32_t i2cflags_t; static I2CDriver I2CD1, I2CD2, I2CD3; enum { OPMODE_I2C, STD_DUTY_CYCLE = 1, FAST_DUTY_CYCLE_2, FAST_DUTY_CYCLE_16_9 };
#define RDY_OK 0
#define RDY_TIMEOUT -1
#define RDY_RESET -2
#define MSG_OK 0
#define MSG_TIMEOUT -1
#define MSG_RESET -2
#define i2cStart(d,c) ((void)0)
#define i2cStop(d) ((void)0)
#define i2cAcquireBus(d) ((void)0)
#define i2cReleaseBus(d) ((void)0)
#define i2cGetErrors(d) 0
int plx_i2c_send(void*,int,const uint8_t*,uint64_t); extern char PlxI2cBus[];
#define i2cMasterTransmitTimeout(d,a,t,n,r,m,o) ((void)(r),plx_i2c_send(PlxI2cBus,(a),(const uint8_t*)(t),(n)))
#define i2cMasterReceiveTimeout(d,a,r,m,o) (-1)
#define i2cMasterTransmit(d,a,t,n,r,m) ((void)(r),plx_i2c_send(PlxI2cBus,(a),(const uint8_t*)(t),(n)))
typedef struct { uint32_t CR1, CR2, SR, DR; } SPI_TypeDef; static SPI_TypeDef PlxSpi; typedef struct { SPI_TypeDef* spi; } SPIDriver; typedef struct { void* end_cb; GPIO_TypeDef* ssport; uint16_t sspad; uint16_t cr1; } SPIConfig; static SPIDriver SPID1={&PlxSpi}, SPID2={&PlxSpi}, SPID3={&PlxSpi};
enum { SPI_CR1_CPHA=1, SPI_CR1_CPOL=2, SPI_CR1_MSTR=4, SPI_CR1_BR_0=8, SPI_CR1_BR_1=16, SPI_CR1_BR_2=32, SPI_CR1_SPE=64, SPI_CR1_LSBFIRST=128, SPI_CR1_SSI=256, SPI_CR1_SSM=512, SPI_CR1_DFF=2048, SPI_CR1_BIDIOE=16384, SPI_CR1_BIDIMODE=32768 };
#define spiStart(d,c) ((d)->spi=&PlxSpi)
#define spiStop(d) ((void)0)
#define spiSelect(d) ((d)->spi=&PlxSpi)
#define spiUnselect(d) ((void)0)
#define spiSend(d,n,b) ((void)0)
#define spiReceive(d,n,b) memset(b,0,n)
#define spiExchange(d,n,t,r) memset(r,0,n)
#define spiAcquireBus(d) ((d)->spi=&PlxSpi)
#define spiReleaseBus(d) ((void)0)
#define spiPolledExchange(d,x) 0
typedef struct { int x; } SerialDriver; typedef struct { uint32_t sc_speed; uint16_t sc_cr1, sc_cr2, sc_cr3; } SerialConfig; static SerialDriver SD1, SD2, SD3, SDU1;
#define sdStart(d,c) ((void)0)
#define sdStop(d) ((void)0)
#define sdPut(d,b) ((void)(b))
#define sdPutTimeout(d,b,t) 0
#define sdGetWouldBlock(d) 1
#define sdPutWouldBlock(d) 0
#define sdWrite(d,b,n) ((void)0)
#define sdWriteTimeout(d,b,n,t) 0
#define sdGetTimeout(d,t) (-1)
#define sdGet(d) 0
#define sdReadTimeout(d,b,n,t) 0
#define sdAsynchronousRead(d,b,n) 0
typedef struct { uint32_t CR, SWTRIGR, DHR12R1, DHR12L1, DHR8R1, DHR12R2, DHR12L2, DHR8R2, DHR12RD, DHR12LD, DHR8RD, DOR1, DOR2, SR; } DAC_TypeDef; static DAC_TypeDef PlxDac;
#define DAC (&PlxDac)
typedef struct { uint32_t CR, PLLCFGR, CFGR, CIR, AHB1RSTR, AHB2RSTR, APB1RSTR, APB2RSTR, AHB1ENR, AHB2ENR, APB1ENR, APB2ENR, BDCR, CSR; } RCC_TypeDef; static RCC_TypeDef PlxRcc;
#define RCC (&PlxRcc)
typedef struct { uint32_t CR, ISR, IFCR, FGOR, BGOR, FGPFCCR, FGCOLR, BGPFCCR, BGCOLR, OPFCCR, OCOLR, OOR, NLR, LWR, AMTCR; uintptr_t FGMAR, BGMAR, FGCMAR, BGCMAR, OMAR; } DMA2D_TypeDef; static DMA2D_TypeDef PlxDma2d;
#define DMA2D (&PlxDma2d)
#define DMA2D_CR_START 1u
#define DMA2D_IFSR_CTEIF 1u
#define DMA2D_IFSR_CTCIF 2u
#define DMA2D_IFCR_CTEIF 1u
#define DMA2D_IFCR_CTCIF 2u
#define RCC_AHB1ENR_DMA2DEN (1u<<23)
#define RCC_AHB1RSTR_DMA2DRST (1u<<23)
static void plx_dma2d_start(void) { if (PlxDma2d.FGMAR && PlxDma2d.OMAR) memcpy((void*)PlxDma2d.OMAR, (const void*)PlxDma2d.FGMAR, (size_t)((PlxDma2d.NLR>>16)&0x3fff)*(PlxDma2d.NLR&0xffff)*4); }
)PRE";

// Added only to modules that change their own knobs through parent->PExch (see CodeGen).
static const char* const kPreludeParams = R"PRE(
typedef struct ParameterExchange_t { int32_t value, modvalue, finalvalue; void (*pfunction)(struct ParameterExchange_t*); uint32_t signals; } ParameterExchange_t;
static ParameterExchange_t PlxEx[PLX_NPARAMS+1]; static int32_t *PlxFinal, *PlxRaw, *PlxDirty; int32_t plx_curve(int,int32_t);
void plx_bind(int32_t* f,int32_t* r,int32_t* d){PlxFinal=f; PlxRaw=r; PlxDirty=d;}
static inline void PlxSync(void){int i; for(i=0;i<PLX_NPARAMS;i++){PlxEx[i].value=PlxEx[i].modvalue=PlxRaw[i]; PlxEx[i].finalvalue=PlxFinal[i];}}
static void PExParameterChange(ParameterExchange_t* p,int32_t v,uint32_t signals){int i=(int)(p-PlxEx); if(i<0||i>=PLX_NPARAMS)return; if(PlxRaw[i]==v)return; p->value=p->modvalue=v; PlxRaw[i]=v; p->finalvalue=PlxFinal[i]=plx_curve(PlxCurves[i],v); PlxDirty[i]=1; PlxDirty[PLX_NPARAMS]=1;}
)PRE";
