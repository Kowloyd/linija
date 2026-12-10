#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include "LinijaDSP.h"

namespace ids
{
    inline const juce::StringArray all {
        "time", "feedback", "tone", "mix",
        "pitch", "detune", "shift", "offset",
        "rate", "depth", "phase", "level",
        "direction", "shiftmode", "routing", "pstereo", "wave", "target",
        "sync", "division", "midipitch", "bypass" };
}

struct TapTempo
{
    double last = -1.0; double sum = 0; int count = 0;
    // returns interval in ms, or -1
    double tap (double nowMs)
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
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // ---- MIDI learn (index into ids::all, or kTapTarget for tap tempo)
    static constexpr int kTapTarget = 100;
    static constexpr int kPresetTarget = 101;
    void startLearn (int target)  { learnTarget.store (target); }
    void cancelLearn()            { learnTarget.store (-1); }
    int  getLearnTarget() const   { return learnTarget.load(); }
    void clearMapping (int target);
    int  getCCFor (int target) const;

    void tapFromGui();

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void applyPreset (int index);

    linija::Engine engine;
    std::array<std::atomic<float>*, 22> raw {};
    juce::AudioProcessorParameter* bypassParam = nullptr;

    // MIDI state (audio thread writes, timer applies to host-visible parameters)
    std::array<std::atomic<int>, 128> ccMap;
    std::atomic<int> learnTarget { -1 };
    std::array<std::atomic<float>, 22> pending;   // < 0 = nothing pending
    std::atomic<int> pendingProgram { -1 };
    std::atomic<float> pendingTapMs { -1.0f };
    std::array<int, 128> lastCCValue {};

    float midiPitchHold = 0.0f; int midiPitchHoldSamples = 0;
    TapTempo midiTap, guiTap;
    double sampleCounter = 0.0, sr = 44100.0;
    std::atomic<int> currentProgram { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LinijaProcessor)
};
