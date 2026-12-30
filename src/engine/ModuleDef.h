// Module definitions (Axoloti .axo files) and their translation to a C unit for the JIT.
#pragma once
#include <juce_core/juce_core.h>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

enum class PortType { Bool, Int, Frac, Buffer, String };

struct PortDef   { juce::String name; PortType type; };
struct ParamDef  { juce::String name, type; double defaultValue = 0; int minValue = 0, maxValue = 0; bool isFrac() const { return type.startsWith ("frac32"); } bool isSigned() const { return type.startsWith ("frac32.s"); } };
struct AttribDef { juce::String name, kind; juce::StringArray menu, cvalues; juce::String defaultValue; bool code = false; /* what the user enters becomes program code, not a number or a text in quotes: runs only when approved */ };
struct DisplayDef{ juce::String name, type; int length = 1; bool label = true; bool isArray() const { return type.contains ("128") || type.startsWith ("frac4"); } };

struct ModuleDef
{
    using Ptr = std::shared_ptr<const ModuleDef>;
    juce::String id, uuid, sha, description, author;   // id is the library path, e.g. "osc/saw"
    juce::StringArray upgradeShas, includes;
    juce::File file, root;                             // unverified modules may only include files below root
    bool verified = false;                             // from the installed library; anything else needs the user's approval, see Trust.h
    std::vector<PortDef> inlets, outlets;
    std::vector<ParamDef> params;
    std::vector<AttribDef> attribs;
    std::vector<DisplayDef> displays;
    juce::String declaration, init, krate, srate, dispose, midi;
    bool needsHardware() const;                        // talks to I2C, SPI, PWM, DAC or serial devices

    static std::vector<Ptr> parseFile (const juce::File&, const juce::MemoryBlock& content, const juce::String& idPrefix, const juce::File& root = {}, bool verified = false);
    static Ptr parse (const juce::XmlElement&, const juce::String& idPrefix, const juce::File&);
    int findInlet (const juce::String&) const;
    int findOutlet (const juce::String&) const;
};

class Library
{
public:
    void addFolder (const juce::File& objectsRoot, bool verified);
    static std::function<bool (const juce::File&, const juce::MemoryBlock&)> original;     // set: a file in a verified folder counts only while its content is what we shipped
    static bool isOriginal (const juce::File&);
    bool subPatchVerified (const juce::String& id) const { return verifiedSubs.count (subPatches.count (id) ? id : movedTo (id)) > 0; }
    ModuleDef::Ptr find (const juce::String& id, const juce::String& uuid = {}, const juce::String& sha = {}) const;
    std::vector<ModuleDef::Ptr> variants (const juce::String& id) const;
    const std::multimap<juce::String, ModuleDef::Ptr>& all() const { return byId; }
    juce::File subPatch (const juce::String& id) const { auto it = subPatches.find (id); if (it == subPatches.end()) it = subPatches.find (movedTo (id)); return it == subPatches.end() ? juce::File() : it->second; }
    juce::String movedTo (const juce::String& id) const;    // for names that do not exist: the same name spelled in other case or in another folder, if there is only one
    const std::map<juce::String, juce::File>& allSubPatches() const { return subPatches; }
    // Modules that cannot do anything useful in software: not offered in the browser, but old patches using them still load.
    void hideUnusable (const juce::File& listOfFailingModules);
    bool hidden (const juce::String& id) const { return hiddenIds.count (id) > 0; }
    void replace (ModuleDef::Ptr);    // hot-swap a definition after the user edits it
private:
    std::multimap<juce::String, ModuleDef::Ptr> byId;
    std::map<juce::String, ModuleDef::Ptr> byHash;
    std::map<juce::String, std::set<juce::String>> byLastName;      // last part of the name in small letters -> names
    std::set<juce::String> hiddenIds, verifiedSubs;
    std::map<juce::String, juce::File> subPatches;   // .axs files usable as modules
};

juce::String charEscape (const juce::String&);

struct CodeReview;
bool isPlainRelativePath (const juce::String&);     // no drive, network share or absolute path
int paramCurveIndex (const ParamDef&);      // defined with the curves in Engine.cpp

struct CodeGen
{
    struct Ref { const ModuleDef* def; std::map<juce::String, juce::String> attribs; };  // object pointed at by an objref attribute
    struct Includes { std::string text; bool needsOS = false, altered = false; /* a library file that is not as shipped */ juce::String missing; juce::StringArray names; };
    static Includes includesOf (const ModuleDef&, bool trusted);
    static juce::File libraryRoot;                              // the installed library: "lib:path" includes are looked up here. Several threads read it, see Folders::below
    static void makePortable (ModuleDef&);                      // for a private copy of a library module: "./x.h" becomes "lib:.../x.h"
    static std::string withoutComments (const std::string&);
    struct Result { std::string source; std::string error; std::map<std::string, std::pair<juce::String, std::string>> externs; }; // extern symbol -> (attribute, symbol in target)
    static Result generateUnsafe (const ModuleDef&, const std::map<juce::String, juce::String>&, const std::map<juce::String, Ref>&, const std::map<juce::String, juce::String>&, unsigned, bool trusted);
    static Result generate (const ModuleDef&, const std::map<juce::String, juce::String>& attribs,
                            const std::map<juce::String, Ref>& refs, const std::map<juce::String, juce::String>& builtins, unsigned seed, bool trusted = false);
};
