#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Controls.h"
#include "../engine/Bundle.h"
#include "Resampler.h"
#include <thread>

struct SharedLibrary : juce::ChangeBroadcaster, private juce::AsyncUpdater   // one copy of the module library per process; tells when it was loaded again
{
    SharedLibrary(); ~SharedLibrary() override; std::shared_ptr<Library> lib; TrustStore trust; juce::String problem;     // problem: unpacking failed
    std::shared_ptr<Library> current() const { const juce::ScopedLock sl (lock); return lib; }      // for other threads than the message thread
    void use (std::shared_ptr<Library>, bool tell = true);                                          // message thread
    // Message thread. Checks the bundled files (or skips that) and loads all modules again in the background, then calls `done`.
    enum class Refresh { modulesOnly, repair, replaceChanged }; using Done = std::function<void (const Bundle::Report&)>;
    bool refresh (Refresh, Done); bool isBusy() const { return busy; }
    static std::shared_ptr<Library> load();                                                         // reads all module files, any thread
    static juce::File patches() { return Folders::library().getChildFile ("patches"); }             // the ones that come with Plugxoloti
private:
    void handleAsyncUpdate() override; friend struct PlugTest;
    juce::CriticalSection lock; std::thread worker; bool busy = false; Done whenDone; Bundle::Report report; std::shared_ptr<Library> loaded;
};

class PlugxolotiProcessor : public juce::AudioProcessor, private juce::Thread, private juce::Timer, private juce::ChangeListener
{
public:
    static constexpr int numMacros = 64;
    PlugxolotiProcessor(); ~PlugxolotiProcessor() override;

    // ---- document (message thread) ----
    std::shared_ptr<PatchDoc> doc; juce::File file;
    std::map<int, Control> controls;                                    // by macro index
    int createControl (Control::Kind, const juce::String& name);        // returns the macro index, -1 if all 64 are used
    void addTarget (int macro, const juce::String& path, const juce::String& param); void removeTarget (const juce::String& path, const juce::String& param);
    int controlFor (const juce::String& path, const juce::String& param) const;
    void setControl (int macro, float normalised, bool gesture = true); void controlsChanged(); void renamePath (const juce::String& from, const juce::String& to);
    int learning = -1, assigning = -1; juce::ChangeBroadcaster controlsBroadcast; std::atomic<int> midiActivity { 0 };
    static juce::String pinName (int pin) { if (pin == 10) return "S2"; if (pin == 21) return "S1"; /* the buttons on the board */ return "P" + juce::String::charToString ((juce::juce_wchar) ('A' + pin / 16)) + juce::String (pin % 16); }
    static int pinNumber (const juce::String& n) { return n == "S2" ? 10 : n == "S1" ? 21 : n.length() < 3 ? -1 : juce::jlimit (0, AudioIO::numPins - 1, (int) (n[1] - 'A') * 16 + n.substring (2).getIntValue()); }
    struct Screen { int x = -1, y = 8, scale = 3, colour = 0; bool hidden = false; } screens[2];      // where and how the OLED displays are shown
    bool hasDisplay = false, hasHostPort = false;                       // the patch drives an OLED / listens to the USB port for controllers
    std::map<int, PinRole> pins;                                        // pins the current patch uses
    float pinValue (int pin) const; void setPin (int pin, float); bool lamp (int pin) const;
    std::shared_ptr<PatchDoc> subDocOf (const NodeDoc&, const PatchDoc& owner) const;
    const ParamDef* findParam (const juce::String& path, const juce::String& param, ModuleDef::Ptr& keepAlive);
    juce::MidiKeyboardState keyboard;
    juce::String openMidiInput (const juce::String& id), openMidiOutput (const juce::String& id);   // devices opened by the plugin itself; "" closes; returns an error text
    juce::String midiInId, midiOutId;
    // Stop: silence at once, then unload every module (their memory and background threads too). Start loads the patch fresh.
    void setStopped (bool); bool isStopped() const { return stopped.load(); }
    // Code from patches: may this run? See Trust.h
    bool allowed (const NodeDoc&) const; bool isVerifiedSub (const NodeDoc&, const PatchDoc& owner) const;
    void approveOwn (const NodeDoc&);                                   // code the user wrote or changed here
    void approveAllIn (const PatchDoc&);                                // a private copy of a verified sub-patch
    void setAttrib (NodeDoc&, const AttribDef&, const juce::String& value);
    void beginEdit();                 // snapshot for undo; call before changing `doc`
    void changed();                   // rebuild after a change
    bool undo(); bool redo();
    void saveControlsBeside (const juce::File&) const;
    void setDocument (std::shared_ptr<PatchDoc>, const juce::File&);
    void setParam (const juce::String& path, const juce::String& param, double v) { engine.setParam (path, param, v); }
    NodeDoc* findPath (const juce::String& path);
    static ModuleDef::Ptr defOf (const NodeDoc&, const Library&);
    juce::ChangeBroadcaster documentChanged, buildFinished;
    juce::StringArray askedCode; /* hashes the user was already asked about */ Engine::Report lastReport; std::atomic<float> cpu { 0 };
    juce::SharedResourcePointer<SharedLibrary> shared; Engine engine;
    MacroParam* macros[numMacros] {};
    static BusesProperties buses();

    void prepareToPlay (double, int) override; void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return true; } double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; } void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override; void setStateInformation (const void*, int) override;
private:
    void run() override; void timerCallback() override; void changeListenerCallback (juce::ChangeBroadcaster*) override { changed(); documentChanged.sendChangeMessage(); }     // the library was loaded again
    void runBlock(); void primeOutput();
    std::atomic<bool> stopped { false }; bool silenced = false; int prime = 16;
    juce::CriticalSection queueLock; std::shared_ptr<const PatchDoc> queued; std::atomic<bool> building { false }; std::atomic<int> builds { 0 }; int seenBuilds = 0; Engine::Report threadReport;
    std::vector<std::shared_ptr<PatchDoc>> undoStack, redoStack; float shownMacro[numMacros] {};
    // audio
    double hostRate = 48000; Resampler up, down; static constexpr int numCh = 10;   // stereo audio + 8 CV
    float inBlock[numCh][16] {}, outBlock[numCh][16] {}; int fill = 0, activeCh = 2; std::vector<float> fifo[numCh]; size_t fifoRead = 0, fifoWrite = 0, fifoMask = 0;
    // controls <-> audio thread
    std::atomic<float> live[numMacros] {}; float lastParam[numMacros] {}; std::atomic<uint64_t> touched { 0 };
    ControlPlan* ctlNow = nullptr; std::atomic<ControlPlan*> ctlNext { nullptr }, ctlOld { nullptr };
    std::vector<std::pair<juce::String, juce::String>> resolveTarget (const juce::String& path, const juce::String& param);
    bool controlMidi (const uint8_t* d, int n); void saveControls (juce::XmlElement&) const; void loadControls (const juce::XmlElement&);
    juce::AbstractFifo learnFifo { 256 }, feedbackFifo { 256 }; std::array<std::array<uint8_t, 3>, 256> learnData {}, feedbackData {};
    juce::MidiMessageCollector collector; juce::MidiBuffer extraMidi; std::unique_ptr<juce::MidiInput> midiInDev; std::unique_ptr<juce::MidiOutput> midiOutDev; juce::SpinLock midiOutLock; std::atomic<bool> collecting { false };
    friend struct PlugTest;
    bool wasPlaying = false; double nextClock = 0;
    JUCE_DECLARE_WEAK_REFERENCEABLE (PlugxolotiProcessor)
};
