#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

//==============================================================================
LinijaLook::LinijaLook()
{
    tf = Typeface::createSystemTypefaceFor (BinaryData::MontserratExtraBold_ttf, BinaryData::MontserratExtraBold_ttfSize);
    setDefaultSansSerifTypeface (tf);
    setColour (PopupMenu::backgroundColourId, col::black);
    setColour (PopupMenu::textColourId, col::white);
    setColour (PopupMenu::highlightedBackgroundColourId, col::body);
    setColour (PopupMenu::highlightedTextColourId, col::white);
}

Font LinijaLook::font (float h, float kern) const
{
    return Font (FontOptions (tf).withHeight (h).withKerningFactor (kern));
}

void LinijaLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r  = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto  c  = bounds.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const bool  learning = (bool) s.getProperties()["learning"];
    const bool  bipolar  = (bool) s.getProperties()["bipolar"];

    const float arcR = r - 1.5f;
    const int steps = (int) s.getProperties()["steps"];
    if (steps > 1)   // stepped selector: white dots, current one large
    {
        const int cur = roundToInt (pos * (float) (steps - 1));
        for (int i = 0; i < steps; ++i)
        {
            const float a = a0 + (float) i / (float) (steps - 1) * (a1 - a0);
            const float dr = i == cur ? 3.6f : 2.0f;
            const auto pt = c.getPointOnCircumference (arcR, a);
            g.setColour (i == cur ? col::white : col::white.withAlpha (0.55f));
            g.fillEllipse (pt.x - dr, pt.y - dr, dr * 2, dr * 2);
        }
    }
    else
    {
    // value track (white parameters)
    Path track; track.addCentredArc (c.x, c.y, arcR, arcR, 0, a0, a1, true);
    g.setColour (col::black.withAlpha (0.28f));
    g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    if (std::abs (ang - from) > 0.001f)
    {
        Path val; val.addCentredArc (c.x, c.y, arcR, arcR, 0, jmin (from, ang), jmax (from, ang), true);
        g.setColour (col::white);
        g.strokePath (val, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    }

    // black knob
    const float kr = r - 8.0f;
    g.setColour (col::black.withAlpha (0.35f));
    g.fillEllipse (c.x - kr + 1.5f, c.y - kr + 3.0f, kr * 2, kr * 2);           // shadow
    ColourGradient grad (Colour (0xff2b2b2b), c.x, c.y - kr, col::black, c.x, c.y + kr, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (Colour (0xff3a3a3a));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);

    // white pointer
    Path ptr; ptr.addRoundedRectangle (-1.6f, -kr + 4.0f, 3.2f, kr * 0.55f, 1.6f);
    g.setColour (col::white);
    g.fillPath (ptr, AffineTransform::rotation (ang).translated (c.x, c.y));

    if (learning)
    {
        g.setColour (col::white);
        g.drawEllipse (c.x - r - 2, c.y - r - 2, (r + 2) * 2, (r + 2) * 2, 1.5f);
    }
}

void LinijaLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? Colour (0xff222222) : (over ? Colour (0xff111111) : col::black));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    if ((bool) b.getProperties()["learning"])
    {
        g.setColour (col::white);
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.5f);
    }
}

void LinijaLook::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (font (14.5f, 0.0f));
    g.setColour (col::white);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), Justification::centred, 1);
}

//==============================================================================
Knob::Knob (LinijaEditor& e, const String& id, const String& label, bool bipolar) : ed (e), name (label)
{
    target = ids::all.indexOf (id);
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    slider.getProperties().set ("bipolar", bipolar);
    slider.onRightClick = [this] { ed.showLearnMenu (target, this); };
    addAndMakeVisible (slider);

    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (ed.proc.apvts, id, slider);
    if (auto* p = ed.proc.apvts.getParameter (id))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    slider.onValueChange = [this] { refreshValue(); };
    setInterceptsMouseClicks (false, true);
}

void Knob::refreshValue() { repaint(); }

void Knob::resized()
{
    slider.setBounds (getLocalBounds().withSizeKeepingCentre (94, 94).withY (0));
}

void Knob::paint (Graphics& g)
{
    auto& lk = ed.look;
    auto r = getLocalBounds().withTrimmedTop (97);
    g.setColour (col::white);
    g.setFont (lk.font (15.5f));
    g.drawText (name, r.removeFromTop (18), Justification::centred);
    g.setFont (lk.font (12.5f, 0.0f));
    g.drawText (slider.getTextFromValue (slider.getValue()), r.removeFromTop (17), Justification::centred);
    if (cc.isNotEmpty())
    {
        g.setFont (lk.font (9.5f, 0.0f));
        g.drawText (cc, getLocalBounds().removeFromTop (12).withTrimmedRight (2), Justification::topRight);
    }
}

//==============================================================================
PresetKnob::PresetKnob (LinijaEditor& e) : ed (e)
{
    const int n = ed.proc.getNumPrograms();
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setRange (0.0, (double) (n - 1), 1.0);
    slider.setMouseDragSensitivity (160);
    slider.getProperties().set ("steps", n);
    slider.setValue (ed.proc.getCurrentProgram(), dontSendNotification);
    slider.onValueChange = [this]
    {
        const int v = roundToInt (slider.getValue());
        if (v != ed.proc.getCurrentProgram()) ed.proc.setCurrentProgram (v);
        repaint();
    };
    slider.onRightClick = [this] { ed.showLearnMenu (LinijaProcessor::kPresetTarget, this); };
    addAndMakeVisible (slider);
    setInterceptsMouseClicks (false, true);
}

void PresetKnob::sync()
{
    const int p = ed.proc.getCurrentProgram();
    if (roundToInt (slider.getValue()) != p) { slider.setValue (p, dontSendNotification); repaint(); }
}

void PresetKnob::resized() { slider.setBounds (getLocalBounds().withSizeKeepingCentre (94, 94).withY (0)); }

void PresetKnob::paint (Graphics& g)
{
    auto& lk = ed.look;
    auto r = getLocalBounds().withTrimmedTop (97);
    g.setColour (col::white);
    g.setFont (lk.font (15.5f));
    g.drawText ("PRESET" + (cc.isNotEmpty() ? "  " + cc : String()), r.removeFromTop (18), Justification::centred);
    g.setFont (lk.font (12.5f, 0.0f));
    g.drawText (ed.proc.getProgramName (ed.proc.getCurrentProgram()).toUpperCase(), r.removeFromTop (17), Justification::centred);
}

//==============================================================================
Selector::Selector (LinijaEditor& e, const String& id, const String& cap) : ed (e), caption (cap)
{
    target = ids::all.indexOf (id);
    param = ed.proc.apvts.getParameter (id);
    addAndMakeVisible (button);
    button.onRightClick = [this] { ed.showLearnMenu (target, this); };

    att = std::make_unique<ParameterAttachment> (*param, [this] (float) { button.setButtonText (param->getCurrentValueAsText()); });
    att->sendInitialUpdate();

    button.onClick = [this]
    {
        const int steps = jmax (2, param->getNumSteps());
        const int cur = roundToInt (param->getValue() * (float) (steps - 1));
        const float nextNorm = (float) ((cur + 1) % steps) / (float) (steps - 1);
        att->setValueAsCompleteGesture (param->convertFrom0to1 (nextNorm));
    };
}

void Selector::resized() { button.setBounds (getLocalBounds().withTrimmedTop (19)); }

void Selector::paint (Graphics& g)
{
    g.setColour (col::white);
    g.setFont (ed.look.font (12.5f));
    g.drawText (caption + (cc.isNotEmpty() ? "  " + cc : String()), getLocalBounds().removeFromTop (18), Justification::centred);
}

//==============================================================================
Footswitch::Footswitch (const String& l, bool led) : label (l), hasLed (led) {}

void Footswitch::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
    pressed = true; repaint();
    if (onPress) onPress();
}
void Footswitch::mouseUp (const MouseEvent&) { pressed = false; repaint(); }

void Footswitch::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float cx = b.getCentreX();

    if (hasLed)
    {
        const float lr = 6.0f, ly = 10.0f;
        if (ledOn)
        {
            g.setColour (col::white.withAlpha (0.25f));
            g.fillEllipse (cx - lr * 2.2f, ly - lr * 2.2f, lr * 4.4f, lr * 4.4f);
        }
        g.setColour (ledOn ? col::white : Colour (0xff3a1a12));
        g.fillEllipse (cx - lr, ly - lr, lr * 2, lr * 2);
        g.setColour (col::black.withAlpha (0.6f));
        g.drawEllipse (cx - lr, ly - lr, lr * 2, lr * 2, 1.2f);
    }

    // metal footswitch: hex nut + cap
    const float cy = 62.0f, R = 32.0f;
    Path hex; hex.addPolygon ({ cx, cy }, 6, R, 0.0f);
    g.setColour (col::black.withAlpha (0.35f)); g.fillPath (hex, AffineTransform::translation (1.5f, 3.0f));
    g.setGradientFill (ColourGradient (Colour (0xffd9d9d9), cx, cy - R, Colour (0xff6d6d6d), cx, cy + R, false));
    g.fillPath (hex);
    const float cr = pressed ? 19.0f : 21.0f;
    g.setGradientFill (ColourGradient (Colour (0xfff4f4f4), cx - cr, cy - cr, Colour (0xff8a8a8a), cx + cr, cy + cr, false));
    g.fillEllipse (cx - cr, cy - cr, cr * 2, cr * 2);
    g.setColour (col::black.withAlpha (0.5f)); g.drawEllipse (cx - cr, cy - cr, cr * 2, cr * 2, 1.0f);
    if (learning) { g.setColour (col::white); g.drawEllipse (cx - R - 4, cy - R - 4, (R + 4) * 2, (R + 4) * 2, 1.5f); }

    if (look != nullptr)
    {
        g.setColour (col::white);
        g.setFont (look->font (13.5f));
        g.drawText (label + (cc.isNotEmpty() ? "  " + cc : String()), Rectangle<float> (0, cy + R + 6, b.getWidth(), 16), Justification::centred);
    }
}

//==============================================================================
PedalView::PedalView (LinijaEditor& e) : ed (e), preset (e)
{
    addAndMakeVisible (preset);
    struct K { const char* id; const char* label; bool bip; };
    const K ks[] = {
        { "time", "TIME", false },   { "feedback", "FEEDBACK", false }, { "tone", "TONE", false },    { "mix", "MIX", false },
        { "pitch", "PITCH", true },  { "detune", "DETUNE", true },      { "shift", "SHIFT", true },    { "offset", "WIDTH", true },
        { "rate", "RATE", false },   { "depth", "DEPTH", false },       { "phase", "PHASE", false },   { "level", "LEVEL", false } };
    for (auto& k : ks) addAndMakeVisible (knobs.add (new Knob (ed, k.id, k.label, k.bip)));

    const std::pair<const char*, const char*> ss[] = {
        { "direction", "DIRECTION" }, { "shiftmode", "SHIFT MODE" }, { "routing", "ROUTING" }, { "pstereo", "PITCH L/R" }, { "midipitch", "MIDI PITCH" },
        { "wave", "MOD WAVE" }, { "target", "MOD TARGET" }, { "sync", "SYNC" }, { "division", "DIVISION" } };
    for (auto& s : ss) addAndMakeVisible (selectors.add (new Selector (ed, s.first, s.second)));

    tap.look = &ed.look; bypass.look = &ed.look;
    tap.onPress = [this] { ed.proc.tapFromGui(); };
    tap.onRightClick = [this] { ed.showLearnMenu (LinijaProcessor::kTapTarget, &tap); };
    bypass.onPress = [this]
    {
        auto* p = ed.proc.apvts.getParameter ("bypass");
        p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture();
    };
    bypass.onRightClick = [this] { ed.showLearnMenu (ids::all.indexOf ("bypass"), &bypass); };
    addAndMakeVisible (tap); addAndMakeVisible (bypass);

    logo = ImageCache::getFromMemory (BinaryData::Logo_png, BinaryData::Logo_pngSize);
}

void PedalView::resized()
{
    const int px = 20, pw = W - 40;
    const int colW = pw / 4;
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (px + (i % 4) * colW, 122 + (i / 4) * 138, colW, 134);

    const int y0 = 552;
    for (int i = 0; i < selectors.size(); ++i)
    {
        const int row = i < 5 ? 0 : 1, n = row == 0 ? 5 : 4, idx = row == 0 ? i : i - 5;
        const int sw = (pw - 24) / n;
        selectors[i]->setBounds (px + 12 + idx * sw + 3, y0 + row * 62, sw - 6, 54);
    }

    tap.setBounds    (px + colW - 60,      700, 120, 120);
    bypass.setBounds (px + 3 * colW - 60,  700, 120, 120);
    preset.setBounds (W / 2 - 100, 708, 200, 134);
}

void PedalView::paint (Graphics& g)
{
    g.fillAll (col::bg);
    auto& lk = ed.look;

    // ---- pedal enclosure
    const auto body = Rectangle<float> (20, 20, (float) W - 40, (float) H - 40);
    g.setColour (col::black.withAlpha (0.5f));
    g.fillRoundedRectangle (body.translated (0, 6), 30.0f);
    g.setGradientFill (ColourGradient (col::body.brighter (0.10f), body.getX(), body.getY(),
                                       col::body.darker (0.18f), body.getX(), body.getBottom(), false));
    g.fillRoundedRectangle (body, 30.0f);
    g.setColour (col::white.withAlpha (0.12f));
    g.drawRoundedRectangle (body.reduced (1.0f), 29.0f, 1.2f);

    // corner screws
    for (auto p : { Point<float> (44, 44), Point<float> ((float) W - 44, 44), Point<float> (44, (float) H - 44), Point<float> ((float) W - 44, (float) H - 44) })
    {
        g.setColour (col::black.withAlpha (0.55f)); g.fillEllipse (p.x - 6, p.y - 6, 12, 12);
        g.setColour (col::body.darker (0.5f));      g.drawLine (p.x - 4, p.y, p.x + 4, p.y, 1.5f);
    }

    // ---- title
    g.setColour (col::white);
    g.setFont (lk.font (66.0f, -0.06f));
    g.drawText ("LINIJA-", Rectangle<int> (20, 34, W - 40, 80), Justification::centred);

    // divider lines
    g.setColour (col::white.withAlpha (0.25f));
    g.fillRect (60, 541, W - 120, 1);
    g.fillRect (60, 684, W - 120, 1);

    // ---- logo (black-on-transparent) + fiftyONE3
    if (logo.isValid())
    {
        const float lh = 108.0f, lw = lh * (float) logo.getWidth() / (float) logo.getHeight();
        g.drawImage (logo, Rectangle<float> (((float) W - lw) * 0.5f, 856.0f, lw, lh), RectanglePlacement::stretchToFit);
    }

    // fiftyONE³  -  "3" drawn as an exponent (cube), black
    const auto bf = lk.font (40.0f, -0.07f);
    const auto ef = lk.font (23.0f, 0.0f);
    GlyphArrangement ga1, ga3;
    ga1.addLineOfText (bf, "fiftyONE", 0.0f, 0.0f);
    ga3.addLineOfText (ef, "3", 0.0f, 0.0f);
    const float w1 = ga1.getBoundingBox (0, -1, true).getWidth();
    const float w3 = ga3.getBoundingBox (0, -1, true).getWidth();
    const float x0 = ((float) W - (w1 + 2.0f + w3)) * 0.5f, baseline = 1003.0f;
    g.setColour (col::white); g.setFont (bf);
    g.drawSingleLineText ("fiftyONE", (int) x0, (int) baseline);
    g.setColour (col::black); g.setFont (ef);
    g.drawSingleLineText ("3", (int) (x0 + w1 + 2.0f), (int) (baseline - 16.0f));
}

//==============================================================================
LinijaEditor::LinijaEditor (LinijaProcessor& p) : AudioProcessorEditor (p), proc (p), view (*this)
{
    setLookAndFeel (&look);
    addAndMakeVisible (view);
    view.setBounds (0, 0, PedalView::W, PedalView::H);

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) PedalView::W / PedalView::H);
    setResizeLimits (PedalView::W / 2, PedalView::H / 2, PedalView::W * 2, PedalView::H * 2);
    setSize ((int) (PedalView::W * 0.85), (int) (PedalView::H * 0.85));
    startTimerHz (15);
}

LinijaEditor::~LinijaEditor() { stopTimer(); setLookAndFeel (nullptr); }

void LinijaEditor::paint (Graphics& g) { g.fillAll (col::bg); }

void LinijaEditor::resized()
{
    view.setTransform (AffineTransform::scale ((float) getWidth() / (float) PedalView::W));
}

void LinijaEditor::showLearnMenu (int target, Component* anchor)
{
    PopupMenu m;
    const int cc = proc.getCCFor (target);
    const bool learningThis = proc.getLearnTarget() == target;
    m.addSectionHeader (cc >= 0 ? "MIDI CC " + String (cc) : "MIDI: not assigned");
    m.addItem (1, learningThis ? "Cancel MIDI Learn" : "MIDI Learn (move a controller)");
    m.addItem (2, "Clear MIDI assignment", cc >= 0);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (anchor),
        [this, target, learningThis] (int r)
        {
            if (r == 1) { if (learningThis) proc.cancelLearn(); else proc.startLearn (target); }
            if (r == 2) proc.clearMapping (target);
            lastLearn = -2;   // force refresh
        });
}

void LinijaEditor::timerCallback()
{
    const int lt = proc.getLearnTarget();
    view.preset.sync();
    const bool bypassed = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;

    String sig (lt); sig << (bypassed ? "b" : "a");
    for (int t = 0; t < ids::all.size(); ++t) sig << "," << proc.getCCFor (t);
    sig << "," << proc.getCCFor (LinijaProcessor::kTapTarget) << "," << proc.getCCFor (LinijaProcessor::kPresetTarget);
    const int h = sig.hashCode();
    if (h == lastLearn) return;
    lastLearn = h;

    auto ccText = [this] (int t) { const int c = proc.getCCFor (t); return c >= 0 ? "CC" + String (c) : String(); };
    for (auto* k : view.knobs)
    {
        k->slider.getProperties().set ("learning", lt == k->target);
        k->cc = ccText (k->target);
        k->slider.repaint(); k->repaint();
    }
    for (auto* s : view.selectors)
    {
        s->button.getProperties().set ("learning", lt == s->target);
        s->cc = ccText (s->target);
        s->button.repaint(); s->repaint();
    }
    const int bIdx = ids::all.indexOf ("bypass");
    view.bypass.ledOn = ! bypassed;
    view.bypass.learning = lt == bIdx;           view.bypass.cc = ccText (bIdx);
    view.tap.learning = lt == LinijaProcessor::kTapTarget; view.tap.cc = ccText (LinijaProcessor::kTapTarget);
    view.preset.slider.getProperties().set ("learning", lt == LinijaProcessor::kPresetTarget);
    view.preset.cc = ccText (LinijaProcessor::kPresetTarget);
    view.preset.slider.repaint(); view.preset.repaint();
    view.bypass.repaint(); view.tap.repaint();
}
