#pragma once
#include <string>
#include <unordered_map>

// Tables and helpers of Mutable Instruments Braids that the board keeps in its firmware (third_party/braids). Modules reach them as "braids::..." and "stmlib::...".
struct Braids
{
    static void plainNames (std::string& code);                         // braids::wav_sine -> braids_wav_sine
    static std::string declarationsFor (const std::string& code);       // only the tables that the code names
    static const char* macrosFor (const std::string& code);              // macros that name members of the module's class
    static void addSymbols (std::unordered_map<std::string, void*>&);
};
