#pragma once
#include "Processor.h"
#include <juce_gui_extra/juce_gui_extra.h>

class PatchCanvas; class ModuleBrowser; class CodePanel; class ControlPanel; class ReviewPanel; class OledView;

class PlugxolotiEditor : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    explicit PlugxolotiEditor (PlugxolotiProcessor&); ~PlugxolotiEditor() override;
    void resized() override; void paint (juce::Graphics&) override; bool keyPressed (const juce::KeyPress&) override;
    void openBrowser (juce::Point<int> canvasPos); void closeBrowser(); void editModule (const juce::String& nodeName); void closeCode();
    void documentRefreshed() { changeListenerCallback (&proc.documentChanged); } void openPatch (std::shared_ptr<PatchDoc>, const juce::File&); int countOverlaps(); void showControls (bool); void enter (const juce::String& patcherName); void leave();
    juce::Rectangle<int> canvasArea() const; void beginEdit(); void makeLocal(); void showCode (const juce::String& nodeName); void openReview (std::vector<CodeReview>, bool asking); void closeReview(); void askAboutCode(); int reviewCount() const; bool isAsking() const; void applyCode();
    bool fromFile = false, fromLibrary = false; /* set by view() */ PatchDoc* view(); juce::String prefix() const { return path.isEmpty() ? juce::String() : path.joinIntoString ("/") + "/"; }
    PlugxolotiProcessor& proc; juce::StringArray path;   // open sub-patch
    juce::String status, errorTip;
private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override; void timerCallback() override; void updateStatus(); void openFile(); void saveFile (bool as);
    void libraryMenu(); void refreshLibrary (SharedLibrary::Refresh); static juce::String describe (const Bundle::Report&, SharedLibrary::Refresh);
    juce::TextButton bNew { "New" }, bOpen { "Open" }, bSave { "Save" }, bUndo { "Undo" }, bRedo { "Redo" }, bAdd { "+ Module" }, bLibrary { "Library" }, bUp { "Back" }, bControls { "Controls" }, bStop { "Stop" }, bBlocked, bScreen { "Screen" }; juce::Label lStatus, lPath;
    juce::Viewport viewport; std::unique_ptr<PatchCanvas> canvas; std::unique_ptr<ModuleBrowser> browser; std::unique_ptr<CodePanel> code; std::unique_ptr<ReviewPanel> review; juce::OwnedArray<OledView> oleds; std::map<juce::String, std::pair<juce::String, std::shared_ptr<PatchDoc>>> opened; std::unique_ptr<ControlPanel> controls; bool tidy = false; std::unique_ptr<juce::FileChooser> chooser; juce::TooltipWindow tips { this, 500 };
    juce::LookAndFeel_V4 lnf;
    friend class PatchCanvas; friend struct PlugTest;
};
