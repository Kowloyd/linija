#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

//==============================================================================
// Palette: brushed aluminium, black, dark cashmere / taupe lines, copper accent (fiftyONE3 brand colour)
namespace col
{
    const juce::Colour black    { 0xff000000 };
    const juce::Colour ink      { 0xff151515 };   // text on aluminium
    const juce::Colour inkSoft  { 0xff3c3a38 };   // values on aluminium
    const juce::Colour cashmere { 0xff5b4f47 };   // dark cashmere dividing lines
    const juce::Colour taupe    { 0xff8b7d72 };   // taupe lines / ticks
    const juce::Colour copper   { 0xffA35139 };   // LEDs, value arcs, MIDI learn
    const juce::Colour glass    { 0xff0c0d0d };   // displays
    const juce::Colour lcdText  { 0xffeee6d8 };   // warm white display text
    const juce::Colour lcdDim   { 0xff8a8178 };
}

//==============================================================================
class LinijaLook : public juce::LookAndFeel_V4
{
public:
    LinijaLook();
    enum Weight { extraBold, semiBold, regular };
    juce::Font font (float h, Weight w = extraBold, float kern = 0.0f) const;

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override              { return font (14.0f, semiBold); }
    juce::Font getPopupMenuFont() override                              { return font (14.5f, semiBold); }
    juce::Font getAlertWindowTitleFont() override                       { return font (17.0f); }
    juce::Font getAlertWindowMessageFont() override                     { return font (14.0f, regular); }
    juce::Font getAlertWindowFont() override                            { return font (14.0f, regular); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override      { return font (13.5f); }

    static void drawMetalCap (juce::Graphics&, juce::Rectangle<float>, float corner, bool down);
    static void drawLed (juce::Graphics&, juce::Point<float> c, float r, float level);
    static void drawGlass (juce::Graphics&, juce::Rectangle<float>, float corner);

    juce::Typeface::Ptr tfBold, tfSemi, tfRegular;
};

class LinijaEditor;

//==============================================================================
// Shared MIDI-learn behaviour for every assignable control
struct Learnable
{
    virtual ~Learnable() = default;
    int target = -1;          // index into ids::all, or LinijaProcessor::kTapTarget / kPresetTarget
    int learnState = 0;       // 0 normal, 1 learn mode active, 2 this control is waiting for a CC
    juce::String cc;          // "CC 20" when assigned
    void paintLearnFrame (juce::Graphics&, juce::Rectangle<float>, const juce::Font&) const;
};

struct LearnSlider : juce::Slider
{
    std::function<bool (const juce::MouseEvent&)> intercept;   // returns true if the click was used for MIDI learn
    void mouseDown (const juce::MouseEvent& e) override { if (intercept && intercept (e)) return; Slider::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) return; Slider::mouseDrag (e); }
};

class Knob : public juce::Component, public Learnable
{
public:
    Knob (LinijaEditor&, const juce::String& id, const juce::String& label, bool bipolar);
    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    LearnSlider slider;
private:
    LinijaEditor& ed;
    juce::String name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// Metal bat toggle switch for two-state parameters (lever up = second option / ON)
class ToggleSwitch : public juce::Component, public Learnable
{
public:
    ToggleSwitch (LinijaEditor&, const juce::String& id, const juce::String& caption);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isOn() const;
private:
    LinijaEditor& ed;
    juce::String caption;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> att;
};

// Multi-position selector: small display + metal step button (click the display for the full list)
class Selector : public juce::Component, public Learnable
{
public:
    Selector (LinijaEditor&, const juce::String& id, const juce::String& caption);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void setIndex (int index);
    LinijaEditor& ed;
    juce::String caption, valueText;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> att;
    bool pressed = false;
    juce::Rectangle<float> lcdArea, buttonArea;
};

// Chrome footswitch (TAP / BYPASS)
class Footswitch : public juce::Component, public Learnable
{
public:
    Footswitch (LinijaEditor&, const juce::String& label, bool hasLed);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onPress;
    float led = 0.0f;
private:
    LinijaEditor& ed;
    juce::String label;
    bool hasLed, pressed = false;
};

// Small brushed-metal push button (SAVE, MENU, arrows, MIDI LEARN)
class MetalButton : public juce::Component
{
public:
    MetalButton (const juce::String& text, bool hasLed = false);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onClick, onRightClick;
    float led = 0.0f;
    LinijaLook* look = nullptr;
private:
    juce::String text; bool hasLed, pressed = false;
};

// Central preset display: name, FACTORY / USER tag, modified marker, status messages
class PresetDisplay : public juce::Component, public Learnable
{
public:
    explicit PresetDisplay (LinijaEditor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void showStatus (const juce::String& text, int ms = 2200);
    juce::String status;
    juce::uint32 statusUntil = 0;
    bool modified = false;
private:
    LinijaEditor& ed;
};

//==============================================================================
class MainView : public juce::Component
{
public:
    static constexpr int W = 1100, H = 760;
    explicit MainView (LinijaEditor&);
    void paint (juce::Graphics&) override;
    void resized() override;

    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<ToggleSwitch> toggles;
    juce::OwnedArray<Selector> selectors;
    Footswitch tap, bypass;
    PresetDisplay display;
    MetalButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, menuBtn { "MENU" }, learnBtn { "MIDI LEARN", true };
    juce::ComboBox zoomBox;
    float midiInLed = 0.0f, midiOutLed = 0.0f;

    void forEachLearnable (const std::function<void (juce::Component&, Learnable&)>&);

private:
    void drawSectionTitle (juce::Graphics&, const juce::String&, float x, float y) const;
    void drawDivider (juce::Graphics&, juce::Line<float>) const;
    void ensureTexture (float pixelScale);

    LinijaEditor& ed;
    juce::Image logo, texture;
    float textureScale = 0.0f;
};

//==============================================================================
class LinijaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LinijaEditor (LinijaProcessor&);
    ~LinijaEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    void setZoom (float scale);
    void showLearnMenu (int target, juce::Component* anchor);
    bool handleLearnClick (Learnable&, const juce::MouseEvent&);   // used by every assignable control
    void toggleLearnMode();
    bool isLearnMode() const { return learnMode; }
    juce::String targetName (int target) const;

    // preset actions
    void presetMenu();
    void presetStep (int dir);
    void presetSave();
    void presetSaveAs();
    void presetRename();
    void presetDelete();
    void presetImport();
    void showPresetList (juce::Component* anchor);

    LinijaProcessor& proc;
    LinijaLook look;
    MainView view;

private:
    void timerCallback() override;
    void askName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> done);
    void confirm (const juce::String& title, const juce::String& message, const juce::String& okText, std::function<void()> onOk);
    void refreshLearnStates();

    bool learnMode = false;
    int lastSig = 0, lastIn = 0, lastOut = 0, lastLearnTarget = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};
