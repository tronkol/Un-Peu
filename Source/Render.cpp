// Headless test + screenshot tool: runs the real processor and editor, prints DSP checks, writes PNGs.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

static void setP (UnPeuProcessor& p, const juce::String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static juce::AudioBuffer<float> makeMusic (double sr, double secs)
{
    const int n = (int) (sr * secs);
    juce::AudioBuffer<float> b (2, n);
    b.clear();
    juce::Random rnd (7);
    float hp = 0, bassLp = 0, ph = 0, bph = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double tk = std::fmod (t, 0.5), ts = std::fmod (t + 0.25, 0.5), th = std::fmod (t, 0.125);
        // kick
        const double f = 45.0 + 90.0 * std::exp (-tk * 30.0);
        ph += (float) (2 * juce::MathConstants<double>::pi * f / sr);
        float kick = (float) (0.85 * std::sin (ph) * std::exp (-tk * 7.0));
        if (tk < 0.002) kick += 0.35f * (rnd.nextFloat() * 2 - 1);
        // snare (every other beat)
        float noise = rnd.nextFloat() * 2 - 1;
        float snare = std::fmod (t, 1.0) > 0.5 ? (float) ((0.45 * noise + 0.3 * std::sin (2 * juce::MathConstants<double>::pi * 200 * ts)) * std::exp (-ts * 22.0)) : 0.0f;
        // hats
        const float hn = rnd.nextFloat() * 2 - 1;
        hp = hn - hp * 0.0f; // white
        float hat = (float) (0.22 * (hn - 0.9 * bassLp * 0.0) * std::exp (-th * 70.0));
        // bass saw
        bph += (float) (55.0 / sr); if (bph > 1) bph -= 1;
        bassLp += 0.05f * ((bph * 2 - 1) - bassLp);
        const float bass = 0.28f * bassLp;
        const float l = kick + snare * 0.9f + hat * 1.1f + bass, r = kick + snare + hat * 0.8f + bass;
        b.setSample (0, i, l); b.setSample (1, i, r);
    }
    return b;
}

static void nullTest()
{
    const double sr = 48000.0; const int bs = 512;
    auto music = makeMusic (sr, 1.0); music.applyGain (0.25f);
    for (int c = 0; c < 2; ++c) { unpeu::SVF a, b; a.set (12000, (float) sr); b.set (12000, (float) sr); for (int i = 0; i < music.getNumSamples(); ++i) { float lp, hp; a.tick (music.getSample (c, i), lp, hp); b.tick (lp, lp, hp); music.setSample (c, i, lp); } }
    for (int os = 0; os < 4; ++os) for (int f = 0; f < 2; ++f)
    {
        UnPeuProcessor p; p.setPlayConfigDetails (2, 2, sr, bs);
        setP (p, ID::os, (float) os); setP (p, ID::osfilter, (float) f); setP (p, ID::detail, 100.0f); setP (p, ID::dmode, 2.0f); setP (p, ID::dc, 0.0f);
        p.prepareToPlay (sr, bs);
        juce::AudioBuffer<float> buf (music); juce::MidiBuffer m; const int n = buf.getNumSamples();
        for (int s = 0; s < n; s += bs) { juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(), 2, s, juce::jmin (bs, n - s)); p.processBlock (sub, m); }
        const int L = p.getLatencySamples(); double e = 0, r = 0;
        const float Lf = p.latencyExact; const int Li = (int) std::floor (Lf); const float fr = Lf - (float) Li;
        auto ref = [&] (int i) { // 4-point cubic (Catmull-Rom) fractional delay
            auto x = [&] (int j) { return music.getSample (0, i - Li - j); };
            const float y0 = x (-1), y1 = x (0), y2 = x (1), y3 = x (2), t = fr;
            return y1 + 0.5f * t * (y2 - y0 + t * (2 * y0 - 5 * y1 + 4 * y2 - y3 + t * (3 * (y1 - y2) + y3 - y0))); };
        for (int i = 4000; i < n; ++i) { const float d = buf.getSample (0, i) - ref (i); e += d * d; r += music.getSample (0, i - L) * music.getSample (0, i - L); }
        std::printf ("null os %d filt %d lat %d : residual %.1f dB (exact %.2f)\n", 1 << os, f, L, 10 * std::log10 (e / r + 1e-20), Lf);
    }
}

static void sweepTest()
{
    const double sr = 44100.0; const int bs = 333;
    auto music = makeMusic (sr, 0.6);
    int bad = 0; float worst = -100;
    for (int a = 0; a < unpeu::NUM_ALGOS; ++a) for (int md = 0; md < 3; ++md) for (int os = 0; os < 4; os += 1)
    {
        UnPeuProcessor p; p.setPlayConfigDetails (2, 2, sr, bs);
        setP (p, ID::algo, (float) a); setP (p, ID::dmode, (float) md); setP (p, ID::os, (float) os); setP (p, ID::gain, 18.0f);
        setP (p, ID::detail, 80.0f); setP (p, ID::knee, 70.0f); setP (p, ID::punch, md == 1 ? -60.0f : 60.0f); setP (p, ID::asym, 40.0f);
        setP (p, ID::emph, 6.0f); setP (p, ID::ceiling, -3.0f); setP (p, ID::link, 50.0f); setP (p, ID::osfilter, (float) (os & 1));
        p.prepareToPlay (sr, bs);
        juce::AudioBuffer<float> buf (music); juce::MidiBuffer m; const int n = buf.getNumSamples();
        for (int s = 0; s < n; s += bs) { juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(), 2, s, juce::jmin (bs, n - s)); p.processBlock (sub, m); }
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i)
        {
            const float v = buf.getSample (c, i);
            if (! std::isfinite (v)) { ++bad; break; }
            worst = std::max (worst, juce::Decibels::gainToDecibels (std::abs (v)));
        }
    }
    std::printf ("sweep: %d non-finite, worst peak %.2f dBFS (ceiling -3)\n", bad, worst);
}

static void monoTest()
{
    const double sr = 48000.0; const int bs = 512;
    auto music = makeMusic (sr, 1.0);
    juce::AudioBuffer<float> outs[2];
    for (int k = 0; k < 2; ++k)
    {
        UnPeuProcessor p; p.setPlayConfigDetails (2, 2, sr, bs);
        setP (p, ID::gain, 9.0f); setP (p, ID::stereo, k ? 100.0f : 0.0f); setP (p, ID::safety, 1.0f);
        p.prepareToPlay (sr, bs);
        outs[k] = music; juce::MidiBuffer m; const int n = music.getNumSamples();
        for (int s = 0; s < n; s += bs) { juce::AudioBuffer<float> sub (outs[k].getArrayOfWritePointers(), 2, s, juce::jmin (bs, n - s)); p.processBlock (sub, m); }
    }
    double e = 0, r = 0, side0 = 0, side1 = 0;
    for (int i = 0; i < music.getNumSamples(); ++i)
    {
        const float m0 = outs[0].getSample (0, i) + outs[0].getSample (1, i), m1 = outs[1].getSample (0, i) + outs[1].getSample (1, i);
        e += (m1 - m0) * (m1 - m0); r += m0 * m0;
        const float s0 = outs[0].getSample (0, i) - outs[0].getSample (1, i), s1 = outs[1].getSample (0, i) - outs[1].getSample (1, i);
        side0 += s0 * s0; side1 += s1 * s1;
    }
    std::printf ("stereoize 100: mono sum difference %.1f dB, side energy %+.1f dB vs off\n", 10 * std::log10 (e / r + 1e-30), 10 * std::log10 (side1 / side0));
}

static void runTests()
{
    monoTest();
    sweepTest();
    nullTest();
    const double sr = 48000.0; const int bs = 512;
    auto music = makeMusic (sr, 3.0);
    const int n = music.getNumSamples();

    struct Cfg { const char* name; float detail; int mode; int algo; int os; float knee; int dc = 1; int safety = 1; };
    const Cfg cfgs[] = {
        { "TANH  detail 0          ", 0, 0, unpeu::TANH, 2, 30 },
        { "TANH  SPLIT   100       ", 100, 0, unpeu::TANH, 2, 30 },
        { "TANH  RESIDUE 100       ", 100, 1, unpeu::TANH, 2, 30 },
        { "TANH  HYBRID  100       ", 100, 2, unpeu::TANH, 2, 30 },
        { "HARD  detail 0  1x      ", 0, 0, unpeu::HARD, 0, 0 },
        { "HARD  0 1x nodc         ", 0, 0, unpeu::HARD, 0, 0, 0 },
        { "TANH  SPLIT TRUE        ", 100, 0, unpeu::TANH, 2, 30, 1, 2 },
        { "TANH  0 safety OFF      ", 0, 0, unpeu::TANH, 2, 30, 1, 0 },
        { "HARD  SPLIT 100 8x      ", 100, 0, unpeu::HARD, 3, 0 },
        { "ELASTIC SPLIT 60 4x     ", 60, 0, unpeu::ELASTIC, 2, 50 },
    };
    std::printf ("config                    | peak dBFS | HF err (>4k) | LF err (<200) | latency\n");
    for (auto& c : cfgs)
    {
        UnPeuProcessor p;
        p.setPlayConfigDetails (2, 2, sr, bs);
        setP (p, ID::gain, 12.0f); setP (p, ID::detail, c.detail); setP (p, ID::dmode, (float) c.mode);
        setP (p, ID::algo, (float) c.algo); setP (p, ID::os, (float) c.os); setP (p, ID::knee, c.knee);
        setP (p, ID::ceiling, -1.0f); setP (p, ID::dc, (float) c.dc); setP (p, ID::safety, (float) c.safety);
        p.prepareToPlay (sr, bs);
        juce::AudioBuffer<float> buf (music);
        juce::MidiBuffer m;
        for (int s = 0; s < n; s += bs)
        {
            juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(), 2, s, juce::jmin (bs, n - s));
            p.processBlock (sub, m);
        }
        const int L = p.getLatencySamples();
        const float G = juce::Decibels::decibelsToGain (12.0f);
        unpeu::SVF hy, hr, ly, lr; hy.set (4000, (float) sr); hr.set (4000, (float) sr); ly.set (200, (float) sr); lr.set (200, (float) sr);
        double eH = 0, rH = 0, eL = 0, rL = 0, xH = 0, yH = 0; float peak = 0;
        for (int i = (int) sr / 2; i < n; ++i)
        {
            const float Lf = p.latencyExact; const int Li = (int) std::floor (Lf); const float t = Lf - (float) Li;
            auto x = [&] (int j) { return music.getSample (0, i - Li - j); };
            const float y0 = x (-1), y1 = x (0), y2 = x (1), y3 = x (2);
            const float y = buf.getSample (0, i), r = G * (y1 + 0.5f * t * (y2 - y0 + t * (2 * y0 - 5 * y1 + 4 * y2 - y3 + t * (3 * (y1 - y2) + y3 - y0))));
            float a, yh, rh, yl, rl;
            hy.tick (y, a, yh); hr.tick (r, a, rh); ly.tick (y, yl, a); lr.tick (r, rl, a);
            eH += (yh - rh) * (yh - rh); rH += rh * rh; xH += yh * rh; yH += yh * yh; eL += (yl - rl) * (yl - rl); rL += rl * rl;
            peak = std::max (peak, std::abs (y));
        }
        std::printf ("%s | %8.2f  | HF corr %.3f  HF level %+5.1f dB | LF err %5.1f %% | %d\n", c.name, juce::Decibels::gainToDecibels (peak),
                     xH / std::sqrt (rH * yH), 10 * std::log10 (yH / rH), 100 * std::sqrt (eL / rL), L);
    }
}

static void shots (const juce::File& dir)
{
    dir.createDirectory();
    const double sr = 48000.0; const int bs = 512;
    auto music = makeMusic (sr, 1.6);
    for (int skinI = 0; skinI < 3; ++skinI)
    {
        UnPeuProcessor p;
        p.setPlayConfigDetails (2, 2, sr, bs);
        setP (p, ID::gain, 10.0f); setP (p, ID::detail, 60.0f); setP (p, ID::skin, (float) skinI);
        setP (p, ID::stime, 60.0f); setP (p, ID::srange, 2.2f);
        if (skinI == 1) { setP (p, ID::algo, (float) unpeu::ELASTIC); setP (p, ID::knee, 55.0f); }
        if (skinI == 2) { setP (p, ID::algo, (float) unpeu::TUBE); setP (p, ID::asym, 30.0f); setP (p, ID::dmode, 2.0f); }
        p.prepareToPlay (sr, bs);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* e = dynamic_cast<UnPeuEditor*> (ed.get());
        juce::MidiBuffer m;
        juce::AudioBuffer<float> buf (music);
        const int n = buf.getNumSamples();
        bool got = false;
        for (int s = 0; s < n; s += bs)
        {
            juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(), 2, s, juce::jmin (bs, n - s));
            p.processBlock (sub, m);
            // grab a frame that contains a kick hit
            const double t = (double) s / sr;
            if (! got && t > 1.0 && t < 1.2) { if (e->getScope().pull()) got = std::abs (e->getScope().frame.in[100]) > 0.0f; }
            if (! got || t <= 1.0) e->tickForRender();
        }
        e->tickForRender();
        ed->setSize (UnPeuEditor::W * 2, UnPeuEditor::H * 2);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream os (dir.getChildFile ("main_" + juce::String (ui::skin (skinI).name) + ".png"));
        os.setPosition (0); os.truncate();
        png.writeImageToStream (img, os);

        auto& adv = e->getAdvanced();
        auto img2 = adv.createComponentSnapshot (adv.getLocalBounds(), true, 2.0f);
        juce::FileOutputStream os2 (dir.getChildFile ("advanced_" + juce::String (ui::skin (skinI).name) + ".png"));
        os2.setPosition (0); os2.truncate();
        png.writeImageToStream (img2, os2);
        std::printf ("shot skin %d ok\n", skinI);
    }
}

static juce::AudioBuffer<float> makeSong (double sr, double secs)
{
    auto b = makeMusic (sr, secs);
    // add a bright saw arpeggio (A minor) so the top end/detail is easy to hear
    const double notes[] = { 220.0, 261.63, 329.63, 440.0, 329.63, 261.63, 196.0, 246.94 };
    double ph1 = 0, ph2 = 0; float lp = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / sr;
        const int step = (int) (t / 0.125);
        const double f = notes[step % 8], ts = std::fmod (t, 0.125);
        ph1 += f / sr; ph1 -= std::floor (ph1); ph2 += f * 1.006 / sr; ph2 -= std::floor (ph2);
        const float saw = (float) ((ph1 * 2 - 1) + (ph2 * 2 - 1)) * 0.5f;
        lp += 0.35f * (saw - lp);
        const float v = 0.16f * lp * (float) std::exp (-ts * 14.0);
        b.addSample (0, i, v * 1.1f); b.addSample (1, i, v * 0.9f);
    }
    return b;
}

static void audio (const juce::File& dir)
{
    dir.createDirectory();
    const double sr = 48000.0; const int bs = 512;
    auto song = makeSong (sr, 8.0);
    song.applyGain (0.5f);   // dry peaks around -6 dBFS
    juce::WavAudioFormat wav;
    auto write = [&] (const juce::AudioBuffer<float>& b, const juce::String& name)
    {
        auto f = dir.getChildFile (name); f.deleteFile();
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
        if (w) { os.release(); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        float pk = b.getMagnitude (0, b.getNumSamples());
        std::printf ("%s  peak %.2f dBFS  rms %.1f dB\n", name.toRawUTF8(), juce::Decibels::gainToDecibels (pk),
                     juce::Decibels::gainToDecibels (b.getRMSLevel (0, 0, b.getNumSamples())));
    };
    write (song, "00_DRY.wav");
    const float gains[] = { 0.0f, 12.0f, 24.0f }; const char* gn[] = { "CLIP0", "CLIP50", "CLIP100" };
    for (int gi = 0; gi < 3; ++gi) for (int d = 0; d < 2; ++d)
    {
        UnPeuProcessor p; p.setPlayConfigDetails (2, 2, sr, bs);
        setP (p, ID::gain, gains[gi]); setP (p, ID::detail, d ? 100.0f : 0.0f); setP (p, ID::ceiling, -1.0f);
        p.prepareToPlay (sr, bs);
        juce::AudioBuffer<float> buf (song); juce::MidiBuffer m; const int n = buf.getNumSamples();
        for (int s = 0; s < n; s += bs) { juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(), 2, s, juce::jmin (bs, n - s)); p.processBlock (sub, m); }
        write (buf, juce::String (1 + gi * 2 + d).paddedLeft ('0', 2) + "_" + gn[gi] + (d ? "_DETAIL100.wav" : "_DETAIL0.wav"));
    }
}

static void curves (const juce::File& dir)
{
    dir.createDirectory();
    // numeric check: every shaper bounded, finite
    int bad = 0;
    for (int a = 0; a < unpeu::NUM_ALGOS; ++a)
        for (float kn : { 0.0f, 0.3f, 0.7f, 1.0f })
            for (float x = -20.0f; x <= 20.0f; x += 0.0007f)
                for (float sl : { 0.0f, 1.0f }) for (float d : { -1.0f, 1.0f })
                {
                    const float y = unpeu::shape (a, x, kn, sl, d);
                    if (! std::isfinite (y) || std::abs (y) > 1.0001f) { if (bad++ < 12) std::printf ("bound fail %s x=%f k=%f y=%f\n", unpeu::algoNames()[a], x, kn, y); }
                }
    std::printf ("shaper bounds: %d failures\n", bad);

    ui::LAF laf; const auto& k = laf.sk();
    const int cols = 7, cw = 130, chh = 138, rows = (unpeu::NUM_ALGOS + cols - 1) / cols;
    const float sc = 2.0f;
    juce::Image img (juce::Image::ARGB, (int) (sc * (cols * cw + 24)), (int) (sc * (rows * chh + 24 + 30)), true);
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale (sc));
    g.fillAll (k.bg);
    ui::drawWordmark (g, "UN PEU", { 14.0f, 10.0f, 80.0f, 15.0f }, k.strong);
    g.setColour (k.text); g.setFont (ui::font (10.0f, true));
    g.drawText (juce::String (unpeu::NUM_ALGOS) + " CLIPPING ALGORITHMS  -  KNEE 0 / 40 / 80 %", 104, 10, 500, 15, juce::Justification::left);
    int nf = 0; auto* fam = unpeu::families (nf);
    for (int a = 0; a < unpeu::NUM_ALGOS; ++a)
    {
        const int cx = 12 + (a % cols) * cw, cy = 42 + (a / cols) * chh;
        auto cell = juce::Rectangle<float> ((float) cx + 4, (float) cy + 18, (float) cw - 8, (float) cw - 8 - 12);
        juce::String fname; for (int f = 0; f < nf; ++f) if (a >= fam[f].first) fname = fam[f].name;
        g.setColour (k.strong); g.setFont (ui::font (10.5f, true));
        g.drawText (unpeu::algoNames()[a], cx + 6, cy, cw - 12, 14, juce::Justification::left);
        g.setColour (k.text); g.setFont (ui::font (8.5f, true));
        g.drawText (fname, cx + 6, cy, cw - 14, 14, juce::Justification::right);
        auto sp = ui::squircle (cell);
        g.setColour (k.body); g.fillPath (sp);
        g.saveState(); g.reduceClipRegion (sp);
        auto in = cell.reduced (12.0f);
        const float R = 2.5f;
        auto X = [&] (float x) { return in.getX() + (x + R) / (2 * R) * in.getWidth(); };
        auto Y = [&] (float y) { return in.getCentreY() - y / R * in.getHeight() * 0.5f; };
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawLine (X (-R), Y (0), X (R), Y (0)); g.drawLine (X (0), Y (-R), X (0), Y (R));
        g.setColour (k.waveOut.withAlpha (0.45f));
        for (float v : { 1.0f, -1.0f }) for (float x = cell.getX(); x < cell.getRight(); x += 5) g.drawLine (x, Y (v), x + 2.5f, Y (v), 0.8f);
        const float alphas[] = { 0.35f, 0.65f, 1.0f }; const float knees[] = { 0.0f, 0.4f, 0.8f };
        for (int j = 0; j < 3; ++j)
        {
            juce::Path p;
            for (int i = 0; i <= 400; ++i)
            {
                const float x = -R + 2 * R * (float) i / 400.0f;
                const float y = unpeu::shape (a, x, knees[j], 0.5f, 0.0f);
                if (i == 0) p.startNewSubPath (X (x), Y (y)); else p.lineTo (X (x), Y (y));
            }
            g.setColour (k.waveOut.withAlpha (alphas[j]));
            g.strokePath (p, juce::PathStrokeType (j == 2 ? 1.6f : 1.1f));
        }
        g.restoreState();
    }
    juce::PNGImageFormat png;
    auto f = dir.getChildFile ("algorithms.png"); f.deleteFile();
    juce::FileOutputStream os (f); png.writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String mode = argc > 1 ? argv[1] : "all";
    if (mode == "test" || mode == "all") runTests();
    if (mode == "curves") curves (juce::File::getCurrentWorkingDirectory().getChildFile ("shots"));
    if (mode == "audio") audio (juce::File::getCurrentWorkingDirectory().getChildFile ("audio"));
    if (mode == "shots" || mode == "all") shots (juce::File::getCurrentWorkingDirectory().getChildFile ("shots"));
    return 0;
}
