#include "Braids.h"
#include <cctype>
#include "braids/resources.h"

namespace
{
struct Table { const char* type; const char* name; const void* data; };
const Table tables[] = {
    { "const uint16_t*", "lookup_table_table", (const void*) braids::lookup_table_table },
    { "const int16_t*", "lookup_table_signed_table", (const void*) braids::lookup_table_signed_table },
    { "const uint32_t*", "lookup_table_hr_table", (const void*) braids::lookup_table_hr_table },
    { "const int16_t*", "waveform_table", (const void*) braids::waveform_table },
    { "const int16_t*", "waveshaper_table", (const void*) braids::waveshaper_table },
    { "const uint8_t*", "wt_table", (const void*) braids::wt_table },
    { "const uint16_t", "lut_resonator_coefficient", (const void*) braids::lut_resonator_coefficient },
    { "const uint16_t", "lut_resonator_scale", (const void*) braids::lut_resonator_scale },
    { "const uint16_t", "lut_svf_cutoff", (const void*) braids::lut_svf_cutoff },
    { "const uint16_t", "lut_svf_damp", (const void*) braids::lut_svf_damp },
    { "const uint16_t", "lut_svf_scale", (const void*) braids::lut_svf_scale },
    { "const uint16_t", "lut_granular_envelope", (const void*) braids::lut_granular_envelope },
    { "const uint16_t", "lut_granular_envelope_rate", (const void*) braids::lut_granular_envelope_rate },
    { "const uint16_t", "lut_bowing_envelope", (const void*) braids::lut_bowing_envelope },
    { "const uint16_t", "lut_bowing_friction", (const void*) braids::lut_bowing_friction },
    { "const uint16_t", "lut_blowing_envelope", (const void*) braids::lut_blowing_envelope },
    { "const uint16_t", "lut_flute_body_filter", (const void*) braids::lut_flute_body_filter },
    { "const uint16_t", "lut_fm_frequency_quantizer", (const void*) braids::lut_fm_frequency_quantizer },
    { "const uint16_t", "lut_vco_detune", (const void*) braids::lut_vco_detune },
    { "const uint16_t", "lut_bell", (const void*) braids::lut_bell },
    { "const uint16_t", "lut_env_expo", (const void*) braids::lut_env_expo },
    { "const int16_t", "lut_blowing_jet", (const void*) braids::lut_blowing_jet },
    { "const uint32_t", "lut_oscillator_increments", (const void*) braids::lut_oscillator_increments },
    { "const uint32_t", "lut_oscillator_delays", (const void*) braids::lut_oscillator_delays },
    { "const uint32_t", "lut_env_portamento_increments", (const void*) braids::lut_env_portamento_increments },
    { "const int16_t", "wav_formant_sine", (const void*) braids::wav_formant_sine },
    { "const int16_t", "wav_formant_square", (const void*) braids::wav_formant_square },
    { "const int16_t", "wav_sine", (const void*) braids::wav_sine },
    { "const int16_t", "wav_bandlimited_comb_0", (const void*) braids::wav_bandlimited_comb_0 },
    { "const int16_t", "wav_bandlimited_comb_1", (const void*) braids::wav_bandlimited_comb_1 },
    { "const int16_t", "wav_bandlimited_comb_2", (const void*) braids::wav_bandlimited_comb_2 },
    { "const int16_t", "wav_bandlimited_comb_3", (const void*) braids::wav_bandlimited_comb_3 },
    { "const int16_t", "wav_bandlimited_comb_4", (const void*) braids::wav_bandlimited_comb_4 },
    { "const int16_t", "wav_bandlimited_comb_5", (const void*) braids::wav_bandlimited_comb_5 },
    { "const int16_t", "wav_bandlimited_comb_6", (const void*) braids::wav_bandlimited_comb_6 },
    { "const int16_t", "wav_bandlimited_comb_7", (const void*) braids::wav_bandlimited_comb_7 },
    { "const int16_t", "wav_bandlimited_comb_8", (const void*) braids::wav_bandlimited_comb_8 },
    { "const int16_t", "wav_bandlimited_comb_9", (const void*) braids::wav_bandlimited_comb_9 },
    { "const int16_t", "wav_bandlimited_comb_10", (const void*) braids::wav_bandlimited_comb_10 },
    { "const int16_t", "wav_bandlimited_comb_11", (const void*) braids::wav_bandlimited_comb_11 },
    { "const int16_t", "wav_bandlimited_comb_12", (const void*) braids::wav_bandlimited_comb_12 },
    { "const int16_t", "wav_bandlimited_comb_13", (const void*) braids::wav_bandlimited_comb_13 },
    { "const int16_t", "wav_bandlimited_comb_14", (const void*) braids::wav_bandlimited_comb_14 },
    { "const int16_t", "ws_moderate_overdrive", (const void*) braids::ws_moderate_overdrive },
    { "const int16_t", "ws_violent_overdrive", (const void*) braids::ws_violent_overdrive },
    { "const int16_t", "ws_sine_fold", (const void*) braids::ws_sine_fold },
    { "const int16_t", "ws_tri_fold", (const void*) braids::ws_tri_fold },
    { "const uint8_t", "wt_waves", (const void*) braids::wt_waves },
    { "const uint8_t", "wt_map", (const void*) braids::wt_map },
    { "const uint8_t", "wt_code", (const void*) braids::wt_code },
};
struct Number { const char* name; int value; };
const Number numbers[] = {
    { "LUT_RESONATOR_COEFFICIENT", braids::LUT_RESONATOR_COEFFICIENT },
    { "LUT_RESONATOR_COEFFICIENT_SIZE", braids::LUT_RESONATOR_COEFFICIENT_SIZE },
    { "LUT_RESONATOR_SCALE", braids::LUT_RESONATOR_SCALE },
    { "LUT_RESONATOR_SCALE_SIZE", braids::LUT_RESONATOR_SCALE_SIZE },
    { "LUT_SVF_CUTOFF", braids::LUT_SVF_CUTOFF },
    { "LUT_SVF_CUTOFF_SIZE", braids::LUT_SVF_CUTOFF_SIZE },
    { "LUT_SVF_DAMP", braids::LUT_SVF_DAMP },
    { "LUT_SVF_DAMP_SIZE", braids::LUT_SVF_DAMP_SIZE },
    { "LUT_SVF_SCALE", braids::LUT_SVF_SCALE },
    { "LUT_SVF_SCALE_SIZE", braids::LUT_SVF_SCALE_SIZE },
    { "LUT_GRANULAR_ENVELOPE", braids::LUT_GRANULAR_ENVELOPE },
    { "LUT_GRANULAR_ENVELOPE_SIZE", braids::LUT_GRANULAR_ENVELOPE_SIZE },
    { "LUT_GRANULAR_ENVELOPE_RATE", braids::LUT_GRANULAR_ENVELOPE_RATE },
    { "LUT_GRANULAR_ENVELOPE_RATE_SIZE", braids::LUT_GRANULAR_ENVELOPE_RATE_SIZE },
    { "LUT_BOWING_ENVELOPE", braids::LUT_BOWING_ENVELOPE },
    { "LUT_BOWING_ENVELOPE_SIZE", braids::LUT_BOWING_ENVELOPE_SIZE },
    { "LUT_BOWING_FRICTION", braids::LUT_BOWING_FRICTION },
    { "LUT_BOWING_FRICTION_SIZE", braids::LUT_BOWING_FRICTION_SIZE },
    { "LUT_BLOWING_ENVELOPE", braids::LUT_BLOWING_ENVELOPE },
    { "LUT_BLOWING_ENVELOPE_SIZE", braids::LUT_BLOWING_ENVELOPE_SIZE },
    { "LUT_FLUTE_BODY_FILTER", braids::LUT_FLUTE_BODY_FILTER },
    { "LUT_FLUTE_BODY_FILTER_SIZE", braids::LUT_FLUTE_BODY_FILTER_SIZE },
    { "LUT_FM_FREQUENCY_QUANTIZER", braids::LUT_FM_FREQUENCY_QUANTIZER },
    { "LUT_FM_FREQUENCY_QUANTIZER_SIZE", braids::LUT_FM_FREQUENCY_QUANTIZER_SIZE },
    { "LUT_VCO_DETUNE", braids::LUT_VCO_DETUNE },
    { "LUT_VCO_DETUNE_SIZE", braids::LUT_VCO_DETUNE_SIZE },
    { "LUT_BELL", braids::LUT_BELL },
    { "LUT_BELL_SIZE", braids::LUT_BELL_SIZE },
    { "LUT_ENV_EXPO", braids::LUT_ENV_EXPO },
    { "LUT_ENV_EXPO_SIZE", braids::LUT_ENV_EXPO_SIZE },
    { "LUT_BLOWING_JET", braids::LUT_BLOWING_JET },
    { "LUT_BLOWING_JET_SIZE", braids::LUT_BLOWING_JET_SIZE },
    { "LUT_OSCILLATOR_INCREMENTS", braids::LUT_OSCILLATOR_INCREMENTS },
    { "LUT_OSCILLATOR_INCREMENTS_SIZE", braids::LUT_OSCILLATOR_INCREMENTS_SIZE },
    { "LUT_OSCILLATOR_DELAYS", braids::LUT_OSCILLATOR_DELAYS },
    { "LUT_OSCILLATOR_DELAYS_SIZE", braids::LUT_OSCILLATOR_DELAYS_SIZE },
    { "LUT_ENV_PORTAMENTO_INCREMENTS", braids::LUT_ENV_PORTAMENTO_INCREMENTS },
    { "LUT_ENV_PORTAMENTO_INCREMENTS_SIZE", braids::LUT_ENV_PORTAMENTO_INCREMENTS_SIZE },
    { "WAV_FORMANT_SINE", braids::WAV_FORMANT_SINE },
    { "WAV_FORMANT_SINE_SIZE", braids::WAV_FORMANT_SINE_SIZE },
    { "WAV_FORMANT_SQUARE", braids::WAV_FORMANT_SQUARE },
    { "WAV_FORMANT_SQUARE_SIZE", braids::WAV_FORMANT_SQUARE_SIZE },
    { "WAV_SINE", braids::WAV_SINE },
    { "WAV_SINE_SIZE", braids::WAV_SINE_SIZE },
    { "WAV_BANDLIMITED_COMB_0", braids::WAV_BANDLIMITED_COMB_0 },
    { "WAV_BANDLIMITED_COMB_0_SIZE", braids::WAV_BANDLIMITED_COMB_0_SIZE },
    { "WAV_BANDLIMITED_COMB_1", braids::WAV_BANDLIMITED_COMB_1 },
    { "WAV_BANDLIMITED_COMB_1_SIZE", braids::WAV_BANDLIMITED_COMB_1_SIZE },
    { "WAV_BANDLIMITED_COMB_2", braids::WAV_BANDLIMITED_COMB_2 },
    { "WAV_BANDLIMITED_COMB_2_SIZE", braids::WAV_BANDLIMITED_COMB_2_SIZE },
    { "WAV_BANDLIMITED_COMB_3", braids::WAV_BANDLIMITED_COMB_3 },
    { "WAV_BANDLIMITED_COMB_3_SIZE", braids::WAV_BANDLIMITED_COMB_3_SIZE },
    { "WAV_BANDLIMITED_COMB_4", braids::WAV_BANDLIMITED_COMB_4 },
    { "WAV_BANDLIMITED_COMB_4_SIZE", braids::WAV_BANDLIMITED_COMB_4_SIZE },
    { "WAV_BANDLIMITED_COMB_5", braids::WAV_BANDLIMITED_COMB_5 },
    { "WAV_BANDLIMITED_COMB_5_SIZE", braids::WAV_BANDLIMITED_COMB_5_SIZE },
    { "WAV_BANDLIMITED_COMB_6", braids::WAV_BANDLIMITED_COMB_6 },
    { "WAV_BANDLIMITED_COMB_6_SIZE", braids::WAV_BANDLIMITED_COMB_6_SIZE },
    { "WAV_BANDLIMITED_COMB_7", braids::WAV_BANDLIMITED_COMB_7 },
    { "WAV_BANDLIMITED_COMB_7_SIZE", braids::WAV_BANDLIMITED_COMB_7_SIZE },
    { "WAV_BANDLIMITED_COMB_8", braids::WAV_BANDLIMITED_COMB_8 },
    { "WAV_BANDLIMITED_COMB_8_SIZE", braids::WAV_BANDLIMITED_COMB_8_SIZE },
    { "WAV_BANDLIMITED_COMB_9", braids::WAV_BANDLIMITED_COMB_9 },
    { "WAV_BANDLIMITED_COMB_9_SIZE", braids::WAV_BANDLIMITED_COMB_9_SIZE },
    { "WAV_BANDLIMITED_COMB_10", braids::WAV_BANDLIMITED_COMB_10 },
    { "WAV_BANDLIMITED_COMB_10_SIZE", braids::WAV_BANDLIMITED_COMB_10_SIZE },
    { "WAV_BANDLIMITED_COMB_11", braids::WAV_BANDLIMITED_COMB_11 },
    { "WAV_BANDLIMITED_COMB_11_SIZE", braids::WAV_BANDLIMITED_COMB_11_SIZE },
    { "WAV_BANDLIMITED_COMB_12", braids::WAV_BANDLIMITED_COMB_12 },
    { "WAV_BANDLIMITED_COMB_12_SIZE", braids::WAV_BANDLIMITED_COMB_12_SIZE },
    { "WAV_BANDLIMITED_COMB_13", braids::WAV_BANDLIMITED_COMB_13 },
    { "WAV_BANDLIMITED_COMB_13_SIZE", braids::WAV_BANDLIMITED_COMB_13_SIZE },
    { "WAV_BANDLIMITED_COMB_14", braids::WAV_BANDLIMITED_COMB_14 },
    { "WAV_BANDLIMITED_COMB_14_SIZE", braids::WAV_BANDLIMITED_COMB_14_SIZE },
    { "WS_MODERATE_OVERDRIVE", braids::WS_MODERATE_OVERDRIVE },
    { "WS_MODERATE_OVERDRIVE_SIZE", braids::WS_MODERATE_OVERDRIVE_SIZE },
    { "WS_VIOLENT_OVERDRIVE", braids::WS_VIOLENT_OVERDRIVE },
    { "WS_VIOLENT_OVERDRIVE_SIZE", braids::WS_VIOLENT_OVERDRIVE_SIZE },
    { "WS_SINE_FOLD", braids::WS_SINE_FOLD },
    { "WS_SINE_FOLD_SIZE", braids::WS_SINE_FOLD_SIZE },
    { "WS_TRI_FOLD", braids::WS_TRI_FOLD },
    { "WS_TRI_FOLD_SIZE", braids::WS_TRI_FOLD_SIZE },
    { "WT_WAVES", braids::WT_WAVES },
    { "WT_WAVES_SIZE", braids::WT_WAVES_SIZE },
    { "WT_MAP", braids::WT_MAP },
    { "WT_MAP_SIZE", braids::WT_MAP_SIZE },
    { "WT_CODE", braids::WT_CODE },
    { "WT_CODE_SIZE", braids::WT_CODE_SIZE },
    { "CHR_CHARACTERS_SIZE", braids::CHR_CHARACTERS_SIZE },
};

const char* const helpers = R"PRE(
static inline int16_t plx_i824s(const int16_t* t,uint32_t p){int32_t a=t[p>>24],b=t[(p>>24)+1];return (int16_t)(a+((b-a)*(int32_t)((p>>8)&0xffff)>>16));}
static inline uint16_t plx_i824u(const uint16_t* t,uint32_t p){uint32_t a=t[p>>24],b=t[(p>>24)+1];return (uint16_t)(a+((b-a)*(uint32_t)((p>>8)&0xffff)>>16));}
static inline int16_t plx_i824b(const uint8_t* t,uint32_t p){int32_t a=t[p>>24],b=t[(p>>24)+1];return (int16_t)((a<<8)+((b-a)*(int32_t)(p&0xffffff)>>16)-32768);}
#define PLX_BY_TABLE(t,s,u,b) _Generic((t)+0,int16_t*:s,uint16_t*:u,uint8_t*:b)
#define stmlib_Interpolate824(t,p) PLX_BY_TABLE(t,plx_i824s,plx_i824u,plx_i824b)(t,p)
static inline int16_t plx_i88s(const int16_t* t,uint16_t i){int32_t a=t[i>>8],b=t[(i>>8)+1];return (int16_t)(a+((b-a)*(int32_t)(i&0xff)>>8));}
static inline uint16_t plx_i88u(const uint16_t* t,uint16_t i){int32_t a=t[i>>8],b=t[(i>>8)+1];return (uint16_t)(a+((b-a)*(int32_t)(i&0xff)>>8));}
#define stmlib_Interpolate88(t,i) _Generic((t)+0,int16_t*:plx_i88s,uint16_t*:plx_i88u)(t,i)
static inline int16_t stmlib_Interpolate1022(const int16_t* t,uint32_t p){int32_t a=t[p>>22],b=t[(p>>22)+1];return (int16_t)(a+((b-a)*(int32_t)((p>>6)&0xffff)>>16));}
static inline int16_t stmlib_Interpolate115(const int16_t* t,uint16_t p){int32_t a=t[p>>5],b=t[(p>>5)+1];return (int16_t)(a+((b-a)*(int32_t)(p&0x1f)>>5));}
static inline int16_t plx_blend16(int32_t a,int32_t b,uint16_t m){return (int16_t)(a+((b-a)*(int32_t)m>>16));}
#define stmlib_Crossfade(s,t,p,m) plx_blend16(stmlib_Interpolate824(s,p),stmlib_Interpolate824(t,p),m)
#define stmlib_Crossfade1022(s,t,p,m) plx_blend16(stmlib_Interpolate1022(s,p),stmlib_Interpolate1022(t,p),m)
#define stmlib_Crossfade115(s,t,p,m) plx_blend16(stmlib_Interpolate115(s,p),stmlib_Interpolate115(t,p),m)
static inline int16_t plx_mixs(int16_t a,int16_t b,uint16_t m){return (int16_t)((a*(65535-m)+b*m)>>16);}
static inline uint16_t plx_mixu(uint16_t a,uint16_t b,uint16_t m){return (uint16_t)((a*(65535-m)+b*m)>>16);}
#define stmlib_Mix(a,b,m) _Generic((a),uint16_t:plx_mixu,default:plx_mixs)(a,b,m)
#define CLIP(x) if (x < -32767) x = -32767; if (x > 32767) x = 32767;
#define CONSTRAIN(var,min,max) if (var < (min)) { var = (min); } else if (var > (max)) { var = (max); }
static uint32_t stmlib_rng=PLX_SEED;
static inline uint32_t stmlib_Random_state(void){return stmlib_rng;}
static inline void stmlib_Random_Seed(uint32_t s){stmlib_rng=s;}
static inline uint32_t stmlib_Random_GetWord(void){stmlib_rng=stmlib_rng*1664525u+1013904223u;return stmlib_rng;}
static inline int16_t stmlib_Random_GetSample(void){return (int16_t)(stmlib_Random_GetWord()>>16);}
static inline float stmlib_Random_GetFloat(void){return (float)stmlib_Random_GetWord()/4294967296.0f;}
)PRE";

// From parameter_interpolation.h of Braids (Copyright 2012 Emilie Gillet, MIT licence, see third_party/braids)
const char* const interpolation = R"PRE(
#define BEGIN_INTERPOLATE_PARAMETERS \
  int32_t parameter_0_start = previous_parameter_[0]; \
  int32_t parameter_1_start = previous_parameter_[1]; \
  int32_t parameter_0_delta = parameter_[0] - previous_parameter_[0]; \
  int32_t parameter_1_end = parameter_[1] - previous_parameter_[1]; \
  int32_t parameter_increment = 32767 / size; \
  int32_t parameter_xfade = 0;
#define INTERPOLATE_PARAMETERS \
  parameter_xfade += parameter_increment; \
  int32_t parameter_0 = parameter_0_start + \
      (parameter_0_delta * parameter_xfade >> 15); \
  int32_t parameter_1 = parameter_0_start + \
      (parameter_0_delta * parameter_xfade >> 15);
#define END_INTERPOLATE_PARAMETERS \
  previous_parameter_[0] = parameter_[0]; \
  previous_parameter_[1] = parameter_[1];
#define BEGIN_INTERPOLATE_PARAMETER_0 \
  int32_t parameter_0_start = previous_parameter_[0]; \
  int32_t parameter_0_delta = parameter_[0] - previous_parameter_[0]; \
  int32_t parameter_increment = 32767 / size; \
  int32_t parameter_xfade = 0;
#define INTERPOLATE_PARAMETER_0 \
  parameter_xfade += parameter_increment; \
  int32_t parameter_0 = parameter_0_start + \
      (parameter_0_delta * parameter_xfade >> 15);
#define END_INTERPOLATE_PARAMETER_0 \
  previous_parameter_[0] = parameter_[0];
#define BEGIN_INTERPOLATE_PARAMETER_1 \
  int32_t parameter_1_start = previous_parameter_[1]; \
  int32_t parameter_1_delta = parameter_[1] - previous_parameter_[1]; \
  int32_t parameter_increment = 32767 / size; \
  int32_t parameter_xfade = 0;
#define INTERPOLATE_PARAMETER_1 \
  parameter_xfade += parameter_increment; \
  int32_t parameter_1 = parameter_1_start + \
      (parameter_1_delta * parameter_xfade >> 15);
#define END_INTERPOLATE_PARAMETER_1 \
  previous_parameter_[1] = parameter_[1];
#define BEGIN_INTERPOLATE_PARAMETER \
  int32_t parameter_start = previous_parameter_; \
  int32_t parameter_delta = parameter_ - previous_parameter_; \
  int32_t parameter_increment = 32767 / size; \
  int32_t parameter_xfade = 0;
#define INTERPOLATE_PARAMETER \
  parameter_xfade += parameter_increment; \
  int32_t parameter = parameter_start + \
      (parameter_delta * parameter_xfade >> 15);
#define END_INTERPOLATE_PARAMETER \
  previous_parameter_ = parameter_;
#define BEGIN_INTERPOLATE_PHASE_INCREMENT \
  uint32_t phase_increment = previous_phase_increment_; \
  uint32_t phase_increment_increment = \
      previous_phase_increment_ < phase_increment_ \
      ? (phase_increment_ - previous_phase_increment_) / size \
      : ~((previous_phase_increment_ - phase_increment_) / size);
#define INTERPOLATE_PHASE_INCREMENT \
  phase_increment += phase_increment_increment;
#define END_INTERPOLATE_PHASE_INCREMENT \
  previous_phase_increment_ = phase_increment;
)PRE";

bool namesWord (const std::string& code, const std::string& w)
{
    auto id = [] (char c) { return std::isalnum ((unsigned char) c) || c == '_'; };
    for (size_t at = 0; (at = code.find (w, at)) != std::string::npos; at += w.size()) if ((at == 0 || ! id (code[at - 1])) && (at + w.size() >= code.size() || ! id (code[at + w.size()]))) return true;
    return false;
}
void replace (std::string& s, const std::string& a, const std::string& b) { for (size_t at = 0; (at = s.find (a, at)) != std::string::npos;) { if (at && (std::isalnum ((unsigned char) s[at - 1]) || s[at - 1] == '_')) { at += a.size(); continue; } s.replace (at, a.size(), b); at += b.size(); } }
}

void Braids::plainNames (std::string& s)
{
    if (s.find ("::") == std::string::npos) return;
    replace (s, "stmlib::Random::", "stmlib_Random_"); replace (s, "stmlib::", "stmlib_"); replace (s, "braids::", "braids_");
}

const char* Braids::macrosFor (const std::string& code) { return code.find ("INTERPOLATE_P") != std::string::npos && code.find ("define INTERPOLATE_P") == std::string::npos ? interpolation : ""; }

std::string Braids::declarationsFor (const std::string& code)
{
    std::string o; if (code.find ("stmlib_") != std::string::npos) o = helpers; if (code.find ("braids_") == std::string::npos) return o;
    for (auto& t : tables) if (namesWord (code, std::string ("braids_") + t.name)) o += std::string ("extern ") + t.type + " braids_" + t.name + "[];\n";
    for (auto& n : numbers) if (namesWord (code, std::string ("braids_") + n.name)) o += std::string ("#define braids_") + n.name + " " + std::to_string (n.value) + "\n";
    return o;
}

void Braids::addSymbols (std::unordered_map<std::string, void*>& m) { for (auto& t : tables) m[std::string ("braids_") + t.name] = const_cast<void*> (t.data); }
