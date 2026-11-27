#pragma once
#include "PluginProcessor.h"
#include "Style.h"

// ---------------------------------------------------------------------------------------------
class Scope : public juce::Component
{
public:
    Scope (UnPeuProcessor& p, ui::LAF& l) : proc (p), laf (l) { setOpaque (false); }
    void paint (juce::Graphics&) override;
    bool pull();                                  // true if a new frame arrived
    UnPeuProcessor::ScopeFrame frame;
private:
    void drawCurve (juce::Graphics&, juce::Rectangle<float>);
    UnPeuProcessor& proc; ui::LAF& laf;
};

// ---------------------------------------------------------------------------------------------
class AdvancedPanel : public juce::Component
{
public:
    static constexpr int W = 452, H = 340;
    AdvancedPanel (UnPeuProcessor&, ui::LAF&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    std::function<void()> onClose;
private:
    UnPeuProcessor& proc; ui::LAF& laf;
    ui::Knob ceiling, mix, punch, asym, emph, link, stereo, dfreq, dspeed, steal, stime, srange;
    ui::Segmented dmode, osfilter, safety;
    ui::Toggle dc, match, hold, curve;
    juce::ComboBox skinBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> skinAtt;
    juce::TextButton close { "X" };
    juce::ComponentDragger dragger;
};

class AdvancedWindow : public juce::DocumentWindow
{
public:
    AdvancedWindow (AdvancedPanel& p, ui::LAF& l)
        : juce::DocumentWindow ("UN PEU - ADVANCED", l.sk().bg, 0, true)
    {
        setLookAndFeel (&l);
        setUsingNativeTitleBar (false);
        setTitleBarHeight (0);
        setContentNonOwned (&p, true);
        setAlwaysOnTop (true);
        setResizable (false, false);
    }
    ~AdvancedWindow() override { clearContentComponent(); setLookAndFeel (nullptr); }
    void closeButtonPressed() override { setVisible (false); }
};

// ---------------------------------------------------------------------------------------------
class UnPeuEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int W = 446, H = 280;
    explicit UnPeuEditor (UnPeuProcessor&);
    ~UnPeuEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

    // used by the screenshot renderer
    Scope& getScope() { return scope; }
    AdvancedPanel& getAdvanced() { return advPanel; }
    void tickForRender() { timerCallback(); }

private:
    struct Content : juce::Component
    {
        UnPeuEditor& ed;
        explicit Content (UnPeuEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintContent (g); }
    };
    void paintContent (juce::Graphics&);
    void timerCallback() override;
    void toggleAdvanced();
    void applySkin();

    UnPeuProcessor& proc;
    ui::LAF laf;
    Content content { *this };
    ui::Knob gain, detail, knee, out;
    juce::ComboBox algoBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> algoAtt;
    juce::TextButton advButton { "ADVANCED" };
    ui::Segmented os;
    ui::Toggle delta;
    Scope scope;
    juce::TooltipWindow tips { this, 700 };

    AdvancedPanel advPanel;
    std::unique_ptr<AdvancedWindow> advWin;

    float clipShown = 0.0f; int ledHold = 0;
    int skinShown = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UnPeuEditor)
};
