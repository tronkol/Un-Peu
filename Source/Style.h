#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace ui
{
using juce::Colour;

struct Skin
{
    const char* name;
    Colour bg, band, text, strong, body, mark, arc, fill, onFill, field, accent, waveIn, waveOut, scopeText;
};

inline const Skin& skin (int i)
{
    static const Skin s[] = {
        { "NERO",   Colour (0xff0f0f10), Colour (0xff19191a), Colour (0xff9a9994), Colour (0xffecebe6), Colour (0xff1d1d1f),
                    Colour (0xffe9b10f), Colour (0xffe9b10f), Colour (0xffe9b10f), Colour (0xff0f0f10), Colour (0xff232325),
                    Colour (0xffffc81e), Colour (0xff4a4a4c), Colour (0xffe9b10f), Colour (0xff8f8e89) },
        { "SENAPE", Colour (0xffe1a60c), Colour (0xffd29a06), Colour (0xff3a2f0a), Colour (0xff0c0c0c), Colour (0xff131313),
                    Colour (0xffe1a60c), Colour (0xff131313), Colour (0xff131313), Colour (0xffe1a60c), Colour (0xffc99406),
                    Colour (0xff131313), Colour (0xff5c5c5a), Colour (0xffe1a60c), Colour (0xff8f8e89) },
        { "GRIGIO", Colour (0xff8d8d8a), Colour (0xff80807d), Colour (0xff222222), Colour (0xff0b0b0b), Colour (0xff151515),
                    Colour (0xffe8b10e), Colour (0xff151515), Colour (0xff151515), Colour (0xffe8b10e), Colour (0xff9a9a97),
                    Colour (0xffe8b10e), Colour (0xff575757), Colour (0xffe8b10e), Colour (0xff8f8e89) },
    };
    return s[juce::jlimit (0, 2, i)];
}

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

// superellipse, n = 5: the one shape used everywhere
inline juce::Path squircle (juce::Rectangle<float> r, float n = 5.0f, int steps = 120)
{
    juce::Path p;
    const float cx = r.getCentreX(), cy = r.getCentreY(), a = r.getWidth() * 0.5f, b = r.getHeight() * 0.5f, e = 2.0f / n;
    for (int i = 0; i < steps; ++i)
    {
        const float t = juce::MathConstants<float>::twoPi * (float) i / (float) steps;
        const float c = std::cos (t), s = std::sin (t);
        const float x = cx + a * (c < 0 ? -1.0f : 1.0f) * std::pow (std::abs (c), e);
        const float y = cy + b * (s < 0 ? -1.0f : 1.0f) * std::pow (std::abs (s), e);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    p.closeSubPath();
    return p;
}

// point on a squircle of "radius" R at angle th (clockwise from 12 o'clock)
inline juce::Point<float> squirclePoint (float cx, float cy, float R, float th, float n = 5.0f)
{
    const float sx = std::sin (th), cy_ = -std::cos (th);
    const float k = std::pow (std::pow (std::abs (sx), n) + std::pow (std::abs (cy_), n), -1.0f / n);
    return { cx + R * k * sx, cy + R * k * cy_ };
}

inline juce::Path squircleArc (float cx, float cy, float R, float a0, float a1)
{
    juce::Path p;
    const int steps = juce::jmax (2, (int) (std::abs (a1 - a0) / 0.03f));
    for (int i = 0; i <= steps; ++i)
    {
        auto pt = squirclePoint (cx, cy, R, a0 + (a1 - a0) * (float) i / (float) steps);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    return p;
}

// stretched bold wordmark with 1.1 px outline in the same colour
inline void drawWordmark (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> box, Colour c)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (40.0f, true), text, 0, 0);
    juce::Path p; ga.createPath (p);
    auto b = p.getBounds();
    if (b.isEmpty()) return;
    p.applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getY())
                        .scaled (box.getWidth() / b.getWidth(), box.getHeight() / b.getHeight())
                        .translated (box.getX(), box.getY()));
    g.setColour (c);
    g.fillPath (p);
    g.strokePath (p, juce::PathStrokeType (1.1f));
}

class LAF : public juce::LookAndFeel_V4
{
public:
    int skinIndex = 0;
    const Skin& sk() const { return skin (skinIndex); }
    LAF() { setSkin (0); }
    void setSkin (int i)
    {
        skinIndex = i;
        const auto& k = sk();
        setColour (juce::ComboBox::textColourId, k.strong);
        setColour (juce::ComboBox::backgroundColourId, k.field);
        setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::arrowColourId, k.strong);
        setColour (juce::PopupMenu::backgroundColourId, k.band);
        setColour (juce::TooltipWindow::backgroundColourId, k.band);
        setColour (juce::TooltipWindow::textColourId, k.strong);
        setColour (juce::TooltipWindow::outlineColourId, k.text.withAlpha (0.4f));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto& k = sk();
        const float size = (float) juce::jmin (w, h);
        const float cx = (float) x + (float) w * 0.5f, cy = (float) y + (float) h * 0.5f;
        const bool big = size > 50.0f;
        const float Rt = size * 0.48f, Rb = size * 0.36f;
        const float stroke = big ? 4.0f : 2.5f;
        const float ang = a0 + pos * (a1 - a0);

        g.setColour (k.text.withAlpha (0.22f));
        g.strokePath (squircleArc (cx, cy, Rt, a0, a1), juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        float from = a0;
        if (s.getProperties()["bipolar"])
        {
            const double z = s.valueToProportionOfLength (0.0);
            from = a0 + (float) z * (a1 - a0);
        }
        if (std::abs (ang - from) > 0.005f)
        {
            g.setColour (k.arc);
            g.strokePath (squircleArc (cx, cy, Rt, juce::jmin (from, ang), juce::jmax (from, ang)),
                          juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }

        g.setColour (k.body);
        g.fillPath (squircle ({ cx - Rb, cy - Rb, Rb * 2, Rb * 2 }));

        auto p0 = squirclePoint (cx, cy, Rb * 0.18f, ang), p1 = squirclePoint (cx, cy, Rb * 0.82f, ang);
        g.setColour (k.mark);
        g.drawLine ({ p0, p1 }, big ? 3.0f : 2.2f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const Colour&, bool over, bool down) override
    {
        const auto& k = sk();
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        if (b.getToggleState())
        {
            g.setColour (b.getProperties()["solo"] ? k.accent : k.fill);
            g.fillRoundedRectangle (r, 4.0f);
        }
        else
        {
            g.setColour (k.text.withAlpha (over || down ? 0.6f : 0.35f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const auto& k = sk();
        g.setFont (font (10.5f, true));
        g.setColour (b.getToggleState() ? k.onFill : k.text);
        if (b.getToggleState() && (bool) b.getProperties()["solo"] && skinIndex != 0) g.setColour (k.onFill);
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        const auto& k = sk();
        g.setColour (k.field);
        g.fillRoundedRectangle (0, 0, (float) w, (float) h, 4.0f);
        juce::Path v;
        const float ax = (float) w - 10.0f, ay = (float) h * 0.5f;
        v.startNewSubPath (ax - 3.5f, ay - 1.8f); v.lineTo (ax, ay + 1.8f); v.lineTo (ax + 3.5f, ay - 1.8f);
        g.setColour (k.strong);
        g.strokePath (v, juce::PathStrokeType (1.4f));
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12.0f, true); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override
    {
        l.setBounds (5, 0, b.getWidth() - 19, b.getHeight());
        l.setMinimumHorizontalScale (1.0f);
        l.setFont (getComboBoxFont (b));
        l.setColour (juce::Label::textColourId, sk().strong);
    }
    void drawPopupMenuBackground (juce::Graphics& g, int, int) override { g.fillAll (sk().band); }
    juce::Font getPopupMenuFont() override { return font (12.0f, true); }
    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool sep, bool active, bool hl, bool ticked,
                            bool, const juce::String& text, const juce::String&, const juce::Drawable*, const Colour*) override
    {
        const auto& k = sk();
        if (sep) { g.setColour (k.text.withAlpha (0.3f)); g.fillRect (area.reduced (6, 0).withHeight (1).withY (area.getCentreY())); return; }
        if (hl && active) { g.setColour (k.fill); g.fillRect (area); }
        g.setColour (hl && active ? k.onFill : (ticked ? k.strong : k.text));
        g.setFont (font (12.0f, true));
        g.drawText (text, area.reduced (10, 0), juce::Justification::centredLeft);
    }
    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name) override
    {
        const auto& k = sk();
        g.setFont (font (9.5f, true));
        g.setColour (k.text.withAlpha (0.8f));
        g.drawText (name, area.reduced (10, 0).withTrimmedTop (4), juce::Justification::bottomLeft);
    }
    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu (juce::ComboBox& b, juce::Label& l) override
    {
        return LookAndFeel_V4::getOptionsForComboBoxPopupMenu (b, l).withMaximumNumColumns (3).withStandardItemHeight (20);
    }
    void getIdealPopupMenuItemSize (const juce::String& t, bool sep, int, int& w, int& h) override
    {
        if (sep) { w = 50; h = 7; return; }
        w = juce::GlyphArrangement::getStringWidthInt (font (12.0f, true), t) + 30; h = 20;
    }
};

// ---------------------------------------------------------------------------------------------
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& lbl, bool bipolar = false, const juce::String& tip = {})
        : label (lbl)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.getProperties().set ("bipolar", bipolar);
        slider.setTooltip (tip);
        slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible (slider);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
        if (auto* p = s.getParameter (id))
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }
    void resized() override
    {
        auto r = getLocalBounds();
        r.removeFromTop (14); r.removeFromBottom (14);
        const int s = juce::jmin (r.getWidth(), r.getHeight());
        slider.setBounds (r.withSizeKeepingCentre (s, s));
    }
    void paint (juce::Graphics& g) override
    {
        auto* laf = dynamic_cast<LAF*> (&getLookAndFeel());
        const auto& k = laf ? laf->sk() : skin (0);
        g.setColour (k.text);
        g.setFont (font (10.0f, true));
        g.drawText (label, getLocalBounds().removeFromTop (13), juce::Justification::centred);
        g.setColour (k.strong);
        g.setFont (font (11.0f));
        g.drawText (slider.getTextFromValue (slider.getValue()), getLocalBounds().removeFromBottom (14), juce::Justification::centred);
    }
    juce::Slider slider;
private:
    juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Segmented : public juce::Component
{
public:
    Segmented (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& tip = {})
    {
        auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id));
        jassert (p != nullptr);
        for (int i = 0; i < p->choices.size(); ++i)
        {
            auto* b = buttons.add (new juce::TextButton (p->choices[i]));
            b->setClickingTogglesState (false);
            b->setTooltip (tip);
            b->onClick = [this, i] { att->setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (b);
        }
        att = std::make_unique<juce::ParameterAttachment> (*p, [this] (float v)
        {
            for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
        });
        att->sendInitialUpdate();
    }
    void resized() override
    {
        auto r = getLocalBounds();
        const int n = buttons.size(), gap = 3;
        const int w = (r.getWidth() - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i)
            buttons[i]->setBounds (i == n - 1 ? r : r.removeFromLeft (w)), r.removeFromLeft (gap);
    }
private:
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> att;
};

class Toggle : public juce::TextButton
{
public:
    Toggle (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text, bool solo = false, const juce::String& tip = {})
        : juce::TextButton (text)
    {
        setClickingTogglesState (true);
        getProperties().set ("solo", solo);
        setTooltip (tip);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
    }
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};
} // namespace ui
