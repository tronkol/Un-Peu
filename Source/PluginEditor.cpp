#include "PluginEditor.h"

using namespace ui;

// =============================================================================================
bool Scope::pull()
{
    if (proc.apvts.getRawParameterValue (ID::hold)->load() > 0.5f) return false;
    return proc.fetchScope (frame);
}

void Scope::paint (juce::Graphics& g)
{
    const auto& k = laf.sk();
    auto area = getLocalBounds().toFloat();
    auto shapePath = squircle (area);
    g.saveState();
    g.reduceClipRegion (shapePath);
    g.setColour (k.body);
    g.fillPath (shapePath);

    auto in = area.reduced (14.0f, 16.0f);
    const float R = proc.apvts.getRawParameterValue (ID::srange)->load();
    const float mid = in.getCentreY(), half = in.getHeight() * 0.5f;
    auto yOf = [&] (float v) { return mid - juce::jlimit (-1.04f, 1.04f, v / R) * half; };

    // grid
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    for (int i = 1; i < 8; ++i) g.drawVerticalLine (juce::roundToInt (in.getX() + in.getWidth() * (float) i / 8.0f), area.getY(), area.getBottom());
    g.drawHorizontalLine (juce::roundToInt (mid), area.getX(), area.getRight());
    for (float v : { -0.5f, 0.5f }) g.drawHorizontalLine (juce::roundToInt (yOf (v)), area.getX(), area.getRight());

    const int W = (int) in.getWidth();
    const int len = frame.length;
    if (len > 0 && W > 0)
    {
        std::vector<float> iMin ((size_t) W), iMax ((size_t) W), oMin ((size_t) W), oMax ((size_t) W);
        for (int x = 0; x < W; ++x)
        {
            const int a = (int) ((int64_t) x * len / W), b = juce::jmax (a + 1, (int) ((int64_t) (x + 1) * len / W));
            float imn = 1e9f, imx = -1e9f, omn = 1e9f, omx = -1e9f;
            for (int i = a; i < b && i < len; ++i)
            {
                imn = std::min (imn, frame.in[(size_t) i]);  imx = std::max (imx, frame.in[(size_t) i]);
                omn = std::min (omn, frame.out[(size_t) i]); omx = std::max (omx, frame.out[(size_t) i]);
            }
            iMin[(size_t) x] = imn; iMax[(size_t) x] = imx; oMin[(size_t) x] = omn; oMax[(size_t) x] = omx;
        }
        auto band = [&] (const std::vector<float>& lo, const std::vector<float>& hi)
        {
            juce::Path p;
            for (int x = 0; x < W; ++x)
            {
                const float px = in.getX() + (float) x, y = yOf (hi[(size_t) x]);
                if (x == 0) p.startNewSubPath (px, y); else p.lineTo (px, y);
            }
            for (int x = W - 1; x >= 0; --x) p.lineTo (in.getX() + (float) x + 1.0f, yOf (lo[(size_t) x]) + 0.5f);
            p.closeSubPath();
            return p;
        };
        auto line = [&] (const std::vector<float>& v)
        {
            juce::Path p;
            for (int x = 0; x < W; ++x)
            {
                const float px = in.getX() + (float) x + 0.5f, y = yOf (v[(size_t) x]);
                if (x == 0) p.startNewSubPath (px, y); else p.lineTo (px, y);
            }
            return p;
        };

        auto inPath = band (iMin, iMax);
        g.setColour (k.waveIn);
        g.fillPath (inPath);

        // what the clipper takes away: input above the ceiling, tinted
        {
            g.saveState();
            juce::RectangleList<float> outside;
            outside.add (area.withBottom (yOf (1.0f)));
            outside.add (area.withTop (yOf (-1.0f)));
            g.reduceClipRegion (outside.toPath());
            g.setColour (k.waveOut.withAlpha (0.26f));
            g.fillPath (inPath);
            g.restoreState();
        }

        g.setColour (k.waveOut.withAlpha (0.2f));
        g.fillPath (band (oMin, oMax));
        g.setColour (k.waveOut);
        g.strokePath (line (oMax), juce::PathStrokeType (1.3f));
        g.strokePath (line (oMin), juce::PathStrokeType (1.3f));
    }

    // ceiling lines
    g.setColour (k.waveOut.withAlpha (0.7f));
    for (float v : { 1.0f, -1.0f })
    {
        const float y = yOf (v);
        for (float x = area.getX(); x < area.getRight(); x += 6.0f) g.drawLine (x, y, x + 3.0f, y, 1.0f);
    }

    // labels
    g.setFont (font (9.5f, true));
    g.setColour (k.scopeText);
    const float pad = 24.0f;   // keeps text clear of the squircle edge
    g.drawText ("IN", juce::Rectangle<float> (area.getX() + pad, area.getY() + pad - 4, 20, 11), juce::Justification::left);
    g.setColour (k.waveOut);
    g.drawText ("OUT", juce::Rectangle<float> (area.getX() + pad + 18, area.getY() + pad - 4, 26, 11), juce::Justification::left);
    g.setColour (k.scopeText);
    const float ceilDb = proc.apvts.getRawParameterValue (ID::ceiling)->load();
    {
        auto tag = juce::Rectangle<float> (area.getRight() - pad - 62, yOf (1.0f) - 14, 62, 11);
        g.setColour (k.body);
        g.fillRect (tag.withLeft (tag.getRight() - juce::GlyphArrangement::getStringWidth (font (9.5f, true), "CEIL " + juce::String (ceilDb, 1)) - 4));
        g.setColour (k.scopeText);
        g.drawText ("CEIL " + juce::String (ceilDb, 1), tag, juce::Justification::right);
    }
    juce::String foot = juce::String (juce::roundToInt (proc.apvts.getRawParameterValue (ID::stime)->load())) + " ms";
    if (proc.apvts.getRawParameterValue (ID::hold)->load() > 0.5f) foot << "  HOLD";
    g.drawText (foot, juce::Rectangle<float> (area.getX() + pad, area.getBottom() - pad - 7, 80, 11), juce::Justification::left);

    if (proc.apvts.getRawParameterValue (ID::curve)->load() > 0.5f)
    {
        // same proportions as the scope -> same rounding, just smaller
        drawCurve (g, area);
    }

    g.restoreState();
}

void Scope::drawCurve (juce::Graphics& g, juce::Rectangle<float> area)
{
    const auto& k = laf.sk();
    // inset in the bottom-right corner whose outer edge runs parallel to the scope's squircle (constant gap)
    const float gap = 7.0f, w = 58.0f, h = 48.0f;
    const float x0 = area.getRight() - gap - w, y0 = area.getBottom() - gap - h;
    const float cx = area.getCentreX(), cy = area.getCentreY(), A = area.getWidth() * 0.5f, B = area.getHeight() * 0.5f;
    auto edge = [&] (float t) { // bottom-right quadrant of the superellipse n = 5
        const float c = std::cos (t), sn = std::sin (t);
        return juce::Point<float> (cx + A * std::pow (c, 0.4f), cy + B * std::pow (sn, 0.4f)); };
    std::vector<juce::Point<float>> pts;
    const int N = 400;
    for (int i = 1; i < N; ++i)
    {
        const float t = juce::MathConstants<float>::halfPi * (float) i / (float) N, dt = 0.002f;
        auto p = edge (t), d = edge (juce::jmin (t + dt, 1.5707f)) - edge (juce::jmax (t - dt, 0.0001f));
        juce::Point<float> nrm (d.y, -d.x);                 // outward normal
        nrm /= juce::jmax (1.0e-6f, nrm.getDistanceFromOrigin());
        auto q = p - nrm * gap;
        if (q.x >= x0 && q.y >= y0) pts.push_back (q);
    }
    const float Rc = 9.0f;
    juce::Path sp;
    if (pts.size() > 4)
    {
        size_t i1 = 0, i2 = pts.size() - 1;
        while (i1 < pts.size() - 1 && pts[i1].y < y0 + Rc) ++i1;
        while (i2 > i1 && pts[i2].x < x0 + Rc) --i2;
        const float xr = pts.front().x, yb = pts.back().y;
        sp.startNewSubPath (x0 + Rc, y0);
        sp.lineTo (xr - Rc, y0);
        sp.quadraticTo (xr, y0, pts[i1].x, pts[i1].y);          // top-right, joins the parallel edge
        for (size_t i = i1 + 1; i <= i2; ++i) sp.lineTo (pts[i]);
        sp.quadraticTo (x0, yb, x0, yb - Rc);                    // bottom-left
        sp.lineTo (x0, y0 + Rc);
        sp.quadraticTo (x0, y0, x0 + Rc, y0);                    // top-left
        sp.closeSubPath();
    }
    const auto box = juce::Rectangle<float> (x0, y0, w, h);
    g.setColour (k.bg.getPerceivedBrightness() > 0.4f ? juce::Colour (0xff262626) : k.band.brighter (0.12f));
    g.fillPath (sp);
    auto c = box.reduced (9.0f, 8.0f).translated (-2.0f, -1.0f);
    const int algo = (int) proc.apvts.getRawParameterValue (ID::algo)->load();
    const float knee = proc.apvts.getRawParameterValue (ID::knee)->load() * 0.01f;
    const float R = 2.0f;
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawLine (c.getX(), c.getBottom(), c.getRight(), c.getY(), 1.0f);
    juce::Path p;
    for (int i = 0; i <= 60; ++i)
    {
        const float xin = -R + 2 * R * (float) i / 60.0f;
        const float y = unpeu::shape (algo, xin, knee, 0.5f, 0.0f);
        const float px = c.getX() + c.getWidth() * (float) i / 60.0f;
        const float py = c.getCentreY() - y / R * c.getHeight() * 0.5f;
        if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
    }
    g.setColour (k.waveOut);
    g.strokePath (p, juce::PathStrokeType (1.4f));
}

// =============================================================================================
AdvancedPanel::AdvancedPanel (UnPeuProcessor& p, LAF& l)
    : proc (p), laf (l),
      ceiling (p.apvts, ID::ceiling, "CEILING", false, "Output ceiling of the clipper"),
      mix     (p.apvts, ID::mix,     "MIX",     false, "Parallel blend with the driven, unclipped signal"),
      punch   (p.apvts, ID::punch,   "PUNCH",   true,  "Transient-aware knee: + harder on hits, - softer on hits"),
      asym    (p.apvts, ID::asym,    "ASYM",    false, "Bias before the clipper: even harmonics"),
      emph    (p.apvts, ID::emph,    "EMPHASIS", true, "High shelf into the clipper, exact inverse after"),
      link    (p.apvts, ID::link,    "LINK",    false, "Stereo link of clipping and detail headroom"),
      stereo  (p.apvts, ID::stereo,  "STEREOIZE", false, "Spreads the sound across the stereo field. Only adds side: the mono sum stays identical"),
      dfreq   (p.apvts, ID::dfreq,   "FREQ",    false, "Where detail starts: above this frequency is preserved"),
      dspeed  (p.apvts, ID::dspeed,  "SPEED",   false, "How fast the stolen headroom is given back"),
      steal   (p.apvts, ID::steal,   "STEAL",   false, "Max headroom the detail can take from the low band"),
      stime   (p.apvts, ID::stime,   "TIME",    false, "Length of the frozen waveform frame"),
      srange  (p.apvts, ID::srange,  "RANGE",   false, "Vertical range, in multiples of the ceiling"),
      dmode   (p.apvts, ID::dmode,   "Detail engine"),
      osfilter (p.apvts, ID::osfilter, "Oversampling filters: linear phase or minimum phase (less latency)"),
      safety  (p.apvts, ID::safety,  "Final wall: OFF, at oversampled rate, or also after downsampling"),
      dc      (p.apvts, ID::dc,    "DC BLOCK", false, "Remove DC created by ASYM / TUBE / DIODE"),
      match   (p.apvts, ID::match, "MATCH",    false, "Out compensates Gain, so you only hear the clipping"),
      hold    (p.apvts, ID::hold,  "HOLD",     true,  "Freeze the scope on the current frame"),
      curve   (p.apvts, ID::curve, "CURVE",    false, "Show the transfer curve in the scope")
{
    setLookAndFeel (&laf);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &ceiling, &mix, &punch, &asym, &emph, &link, &stereo, &dfreq, &dspeed, &steal,
                                                                         &stime, &srange, &dmode, &osfilter, &safety, &dc, &match, &hold, &curve, &skinBox, &close })
        addAndMakeVisible (c);
    skinBox.addItemList ({ "NERO", "SENAPE", "GRIGIO" }, 1);
    skinAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ID::skin, skinBox);
    close.onClick = [this] { if (onClose) onClose(); };
    close.setTooltip ("Close");
    setSize (W, H);
}

void AdvancedPanel::resized()
{
    close.setBounds (W - 34, 6, 22, 18);
    int x = 16;
    for (auto* k : { &ceiling, &mix, &punch, &asym, &emph }) { k->setBounds (x, 50, 60, 74); x += 60; }
    x += 0;
    for (auto* k : { &link, &stereo }) { k->setBounds (x, 50, 60, 74); x += 60; }

    dmode.setBounds (16, 152, 196, 20);
    x = 226;
    for (auto* k : { &dfreq, &dspeed, &steal }) { k->setBounds (x, 140, 70, 74); x += 70; }

    osfilter.setBounds (66, 238, 146, 20);
    safety.setBounds (66, 264, 146, 20);
    dc.setBounds (16, 290, 96, 20);
    match.setBounds (116, 290, 96, 20);

    stime.setBounds (226, 236, 70, 74);
    srange.setBounds (296, 236, 70, 74);
    hold.setBounds (366, 238, 74, 20);
    curve.setBounds (366, 264, 74, 20);
    skinBox.setBounds (366, 290, 74, 20);
}

void AdvancedPanel::paint (juce::Graphics& g)
{
    const auto& k = laf.sk();
    g.fillAll (k.bg);
    g.setColour (k.band);
    g.fillRect (0, 0, W, 30);
    g.fillRect (0, H - 22, W, 22);
    drawWordmark (g, "ADVANCED", { 16.0f, 9.0f, 92.0f, 12.0f }, k.strong);
    g.setColour (k.text);
    g.setFont (font (10.0f, true));
    g.drawText ("UN PEU", juce::Rectangle<int> (W - 110, 9, 66, 12), juce::Justification::right);

    auto section = [&] (const juce::String& t, int x, int y, int w)
    {
        g.setColour (k.text);
        g.setFont (font (10.0f, true));
        g.drawText (t, x, y, w, 12, juce::Justification::left);
        g.setColour (k.text.withAlpha (0.25f));
        const int tw = juce::GlyphArrangement::getStringWidthInt (font (10.0f, true), t);
        g.fillRect (x + tw + 8, y + 6, w - tw - 8, 1);
    };
    section ("CLIP", 16, 38, 292);
    section ("STEREO", 316, 38, W - 332);
    section ("DETAIL", 16, 132, W - 32);
    section ("QUALITY", 16, 222, 196);
    section ("VIEW", 226, 222, W - 242);

    const int mode = (int) proc.apvts.getRawParameterValue (ID::dmode)->load();
    const char* desc[] = { "Lows hit the wall, highs ride\nthe headroom they steal.",
                           "Detail flattened by the clip is\nrefilled under the ceiling.",
                           "Split first, then refill what\nis still missing." };
    g.setColour (k.text);
    g.setFont (font (10.5f));
    g.drawFittedText (desc[juce::jlimit (0, 2, mode)], 16, 178, 196, 28, juce::Justification::topLeft, 2);

    g.setFont (font (10.0f, true));
    g.drawText ("FILTER", 16, 238, 48, 20, juce::Justification::left);
    g.drawText ("SAFETY", 16, 264, 48, 20, juce::Justification::left);

    g.setColour (k.text);
    g.setFont (font (10.0f));
    g.drawText ("LATENCY " + juce::String (proc.getLatencySamples()) + " SMP   -   DOUBLE CLICK = DEFAULT",
                16, H - 22, W - 32, 22, juce::Justification::centredLeft);
}

void AdvancedPanel::mouseDown (const juce::MouseEvent& e)
{
    if (auto* w = getTopLevelComponent(); w != this && e.y < 30) dragger.startDraggingComponent (w, e.getEventRelativeTo (w));
}
void AdvancedPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (auto* w = getTopLevelComponent(); w != this) dragger.dragComponent (w, e.getEventRelativeTo (w), nullptr);
}

// =============================================================================================
UnPeuEditor::UnPeuEditor (UnPeuProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      gain   (p.apvts, ID::gain,   "GAIN",   false, "Drive into the clipper"),
      detail (p.apvts, ID::detail, "DETAIL", false, "Keeps the transients and top end that clipping erases"),
      knee   (p.apvts, ID::knee,   "KNEE",   false, "0 = brick wall, up = the algorithm's curve starts earlier"),
      out    (p.apvts, ID::out,    "OUT",    true,  "Output level"),
      os     (p.apvts, ID::os,     "Oversampling"),
      delta  (p.apvts, ID::delta,  "DELTA", true, "Listen only to what the clipper removes"),
      scope  (p, laf),
      advPanel (p, laf)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (content);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &gain, &detail, &knee, &out, &algoBox, &advButton, &os, &delta, &scope })
        content.addAndMakeVisible (c);

    {
        int nf = 0; auto* fam = unpeu::families (nf);
        for (int i = 0, f = 0; i < unpeu::NUM_ALGOS; ++i)
        {
            if (f < nf && fam[f].first == i)
            {
                if (i == unpeu::TUBE || i == unpeu::ELASTIC) algoBox.getRootMenu()->addColumnBreak();   // 3 columns
                algoBox.addSectionHeading (fam[f].name); ++f;
            }
            algoBox.addItem (unpeu::algoNames()[i], i + 1);
        }
    }
    algoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ID::algo, algoBox);
    algoBox.setTooltip ("Clipping algorithm");
    advButton.setClickingTogglesState (false);
    advButton.setTooltip ("Open the advanced window");
    advButton.onClick = [this] { toggleAdvanced(); };
    advPanel.onClose = [this] { if (advWin) advWin->setVisible (false); advButton.setToggleState (false, juce::dontSendNotification); };

    gain.setBounds (8, 42, 94, 102);
    detail.setBounds (100, 42, 94, 102);
    knee.setBounds (8, 144, 94, 102);
    out.setBounds (100, 144, 94, 102);
    scope.setBounds (202, 44, 230, 198);
    algoBox.setBounds (238, 8, 116, 20);
    advButton.setBounds (362, 8, 70, 20);
    os.setBounds (36, 255, 128, 18);
    delta.setBounds (172, 255, 52, 18);
    content.setBounds (0, 0, W, H);

    applySkin();
    setResizable (true, true);
    setResizeLimits ((int) (W * 0.8f), (int) (H * 0.8f), W * 3, H * 3);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W, H);
    startTimerHz (30);
}

UnPeuEditor::~UnPeuEditor()
{
    stopTimer();
    advWin.reset();
    advPanel.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void UnPeuEditor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) W));
}

void UnPeuEditor::toggleAdvanced()
{
    if (advWin == nullptr) advWin = std::make_unique<AdvancedWindow> (advPanel, laf);
    const bool show = ! advWin->isVisible();
    if (show)
    {
        auto sp = getScreenPosition();
        advWin->setTopLeftPosition (sp.x + getWidth() + 8, sp.y);
        advWin->setBackgroundColour (laf.sk().bg);
    }
    advWin->setVisible (show);
    if (show) advWin->toFront (false);
    advButton.setToggleState (show, juce::dontSendNotification);
}

void UnPeuEditor::applySkin()
{
    const int s = (int) proc.apvts.getRawParameterValue (ID::skin)->load();
    if (s == skinShown) return;
    skinShown = s;
    laf.setSkin (s);
    if (advWin) advWin->setBackgroundColour (laf.sk().bg);
    sendLookAndFeelChange();
    advPanel.sendLookAndFeelChange();
    content.repaint();
    advPanel.repaint();
    for (auto* c : content.getChildren()) c->repaint();
    for (auto* c : advPanel.getChildren()) c->repaint();
}

void UnPeuEditor::timerCallback()
{
    applySkin();
    if (scope.pull()) scope.repaint();

    const float c = proc.clipDb.load();
    clipShown = c > clipShown ? c : clipShown * 0.9f + c * 0.1f;
    if (c > 0.1f) ledHold = 8; else if (ledHold > 0) --ledHold;
    content.repaint (240, 250, 206, 30);
    if (advPanel.isShowing()) advPanel.repaint (0, AdvancedPanel::H - 22, AdvancedPanel::W, 22);
}

void UnPeuEditor::paintContent (juce::Graphics& g)
{
    const auto& k = laf.sk();
    g.fillAll (k.bg);
    g.setColour (k.band);
    g.fillRect (0, 0, W, 36);
    g.fillRect (0, H - 30, W, 30);

    drawWordmark (g, "UN PEU", { 14.0f, 9.0f, 100.0f, 18.0f }, k.strong);
    g.setColour (k.text);
    g.setFont (font (10.0f, true));
    g.drawText ("CLIPPER", 122, 9, 60, 18, juce::Justification::left);

    g.drawText ("OS", 14, H - 25, 20, 18, juce::Justification::left);

    // clip readout + squircle light
    juce::String t = "CLIP " + juce::String (clipShown, 1) + " dB";
    g.setColour (k.strong);
    g.setFont (font (11.0f, true));
    g.drawText (t, W - 140, H - 25, 108, 18, juce::Justification::right);
    auto led = juce::Rectangle<float> ((float) W - 26.0f, (float) H - 20.0f, 9.0f, 9.0f);
    g.setColour (ledHold > 0 ? k.waveOut : k.text.withAlpha (0.3f));
    if (ledHold > 0 && skinShown == 1) g.setColour (k.strong);
    g.fillPath (squircle (led));
}
