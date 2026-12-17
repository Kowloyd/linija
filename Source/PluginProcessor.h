#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include "LinijaDSP.h"

namespace ids
{
    // NOTE: order matters (indices are used by the processor and the MIDI map) - only append.
    inline const juce::StringArray all {
        "time", "feedback", "tone", "mix",
        "pitch", "detune", "shift", "offset",
        "rate", "depth", "phase", "level",
        "direction", "shiftmode", "routing", "pstereo", "wave", "target",
        "sync", "division", "midipitch", "bypass",
        "midithru", "ccout",
        "locut", "hicut", "stereomode" };
    constexpr int numParams = 27;
}

struct TapTempo
{
    double last = -1.0; double sum = 0; int count = 0;
    double tap (double nowMs)   // returns averaged interval in ms, or -1
    {
        const double dt = nowMs - last; last = nowMs;
        if (dt <= 40.0 || dt > 3200.0) { sum = 0; count = 0; return -1.0; }
        if (count >= 3) { sum = sum / count * 2.0; count = 2; }
        sum += dt; ++count;
        return sum / count;
    }
};

class LinijaProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    LinijaProcessor();
    ~LinijaProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "_LINIJA_"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    // host program list = factory presets
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // ---- presets (factory + user files). Message thread only.
    int  getNumFactoryPresets() const;
    juce::StringArray getAllPresetNames() const;   // factory first, then user
    int  getPresetIndex() const      { return presetIndex.load(); }
    juce::String getPresetName() const { const juce::ScopedLock sl (presetLock); return presetName; }
    void loadPreset (int index);
    bool saveUserPreset (const juce::String& name);          // "Save As" (creates or overwrites <name>)
    bool saveCurrentUserPreset();                            // "Save"  (overwrites the selected user preset)
    bool renameUserPreset (int index, const juce::String& newName);
    bool deleteUserPreset (int index);
    bool importPresetFile (const juce::File& file);          // copies a .linija file into the user folder and loads it
    bool userPresetExists (const juce::String& name) const;
    bool isPresetModified() const;                           // parameters differ from the loaded preset
    bool isUserPreset (int index) const { return index >= getNumFactoryPresets(); }
    void rescanUserPresets();
    juce::File getUserPresetFolder() const;
    int  getPresetListVersion() const { return presetListVersion.load(); }

    // ---- MIDI learn (index into ids::all, or one of the virtual targets)
    static constexpr int kTapTarget = 100;
    static constexpr int kPresetTarget = 101;
    void startLearn (int target)  { learnTarget.store (target); }
    void cancelLearn()            { learnTarget.store (-1); }
    int  getLearnTarget() const   { return learnTarget.load(); }
    void clearMapping (int target);
    int  getCCFor (int target) const;

    void tapFromGui();

    // MIDI activity counters for the GUI LEDs
    std::atomic<int> midiInActivity { 0 }, midiOutActivity { 0 };
    std::atomic<float> effectiveTimeMs { 420.0f };   // delay time actually used (after tempo sync), for the TAP LED

    // GUI zoom (0.5 .. 1.5), saved with the session
    std::atomic<float> uiScale { 1.0f };

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void applyValues (const juce::ValueTree& paramsTree);

    linija::Engine engine;
    std::array<std::atomic<float>*, ids::numParams> raw {};
    std::array<juce::RangedAudioParameter*, ids::numParams> params {};   // cached: no string lookups on the audio thread
    juce::MidiBuffer midiScratch;                                         // pre-allocated MIDI output buffer
    juce::AudioProcessorParameter* bypassParam = nullptr;

    // MIDI state (audio thread writes, timer applies to host-visible parameters)
    std::array<std::atomic<int>, 128> ccMap;
    std::atomic<int> learnTarget { -1 };
    std::array<std::atomic<float>, ids::numParams> pending;
    std::atomic<int> pendingProgram { -1 };
    std::atomic<float> pendingTapMs { -1.0f };
    std::array<int, 128> lastCCValue {};
    std::array<int, ids::numParams> lastSentCC {};
    std::array<int, ids::numParams> ccOutHold {};   // blocks to wait before echoing a param that came in via CC
    int lastSentProgram = -1;

    float midiPitchHold = 0.0f; int midiPitchHoldSamples = 0;
    TapTempo midiTap, guiTap;
    double sampleCounter = 0.0, sr = 44100.0;

    std::atomic<int> presetIndex { 0 }, presetListVersion { 0 };
    juce::String presetName;
    juce::CriticalSection presetLock;
    std::array<float, ids::numParams> presetSnapshot {};   // normalised values right after a preset load/save
    void takeSnapshot();
    void setPresetName (const juce::String& n) { const juce::ScopedLock sl (presetLock); presetName = n; }
    juce::Array<juce::File> userPresetFiles;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LinijaProcessor)
};
