// Code that arrives inside a patch is not run until the user has approved exactly that code.
// Verified = the files that came with Plugxoloti (folders plugxoloti, factory, ksoloti, contrib), as long as nobody changed them.
// Everything else (embedded modules, script text, .axs files next to a patch, community and user modules) is refused by the engine until its hash is in the TrustStore.
#pragma once
#include "ModuleDef.h"

struct CodeReview
{
    struct Finding { int line; bool serious; juce::String what; };
    juce::StringArray paths;                       // modules in the patch using this code
    juce::String title, hash, text, bare;          // full module for reading; "bare" = without comments, exactly what gets compiled
    std::vector<Finding> findings;                 // line numbers fit both texts
    bool verified = false, network = false;        // network: a library module that wants to use the network

    using Attribs = std::map<juce::String, juce::String>;
    static bool needsApproval (const ModuleDef&, const Attribs&);
    static bool isShipped (const ModuleDef&);                           // the module and the files it includes are the ones that came with Plugxoloti
    static bool usesNetwork (const ModuleDef&); static const char* blockedText (const ModuleDef&);
    static juce::String hashOf (const ModuleDef&, const Attribs&);                                       // covers everything that can end up in the compiled code
    static CodeReview make (const ModuleDef&, const Attribs&, const juce::String& path);
};

class TrustStore      // shared by all instances; other running copies pick up changes from the file
{
public:
    explicit TrustStore (juce::File f = defaultFile()) : file (std::move (f)) {}
    static juce::File defaultFile(); static juce::File testFile;     // tests must not touch the user's list
    bool approved (const juce::String& hash);
    void approve (const juce::String& hash, const juce::String& title);
    void withdraw (const juce::String& hash);
private:
    void load(); void save();
    juce::CriticalSection lock; juce::File file; juce::int64 stamp = 0; std::map<juce::String, juce::String> entries; bool loaded = false;
};
