#pragma once
#include <string>
#include <unordered_map>

// Effects and voices of Mutable Instruments (Rings, Elements, Clouds, Warps, Streams). They are C++ templates, which MIR cannot compile, so they are part of the
// program (third_party/mutable_instruments). A module that uses "rings_fx::Reverb" gets a small class of that name whose functions call the built-in one.
struct Mutable
{
    static void withoutTemplates (std::string& headers);                // takes out the part that brings such an effect along as C++ templates
    static void plainNames (std::string& code);                         // rings_fx::Reverb -> Reverb
    static bool isUsed (const std::string& code);
    static std::string classesFor (const std::string& code);            // C++, for Cxx
    static void addSymbols (std::unordered_map<std::string, void*>&);
};
