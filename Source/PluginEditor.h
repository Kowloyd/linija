#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace col
{
    const juce::Colour body   { 0xffA35139 };   // Morska borovina / Truffle Trouble
    const juce::Colour bg     { 0xff141414 };
    const juce::Colour white  { 0xffffffff };
    const juce::Colour black  { 0xff000000 };
}

//==============================================================================
class LinijaLook : public juce::LookAndFeel_V4
{
public:
    LinijaLook();
    juce::Font font (float h, float kern = -0.04f) const;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getPopupMenuFont() override { return font (15.0f, 0.0f); }
    juce::Typeface::Ptr tf;
};

//==============================================================================
// Right-click on any control -> MIDI learn menu
struct LearnSlider : juce::Slider
{
    std::function<void()> onRightClick;
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; } Slider::mouseDown (e); }
};

struct LearnButton : juce::TextButton
{
    std::function<void()> onRightClick;
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; } TextButton::mouseDown (e); }
};

class LinijaEditor;

class Knob : public juce::Component
{
public:
    Knob (LinijaEditor&, const juce::String& id, const juce::String& label, bool bipolar);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refreshValue();
    LearnSlider slider;
    int target = 0;
    juce::String cc;
private:
    LinijaEditor& ed;
    juce::String name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class PresetKnob : public juce::Component
{
public:
    explicit PresetKnob (LinijaEditor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void sync();
    LearnSlider slider;
    juce::String cc;
private:
    LinijaEditor& ed;
};

class Selector : public juce::Component
{
public:
    Selector (LinijaEditor&, const juce::String& id, const juce::String& caption);
    void resized() override;
    void paint (juce::Graphics&) override;
    LearnButton button;
    int target = 0;
    juce::String cc;
    bool learning = false;
private:
    LinijaEditor& ed;
    juce::String caption;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> att;
};

class Footswitch : public juce::Component
{
public:
    Footswitch (const juce::String& label, bool hasLed);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onPress, onRightClick;
    bool ledOn = false, learning = false, pressed = false;
    juce::String cc;
    LinijaLook* look = nullptr;
private:
    juce::String label; bool hasLed;
};

//==============================================================================
class PedalView : public juce::Component
{
public:
    static constexpr int W = 560, H = 1040;
    explicit PedalView (LinijaEditor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    LinijaEditor& ed;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Selector> selectors;
    juce::Image logo;
    friend class LinijaEditor;
public:
    Footswitch tap { "TAP", false }, bypass { "BYPASS", true };
    PresetKnob preset;
};

class LinijaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LinijaEditor (LinijaProcessor&);
    ~LinijaEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showLearnMenu (int target, juce::Component* anchor);

    LinijaProcessor& proc;
    LinijaLook look;
private:
    void timerCallback() override;
    PedalView view;
    int lastLearn = -2;
};
