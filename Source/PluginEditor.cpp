#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

namespace
{
    // GUI names, parallel to ids::all
    const StringArray& labels()
    {
        static const StringArray l { "TIME", "FEEDBACK", "TONE", "MIX", "PITCH", "DETUNE", "SHIFT", "WIDTH",
                                     "RATE", "DEPTH", "PHASE", "OUTPUT", "DIRECTION", "SHIFT MODE", "ROUTING", "PITCH L/R",
                                     "MOD WAVE", "MOD TARGET", "SYNC", "DIVISION", "MIDI PITCH", "BYPASS", "MIDI THRU", "CC OUT",
                                     "LO CUT", "HI CUT", "MONO / STEREO" };
        jassert (l.size() == ids::numParams);
        return l;
    }

    Rectangle<float> centred (float cx, float cy, float w, float h) { return { cx - w * 0.5f, cy - h * 0.5f, w, h }; }
}

//==============================================================================
// LookAndFeel
//==============================================================================
LinijaLook::LinijaLook()
{
    tfBold    = Typeface::createSystemTypefaceFor (BinaryData::MontserratExtraBold_ttf, BinaryData::MontserratExtraBold_ttfSize);
    tfSemi    = Typeface::createSystemTypefaceFor (BinaryData::MontserratSemiBold_ttf,  BinaryData::MontserratSemiBold_ttfSize);
    tfRegular = Typeface::createSystemTypefaceFor (BinaryData::MontserratRegular_ttf,   BinaryData::MontserratRegular_ttfSize);
    setDefaultSansSerifTypeface (tfSemi);

    setColour (PopupMenu::backgroundColourId, col::glass);
    setColour (PopupMenu::textColourId, col::lcdText);
    setColour (PopupMenu::headerTextColourId, col::copper.brighter (0.5f));
    setColour (PopupMenu::highlightedBackgroundColourId, col::copper);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::textColourId, col::lcdText);
    setColour (ComboBox::arrowColourId, col::lcdText);
    setColour (AlertWindow::backgroundColourId, Colour (0xffd5d7d9));
    setColour (AlertWindow::textColourId, col::ink);
    setColour (AlertWindow::outlineColourId, col::cashmere);
    setColour (TextEditor::backgroundColourId, Colour (0xfff4f3f0));
    setColour (TextEditor::textColourId, col::ink);
    setColour (TextEditor::outlineColourId, col::cashmere);
    setColour (TextEditor::focusedOutlineColourId, col::copper);
    setColour (TextEditor::highlightColourId, col::copper.withAlpha (0.35f));
    setColour (CaretComponent::caretColourId, col::ink);
}

Font LinijaLook::font (float h, Weight w, float kern) const
{
    auto tf = w == extraBold ? tfBold : (w == semiBold ? tfSemi : tfRegular);
    return Font (FontOptions (tf).withHeight (h).withKerningFactor (kern));
}

void LinijaLook::drawMetalCap (Graphics& g, Rectangle<float> r, float corner, bool down)
{
    g.setColour (col::black.withAlpha (down ? 0.18f : 0.30f));
    g.fillRoundedRectangle (r.translated (0.0f, down ? 1.0f : 2.0f), corner);
    g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), r.getX(), r.getY(), Colour (0xff7d8083), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);
    auto face = r.reduced (1.6f);
    g.setGradientFill (ColourGradient (down ? Colour (0xffc3c5c7) : Colour (0xffe6e7e8), face.getX(), face.getY(),
                                       down ? Colour (0xffd3d5d7) : Colour (0xffb5b8bb), face.getX(), face.getBottom(), false));
    g.fillRoundedRectangle (face, jmax (0.0f, corner - 1.5f));
    g.setColour (col::black.withAlpha (0.45f));
    g.drawRoundedRectangle (r, corner, 0.8f);
}

void LinijaLook::drawLed (Graphics& g, Point<float> c, float r, float level)
{
    level = jlimit (0.0f, 1.0f, level);
    if (level > 0.01f)
    {
        g.setGradientFill (ColourGradient (col::copper.brighter (0.6f).withAlpha (0.55f * level), c.x, c.y,
                                           col::copper.withAlpha (0.0f), c.x + r * 3.0f, c.y, true));
        g.fillEllipse (c.x - r * 3.0f, c.y - r * 3.0f, r * 6.0f, r * 6.0f);
    }
    g.setColour (col::black.withAlpha (0.55f));
    g.fillEllipse (c.x - r - 1.2f, c.y - r - 1.2f, (r + 1.2f) * 2.0f, (r + 1.2f) * 2.0f);
    const auto off = Colour (0xff3b2621), on = Colour (0xffff9a6e);
    g.setGradientFill (ColourGradient (off.interpolatedWith (on, level).brighter (0.25f), c.x - r * 0.4f, c.y - r * 0.5f,
                                       off.interpolatedWith (col::copper, level), c.x + r, c.y + r, true));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (Colours::white.withAlpha (0.35f + 0.4f * level));
    g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.6f, r * 0.6f, r * 0.45f);
}

void LinijaLook::drawGlass (Graphics& g, Rectangle<float> r, float corner)
{
    g.setGradientFill (ColourGradient (Colour (0xff6c6f72), r.getX(), r.getY(), Colour (0xfff2f3f4), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r.expanded (1.5f), corner + 1.5f);
    g.setGradientFill (ColourGradient (Colour (0xff17191a), r.getX(), r.getY(), col::glass, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);
    g.setColour (Colours::white.withAlpha (0.045f));
    g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.45f).reduced (2.0f, 1.5f), corner);
}

void LinijaLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto c  = bounds.getCentre();
    const float R = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 1.0f;
    const float ang = a0 + pos * (a1 - a0);
    const bool bipolar = (bool) s.getProperties()["bipolar"];

    // scale ticks engraved into the aluminium
    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 10.0f;
        const bool major = i == 0 || i == 5 || i == 10;
        g.setColour (col::cashmere.withAlpha (major ? 0.95f : 0.7f));
        g.drawLine ({ c.getPointOnCircumference (R - (major ? 6.5f : 4.5f), a), c.getPointOnCircumference (R, a) }, major ? 1.6f : 1.1f);
    }

    // value arc
    const float arcR = R - 9.5f;
    Path track; track.addCentredArc (c.x, c.y, arcR, arcR, 0, a0, a1, true);
    g.setColour (col::taupe.withAlpha (0.35f));
    g.strokePath (track, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    if (std::abs (ang - from) > 0.002f)
    {
        Path v; v.addCentredArc (c.x, c.y, arcR, arcR, 0, jmin (from, ang), jmax (from, ang), true);
        g.setColour (col::copper);
        g.strokePath (v, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // soft shadow
    const float ks = R - 14.0f;
    for (int i = 4; i >= 1; --i)
    {
        const float e = (float) i * 1.6f;
        g.setColour (col::black.withAlpha (0.07f));
        g.fillEllipse (c.x - ks - e + 1.5f, c.y - ks - e + 3.5f, (ks + e) * 2.0f, (ks + e) * 2.0f);
    }

    // knurled skirt
    g.setGradientFill (ColourGradient (Colour (0xff2c2c2c), c.x - ks, c.y - ks, Colour (0xff030303), c.x + ks, c.y + ks, false));
    g.fillEllipse (c.x - ks, c.y - ks, ks * 2.0f, ks * 2.0f);
    for (int i = 0; i < 60; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 60.0f;
        g.setColour (i % 2 ? Colours::white.withAlpha (0.07f) : col::black.withAlpha (0.5f));
        g.drawLine ({ c.getPointOnCircumference (ks * 0.84f, a), c.getPointOnCircumference (ks - 0.5f, a) }, 1.0f);
    }
    g.setColour (col::black);
    g.drawEllipse (c.x - ks, c.y - ks, ks * 2.0f, ks * 2.0f, 1.0f);

    // cap
    const float kc = ks * 0.80f;
    g.setGradientFill (ColourGradient (Colour (0xff434343), c.x, c.y - kc, Colour (0xff0a0a0a), c.x, c.y + kc, false));
    g.fillEllipse (c.x - kc, c.y - kc, kc * 2.0f, kc * 2.0f);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f), c.x - kc * 0.3f, c.y - kc * 0.6f,
                                       Colours::white.withAlpha (0.0f), c.x, c.y + kc * 0.2f, false));
    g.fillEllipse (c.x - kc * 0.85f, c.y - kc * 0.92f, kc * 1.7f, kc * 1.2f);
    Path rim; rim.addCentredArc (c.x, c.y, kc - 0.6f, kc - 0.6f, 0, -2.3f, 2.3f, true);
    g.setColour (Colours::white.withAlpha (0.22f));
    g.strokePath (rim, PathStrokeType (1.0f));

    // white position indicator (cap line + skirt notch)
    g.setColour (Colours::white);
    g.drawLine ({ c.getPointOnCircumference (kc * 0.28f, ang), c.getPointOnCircumference (kc * 0.93f, ang) }, 3.2f);
    g.drawLine ({ c.getPointOnCircumference (ks * 0.88f, ang), c.getPointOnCircumference (ks - 1.0f, ang) }, 2.0f);
}

void LinijaLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool, bool down)
{
    drawMetalCap (g, b.getLocalBounds().toFloat().reduced (2.0f), 6.0f, down);
}

void LinijaLook::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (font (13.0f));
    g.setColour (col::ink);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), Justification::centred, 1);
}

void LinijaLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    drawGlass (g, Rectangle<float> (0, 0, (float) w, (float) h).reduced (2.0f), 5.0f);
    Path arrow;
    const float ax = (float) w - 15.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.5f, ay - 2.5f, ax + 4.5f, ay - 2.5f, ax, ay + 3.0f);
    g.setColour (col::lcdText);
    g.fillPath (arrow);
}

void LinijaLook::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (6, 0, box.getWidth() - 24, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centred);
}

//==============================================================================
// Learnable
//==============================================================================
void Learnable::paintLearnFrame (Graphics& g, Rectangle<float> r, const Font& f) const
{
    if (learnState == 1)
    {
        g.setColour (col::copper.withAlpha (0.55f));
        g.drawRoundedRectangle (r.reduced (1.0f), 7.0f, 1.0f);
    }
    else if (learnState == 2)
    {
        g.setColour (col::copper.withAlpha (0.18f));
        g.fillRoundedRectangle (r.reduced (1.0f), 7.0f);
        g.setColour (col::copper);
        g.drawRoundedRectangle (r.reduced (1.0f), 7.0f, 2.0f);
    }
    if (cc.isNotEmpty())
    {
        g.setFont (f);
        g.setColour (col::copper.darker (0.2f));
        g.drawText (cc, r.reduced (5.0f, 3.0f), Justification::topRight);
    }
}

//==============================================================================
// Knob
//==============================================================================
Knob::Knob (LinijaEditor& e, const String& id, const String& label, bool bipolar) : ed (e), name (label)
{
    target = ids::all.indexOf (id);
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);        // no text box ...
    slider.setPopupDisplayEnabled (false, false, nullptr);          // ... and no value bubble over the knob
    slider.setTooltip ({});
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (260);
    slider.setScrollWheelEnabled (true);
    slider.getProperties().set ("bipolar", bipolar);
    slider.intercept = [this] (const MouseEvent& ev) { return ed.handleLearnClick (*this, ev); };
    addAndMakeVisible (slider);

    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (ed.proc.apvts, id, slider);
    if (auto* p = ed.proc.apvts.getParameter (id))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };   // the value text below is part of this component
}

void Knob::resized() { slider.setBounds (getLocalBounds().withSizeKeepingCentre (92, 92).withY (0)); }

void Knob::paint (Graphics& g)
{
    auto& lk = ed.look;
    auto r = getLocalBounds().withTrimmedTop (91);
    g.setColour (col::ink);
    g.setFont (lk.font (12.5f, LinijaLook::extraBold, 0.03f));
    g.drawText (name, r.removeFromTop (16), Justification::centred);
    g.setColour (col::inkSoft);
    g.setFont (lk.font (12.0f, LinijaLook::regular));
    g.drawText (slider.getTextFromValue (slider.getValue()), r.removeFromTop (16), Justification::centred);
}

void Knob::paintOverChildren (Graphics& g) { paintLearnFrame (g, getLocalBounds().toFloat(), ed.look.font (10.5f, LinijaLook::semiBold)); }

//==============================================================================
// ToggleSwitch
//==============================================================================
ToggleSwitch::ToggleSwitch (LinijaEditor& e, const String& id, const String& cap) : ed (e), caption (cap)
{
    target = ids::all.indexOf (id);
    param = ed.proc.apvts.getParameter (id);
    att = std::make_unique<ParameterAttachment> (*param, [this] (float) { repaint(); });
    att->sendInitialUpdate();
}

bool ToggleSwitch::isOn() const { return param->getValue() > 0.5f; }

void ToggleSwitch::mouseDown (const MouseEvent& e)
{
    if (ed.handleLearnClick (*this, e)) return;
    att->setValueAsCompleteGesture (isOn() ? 0.0f : 1.0f);
}

void ToggleSwitch::paint (Graphics& g)
{
    auto& lk = ed.look;
    const float w = (float) getWidth(), cx = w * 0.5f, cy = 62.0f;
    const bool on = isOn();
    const String upText = param->getText (1.0f, 16), downText = param->getText (0.0f, 16);

    g.setColour (col::ink);
    g.setFont (lk.font (11.5f, LinijaLook::extraBold, 0.03f));
    g.drawText (caption, Rectangle<float> (0, 2, w, 14), Justification::centred);

    g.setFont (lk.font (10.5f, LinijaLook::semiBold));
    g.setColour (on ? col::ink : col::taupe);
    g.drawText (upText, Rectangle<float> (0, 20, w, 13), Justification::centred);
    g.setColour (on ? col::taupe : col::ink);
    g.drawText (downText, Rectangle<float> (0, 92, w, 13), Justification::centred);
    LinijaLook::drawLed (g, { cx + 30.0f, 26.5f }, 3.2f, on ? 1.0f : 0.0f);

    // mounting plate + hex nut
    g.setColour (col::black.withAlpha (0.25f));
    g.fillEllipse (cx - 15.0f, cy - 13.0f, 30.0f, 30.0f);
    Path hex; hex.addPolygon ({ cx, cy }, 6, 14.0f, 0.0f);
    g.setGradientFill (ColourGradient (Colour (0xfff2f3f4), cx, cy - 14.0f, Colour (0xff6f7275), cx, cy + 14.0f, false));
    g.fillPath (hex);
    g.setColour (col::black.withAlpha (0.45f)); g.strokePath (hex, PathStrokeType (0.8f));
    g.setGradientFill (ColourGradient (Colour (0xff8e9195), cx, cy - 8.0f, Colour (0xffe4e5e6), cx, cy + 8.0f, false));
    g.fillEllipse (cx - 8.0f, cy - 8.0f, 16.0f, 16.0f);
    g.setColour (col::black.withAlpha (0.7f)); g.fillEllipse (cx - 4.2f, cy - 4.2f, 8.4f, 8.4f);

    // chrome bat lever
    const float dir = on ? -1.0f : 1.0f, len = 25.0f;
    Path lever;
    lever.startNewSubPath (cx - 3.6f, cy);
    lever.lineTo (cx - 2.4f, cy + dir * len);
    lever.lineTo (cx + 2.4f, cy + dir * len);
    lever.lineTo (cx + 3.6f, cy);
    lever.closeSubPath();
    g.setColour (col::black.withAlpha (0.3f));
    g.fillPath (lever, AffineTransform::translation (1.5f, 2.0f));
    g.setColour (Colour (0xff6d7074));
    g.fillPath (lever);
    g.setGradientFill (ColourGradient (Colours::white, cx - 1.0f, cy, Colour (0xff9da0a4), cx + 3.0f, cy, false));
    g.fillRect (Rectangle<float> (cx - 1.4f, jmin (cy, cy + dir * len), 1.6f, len));
    const float ty = cy + dir * len;
    g.setGradientFill (ColourGradient (Colours::white, cx - 2.0f, ty - 3.0f, Colour (0xff5d6064), cx + 4.0f, ty + 4.0f, true));
    g.fillEllipse (cx - 5.2f, ty - 5.2f, 10.4f, 10.4f);
    g.setColour (col::black.withAlpha (0.5f)); g.drawEllipse (cx - 5.2f, ty - 5.2f, 10.4f, 10.4f, 0.7f);

    paintLearnFrame (g, getLocalBounds().toFloat(), lk.font (10.0f, LinijaLook::semiBold));
}

//==============================================================================
// Selector
//==============================================================================
Selector::Selector (LinijaEditor& e, const String& id, const String& cap) : ed (e), caption (cap)
{
    target = ids::all.indexOf (id);
    param = ed.proc.apvts.getParameter (id);
    att = std::make_unique<ParameterAttachment> (*param, [this] (float) { valueText = param->getCurrentValueAsText(); repaint(); });
    att->sendInitialUpdate();
}

void Selector::resized()
{
    const float w = (float) getWidth();
    lcdArea    = { 5.0f, 20.0f, w - 10.0f, 25.0f };
    buttonArea = centred (w * 0.5f, 72.0f, 30.0f, 30.0f);
}

void Selector::setIndex (int index)
{
    const int steps = jmax (2, param->getNumSteps());
    index = (index + steps) % steps;
    att->setValueAsCompleteGesture (param->convertFrom0to1 ((float) index / (float) (steps - 1)));
}

void Selector::mouseDown (const MouseEvent& e)
{
    if (ed.handleLearnClick (*this, e)) return;
    const int steps = jmax (2, param->getNumSteps());
    const int cur = roundToInt (param->getValue() * (float) (steps - 1));
    if (lcdArea.contains (e.position))
    {
        PopupMenu m;
        auto choices = param->getAllValueStrings();
        for (int i = 0; i < choices.size(); ++i) m.addItem (i + 1, choices[i], true, i == cur);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                         [safe = Component::SafePointer<Selector> (this)] (int r) { if (safe != nullptr && r > 0) safe->setIndex (r - 1); });
        return;
    }
    pressed = true; repaint();
    setIndex (cur + (e.mods.isShiftDown() ? -1 : 1));   // click = next, shift-click = previous
}

void Selector::mouseUp (const MouseEvent&) { pressed = false; repaint(); }

void Selector::paint (Graphics& g)
{
    auto& lk = ed.look;
    g.setColour (col::ink);
    g.setFont (lk.font (11.5f, LinijaLook::extraBold, 0.03f));
    g.drawText (caption, Rectangle<float> (0, 2, (float) getWidth(), 14), Justification::centred);

    LinijaLook::drawGlass (g, lcdArea, 4.0f);
    g.setColour (col::lcdText);
    g.setFont (lk.font (12.5f, LinijaLook::semiBold));
    g.drawFittedText (valueText, lcdArea.toNearestInt().reduced (4, 0), Justification::centred, 1);

    // round metal push button
    const auto b = buttonArea;
    g.setColour (col::black.withAlpha (pressed ? 0.2f : 0.32f));
    g.fillEllipse (b.translated (0.0f, pressed ? 1.0f : 2.0f));
    g.setGradientFill (ColourGradient (Colour (0xfff5f6f7), b.getX(), b.getY(), Colour (0xff6e7174), b.getX(), b.getBottom(), false));
    g.fillEllipse (b);
    const auto f = b.reduced (3.0f);
    g.setGradientFill (ColourGradient (pressed ? Colour (0xffb9bcbf) : Colour (0xffe3e4e6), f.getX(), f.getY(),
                                       pressed ? Colour (0xffd8dadc) : Colour (0xffa9acaf), f.getX(), f.getBottom(), false));
    g.fillEllipse (f);
    g.setColour (col::black.withAlpha (0.5f)); g.drawEllipse (b, 0.8f);
    Path chev; const auto bc = b.getCentre();   // engraved "next" chevron
    chev.addTriangle (bc.x - 3.0f, bc.y - 5.0f, bc.x - 3.0f, bc.y + 5.0f, bc.x + 5.0f, bc.y);
    g.setColour (col::inkSoft.withAlpha (0.75f)); g.fillPath (chev);

    paintLearnFrame (g, getLocalBounds().toFloat(), lk.font (10.0f, LinijaLook::semiBold));
}

//==============================================================================
// Footswitch
//==============================================================================
Footswitch::Footswitch (LinijaEditor& e, const String& l, bool led) : ed (e), label (l), hasLed (led) {}

void Footswitch::mouseDown (const MouseEvent& e)
{
    if (ed.handleLearnClick (*this, e)) return;
    pressed = true; repaint();
    if (onPress) onPress();
}
void Footswitch::mouseUp (const MouseEvent&) { pressed = false; repaint(); }

void Footswitch::paint (Graphics& g)
{
    const float cx = (float) getWidth() * 0.5f, cy = 76.0f, R = 36.0f;
    LinijaLook::drawLed (g, { cx, 18.0f }, 5.5f, hasLed ? led : (pressed ? 1.0f : 0.0f));

    g.setColour (col::black.withAlpha (0.28f));
    g.fillEllipse (cx - R + 2.0f, cy - R + 4.0f, R * 2.0f, R * 2.0f);
    Path hex; hex.addPolygon ({ cx, cy }, 6, R, 0.0f);
    g.setGradientFill (ColourGradient (Colour (0xfff0f1f2), cx, cy - R, Colour (0xff66696c), cx, cy + R, false));
    g.fillPath (hex);
    g.setColour (col::black.withAlpha (0.45f)); g.strokePath (hex, PathStrokeType (0.9f));
    const float cr = pressed ? 21.0f : 23.0f;
    g.setGradientFill (ColourGradient (Colours::white, cx - cr * 0.6f, cy - cr * 0.8f, Colour (0xff7e8185), cx + cr, cy + cr, true));
    g.fillEllipse (cx - cr, cy - cr, cr * 2.0f, cr * 2.0f);
    g.setColour (col::black.withAlpha (0.55f)); g.drawEllipse (cx - cr, cy - cr, cr * 2.0f, cr * 2.0f, 0.9f);

    g.setColour (col::ink);
    g.setFont (ed.look.font (13.0f, LinijaLook::extraBold, 0.04f));
    g.drawText (label, Rectangle<float> (0, cy + R + 8.0f, (float) getWidth(), 16), Justification::centred);
    paintLearnFrame (g, getLocalBounds().toFloat(), ed.look.font (10.0f, LinijaLook::semiBold));
}

//==============================================================================
// MetalButton
//==============================================================================
MetalButton::MetalButton (const String& t, bool led) : text (t), hasLed (led) {}

void MetalButton::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
    pressed = true; repaint();
}

void MetalButton::mouseUp (const MouseEvent& e)
{
    if (! pressed) return;
    pressed = false; repaint();
    if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
}

void MetalButton::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    LinijaLook::drawMetalCap (g, r, 6.0f, pressed);
    if (hasLed)
    {
        LinijaLook::drawLed (g, { r.getRight() - 13.0f, r.getCentreY() }, 4.0f, led);
        r.removeFromRight (20.0f);
    }
    g.setColour (col::ink);
    if (look != nullptr) g.setFont (look->font (12.5f, LinijaLook::extraBold, 0.03f));
    if (text == "<" || text == ">")
    {
        Path tri; const auto c = r.getCentre();
        if (text == "<") tri.addTriangle (c.x + 4.0f, c.y - 6.0f, c.x + 4.0f, c.y + 6.0f, c.x - 5.0f, c.y);
        else             tri.addTriangle (c.x - 4.0f, c.y - 6.0f, c.x - 4.0f, c.y + 6.0f, c.x + 5.0f, c.y);
        g.fillPath (tri);
    }
    else g.drawText (text, r, Justification::centred);
}

//==============================================================================
// PresetDisplay
//==============================================================================
PresetDisplay::PresetDisplay (LinijaEditor& e) : ed (e) { target = LinijaProcessor::kPresetTarget; }

void PresetDisplay::showStatus (const String& text, int ms)
{
    status = text;
    statusUntil = ms > 0 ? Time::getMillisecondCounter() + (uint32) ms : 0;
    repaint();
}

void PresetDisplay::mouseDown (const MouseEvent& e)
{
    if (ed.handleLearnClick (*this, e)) return;
    ed.showPresetList (this);
}

void PresetDisplay::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) > 0.0f) ed.presetStep (w.deltaY < 0 ? 1 : -1);
}

void PresetDisplay::paint (Graphics& g)
{
    auto& lk = ed.look;
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    LinijaLook::drawGlass (g, r, 6.0f);
    r = r.reduced (12.0f, 0.0f);

    const int idx = ed.proc.getPresetIndex();
    const auto names = ed.proc.getAllPresetNames();
    const bool user = ed.proc.isUserPreset (idx) || idx < 0;

    // FACTORY / USER tag
    auto tagArea = r.removeFromLeft (64.0f).withSizeKeepingCentre (62.0f, 17.0f);
    g.setColour (user ? col::copper : col::lcdDim.withAlpha (0.5f));
    g.drawRoundedRectangle (tagArea, 3.0f, 1.0f);
    g.setColour (user ? col::copper.brighter (0.5f) : col::lcdDim);
    g.setFont (lk.font (9.5f, LinijaLook::extraBold, 0.08f));
    g.drawText (user ? "USER" : "FACTORY", tagArea, Justification::centred);

    // position in list
    auto posArea = r.removeFromRight (64.0f);
    g.setColour (col::lcdDim);
    g.setFont (lk.font (11.0f, LinijaLook::semiBold));
    g.drawText ((idx >= 0 ? String (idx + 1) : String ("--")) + " / " + String (names.size()), posArea, Justification::centredRight);

    // name or status message
    if (status.isNotEmpty())
    {
        g.setColour (col::copper.brighter (0.55f));
        g.setFont (lk.font (13.5f, LinijaLook::semiBold));
        g.drawFittedText (status, r.toNearestInt(), Justification::centred, 1);
    }
    else
    {
        g.setColour (col::lcdText);
        g.setFont (lk.font (17.0f, LinijaLook::semiBold));
        g.drawFittedText (ed.proc.getPresetName() + (modified ? " *" : ""), r.toNearestInt(), Justification::centred, 1);
    }
    paintLearnFrame (g, getLocalBounds().toFloat(), lk.font (10.0f, LinijaLook::semiBold));
}

//==============================================================================
// MainView
//==============================================================================
MainView::MainView (LinijaEditor& e) : tap (e, "TAP", true), bypass (e, "BYPASS", true), display (e), ed (e)
{
    struct K { const char* id; const char* label; bool bip; };
    const K ks[] = {
        { "time", "TIME", false }, { "feedback", "FEEDBACK", false }, { "mix", "MIX", false },
        { "tone", "TONE", false }, { "locut", "LO CUT", false },       { "hicut", "HI CUT", false },
        { "pitch", "PITCH", true }, { "detune", "DETUNE", true }, { "shift", "SHIFT", true }, { "offset", "WIDTH", true },
        { "rate", "RATE", false }, { "depth", "DEPTH", false }, { "phase", "PHASE", false },
        { "level", "LEVEL", false } };
    for (auto& k : ks) addAndMakeVisible (knobs.add (new Knob (ed, k.id, k.label, k.bip)));

    const std::pair<const char*, const char*> ts[] = {
        { "direction", "DIRECTION" }, { "sync", "SYNC" }, { "shiftmode", "SHIFT MODE" }, { "midipitch", "MIDI PITCH" },
        { "stereomode", "MONO/STEREO" }, { "midithru", "MIDI THRU" }, { "ccout", "CC OUT" } };
    for (auto& t : ts) addAndMakeVisible (toggles.add (new ToggleSwitch (ed, t.first, t.second)));

    const std::pair<const char*, const char*> ss[] = {
        { "division", "DIVISION" }, { "routing", "ROUTING" }, { "pstereo", "PITCH L/R" }, { "wave", "MOD WAVE" }, { "target", "MOD TARGET" } };
    for (auto& s : ss) addAndMakeVisible (selectors.add (new Selector (ed, s.first, s.second)));

    tap.target = LinijaProcessor::kTapTarget;
    tap.onPress = [this] { ed.proc.tapFromGui(); };
    bypass.target = ids::all.indexOf ("bypass");
    bypass.onPress = [this]
    {
        auto* p = ed.proc.apvts.getParameter ("bypass");
        p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture();
    };
    addAndMakeVisible (tap); addAndMakeVisible (bypass);
    addAndMakeVisible (display);

    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &menuBtn, &learnBtn }) { b->look = &ed.look; addAndMakeVisible (b); }
    prevBtn.onClick  = [this] { ed.presetStep (-1); };
    nextBtn.onClick  = [this] { ed.presetStep (+1); };
    saveBtn.onClick  = [this] { ed.presetSave(); };
    menuBtn.onClick  = [this] { ed.presetMenu(); };
    learnBtn.onClick = [this] { ed.toggleLearnMode(); };
    learnBtn.onRightClick = [this] { ed.showLearnMenu (-1, &learnBtn); };

    for (int z : { 50, 75, 100, 125, 150 }) zoomBox.addItem (String (z) + "%", z);
    zoomBox.onChange = [this] { if (const int z = zoomBox.getSelectedId(); z > 0) ed.setZoom ((float) z / 100.0f); };
    addAndMakeVisible (zoomBox);

    logo = ImageCache::getFromMemory (BinaryData::Logo_png, BinaryData::Logo_pngSize);
}

void MainView::forEachLearnable (const std::function<void (Component&, Learnable&)>& fn)
{
    for (auto* k : knobs) fn (*k, *k);
    for (auto* t : toggles) fn (*t, *t);
    for (auto* s : selectors) fn (*s, *s);
    fn (tap, tap); fn (bypass, bypass); fn (display, display);
}

void MainView::resized()
{
    // ---- header
    display.setBounds  (330, 106, 440, 50);
    prevBtn.setBounds  (286, 112, 40, 38);
    nextBtn.setBounds  (774, 112, 40, 38);
    saveBtn.setBounds  (204, 112, 78, 38);
    menuBtn.setBounds  (818, 112, 78, 38);
    learnBtn.setBounds (34, 44, 138, 40);
    zoomBox.setBounds  (972, 44, 96, 36);

    auto knobAt = [this] (int i, float cx, float cy) { knobs[i]->setBounds (roundToInt (cx - 60.0f), roundToInt (cy - 46.0f), 120, 124); };
    // DELAY (x 20..400)
    knobAt (0, 85, 242);  knobAt (1, 210, 242);  knobAt (2, 335, 242);
    knobAt (3, 85, 370);  knobAt (4, 210, 370);  knobAt (5, 335, 370);
    // PITCH / FREQUENCY SHIFT (x 400..760)
    knobAt (6, 515, 242); knobAt (7, 645, 242);
    knobAt (8, 515, 370); knobAt (9, 645, 370);
    // MODULATION (x 760..1080)
    knobAt (10, 855, 242); knobAt (11, 985, 242);
    knobAt (12, 920, 370);
    // OUTPUT
    knobAt (13, 92, 650);

    auto toggleAt = [this] (int i, float cx, float y) { toggles[i]->setBounds (roundToInt (cx - 42.0f), roundToInt (y), 84, 110); };
    auto selAt    = [this] (int i, float cx, float y) { selectors[i]->setBounds (roundToInt (cx - 50.0f), roundToInt (y), 100, 92); };
    const float swY = 454.0f;
    toggleAt (0, 62, swY);   toggleAt (1, 150, swY);  selAt (0, 248, swY);  selAt (1, 350, swY);   // DIRECTION, SYNC, DIVISION, ROUTING
    toggleAt (2, 465, swY);  selAt (2, 580, swY);     toggleAt (3, 695, swY);                      // SHIFT MODE, PITCH L/R, MIDI PITCH
    selAt (3, 860, swY);     selAt (4, 985, swY);                                                  // MOD WAVE, MOD TARGET
    toggleAt (4, 205, 596);                                                                            // MONO / STEREO
    toggleAt (5, 312, 596);  toggleAt (6, 392, 596);                                                   // MIDI THRU, CC OUT

    tap.setBounds    (770, 576, 120, 170);
    bypass.setBounds (930, 576, 120, 170);
}

void MainView::ensureTexture (float pixelScale)
{
    pixelScale = jlimit (0.5f, 2.0f, pixelScale);
    if (texture.isValid() && pixelScale <= textureScale * 1.15f && pixelScale >= textureScale * 0.6f) return;
    textureScale = pixelScale;

    const int tw = roundToInt ((float) W * pixelScale), th = roundToInt ((float) H * pixelScale);
    texture = Image (Image::RGB, tw, th, false);
    Image::BitmapData bd (texture, Image::BitmapData::writeOnly);
    Random rng (5113);
    for (int y = 0; y < th; ++y)
    {
        const float fy = (float) y / (float) th;
        const float base = 0.862f - 0.085f * fy;                             // light top -> slightly darker bottom
        const float row = (rng.nextFloat() - 0.5f) * 0.030f;                 // brushed streaks
        float walk = 0.0f;
        auto* line = bd.getLinePointer (y);
        for (int x = 0; x < tw; ++x)
        {
            const float fx = (float) x / (float) tw;
            walk = walk * 0.985f + (rng.nextFloat() - 0.5f) * 0.010f;
            const float sheen = 0.025f * std::cos ((fx - 0.32f) * 3.4f);
            const float v = jlimit (0.0f, 1.0f, base + row + walk + sheen + (rng.nextFloat() - 0.5f) * 0.012f);
            auto* px = line + x * bd.pixelStride;
            const int c = (int) (v * 255.0f);
            px[0] = (uint8) jmin (255, c + 2); px[1] = (uint8) c; px[2] = (uint8) jmax (0, c - 1);
        }
    }
}

void MainView::drawDivider (Graphics& g, Line<float> l) const
{
    // engraved line: black + dark cashmere, with a light lower edge
    const bool horizontal = std::abs (l.getStartY() - l.getEndY()) < 0.5f;
    const auto off = horizontal ? Point<float> (0.0f, 1.0f) : Point<float> (1.0f, 0.0f);
    g.setColour (col::black.withAlpha (0.55f));    g.drawLine (l, 1.0f);
    g.setColour (col::cashmere.withAlpha (0.8f));  g.drawLine ({ l.getStart() + off, l.getEnd() + off }, 1.0f);
    g.setColour (Colours::white.withAlpha (0.55f)); g.drawLine ({ l.getStart() + off * 2.0f, l.getEnd() + off * 2.0f }, 1.0f);
}

void MainView::drawSectionTitle (Graphics& g, const String& t, float x, float y) const
{
    const auto f = ed.look.font (11.0f, LinijaLook::extraBold, 0.12f);
    g.setFont (f);
    g.setColour (col::taupe);
    g.fillRect (x, y + 6.5f, 14.0f, 1.0f);
    g.setColour (col::cashmere);
    g.drawText (t, Rectangle<float> (x + 20.0f, y, GlyphArrangement::getStringWidth (f, t) + 4.0f, 14.0f), Justification::centredLeft);
}

void MainView::paint (Graphics& g)
{
    auto& lk = ed.look;
    ensureTexture (g.getInternalContext().getPhysicalPixelScaleFactor());
    g.setOpacity (1.0f);
    g.drawImage (texture, getLocalBounds().toFloat());

    // faceplate bevel
    const auto b = getLocalBounds().toFloat();
    g.setColour (Colours::white.withAlpha (0.6f)); g.drawLine (0, 0.5f, b.getRight(), 0.5f, 1.0f); g.drawLine (0.5f, 0, 0.5f, b.getBottom(), 1.0f);
    g.setColour (col::black.withAlpha (0.45f));   g.drawLine (0, b.getBottom() - 0.5f, b.getRight(), b.getBottom() - 0.5f, 1.0f);
    g.drawLine (b.getRight() - 0.5f, 0, b.getRight() - 0.5f, b.getBottom(), 1.0f);
    g.setColour (col::cashmere.withAlpha (0.35f));
    g.drawRoundedRectangle (b.reduced (7.0f), 10.0f, 1.0f);

    // corner screws
    for (auto p : { Point<float> (20, 20), Point<float> ((float) W - 20, 20), Point<float> (20, (float) H - 20), Point<float> ((float) W - 20, (float) H - 20) })
    {
        g.setColour (col::black.withAlpha (0.25f)); g.fillEllipse (p.x - 6.5f, p.y - 5.5f, 13.0f, 13.0f);
        g.setGradientFill (ColourGradient (Colours::white, p.x - 3, p.y - 4, Colour (0xff76797c), p.x + 4, p.y + 5, true));
        g.fillEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
        g.setColour (col::black.withAlpha (0.6f));
        g.drawLine (p.x - 4.0f, p.y + 2.0f, p.x + 4.0f, p.y - 2.0f, 1.4f);
    }

    // ---- title + subtitle
    g.setColour (col::ink);
    g.setFont (lk.font (60.0f, LinijaLook::extraBold, -0.06f));
    g.drawText ("LINIJA-", Rectangle<float> (300, 12, 500, 64), Justification::centred);
    g.setFont (lk.font (15.0f, LinijaLook::regular, 0.02f));
    g.drawText ("Digital delay  |  Pitch and frequency shifter", Rectangle<float> (300, 76, 500, 20), Justification::centred);

    // header captions + MIDI activity LEDs
    g.setColour (col::cashmere);
    g.setFont (lk.font (10.5f, LinijaLook::extraBold, 0.1f));
    g.drawText ("ZOOM", Rectangle<float> (972, 26, 96, 14), Justification::centred);
    auto ledLabel = [&] (float x, const char* t, float level)
    {
        LinijaLook::drawLed (g, { x, 104.0f }, 3.6f, level);
        g.setColour (col::cashmere);
        g.drawText (t, Rectangle<float> (x + 8.0f, 97, 64, 14), Justification::centredLeft);
    };
    ledLabel (40.0f, "MIDI IN", midiInLed);
    ledLabel (112.0f, "MIDI OUT", midiOutLed);

    // ---- section structure
    drawDivider (g, { 20.0f, 174.0f, (float) W - 20.0f, 174.0f });
    drawDivider (g, { 400.0f, 190.0f, 400.0f, 556.0f });
    drawDivider (g, { 760.0f, 190.0f, 760.0f, 556.0f });
    drawDivider (g, { 20.0f, 566.0f, (float) W - 20.0f, 566.0f });
    drawDivider (g, { 270.0f, 582.0f, 270.0f, 738.0f });
    drawDivider (g, { 430.0f, 582.0f, 430.0f, 738.0f });
    drawDivider (g, { 690.0f, 582.0f, 690.0f, 738.0f });
    g.setColour (col::taupe.withAlpha (0.45f));   // light rule above the switch rows
    g.fillRect (36.0f, 450.0f, 348.0f, 1.0f); g.fillRect (416.0f, 450.0f, 328.0f, 1.0f); g.fillRect (776.0f, 450.0f, 288.0f, 1.0f);

    drawSectionTitle (g, "DELAY", 30, 180);
    drawSectionTitle (g, "PITCH / FREQUENCY SHIFT", 410, 180);
    drawSectionTitle (g, "MODULATION", 770, 180);
    drawSectionTitle (g, "OUTPUT", 30, 576);
    drawSectionTitle (g, "MIDI", 280, 576);
    drawSectionTitle (g, "TEMPO / BYPASS", 700, 576);

    // ---- logo (black, centred) + fiftyONE3 nameplate
    if (logo.isValid())
    {
        const float lh = 90.0f, lw = lh * (float) logo.getWidth() / (float) logo.getHeight();
        g.setOpacity (1.0f);   // drawImage uses the current colour's alpha
        g.drawImage (logo, Rectangle<float> (560.0f - lw * 0.5f, 588.0f, lw, lh), RectanglePlacement::stretchToFit);
    }
    {
        const auto bf = lk.font (21.0f, LinijaLook::extraBold, -0.07f);
        const auto ef = lk.font (12.5f, LinijaLook::extraBold);
        const float w1 = GlyphArrangement::getStringWidth (bf, "fiftyONE"), w3 = GlyphArrangement::getStringWidth (ef, "3");
        const auto plate = centred (560.0f, 712.0f, w1 + w3 + 30.0f, 30.0f);
        g.setColour (col::black.withAlpha (0.3f)); g.fillRoundedRectangle (plate.translated (0, 1.5f), 4.0f);
        g.setGradientFill (ColourGradient (col::copper.brighter (0.12f), plate.getX(), plate.getY(), col::copper.darker (0.15f), plate.getX(), plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 4.0f);
        g.setColour (col::black.withAlpha (0.35f)); g.drawRoundedRectangle (plate, 4.0f, 0.8f);
        const float x0 = plate.getX() + 15.0f, baseline = plate.getCentreY() + 7.5f;
        g.setColour (Colours::white); g.setFont (bf);
        g.drawSingleLineText ("fiftyONE", roundToInt (x0), roundToInt (baseline));
        g.setColour (col::black); g.setFont (ef);
        g.drawSingleLineText ("3", roundToInt (x0 + w1 + 1.5f), roundToInt (baseline - 8.5f));   // cube: superscript 3
    }
}

//==============================================================================
// Editor
//==============================================================================
LinijaEditor::LinijaEditor (LinijaProcessor& p) : AudioProcessorEditor (p), proc (p), view (*this)
{
    setLookAndFeel (&look);
    addAndMakeVisible (view);
    view.setBounds (0, 0, MainView::W, MainView::H);
    setOpaque (true);
    view.setOpaque (true);

    const float savedZoom = proc.uiScale.load();   // read first: resize limits trigger resized(), which stores the zoom
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) MainView::W / MainView::H);
    setResizeLimits (MainView::W / 2, MainView::H / 2, MainView::W * 3 / 2, MainView::H * 3 / 2);
    setZoom (savedZoom);
    refreshLearnStates();
    startTimerHz (30);
}

LinijaEditor::~LinijaEditor()
{
    stopTimer();
    proc.cancelLearn();
    setLookAndFeel (nullptr);
}

void LinijaEditor::setZoom (float s)
{
    s = jlimit (0.5f, 1.5f, s);
    setSize (roundToInt ((float) MainView::W * s), roundToInt ((float) MainView::H * s));
}

void LinijaEditor::paint (Graphics& g) { g.fillAll (Colour (0xffc9cbcd)); }

void LinijaEditor::resized()
{
    const float s = (float) getWidth() / (float) MainView::W;
    view.setTransform (AffineTransform::scale (s));
    proc.uiScale.store (s);
    const int pct = roundToInt (s * 100.0f);
    if (pct == 50 || pct == 75 || pct == 100 || pct == 125 || pct == 150) view.zoomBox.setSelectedId (pct, dontSendNotification);
    else view.zoomBox.setText (String (pct) + "%", dontSendNotification);
}

String LinijaEditor::targetName (int t) const
{
    if (t == LinijaProcessor::kTapTarget) return "TAP";
    if (t == LinijaProcessor::kPresetTarget) return "PRESET";
    return isPositiveAndBelow (t, labels().size()) ? labels()[t] : String();
}

//---------------------------------------------------------------- MIDI learn
void LinijaEditor::toggleLearnMode()
{
    learnMode = ! learnMode;
    proc.cancelLearn();
    view.display.showStatus (learnMode ? "MIDI LEARN: click a control, then move a MIDI controller" : "MIDI LEARN off", learnMode ? 0 : 1500);
    refreshLearnStates();
}

bool LinijaEditor::handleLearnClick (Learnable& l, const MouseEvent& e)
{
    auto* comp = dynamic_cast<Component*> (&l);
    if (e.mods.isPopupMenu()) { showLearnMenu (l.target, comp); return true; }
    if (! learnMode) return false;
    proc.startLearn (l.target);
    view.display.showStatus ("LEARN  " + targetName (l.target) + "  -  move a MIDI controller", 0);
    refreshLearnStates();
    return true;
}

void LinijaEditor::showLearnMenu (int target, Component* anchor)
{
    PopupMenu m;
    if (target < 0)   // the MIDI LEARN button itself
    {
        m.addItem (1, learnMode ? "Exit MIDI Learn" : "Enter MIDI Learn");
        m.addItem (2, "Clear ALL MIDI assignments");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (anchor), [this] (int r)
        {
            if (r == 1) toggleLearnMode();
            if (r == 2) confirm ("MIDI", "Remove all MIDI CC assignments?", "CLEAR ALL", [this]
            {
                for (int t = 0; t < ids::numParams; ++t) proc.clearMapping (t);
                proc.clearMapping (LinijaProcessor::kTapTarget); proc.clearMapping (LinijaProcessor::kPresetTarget);
                view.display.showStatus ("All MIDI assignments cleared");
                refreshLearnStates();
            });
        });
        return;
    }
    const int cc = proc.getCCFor (target);
    const bool waiting = proc.getLearnTarget() == target;
    m.addSectionHeader (targetName (target) + (cc >= 0 ? "  -  CC " + String (cc) : String ("  -  not assigned")));
    m.addItem (1, waiting ? "Cancel MIDI Learn" : (cc >= 0 ? "Replace assignment (MIDI Learn)" : "MIDI Learn"));
    m.addItem (2, "Remove assignment", cc >= 0);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (anchor), [this, target, waiting] (int r)
    {
        if (r == 1)
        {
            if (waiting) { proc.cancelLearn(); view.display.showStatus ("MIDI Learn cancelled"); }
            else { proc.startLearn (target); view.display.showStatus ("LEARN  " + targetName (target) + "  -  move a MIDI controller", 0); }
        }
        if (r == 2) { proc.clearMapping (target); view.display.showStatus (targetName (target) + ": MIDI assignment removed"); }
        refreshLearnStates();
    });
}

void LinijaEditor::refreshLearnStates()
{
    const int lt = proc.getLearnTarget();
    view.forEachLearnable ([&] (Component& c, Learnable& l)
    {
        const int st = lt == l.target ? 2 : (learnMode ? 1 : 0);
        const int ccn = proc.getCCFor (l.target);
        const String ccs = ccn >= 0 ? "CC " + String (ccn) : String();
        if (st != l.learnState || ccs != l.cc) { l.learnState = st; l.cc = ccs; c.repaint(); }
    });
    view.learnBtn.led = learnMode ? 1.0f : 0.0f;
    view.learnBtn.repaint();
}

//---------------------------------------------------------------- presets
void LinijaEditor::presetStep (int dir)
{
    const int n = proc.getAllPresetNames().size();
    if (n == 0) return;
    const int cur = proc.getPresetIndex();
    proc.loadPreset (cur < 0 ? 0 : (cur + dir + n) % n);
    view.display.repaint();
}

void LinijaEditor::showPresetList (Component* anchor)
{
    const auto names = proc.getAllPresetNames();
    const int nf = proc.getNumFactoryPresets(), cur = proc.getPresetIndex();
    PopupMenu m;
    m.addSectionHeader ("FACTORY");
    for (int i = 0; i < nf; ++i) m.addItem (i + 1, names[i], true, i == cur);
    m.addSectionHeader ("USER");
    if (names.size() == nf) m.addItem (-1, "(no user presets yet - use SAVE)", false);
    for (int i = nf; i < names.size(); ++i) m.addItem (i + 1, names[i], true, i == cur);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (anchor).withMinimumWidth (anchor->getWidth()),
                     [this] (int r) { if (r > 0) { proc.loadPreset (r - 1); view.display.repaint(); } });
}

void LinijaEditor::presetMenu()
{
    const bool user = proc.isUserPreset (proc.getPresetIndex());
    PopupMenu m;
    m.addItem (1, "Save", user);
    m.addItem (2, "Save As...");
    m.addItem (3, "Rename...", user);
    m.addItem (4, "Delete", user);
    m.addSeparator();
    m.addItem (5, "Load preset file...");
    m.addItem (6, "Open preset folder");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&view.menuBtn), [this] (int r)
    {
        switch (r)
        {
            case 1: presetSave(); break;
            case 2: presetSaveAs(); break;
            case 3: presetRename(); break;
            case 4: presetDelete(); break;
            case 5: presetImport(); break;
            case 6: { auto f = proc.getUserPresetFolder(); f.createDirectory(); f.startAsProcess(); break; }
            default: break;
        }
    });
}

void LinijaEditor::presetSave()
{
    if (! proc.isUserPreset (proc.getPresetIndex())) { presetSaveAs(); return; }   // factory presets are write-protected
    view.display.showStatus (proc.saveCurrentUserPreset() ? "Saved: " + proc.getPresetName() : String ("Could not save preset"));
}

void LinijaEditor::presetSaveAs()
{
    const auto initial = proc.isUserPreset (proc.getPresetIndex()) ? proc.getPresetName()
                                                                   : "My " + proc.getPresetName().fromFirstOccurrenceOf (" ", false, false);
    askName ("SAVE PRESET AS", initial, [this] (String name)
    {
        auto doSave = [this, name] { view.display.showStatus (proc.saveUserPreset (name) ? "Saved: " + name : String ("Could not save preset")); };
        if (proc.userPresetExists (name)) confirm ("SAVE PRESET", "\"" + name + "\" already exists. Overwrite it?", "OVERWRITE", doSave);
        else doSave();
    });
}

void LinijaEditor::presetRename()
{
    const int idx = proc.getPresetIndex();
    if (! proc.isUserPreset (idx)) return;
    askName ("RENAME PRESET", proc.getPresetName(), [this, idx] (String name)
    {
        view.display.showStatus (proc.renameUserPreset (idx, name) ? "Renamed to: " + name : String ("Rename failed (name already in use?)"));
    });
}

void LinijaEditor::presetDelete()
{
    const int idx = proc.getPresetIndex();
    if (! proc.isUserPreset (idx)) return;
    const auto name = proc.getPresetName();
    confirm ("DELETE PRESET", "Delete \"" + name + "\"? This cannot be undone.", "DELETE", [this, idx, name]
    {
        view.display.showStatus (proc.deleteUserPreset (idx) ? "Deleted: " + name : String ("Could not delete preset"));
    });
}

void LinijaEditor::presetImport()
{
    chooser = std::make_unique<FileChooser> ("Load LINIJA preset", proc.getUserPresetFolder(), "*.linija");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f.existsAsFile())
            view.display.showStatus (proc.importPresetFile (f) ? "Loaded: " + proc.getPresetName() : String ("Not a valid LINIJA preset"));
    });
}

void LinijaEditor::askName (const String& title, const String& initial, std::function<void (String)> done)
{
    auto* w = new AlertWindow (title, "Preset name:", MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&look);
    w->addTextEditor ("name", initial);
    w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("CANCEL", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([w, done] (int r)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        if (r == 1 && name.isNotEmpty()) done (name);
    }), true);
}

void LinijaEditor::confirm (const String& title, const String& message, const String& okText, std::function<void()> onOk)
{
    AlertWindow::showAsync (MessageBoxOptions().withTitle (title).withMessage (message).withButton (okText).withButton ("CANCEL")
                                               .withAssociatedComponent (this),
                            [onOk] (int r) { if (r == 1 && onOk) onOk(); });
}

//---------------------------------------------------------------- timer (GUI only, ~30 Hz)
void LinijaEditor::timerCallback()
{
    // MIDI activity LEDs
    const int in = proc.midiInActivity.load(), out = proc.midiOutActivity.load();
    auto decay = [] (float& v, bool hit) { const float old = v; v = hit ? 1.0f : jmax (0.0f, v - 0.15f); return old != v; };
    const bool a = decay (view.midiInLed, in != lastIn), b = decay (view.midiOutLed, out != lastOut);
    lastIn = in; lastOut = out;
    if (a || b) view.repaint (30, 94, 160, 20);

    // MIDI learn: blink while active, confirm finished assignments
    const int lt = proc.getLearnTarget();
    if (learnMode)
    {
        const float led = (Time::getMillisecondCounter() / 350) % 2 ? 1.0f : 0.35f;
        if (led != view.learnBtn.led) { view.learnBtn.led = led; view.learnBtn.repaint(); }
    }
    if (lastLearnTarget >= 0 && lt < 0)
    {
        const int cc = proc.getCCFor (lastLearnTarget);
        if (cc >= 0) view.display.showStatus (targetName (lastLearnTarget) + "  =  CC " + String (cc), 2500);
    }
    lastLearnTarget = lt;

    // bypass LED, modified marker, CC labels (only repaint what changed)
    const float periodMs = jmax (10.0f, proc.effectiveTimeMs.load());   // TAP LED blinks at the real (synced) delay time
    const float tapLed = std::fmod ((float) Time::getMillisecondCounter(), periodMs) < jmin (60.0f, periodMs * 0.4f) ? 1.0f : 0.0f;
    if (view.tap.led != tapLed) { view.tap.led = tapLed; view.tap.repaint(); }
    const float bypassLed = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f ? 0.0f : 1.0f;
    if (view.bypass.led != bypassLed) { view.bypass.led = bypassLed; view.bypass.repaint(); }
    const bool modified = proc.isPresetModified();
    if (modified != view.display.modified) { view.display.modified = modified; view.display.repaint(); }

    String sig (lt); sig << ":" << proc.getPresetIndex() << ":" << proc.getPresetListVersion() << ":" << proc.getPresetName();
    for (int t = 0; t < ids::numParams; ++t) sig << "," << proc.getCCFor (t);
    sig << "," << proc.getCCFor (LinijaProcessor::kTapTarget) << "," << proc.getCCFor (LinijaProcessor::kPresetTarget);
    const int h = sig.hashCode();
    if (h != lastSig) { lastSig = h; refreshLearnStates(); view.display.repaint(); }

    // timed status messages
    if (view.display.statusUntil != 0 && Time::getMillisecondCounter() > view.display.statusUntil)
    {
        view.display.statusUntil = 0;
        view.display.status = {};
        if (learnMode && lt < 0) view.display.showStatus ("MIDI LEARN: click a control, then move a MIDI controller", 0);
        view.display.repaint();
    }
}
