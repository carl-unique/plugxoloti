// User-made controls. Each one is a host-automatable parameter that can drive any number of module knobs,
// follow a learned MIDI controller, and feed the ctrl/macro module (so it can become a CV signal).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../engine/Engine.h"

struct ControlTarget { juce::String path, param; double lo = 0, hi = 64; };
struct MidiBinding
{
    enum Type { None, CC, Note, PitchBend, Pressure } type = None; int channel = 1, number = 0;
    juce::String text() const { const auto c = " ch" + juce::String (channel); switch (type) { case CC: return "CC" + juce::String (number) + c; case Note: return juce::MidiMessage::getMidiNoteName (number, true, true, 3) + c; case PitchBend: return "Bend" + c; case Pressure: return "Press" + c; default: return {}; } }
};
struct Control { enum Kind { Knob, Slider, Button, Toggle } kind = Knob; juce::String name; std::vector<ControlTarget> targets; MidiBinding midi; bool feedback = true; };

class MacroParam : public juce::AudioParameterFloat
{
public:
    explicit MacroParam (int i) : AudioParameterFloat (juce::ParameterID ("macro" + juce::String (i + 1), 1), "Control " + juce::String (i + 1), 0.0f, 1.0f, 0.0f), base ("Control " + juce::String (i + 1)) {}
    juce::String getName (int max) const override { const juce::ScopedLock sl (lock); return (label.isEmpty() ? base : label).substring (0, max); }
    bool setLabel (const juce::String& s) { const juce::ScopedLock sl (lock); if (label == s) return false; label = s; return true; }
private:
    juce::CriticalSection lock; juce::String label, base;
};

// Everything the audio thread needs, prepared by the message thread.
struct ControlPlan
{
    struct Target { int macro; std::shared_ptr<Instance> inst; int index; ParamCurve curve; bool stepped; double lo, hi; };
    struct Bind { int macro; MidiBinding midi; Control::Kind kind; };
    std::vector<Target> targets; std::vector<Bind> binds;
};
