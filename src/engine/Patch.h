// Editable patch document; reads and writes Axoloti .axp/.axs files.
#pragma once
#include "ModuleDef.h"
#include <set>

struct PatchDoc;
struct NodeDoc
{
    enum Kind { Module, Patcher, Embedded, Comment } kind = Module;
    juce::String type, uuid, sha, name;
    int x = 0, y = 0;
    std::map<juce::String, double> params;
    std::set<juce::String> onParent;
    std::map<juce::String, juce::String> attribs;
    std::shared_ptr<PatchDoc> sub;                 // Patcher
    ModuleDef::Ptr embedded;                       // Embedded: definition stored inside the patch
    std::shared_ptr<const juce::XmlElement> raw;   // original element: keeps presets, modulators etc. on save
};
struct WireDoc { juce::String srcNode, outlet, dstNode, inlet; bool operator== (const WireDoc&) const = default; };

struct PatchDoc
{
    std::vector<NodeDoc> nodes; std::vector<WireDoc> wires;
    juce::String mode = "no", notes; int midiChannel = 1;
    std::shared_ptr<const juce::XmlElement> rawSettings;
    juce::File folder;     // for relative sub-patches

    static std::shared_ptr<PatchDoc> fromXml (const juce::XmlElement&, const juce::File& folder);
    juce::File localSubPatch (const juce::String& type) const;     // an .axs file next to the patch
    static std::shared_ptr<PatchDoc> load (const juce::File&);
    std::unique_ptr<juce::XmlElement> toXml() const;
    std::shared_ptr<PatchDoc> clone() const;       // deep copy, handed to the build thread
    NodeDoc* find (const juce::String& name);
    const NodeDoc* find (const juce::String& name) const { return const_cast<PatchDoc*> (this)->find (name); }
    juce::String uniqueName (const juce::String& base) const;
    void connect (const WireDoc&);                 // an inlet takes one source: replaces any existing wire
    void removeNode (const juce::String& name);
    void renameNode (const juce::String& from, const juce::String& to);
};
